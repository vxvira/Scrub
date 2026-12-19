// Explorer: a lazily loaded, virtualized file tree for the workspace folder, with inline create/rename, drag to move,
// a context menu, live refresh from file watching, and an outline of the active file below.

import { bus, executeCommand, registerCommand, registerView, services, type ViewContext } from '../api.ts';
import { DisposableStore, toDisposable } from '../lib/disposable.ts';
import { append, debounce, h, icon, rafThrottle } from '../lib/dom.ts';
import { basename, dirname, isUnder, join, pathKey, relative } from '../lib/paths.ts';
import type { MenuItem } from '../workbench/context-menu.ts';
import { checkName, createFile, createFolder, deletePath, movePath, renamePath } from './explorer-ops.ts';
import { createOutline } from './outline.ts';

const ROW_H = 22;
const HIDDEN = /^(\.git|\.DS_Store|Thumbs\.db|desktop\.ini)$/i;
const DRAG_MIME = 'application/x-scrub-path';

interface TreeNode {
  path: string;
  name: string;
  isDir: boolean;
  depth: number;
  expanded: boolean;
  children: TreeNode[] | null;
  loading: boolean;
  parent: TreeNode | null;
}

type Editing =
  | { kind: 'new-file' | 'new-folder'; parent: TreeNode; value: string; error: string | null }
  | { kind: 'rename'; node: TreeNode; value: string; error: string | null };

interface Row {
  node: TreeNode | null; // null = the inline "new" input row
  depth: number;
}

const FILE_ICONS: Record<string, string> = {
  '.scrub': 'file-code', '.scrubnb': 'notebook', '.csv': 'table', '.tsv': 'table', '.parquet': 'database', '.scol': 'database',
  '.json': 'json', '.md': 'markdown', '.toml': 'settings-gear', '.theme': 'symbol-color', '.scrubmap': 'settings-gear',
  '.chart': 'graph', '.py': 'file-code', '.cpp': 'file-code', '.h': 'file-code', '.rs': 'file-code', '.txt': 'file-text',
  '.png': 'file-media', '.jpg': 'file-media', '.svg': 'file-media', '.exe': 'file-binary', '.dll': 'file-binary',
};

function fileIcon(name: string): string {
  const i = name.lastIndexOf('.');
  return (i > 0 && FILE_ICONS[name.slice(i).toLowerCase()]) || 'file';
}

function compareNodes(a: TreeNode, b: TreeNode): number {
  if (a.isDir !== b.isDir) return a.isDir ? -1 : 1;
  return a.name.localeCompare(b.name, undefined, { numeric: true, sensitivity: 'base' });
}

class ExplorerTree {
  private root: TreeNode | null = null;
  private rows: Row[] = [];
  private selected: string | null = null;
  private editing: Editing | null = null;
  private version = 0;
  private renderedKey = '';
  private diagLevel = new Map<string, 'error' | 'warning'>();
  private reloads = new Map<string, number>();
  readonly element: HTMLElement;
  private scroller: HTMLElement;
  private canvas: HTMLElement;
  private rowsHost: HTMLElement;
  private empty: HTMLElement;
  private store = new DisposableStore();

  constructor() {
    this.canvas = h('div.tree-canvas');
    this.rowsHost = h('div.tree-rows');
    this.canvas.appendChild(this.rowsHost);
    this.scroller = h('div.tree-scroller', { role: 'tree', tabindex: '0', 'aria-label': 'File explorer' }, this.canvas);
    this.empty = h('div.explorer-empty');
    this.element = h('div.explorer-tree', null, this.scroller, this.empty);

    const draw = rafThrottle(() => this.draw(false));
    this.scroller.addEventListener('scroll', draw);
    this.store.add(toDisposable(() => this.resizeObs.disconnect()));
    this.resizeObs.observe(this.scroller);
    this.scroller.addEventListener('keydown', (e) => this.onKey(e));
    this.scroller.addEventListener('contextmenu', (e) => { if (e.target === this.scroller || e.target === this.canvas) { e.preventDefault(); this.contextMenu(null, { x: e.clientX, y: e.clientY }); } });
    this.wireRootDrop();

    this.store.add(services.workspace.onDidChangeRoot.event(() => this.setRoot()));
    this.store.add(services.workspace.onDidChangeFiles.event((p) => this.onFileChanged(p)));
    this.store.add(bus.on('editor.activeChanged', (e) => {
      const p = (e as { path: string | null }).path;
      if (p && services.layout.sidebarVisible && services.layout.activeSidebarView === 'explorer') void this.reveal(p, false);
    }));
    this.store.add(services.diagnostics.onDidChange.event(() => this.updateDiagnostics()));
    this.setRoot();
  }

  private resizeObs = new ResizeObserver(() => this.draw(false));

  dispose(): void {
    for (const t of this.reloads.values()) window.clearTimeout(t);
    this.store.dispose();
  }

  // ------------------------------------------------------------------------------------------
  // Model

  private setRoot(): void {
    const root = services.workspace.root;
    this.editing = null;
    this.selected = null;
    if (!root) {
      this.root = null;
      this.rebuild();
      return;
    }
    this.root = { path: root, name: basename(root), isDir: true, depth: -1, expanded: true, children: null, loading: false, parent: null };
    this.rebuild();
    void this.load(this.root);
  }

  private async load(node: TreeNode): Promise<void> {
    if (node.loading) return;
    node.loading = true;
    try {
      const entries = await window.scrub.fs.readDir(node.path);
      const old = new Map((node.children ?? []).map((c) => [c.name, c]));
      node.children = entries
        .filter((e) => !HIDDEN.test(e.name))
        .map((e): TreeNode => {
          const prev = old.get(e.name);
          if (prev && prev.isDir === e.isDirectory) return prev;
          return { path: e.path, name: e.name, isDir: e.isDirectory, depth: node.depth + 1, expanded: false, children: null, loading: false, parent: node };
        })
        .sort(compareNodes);
    } catch (e) {
      node.children = [];
      node.expanded = false;
      services.notifications.error(`Cannot read folder ${node.path}: ${(e as { message?: string }).message ?? String(e)}`, { id: `readdir:${node.path}` });
    } finally {
      node.loading = false;
    }
    this.rebuild();
  }

  private onFileChanged(p: string): void {
    if (!this.root) return;
    // Reload the nearest loaded folder: the changed path itself if it is a loaded folder, else its parent.
    let dir = this.find(p) ?? this.find(dirname(p));
    if (dir && !dir.isDir) dir = dir.parent;
    if (!dir || dir.children === null) return;
    const key = dir.path;
    const prev = this.reloads.get(key);
    if (prev !== undefined) window.clearTimeout(prev);
    this.reloads.set(key, window.setTimeout(() => { this.reloads.delete(key); if (dir) void this.load(dir); }, 150));
  }

  private find(path: string): TreeNode | null {
    if (!this.root) return null;
    if (pathKey(path) === pathKey(this.root.path)) return this.root;
    if (!isUnder(path, this.root.path)) return null;
    let cur: TreeNode = this.root;
    const rel = relative(this.root.path, path) ?? '';
    for (const part of rel.split(/[\\/]/).filter(Boolean)) {
      const next: TreeNode | undefined = cur.children?.find((c) => c.name.toLowerCase() === part.toLowerCase());
      if (!next) return null;
      cur = next;
    }
    return cur;
  }

  private rebuild(): void {
    const rows: Row[] = [];
    const walk = (n: TreeNode) => {
      for (const c of n.children ?? []) {
        rows.push({ node: c, depth: c.depth });
        if (c.isDir && c.expanded) {
          if (this.editing && this.editing.kind !== 'rename' && this.editing.parent === c) rows.push({ node: null, depth: c.depth + 1 });
          walk(c);
        }
      }
    };
    if (this.root) {
      if (this.editing && this.editing.kind !== 'rename' && this.editing.parent === this.root) rows.push({ node: null, depth: 0 });
      walk(this.root);
    }
    this.rows = rows;
    this.version++;
    this.updateDiagnostics(false);
    this.draw(true);
  }

  // ------------------------------------------------------------------------------------------
  // Rendering

  private draw(force: boolean): void {
    const hasRoot = this.root !== null;
    this.empty.style.display = hasRoot ? 'none' : '';
    this.scroller.style.display = hasRoot ? '' : 'none';
    if (!hasRoot) { this.renderEmpty(); return; }
    this.canvas.style.height = `${this.rows.length * ROW_H}px`;
    const top = this.scroller.scrollTop;
    const vh = this.scroller.clientHeight || 600;
    const first = Math.max(0, Math.floor(top / ROW_H) - 6);
    const last = Math.min(this.rows.length, Math.ceil((top + vh) / ROW_H) + 6);
    const key = `${this.version}:${first}:${last}:${this.selected}`;
    if (!force && key === this.renderedKey) return;
    this.renderedKey = key;
    const frag = document.createDocumentFragment();
    let focusInput: HTMLInputElement | null = null;
    for (let i = first; i < last; i++) {
      const row = this.rows[i]!;
      const el = this.buildRow(row, i);
      if (el.querySelector('input')) focusInput = el.querySelector('input');
      frag.appendChild(el);
    }
    this.rowsHost.replaceChildren(frag);
    if (focusInput && document.activeElement !== focusInput) {
      focusInput.focus();
      const dot = focusInput.value.lastIndexOf('.');
      focusInput.setSelectionRange(0, this.editing?.kind === 'rename' && dot > 0 ? dot : focusInput.value.length);
    }
  }

  private renderEmpty(): void {
    this.empty.replaceChildren(
      h('p', null, 'You have not opened a folder yet.'),
      h('button.btn-primary', { onclick: () => void executeCommand('file.openFolder').catch(() => undefined) }, 'Open Folder'),
      ...(services.workspace.recent().length ? [h('p.muted', null, 'Or pick a recent folder from the Welcome tab.')] : []));
  }

  private buildRow(row: Row, index: number): HTMLElement {
    const n = row.node;
    const padding = 8 + row.depth * 8 + (n && !n.isDir ? 16 : 0) + (n === null ? 16 : 0);
    const el = h('div.tree-row', { role: 'treeitem', style: `top:${index * ROW_H}px;padding-left:${padding}px` });
    const ed = this.editing;
    if (n === null || (ed?.kind === 'rename' && ed.node === n)) {
      const folderish = n === null ? ed?.kind === 'new-folder' : n.isDir;
      const input = h<HTMLInputElement>('input.tree-input', { type: 'text', spellcheck: 'false', 'aria-label': 'Name', value: ed?.value ?? '' });
      input.value = ed?.value ?? '';
      input.addEventListener('input', () => { if (this.editing) { this.editing.value = input.value; void this.validate(input); } });
      input.addEventListener('keydown', (e) => {
        e.stopPropagation();
        if (e.key === 'Enter') { e.preventDefault(); void this.commit(); }
        else if (e.key === 'Escape') { e.preventDefault(); this.cancelEdit(); }
      });
      // A redraw replaces the input and refocuses the new one; only a real focus loss cancels.
      input.addEventListener('blur', () => {
        window.setTimeout(() => {
          if (this.editing && !(document.activeElement as HTMLElement | null)?.classList.contains('tree-input')) this.cancelEdit();
        }, 80);
      });
      append(el, [n && n.isDir ? icon('chevron-right') : null, icon(folderish ? 'folder' : fileIcon(ed?.value || '')), input]);
      if (ed?.error) el.appendChild(h('div.tree-error', { role: 'alert' }, ed.error));
      return el;
    }
    const level = this.diagLevel.get(pathKey(n.path));
    el.classList.toggle('selected', this.selected === n.path);
    if (level) el.classList.add(`has-${level}`);
    el.dataset.path = n.path;
    el.title = n.path;
    el.draggable = true;
    if (n.isDir) el.setAttribute('aria-expanded', String(n.expanded));
    append(el, [
      n.isDir ? icon(n.expanded ? 'chevron-down' : 'chevron-right', 'tree-twistie') : null,
      icon(n.isDir ? (n.expanded ? 'folder-opened' : 'folder') : fileIcon(n.name), 'tree-icon'),
      h('span.tree-label', null, n.name),
      n.loading ? icon('loading', 'codicon-modifier-spin tree-spin') : null]);
    el.addEventListener('click', (e) => this.onClick(n, e));
    el.addEventListener('dblclick', () => { if (!n.isDir) void services.editors.openFile(n.path, { preview: false }); });
    el.addEventListener('contextmenu', (e) => { e.preventDefault(); this.select(n.path); this.contextMenu(n, { x: e.clientX, y: e.clientY }); });
    el.addEventListener('dragstart', (e) => {
      e.dataTransfer?.setData(DRAG_MIME, n.path);
      e.dataTransfer?.setData('text/plain', n.path);
      if (e.dataTransfer) e.dataTransfer.effectAllowed = 'copyMove';
    });
    if (n.isDir) this.wireDrop(el, n);
    return el;
  }

  private select(path: string | null): void {
    this.selected = path;
    this.draw(true);
  }

  private onClick(n: TreeNode, e: MouseEvent): void {
    this.selected = n.path;
    this.scroller.focus();
    if (n.isDir) {
      this.toggle(n);
    } else {
      this.draw(true);
      void services.editors.openFile(n.path, { preview: !e.ctrlKey && !e.metaKey, group: e.altKey ? 'side' : 'active' });
    }
  }

  private toggle(n: TreeNode, expand?: boolean): void {
    n.expanded = expand ?? !n.expanded;
    if (n.expanded && n.children === null) void this.load(n);
    this.rebuild();
  }

  collapseAll(): void {
    const walk = (n: TreeNode) => { for (const c of n.children ?? []) { c.expanded = false; walk(c); } };
    if (this.root) walk(this.root);
    this.rebuild();
  }

  refresh(): void {
    const walk = (n: TreeNode) => { if (n.children !== null) { void this.load(n); for (const c of n.children) if (c.isDir) walk(c); } };
    if (this.root) walk(this.root);
  }

  private updateDiagnostics(redraw = true): void {
    const next = new Map<string, 'error' | 'warning'>();
    for (const e of services.diagnostics.all()) {
      const k = pathKey(e.path);
      if (e.diag.severity === 'error') next.set(k, 'error');
      else if (e.diag.severity === 'warning' && next.get(k) !== 'error') next.set(k, 'warning');
    }
    const same = next.size === this.diagLevel.size && [...next].every(([k, v]) => this.diagLevel.get(k) === v);
    this.diagLevel = next;
    if (!same && redraw) { this.version++; this.draw(true); }
  }

  // ------------------------------------------------------------------------------------------
  // Reveal

  async reveal(path: string, focus: boolean): Promise<void> {
    if (!this.root || !isUnder(path, this.root.path)) return;
    const parts = (relative(this.root.path, path) ?? '').split(/[\\/]/).filter(Boolean);
    let cur = this.root;
    for (let i = 0; i < parts.length; i++) {
      if (cur.children === null) await this.load(cur);
      const next = cur.children?.find((c) => c.name.toLowerCase() === parts[i]!.toLowerCase());
      if (!next) return;
      if (i < parts.length - 1) next.expanded = true;
      cur = next;
    }
    this.selected = cur.path;
    this.rebuild();
    const idx = this.rows.findIndex((r) => r.node === cur);
    if (idx >= 0) {
      const top = idx * ROW_H;
      if (top < this.scroller.scrollTop || top + ROW_H > this.scroller.scrollTop + this.scroller.clientHeight) {
        this.scroller.scrollTop = Math.max(0, top - this.scroller.clientHeight / 2);
      }
    }
    if (focus) this.scroller.focus();
  }

  // ------------------------------------------------------------------------------------------
  // Keyboard

  private onKey(e: KeyboardEvent): void {
    if (this.editing) return;
    const idx = this.rows.findIndex((r) => r.node?.path === this.selected);
    const node = idx >= 0 ? this.rows[idx]!.node : null;
    const moveTo = (i: number) => {
      const r = this.rows[Math.max(0, Math.min(this.rows.length - 1, i))];
      if (!r?.node) return;
      this.selected = r.node.path;
      const top = this.rows.indexOf(r) * ROW_H;
      if (top < this.scroller.scrollTop) this.scroller.scrollTop = top;
      else if (top + ROW_H > this.scroller.scrollTop + this.scroller.clientHeight) this.scroller.scrollTop = top + ROW_H - this.scroller.clientHeight;
      this.draw(true);
    };
    switch (e.key) {
      case 'ArrowDown': e.preventDefault(); moveTo(idx + 1); break;
      case 'ArrowUp': e.preventDefault(); moveTo(idx < 0 ? 0 : idx - 1); break;
      case 'Home': e.preventDefault(); moveTo(0); break;
      case 'End': e.preventDefault(); moveTo(this.rows.length - 1); break;
      case 'ArrowRight':
        if (node?.isDir) { e.preventDefault(); if (!node.expanded) this.toggle(node, true); else moveTo(idx + 1); }
        break;
      case 'ArrowLeft':
        if (node) {
          e.preventDefault();
          if (node.isDir && node.expanded) this.toggle(node, false);
          else if (node.parent && node.parent !== this.root) { this.selected = node.parent.path; this.draw(true); }
        }
        break;
      case 'Enter':
        if (node) { e.preventDefault(); if (node.isDir) this.toggle(node); else void services.editors.openFile(node.path, { preview: false }); }
        break;
      case 'F2': if (node) { e.preventDefault(); this.startRename(node); } break;
      case 'Delete': if (node) { e.preventDefault(); void this.remove(node); } break;
      default: break;
    }
  }

  // ------------------------------------------------------------------------------------------
  // Editing

  startCreate(kind: 'new-file' | 'new-folder'): void {
    if (!this.root) { void executeCommand('file.openFolder').catch(() => undefined); return; }
    const sel = this.selected ? this.find(this.selected) : null;
    const parent = sel ? (sel.isDir ? sel : sel.parent ?? this.root) : this.root;
    this.createIn(parent, kind);
  }

  createIn(parent: TreeNode, kind: 'new-file' | 'new-folder'): void {
    parent.expanded = true;
    this.editing = { kind, parent, value: '', error: null };
    const go = () => {
      this.rebuild();
      const idx = this.rows.findIndex((r) => r.node === null);
      if (idx >= 0) {
        const top = idx * ROW_H;
        if (top < this.scroller.scrollTop || top + ROW_H > this.scroller.scrollTop + this.scroller.clientHeight) this.scroller.scrollTop = Math.max(0, top - 60);
        this.draw(true);
      }
    };
    if (parent.children === null) void this.load(parent).then(go); else go();
  }

  startRename(node: TreeNode): void {
    if (node === this.root) return;
    this.editing = { kind: 'rename', node, value: node.name, error: null };
    this.rebuild();
  }

  private cancelEdit(): void {
    if (!this.editing) return;
    this.editing = null;
    this.rebuild();
    this.scroller.focus();
  }

  private async validate(input: HTMLInputElement): Promise<void> {
    const ed = this.editing;
    if (!ed) return;
    const parent = ed.kind === 'rename' ? dirname(ed.node.path) : ed.parent.path;
    const err = await checkName(parent, ed.value, ed.kind === 'rename' ? ed.node.name : undefined);
    if (this.editing !== ed) return;
    ed.error = err;
    input.classList.toggle('invalid', !!err);
    const row = input.parentElement;
    row?.querySelector('.tree-error')?.remove();
    if (err && row) row.appendChild(h('div.tree-error', { role: 'alert' }, err));
  }

  private async commit(): Promise<void> {
    const ed = this.editing;
    if (!ed) return;
    const parent = ed.kind === 'rename' ? dirname(ed.node.path) : ed.parent.path;
    const name = ed.value.trim();
    const err = await checkName(parent, name, ed.kind === 'rename' ? ed.node.name : undefined);
    if (err) { ed.error = err; this.draw(true); return; }
    this.editing = null;
    if (ed.kind === 'rename') {
      if (name !== ed.node.name) {
        const target = join(parent, name);
        if (await renamePath(ed.node.path, target)) {
          this.selected = target;
          const dirNode = ed.node.parent;
          if (dirNode) await this.load(dirNode);
        }
      } else this.rebuild();
    } else {
      const made = ed.kind === 'new-file' ? await createFile(parent, name) : await createFolder(parent, name);
      await this.load(ed.parent);
      if (made) {
        this.selected = made;
        this.draw(true);
        if (ed.kind === 'new-file') void services.editors.openFile(made, { preview: false });
      }
    }
    this.scroller.focus();
  }

  private async remove(node: TreeNode): Promise<void> {
    if (node === this.root) return;
    if (await deletePath(node.path, node.isDir) && node.parent) await this.load(node.parent);
  }

  // ------------------------------------------------------------------------------------------
  // Menus and drag/drop

  private contextMenu(n: TreeNode | null, at: { x: number; y: number }): void {
    const target = n ?? this.root;
    if (!target) return;
    const folder = target.isDir ? target : target.parent ?? this.root!;
    const items: MenuItem[] = [
      { label: 'New File...', run: () => this.createIn(folder, 'new-file') },
      { label: 'New Folder...', run: () => this.createIn(folder, 'new-folder') },
      { separator: true },
    ];
    if (n && !n.isDir) {
      items.push({ label: 'Open', run: () => { void services.editors.openFile(n.path, { preview: false }); } });
      items.push({ label: 'Open to the Side', run: () => { void services.editors.openFile(n.path, { preview: false, group: 'side' }); } });
      items.push({ separator: true });
    }
    items.push({ label: window.scrub.app.platform === 'darwin' ? 'Reveal in Finder' : 'Reveal in File Explorer', disabled: services.sync.remote, run: () => { void window.scrub.shell.showItemInFolder(target.path); } });
    items.push({ separator: true });
    items.push({ label: 'Copy Path', run: () => { void navigator.clipboard.writeText(target.path); } });
    items.push({ label: 'Copy Relative Path', run: () => { void navigator.clipboard.writeText((relative(this.root!.path, target.path) ?? target.path).replace(/\\/g, '/')); } });
    if (n && n !== this.root) {
      items.push({ separator: true });
      items.push({ label: 'Rename...', shortcut: 'F2', run: () => this.startRename(n) });
      items.push({ label: 'Delete', shortcut: 'Del', run: () => { void this.remove(n); } });
    }
    items.push({ separator: true });
    items.push({ label: 'Refresh', run: () => this.refresh() });
    services.contextMenu.show(items, at);
  }

  private wireDrop(el: HTMLElement, n: TreeNode): void {
    el.addEventListener('dragover', (e) => {
      if (!e.dataTransfer?.types.includes(DRAG_MIME)) return;
      e.preventDefault();
      if (e.dataTransfer) e.dataTransfer.dropEffect = 'move';
      el.classList.add('drop-target');
    });
    el.addEventListener('dragleave', () => el.classList.remove('drop-target'));
    el.addEventListener('drop', (e) => {
      el.classList.remove('drop-target');
      const src = e.dataTransfer?.getData(DRAG_MIME);
      if (!src) return;
      e.preventDefault();
      e.stopPropagation();
      void this.moveInto(src, n);
    });
  }

  private wireRootDrop(): void {
    this.scroller.addEventListener('dragover', (e) => {
      if (!e.dataTransfer?.types.includes(DRAG_MIME) || (e.target as HTMLElement).closest('.tree-row')) return;
      e.preventDefault();
    });
    this.scroller.addEventListener('drop', (e) => {
      const src = e.dataTransfer?.getData(DRAG_MIME);
      if (!src || !this.root || (e.target as HTMLElement).closest('.tree-row')) return;
      e.preventDefault();
      void this.moveInto(src, this.root);
    });
  }

  private async moveInto(src: string, dest: TreeNode): Promise<void> {
    const oldParent = this.find(dirname(src));
    const moved = await movePath(src, dest.path);
    if (!moved) return;
    dest.expanded = true;
    await this.load(dest);
    if (oldParent) await this.load(oldParent);
    this.selected = moved;
    this.draw(true);
  }
}

export function activateExplorer(): void {
  let tree: ExplorerTree | null = null;
  const debouncedRefresh = debounce(() => tree?.refresh(), 100);
  registerView('sidebar', {
    id: 'explorer', title: 'Explorer', icon: 'files', order: 10,
    render(container: HTMLElement, ctx: ViewContext) {
      const t = new ExplorerTree();
      tree = t;
      const outline = createOutline();
      container.append(t.element, outline.element);
      container.classList.add('explorer');
      ctx.setActions([
        { icon: 'new-file', title: 'New File...', run: () => t.startCreate('new-file') },
        { icon: 'new-folder', title: 'New Folder...', run: () => t.startCreate('new-folder') },
        { icon: 'refresh', title: 'Refresh Explorer', run: () => debouncedRefresh() },
        { icon: 'collapse-all', title: 'Collapse Folders in Explorer', run: () => t.collapseAll() },
      ]);
      const active = services.editors?.activeEditor()?.path;
      if (active) void t.reveal(active, false);
      return { dispose() { t.dispose(); outline.dispose(); if (tree === t) tree = null; } };
    },
  });
  registerCommand('explorer.newFile', () => { services.layout.showSidebarView('explorer'); tree?.startCreate('new-file'); }, { title: 'New File in Explorer', category: 'File' });
  registerCommand('explorer.newFolder', () => { services.layout.showSidebarView('explorer'); tree?.startCreate('new-folder'); }, { title: 'New Folder in Explorer', category: 'File' });
  registerCommand('explorer.refresh', () => tree?.refresh(), { title: 'Refresh Explorer', category: 'View' });
  registerCommand('explorer.collapseAll', () => tree?.collapseAll(), { title: 'Collapse Folders in Explorer', category: 'View' });
  registerCommand('explorer.revealActiveFile', async () => {
    const p = services.editors.activeEditor()?.path;
    if (!p || p.startsWith('untitled:') || p.startsWith('scrub:')) return;
    services.layout.showSidebarView('explorer');
    await tree?.reveal(p, true);
  }, { title: 'Reveal Active File in Explorer', category: 'File' });
}
