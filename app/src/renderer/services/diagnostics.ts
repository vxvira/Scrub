// Aggregated diagnostics: editor diagnostics (source "editor"), compile errors of runs (source "run").
// Monaco markers are derived from this service by monaco/diagnostics.ts; the Problems panel reads it directly.

import { Emitter } from '../lib/disposable.ts';
import { pathKey } from '../lib/paths.ts';
import { bus } from '../api.ts';

export interface Diag {
  line: number;
  col: number;
  endLine: number;
  endCol: number;
  severity: 'error' | 'warning' | 'info';
  code: string;
  message: string;
  hint?: string;
}

export interface DiagEntry {
  path: string;
  source: string;
  diag: Diag;
}

export interface Counts {
  errors: number;
  warnings: number;
  infos: number;
}

export class DiagnosticsService {
  readonly onDidChange = new Emitter<string | null>();
  /** source -> pathKey -> {path, diags} */
  private store = new Map<string, Map<string, { path: string; diags: Diag[] }>>();
  private cache: DiagEntry[] | null = null;

  set(source: string, path: string, diags: Diag[]): void {
    let bySource = this.store.get(source);
    if (!bySource) { bySource = new Map(); this.store.set(source, bySource); }
    const key = pathKey(path);
    if (diags.length === 0) {
      if (!bySource.delete(key)) return;
    } else {
      bySource.set(key, { path, diags });
    }
    this.changed(path);
  }

  clear(source: string, path?: string): void {
    const bySource = this.store.get(source);
    if (!bySource) return;
    if (path) {
      if (bySource.delete(pathKey(path))) this.changed(path);
    } else if (bySource.size > 0) {
      bySource.clear();
      this.changed(null);
    }
  }

  forPath(path: string): DiagEntry[] {
    const key = pathKey(path);
    const out: DiagEntry[] = [];
    for (const [source, m] of this.store) {
      const e = m.get(key);
      if (e) for (const diag of e.diags) out.push({ path: e.path, source, diag });
    }
    return out;
  }

  all(): DiagEntry[] {
    if (this.cache) return this.cache;
    const out: DiagEntry[] = [];
    for (const [source, m] of this.store) {
      for (const e of m.values()) for (const diag of e.diags) out.push({ path: e.path, source, diag });
    }
    const rank = { error: 0, warning: 1, info: 2 } as const;
    out.sort((a, b) => a.path.localeCompare(b.path) || rank[a.diag.severity] - rank[b.diag.severity] || a.diag.line - b.diag.line || a.diag.col - b.diag.col);
    this.cache = out;
    return out;
  }

  counts(): Counts {
    const c: Counts = { errors: 0, warnings: 0, infos: 0 };
    for (const e of this.all()) {
      if (e.diag.severity === 'error') c.errors++;
      else if (e.diag.severity === 'warning') c.warnings++;
      else c.infos++;
    }
    return c;
  }

  private changed(path: string | null): void {
    this.cache = null;
    this.onDidChange.fire(path);
    bus.emit('diagnostics.changed', { path });
  }
}
