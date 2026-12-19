// Owns the editor groups and everything that spans them: opening, closing, splitting, moving tabs, saving all, the
// unsaved-changes check at window close, recently used files and session restore.

import { bus, services, type Editor, type OpenOptions } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { basename, isUnder, isUntitled, pathKey } from '../lib/paths.ts';
import { EditorGrid, type Direction } from './grid.ts';
import { EditorGroup, tabLabel, type Tab } from './group.ts';

interface Session {
  files: string[];
  active: string | null;
}

const MRU_MAX = 60;

export class EditorService {
  readonly onDidChangeActive = new Emitter<Editor | null>();
  readonly onDidChangeCursor = new Emitter<void>();
  activeGroup!: EditorGroup;
  private grid!: EditorGrid;
  private nextGroupId = 1;
  private closed: string[] = [];
  private dropOverlays: Array<() => void> = [];
  private persistTimer: number | undefined;
  private mruList: string[] = services.storage.get<string[]>('mru', []);
  private restoring = false;

  mount(parent: HTMLElement): void {
    const first = this.newGroup();
    this.grid = new EditorGrid(first);
    parent.appendChild(this.grid.host);
    this.activeGroup = first;
    first.setActiveStyle(true);
    services.documents.onDidChangeDirty.event((doc) => {
      for (const g of this.grid.groups()) {
        const t = g.find(doc.path);
        if (t) { t.dirty = t.editor.isDirty(); g.renderTabs(); }
      }
      this.updateDirtyKey();
    });
    // Run diagnostics show as markers in matching open editors.
    bus.on('diagnostics.changed', (e) => services.documents.refreshRunMarkers((e as { path: string | null }).path));
  }

  private newGroup(): EditorGroup {
    return new EditorGroup(this.nextGroupId++);
  }

  groups(): EditorGroup[] { return this.grid.groups(); }

  allTabs(): Tab[] { return this.groups().flatMap((g) => g.tabs); }

  activeEditor(): Editor | null { return this.activeGroup.active?.editor ?? null; }

  activeTab(): Tab | null { return this.activeGroup.active; }

  tabCount(path: string): number {
    const k = pathKey(path);
    return this.allTabs().filter((t) => pathKey(t.path) === k).length;
  }

  hasDirty(): boolean { return this.allTabs().some((t) => t.editor.isDirty()); }

  dirtyPaths(): string[] {
    return [...new Set(this.allTabs().filter((t) => t.editor.isDirty()).map((t) => t.path))];
  }

  // ------------------------------------------------------------------------------------------
  // Opening

  async openFile(path: string, opts: OpenOptions = {}): Promise<Editor | null> {
    const group = this.resolveGroup(opts.group);
    try {
      const tab = await group.open(path, opts);
      this.schedulePersist();
      return tab.editor;
    } catch (e) {
      const err = e as { message?: string; hint?: string };
      services.notifications.error(`Cannot open ${isUntitled(path) ? path : basename(path)}: ${err.message ?? String(e)}`, err.hint ? { hint: err.hint } : {});
      return null;
    }
  }

  async openUntitled(content = '', language = 'scrub'): Promise<Editor | null> {
    return this.openFile(services.documents.createUntitled(content, language), { preview: false });
  }

  private resolveGroup(g: OpenOptions['group']): EditorGroup {
    if (g === undefined || g === 'active') return this.activeGroup;
    const groups = this.groups();
    if (typeof g === 'number') return groups.find((x) => x.id === g) ?? this.activeGroup;
    const right = this.grid.neighbour(this.activeGroup, 'right');
    return right ?? this.createGroupNextTo(this.activeGroup, 'right');
  }

  private createGroupNextTo(target: EditorGroup, dir: Direction): EditorGroup {
    const fresh = this.newGroup();
    this.grid.add(target, fresh, dir);
    return fresh;
  }

  // ------------------------------------------------------------------------------------------
  // Groups

  setActiveGroup(g: EditorGroup): void {
    if (this.activeGroup === g) return;
    this.activeGroup.setActiveStyle(false);
    this.activeGroup = g;
    g.setActiveStyle(true);
    this.publishActive();
  }

  /** Splits `group`, showing `tab` (default: its active tab) in the new group. */
  async split(group: EditorGroup, dir: 'right' | 'down', tab?: Tab): Promise<void> {
    const source = tab ?? group.active;
    const fresh = this.createGroupNextTo(group, dir);
    this.setActiveGroup(fresh);
    if (source) await fresh.open(source.path, { preview: false });
    this.schedulePersist();
  }

  async singleLayout(): Promise<void> {
    const keep = this.activeGroup;
    const others = this.grid.collapseTo(keep);
    for (const g of others) {
      for (const t of g.tabs) {
        if (!keep.find(t.path)) await keep.open(t.path, { preview: false, background: true }).catch(() => undefined);
      }
      g.dispose();
    }
    keep.refreshChrome();
    this.publishActive();
  }

  focusGroup(n: number): void {
    const g = this.groups()[n - 1];
    if (!g) return;
    this.setActiveGroup(g);
    g.active?.editor.focus();
  }

  focusNeighbour(dir: 'left' | 'right'): void {
    const g = this.grid.neighbour(this.activeGroup, dir);
    if (g) { this.setActiveGroup(g); g.active?.editor.focus(); }
  }

  /** An empty group (not the last) disappears. */
  groupChanged(g: EditorGroup): void {
    this.schedulePersist();
    if (g.tabs.length === 0 && this.groups().length > 1) {
      const list = this.groups();
      const i = list.indexOf(g);
      this.grid.remove(g);
      g.dispose();
      const next = this.groups()[Math.max(0, i - 1)]!;
      if (this.activeGroup === g) { this.activeGroup = next; next.setActiveStyle(true); next.active?.editor.focus(); }
      this.publishActive();
    }
  }

  async moveTab(fromGroupId: number, path: string, to: EditorGroup, index: number): Promise<void> {
    const from = this.groups().find((g) => g.id === fromGroupId);
    const tab = from?.find(path);
    if (!from || !tab) return;
    if (from === to) { to.move(tab, index); return; }
    await this.transfer(from, tab, to, index);
  }

  async dropTab(fromGroupId: number, path: string, target: EditorGroup, zone: 'left' | 'right' | 'top' | 'bottom' | 'center'): Promise<void> {
    const from = this.groups().find((g) => g.id === fromGroupId);
    const tab = from?.find(path);
    if (!from || !tab) return;
    if (zone === 'center') {
      if (from !== target) await this.transfer(from, tab, target, target.tabs.length);
      return;
    }
    if (from === target && target.tabs.length === 1) return;
    const dir: Direction = zone === 'left' ? 'left' : zone === 'right' ? 'right' : zone === 'top' ? 'up' : 'down';
    const fresh = this.createGroupNextTo(target, dir);
    await this.transfer(from, tab, fresh, 0);
  }

  /** Re-creates the tab in another group (text editors are per group), then closes the original. */
  private async transfer(from: EditorGroup, tab: Tab, to: EditorGroup, index: number): Promise<void> {
    const keepPreview = tab.preview;
    const t = await to.open(tab.path, { preview: false, editorId: tab.editor.type });
    to.move(t, index);
    if (keepPreview) to.pin(t);
    this.setActiveGroup(to);
    await from.close(tab, { force: true });
    this.schedulePersist();
  }

  /** "Save As" re-targets a tab: the new path replaces the old one in place. */
  async replacePath(editor: Editor, newPath: string): Promise<void> {
    for (const g of this.groups()) {
      const tab = g.tabs.find((t) => t.editor === editor);
      if (!tab) continue;
      const idx = g.tabs.indexOf(tab);
      const t = await g.open(newPath, { preview: false });
      g.move(t, idx);
      await g.close(tab, { force: true });
      this.schedulePersist();
      return;
    }
  }

  /** The explorer renamed or moved `from` to `to`: reopen affected tabs at the new location. */
  async pathRenamed(from: string, to: string): Promise<void> {
    for (const g of this.groups()) {
      for (const tab of [...g.tabs]) {
        if (!(pathKey(tab.path) === pathKey(from) || isUnder(tab.path, from))) continue;
        const newPath = pathKey(tab.path) === pathKey(from) ? to : to + tab.path.slice(from.length);
        const idx = g.tabs.indexOf(tab);
        const t = await g.open(newPath, { preview: false, background: true }).catch(() => null);
        if (t) { g.move(t, idx); await g.close(tab, { force: true }); }
      }
    }
  }

  /** A file or folder was deleted: close its tabs (unsaved edits are kept in the buffer only if the tab stays). */
  async pathDeleted(path: string): Promise<void> {
    for (const g of this.groups()) {
      for (const tab of [...g.tabs]) {
        if (pathKey(tab.path) === pathKey(path) || isUnder(tab.path, path)) await g.close(tab, { force: true });
      }
    }
  }

  registerDropOverlay(hide: () => void): void { this.dropOverlays.push(hide); }
  clearDropOverlays(): void { this.dropOverlays.forEach((f) => f()); }

  // ------------------------------------------------------------------------------------------
  // Closing and saving

  async closeActive(): Promise<void> {
    const g = this.activeGroup;
    if (g.active) await g.close(g.active);
  }

  async closeAll(): Promise<boolean> {
    for (const g of [...this.groups()]) {
      if (!(await g.closeMany(g.tabs.slice()))) return false;
    }
    return true;
  }

  async closeSaved(): Promise<void> {
    for (const g of [...this.groups()]) await g.closeMany(g.tabs.filter((t) => !t.editor.isDirty()));
  }

  rememberClosed(path: string, _groupId: number): void {
    if (isUntitled(path) || path.startsWith('scrub:')) return;
    this.closed = [path, ...this.closed.filter((p) => pathKey(p) !== pathKey(path))].slice(0, 20);
  }

  async reopenClosed(): Promise<void> {
    const p = this.closed.shift();
    if (p) await this.openFile(p, { preview: false });
  }

  async saveActive(): Promise<boolean> {
    const ed = this.activeEditor();
    if (!ed?.save) return true;
    return ed.save();
  }

  async saveActiveAs(): Promise<boolean> {
    const ed = this.activeEditor();
    return ed?.saveAs ? ed.saveAs() : false;
  }

  async saveAll(): Promise<boolean> {
    const seen = new Set<string>();
    for (const t of this.allTabs()) {
      const k = pathKey(t.path);
      if (seen.has(k) || !t.editor.isDirty()) continue;
      seen.add(k);
      if (t.editor.save && !(await t.editor.save())) return false;
    }
    return true;
  }

  /** Window close / app quit: ask about unsaved changes. Returns true when it is fine to close. */
  async confirmClose(): Promise<boolean> {
    const dirty = this.allTabs().filter((t) => t.editor.isDirty());
    const unique = new Map<string, Tab>();
    for (const t of dirty) unique.set(pathKey(t.path), t);
    if (unique.size === 0) return true;
    const choice = await services.dialogs.promptSave([...unique.values()].map(tabLabel));
    if (choice === 'cancel') return false;
    if (choice === 'save') {
      for (const t of unique.values()) { if (t.editor.save && !(await t.editor.save())) return false; }
    }
    return true;
  }

  cycleTab(delta: 1 | -1): void {
    const g = this.activeGroup;
    if (g.tabs.length < 2 || !g.active) return;
    const i = g.tabs.indexOf(g.active);
    g.activate(g.tabs[(i + delta + g.tabs.length) % g.tabs.length]!);
  }

  // ------------------------------------------------------------------------------------------
  // State publication

  didActivate(group: EditorGroup, tab: Tab | null): void {
    if (group !== this.activeGroup) return;
    if (tab && !isUntitled(tab.path) && !tab.path.startsWith('scrub:')) this.touchMru(tab.path);
    this.publishActive();
    this.schedulePersist();
  }

  cursorChanged(group: EditorGroup): void {
    if (group === this.activeGroup) this.onDidChangeCursor.fire();
  }

  private publishActive(): void {
    const ed = this.activeEditor();
    const keys = services.contextKeys;
    keys.set('activeEditorType', ed?.type ?? null);
    keys.set('activeEditorPath', ed?.path ?? null);
    keys.set('hasEditor', ed !== null);
    this.updateDirtyKey();
    this.onDidChangeActive.fire(ed);
    bus.emit('editor.activeChanged', { path: ed?.path ?? null, type: ed?.type ?? null });
  }

  private updateDirtyKey(): void {
    services.contextKeys.set('activeEditorDirty', this.activeEditor()?.isDirty() ?? false);
    services.contextKeys.set('hasDirtyEditors', this.hasDirty());
  }

  // ------------------------------------------------------------------------------------------
  // Recently used files and session

  private touchMru(path: string): void {
    this.mruList = [path, ...this.mruList.filter((p) => pathKey(p) !== pathKey(path))].slice(0, MRU_MAX);
    services.storage.set('mru', this.mruList);
  }

  /** Most recently used first (absolute paths). */
  mru(): string[] { return [...this.mruList]; }

  private sessionKey(): string {
    return `session:${pathKey(services.workspace.root ?? '')}`;
  }

  private schedulePersist(): void {
    if (this.restoring) return;
    if (this.persistTimer !== undefined) window.clearTimeout(this.persistTimer);
    const key = this.sessionKey();
    this.persistTimer = window.setTimeout(() => {
      const files = this.allTabs().map((t) => t.path).filter((p) => !isUntitled(p) && !p.startsWith('scrub:'));
      const active = this.activeEditor()?.path ?? null;
      services.storage.set(key, { files: [...new Set(files)], active: active && !isUntitled(active) && !active.startsWith('scrub:') ? active : null } satisfies Session);
    }, 400);
  }

  async restoreSession(): Promise<void> {
    const s = services.storage.get<Session | null>(this.sessionKey(), null);
    if (!s || s.files.length === 0) return;
    this.restoring = true;
    try {
      let activeTab: Tab | null = null;
      for (const f of s.files) {
        try {
          const t = await this.activeGroup.open(f, { preview: false, background: true });
          if (s.active && pathKey(f) === pathKey(s.active)) activeTab = t;
        } catch (e) {
          console.warn(`[scrub] could not restore ${f}:`, e);
        }
      }
      if (activeTab) this.activeGroup.activate(activeTab, false);
      else if (this.activeGroup.tabs.length > 0 && !this.activeGroup.active) this.activeGroup.activate(this.activeGroup.tabs[0]!, false);
    } finally {
      this.restoring = false;
    }
  }
}
