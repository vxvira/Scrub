// The data grid: a virtualized table that only creates DOM rows for what is on screen (docs/PLAN.md: tables of 1000
// rows stay cheap, and the grid editor tab can show far more). Math lives in table-model.ts.

import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { debounce, h, icon, rafThrottle } from '../../lib/dom.ts';
import { button, copyText, fmtCount } from '../common/ui.ts';
import {
  alignFor, clampWidth, cycleSort, formatCell, initialWidths, normalizeRange, scrollToRow, searchRows, selectionToTsv, sortOrder,
  toCsv, truncationNote, visibleRange, isNumericDtype,
  type CellRange, type SortSpec, type TableData,
} from './table-model.ts';
import '../styles/base.css';
import '../styles/table.css';

export const ROW_H = 22;

export interface TableViewOptions {
  /** Used for the default file name of CSV export. */
  name?: string;
  /** Show the toolbar (search, copy, export). Default true. */
  toolbar?: boolean;
  onError?: (message: string) => void;
  /** When set, clicking (or pressing Enter on) a header calls this instead of sorting. */
  onHeaderClick?: (col: number) => void;
  /** Tooltip of a header. */
  headerTitle?: (col: number) => string;
}

interface Pos { r: number; c: number }

export class TableView implements Disposable {
  readonly element: HTMLElement;
  private readonly store = new DisposableStore();
  private readonly grid: HTMLElement;
  private readonly head: HTMLElement;
  private readonly body: HTMLElement;
  private readonly rowsEl: HTMLElement;
  private readonly count: HTMLElement;
  private readonly search: HTMLInputElement;
  private readonly live: HTMLElement;
  private widths: number[];
  private order: Uint32Array;
  private sort: SortSpec | null = null;
  private query = '';
  private subset: Uint32Array | null = null;
  private anchor: Pos | null = null;
  private focus: Pos | null = null;
  private rendered = new Map<number, HTMLElement>();
  private disposed = false;

  private data: TableData;
  private readonly opts: TableViewOptions;

  constructor(data: TableData, opts: TableViewOptions = {}) {
    this.data = data;
    this.opts = opts;
    this.widths = initialWidths(data, 7.4);
    this.order = sortOrder(data.rows, data.columns, null);

    this.search = h<HTMLInputElement>('input.fx-input.fx-search', { type: 'search', placeholder: 'Search rows', 'aria-label': 'Search rows' });
    this.count = h('span.fx-muted.fx-count');
    this.live = h('div.fx-sr', { role: 'status', 'aria-live': 'polite' });
    const bar = h('div.fx-toolbar', null,
      this.search, this.count, h('span.fx-spacer'),
      button({ icon: 'copy', title: 'Copy the selected cells (Ctrl+C), or every row shown', onclick: () => this.copy() }),
      button({ icon: 'export', label: 'CSV', title: 'Export the rows shown as CSV', onclick: () => void this.exportCsv() }),
    );
    this.head = h('div.fx-grid-head', { role: 'row' });
    this.rowsEl = h('div.fx-grid-rows');
    this.body = h('div.fx-grid-body', null, this.rowsEl);
    this.grid = h('div.fx-grid', { tabindex: '0', role: 'grid', 'aria-label': data.title || 'table', 'aria-rowcount': String(data.rows.length + 1), 'aria-colcount': String(data.columns.length) }, this.head, this.body);
    const note = truncationNote(data);
    this.element = h('div.fx-table', null, opts.toolbar === false ? null : bar, note ? h('div.fx-table-note', { role: 'note' }, note) : null, this.grid, this.live);

    this.buildHeader();
    const onScroll = rafThrottle(() => this.paintRows());
    this.grid.addEventListener('scroll', onScroll, { passive: true });
    this.store.addFn(() => this.grid.removeEventListener('scroll', onScroll));
    this.search.addEventListener('input', debounce(() => this.setQuery(this.search.value), 120));
    this.grid.addEventListener('keydown', (e) => this.onKey(e));
    this.grid.addEventListener('mousedown', (e) => this.onMouseDown(e));
    const ro = new ResizeObserver(() => this.layout());
    ro.observe(this.grid);
    this.store.addFn(() => ro.disconnect());
    this.refresh();
  }

  // ------------------------------------------------------------------ state

  get rowCount(): number { return this.order.length; }

  /** Rows in the current order (indexes into data.rows). */
  get viewOrder(): Uint32Array { return this.order; }

  focusGrid(): void { this.grid.focus(); }

  layout(): void {
    if (this.disposed) return;
    this.paintRows();
  }

  setQuery(q: string): void {
    this.query = q;
    this.subset = searchRows(this.data.rows, this.data.columns, q);
    this.refresh();
    this.grid.scrollTop = 0;
  }

  setSort(s: SortSpec | null): void {
    this.sort = s;
    this.refresh();
  }

  /** Replaces the data (live previews). Column widths survive when the columns keep their count. */
  setData(data: TableData): void {
    const sameShape = data.columns.length === this.data.columns.length;
    this.data = data;
    if (!sameShape) this.widths = initialWidths(data, 7.4);
    if (this.sort && this.sort.col >= data.columns.length) this.sort = null;
    this.subset = searchRows(data.rows, data.columns, this.query);
    this.grid.setAttribute('aria-label', data.title || 'table');
    this.buildHeader();
    this.refresh();
  }

  private refresh(): void {
    this.order = sortOrder(this.data.rows, this.data.columns, this.sort, this.subset);
    this.anchor = this.focus = null;
    this.body.style.height = `${this.order.length * ROW_H}px`;
    this.body.style.width = `${this.totalWidth()}px`;
    const total = this.data.rows.length;
    this.count.textContent = this.subset ? `${fmtCount(this.order.length)} of ${fmtCount(total)} rows` : `${fmtCount(this.data.rowsTotal)} rows, ${this.data.columns.length} columns`;
    this.updateHeaderState();
    this.invalidate();
    this.paintRows();
  }

  private totalWidth(): number {
    return this.widths.reduce((a, b) => a + b, 0);
  }

  // ------------------------------------------------------------------ header

  private buildHeader(): void {
    this.head.textContent = '';
    this.head.style.width = `${this.totalWidth()}px`;
    this.data.columns.forEach((col, c) => {
      const align = alignFor(col.dtype);
      const cell = h('div.fx-hcell', {
        role: 'columnheader', tabindex: '-1', 'aria-sort': 'none', title: this.opts.headerTitle ? this.opts.headerTitle(c) : `${col.name} (${col.dtype}). Click to sort, Alt+Left/Right to resize.`,
        class: align === 'left' ? '' : align,
        style: `width:${this.widths[c]}px`,
      }, h('span.fx-hname', null, col.name), h('span.fx-htype', null, col.dtype));
      cell.dataset.col = String(c);
      const activate = () => { if (this.opts.onHeaderClick) this.opts.onHeaderClick(c); else this.setSort(cycleSort(this.sort, c)); };
      cell.addEventListener('click', activate);
      cell.addEventListener('keydown', (e) => {
        if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); activate(); }
        else if (e.altKey && (e.key === 'ArrowLeft' || e.key === 'ArrowRight')) { e.preventDefault(); this.resize(c, this.widths[c]! + (e.key === 'ArrowRight' ? 16 : -16)); }
        else if (e.key === 'ArrowRight' && !e.altKey) { (cell.nextElementSibling as HTMLElement | null)?.focus(); }
        else if (e.key === 'ArrowLeft' && !e.altKey) { (cell.previousElementSibling as HTMLElement | null)?.focus(); }
        else if (e.key === 'ArrowDown') { e.preventDefault(); this.grid.focus(); }
      });
      const grip = h('div.fx-resizer', { 'aria-hidden': 'true' });
      grip.addEventListener('mousedown', (e) => this.startResize(e, c, grip));
      grip.addEventListener('click', (e) => e.stopPropagation());
      grip.addEventListener('dblclick', (e) => { e.stopPropagation(); this.autoFit(c); });
      cell.appendChild(grip);
      this.head.appendChild(cell);
    });
    // header cells are reachable with Tab through the first one only (arrow keys move between them)
    (this.head.firstElementChild as HTMLElement | null)?.setAttribute('tabindex', '0');
  }

  private updateHeaderState(): void {
    const cells = Array.from(this.head.children) as HTMLElement[];
    cells.forEach((cell, c) => {
      cell.querySelector('.codicon')?.remove();
      const s = this.sort && this.sort.col === c ? this.sort.dir : null;
      cell.setAttribute('aria-sort', s === 'asc' ? 'ascending' : s === 'desc' ? 'descending' : 'none');
      if (s) cell.insertBefore(icon(s === 'asc' ? 'arrow-up' : 'arrow-down'), cell.querySelector('.fx-resizer'));
    });
  }

  private startResize(e: MouseEvent, c: number, grip: HTMLElement): void {
    e.preventDefault();
    e.stopPropagation();
    const x0 = e.clientX;
    const w0 = this.widths[c]!;
    grip.classList.add('dragging');
    const move = (ev: MouseEvent) => this.resize(c, w0 + ev.clientX - x0);
    const up = () => {
      grip.classList.remove('dragging');
      window.removeEventListener('mousemove', move);
      window.removeEventListener('mouseup', up);
    };
    window.addEventListener('mousemove', move);
    window.addEventListener('mouseup', up);
  }

  private resize(c: number, w: number): void {
    this.widths[c] = clampWidth(w);
    (this.head.children[c] as HTMLElement).style.width = `${this.widths[c]}px`;
    this.head.style.width = `${this.totalWidth()}px`;
    this.body.style.width = `${this.totalWidth()}px`;
    for (const row of this.rendered.values()) (row.children[c] as HTMLElement).style.width = `${this.widths[c]}px`;
  }

  private autoFit(c: number): void {
    const one: TableData = { ...this.data, columns: [this.data.columns[c]!], rows: this.data.rows.map((r) => [r[c]]) };
    this.resize(c, initialWidths(one, 7.4, 400)[0]!);
  }

  // ------------------------------------------------------------------ rows

  private invalidate(): void {
    for (const el of this.rendered.values()) el.remove();
    this.rendered.clear();
  }

  private paintRows(): void {
    if (this.disposed) return;
    const viewportH = Math.max(0, this.grid.clientHeight - 24);
    const r = visibleRange(this.grid.scrollTop, viewportH, ROW_H, this.order.length);
    this.rowsEl.style.transform = `translateY(${r.offsetTop}px)`;
    for (const [i, el] of this.rendered) {
      if (i < r.start || i >= r.end) { el.remove(); this.rendered.delete(i); }
    }
    // new rows go before the first existing row with a larger index, so DOM order always equals row order
    const existing = Array.from(this.rendered.keys()).sort((a, b) => a - b);
    let p = 0;
    for (let i = r.start; i < r.end; i++) {
      if (this.rendered.has(i)) continue;
      while (p < existing.length && existing[p]! < i) p++;
      const ref = p < existing.length ? this.rendered.get(existing[p]!)! : null;
      const el = this.buildRow(i);
      this.rowsEl.insertBefore(el, ref);
      this.rendered.set(i, el);
    }
  }

  private buildRow(i: number): HTMLElement {
    const data = this.data;
    const row = data.rows[this.order[i]!]!;
    const el = h('div.fx-row', { role: 'row', 'aria-rowindex': String(i + 2) });
    for (let c = 0; c < data.columns.length; c++) {
      const col = data.columns[c]!;
      const v = row[c];
      const text = formatCell(v, col.dtype);
      const cell = h('div.fx-cell', { role: 'gridcell', style: `width:${this.widths[c]}px` }, text);
      const a = alignFor(col.dtype);
      if (a !== 'left') cell.classList.add(a);
      if ((v === null || v === undefined) && isNumericDtype(col.dtype)) cell.classList.add('nan');
      if (text.length > 24) cell.title = text;
      this.styleSelection(cell, i, c);
      el.appendChild(cell);
    }
    return el;
  }

  // ------------------------------------------------------------------ selection

  private currentRange(): CellRange | null {
    if (!this.anchor || !this.focus) return null;
    return normalizeRange(this.anchor, this.focus);
  }

  private styleSelection(cell: HTMLElement, r: number, c: number): void {
    const rg = this.currentRange();
    const inside = !!rg && r >= rg.r0 && r <= rg.r1 && c >= rg.c0 && c <= rg.c1;
    const multi = !!rg && (rg.r0 !== rg.r1 || rg.c0 !== rg.c1);
    cell.classList.toggle('sel', inside && multi);
    cell.classList.toggle('cur', !!this.focus && this.focus.r === r && this.focus.c === c);
  }

  private restyle(): void {
    for (const [i, el] of this.rendered) {
      for (let c = 0; c < el.children.length; c++) this.styleSelection(el.children[c] as HTMLElement, i, c);
    }
  }

  private cellAt(e: MouseEvent): Pos | null {
    const target = (e.target as HTMLElement).closest('.fx-cell') as HTMLElement | null;
    if (!target) return null;
    const row = target.parentElement!;
    const entry = Array.from(this.rendered.entries()).find(([, el]) => el === row);
    if (!entry) return null;
    return { r: entry[0], c: Array.from(row.children).indexOf(target) };
  }

  private onMouseDown(e: MouseEvent): void {
    if (e.button !== 0) return;
    const p = this.cellAt(e);
    if (!p) return;
    if (e.shiftKey && this.anchor) this.focus = p;
    else { this.anchor = p; this.focus = p; }
    this.restyle();
    const move = (ev: MouseEvent) => {
      const rect = this.grid.getBoundingClientRect();
      const y = ev.clientY - rect.top - 24 + this.grid.scrollTop;
      const x = ev.clientX - rect.left + this.grid.scrollLeft;
      const r = Math.max(0, Math.min(this.order.length - 1, Math.floor(y / ROW_H)));
      let c = 0;
      let acc = 0;
      for (; c < this.widths.length - 1; c++) { acc += this.widths[c]!; if (x < acc) break; }
      this.focus = { r, c };
      this.restyle();
    };
    const up = () => { window.removeEventListener('mousemove', move); window.removeEventListener('mouseup', up); };
    window.addEventListener('mousemove', move);
    window.addEventListener('mouseup', up);
  }

  private onKey(e: KeyboardEvent): void {
    const ctrl = e.ctrlKey || e.metaKey;
    if (ctrl && e.key.toLowerCase() === 'c') { e.preventDefault(); this.copy(); return; }
    if (ctrl && e.key.toLowerCase() === 'a') {
      e.preventDefault();
      if (this.order.length === 0) return;
      this.anchor = { r: 0, c: 0 };
      this.focus = { r: this.order.length - 1, c: this.data.columns.length - 1 };
      this.restyle();
      return;
    }
    if (ctrl && e.key.toLowerCase() === 'f') { e.preventDefault(); this.search.focus(); this.search.select(); return; }
    const cur = this.focus ?? { r: 0, c: 0 };
    let { r, c } = cur;
    const page = Math.max(1, Math.floor(this.grid.clientHeight / ROW_H) - 2);
    switch (e.key) {
      case 'ArrowDown': r++; break;
      case 'ArrowUp':
        if (r === 0 && this.head.firstElementChild) { e.preventDefault(); (this.head.children[c] as HTMLElement).focus(); return; }
        r--; break;
      case 'ArrowRight': c++; break;
      case 'ArrowLeft': c--; break;
      case 'PageDown': r += page; break;
      case 'PageUp': r -= page; break;
      case 'Home': if (ctrl) r = 0; c = 0; break;
      case 'End': if (ctrl) r = this.order.length - 1; c = this.data.columns.length - 1; break;
      default: return;
    }
    e.preventDefault();
    r = Math.max(0, Math.min(this.order.length - 1, r));
    c = Math.max(0, Math.min(this.data.columns.length - 1, c));
    if (this.order.length === 0) return;
    this.focus = { r, c };
    if (!e.shiftKey || !this.anchor) this.anchor = { r, c };
    const to = scrollToRow(r, this.grid.scrollTop, this.grid.clientHeight - 24, ROW_H);
    if (to !== null) this.grid.scrollTop = to;
    this.paintRows();
    this.restyle();
    const text = formatCell(this.data.rows[this.order[r]!]![c], this.data.columns[c]!.dtype);
    this.live.textContent = `${this.data.columns[c]!.name}: ${text || 'empty'}`;
  }

  // ------------------------------------------------------------------ copy / export

  copy(): void {
    const rg = this.currentRange();
    const text = rg
      ? selectionToTsv(this.data, this.order, rg)
      : selectionToTsv(this.data, this.order, { r0: 0, c0: 0, r1: this.order.length - 1, c1: this.data.columns.length - 1 }, true);
    void copyText(text);
  }

  async exportCsv(): Promise<void> {
    try {
      const base = (this.opts.name || this.data.title || 'table').replace(/[\\/:*?"<>|\s]+/g, '_');
      const file = await window.scrub.dialog.save({ title: 'Export CSV', defaultPath: `${base}.csv`, filters: [{ name: 'CSV', extensions: ['csv'] }] });
      if (!file) return;
      await window.scrub.fs.local.writeFile(file, toCsv(this.data, this.order)); // saved on this device, not on a host
    } catch (e) {
      this.opts.onError?.((e as { message?: string }).message ?? String(e));
    }
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.invalidate();
    this.store.dispose();
    this.element.remove();
  }
}
