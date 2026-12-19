// localStorage wrapper for workbench state (layout sizes, recent folders, open tabs). Settings live in scrub.toml, not here.

export class StorageService {
  private readonly prefix = 'scrub.';

  get<T>(key: string, fallback: T): T {
    try {
      const raw = localStorage.getItem(this.prefix + key);
      return raw === null ? fallback : (JSON.parse(raw) as T);
    } catch {
      return fallback;
    }
  }

  set(key: string, value: unknown): void {
    try {
      localStorage.setItem(this.prefix + key, JSON.stringify(value));
    } catch (e) {
      console.warn('[scrub] storage write failed', key, e);
    }
  }

  remove(key: string): void {
    try { localStorage.removeItem(this.prefix + key); } catch { /* ignore */ }
  }
}
