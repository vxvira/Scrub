// The notebook editor registered for `.scrubnb` files: a list of cells with command and edit mode, a toolbar, a session
// of its own in the sidecar, save/revert/reload and the glue between the model, the runner and the cell views.

import type { Editor, EditorContext } from '../../api.ts';
import { DisposableStore } from '../../lib/disposable.ts';
import { clear, debounce, h } from '../../lib/dom.ts';
import { basename, dirname, fileUri, join } from '../../lib/paths.ts';
import { errMessage } from '../common/files.ts';
import { api, notifyError, openPath, rpc, svc } from '../host.ts';
import { perform, type ActionTarget } from './actions.ts';
import type { CellAction, CellEditor } from './cell-editor.ts';
import { CellView, type CellHost } from './cell-view.ts';
import type { CellData } from './format.ts';
import { CommandModeKeys, COMMAND_MODE_HELP, type NbAction } from './keymap.ts';
import { LivePool } from './live-pool.ts';
import { NotebookModel, type Cell, type ModelChange } from './model.ts';
import { NotebookFile } from './notebook-file.ts';
import { planRun } from './queue.ts';
import { NotebookRunner, type CellEvent } from './runner.ts';
import { sessions } from './sessions.ts';
import { NotebookToolbar } from './toolbar.ts';
import '../styles/base.css';
import '../styles/notebook.css';

const LIVE_EDITORS = 6;
const DIAGNOSE_MS = 500;

/** The notebook the commands act on: the last one that was shown. */
let shown: NotebookEditor | null = null;

export function activeNotebook(): NotebookEditor | null {
  return shown;
}

export class NotebookEditor implements Editor, ActionTarget, CellHost {
  readonly type = 'notebook';
  readonly path: string;
  readonly element: HTMLElement;
  readonly model: NotebookModel;
  readonly runner: NotebookRunner;
  readonly pool = new LivePool<CellEditor>(LIVE_EDITORS);

  private readonly ctx: EditorContext;
  private readonly file: NotebookFile;
  private readonly store = new DisposableStore();
  private readonly views = new Map<string, CellView>();
  private readonly list: HTMLElement;
  private readonly endBar: HTMLElement;
  private readonly help: HTMLElement;
  private readonly toolbar: NotebookToolbar;
  private readonly keys = new CommandModeKeys();
  private selected: string | null = null;
  private version = 0;
  private savedVersion = 0;
  private scrollTop = 0;
  private diagTimers = new Map<string, number>();
  private diagSeq = new Map<string, number>();
  private saveTimer: number | undefined;
  private conflict = false;
  private disposed = false;

  constructor(path: string, ctx: EditorContext, file: NotebookFile, cells: readonly CellData[]) {
    this.path = path;
    this.ctx = ctx;
    this.file = file;
    this.model = new NotebookModel(cells.length ? cells : [{ type: 'code', source: '' }]);
    this.runner = new NotebookRunner(path, this.model);

    this.toolbar = new NotebookToolbar({
      runAll: () => this.runner.run(planRun(this.model.cells, 'all')),
      runAbove: () => this.runner.runScope('above', this.selectedIndex()),
      runBelow: () => this.runner.runScope('fromHere', this.selectedIndex()),
      stop: () => this.runner.interrupt(),
      restart: () => { void this.runner.restart().catch((e) => notifyError(`Could not restart the session: ${errMessage(e)}`)); },
      clearOutputs: () => this.runner.clearOutputs(),
      addCell: (t) => this.addCell(t),
      toggleHelp: () => this.help.classList.toggle('fx-hidden'),
      save: () => { void this.save(); },
    });
    this.help = this.buildHelp();
    this.endBar = h('div.nb-end', null,
      h<HTMLButtonElement>('button.fx-btn', { type: 'button', onclick: () => this.addCell('code', true) }, '+ Code'),
      h<HTMLButtonElement>('button.fx-btn', { type: 'button', onclick: () => this.addCell('markdown', true) }, '+ Markdown'));
    this.list = h('div.nb-list.fx-scroll', { role: 'list', 'aria-label': `Notebook ${basename(path)}` }, this.endBar);
    this.element = h('div.nb', null, this.toolbar.element, this.help, this.list);
    this.element.addEventListener('keydown', (e) => this.onKeyDown(e));
    this.applyFont();

    this.store.add(this.model.onDidChange.event((c) => this.onModel(c)));
    this.store.add(this.runner.onDidChangeCell.event((e) => this.onRunnerCell(e)));
    this.store.add(this.runner.onDidChangeKernel.event(() => this.updateToolbar()));
    this.store.add(this.runner.queue.onDidChange.event(() => this.updateToolbar()));
    this.store.add(api().bus.on('config.changed', () => this.applyFont()));
    this.store.add(api().bus.on('layout.changed', debounce(() => this.applyFont(), 100)));
    this.store.add(file.watch((c) => this.onDiskChange(c)));

    this.rebuild();
    this.updateToolbar();
  }

  // ------------------------------------------------------------------ Editor interface

  onShow(): void {
    shown = this;
    sessions.setActivePath(this.path);
    this.list.scrollTop = this.scrollTop;
    this.updateToolbar();
  }

  onHide(): void {
    this.scrollTop = this.list.scrollTop;
    if (shown === this) shown = null;
  }

  layout(width: number, height: number): void {
    this.element.style.width = `${width}px`;
    this.element.style.height = `${height}px`;
  }

  focus(): void {
    const id = this.selected ?? this.model.at(0)?.id;
    if (id) { this.select(id); this.views.get(id)?.focusCell(); }
  }

  isDirty(): boolean {
    return this.version !== this.savedVersion;
  }

  async save(): Promise<boolean> {
    const v = this.version;
    const ok = await this.file.save(this.model.toData());
    if (ok) this.markSaved(v);
    return ok;
  }

  async saveAs(): Promise<boolean> {
    const base = dirname(this.path);
    const sep = base.includes('\\') ? '\\' : '/';
    const target = await window.scrub.dialog.save({
      title: 'Save Notebook As',
      defaultPath: `${base}${sep}${basename(this.path)}`,
      filters: [{ name: 'Scrub notebook', extensions: ['scrubnb'] }, { name: 'All Files', extensions: ['*'] }],
    });
    if (!target) return false;
    if (!(await this.file.save(this.model.toData(), target))) return false;
    await svc().editors.replacePath(this, target);
    return true;
  }

  async revert(): Promise<void> {
    try {
      const { parsed } = await NotebookFile.open(this.path);
      this.reload(parsed.cells);
    } catch (e) {
      notifyError(`Could not reload ${basename(this.path)}: ${errMessage(e)}`);
    }
  }

  getCursor(): null {
    return null;
  }

  private markSaved(version: number): void {
    this.savedVersion = version;
    this.ctx.setDirty(this.isDirty());
    this.updateToolbar();
  }

  private reload(cells: readonly CellData[]): void {
    this.runner.states.clear();
    this.model.load(cells.length ? cells : [{ type: 'code', source: '' }]);
    this.savedVersion = this.version;
    this.ctx.setDirty(false);
    this.updateToolbar();
  }

  private onDiskChange(cells: CellData[]): void {
    if (this.disposed) return;
    if (!this.isDirty()) { this.reload(cells); return; }
    if (this.conflict) return;
    this.conflict = true;
    svc().notifications.warn(`${basename(this.path)} changed on disk, and you have unsaved edits.`, {
      id: `nbconflict:${this.path}`,
      actions: [
        { label: 'Load disk version', run: () => { this.conflict = false; this.reload(cells); } },
        { label: 'Keep mine', run: () => { this.conflict = false; } },
      ],
    });
  }

  // ------------------------------------------------------------------ model <-> views

  private rebuild(): void {
    for (const v of this.views.values()) v.dispose();
    this.views.clear();
    this.pool.clear();
    this.selected = null;
    for (const c of this.model.cells) this.list.insertBefore(this.makeView(c).element, this.endBar);
    this.refreshPositions();
    const first = this.model.at(0);
    if (first) this.select(first.id);
  }

  private makeView(cell: Cell): CellView {
    const v = new CellView(cell, this);
    this.views.set(cell.id, v);
    v.element.setAttribute('role', 'listitem');
    const st = this.runner.states.get(cell.id);
    if (st) { v.setState(st); v.renderOutputs(st.items); }
    return v;
  }

  private refreshPositions(): void {
    const n = this.model.length;
    this.model.cells.forEach((c, i) => this.views.get(c.id)?.setPosition(i, n));
  }

  private onModel(ch: ModelChange): void {
    this.version++;
    this.ctx.setDirty(this.isDirty());
    if (this.isDirty()) this.ctx.pin();
    switch (ch.kind) {
      case 'reset':
        this.rebuild();
        break;
      case 'insert': {
        const v = this.makeView(ch.cell);
        const next = this.model.at(ch.index + 1);
        this.list.insertBefore(v.element, next ? this.views.get(next.id)!.element : this.endBar);
        this.refreshPositions();
        break;
      }
      case 'remove': {
        const v = this.views.get(ch.cell.id);
        v?.dispose();
        this.views.delete(ch.cell.id);
        this.cancelDiagnose(ch.cell.id);
        if (this.selected === ch.cell.id) this.selected = null;
        this.refreshPositions();
        break;
      }
      case 'move': {
        const v = this.views.get(ch.cell.id);
        const next = this.model.at(ch.to + 1);
        if (v) this.list.insertBefore(v.element, next ? this.views.get(next.id)!.element : this.endBar);
        this.refreshPositions();
        break;
      }
      case 'type': {
        this.views.get(ch.cell.id)?.applyType();
        if (ch.cell.type === 'code') this.scheduleDiagnose(ch.cell.id);
        break;
      }
      case 'source': {
        this.views.get(ch.cell.id)?.setSource(ch.cell.source);
        this.runner.markModified(ch.cell.id);
        this.scheduleDiagnose(ch.cell.id);
        break;
      }
    }
    this.scheduleAutoSave();
    this.updateToolbar();
  }

  private onRunnerCell(e: CellEvent): void {
    const v = this.views.get(e.id);
    if (!v) return;
    switch (e.kind) {
      case 'text': v.textChanged(e.item); break;
      case 'output': v.outputAdded(e.item); break;
      case 'cleared': v.clearOutputs(); v.setState(this.runner.state(e.id)); break;
      default: v.setState(this.runner.state(e.id)); break;
    }
  }

  // ------------------------------------------------------------------ selection and modes

  private selectedIndex(): number {
    return this.selected ? this.model.indexOf(this.selected) : Math.max(0, this.model.length - 1);
  }

  select(id: string, opts: { reveal?: boolean } = {}): void {
    const v = this.views.get(id);
    if (!v) return;
    if (this.selected && this.selected !== id) this.views.get(this.selected)?.setSelected(false);
    this.selected = id;
    v.setSelected(true);
    if (opts.reveal) {
      v.element.scrollIntoView({ block: 'nearest' });
      v.focusCell();
    }
  }

  edit(id: string): void {
    this.select(id);
    this.views.get(id)?.enterEdit();
  }

  render(id: string): void {
    this.views.get(id)?.exitEdit(true);
  }

  commandMode(): void {
    if (this.selected) this.views.get(this.selected)?.focusCell();
  }

  private addCell(type: 'code' | 'markdown', atEnd = false): void {
    const idx = atEnd ? this.model.length : this.selectedIndex() + 1;
    const c = this.model.insert(idx, type);
    this.select(c.id, { reveal: true });
    this.edit(c.id);
  }

  /** Runs a command-mode action on the selected cell. Used by the commands and the toolbar. */
  doAction(action: NbAction): void {
    const id = this.selected ?? this.model.at(0)?.id;
    if (id) perform(this, action, id);
  }

  private onKeyDown(e: KeyboardEvent): void {
    const t = e.target as HTMLElement;
    if (t.closest('.monaco-editor, input, textarea, select, [contenteditable="true"]')) return;
    const cellEl = t.closest('.nb-cell');
    if (!cellEl || (t !== cellEl && !t.classList.contains('nb-md'))) return;
    if (e.key === 'F1' || e.key === 'Tab') return;
    const id = (cellEl as HTMLElement).dataset.id;
    if (!id) return;
    if (id !== this.selected) this.select(id);
    const action = this.keys.handle(e);
    if (!action) return;
    e.preventDefault();
    e.stopPropagation();
    perform(this, action, id);
  }

  // ------------------------------------------------------------------ CellHost

  onInput(id: string, text: string): void {
    this.model.setSource(id, text);
  }

  onCellAction(id: string, action: CellAction): void {
    const v = this.views.get(id);
    if (!v) return;
    switch (action) {
      case 'exit': v.exitEdit(true); break;
      case 'run': perform(this, 'run', id); break;
      case 'runAdvance': perform(this, 'runAdvance', id); break;
      case 'runInsert': perform(this, 'runInsert', id); break;
      case 'up':
      case 'down': {
        const i = this.model.indexOf(id) + (action === 'up' ? -1 : 1);
        const n = this.model.at(i);
        if (!n) break;
        if (n.type === 'code') {
          this.select(n.id, { reveal: true });
          this.views.get(n.id)?.cellEditor.focus(action === 'up');
        } else this.select(n.id, { reveal: true });
        break;
      }
    }
  }

  onSplit(id: string, offset: number): void {
    const c = this.model.split(id, offset);
    if (c) this.edit(c.id);
  }

  onFocusChange(id: string, focused: boolean): void {
    if (focused) this.select(id);
  }

  onActivate(id: string): void {
    this.select(id);
  }

  command(id: string, action: NbAction): void {
    this.select(id);
    perform(this, action, id);
  }

  stop(id: string): void {
    if (this.runner.queue.running === id) this.runner.interrupt();
    else this.runner.queue.remove(id);
  }

  resolveImage(src: string): string {
    if (/^(?:[a-z][a-z0-9+.-]*:|\/\/|#)/i.test(src)) return src;
    return fileUri(join(dirname(this.path), decodeURIComponent(src)));
  }

  openLink(href: string): boolean {
    if (href.startsWith('#')) return true;
    if (/^https?:/i.test(href)) return false;
    if (/^[a-z][a-z0-9+.-]*:/i.test(href)) return true;
    void openPath(join(dirname(this.path), decodeURIComponent(href.split('#')[0]!)), { preview: false });
    return true;
  }

  // ------------------------------------------------------------------ diagnostics, autosave, toolbar, fonts

  private scheduleDiagnose(id: string): void {
    const cell = this.model.get(id);
    if (!cell || cell.type !== 'code') return;
    const old = this.diagTimers.get(id);
    if (old !== undefined) window.clearTimeout(old);
    this.diagTimers.set(id, window.setTimeout(() => { this.diagTimers.delete(id); void this.diagnose(id); }, DIAGNOSE_MS));
  }

  private cancelDiagnose(id: string): void {
    const t = this.diagTimers.get(id);
    if (t !== undefined) window.clearTimeout(t);
    this.diagTimers.delete(id);
    this.diagSeq.delete(id);
  }

  private async diagnose(id: string): Promise<void> {
    const cell = this.model.get(id);
    if (!cell || cell.type !== 'code' || this.disposed) return;
    const seq = (this.diagSeq.get(id) ?? 0) + 1;
    this.diagSeq.set(id, seq);
    try {
      const r = await rpc<{ diagnostics?: never[] }>('diagnose', { text: cell.source, path: this.path, session: this.runner.session, cell: String(this.model.indexOf(id)) }, true);
      if (this.disposed || this.diagSeq.get(id) !== seq) return;
      this.views.get(id)?.cellEditor.setMarkers(r?.diagnostics ?? []);
    } catch {
      /* the engine may be starting or restarting: no live squiggles then */
    }
  }

  private scheduleAutoSave(): void {
    if (this.saveTimer !== undefined) { window.clearTimeout(this.saveTimer); this.saveTimer = undefined; }
    if (!svc().documents.autoSave || !this.isDirty()) return;
    this.saveTimer = window.setTimeout(() => { this.saveTimer = undefined; if (this.isDirty()) void this.save(); }, 1000);
  }

  private updateToolbar(): void {
    this.toolbar.update({ kernel: this.runner.kernel, busy: this.runner.queue.busy, last: this.runner.lastDone, dirty: this.isDirty() });
  }

  private applyFont(): void {
    for (const v of this.views.values()) v.cellEditor.applyFont();
  }

  private buildHelp(): HTMLElement {
    const rows = COMMAND_MODE_HELP.map(([k, d]) => h('tr', null, h('td', null, h('kbd', null, k)), h('td', null, d)));
    return h('div.nb-help.fx-hidden', { role: 'region', 'aria-label': 'Notebook keyboard shortcuts' },
      h('p.fx-muted', null, 'Command mode (a cell is selected, no cursor in it):'),
      h('table', null, rows),
      h('p.fx-muted', null, 'In a cell: Esc leaves the editor, Shift+Enter runs and moves on, Ctrl+Enter runs, Alt+Enter runs and inserts a cell, Ctrl+Shift+- splits the cell at the cursor.'));
  }

  // ------------------------------------------------------------------ lifecycle

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    if (shown === this) shown = null;
    if (this.saveTimer !== undefined) window.clearTimeout(this.saveTimer);
    for (const id of [...this.diagTimers.keys()]) this.cancelDiagnose(id);
    this.store.dispose();
    this.runner.dispose();
    for (const v of this.views.values()) v.dispose();
    this.views.clear();
    this.pool.clear();
    this.toolbar.dispose();
    clear(this.element);
    this.element.remove();
  }
}

/** Opens `path` and builds its editor (the provider's `create`). */
export async function createNotebookEditor(path: string, ctx: EditorContext): Promise<Editor> {
  const { file, parsed } = await NotebookFile.open(path);
  return new NotebookEditor(path, ctx, file, parsed.cells);
}
