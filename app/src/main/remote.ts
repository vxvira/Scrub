// Which engine the window talks to. Normally the local sidecar; after "Connect to Host" every engine call, every file
// operation, file watch and terminal goes to a Scrub host on another machine (docs/SYNC.md), so this device is only an
// editor and viewer. Electron-free (credential encryption is injected) so node:test can drive it.

import { EventEmitter } from 'node:events';
import fs from 'node:fs';
import path from 'node:path';
import { LinkError, RemoteLink, type Credentials, type HostInfo, type PairLink, type Role } from './remote-link.ts';

export { LinkError, parsePairLink, type PairLink, type Role } from './remote-link.ts';

export interface SavedHost {
  id: string;
  name: string;
  hosts: string[];
  port: number;
  fp: string;
  device: string;
  /** `enc:<base64>` (OS keychain through Electron safeStorage) or `plain:<hex>` when that is unavailable. */
  secret: string;
  role: Role;
  lastUsed: number;
}

export interface HostSummary {
  id: string;
  name: string;
  hosts: string[];
  port: number;
  role: Role;
  lastUsed: number;
}

export type SyncState =
  | { state: 'local' }
  | { state: 'connecting'; hostId: string; name: string }
  | { state: 'connected'; hostId: string; name: string; role: Role; info: HostInfo }
  | { state: 'reconnecting'; hostId: string; name: string; role: Role; info: HostInfo; attempt: number; message: string };

export interface Crypt {
  encrypt(plain: string): string | null;
  decrypt(blob: string): string | null;
}

export const plainCrypt: Crypt = { encrypt: () => null, decrypt: () => null };

interface StoreFile {
  hosts: SavedHost[];
  /** Host to connect to when the app starts (set by connecting, cleared by disconnecting). */
  auto: string | null;
  deviceName?: string;
}

export class HostStore {
  private readonly file: string;
  private readonly crypt: Crypt;
  private data: StoreFile = { hosts: [], auto: null };

  constructor(file: string, crypt: Crypt = plainCrypt) {
    this.file = file;
    this.crypt = crypt;
    try {
      const v = JSON.parse(fs.readFileSync(file, 'utf8')) as Partial<StoreFile>;
      this.data = { hosts: Array.isArray(v.hosts) ? v.hosts : [], auto: typeof v.auto === 'string' ? v.auto : null, ...(typeof v.deviceName === 'string' ? { deviceName: v.deviceName } : {}) };
    } catch { /* first start */ }
  }

  private persist(): void {
    fs.mkdirSync(path.dirname(this.file), { recursive: true });
    const tmp = `${this.file}.tmp`;
    fs.writeFileSync(tmp, JSON.stringify(this.data, null, 2), { mode: 0o600 });
    fs.renameSync(tmp, this.file);
  }

  list(): HostSummary[] {
    return this.data.hosts
      .map((h) => ({ id: h.id, name: h.name, hosts: h.hosts, port: h.port, role: h.role, lastUsed: h.lastUsed }))
      .sort((a, b) => b.lastUsed - a.lastUsed);
  }

  get(id: string): SavedHost | undefined {
    return this.data.hosts.find((h) => h.id === id);
  }

  credentials(h: SavedHost): Credentials | null {
    let secret: string | null = null;
    if (h.secret.startsWith('enc:')) secret = this.crypt.decrypt(h.secret.slice(4));
    else if (h.secret.startsWith('plain:')) secret = h.secret.slice(6);
    return secret ? { device: h.device, secret } : null;
  }

  save(link: PairLink, creds: Credentials, name: string, role: Role): SavedHost {
    const id = link.fp.slice(0, 16);
    const sealed = this.crypt.encrypt(creds.secret);
    const h: SavedHost = {
      id, name: name || link.name || link.hosts[0] || 'host', hosts: link.hosts, port: link.port, fp: link.fp,
      device: creds.device, secret: sealed ? `enc:${sealed}` : `plain:${creds.secret}`, role, lastUsed: Date.now(),
    };
    this.data.hosts = [...this.data.hosts.filter((x) => x.id !== id), h];
    this.persist();
    return h;
  }

  touch(id: string, role?: Role): void {
    const h = this.get(id);
    if (!h) return;
    h.lastUsed = Date.now();
    if (role) h.role = role;
    this.persist();
  }

  forget(id: string): void {
    this.data.hosts = this.data.hosts.filter((h) => h.id !== id);
    if (this.data.auto === id) this.data.auto = null;
    this.persist();
  }

  get auto(): string | null {
    return this.data.auto;
  }

  setAuto(id: string | null): void {
    this.data.auto = id;
    this.persist();
  }

  get deviceName(): string | undefined {
    return this.data.deviceName;
  }

  setDeviceName(name: string): void {
    this.data.deviceName = name;
    this.persist();
  }
}

/** Methods that always run on this device even while connected to a host. */
const LOCAL_ONLY = /^(hello|format|config\.|catalog\.|docs\.|sidecar\.|sync\.|host\.)/;

export function runsLocally(method: string): boolean {
  return LOCAL_ONLY.test(method);
}

/** Events of the local engine that must not reach the window while a host is in charge. */
const LOCAL_EVENTS = /^(run\.|pty\.|file\.changed$|doc\.)/;

export function isLocalEngineEvent(name: string): boolean {
  return LOCAL_EVENTS.test(name);
}

const BACKOFF_MS = [1000, 2000, 4000, 8000, 15000];

export class RemoteBackend extends EventEmitter {
  private link: RemoteLink | null = null;
  private current: SyncState = { state: 'local' };
  private host: SavedHost | null = null;
  private info: HostInfo = {};
  private role: Role = 'view';
  private wanted = false;
  private retry: NodeJS.Timeout | null = null;
  private watches = new Map<number, string[]>();
  private nextWatch = 1;
  readonly store: HostStore;
  private readonly deviceName: () => string;

  constructor(store: HostStore, deviceName: () => string) {
    super();
    this.store = store;
    this.deviceName = deviceName;
  }

  get state(): SyncState {
    return this.current;
  }

  /** A host is in charge (connected, or connection lost and being re-established). */
  get active(): boolean {
    return this.current.state === 'connected' || this.current.state === 'reconnecting';
  }

  get roots(): string[] {
    return Array.isArray(this.info.roots) ? this.info.roots.filter((r): r is string => typeof r === 'string') : [];
  }

  private set(s: SyncState): void {
    this.current = s;
    this.emit('state', s);
  }

  /** First contact with a pairing link; the device is remembered on success. */
  async connectNew(link: PairLink): Promise<HostSummary> {
    if (!link.token) throw new LinkError('E_LINK', 'This link has no pairing token. Create a new one on the host.');
    this.assertIdle();
    this.set({ state: 'connecting', hostId: link.fp.slice(0, 16), name: link.name || link.hosts[0] || 'host' });
    let l: RemoteLink;
    try {
      l = await RemoteLink.connect({ hosts: link.hosts, port: link.port, fp: link.fp, name: this.deviceName(), pairToken: link.token });
    } catch (e) {
      this.set({ state: 'local' });
      throw e;
    }
    if (!l.welcome.paired) {
      l.close();
      this.set({ state: 'local' });
      throw new LinkError('E_HANDSHAKE', 'The host accepted the link but sent no credentials.');
    }
    const hostName = typeof l.welcome.host.name === 'string' && l.welcome.host.name ? l.welcome.host.name : link.name;
    const saved = this.store.save(link, l.welcome.paired, hostName, l.welcome.role);
    this.store.setAuto(saved.id);
    this.adopt(l, saved);
    return this.summary(saved);
  }

  async connectSaved(id: string): Promise<HostSummary> {
    this.assertIdle();
    const h = this.store.get(id);
    if (!h) throw new LinkError('E_HOST', 'That host is not in the list of paired hosts.');
    const creds = this.store.credentials(h);
    if (!creds) throw new LinkError('E_AUTH', 'The saved credentials for this host cannot be read on this device any more. Pair again with a new link.');
    this.set({ state: 'connecting', hostId: h.id, name: h.name });
    let l: RemoteLink;
    try {
      l = await RemoteLink.connect({ hosts: h.hosts, port: h.port, fp: h.fp, name: this.deviceName(), creds });
    } catch (e) {
      this.set({ state: 'local' });
      if (e instanceof LinkError && e.code === 'E_DENIED') this.store.forget(h.id);
      throw e;
    }
    this.store.touch(h.id, l.welcome.role);
    this.store.setAuto(h.id);
    this.adopt(l, h);
    return this.summary(h);
  }

  private summary(h: SavedHost): HostSummary {
    return { id: h.id, name: h.name, hosts: h.hosts, port: h.port, role: this.role, lastUsed: h.lastUsed };
  }

  private assertIdle(): void {
    if (this.current.state !== 'local') throw new LinkError('E_BUSY', 'Already connected to a host. Disconnect first.');
  }

  private adopt(l: RemoteLink, h: SavedHost): void {
    this.link = l;
    this.host = h;
    this.info = l.welcome.host;
    this.role = l.welcome.role;
    this.wanted = true;
    l.on('event', (name: string, params: unknown) => this.emit('event', name, params));
    l.on('close', () => this.lost(l));
    this.set({ state: 'connected', hostId: h.id, name: h.name, role: this.role, info: this.info });
    void this.syncWatches();
  }

  /** The user ended the session: the window goes back to the local engine. */
  disconnect(forget = false): void {
    this.wanted = false;
    if (this.retry) { clearTimeout(this.retry); this.retry = null; }
    const l = this.link;
    this.link = null;
    const id = this.host?.id ?? null;
    this.host = null;
    this.watches.clear();
    l?.close();
    this.store.setAuto(null);
    if (forget && id) this.store.forget(id);
    this.set({ state: 'local' });
  }

  private lost(l: RemoteLink): void {
    if (this.link !== l || !this.wanted || !this.host) return;
    this.link = null;
    this.reconnect(0, 'The connection to the host was lost.');
  }

  private reconnect(attempt: number, message: string): void {
    const h = this.host;
    if (!h || !this.wanted) return;
    this.set({ state: 'reconnecting', hostId: h.id, name: h.name, role: this.role, info: this.info, attempt: attempt + 1, message });
    const wait = BACKOFF_MS[Math.min(attempt, BACKOFF_MS.length - 1)]!;
    this.retry = setTimeout(() => {
      this.retry = null;
      void this.tryReconnect(attempt);
    }, wait);
    this.retry.unref?.();
  }

  private async tryReconnect(attempt: number): Promise<void> {
    const h = this.host;
    if (!h || !this.wanted) return;
    const creds = this.store.credentials(h);
    if (!creds) { this.revoked('The saved credentials cannot be read any more.'); return; }
    try {
      const l = await RemoteLink.connect({ hosts: h.hosts, port: h.port, fp: h.fp, name: this.deviceName(), creds });
      if (!this.wanted) { l.close(); return; }
      this.link = l;
      this.info = l.welcome.host;
      this.role = l.welcome.role;
      l.on('event', (name: string, params: unknown) => this.emit('event', name, params));
      l.on('close', () => this.lost(l));
      this.set({ state: 'connected', hostId: h.id, name: h.name, role: this.role, info: this.info });
      void this.syncWatches();
    } catch (e) {
      if (e instanceof LinkError && (e.code === 'E_DENIED' || e.code === 'E_CERT')) {
        this.revoked(e.message);
        return;
      }
      this.reconnect(attempt + 1, (e as Error).message);
    }
  }

  private revoked(message: string): void {
    const h = this.host;
    this.disconnect(false);
    if (h) this.store.forget(h.id);
    this.emit('revoked', message);
  }

  async request<T = unknown>(method: string, params: unknown, timeoutMs?: number): Promise<T> {
    const l = this.link;
    if (!l || !l.isOpen) throw new LinkError('E_DISCONNECTED', 'Not connected to the host right now. Reconnecting...');
    return l.request<T>(method, params, timeoutMs);
  }

  // ---- files on the host (the shapes of window.scrub.fs, see fs-api.ts) ---------------------------------------------

  async fs(op: string, args: unknown[]): Promise<unknown> {
    const a = args;
    switch (op) {
      case 'readFile': {
        const [p, encoding, opts] = a as [string, 'utf8' | null | undefined, { maxBytes?: number; limit?: number; offset?: number } | undefined];
        const r = await this.request<{ encoding: string; data: string }>('fs.readFile', { path: p, ...(encoding === 'utf8' ? { encoding: 'utf8' } : {}), ...(opts?.maxBytes !== undefined ? { maxBytes: opts.maxBytes } : {}), ...(opts?.limit !== undefined ? { limit: opts.limit } : {}), ...(opts?.offset ? { offset: opts.offset } : {}) });
        return r.encoding === 'utf8' ? r.data : new Uint8Array(Buffer.from(r.data, 'base64'));
      }
      case 'writeFile': {
        const [p, data] = a as [string, string | Uint8Array];
        await this.request('fs.writeFile', typeof data === 'string' ? { path: p, text: data } : { path: p, base64: Buffer.from(data).toString('base64') });
        return undefined;
      }
      case 'readDir': return this.request('fs.readDir', { path: a[0] });
      case 'stat': return this.request('fs.stat', { path: a[0] });
      case 'mkdir': await this.request('fs.mkdir', { path: a[0], recursive: (a[1] as { recursive?: boolean } | undefined)?.recursive === true }); return undefined;
      case 'rename': await this.request('fs.rename', { from: a[0], to: a[1] }); return undefined;
      case 'copy': await this.request('fs.copy', { from: a[0], to: a[1] }); return undefined;
      case 'remove': {
        const o = (a[1] ?? {}) as { recursive?: boolean; trash?: boolean };
        await this.request('fs.remove', { path: a[0], ...(o.recursive !== undefined ? { recursive: o.recursive } : {}), ...(o.trash !== undefined ? { trash: o.trash } : {}) });
        return undefined;
      }
      case 'watch': {
        const id = this.nextWatch++;
        this.watches.set(id, (Array.isArray(a[0]) ? a[0] : []).filter((x): x is string => typeof x === 'string'));
        await this.syncWatches();
        return id;
      }
      case 'unwatch':
        this.watches.delete(Number(a[0]));
        await this.syncWatches();
        return undefined;
      default:
        throw new LinkError('E_FS', `unknown file operation '${op}'`);
    }
  }

  /** One watcher on the host covers every folder any part of the window watches. */
  private async syncWatches(): Promise<void> {
    if (!this.link?.isOpen) return;
    const all = [...new Set([...this.watches.values()].flat())];
    try {
      await this.request('file.watch', { paths: all, replace: true });
    } catch { /* the next change retries; a lost link is handled by reconnect */ }
  }

  /** Tests only: cuts the connection as a network failure would (the backend then reconnects by itself). */
  dropLinkForTest(): void {
    this.link?.close();
  }

  closeAll(): void {
    this.wanted = false;
    if (this.retry) clearTimeout(this.retry);
    this.link?.close();
    this.link = null;
  }
}
