// Shared state of the Docs views: the search index (built once from the catalog, rebuilt when it reloads), and requests
// from commands ("search for this", "look up that word") to whichever Docs view is on screen.

import { Emitter } from '../../lib/disposable.ts';
import { api, svc } from '../host.ts';
import type { Catalog } from '../../../lib/search/types.ts';
import { DocsIndex } from './docs-model.ts';

export interface DocsRequest {
  query: string;
  /** Show the entry that exactly matches `query` first (F1 on a word). */
  exact: boolean;
}

export interface DocsTarget {
  focusSearch(): void;
  apply(req: DocsRequest): void;
}

class DocsService {
  private ix: DocsIndex | null = null;
  private source: Catalog | null = null;
  private loading: Promise<DocsIndex | null> | null = null;
  readonly onDidChangeIndex = new Emitter<DocsIndex | null>();
  private targets = new Set<DocsTarget>();
  private pending: DocsRequest | null = null;

  /** The index, loading the catalog first when needed. Null when the engine could not deliver one. */
  index(): Promise<DocsIndex | null> {
    const cat = svc().catalog.catalog;
    if (cat && this.ix && this.source === cat) return Promise.resolve(this.ix);
    if (cat) return Promise.resolve(this.build(cat));
    if (this.loading) return this.loading;
    this.loading = svc().catalog.load().then(() => {
      const c = svc().catalog.catalog;
      return c ? this.build(c) : null;
    }).finally(() => { this.loading = null; });
    return this.loading;
  }

  private build(cat: Catalog): DocsIndex {
    this.ix = new DocsIndex(cat);
    this.source = cat;
    this.onDidChangeIndex.fire(this.ix);
    return this.ix;
  }

  /** Re-reads the catalog from the engine (`catalog.export`) and rebuilds the index. */
  async refresh(): Promise<DocsIndex | null> {
    this.ix = null;
    this.source = null;
    // CatalogService.load() reads catalog.export again and fires `catalog.loaded`
    await svc().catalog.load();
    return this.index();
  }

  currentIndex(): DocsIndex | null {
    return this.ix;
  }

  registerTarget(t: DocsTarget): { dispose(): void } {
    this.targets.add(t);
    const req = this.pending;
    if (req) { this.pending = null; queueMicrotask(() => t.apply(req)); }
    return { dispose: () => { this.targets.delete(t); } };
  }

  /** Opens the Docs sidebar view and focuses its search field, searching for `req.query` when given. */
  reveal(req: DocsRequest | null): void {
    const target = [...this.targets][0];
    if (req) this.pending = req;
    svc().layout.showSidebarView('docs', true);
    // the view renders lazily on first show: the target may appear a moment later
    window.setTimeout(() => {
      const t = [...this.targets][0];
      if (!t) return;
      if (this.pending) { const r = this.pending; this.pending = null; t.apply(r); }
      t.focusSearch();
    }, target ? 0 : 60);
  }
}

export const docsService = new DocsService();

/** Subscribes to catalog reloads (sidecar restarted) so open views rebuild. */
export function watchCatalog(onLoaded: () => void): { dispose(): void } {
  return api().bus.on('catalog.loaded', onLoaded);
}
