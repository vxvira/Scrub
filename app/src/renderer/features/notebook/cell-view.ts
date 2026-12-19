// One notebook cell on screen: run gutter, input (static or Monaco), rendered markdown, diagnostics, outputs and footer.
// All state lives in the model (source, type) and the runner (run state); this class only reflects it.

import type { Disposable } from '../../lib/disposable.ts';
import { clear, h, icon } from '../../lib/dom.ts';
import { renderMarkdown } from '../common/markdown.ts';
import { button, fmtMs } from '../common/ui.ts';
import { CELL_LANG, CellEditor, type CellAction } from './cell-editor.ts';
import { CellOutputs } from './cell-outputs.ts';
import type { LivePool } from './live-pool.ts';
import type { Cell } from './model.ts';
import type { NbAction } from './keymap.ts';
import { errorDiagnostics, fromCache, type CellRunState, type OutItem } from './outputs-model.ts';

export interface CellHost {
  pool: LivePool<CellEditor>;
  /** The user typed into a cell. */
  onInput(id: string, text: string): void;
  /** Keys handled inside an editor, and the run button. */
  onCellAction(id: string, action: CellAction): void;
  onSplit(id: string, offset: number): void;
  /** Focus moved into (true) or out of (false) the cell's editor. */
  onFocusChange(id: string, focused: boolean): void;
  /** Clicked somewhere on the cell: select it, in edit mode or not. */
  onActivate(id: string, edit: boolean): void;
  /** Buttons of the cell toolbar and the gutter. */
  command(id: string, action: NbAction): void;
  stop(id: string): void;
  resolveImage(src: string): string;
  openLink(href: string): boolean;
}

export class CellView implements Disposable {
  readonly element: HTMLElement;
  readonly id: string;
  private cell: Cell;
  private readonly host: CellHost;
  private editor: CellEditor;
  private readonly outputs = new CellOutputs();
  private readonly gutterBtn: HTMLButtonElement;
  private readonly count: HTMLElement;
  private readonly input: HTMLElement;
  private readonly md: HTMLElement;
  private readonly diags: HTMLElement;
  private readonly footer: HTMLElement;
  private readonly tools: HTMLElement;
  private editing = false;
  private selected = false;
  private state: CellRunState | null = null;
  private index = 0;
  private total = 1;
  private disposed = false;

  constructor(cell: Cell, host: CellHost) {
    this.cell = cell;
    this.id = cell.id;
    this.host = host;
    this.gutterBtn = button({ icon: 'play', title: 'Run cell (Ctrl+Enter)', class: 'nb-run', onclick: (e) => { e.stopPropagation(); this.onGutter(); } });
    this.count = h('span.nb-count', { 'aria-hidden': 'true' });
    this.input = h('div.nb-input');
    this.md = h('div.nb-md', { tabindex: '-1' });
    this.diags = h('div.nb-diags.fx-hidden', { role: 'alert' });
    this.footer = h('div.nb-footer.fx-hidden');
    this.tools = this.buildTools();
    this.editor = this.makeEditor();
    this.input.append(this.editor.element, this.md);
    const main = h('div.nb-main', null, this.input, this.diags, this.outputs.element, this.footer);
    this.element = h('div.nb-cell', { tabindex: '-1', role: 'group' }, h('div.nb-gutter', null, this.gutterBtn, this.count), main, this.tools);
    this.element.dataset.id = cell.id;
    this.element.addEventListener('mousedown', (e) => this.onMouseDown(e));
    this.md.addEventListener('dblclick', () => this.host.onActivate(this.id, true));
    this.applyType();
  }

  // ------------------------------------------------------------------ construction

  private makeEditor(): CellEditor {
    return new CellEditor(this.cell.source, CELL_LANG[this.cell.type], {
      onText: (t) => this.host.onInput(this.id, t),
      onFocusChange: (f) => { this.element.classList.toggle('editing', f); this.host.onFocusChange(this.id, f); },
      onAction: (a) => this.host.onCellAction(this.id, a),
      onSplit: (o) => this.host.onSplit(this.id, o),
      onHeight: () => undefined,
    }, this.host.pool);
  }

  private buildTools(): HTMLElement {
    const b = (ic: string, title: string, action: NbAction) => button({ icon: ic, title, class: 'nb-tool', onclick: (e) => { e.stopPropagation(); this.host.command(this.id, action); } });
    return h('div.nb-tools', { role: 'toolbar', 'aria-label': 'Cell actions' },
      b('arrow-up', 'Move cell up (Alt+Up)', 'moveUp'), b('arrow-down', 'Move cell down (Alt+Down)', 'moveDown'),
      b('add', 'Insert a cell below (B)', 'insertBelow'), b('markdown', 'Change the cell type (M or Y)', 'toMarkdown'),
      b('clear-all', 'Clear output', 'clearOutput'), b('trash', 'Delete cell (D D)', 'delete'));
  }

  private onMouseDown(e: MouseEvent): void {
    const t = e.target as HTMLElement;
    if (t.closest('button, a, input, textarea, .monaco-editor, .nb-outputs')) {
      // a click into an output or a button selects the cell without taking focus from what was clicked
      if (!t.closest('.monaco-editor')) this.host.onActivate(this.id, false);
      return;
    }
    if (t.closest('.nb-md')) { this.host.onActivate(this.id, false); return; }
    if (t.closest('.nb-static')) return; // handled by the static editor itself
    this.host.onActivate(this.id, false);
  }

  private onGutter(): void {
    const st = this.state?.status;
    if (this.cell.type === 'markdown') { this.host.command(this.id, 'run'); return; }
    if (st === 'running' || st === 'queued') this.host.stop(this.id);
    else this.host.command(this.id, 'run');
  }

  // ------------------------------------------------------------------ type and source

  /** Rebuilds the parts that depend on the cell type. */
  applyType(): void {
    const code = this.cell.type === 'code';
    this.element.classList.toggle('code', code);
    this.element.classList.toggle('markdown', !code);
    this.editor.setLanguage(CELL_LANG[this.cell.type]);
    this.gutterBtn.classList.toggle('fx-hidden', false);
    this.gutterBtn.title = code ? 'Run cell (Ctrl+Enter)' : 'Render markdown (Shift+Enter)';
    this.gutterBtn.setAttribute('aria-label', this.gutterBtn.title);
    if (code) {
      if (this.editing) this.exitEdit(false);
      this.md.classList.add('fx-hidden');
      this.editor.element.classList.remove('fx-hidden');
    } else {
      this.paintMarkdown();
      this.editor.element.classList.add('fx-hidden');
      this.md.classList.remove('fx-hidden');
      this.outputs.clear();
      this.diags.classList.add('fx-hidden');
      this.footer.classList.add('fx-hidden');
    }
    this.paintLabel();
    this.paintState();
  }

  /** The model's text changed without the editor (undo, split, merge, reload). */
  setSource(text: string): void {
    this.editor.setText(text);
    if (this.cell.type === 'markdown' && !this.editing) this.paintMarkdown();
  }

  private paintMarkdown(): void {
    clear(this.md);
    const src = this.cell.source;
    if (src.trim() === '') {
      this.md.appendChild(h('p.nb-md-empty', null, 'Empty markdown cell. Double-click or press Enter to edit.'));
      return;
    }
    this.md.appendChild(renderMarkdown(src, {
      resolveImage: (s) => this.host.resolveImage(s),
      onLink: (href) => this.host.openLink(href),
    }));
  }

  enterEdit(): void {
    if (this.cell.type === 'markdown') {
      this.editing = true;
      this.md.classList.add('fx-hidden');
      this.editor.element.classList.remove('fx-hidden');
      this.element.classList.add('editing');
    }
    this.editor.focus();
  }

  /** Leaves the editor. Markdown cells render and release their Monaco editor. */
  exitEdit(focusCell = true): void {
    if (this.cell.type === 'markdown' && this.editing) {
      this.editing = false;
      this.editor.downgrade();
      this.editor.element.classList.add('fx-hidden');
      this.md.classList.remove('fx-hidden');
      this.paintMarkdown();
    }
    this.element.classList.remove('editing');
    if (focusCell) this.focusCell();
  }

  get isEditing(): boolean {
    return this.editing || this.editor.hasFocus;
  }

  get cellEditor(): CellEditor {
    return this.editor;
  }

  focusCell(): void {
    this.editor.blur();
    this.element.focus({ preventScroll: false });
  }

  // ------------------------------------------------------------------ selection and labels

  setSelected(on: boolean): void {
    this.selected = on;
    this.element.classList.toggle('selected', on);
    this.element.setAttribute('aria-current', on ? 'true' : 'false');
  }

  setPosition(index: number, total: number): void {
    this.index = index;
    this.total = total;
    this.paintLabel();
  }

  private paintLabel(): void {
    const kind = this.cell.type === 'code' ? 'Code' : 'Markdown';
    this.element.setAttribute('aria-label', `${kind} cell ${this.index + 1} of ${this.total}`);
  }

  // ------------------------------------------------------------------ run state

  /** Applies the runner's state of this cell (status, counters, diagnostics, footer). Outputs are separate. */
  setState(st: CellRunState): void {
    this.state = st;
    this.paintState();
  }

  private paintState(): void {
    const st = this.state;
    const el = this.element;
    for (const c of ['running', 'queued', 'ok', 'error', 'stopped', 'stale', 'modified', 'collapsed']) el.classList.remove(c);
    if (this.cell.type === 'markdown' || !st) {
      this.count.textContent = '';
      this.setRunIcon(false);
      return;
    }
    if (st.status !== 'idle') el.classList.add(st.status);
    if (st.stale) el.classList.add('stale');
    if (st.modified) el.classList.add('modified');
    if (st.collapsed) el.classList.add('collapsed');
    this.count.textContent = st.status === 'running' ? '[*]' : st.status === 'queued' ? '[..]' : st.order !== null ? `[${st.order}]` : '[ ]';
    this.setRunIcon(st.status === 'running' || st.status === 'queued');
    this.paintDiagnostics(st);
    this.paintFooter(st);
  }

  private setRunIcon(running: boolean): void {
    const want = running ? 'debug-stop' : 'play';
    const cur = this.gutterBtn.querySelector('.codicon');
    if (cur && cur.classList.contains(`codicon-${want}`)) return;
    cur?.replaceWith(icon(want));
    const title = running ? 'Stop (I I)' : this.cell.type === 'code' ? 'Run cell (Ctrl+Enter)' : 'Render markdown (Shift+Enter)';
    this.gutterBtn.title = title;
    this.gutterBtn.setAttribute('aria-label', title);
  }

  private paintDiagnostics(st: CellRunState): void {
    clear(this.diags);
    const errs = errorDiagnostics(st.diagnostics);
    const warns = st.diagnostics.filter((d) => d.severity !== 'error');
    const rows = [...errs, ...warns];
    this.editor.setMarkers(st.diagnostics);
    if (rows.length === 0 && st.done && !st.done.ok && st.done.error && st.status !== 'stopped') {
      this.diags.append(h('div.nb-diag.error', null, h('span.nb-diag-msg', null, st.done.error)));
    }
    for (const d of rows) {
      const where = `line ${d.line}, column ${d.col}`;
      this.diags.appendChild(h<HTMLButtonElement>('button.nb-diag', {
        type: 'button', class: d.severity, title: `Go to ${where}`,
        onclick: () => this.editor.setCursor(d.line, d.col),
      }, icon(d.severity === 'error' ? 'error' : d.severity === 'warning' ? 'warning' : 'info'),
      h('span.nb-diag-where', null, where), h('span.nb-diag-msg', null, d.message),
      d.hint ? h('span.nb-diag-hint', null, d.hint) : null));
    }
    this.diags.classList.toggle('fx-hidden', this.diags.childElementCount === 0);
  }

  private paintFooter(st: CellRunState): void {
    clear(this.footer);
    const parts: Array<HTMLElement> = [];
    if (st.status === 'running') parts.push(h('span', null, st.phase === 'compiling' ? 'Compiling...' : st.phase ? `${st.phase[0]!.toUpperCase()}${st.phase.slice(1)}...` : 'Running...'));
    else if (st.status === 'queued') parts.push(h('span', null, 'Waiting for the cells before it'));
    else if (st.done) {
      parts.push(h('span', null, st.status === 'stopped' ? `Stopped after ${fmtMs(st.done.ms.total)}` : `${fmtMs(st.done.ms.total)}`));
      if (st.done.ok) {
        parts.push(h('span.nb-sub', { title: `compile ${st.done.cache.compile}, data ${st.done.cache.data}` }, `compile ${fmtMs(st.done.ms.compile)}, run ${fmtMs(st.done.ms.run)}`));
        if (fromCache(st.done)) parts.push(h('span.fx-badge.ok', { title: 'Nothing was compiled and no data was parsed: everything came from the cache' }, 'cached'));
        else if (st.done.cache.data === 'hit') parts.push(h('span.fx-badge', { title: 'The data was served from the parsed-data cache' }, 'data cached'));
      }
    }
    if (st.stale) parts.push(h('span.fx-badge.warn', { title: 'A variable this cell uses changed type in a later cell' }, 'stale: run again'));
    else if (st.modified) parts.push(h('span.fx-badge.warn', { title: 'The cell was edited after it ran' }, 'edited'));
    if (st.collapsed && st.items.length) parts.push(h('span.fx-muted', null, 'Output hidden (O)'));
    for (const p of parts) this.footer.appendChild(p);
    this.footer.classList.toggle('fx-hidden', parts.length === 0);
  }

  // ------------------------------------------------------------------ outputs

  renderOutputs(items: readonly OutItem[]): void {
    this.outputs.render(items);
  }

  textChanged(item: OutItem): void {
    this.outputs.text(item);
  }

  outputAdded(item: OutItem): void {
    this.outputs.add(item);
  }

  clearOutputs(): void {
    this.outputs.clear();
  }

  setCell(cell: Cell): void {
    this.cell = cell;
  }

  get scrollTarget(): HTMLElement {
    return this.element;
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.editor.dispose();
    this.outputs.dispose();
    this.element.remove();
  }
}
