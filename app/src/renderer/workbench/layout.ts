// The workbench frame: title bar, activity bar, side bar, editor area, bottom panel, status bar, and the sashes between
// them. Sizes and visibility persist in localStorage. Views are hosted by two ViewHosts (sidebar, panel).

import '../styles/workbench.css';
import { bus, getViews, resolveViewId, services } from '../api.ts';
import { Emitter } from '../lib/disposable.ts';
import { h, icon, clear } from '../lib/dom.ts';
import { createSash } from './sash.ts';
import { ViewHost } from './view-host.ts';

interface LayoutState {
  sidebarVisible: boolean;
  sidebarWidth: number;
  panelVisible: boolean;
  panelHeight: number;
  panelMaximized: boolean;
  statusBarVisible: boolean;
  sidebarView: string | null;
  panelView: string | null;
}

const DEFAULTS: LayoutState = {
  sidebarVisible: true, sidebarWidth: 280, panelVisible: false, panelHeight: 260, panelMaximized: false,
  statusBarVisible: true, sidebarView: 'explorer', panelView: 'terminal',
};

const SIDEBAR_MIN = 170;
const PANEL_MIN = 80;

export class LayoutService {
  readonly root: HTMLElement;
  readonly titlebar: HTMLElement;
  readonly activitybar: HTMLElement;
  readonly sidebarEl: HTMLElement;
  readonly editorArea: HTMLElement;
  readonly panelEl: HTMLElement;
  readonly statusbar: HTMLElement;
  readonly overlays: HTMLElement;

  readonly sidebarHost: ViewHost;
  readonly panelHost: ViewHost;
  readonly onDidChange = new Emitter<void>();

  private sidebarTitle!: HTMLElement;
  private sidebarActions!: HTMLElement;
  private panelTabs!: HTMLElement;
  private panelActions!: HTMLElement;
  private panelMaxBtn!: HTMLButtonElement;
  private center!: HTMLElement;
  private state: LayoutState;

  constructor(mount: HTMLElement) {
    this.state = { ...DEFAULTS, ...services.storage.get<Partial<LayoutState>>('layout', {}) };
    this.titlebar = h('div.titlebar');
    this.activitybar = h('div.activitybar', { role: 'toolbar', 'aria-orientation': 'vertical', 'aria-label': 'Activity bar' });

    this.sidebarTitle = h('span.pane-title');
    this.sidebarActions = h('div.pane-actions');
    const sidebarBody = h('div.pane-body');
    this.sidebarEl = h('div.sidebar', { role: 'complementary', 'aria-label': 'Side bar' },
      h('div.pane-header', null, this.sidebarTitle, this.sidebarActions), sidebarBody);
    this.sidebarHost = new ViewHost('sidebar', sidebarBody);

    this.editorArea = h('div.editor-area');
    this.panelTabs = h('div.panel-tabs', { role: 'tablist' });
    this.panelActions = h('div.pane-actions');
    this.panelMaxBtn = h<HTMLButtonElement>('button.icon-btn', { title: 'Maximize Panel Size', 'aria-label': 'Maximize Panel Size', onclick: () => this.toggleMaximizedPanel() }, icon('chevron-up'));
    const panelBody = h('div.pane-body');
    this.panelEl = h('div.panel', { role: 'region', 'aria-label': 'Panel' },
      h('div.pane-header.panel-header', null, this.panelTabs, h('div.panel-right', null, this.panelActions, this.panelMaxBtn,
        h('button.icon-btn', { title: 'Close Panel', 'aria-label': 'Close Panel', onclick: () => this.setPanelVisible(false) }, icon('close')))),
      panelBody);
    this.panelHost = new ViewHost('panel', panelBody);

    const sidebarSash = createSash({
      orientation: 'vertical',
      onStart: () => { this.dragStart = this.state.sidebarWidth; },
      onDrag: (d) => this.setSidebarWidth(this.dragStart + d),
      onEnd: () => this.persist(),
      onReset: () => { this.setSidebarWidth(DEFAULTS.sidebarWidth); this.persist(); },
    });
    const panelSash = createSash({
      orientation: 'horizontal',
      onStart: () => { this.dragStart = this.state.panelHeight; },
      onDrag: (d) => this.setPanelHeight(this.dragStart - d),
      onEnd: () => this.persist(),
      onReset: () => { this.setPanelHeight(DEFAULTS.panelHeight); this.persist(); },
    });
    sidebarSash.classList.add('sash-sidebar');
    panelSash.classList.add('sash-panel');

    this.center = h('div.center', null, this.editorArea, panelSash, this.panelEl);
    this.statusbar = h('div.statusbar', { role: 'status' });
    this.overlays = h('div.overlays');
    this.root = h('div.workbench', null, this.titlebar,
      h('div.main', null, this.activitybar, this.sidebarEl, sidebarSash, this.center), this.statusbar, this.overlays);
    mount.appendChild(this.root);

    this.sidebarHost.onDidChangeActive.event(() => this.renderSidebarHeader());
    this.sidebarHost.onDidChangeMeta.event(() => this.renderSidebarHeader());
    this.panelHost.onDidChangeActive.event(() => this.renderPanelHeader());
    this.panelHost.onDidChangeMeta.event(() => this.renderPanelHeader());
    this.apply();
  }

  private dragStart = 0;

  /** Called once all built-in views are registered: restores the active views. */
  restoreViews(): void {
    const sv = this.state.sidebarView;
    const sidebarId = sv && this.sidebarHost.has(sv) ? sv : getViews('sidebar')[0]?.id;
    if (sidebarId && this.state.sidebarVisible) this.sidebarHost.show(sidebarId);
    else if (sidebarId) this.state.sidebarView = sidebarId;
    const pv = this.state.panelView;
    const panelId = pv && this.panelHost.has(pv) ? pv : getViews('panel')[0]?.id;
    if (panelId && this.state.panelVisible) this.panelHost.show(panelId);
    else if (panelId) this.state.panelView = panelId;
    this.renderPanelHeader();
    this.renderSidebarHeader();
  }

  // ------------------------------------------------------------------------------------------
  // Queries

  get sidebarVisible(): boolean { return this.state.sidebarVisible; }
  get panelVisible(): boolean { return this.state.panelVisible; }
  get panelMaximized(): boolean { return this.state.panelMaximized; }
  get statusBarVisible(): boolean { return this.state.statusBarVisible; }
  get activeSidebarView(): string | null { return this.sidebarHost.active; }
  get activePanelView(): string | null { return this.panelHost.active; }

  // ------------------------------------------------------------------------------------------
  // Commands

  showSidebarView(wanted: string, focus = false): void {
    const id = resolveViewId('sidebar', wanted);
    if (!id || !this.sidebarHost.has(id)) return;
    if (!this.state.sidebarVisible) this.setSidebarVisible(true, false);
    this.sidebarHost.show(id);
    this.state.sidebarView = id;
    this.persist();
    if (focus) this.focusSidebar();
  }

  /** Activity bar click: toggles the sidebar when the view is already showing. */
  toggleSidebarView(id: string): void {
    if (this.state.sidebarVisible && this.sidebarHost.active === id) this.setSidebarVisible(false);
    else this.showSidebarView(id, true);
  }

  focusSidebar(): void {
    const body = this.sidebarEl.querySelector<HTMLElement>('.view-body.active');
    const target = body?.querySelector<HTMLElement>('input, [tabindex="0"], button, [tabindex]') ?? body;
    target?.focus?.();
  }

  setSidebarVisible(v: boolean, persist = true): void {
    this.state.sidebarVisible = v;
    this.apply();
    if (v) {
      const id = this.state.sidebarView ?? getViews('sidebar')[0]?.id;
      if (id && this.sidebarHost.active !== id) this.sidebarHost.show(id);
      else this.sidebarHost.setHostVisible(true);
    } else this.sidebarHost.setHostVisible(false);
    if (persist) this.persist();
    this.changed();
  }

  toggleSidebar(): void { this.setSidebarVisible(!this.state.sidebarVisible); }

  showPanelView(wanted: string, focus = true): void {
    const id = resolveViewId('panel', wanted);
    if (!id || !this.panelHost.has(id)) return;
    if (!this.state.panelVisible) this.setPanelVisible(true, false);
    this.panelHost.show(id);
    this.state.panelView = id;
    this.persist();
    if (focus) {
      const body = this.panelEl.querySelector<HTMLElement>('.view-body.active');
      const target = body?.querySelector<HTMLElement>('textarea, input, [tabindex="0"], .xterm-helper-textarea') ?? body;
      target?.focus?.();
    }
  }

  setPanelVisible(v: boolean, persist = true): void {
    this.state.panelVisible = v;
    if (!v) this.state.panelMaximized = false;
    this.apply();
    if (v) {
      const id = this.state.panelView ?? getViews('panel')[0]?.id;
      if (id && this.panelHost.active !== id) this.panelHost.show(id);
      else this.panelHost.setHostVisible(true);
    } else this.panelHost.setHostVisible(false);
    if (persist) this.persist();
    this.changed();
  }

  togglePanel(): void { this.setPanelVisible(!this.state.panelVisible); }

  toggleMaximizedPanel(): void {
    if (!this.state.panelVisible) this.setPanelVisible(true, false);
    this.state.panelMaximized = !this.state.panelMaximized;
    this.apply();
    this.persist();
    this.changed();
  }

  setStatusBarVisible(v: boolean): void {
    this.state.statusBarVisible = v;
    this.apply();
    this.persist();
    this.changed();
  }

  // ------------------------------------------------------------------------------------------

  private setSidebarWidth(w: number): void {
    const max = Math.max(SIDEBAR_MIN, window.innerWidth - 48 - 200);
    this.state.sidebarWidth = Math.round(Math.min(max, Math.max(SIDEBAR_MIN, w)));
    this.apply();
    this.changed();
  }

  private setPanelHeight(hgt: number): void {
    const max = Math.max(PANEL_MIN, this.center.getBoundingClientRect().height - 100);
    this.state.panelHeight = Math.round(Math.min(max, Math.max(PANEL_MIN, hgt)));
    this.apply();
    this.changed();
  }

  private apply(): void {
    const s = this.state;
    this.root.classList.toggle('no-sidebar', !s.sidebarVisible);
    this.root.classList.toggle('no-panel', !s.panelVisible);
    this.root.classList.toggle('panel-maximized', s.panelMaximized);
    this.root.classList.toggle('no-statusbar', !s.statusBarVisible);
    this.root.style.setProperty('--sidebar-width', `${s.sidebarWidth}px`);
    this.root.style.setProperty('--panel-height', `${s.panelHeight}px`);
    this.panelMaxBtn.title = s.panelMaximized ? 'Restore Panel Size' : 'Maximize Panel Size';
    this.panelMaxBtn.replaceChildren(icon(s.panelMaximized ? 'chevron-down' : 'chevron-up'));
    services.contextKeys?.set('sidebarVisible', s.sidebarVisible);
    services.contextKeys?.set('panelVisible', s.panelVisible);
    services.contextKeys?.set('panelMaximized', s.panelMaximized);
  }

  private persist(): void {
    services.storage.set('layout', this.state);
  }

  private changed(): void {
    this.onDidChange.fire();
    bus.emit('layout.changed', {});
    window.requestAnimationFrame(() => { this.sidebarHost.layout(); this.panelHost.layout(); });
  }

  // ------------------------------------------------------------------------------------------

  private renderSidebarHeader(): void {
    const id = this.sidebarHost.active;
    const m = id ? this.sidebarHost.meta(id) : null;
    this.sidebarTitle.textContent = m?.title ?? '';
    clear(this.sidebarActions);
    for (const a of m?.actions ?? []) {
      this.sidebarActions.appendChild(h('button.icon-btn', { title: a.title, 'aria-label': a.title, onclick: () => void Promise.resolve(a.run()) }, icon(a.icon)));
    }
  }

  private renderPanelHeader(): void {
    clear(this.panelTabs);
    const active = this.panelHost.active;
    for (const v of this.panelHost.list()) {
      const m = this.panelHost.meta(v.id);
      const tab = h(`button.panel-tab${v.id === active ? '.active' : ''}`, {
        role: 'tab', 'aria-selected': v.id === active ? 'true' : 'false', dataset: { view: v.id },
        onclick: () => this.showPanelView(v.id),
      }, h('span', null, m?.title ?? v.title));
      if (m?.badge !== null && m?.badge !== undefined && m.badge !== 0) tab.appendChild(h('span.badge', null, String(m.badge)));
      this.panelTabs.appendChild(tab);
    }
    clear(this.panelActions);
    const am = active ? this.panelHost.meta(active) : null;
    for (const a of am?.actions ?? []) {
      this.panelActions.appendChild(h('button.icon-btn', { title: a.title, 'aria-label': a.title, onclick: () => void Promise.resolve(a.run()) }, icon(a.icon)));
    }
  }
}
