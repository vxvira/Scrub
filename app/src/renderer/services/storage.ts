// localStorage wrapper for workbench state (layout sizes, recent folders, open tabs). Settings live in scrub.toml, not here.

/** State that belongs to a workspace, so a window working on a host keeps its own (the paths mean different files). */
const WORKSPACE_KEYS = /^(recent|lastFolder|mru|datasets|session\b)/;

export class StorageService {
  private readonly prefix = 'scrub.';
  private readonly scope: string;

  /** `hostId`: set while the window works on a host (docs/SYNC.md); workspace state is kept per host. */
  constructor(hostId: string | null = null) {
    this.scope = hostId ? `host.${hostId}.` : '';
  }

  private k(key: string): string {
    return this.prefix + (this.scope && WORKSPACE_KEYS.test(key) ? this.scope : '') + key;
  }

  get<T>(key: string, fallback: T): T {
    try {
      const raw = localStorage.getItem(this.k(key));
      return raw === null ? fallback : (JSON.parse(raw) as T);
    } catch {
      return fallback;
    }
  }

  set(key: string, value: unknown): void {
    try {
      localStorage.setItem(this.k(key), JSON.stringify(value));
    } catch (e) {
      console.warn('[scrub] storage write failed', key, e);
    }
  }

  remove(key: string): void {
    try { localStorage.removeItem(this.k(key)); } catch { /* ignore */ }
  }
}
