// An editor group: tab bar, breadcrumbs and the content area that hosts the active editor.

import { bus, executeCommand, findEditorProvider, services, type Editor, type EditorContext, type OpenOptions } from '../api.ts';
import { h, icon, clear, debounce } from '../lib/dom.ts';
import { basename, dirname, isUntitled, pathKey, relative } from '../lib/paths.ts';
import type { MenuItem } from '../workbench/context-menu.ts';
import { renderBreadcrumbs } from './breadcrumbs.ts';
import { disposeTextHost, getPrefs } from './text-editor.ts';

export interface Tab {
  path: string;
  editor: Editor;
  el: HTMLElement;
  preview: boolean;
  title: string | null;
  dirty: boolean;
  ctx: EditorContext;
  lastUsed: number;
}

export const TAB_MIME = 'application/x-scrub-tab';

export function tabLabel(t: Tab): string {
  if (t.title) return t.title;
  return isUntitled(t.path) ? t.path.slice(9) : basename(t.path);
}

export class EditorGroup {
  readonly id: number;
  readonly el: HTMLElement;
  readonly tabs: Tab[] = [];
  active: Tab | null = null;
  private tabsEl: HTMLElement;
  private crumbs: HTMLElement;
  private content: HTMLElement;
  private empty: HTMLElement;
  private actions: HTMLElement;
  private resizeObs: ResizeObserver;
  private lastSize = { w: 0, h: 0 };
  private cursorSub: { dispose(): void } | null = null;
  private refreshCrumbs: () => void;

  constructor(id: number) {
    this.id = id;
    this.tabsEl = h('div.tabs', { role: 'tablist' });
    this.actions = h('div.tabs-actions',
      null,
      h('button.icon-btn', { title: 'Split Editor Right', 'aria-label': 'Split Editor Right', onclick: () => void services.editors.split(this, 'right') }, icon('split-horizontal')),
      h('button.icon-btn', { title: 'More Actions...', 'aria-label': 'More Actions', onclick: (e: MouseEvent) => this.moreMenu(e.currentTarget as HTMLElement) }, icon('ellipsis')));
    const bar = h('div.tabs-bar', null, h('div.tabs-scroll', null, this.tabsEl), this.actions);
    this.crumbs = h('div.breadcrumbs', { role: 'navigation', 'aria-label': 'Breadcrumbs' });
    this.content = h('div.editor-content');
    this.empty = h('div.editor-empty', null,
      h('div.watermark', null, icon('beaker')),
      h('div.hints', null,
        this.hint('Open Folder', 'file.openFolder'),
        this.hint('Quick Open', 'go.file'),
        this.hint('Show All Commands', 'view.commandPalette'),
        this.hint('Open Welcome', 'help.welcome')));
    this.el = h('div.editor-group', { dataset: { group: String(id) }, tabindex: '-1' }, bar, this.crumbs, this.content, this.empty);
    this.el.addEventListener('mousedown', () => services.editors.setActiveGroup(this), true);
    this.el.addEventListener('focusin', () => services.editors.setActiveGroup(this));
    this.tabsEl.addEventListener('wheel', (e) => { if (e.deltaY !== 0 && !e.shiftKey) { this.tabsEl.parentElement!.scrollLeft += e.deltaY; e.preventDefault(); } }, { passive: false });
    this.wireTabBarDrop();
    this.wireContentDrop();
    this.resizeObs = new ResizeObserver(() => this.layout());
    this.resizeObs.observe(this.content);
    this.refreshCrumbs = debounce(() => this.renderCrumbs(), 120);
    this.syncEmpty();
  }

  private hint(label: string, command: string): HTMLElement {
    const key = services.keybindings?.labelFor(command) ?? '';
    const row = h('button.hint-row', { onclick: () => void executeCommand(command).catch(() => undefined) },
      h('span.hint-label', null, label), key ? h('span.hint-key', null, key) : null);
    return row;
  }

  // ------------------------------------------------------------------------------------------
  // Tabs

  find(path: string): Tab | undefined {
    const k = pathKey(path);
    return this.tabs.find((t) => pathKey(t.path) === k);
  }

  /** Opens (or focuses) a tab. Creates the editor through the matching provider. */
  async open(path: string, opts: OpenOptions = {}): Promise<Tab> {
    const existing = this.find(path);
    if (existing && (!opts.editorId || existing.editor.type === opts.editorId)) {
      if (opts.preview === false && existing.preview) this.pin(existing);
      this.activate(existing, !opts.background);
      if (opts.line) existing.editor.reveal?.(opts.line, opts.col ?? 1);
      return existing;
    }
    const provider = findEditorProvider(path, opts.editorId);
    if (!provider) throw new Error(`No editor can open ${path}.`);
    const tab: Tab = {
      path, editor: null as unknown as Editor, el: h('div.tab'), preview: opts.preview === true,
      title: null, dirty: false, lastUsed: Date.now(),
      ctx: null as unknown as EditorContext,
    };
    tab.ctx = this.makeContext(tab);
    const editor = await provider.create(path, tab.ctx);
    tab.editor = editor;
    tab.dirty = editor.isDirty();
    // Another open() of the same path may have completed while the editor was being created.
    const dup = this.find(path);
    if (dup) { editor.dispose(); this.activate(dup, !opts.background); return dup; }

    if (tab.preview) {
      const old = this.tabs.find((t) => t.preview);
      if (old) await this.close(old, { force: true });
    }
    const at = this.active ? this.tabs.indexOf(this.active) + 1 : this.tabs.length;
    this.tabs.splice(at, 0, tab);
    this.buildTab(tab);
    this.renderTabs();
    bus.emit('editor.opened', { path });
    this.activate(tab, !opts.background);
    if (opts.line) editor.reveal?.(opts.line, opts.col ?? 1);
    return tab;
  }

  private makeContext(tab: Tab): EditorContext {
    return {
      path: tab.path,
      groupId: this.id,
      setDirty: (d) => { if (tab.dirty !== d) { tab.dirty = d; this.updateTab(tab); bus.emit('document.dirtyChanged', { path: tab.path, dirty: d }); } },
      setTitle: (t) => { tab.title = t; this.renderTabs(); },
      pin: () => this.pin(tab),
      close: () => void this.close(tab, { force: true }),
      open: async (p, o) => { await services.editors.openFile(p, o); },
    };
  }

  pin(tab: Tab): void {
    if (!tab.preview) return;
    tab.preview = false;
    this.updateTab(tab);
  }

  activate(tab: Tab, focus = true): void {
    const prev = this.active;
    if (prev && prev !== tab) { prev.editor.onHide(); prev.el.classList.remove('active'); prev.el.setAttribute('aria-selected', 'false'); }
    this.active = tab;
    tab.lastUsed = Date.now();
    const ed = tab.editor;
    if (ed.element.parentElement !== this.content) this.content.appendChild(ed.element);
    ed.element.classList.add('editor-root');
    for (const t of this.tabs) t.editor.element.style.display = t === tab ? '' : 'none';
    tab.el.classList.add('active');
    tab.el.setAttribute('aria-selected', 'true');
    this.syncEmpty();
    this.lastSize = { w: -1, h: -1 };
    ed.onShow();
    this.layout();
    this.bindCursor(tab);
    this.renderCrumbs();
    tab.el.scrollIntoView({ block: 'nearest', inline: 'nearest' });
    services.editors.didActivate(this, tab);
    if (focus) { services.editors.setActiveGroup(this); ed.focus(); }
  }

  private bindCursor(tab: Tab): void {
    this.cursorSub?.dispose();
    this.cursorSub = tab.editor.onDidChangeCursor?.(() => { this.refreshCrumbs(); services.editors.cursorChanged(this); }) ?? null;
  }

  /** Closes a tab. Returns false when the user cancelled the save prompt. */
  async close(tab: Tab, opts: { force?: boolean } = {}): Promise<boolean> {
    const i = this.tabs.indexOf(tab);
    if (i < 0) return true;
    if (!opts.force && tab.editor.isDirty() && services.editors.tabCount(tab.path) <= 1) {
      const choice = await services.dialogs.promptSave([tabLabel(tab)]);
      if (choice === 'cancel') return false;
      if (choice === 'save') {
        const ok = await (tab.editor.save?.() ?? Promise.resolve(true));
        if (!ok) return false;
      }
    }
    if (this.tabs.indexOf(tab) < 0) return true;
    const wasActive = this.active === tab;
    services.editors.rememberClosed(tab.path, this.id);
    this.tabs.splice(this.tabs.indexOf(tab), 1);
    if (wasActive) { tab.editor.onHide(); this.active = null; this.cursorSub?.dispose(); this.cursorSub = null; }
    // Text editors share one element per group (kept until the group is disposed); other editors own theirs.
    const el = tab.editor.element;
    tab.editor.dispose();
    if (!this.tabs.some((t) => t.editor.element === el)) el.remove();
    tab.el.remove();
    bus.emit('editor.closed', { path: tab.path });
    if (wasActive) {
      const next = this.tabs.slice().sort((a, b) => b.lastUsed - a.lastUsed)[0];
      if (next) this.activate(next, services.editors.activeGroup === this);
      else { this.syncEmpty(); this.renderCrumbs(); services.editors.didActivate(this, null); }
    }
    this.renderTabs();
    services.editors.groupChanged(this);
    return true;
  }

  async closeMany(tabs: Tab[]): Promise<boolean> {
    // Prompt once for all dirty tabs that are the last holder of their document.
    const dirty = tabs.filter((t) => t.editor.isDirty() && services.editors.tabCount(t.path) <= tabs.filter((x) => pathKey(x.path) === pathKey(t.path)).length);
    if (dirty.length > 0) {
      const choice = await services.dialogs.promptSave(dirty.map(tabLabel));
      if (choice === 'cancel') return false;
      if (choice === 'save') for (const t of dirty) { if (!(await (t.editor.save?.() ?? Promise.resolve(true)))) return false; }
    }
    for (const t of tabs) await this.close(t, { force: true });
    return true;
  }

  move(tab: Tab, index: number): void {
    const from = this.tabs.indexOf(tab);
    if (from < 0) return;
    let to = Math.max(0, Math.min(index, this.tabs.length));
    if (to > from) to--;
    this.tabs.splice(from, 1);
    this.tabs.splice(to, 0, tab);
    this.renderTabs();
  }

  // ------------------------------------------------------------------------------------------
  // Rendering

  private buildTab(tab: Tab): void {
    const el = tab.el;
    el.setAttribute('role', 'tab');
    el.draggable = true;
    el.addEventListener('mousedown', (e) => {
      if (e.button === 1) { e.preventDefault(); void this.close(tab); return; }
      if (e.button === 0 && !(e.target as HTMLElement).closest('.tab-close')) { this.activate(tab, true); }
    });
    el.addEventListener('dblclick', () => this.pin(tab));
    el.addEventListener('auxclick', (e) => { if (e.button === 1) e.preventDefault(); });
    el.addEventListener('contextmenu', (e) => { e.preventDefault(); this.activate(tab, false); this.tabMenu(tab, { x: e.clientX, y: e.clientY }); });
    el.addEventListener('dragstart', (e) => {
      e.dataTransfer?.setData(TAB_MIME, JSON.stringify({ group: this.id, path: tab.path }));
      if (e.dataTransfer) e.dataTransfer.effectAllowed = 'move';
      el.classList.add('dragging');
    });
    el.addEventListener('dragend', () => { el.classList.remove('dragging'); this.clearDropMarks(); services.editors.clearDropOverlays(); });
    this.updateTab(tab);
  }

  private updateTab(tab: Tab): void {
    const el = tab.el;
    const label = tabLabel(tab);
    el.classList.toggle('preview', tab.preview);
    el.classList.toggle('dirty', tab.dirty);
    el.title = isUntitled(tab.path) ? label : tab.path;
    clear(el);
    el.append(
      h('span.tab-label', null, label),
      h('span.tab-desc', { dataset: { path: tab.path } }),
      h('button.tab-close', {
        title: tab.dirty ? 'Close (unsaved changes)' : 'Close', 'aria-label': `Close ${label}`, tabindex: '-1',
        onclick: (e: MouseEvent) => { e.stopPropagation(); void this.close(tab); },
      }, icon(tab.dirty ? 'circle-filled' : 'close')));
  }

  /** Re-creates the tab strip order and disambiguates equal file names with their folder. */
  renderTabs(): void {
    const names = new Map<string, number>();
    for (const t of this.tabs) names.set(tabLabel(t), (names.get(tabLabel(t)) ?? 0) + 1);
    for (const t of this.tabs) {
      this.updateTab(t);
      const desc = t.el.querySelector<HTMLElement>('.tab-desc');
      if (desc && (names.get(tabLabel(t)) ?? 0) > 1 && !isUntitled(t.path) && !t.title) {
        const root = services.workspace.root;
        const rel = root ? relative(root, dirname(t.path)) : null;
        desc.textContent = rel === null || rel === '' ? dirname(t.path) : rel;
      }
      this.tabsEl.appendChild(t.el);
      t.el.classList.toggle('active', t === this.active);
    }
  }

  private syncEmpty(): void {
    const isEmpty = this.tabs.length === 0;
    this.empty.style.display = isEmpty ? '' : 'none';
    this.el.classList.toggle('empty', isEmpty);
  }

  private renderCrumbs(): void {
    const t = this.active;
    const visible = !!t && getPrefs().breadcrumbs && !isUntitled(t.path) && !t.path.startsWith('scrub:');
    this.crumbs.style.display = visible ? '' : 'none';
    if (visible && t) renderBreadcrumbs(this.crumbs, t.path, t.editor.getSymbolPath?.() ?? []);
    this.layout();
  }

  refreshChrome(): void {
    this.renderCrumbs();
  }

  layout(): void {
    const r = this.content.getBoundingClientRect();
    const w = Math.floor(r.width);
    const hgt = Math.floor(r.height);
    if (w === this.lastSize.w && hgt === this.lastSize.h) return;
    this.lastSize = { w, h: hgt };
    if (w > 0 && hgt > 0) this.active?.editor.layout(w, hgt);
  }

  setActiveStyle(on: boolean): void {
    this.el.classList.toggle('active-group', on);
  }

  // ------------------------------------------------------------------------------------------
  // Menus and drag/drop

  private moreMenu(anchor: HTMLElement): void {
    services.contextMenu.show([
      { label: 'Close All', command: 'editor.closeAll' },
      { label: 'Close Saved', command: 'editor.closeSaved' },
      { separator: true },
      { label: 'Split Right', command: 'view.splitRight' },
      { label: 'Split Down', command: 'view.splitDown' },
      { label: 'Single Group', command: 'view.singleLayout' },
      { separator: true },
      { label: 'Show Breadcrumbs', command: 'view.toggleBreadcrumbs', checked: getPrefs().breadcrumbs },
    ], anchor, { align: 'below' });
  }

  private tabMenu(tab: Tab, at: { x: number; y: number }): void {
    const i = this.tabs.indexOf(tab);
    const real = !isUntitled(tab.path) && !tab.path.startsWith('scrub:');
    const items: MenuItem[] = [
      { label: 'Close', run: () => { void this.close(tab); } },
      { label: 'Close Others', disabled: this.tabs.length < 2, run: () => { void this.closeMany(this.tabs.filter((t) => t !== tab)); } },
      { label: 'Close to the Right', disabled: i >= this.tabs.length - 1, run: () => { void this.closeMany(this.tabs.slice(i + 1)); } },
      { label: 'Close Saved', run: () => { void this.closeMany(this.tabs.filter((t) => !t.editor.isDirty())); } },
      { label: 'Close All', run: () => { void this.closeMany(this.tabs.slice()); } },
      { separator: true },
      ...(tab.preview ? [{ label: 'Keep Open', run: () => this.pin(tab) } as MenuItem] : []),
      { label: 'Split Right', run: () => { void services.editors.split(this, 'right', tab); } },
      { label: 'Split Down', run: () => { void services.editors.split(this, 'down', tab); } },
      { separator: true },
      { label: 'Copy Path', disabled: !real, run: () => { void navigator.clipboard.writeText(tab.path); } },
      { label: 'Copy Relative Path', disabled: !real || !services.workspace.root, run: () => {
        const rel = services.workspace.root ? relative(services.workspace.root, tab.path) : null;
        void navigator.clipboard.writeText((rel ?? tab.path).replace(/\\/g, '/'));
      } },
      { label: window.scrub.app.platform === 'darwin' ? 'Reveal in Finder' : 'Reveal in File Explorer', disabled: !real || services.sync.remote, run: () => { void window.scrub.shell.showItemInFolder(tab.path); } },
    ];
    services.contextMenu.show(items, at);
  }

  private clearDropMarks(): void {
    for (const t of this.tabs) t.el.classList.remove('drop-before', 'drop-after');
    this.tabsEl.classList.remove('drop-end');
  }

  private wireTabBarDrop(): void {
    const bar = this.tabsEl.parentElement ?? this.tabsEl;
    const insertionIndex = (e: DragEvent): number => {
      for (let i = 0; i < this.tabs.length; i++) {
        const r = this.tabs[i]!.el.getBoundingClientRect();
        if (e.clientX < r.left + r.width / 2) return i;
      }
      return this.tabs.length;
    };
    bar.addEventListener('dragover', (e) => {
      if (!e.dataTransfer?.types.includes(TAB_MIME)) return;
      e.preventDefault();
      if (e.dataTransfer) e.dataTransfer.dropEffect = 'move';
      this.clearDropMarks();
      const i = insertionIndex(e);
      if (i < this.tabs.length) this.tabs[i]!.el.classList.add('drop-before');
      else this.tabs[this.tabs.length - 1]?.el.classList.add('drop-after');
    });
    bar.addEventListener('dragleave', (e) => { if (!bar.contains(e.relatedTarget as Node | null)) this.clearDropMarks(); });
    bar.addEventListener('drop', (e) => {
      const raw = e.dataTransfer?.getData(TAB_MIME);
      if (!raw) return;
      e.preventDefault();
      const idx = insertionIndex(e);
      this.clearDropMarks();
      const { group, path } = JSON.parse(raw) as { group: number; path: string };
      void services.editors.moveTab(group, path, this, idx);
    });
  }

  /** Dropping a tab on the content area: left/right/top/bottom edges split, the middle moves the tab here. */
  private wireContentDrop(): void {
    const overlay = h('div.drop-overlay');
    this.el.appendChild(overlay);
    const zoneOf = (e: DragEvent): 'left' | 'right' | 'top' | 'bottom' | 'center' => {
      const r = this.content.getBoundingClientRect();
      const x = (e.clientX - r.left) / r.width;
      const y = (e.clientY - r.top) / r.height;
      if (x < 0.25) return 'left';
      if (x > 0.75) return 'right';
      if (y < 0.25) return 'top';
      if (y > 0.75) return 'bottom';
      return 'center';
    };
    const show = (z: string) => { overlay.className = `drop-overlay show ${z}`; };
    const hide = () => { overlay.className = 'drop-overlay'; };
    this.el.addEventListener('dragover', (e) => {
      if (!e.dataTransfer?.types.includes(TAB_MIME)) return;
      if ((e.target as HTMLElement).closest('.tabs-bar')) { hide(); return; }
      e.preventDefault();
      show(zoneOf(e));
    });
    this.el.addEventListener('dragleave', (e) => { if (!this.el.contains(e.relatedTarget as Node | null)) hide(); });
    this.el.addEventListener('drop', (e) => {
      const raw = e.dataTransfer?.getData(TAB_MIME);
      if (!raw || (e.target as HTMLElement).closest('.tabs-bar')) return;
      e.preventDefault();
      const z = zoneOf(e);
      hide();
      const { group, path } = JSON.parse(raw) as { group: number; path: string };
      void services.editors.dropTab(group, path, this, z);
    });
    services.editors.registerDropOverlay(hide);
  }

  dispose(): void {
    this.resizeObs.disconnect();
    this.cursorSub?.dispose();
    for (const t of [...this.tabs]) { try { t.editor.dispose(); } catch (e) { console.error(e); } }
    this.tabs.length = 0;
    disposeTextHost(this.id);
    this.el.remove();
  }
}
