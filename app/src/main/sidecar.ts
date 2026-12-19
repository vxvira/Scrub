// Manages the `scrub serve` child process: NDJSON framing, request/response matching, event fan-out,
// crash recovery with backoff and a graceful stop. See docs/PROTOCOL.md.

import { spawn, spawnSync, type ChildProcess } from 'node:child_process';
import { EventEmitter } from 'node:events';
import { NdjsonDecoder, encodeLine, parseLine } from '../shared/ndjson.ts';
import { ScrubError, type SidecarState, type SidecarStateEvent } from '../shared/ipc.ts';
import type { SidecarLaunch } from './paths.ts';

interface Pending {
  method: string;
  resolve: (v: unknown) => void;
  reject: (e: Error) => void;
}

export interface SidecarOptions {
  /** Resolves the launch command each time (the binary may have been rebuilt between restarts). */
  resolve: () => { launch: SidecarLaunch | null; error?: string };
  /** Restarts allowed inside `crashWindowMs` before giving up. */
  maxCrashes?: number;
  crashWindowMs?: number;
  helloTimeoutMs?: number;
}

const STDERR_TAIL_LINES = 40;

export class Sidecar extends EventEmitter {
  state: SidecarState = 'stopped';
  hello: unknown = null;
  mock = false;

  private child: ChildProcess | null = null;
  private pending = new Map<number, Pending>();
  private nextId = 1;
  private decoder = new NdjsonDecoder();
  private crashTimes: number[] = [];
  private restartTimer: NodeJS.Timeout | null = null;
  private helloTimer: NodeJS.Timeout | null = null;
  private stopping = false;
  private attempt = 0;
  private readonly stderrTail: string[] = [];
  private stderrPartial = '';
  private readyWaiters: Array<{ resolve: () => void; reject: (e: Error) => void; timer: NodeJS.Timeout }> = [];
  private readonly opts: Required<SidecarOptions>;

  constructor(opts: SidecarOptions) {
    super();
    this.opts = { maxCrashes: 5, crashWindowMs: 60_000, helloTimeoutMs: 20_000, ...opts };
  }

  /** Starts (or restarts after `failed`/`stopped`). Safe to call repeatedly. */
  start(): void {
    if (this.child) return;
    this.stopping = false;
    this.clearRestartTimer();
    const r = this.opts.resolve();
    if (!r.launch) {
      this.setState('failed', r.error ?? 'scrub engine not found');
      return;
    }
    this.mock = r.launch.kind === 'mock';
    this.setState(this.attempt > 0 ? 'restarting' : 'starting', undefined);
    let child: ChildProcess;
    try {
      child = spawn(r.launch.command, r.launch.args, {
        stdio: ['pipe', 'pipe', 'pipe'],
        windowsHide: true,
        env: { ...process.env, ...r.launch.env },
      });
    } catch (e) {
      this.setState('failed', `cannot start ${r.launch.label}: ${(e as Error).message}`);
      return;
    }
    this.child = child;
    this.decoder = new NdjsonDecoder();
    this.stderrPartial = '';

    child.stdout!.on('data', (chunk: Buffer) => {
      for (const line of this.decoder.push(chunk)) this.onLine(line);
    });
    child.stderr!.on('data', (chunk: Buffer) => this.onStderr(chunk.toString('utf8')));
    child.stdin!.on('error', () => { /* the exit handler reports the crash */ });
    child.on('error', (e) => {
      // spawn failure (ENOENT, EACCES): 'exit' is not emitted in that case.
      if (this.child === child) {
        this.child = null;
        this.onDown(`cannot start ${r.launch!.label}: ${e.message}`);
      }
    });
    child.on('exit', (code, signal) => {
      if (this.child !== child) return;
      this.child = null;
      this.onDown(`scrub engine exited (${signal ?? 'code ' + String(code)})`);
    });

    // Handshake. Also proves the process speaks the protocol.
    this.helloTimer = setTimeout(() => {
      if (this.state !== 'ready' && this.child === child) {
        this.onStderr(`[app] no hello answer after ${this.opts.helloTimeoutMs} ms, killing the engine\n`);
        this.killChild(child);
      }
    }, this.opts.helloTimeoutMs);
    this.rawRequest('hello', {}).then(
      (hello) => {
        if (this.child !== child) return;
        clearTimeout(this.helloTimer!);
        this.hello = hello;
        this.attempt = 0;
        this.setState('ready', undefined);
        for (const w of this.readyWaiters.splice(0)) { clearTimeout(w.timer); w.resolve(); }
      },
      () => { /* surfaces through onDown */ },
    );
  }

  /** Sends a request. Waits for the sidecar to be ready when it is starting or restarting. */
  async request(method: string, params: unknown): Promise<unknown> {
    if (this.state === 'failed' || this.state === 'stopped') {
      throw new ScrubError({
        code: 'E_SIDECAR_DOWN',
        message: `The scrub engine is not running (${this.lastMessage ?? this.state}).`,
        hint: 'Use "Restart Engine" to start it again.',
      });
    }
    if (this.state !== 'ready') await this.whenReady(20_000);
    return this.rawRequest(method, params);
  }

  /** Stops the process (if any) and starts a fresh one. */
  async restart(): Promise<void> {
    this.attempt = 0;
    this.crashTimes = [];
    await this.stop();
    this.start();
  }

  /** Graceful stop: closes stdin (the sidecar exits on EOF), then kills after a grace period. */
  async stop(graceMs = 1500): Promise<void> {
    this.stopping = true;
    this.clearRestartTimer();
    if (this.helloTimer) clearTimeout(this.helloTimer);
    const child = this.child;
    if (!child) {
      this.setState('stopped', undefined);
      this.failPending(new ScrubError({ code: 'E_SIDECAR_DOWN', message: 'The scrub engine was stopped.' }));
      return;
    }
    await new Promise<void>((resolve) => {
      const t = setTimeout(() => { this.killChild(child); }, graceMs);
      child.once('exit', () => { clearTimeout(t); resolve(); });
      try { child.stdin!.end(); } catch { this.killChild(child); }
    });
    this.child = null;
    this.setState('stopped', undefined);
    this.failPending(new ScrubError({ code: 'E_SIDECAR_DOWN', message: 'The scrub engine was stopped.' }));
  }

  get lastMessage(): string | undefined {
    return this.lastStateMessage;
  }

  recentStderr(): string {
    return this.stderrTail.join('\n');
  }

  stateEvent(): SidecarStateEvent {
    const ev: SidecarStateEvent = { state: this.state, mock: this.mock };
    if (this.lastStateMessage) ev.message = this.lastStateMessage;
    if (this.attempt) ev.attempt = this.attempt;
    if (this.state === 'ready') ev.hello = this.hello;
    return ev;
  }

  // ------------------------------------------------------------------------------------------

  private lastStateMessage: string | undefined;

  private setState(state: SidecarState, message: string | undefined): void {
    this.state = state;
    this.lastStateMessage = message;
    this.emit('state', this.stateEvent());
  }

  private rawRequest(method: string, params: unknown): Promise<unknown> {
    const child = this.child;
    if (!child || !child.stdin || child.stdin.destroyed) {
      return Promise.reject(new ScrubError({ code: 'E_SIDECAR_DOWN', message: 'The scrub engine is not running.' }));
    }
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      this.pending.set(id, { method, resolve, reject });
      child.stdin!.write(encodeLine({ id, method, params: params ?? {} }), (err) => {
        if (err && this.pending.delete(id)) {
          reject(new ScrubError({ code: 'E_SIDECAR_DOWN', message: `Write to the scrub engine failed: ${err.message}` }));
        }
      });
    });
  }

  private onLine(line: string): void {
    const m = parseLine(line);
    switch (m.kind) {
      case 'response': {
        const p = this.pending.get(m.id);
        if (p) { this.pending.delete(m.id); p.resolve(m.result); }
        break;
      }
      case 'error': {
        const p = this.pending.get(m.id);
        if (p) { this.pending.delete(m.id); p.reject(new ScrubError(m.error)); }
        break;
      }
      case 'event':
        this.emit('event', m.event, m.params);
        break;
      case 'invalid':
        this.onStderr(`[app] ignored malformed line from the engine: ${m.reason}: ${m.line}\n`);
        break;
    }
  }

  private onStderr(text: string): void {
    const parts = (this.stderrPartial + text).split(/\r?\n/);
    this.stderrPartial = parts.pop() ?? '';
    for (const p of parts) {
      if (!p) continue;
      this.stderrTail.push(p);
      if (this.stderrTail.length > STDERR_TAIL_LINES) this.stderrTail.shift();
      this.emit('stderr', p);
    }
  }

  private onDown(reason: string): void {
    if (this.helloTimer) clearTimeout(this.helloTimer);
    if (this.stderrPartial) { this.stderrTail.push(this.stderrPartial); this.stderrPartial = ''; }
    const tail = this.stderrTail.slice(-6).join('\n');
    const message = tail ? `${reason}\n${tail}` : reason;
    this.failPending(new ScrubError({ code: 'E_SIDECAR_CRASH', message: `The scrub engine stopped while handling a request (${reason}).` }));
    if (this.stopping) { this.setState('stopped', undefined); return; }

    const now = Date.now();
    this.crashTimes = this.crashTimes.filter((t) => now - t < this.opts.crashWindowMs);
    this.crashTimes.push(now);
    if (this.crashTimes.length > this.opts.maxCrashes) {
      this.setState('failed', `${message}\nGave up after ${this.crashTimes.length} crashes in ${Math.round(this.opts.crashWindowMs / 1000)} s.`);
      for (const w of this.readyWaiters.splice(0)) { clearTimeout(w.timer); w.reject(new ScrubError({ code: 'E_SIDECAR_DOWN', message })); }
      return;
    }
    this.attempt = this.crashTimes.length;
    const delay = Math.min(250 * 2 ** (this.attempt - 1), 8000);
    this.setState('restarting', `${message}\nRestarting in ${delay} ms (attempt ${this.attempt}).`);
    this.restartTimer = setTimeout(() => { this.restartTimer = null; this.start(); }, delay);
  }

  private whenReady(timeoutMs: number): Promise<void> {
    if (this.state === 'ready') return Promise.resolve();
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        const i = this.readyWaiters.findIndex((w) => w.timer === timer);
        if (i >= 0) this.readyWaiters.splice(i, 1);
        reject(new ScrubError({ code: 'E_SIDECAR_DOWN', message: 'Timed out waiting for the scrub engine to start.' }));
      }, timeoutMs);
      this.readyWaiters.push({ resolve, reject, timer });
    });
  }

  private failPending(err: Error): void {
    const all = [...this.pending.values()];
    this.pending.clear();
    for (const p of all) p.reject(err);
  }

  private clearRestartTimer(): void {
    if (this.restartTimer) { clearTimeout(this.restartTimer); this.restartTimer = null; }
  }

  private killChild(child: ChildProcess): void {
    if (child.exitCode !== null || child.killed || child.pid === undefined) return;
    if (process.platform === 'win32') {
      // The sidecar owns shells (pty); take the tree down with it.
      spawnSync('taskkill', ['/pid', String(child.pid), '/T', '/F'], { windowsHide: true });
    } else {
      child.kill('SIGKILL');
    }
  }
}
