// Read-only viewer for .csv / .tsv / .parquet files: facts, warnings, the mapped and raw first rows, and a button that
// creates the column map (`data.mapDraft`) next to the file.

import type { Editor, EditorContext } from '../../api.ts';
import { DisposableStore } from '../../lib/disposable.ts';
import { clear, debounce, h } from '../../lib/dom.ts';
import { basename } from '../../lib/paths.ts';
import { errMessage, exists, writeText } from '../common/files.ts';
import { button } from '../common/ui.ts';
import { notifyError, rpc } from '../host.ts';
import { TableView } from '../outputs/table-view.ts';
import { factsOf, mapPathForData, mappedTable, normalizeExcerpt, rawTable, type Excerpt } from './excerpt-model.ts';
import '../styles/base.css';
import '../styles/data.css';

const VIEW_ROWS = 200;

type Tab = 'mapped' | 'raw';

export class DataViewerEditor implements Editor {
  readonly type = 'data';
  readonly path: string;
  readonly element: HTMLElement;
  private readonly ctx: EditorContext;
  private readonly store = new DisposableStore();
  private readonly facts: HTMLElement;
  private readonly notices: HTMLElement;
  private readonly body: HTMLElement;
  private readonly tabs: HTMLElement;
  private readonly mapBtn: HTMLButtonElement;
  private table: TableView | null = null;
  private excerpt: Excerpt | null = null;
  private tab: Tab = 'mapped';
  private hasMap = false;
  private size: number | undefined;
  private seq = 0;
  private disposed = false;

  constructor(path: string, ctx: EditorContext) {
    this.path = path;
    this.ctx = ctx;
    this.facts = h('dl.fx-data-facts');
    this.notices = h('div');
    this.body = h('div.fx-data-body');
    this.tabs = h('div.fx-tabs', { role: 'tablist', 'aria-label': 'View' });
    this.mapBtn = button({ icon: 'settings-gear', label: 'Create column map', title: 'Create a .scrubmap next to this file with normalized column names', onclick: () => void this.createOrOpenMap() });
    const bar = h('div.fx-toolbar', null,
      this.tabs, h('span.fx-spacer'), this.mapBtn,
      button({ icon: 'file-code', label: 'Open as text', title: 'Open this file in the text editor', onclick: () => void this.openAsText() }),
      button({ icon: 'refresh', title: 'Reload', onclick: () => void this.load() }),
    );
    this.element = h('div.fx-dataview', { tabindex: '-1' }, bar, this.facts, this.notices, this.body);
    this.buildTabs();
    void this.load().then(() => this.watchFiles());
  }

  /** Reloads when the data file or its map changes on disk (the map is only watched when it exists). */
  private watchFiles(): void {
    if (this.disposed) return;
    const reload = debounce(() => void this.load(), 600);
    this.store.addFn(() => reload.cancel());
    const paths = this.hasMap ? [this.path, mapPathForData(this.path)] : [this.path];
    this.store.addFn(window.scrub.fs.watch(paths, () => reload()));
  }

  private buildTabs(): void {
    clear(this.tabs);
    const defs: Array<[Tab, string]> = [['mapped', 'Mapped (as Scrub reads it)']];
    if (this.excerpt && this.excerpt.kind === 'csv' && this.excerpt.raw.columns.length > 0) defs.push(['raw', 'Raw text']);
    for (const [id, label] of defs) {
      const b = h<HTMLButtonElement>('button.fx-tab', { type: 'button', role: 'tab', 'aria-selected': String(this.tab === id), onclick: () => { this.tab = id; this.buildTabs(); this.showTable(); } }, label);
      this.tabs.appendChild(b);
    }
  }

  private async load(): Promise<void> {
    const seq = ++this.seq;
    const mapPath = mapPathForData(this.path);
    try {
      this.hasMap = await exists(mapPath);
      try { this.size = (await window.scrub.fs.stat(this.path)).size; } catch { this.size = undefined; }
      const params: Record<string, unknown> = { path: this.path, rows: VIEW_ROWS };
      if (this.hasMap) params.mapPath = mapPath;
      const ex = normalizeExcerpt(await rpc('data.excerpt', params, true));
      if (this.disposed || seq !== this.seq) return;
      this.excerpt = ex;
      this.render();
    } catch (e) {
      if (this.disposed || seq !== this.seq) return;
      this.excerpt = null;
      this.table?.dispose();
      this.table = null;
      clear(this.facts);
      clear(this.body);
      clear(this.notices);
      const hint = (e as { hint?: string }).hint;
      this.notices.appendChild(h('div.fx-data-error', { role: 'alert' }, `Cannot read ${basename(this.path)}: ${errMessage(e)}`, hint ? h('span.fx-hint', null, hint) : null));
    }
  }

  private render(): void {
    const ex = this.excerpt!;
    this.mapBtn.querySelector('.fx-btn-label')!.textContent = this.hasMap ? 'Edit column map' : 'Create column map';
    this.mapBtn.title = this.hasMap ? 'Open the column map of this file' : 'Create a .scrubmap next to this file with normalized column names';
    clear(this.facts);
    for (const [k, v] of factsOf(ex, this.size)) this.facts.appendChild(h('div', null, h('dt', null, k), h('dd', null, v)));
    clear(this.notices);
    if (ex.warnings.length) {
      this.notices.appendChild(h('ul.fx-data-warnings', { role: 'status', 'aria-label': 'Warnings' }, ex.warnings.map((w) => h('li', null, w))));
    }
    if (this.tab === 'raw' && ex.kind !== 'csv') this.tab = 'mapped';
    this.buildTabs();
    this.showTable();
  }

  private showTable(): void {
    const ex = this.excerpt;
    if (!ex) return;
    this.table?.dispose();
    clear(this.body);
    const data = this.tab === 'raw' ? rawTable(ex, basename(this.path)) : mappedTable(ex, basename(this.path));
    this.table = new TableView(data, { name: basename(this.path).replace(/\.[^.]+$/, ''), onError: (m) => notifyError(m) });
    this.body.appendChild(this.table.element);
    this.table.layout();
  }

  private async createOrOpenMap(): Promise<void> {
    const mapPath = mapPathForData(this.path);
    try {
      if (!(await exists(mapPath))) {
        const draft = await rpc<{ text: string }>('data.mapDraft', { path: this.path });
        await writeText(mapPath, draft.text);
        this.hasMap = true;
      }
      const ctx = this.ctx;
      ctx.close();
      await ctx.open(mapPath, { preview: false });
    } catch (e) {
      notifyError(`Cannot create the column map: ${errMessage(e)}`, (e as { hint?: string }).hint);
    }
  }

  private async openAsText(): Promise<void> {
    const path = this.path;
    const ctx = this.ctx;
    ctx.close();
    await ctx.open(path, { editorId: 'text', preview: false });
  }

  onShow(): void { this.table?.layout(); }
  onHide(): void {}
  layout(): void { this.table?.layout(); }
  focus(): void { if (this.table) this.table.focusGrid(); else this.element.focus(); }
  isDirty(): boolean { return false; }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.table?.dispose();
    this.store.dispose();
    this.element.remove();
  }
}
