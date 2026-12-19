// Registry of the notebook sessions that are open, so the Variables and Datasets views can follow the active notebook.

import { Emitter } from '../../lib/disposable.ts';

/** Result of a throwaway program run in a session (outside any cell). */
export interface ScratchResult {
  ok: boolean;
  outputs: Array<{ kind: string; file?: string; title?: string; name?: string; text?: string }>;
  /** stdout and stderr text. */
  text: string;
  error?: string;
}

export interface SessionInfo {
  /** Sidecar session id. */
  id: string;
  /** Notebook path. */
  path: string;
  /** Runs `text` in the session (queued behind running cells). Provided by the notebook that owns the session. */
  scratch?: (text: string) => Promise<ScratchResult>;
}

class SessionRegistry {
  private sessions = new Map<string, SessionInfo>();
  private activeId: string | null = null;
  readonly onDidChange = new Emitter<void>();
  /** A run in `id` finished (variables may have changed). */
  readonly onDidRun = new Emitter<string>();

  add(info: SessionInfo): void {
    this.sessions.set(info.id, info);
    this.onDidChange.fire();
  }

  remove(id: string): void {
    this.sessions.delete(id);
    if (this.activeId === id) this.activeId = null;
    this.onDidChange.fire();
  }

  /** A notebook became the active editor. Other kinds of editors do not change the active session. */
  setActivePath(path: string | null): void {
    const found = path ? [...this.sessions.values()].find((s) => s.path === path) : undefined;
    if (found && found.id !== this.activeId) { this.activeId = found.id; this.onDidChange.fire(); }
  }

  /** The session of the last active notebook, else the most recently opened one. */
  get active(): SessionInfo | null {
    if (this.activeId && this.sessions.has(this.activeId)) return this.sessions.get(this.activeId)!;
    const all = [...this.sessions.values()];
    return all.length ? all[all.length - 1]! : null;
  }

  runFinished(id: string): void {
    this.onDidRun.fire(id);
  }

  list(): SessionInfo[] {
    return [...this.sessions.values()];
  }
}

export const sessions = new SessionRegistry();
