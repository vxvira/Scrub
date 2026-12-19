// The Docs view: instant search with kind and category facets, result cards, a browsable category tree and the guide
// pages. One class serves the sidebar view and the editor tab.

import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { clear, debounce, h, icon } from '../../lib/dom.ts';
import type { CategoryNode, Kind } from '../../../lib/search/types.ts';
import { lastFocusedEditor, insertSnippet } from '../common/monaco.ts';
import { button } from '../common/ui.ts';
import { svc } from '../host.ts';
import { buildCard, type CardActions } from './card.ts';
import {
  categoryLabel, emptyFilters, hasFilters, kindLabel, toggle, type DocsIndex, type DocsResult, type Filters,
} from './docs-model.ts';
import { PageView } from './page-view.ts';
import { docsService, watchCatalog, type DocsRequest } from './service.ts';
import '../styles/base.css';
import '../styles/docs.css';

const MAX_RESULTS = 40;
const KIND_ORDER: Kind[] = ['pure', 'series', 'stream', 'const', 'keyword', 'page'];

export interface DocsViewOptions {
  /** True in the editor tab: wider layout. */
  wide?: boolean;
  /** Called when the view shows a page or a query (for tab titles). */
  onTitle?: (title: string) => void;
}

export class DocsView implements Disposable {
  readonly element: HTMLElement;
  private readonly store = new DisposableStore();
  private readonly input: HTMLInputElement;
  private readonly facets: HTMLElement;
  private readonly body: HTMLElement;
  private readonly crumbs: HTMLElement;
  private readonly page: PageView;
  private ix: DocsIndex | null = null;
  private filters: Filters = emptyFilters();
  private exact: string | null = null;
  private openPageId: string | null = null;
  private history: Array<{ id: string; anchor: string }> = [];
  private expanded = new Set<string>();
  private pendingAnchor = '';
  private disposed = false;
  private loadingMsg = 'Loading the function catalog...';
  private readonly opts: DocsViewOptions;

  constructor(opts: DocsViewOptions = {}) {
    this.opts = opts;
    this.input = h<HTMLInputElement>('input.fx-input', {
      type: 'search', placeholder: 'Search functions, formulas, constants, guides', 'aria-label': 'Search the documentation', spellcheck: 'false',
    });
    this.facets = h('div.fx-docs-facets.fx-hidden');
    this.crumbs = h('div.fx-docs-crumbs.fx-hidden');
    this.body = h('div.fx-docs-body', { tabindex: '-1' });
    const bar = h('div.fx-docs-bar', null, this.input,
      button({ icon: 'list-tree', title: 'Browse by category and guide', onclick: () => this.browse() }),
      button({ icon: 'refresh', title: 'Reload the catalog from the engine', onclick: () => void this.reload() }));
    this.element = h(`div.fx-docs${opts.wide ? '.fx-docs-editor' : ''}`, null, bar, this.facets, this.crumbs, this.body);
    this.page = new PageView({
      getPages: () => this.ix?.pages ?? [], navigate: (id, anchor) => this.showPage(id, anchor, true),
      insertPlain: (t) => this.insertPlain(t), notify: (m) => svc().notifications.info(m),
    });

    const run = debounce(() => this.onInput(), 30);
    this.input.addEventListener('input', run);
    this.store.addFn(() => run.cancel());
    this.input.addEventListener('keydown', (e) => this.onInputKey(e));
    this.body.addEventListener('keydown', (e) => this.onBodyKey(e));
    this.store.add(watchCatalog(() => void this.attach()));
    this.store.add(docsService.registerTarget({ focusSearch: () => { this.input.focus(); this.input.select(); }, apply: (r) => this.apply(r) }));
    void this.attach();
  }

  // ------------------------------------------------------------------ data

  private async attach(): Promise<void> {
    const ix = await docsService.index();
    if (this.disposed) return;
    this.ix = ix;
    if (!ix) this.loadingMsg = 'The function catalog is not available yet. Start the engine, then use Reload.';
    this.render();
  }

  private async reload(): Promise<void> {
    this.loadingMsg = 'Reloading the catalog...';
    this.ix = null;
    this.render();
    await docsService.refresh();
    await this.attach();
  }

  focusSearch(): void {
    this.input.focus();
    this.input.select();
  }

  /** Search for the text of a request; with `exact` the entry of that name is listed first. */
  apply(req: DocsRequest): void {
    this.openPageId = null;
    this.history = [];
    this.input.value = req.query;
    this.filters = { query: req.query, kinds: [], categories: [] };
    this.exact = req.exact ? req.query : null;
    this.render();
  }

  // ------------------------------------------------------------------ input

  private onInput(): void {
    this.openPageId = null;
    this.exact = null;
    this.filters = { ...this.filters, query: this.input.value };
    this.render();
  }

  private onInputKey(e: KeyboardEvent): void {
    if (e.key === 'ArrowDown') {
      const first = this.body.querySelector<HTMLElement>('.fx-card, .fx-tree-row');
      if (first) { e.preventDefault(); first.focus(); }
    } else if (e.key === 'Escape') {
      if (this.input.value || hasFilters(this.filters)) { e.preventDefault(); this.browse(); }
    } else if (e.key === 'Enter') {
      const first = this.body.querySelector<HTMLElement>('.fx-card');
      if (first) { e.preventDefault(); first.focus(); }
    }
  }

  private onBodyKey(e: KeyboardEvent): void {
    const t = e.target as HTMLElement;
    const items = [...this.body.querySelectorAll<HTMLElement>('.fx-card, .fx-tree-row')];
    const i = items.indexOf(t);
    if (i < 0) return;
    if (e.key === 'ArrowDown' && i < items.length - 1) { e.preventDefault(); items[i + 1]!.focus(); }
    else if (e.key === 'ArrowUp') { e.preventDefault(); if (i > 0) items[i - 1]!.focus(); else this.input.focus(); }
    else if (e.key === 'Escape') { e.preventDefault(); this.input.focus(); }
  }

  browse(): void {
    this.input.value = '';
    this.filters = emptyFilters();
    this.exact = null;
    this.openPageId = null;
    this.history = [];
    this.render();
    this.input.focus();
  }

  // ------------------------------------------------------------------ rendering

  private render(): void {
    if (this.disposed) return;
    clear(this.body);
    clear(this.facets);
    clear(this.crumbs);
    this.facets.classList.add('fx-hidden');
    this.crumbs.classList.add('fx-hidden');
    if (!this.ix) {
      this.body.appendChild(h('div.fx-empty', null, this.loadingMsg));
      return;
    }
    if (this.openPageId) { this.renderPage(); return; }
    if (!hasFilters(this.filters)) { this.renderBrowse(); this.opts.onTitle?.('Docs'); return; }
    const res = this.ix.query(this.filters, MAX_RESULTS);
    this.renderFacets(res);
    this.renderResults(res);
    this.opts.onTitle?.(this.filters.query.trim() ? `Docs: ${this.filters.query.trim()}` : 'Docs');
  }

  private renderFacets(res: DocsResult | null): void {
    const f = this.filters;
    const kindCounts = new Map((res?.facets.kinds ?? []).map((x) => [x.key, x.count] as const));
    const kinds = KIND_ORDER.filter((k) => kindCounts.has(k) || f.kinds.includes(k));
    const row1 = h('div.fx-chiprow', { role: 'group', 'aria-label': 'Filter by kind' });
    for (const k of kinds) {
      row1.appendChild(h<HTMLButtonElement>('button.fx-chip', {
        type: 'button', 'aria-pressed': String(f.kinds.includes(k)),
        onclick: () => { this.filters = { ...f, kinds: toggle(f.kinds, k) }; this.exact = null; this.render(); },
      }, kindLabel(k), h('span.fx-n', null, String(kindCounts.get(k) ?? 0))));
    }
    const cats = (res?.facets.categories ?? []).slice(0, 8);
    const shown = [...new Set([...f.categories, ...cats.map((c) => c.key)])];
    const counts = new Map((res?.facets.categories ?? []).map((x) => [x.key, x.count] as const));
    const row2 = h('div.fx-chiprow', { role: 'group', 'aria-label': 'Filter by category' });
    for (const c of shown) {
      row2.appendChild(h<HTMLButtonElement>('button.fx-chip', {
        type: 'button', 'aria-pressed': String(f.categories.includes(c)), title: c,
        onclick: () => { this.filters = { ...f, categories: toggle(f.categories, c) }; this.exact = null; this.render(); },
      }, categoryLabel(c), h('span.fx-n', null, String(counts.get(c) ?? ''))));
    }
    if (kinds.length || shown.length) {
      this.facets.append(row1, row2);
      this.facets.classList.remove('fx-hidden');
    }
  }

  private cardActions(): CardActions {
    return {
      insert: (snippet, plain) => this.insertSnippetText(snippet, plain),
      openEntry: (name) => { this.input.value = name; this.filters = { query: name, kinds: [], categories: [] }; this.exact = name; this.render(); },
      openPage: (id) => this.showPage(id, '', true),
      notify: (m) => svc().notifications.info(m),
    };
  }

  private renderResults(res: DocsResult | null): void {
    const ix = this.ix!;
    const list = h('div.fx-docs-list');
    this.body.appendChild(list);
    if (!res || res.results.length === 0) {
      list.appendChild(h('div.fx-empty', null, `Nothing found for "${this.filters.query}". Try a simpler word, a formula such as x^2, or browse the categories.`));
      return;
    }
    if (res.correction) {
      list.appendChild(h('p.fx-docs-note', null, `Showing results for "${res.correction}".`,
        h<HTMLButtonElement>('button.fx-link', { type: 'button', onclick: () => { this.input.value = res.correction!; this.onInput(); } }, 'Search instead for the original')));
    }
    let results = res.results;
    if (this.exact) {
      const exact = ix.find(this.exact);
      if (exact) results = [exact, ...results.filter((r) => r.id !== exact.id)];
    }
    const actions = this.cardActions();
    for (const r of results) {
      const also = ((r.entry as { see_also?: string[] }).see_also ?? []).filter((n) => ix.find(n));
      list.appendChild(buildCard(r, actions, also));
    }
    if (res.total > results.length) list.appendChild(h('p.fx-docs-note', null, `${res.total - results.length} more. Add a word or a filter to narrow the search.`));
  }

  // ------------------------------------------------------------------ browse

  private renderBrowse(): void {
    const ix = this.ix!;
    const pages = ix.pages;
    if (pages.length) {
      this.body.appendChild(h('div.fx-docs-head', null, 'Guides'));
      for (const p of pages) {
        this.body.appendChild(h<HTMLButtonElement>('button.fx-tree-row', { type: 'button', onclick: () => this.showPage(p.id, '', true) }, icon('book'), h('span.fx-grow', null, p.title)));
      }
    }
    this.body.appendChild(h('div.fx-docs-head', null, 'Reference by category'));
    const tree = h('div', { role: 'tree', 'aria-label': 'Categories' });
    const addNode = (n: CategoryNode, depth: number) => {
      const open = this.expanded.has(n.path);
      const row = h<HTMLButtonElement>('button.fx-tree-row', {
        type: 'button', role: 'treeitem', 'aria-level': String(depth + 1), 'aria-expanded': n.children.length ? String(open) : undefined,
        style: `padding-left:${4 + depth * 14}px`, title: `Show the ${n.count} entries of ${n.path}`,
      }, icon(n.children.length ? (open ? 'chevron-down' : 'chevron-right') : 'symbol-namespace'), h('span.fx-grow', null, categoryLabel(n.label)), h('span.fx-count', null, String(n.count)));
      row.addEventListener('click', (ev) => {
        const onChevron = n.children.length > 0 && (ev.target as HTMLElement).closest('.codicon');
        if (onChevron) { if (open) this.expanded.delete(n.path); else this.expanded.add(n.path); this.render(); return; }
        this.filters = { query: '', kinds: [], categories: [n.path] };
        this.render();
      });
      row.addEventListener('keydown', (ev) => {
        if (ev.key === 'ArrowRight' && n.children.length && !open) { ev.preventDefault(); this.expanded.add(n.path); this.render(); }
        else if (ev.key === 'ArrowLeft' && open) { ev.preventDefault(); this.expanded.delete(n.path); this.render(); }
      });
      tree.appendChild(row);
      if (open) for (const c of n.children) addNode(c, depth + 1);
    };
    for (const n of ix.categoryTree()) addNode(n, 0);
    this.body.appendChild(tree);
  }

  // ------------------------------------------------------------------ pages

  private showPage(id: string, anchor: string, push: boolean): void {
    if (push && this.openPageId) this.history.push({ id: this.openPageId, anchor: '' });
    this.openPageId = id;
    this.pendingAnchor = anchor;
    this.render();
  }

  private renderPage(): void {
    const ix = this.ix!;
    const p = ix.pages.find((x) => x.id === this.openPageId);
    if (!p) { this.openPageId = null; this.renderBrowse(); return; }
    this.crumbs.classList.remove('fx-hidden');
    this.crumbs.append(
      button({ icon: 'arrow-left', title: 'Back', onclick: () => {
        const prev = this.history.pop();
        if (prev) { this.openPageId = prev.id; this.pendingAnchor = prev.anchor; } else this.openPageId = null;
        this.render();
      } }),
      h('strong', null, p.title));
    this.body.appendChild(this.page.element);
    this.opts.onTitle?.(`Docs: ${p.title}`);
    void this.page.show(p, this.pendingAnchor);
    this.pendingAnchor = '';
  }

  // ------------------------------------------------------------------ insert

  private insertSnippetText(snippet: string, plain: string): boolean {
    const ed = lastFocusedEditor();
    return ed ? insertSnippet(ed, snippet, plain) : false;
  }

  private insertPlain(text: string): boolean {
    const ed = lastFocusedEditor();
    return ed ? insertSnippet(ed, text.replace(/[\\$}]/g, (c) => `\\${c}`), text) : false;
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.page.dispose();
    this.store.dispose();
    this.element.remove();
  }
}
