// Editor for `.scrubmap` files: TOML text on the left, a live preview of what Scrub reads from the data file on the
// right (`data.excerpt` with the unsaved text as `mapText`, 300 ms after the last keystroke).

import type { Editor, EditorContext } from '../../api.ts';
import { DisposableStore } from '../../lib/disposable.ts';
import { clear, debounce, h } from '../../lib/dom.ts';
import { basename } from '../../lib/paths.ts';
import { monaco, type CodeEditor } from '../../monaco/setup.ts';
import type { Doc } from '../../editors/documents.ts';
import { errMessage } from '../common/files.ts';
import { button } from '../common/ui.ts';
import { rpc, svc } from '../host.ts';
import { TableView } from '../outputs/table-view.ts';
import {
  columnFacts, dataPathForMap, isDataFile, mappedTable, normalizeExcerpt, rawLabel, rawTable, type Excerpt,
} from './excerpt-model.ts';
import { findColumnLine, insertColumnLine, suggestName, type ColumnKey } from './map-edit.ts';
import '../styles/base.css';
import '../styles/data.css';


const SPLIT_KEY = 'scrubmap.split';
const DEBOUNCE_MS = 300;
const PREVIEW_ROWS = 40;

type Tab = 'mapped' | 'raw';

export class ScrubmapEditor implements Editor {
  readonly type = 'scrubmap';
  readonly path: string;
  readonly element: HTMLElement;
  private readonly ctx: EditorContext;
  private readonly doc: Doc;
  private readonly store = new DisposableStore();
  private readonly editor: CodeEditor;
  private readonly left: HTMLElement;
  private readonly sash: HTMLElement;
  private readonly right: HTMLElement;
  private readonly fileLabel: HTMLElement;
  private readonly status: HTMLElement;
  private readonly notices: HTMLElement;
  private readonly chips: HTMLElement;
  private readonly tabs: HTMLElement;
  private readonly body: HTMLElement;
  private table: TableView | null = null;
  private excerpt: Excerpt | null = null;
  private tab: Tab = 'mapped';
  private dataPath: string | null;
  private frac: number;
  private width = 0;
  private height = 0;
  private seq = 0;
  private disposed = false;
  private viewState: monaco.editor.ICodeEditorViewState | null = null;

  constructor(path: string, doc: Doc, ctx: EditorContext) {
    this.path = path;
    this.doc = doc;
    this.ctx = ctx;
    this.dataPath = dataPathForMap(path) ?? svc().storage.get<string | null>(`scrubmap.data:${path}`, null);
    this.frac = Math.max(0.2, Math.min(0.8, svc().storage.get<number>(SPLIT_KEY, 0.5)));

    this.left = h('div.fx-map-left');
    this.sash = h('div.fx-map-sash', { role: 'separator', 'aria-orientation': 'vertical', 'aria-label': 'Resize editor and preview', tabindex: '0' });
    this.fileLabel = h('span.fx-map-file');
    this.status = h('span.fx-muted');
    this.notices = h('div');
    this.chips = h('div.fx-map-cols.fx-hidden', { role: 'list', 'aria-label': 'Columns' });
    this.tabs = h('div.fx-tabs', { role: 'tablist', 'aria-label': 'Preview' });
    this.body = h('div.fx-data-body');
    this.right = h('div.fx-map-right', null,
      h('div.fx-toolbar', null,
        this.tabs, h('span.fx-spacer'), this.status, this.fileLabel,
        button({ icon: 'folder-opened', label: 'Choose data file', title: 'Choose the data file this map is previewed against', onclick: () => void this.chooseDataFile() }),
        button({ icon: 'refresh', title: 'Refresh the preview', onclick: () => void this.refresh() }),
      ),
      this.notices, this.chips, this.body);
    this.element = h('div.fx-mapeditor', null, this.left, this.sash, this.right);

    this.editor = monaco.editor.create(this.left, {
      model: doc.model,
      automaticLayout: false,
      minimap: { enabled: false },
      scrollBeyondLastLine: false,
      fontSize: svc().config.get<number>('ui.font_size', 14),
      fontFamily: svc().config.get<string>('ui.font', 'Cascadia Code'),
      tabSize: 2,
      lineNumbersMinChars: 3,
      renderWhitespace: 'none',
      ariaLabel: `Column map ${basename(path)}`,
    });
    this.store.addFn(() => this.editor.dispose());

    const later = debounce(() => void this.refresh(), DEBOUNCE_MS);
    this.store.addFn(() => later.cancel());
    const sub = doc.model.onDidChangeContent(() => { ctx.pin(); later(); });
    this.store.addFn(() => sub.dispose());
    this.bindSash();
    this.buildTabs();
    this.updateFileLabel();
    void this.refresh();
  }

  // ------------------------------------------------------------------ data file

  private updateFileLabel(): void {
    this.fileLabel.textContent = this.dataPath ? basename(this.dataPath) : 'no data file';
    this.fileLabel.title = this.dataPath ?? 'The map name does not say which file it belongs to. Choose one to see a preview.';
  }

  private async chooseDataFile(): Promise<void> {
    const sel = await window.scrub.dialog.open({
      title: 'Choose the data file to preview',
      filters: [{ name: 'Data files', extensions: ['csv', 'tsv', 'parquet'] }, { name: 'All files', extensions: ['*'] }],
      properties: ['openFile'],
    });
    const file = sel?.[0];
    if (!file) return;
    this.dataPath = file;
    if (!dataPathForMap(this.path)) svc().storage.set(`scrubmap.data:${this.path}`, file);
    this.updateFileLabel();
    await this.refresh();
  }

  // ------------------------------------------------------------------ preview

  private buildTabs(): void {
    clear(this.tabs);
    const defs: Array<[Tab, string]> = [['mapped', 'Mapped']];
    if (this.excerpt && this.excerpt.kind === 'csv' && this.excerpt.raw.columns.length > 0) defs.push(['raw', 'Raw']);
    for (const [id, label] of defs) {
      this.tabs.appendChild(h<HTMLButtonElement>('button.fx-tab', {
        type: 'button', role: 'tab', 'aria-selected': String(this.tab === id),
        onclick: () => { this.tab = id; this.buildTabs(); this.showTable(); },
      }, label));
    }
  }

  async refresh(): Promise<void> {
    if (this.disposed) return;
    const seq = ++this.seq;
    if (!this.dataPath || !isDataFile(this.dataPath)) {
      this.showNoData();
      return;
    }
    try {
      const raw = await rpc('data.excerpt', { path: this.dataPath, mapText: this.doc.model.getValue(), rows: PREVIEW_ROWS }, true);
      if (this.disposed || seq !== this.seq) return;
      this.excerpt = normalizeExcerpt(raw);
      this.setMarkers([]);
      this.renderPreview();
    } catch (e) {
      if (this.disposed || seq !== this.seq) return;
      this.showError(e);
    }
  }

  private showNoData(): void {
    this.table?.dispose();
    this.table = null;
    this.excerpt = null;
    clear(this.body);
    clear(this.notices);
    clear(this.chips);
    this.chips.classList.add('fx-hidden');
    this.status.textContent = '';
    this.body.appendChild(h('div.fx-map-nodata', null,
      h('div', null, 'The preview needs the data file this map describes. Name the map after its data file (for example nq_1m.csv.scrubmap) or pick the file.'),
      button({ icon: 'folder-opened', label: 'Choose data file', primary: true, onclick: () => void this.chooseDataFile() })));
  }

  private showError(e: unknown): void {
    const message = errMessage(e);
    const hint = (e as { hint?: string }).hint;
    clear(this.notices);
    this.notices.appendChild(h('div.fx-data-error', { role: 'alert' }, message, hint ? h('span.fx-hint', null, hint) : null));
    const m = /line\s+(\d+)(?:[, ]+col(?:umn)?\s+(\d+))?/i.exec(message);
    if (m) this.setMarkers([{ line: Number(m[1]), col: m[2] ? Number(m[2]) : 1, message }]);
    else this.setMarkers([]);
    this.status.textContent = 'map has errors';
  }

  private setMarkers(list: Array<{ line: number; col: number; message: string }>): void {
    const model = this.doc.model;
    const markers = list.map((x) => {
      const line = Math.max(1, Math.min(model.getLineCount(), x.line));
      return {
        severity: monaco.MarkerSeverity.Error, message: x.message,
        startLineNumber: line, startColumn: Math.max(1, x.col), endLineNumber: line, endColumn: model.getLineMaxColumn(line),
      };
    });
    monaco.editor.setModelMarkers(model, 'scrubmap-preview', markers);
  }

  private renderPreview(): void {
    const ex = this.excerpt!;
    clear(this.notices);
    if (ex.warnings.length) this.notices.appendChild(h('ul.fx-data-warnings', { role: 'status', 'aria-label': 'Warnings' }, ex.warnings.map((w) => h('li', null, w))));
    this.status.textContent = `${ex.mapped.columns.length} columns${ex.rowsTotal !== null ? `, ${ex.rowsTotal.toLocaleString('en-US')} rows` : ''}`;
    if (this.tab === 'raw' && ex.kind !== 'csv') this.tab = 'mapped';
    this.buildTabs();
    this.buildChips();
    this.showTable();
  }

  private buildChips(): void {
    const ex = this.excerpt!;
    clear(this.chips);
    const facts = columnFacts(ex);
    this.chips.classList.toggle('fx-hidden', facts.length === 0);
    facts.forEach((f, i) => {
      this.chips.appendChild(h<HTMLButtonElement>('button.fx-map-col', {
        type: 'button', role: 'listitem', title: `Column ${f.index}: ${f.source || '(no header)'}. Click to jump to or add its line in the map.`,
        onclick: () => this.mapColumn(i),
      }, h('span.fx-src', null, f.source || `[${f.index}]`), h('span.fx-src', null, '\u2192'), h('span.fx-name', null, f.name), h('span.fx-type', null, f.dtype), h('span.fx-by', { class: f.mappedBy }, f.mappedBy)));
    });
  }

  private showTable(): void {
    const ex = this.excerpt;
    if (!ex) return;
    const data = this.tab === 'raw' ? rawTable(ex) : mappedTable(ex);
    if (this.table) {
      this.table.setData(data);
      return;
    }
    clear(this.body);
    this.table = new TableView(data, {
      toolbar: false,
      onHeaderClick: (c) => this.mapColumn(c),
      headerTitle: (c) => `Click to jump to or add the map line for ${data.columns[c]?.name ?? 'this column'}`,
    });
    this.body.appendChild(this.table.element);
    this.table.layout();
  }

  // ------------------------------------------------------------------ map edits

  /** Header or chip clicked: jump to the column's line, or insert one with a suggested name. */
  private mapColumn(c: number): void {
    const ex = this.excerpt;
    if (!ex) return;
    let key: ColumnKey;
    let label: string;
    if (this.tab === 'raw') {
      const col = ex.raw.columns[c];
      if (!col) return;
      label = rawLabel(col, ex.raw.header);
      key = ex.raw.header && col.label !== '' ? col.label : col.index;
    } else {
      const col = ex.mapped.columns[c];
      if (!col) return;
      label = col.source || `c${col.index}`;
      key = ex.raw.header && col.source !== '' ? col.source : col.index;
    }
    const model = this.doc.model;
    const text = model.getValue();
    const found = findColumnLine(text, key);
    const ed = this.editor;
    if (found !== null) {
      ed.setPosition({ lineNumber: found, column: 1 });
      ed.revealLineInCenterIfOutsideViewport(found);
      ed.setSelection(new monaco.Range(found, 1, found, model.getLineMaxColumn(found)));
      ed.focus();
      return;
    }
    const name = this.tab === 'mapped' && ex.mapped.columns[c] ? ex.mapped.columns[c]!.name : suggestName(label);
    const r = insertColumnLine(text, key, name);
    ed.executeEdits('scrubmap.insert', [{ range: model.getFullModelRange(), text: r.text }]);
    ed.pushUndoStop();
    ed.setSelection(new monaco.Range(r.line, r.nameCol, r.line, r.nameCol + r.nameLength));
    ed.revealLineInCenterIfOutsideViewport(r.line);
    ed.focus();
  }

  // ------------------------------------------------------------------ split

  private bindSash(): void {
    const apply = (frac: number, persist: boolean) => {
      this.frac = Math.max(0.2, Math.min(0.8, frac));
      this.relayout();
      if (persist) svc().storage.set(SPLIT_KEY, this.frac);
    };
    this.sash.addEventListener('mousedown', (e) => {
      e.preventDefault();
      this.sash.classList.add('dragging');
      const rect = this.element.getBoundingClientRect();
      const move = (ev: MouseEvent) => apply((ev.clientX - rect.left) / Math.max(1, rect.width), false);
      const up = () => {
        this.sash.classList.remove('dragging');
        window.removeEventListener('mousemove', move);
        window.removeEventListener('mouseup', up);
        svc().storage.set(SPLIT_KEY, this.frac);
      };
      window.addEventListener('mousemove', move);
      window.addEventListener('mouseup', up);
    });
    this.sash.addEventListener('keydown', (e) => {
      if (e.key === 'ArrowLeft') { e.preventDefault(); apply(this.frac - 0.03, true); }
      else if (e.key === 'ArrowRight') { e.preventDefault(); apply(this.frac + 0.03, true); }
    });
  }

  private relayout(): void {
    if (this.width <= 0) return;
    const sash = 5;
    const leftW = Math.max(180, Math.min(this.width - 200 - sash, Math.round(this.width * this.frac)));
    this.left.style.width = `${leftW}px`;
    this.editor.layout({ width: leftW, height: this.height });
    this.table?.layout();
  }

  // ------------------------------------------------------------------ Editor

  onShow(): void {
    if (this.viewState) this.editor.restoreViewState(this.viewState);
    this.relayout();
  }
  onHide(): void { this.viewState = this.editor.saveViewState(); }
  layout(width: number, height: number): void { this.width = width; this.height = height; this.relayout(); }
  focus(): void { this.editor.focus(); }
  isDirty(): boolean { return this.doc.dirty; }
  async save(): Promise<boolean> { return svc().documents.save(this.doc); }
  async saveAs(): Promise<boolean> {
    const target = await svc().documents.saveAs(this.doc);
    if (!target) return false;
    await svc().editors.replacePath(this, target);
    return true;
  }
  async revert(): Promise<void> { await svc().documents.reload(this.doc); }
  reveal(line: number, col = 1): void {
    this.editor.setPosition({ lineNumber: line, column: col });
    this.editor.revealLineInCenterIfOutsideViewport(line);
    this.editor.focus();
  }
  getCursor(): { line: number; col: number; selectionLength: number; selectionLines: number } | null {
    const pos = this.editor.getPosition();
    const sel = this.editor.getSelection();
    if (!pos || !sel) return null;
    const empty = sel.isEmpty();
    return {
      line: pos.lineNumber, col: pos.column,
      selectionLength: empty ? 0 : this.doc.model.getValueInRange(sel).length,
      selectionLines: empty ? 0 : sel.endLineNumber - sel.startLineNumber + 1,
    };
  }
  getMonaco(): CodeEditor { return this.editor; }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    monaco.editor.setModelMarkers(this.doc.model, 'scrubmap-preview', []);
    this.table?.dispose();
    this.store.dispose();
    svc().documents.release(this.doc);
    this.element.remove();
  }
}

export async function createScrubmapEditor(path: string, ctx: EditorContext): Promise<ScrubmapEditor> {
  const doc = await svc().documents.acquire(path);
  return new ScrubmapEditor(path, doc, ctx);
}
