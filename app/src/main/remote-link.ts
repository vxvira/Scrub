// The Electron side of the device-sync protocol (docs/SYNC.md): a TLS 1.3 connection to a Scrub host that carries the
// sidecar protocol (NDJSON requests, responses, events) unchanged after a small handshake. Twin of
// crates/scrub-sync/src/client.rs. Electron-free so node:test can drive it against a real `scrub host`.
//
// Trust: the host's certificate is self-signed. We do not validate a chain, we pin the SHA-256 of the certificate
// from the pairing link (or the saved host) and refuse anything else. A known device proves itself with
// HMAC-SHA256(secret, nonce || fingerprint || "scrub-sync-v1"), bound to the pinned certificate.

import { EventEmitter } from 'node:events';
import crypto from 'node:crypto';
import net from 'node:net';
import tls from 'node:tls';
import { NdjsonDecoder, encodeLine, parseLine, type WireError } from '../shared/ndjson.ts';

export const PROTOCOL_V = 1;
const MAC_CONTEXT = Buffer.from('scrub-sync-v1');
const MAX_LINE = 256 * 1024 * 1024;
const HANDSHAKE_MS = 10_000;
const CONNECT_MS = 3_000;
const PING_MS = 15_000;
const SILENCE_MS = 45_000;

export type Role = 'control' | 'view';

export interface PairLink {
  hosts: string[];
  port: number;
  /** SHA-256 of the host certificate, 64 lowercase hex digits. */
  fp: string;
  token: string;
  name: string;
}

export interface Credentials {
  device: string;
  /** Hex of the 32-byte device secret. */
  secret: string;
}

export interface HostInfo {
  name?: string;
  platform?: string;
  version?: string;
  roots?: string[];
  cacheDir?: string;
  [k: string]: unknown;
}

export interface Welcome {
  role: Role;
  conn: number;
  host: HostInfo;
  /** Set on first contact with a pairing token: keep these to reconnect later. */
  paired: Credentials | null;
}

export interface ConnectOptions {
  hosts: string[];
  port: number;
  fp: string;
  /** This device's name, shown on the host. */
  name: string;
  creds?: Credentials;
  pairToken?: string;
}

export class LinkError extends Error {
  code: string;
  hint?: string;
  constructor(code: string, message: string, hint?: string) {
    super(message);
    this.name = 'LinkError';
    this.code = code;
    if (hint) this.hint = hint;
  }
}

export function parsePairLink(text: string): PairLink {
  const s = text.trim();
  const prefix = 'scrub://pair?';
  if (!s.startsWith(prefix)) throw new LinkError('E_LINK', 'A pairing link starts with scrub://pair?');
  const q = new Map<string, string>();
  for (const kv of s.slice(prefix.length).split('&')) {
    const i = kv.indexOf('=');
    if (i > 0) q.set(kv.slice(0, i), kv.slice(i + 1));
  }
  const dec = (v: string): string => {
    try { return decodeURIComponent(v); } catch { return v; }
  };
  const hosts = (q.get('h') ?? '').split(',').filter(Boolean).map(dec);
  if (hosts.length === 0) throw new LinkError('E_LINK', 'The link has no host address.');
  const port = Number(q.get('p'));
  if (!Number.isInteger(port) || port < 1 || port > 65535) throw new LinkError('E_LINK', 'The link has no valid port.');
  const fp = (q.get('fp') ?? '').toLowerCase();
  if (!/^[0-9a-f]{64}$/.test(fp)) throw new LinkError('E_LINK', 'The certificate fingerprint in the link is not valid.');
  return { hosts, port, fp, token: q.get('t') ?? '', name: dec(q.get('n') ?? '') };
}

type Pending = { resolve(v: unknown): void; reject(e: unknown): void; timer: NodeJS.Timeout | null };

/**
 * An established, authenticated connection. Events: `event` (name, params) for host events, `close` (reason) once.
 */
export class RemoteLink extends EventEmitter {
  readonly welcome: Welcome;
  private sock: tls.TLSSocket;
  private nextId = 1;
  private pending = new Map<number, Pending>();
  private closed = false;
  private pinger: NodeJS.Timeout;

  private constructor(sock: tls.TLSSocket, welcome: Welcome, dec: NdjsonDecoder, leftover: string[]) {
    super();
    this.sock = sock;
    this.welcome = welcome;
    sock.setTimeout(SILENCE_MS);
    sock.on('timeout', () => this.shutdown('The host stopped answering.'));
    sock.on('close', () => this.shutdown('The connection to the host ended.'));
    sock.on('error', (e) => this.shutdown(`Connection error: ${e.message}`));
    sock.on('data', (chunk) => this.onData(dec, chunk));
    this.pinger = setInterval(() => this.writeRaw('{"t":"ping"}\n'), PING_MS);
    this.pinger.unref();
    for (const line of leftover) this.onLine(line);
  }

  get isOpen(): boolean {
    return !this.closed;
  }

  /** Connects, pins the certificate and runs the handshake (pairing token or device credentials). */
  static async connect(opts: ConnectOptions): Promise<RemoteLink> {
    if (!opts.pairToken && !opts.creds) throw new LinkError('E_AUTH', 'Neither a pairing token nor device credentials were given.');
    const fp = opts.fp.toLowerCase();
    let last = 'no address to try';
    for (const host of opts.hosts) {
      let sock: tls.TLSSocket;
      try {
        sock = await dial(host, opts.port, fp);
      } catch (e) {
        if (e instanceof LinkError && e.code === 'E_CERT') throw e; // a different certificate is never worth retrying elsewhere
        last = `${host}: ${(e as Error).message}`;
        continue;
      }
      return await handshake(sock, opts, fp);
    }
    throw new LinkError('E_CONNECT', `Cannot reach the host (${last}).`, 'Is it running, on the same network, and is the port open in its firewall?');
  }

  request<T = unknown>(method: string, params: unknown = {}, timeoutMs = 120_000): Promise<T> {
    if (this.closed) return Promise.reject(new LinkError('E_DISCONNECTED', 'The connection to the host ended.'));
    const id = this.nextId++;
    return new Promise<T>((resolve, reject) => {
      const timer = timeoutMs > 0
        ? setTimeout(() => {
            this.pending.delete(id);
            reject(new LinkError('E_TIMEOUT', `${method} did not finish in ${Math.round(timeoutMs / 1000)} s.`));
          }, timeoutMs)
        : null;
      this.pending.set(id, { resolve: resolve as (v: unknown) => void, reject, timer });
      this.writeRaw(encodeLine({ id, method, params }));
    });
  }

  close(): void {
    this.shutdown('closed');
  }

  private writeRaw(s: string): void {
    if (this.closed || this.sock.destroyed) return;
    this.sock.write(s);
  }

  private onData(dec: NdjsonDecoder, chunk: Buffer): void {
    for (const line of dec.push(chunk)) this.onLine(line);
  }

  private onLine(line: string): void {
    if (line.length < 24 && line.includes('"pong"')) return;
    const m = parseLine(line);
    if (m.kind === 'event') {
      this.emit('event', m.event, m.params);
    } else if (m.kind === 'response' || m.kind === 'error') {
      const p = this.pending.get(m.id);
      if (!p) return;
      this.pending.delete(m.id);
      if (p.timer) clearTimeout(p.timer);
      if (m.kind === 'response') p.resolve(m.result);
      else p.reject(new LinkError(m.error.code, m.error.message, (m.error as WireError).hint));
    }
  }

  private shutdown(reason: string): void {
    if (this.closed) return;
    this.closed = true;
    clearInterval(this.pinger);
    this.sock.destroy();
    for (const [, p] of this.pending) {
      if (p.timer) clearTimeout(p.timer);
      p.reject(new LinkError('E_DISCONNECTED', 'The connection to the host ended.'));
    }
    this.pending.clear();
    this.emit('close', reason);
  }

  /** @internal used by handshake() */
  static adopt(sock: tls.TLSSocket, welcome: Welcome, dec: NdjsonDecoder, leftover: string[]): RemoteLink {
    sock.removeAllListeners('data');
    sock.removeAllListeners('error');
    sock.removeAllListeners('close');
    sock.removeAllListeners('timeout');
    return new RemoteLink(sock, welcome, dec, leftover);
  }
}

function dial(host: string, port: number, fp: string): Promise<tls.TLSSocket> {
  return new Promise((resolve, reject) => {
    const raw = net.connect({ host, port });
    const to = setTimeout(() => { raw.destroy(); reject(new Error('timed out')); }, CONNECT_MS);
    raw.once('error', (e) => { clearTimeout(to); reject(e); });
    raw.once('connect', () => {
      clearTimeout(to);
      raw.removeAllListeners('error');
      const sock = tls.connect({
        socket: raw,
        servername: 'scrub-host', // never an IP: the host ignores it, we pin the certificate instead
        minVersion: 'TLSv1.3',
        rejectUnauthorized: false,
      });
      sock.once('error', (e) => reject(new Error(e.message)));
      sock.once('secureConnect', () => {
        const cert = sock.getPeerCertificate(true);
        const got = cert && cert.raw ? crypto.createHash('sha256').update(cert.raw).digest('hex') : '';
        if (got !== fp) {
          sock.destroy();
          reject(new LinkError('E_CERT', 'The host presented a different certificate than the one you paired with.', 'Pair again from a new link if the host was reinstalled; otherwise somebody may be impersonating it.'));
          return;
        }
        sock.removeAllListeners('error');
        resolve(sock);
      });
    });
  });
}

function handshake(sock: tls.TLSSocket, opts: ConnectOptions, fp: string): Promise<RemoteLink> {
  return new Promise((resolve, reject) => {
    const dec = new NdjsonDecoder(MAX_LINE);
    const queue: string[] = [];
    let waiting: ((line: string) => void) | null = null;
    let paired: Credentials | null = null;
    let done = false;

    const fail = (e: LinkError) => {
      if (done) return;
      done = true;
      clearTimeout(timer);
      sock.destroy();
      reject(e);
    };
    const timer = setTimeout(() => fail(new LinkError('E_HANDSHAKE', 'The host did not answer in time.')), HANDSHAKE_MS);
    sock.on('error', (e) => fail(new LinkError('E_CONNECT', `Connection failed: ${e.message}`)));
    sock.on('close', () => fail(new LinkError('E_CONNECT', 'The host closed the connection.')));
    sock.on('data', (chunk: Buffer) => {
      for (const line of dec.push(chunk)) {
        if (waiting) { const w = waiting; waiting = null; w(line); } else queue.push(line);
      }
    });
    const next = (): Promise<Record<string, unknown>> =>
      new Promise((res, rej) => {
        const take = (line: string) => {
          try { res(JSON.parse(line) as Record<string, unknown>); } catch { rej(new LinkError('E_HANDSHAKE', 'Bad answer from the host.')); }
        };
        const q = queue.shift();
        if (q !== undefined) take(q); else waiting = take;
      });

    void (async () => {
      const hello: Record<string, unknown> = { t: 'hello', v: PROTOCOL_V, name: opts.name };
      if (opts.pairToken) hello.pair = opts.pairToken; else hello.device = opts.creds!.device;
      sock.write(encodeLine(hello));
      let m = await next();
      if (m.t === 'paired') {
        paired = { device: String(m.device ?? ''), secret: String(m.secret ?? '') };
        if (!paired.device || !/^[0-9a-f]{64}$/.test(paired.secret)) throw new LinkError('E_HANDSHAKE', 'Bad credentials from the host.');
        m = await next();
      } else if (m.t === 'challenge') {
        if (!opts.creds) throw new LinkError('E_AUTH', 'The host asked for credentials.');
        const nonce = Buffer.from(String(m.nonce ?? ''), 'hex');
        const mac = crypto.createHmac('sha256', Buffer.from(opts.creds.secret, 'hex'))
          .update(Buffer.concat([nonce, Buffer.from(fp, 'hex'), MAC_CONTEXT]))
          .digest('hex');
        sock.write(encodeLine({ t: 'auth', mac }));
        m = await next();
      }
      if (m.t === 'denied') throw new LinkError('E_DENIED', String(m.reason ?? 'The host refused the connection.'));
      if (m.t !== 'ready') throw new LinkError('E_HANDSHAKE', 'Unexpected answer from the host.');
      const welcome: Welcome = {
        role: m.role === 'control' ? 'control' : 'view',
        conn: Number(m.conn ?? 0),
        host: (m.host && typeof m.host === 'object' ? m.host : {}) as HostInfo,
        paired,
      };
      if (done) return;
      done = true;
      clearTimeout(timer);
      sock.removeAllListeners('data');
      resolve(RemoteLink.adopt(sock, welcome, dec, queue.splice(0)));
    })().catch((e) => fail(e instanceof LinkError ? e : new LinkError('E_HANDSHAKE', String((e as Error).message ?? e))));
  });
}
