// Hosts the views registered for one location (sidebar or panel): lazy rendering, show/hide, badges, titles, actions.

import { getViews, onDidChangeViews, type ViewAction, type ViewContext, type ViewDescriptor, type ViewLocation } from '../api.ts';
import { DisposableStore, Emitter, type Disposable } from '../lib/disposable.ts';
import { h } from '../lib/dom.ts';

interface ViewState {
  desc: ViewDescriptor;
  body: HTMLElement;
  store: DisposableStore;
  rendered: boolean;
  visible: boolean;
  badge: number | string | null;
  title: string;
  actions: ViewAction[];
  onShow: Emitter<void>;
  onHide: Emitter<void>;
  onResize: Emitter<{ width: number; height: number }>;
  renderResult: void | Disposable;
}

export class ViewHost {
  readonly location: ViewLocation;
  readonly container: HTMLElement;
  readonly onDidChangeActive = new Emitter<string | null>();
  /** Fires when the list of views, a badge, a title or the actions change. */
  readonly onDidChangeMeta = new Emitter<void>();
  active: string | null = null;
  private states = new Map<string, ViewState>();
  private resizeObserver: ResizeObserver;

  constructor(location: ViewLocation, container: HTMLElement) {
    this.location = location;
    this.container = container;
    onDidChangeViews((loc) => { if (loc === this.location) this.syncViews(); });
    this.resizeObserver = new ResizeObserver(() => this.layout());
    this.resizeObserver.observe(container);
    this.syncViews();
  }

  list(): ViewDescriptor[] {
    return getViews(this.location);
  }

  meta(id: string): { badge: number | string | null; title: string; actions: ViewAction[] } | null {
    const s = this.states.get(id);
    return s ? { badge: s.badge, title: s.title, actions: s.actions } : null;
  }

  has(id: string): boolean {
    return this.states.has(id);
  }

  show(id: string): boolean {
    const target = this.states.get(id);
    if (!target) return false;
    for (const s of this.states.values()) {
      if (s !== target && s.visible) { s.visible = false; s.body.classList.remove('active'); s.onHide.fire(); }
    }
    target.body.classList.add('active');
    this.ensureRendered(target);
    const was = target.visible;
    target.visible = true;
    this.active = id;
    if (!was) target.onShow.fire();
    this.layout();
    this.onDidChangeActive.fire(id);
    return true;
  }

  /** Runs the view's render() once (also for views that are not shown yet, e.g. to keep a badge current). */
  private ensureRendered(target: ViewState): void {
    if (target.rendered) return;
    target.rendered = true;
    try {
      const ctx = this.makeContext(target);
      target.renderResult = target.desc.render(target.body, ctx);
      if (target.renderResult) target.store.add(target.renderResult);
    } catch (e) {
      console.error(`[scrub] view ${target.desc.id} failed to render`, e);
      target.body.textContent = `This view failed to load: ${(e as Error).message}`;
    }
  }

  hideActive(): void {
    for (const s of this.states.values()) {
      if (s.visible) { s.visible = false; s.body.classList.remove('active'); s.onHide.fire(); }
    }
    this.active = null;
    this.onDidChangeActive.fire(null);
  }

  /** Re-announces visibility (the whole host was hidden or shown). */
  setHostVisible(visible: boolean): void {
    const s = this.active ? this.states.get(this.active) : undefined;
    if (!s) return;
    if (visible && !s.visible) { s.visible = true; s.onShow.fire(); this.layout(); }
    else if (!visible && s.visible) { s.visible = false; s.onHide.fire(); }
  }

  layout(): void {
    const s = this.active ? this.states.get(this.active) : undefined;
    if (!s || !s.visible) return;
    const r = this.container.getBoundingClientRect();
    s.onResize.fire({ width: r.width, height: r.height });
  }

  // ------------------------------------------------------------------------------------------

  private syncViews(): void {
    const wanted = new Map(this.list().map((d) => [d.id, d]));
    for (const [id, s] of this.states) {
      if (!wanted.has(id) || wanted.get(id) !== s.desc) {
        const wasActive = this.active === id;
        s.store.dispose();
        s.body.remove();
        this.states.delete(id);
        if (wasActive) { this.active = null; this.onDidChangeActive.fire(null); }
      }
    }
    for (const [id, desc] of wanted) {
      if (this.states.has(id)) continue;
      const body = h('div.view-body', { dataset: { view: id } });
      this.container.appendChild(body);
      this.states.set(id, {
        desc, body, store: new DisposableStore(), rendered: false, visible: false, badge: null, title: desc.title, actions: [],
        onShow: new Emitter(), onHide: new Emitter(), onResize: new Emitter(), renderResult: undefined,
      });
      if (desc.eager) this.ensureRendered(this.states.get(id)!);
    }
    this.onDidChangeMeta.fire();
  }

  private makeContext(s: ViewState): ViewContext {
    const notify = () => this.onDidChangeMeta.fire();
    return {
      id: s.desc.id,
      setBadge: (v) => { if (s.badge !== v) { s.badge = v; notify(); } },
      setTitle: (t) => { s.title = t; notify(); },
      setActions: (a) => { s.actions = a; notify(); },
      isVisible: () => s.visible,
      onDidShow: s.onShow.event,
      onDidHide: s.onHide.event,
      onDidResize: s.onResize.event,
      store: s.store,
    };
  }
}
