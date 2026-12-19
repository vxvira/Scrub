// IPC channel names and envelope helpers shared by main, preload and tests. Erasable TypeScript only.

export const CH = {
  rpc: 'scrub:rpc',
  event: 'scrub:event',
  fs: 'scrub:fs',
  dialogOpen: 'scrub:dialog:open',
  dialogSave: 'scrub:dialog:save',
  showItem: 'scrub:shell:show-item',
  openExternal: 'scrub:shell:open-external',
  appInfo: 'scrub:app:info',
  winControl: 'scrub:window:control',
  winAction: 'scrub:window:action',
  closeHandler: 'scrub:window:close-handler',
} as const;

export interface ErrInfo {
  code: string;
  message: string;
  hint?: string;
}

export type Envelope<T> = { ok: true; value: T } | { ok: false; error: ErrInfo };

export function ok<T>(value: T): Envelope<T> {
  return { ok: true, value };
}

export function fail(e: unknown, fallbackCode = 'E_INTERNAL'): Envelope<never> {
  return { ok: false, error: toErrInfo(e, fallbackCode) };
}

export function toErrInfo(e: unknown, fallbackCode = 'E_INTERNAL'): ErrInfo {
  if (e && typeof e === 'object') {
    const o = e as { code?: unknown; message?: unknown; hint?: unknown };
    const info: ErrInfo = {
      code: typeof o.code === 'string' && o.code ? o.code : fallbackCode,
      message: typeof o.message === 'string' ? o.message : String(e),
    };
    if (typeof o.hint === 'string' && o.hint) info.hint = o.hint;
    return info;
  }
  return { code: fallbackCode, message: String(e) };
}

/** Error type thrown by the preload bridge (and used by tests). */
export class ScrubError extends Error {
  code: string;
  hint?: string;
  constructor(info: ErrInfo) {
    super(info.message);
    this.name = 'ScrubError';
    this.code = info.code;
    if (info.hint) this.hint = info.hint;
  }
}

export type SidecarState = 'stopped' | 'starting' | 'ready' | 'restarting' | 'failed';

export interface SidecarStateEvent {
  state: SidecarState;
  message?: string;
  /** Restart attempt counter while `restarting`. */
  attempt?: number;
  /** Whether the sidecar is the mock one. */
  mock?: boolean;
  /** `hello` result once ready. */
  hello?: unknown;
}

/** An absolute path check that does not depend on the host platform being the running one. */
export function isAbsolutePathLike(p: unknown): p is string {
  if (typeof p !== 'string' || p.length === 0 || p.includes('\0')) return false;
  if (/^[A-Za-z]:[\\/]/.test(p)) return true; // C:\ or C:/
  if (/^\\\\[^\\/]/.test(p)) return true; // UNC
  if (p.startsWith('/') && !p.startsWith('//')) return true; // posix absolute
  return false;
}
