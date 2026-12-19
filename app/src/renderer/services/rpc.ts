// Typed access to the sidecar through window.scrub. Failures become ScrubError and (unless silent) a notification
// carrying the sidecar's message and hint. Also tracks the sidecar's state for the status bar and crash handling.

import type { SidecarStateEvent } from '../../shared/ipc.ts';
import { ScrubError } from '../../shared/ipc.ts';
import { bus, services } from '../api.ts';
import { toDisposable, type Disposable } from '../lib/disposable.ts';

export interface CallOptions {
  /** Do not show a notification on failure (the caller handles it). */
  silent?: boolean;
}

export function toScrubError(e: unknown): ScrubError {
  if (e instanceof ScrubError) return e;
  if (e && typeof e === 'object') {
    const o = e as { code?: unknown; message?: unknown; hint?: unknown };
    return new ScrubError({
      code: typeof o.code === 'string' ? o.code : 'E_UNKNOWN',
      message: typeof o.message === 'string' ? o.message : String(e),
      ...(typeof o.hint === 'string' ? { hint: o.hint } : {}),
    });
  }
  return new ScrubError({ code: 'E_UNKNOWN', message: String(e) });
}

export class RpcService {
  state: SidecarStateEvent = { state: 'starting' };
  private everReady = false;
  private lastNotified: string | null = null;

  /** Subscribes to the sidecar state stream and fetches the current state. */
  async init(): Promise<void> {
    window.scrub.on<SidecarStateEvent>('sidecar.state', (s) => this.onState(s));
    try {
      this.onState(await window.scrub.rpc<SidecarStateEvent>('sidecar.status'));
    } catch (e) {
      console.error('[scrub] sidecar.status failed', e);
    }
  }

  async call<T = any>(method: string, params: object = {}, opts: CallOptions = {}): Promise<T> {
    try {
      return await window.scrub.rpc<T>(method, params);
    } catch (e) {
      const err = toScrubError(e);
      if (!opts.silent) {
        services.notifications?.error(`${method}: ${err.message}`, { ...(err.hint ? { hint: err.hint } : {}), id: `rpc:${method}:${err.code}` });
      }
      throw err;
    }
  }

  /** Like call() but resolves to undefined on failure (after notifying unless silent). */
  async tryCall<T = any>(method: string, params: object = {}, opts: CallOptions = {}): Promise<T | undefined> {
    try {
      return await this.call<T>(method, params, opts);
    } catch {
      return undefined;
    }
  }

  on<T = any>(event: string, cb: (params: T) => void): Disposable {
    const off = window.scrub.on<T>(event, cb);
    return toDisposable(off);
  }

  isReady(): boolean {
    return this.state.state === 'ready';
  }

  async restart(): Promise<void> {
    await this.call('sidecar.restart');
  }

  private onState(s: SidecarStateEvent): void {
    const prev = this.state.state;
    this.state = s;
    services.contextKeys?.set('sidecarReady', s.state === 'ready');
    bus.emit('sidecar.state', s);
    if (s.state === 'ready') {
      if (this.everReady && prev !== 'ready') {
        services.notifications?.info('The scrub engine restarted. Terminals and notebook kernels were reset.', { id: 'sidecar:restarted', timeout: 6000 });
        bus.emit('sidecar.restarted', {});
      }
      this.everReady = true;
      this.lastNotified = null;
    } else if (s.state === 'failed' && this.lastNotified !== 'failed') {
      this.lastNotified = 'failed';
      services.notifications?.error(`The scrub engine is not running.\n${s.message ?? ''}`.trim(), {
        id: 'sidecar:failed',
        actions: [{ label: 'Restart', primary: true, run: () => void this.restart().catch(() => undefined) }],
      });
    } else if (s.state === 'restarting' && this.lastNotified !== 'restarting') {
      this.lastNotified = 'restarting';
      services.notifications?.warn(`The scrub engine crashed and is restarting.\n${s.message ?? ''}`.trim(), { id: 'sidecar:restarting' });
    }
  }
}
