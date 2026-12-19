// Toasts (bottom right) and a history list (bell in the status bar). Errors stay until dismissed.

import '../styles/notifications.css';
import { Emitter } from '../lib/disposable.ts';
import { h, icon, clear } from '../lib/dom.ts';
import { services } from '../api.ts';

export type Severity = 'info' | 'warning' | 'error';

export interface NotificationAction {
  label: string;
  primary?: boolean;
  run(): void | Promise<void>;
}

export interface NotifyOptions {
  /** Muted second line (the sidecar's hint). */
  hint?: string;
  actions?: NotificationAction[];
  /** Auto-dismiss after ms; 0 keeps it. Defaults: info 6000, warning 12000, error 0. */
  timeout?: number;
  /** A notification with the same id replaces the earlier one. */
  id?: string;
}

export interface NotificationHandle {
  update(message: string): void;
  dismiss(): void;
}

interface Entry {
  uid: number;
  id: string | undefined;
  severity: Severity;
  message: string;
  opts: NotifyOptions;
  time: number;
  el: HTMLElement | null;
  timer: number | undefined;
  dismissedToast: boolean;
}

const MAX_TOASTS = 4;
const MAX_HISTORY = 100;

export class NotificationService {
  readonly onDidChange = new Emitter<void>();
  private entries: Entry[] = [];
  private nextUid = 1;
  private toastHost: HTMLElement | null = null;
  private center: HTMLElement | null = null;
  private centerList: HTMLElement | null = null;

  mount(parent: HTMLElement): void {
    this.toastHost = h('div.toast-host', { role: 'region', 'aria-label': 'Notifications', 'aria-live': 'polite' });
    parent.appendChild(this.toastHost);
  }

  info(message: string, opts: NotifyOptions = {}): NotificationHandle { return this.add('info', message, opts); }
  warn(message: string, opts: NotifyOptions = {}): NotificationHandle { return this.add('warning', message, opts); }
  error(message: string, opts: NotifyOptions = {}): NotificationHandle { return this.add('error', message, opts); }

  /** A persistent toast for a long task: `report` updates the text, `done` closes it. */
  progress(title: string): { report(message: string): void; done(message?: string): void } {
    const handle = this.add('info', title, { timeout: 0 });
    return {
      report: (m) => handle.update(`${title}: ${m}`),
      done: (m) => { handle.dismiss(); if (m) this.info(m); },
    };
  }

  history(): Array<{ severity: Severity; message: string; time: number }> {
    return this.entries.map((e) => ({ severity: e.severity, message: e.message, time: e.time }));
  }

  unreadCount(): number {
    return this.entries.filter((e) => !e.dismissedToast).length;
  }

  /** Dismisses all visible toasts (Escape). */
  clearToasts(): void {
    for (const e of this.entries) this.hideToast(e);
    this.sync();
  }

  clearAll(): void {
    this.clearToasts();
    this.entries = [];
    this.renderCenter();
    this.onDidChange.fire();
  }

  toggleCenter(anchor?: HTMLElement): void {
    if (this.center) { this.closeCenter(); return; }
    this.center = h('div.notification-center', { role: 'dialog', 'aria-label': 'Notifications' },
      h('div.nc-header', null,
        h('span', null, 'Notifications'),
        h('button.nc-clear', { title: 'Clear All', onclick: () => this.clearAll() }, icon('clear-all')),
        h('button.nc-clear', { title: 'Close', onclick: () => this.closeCenter() }, icon('close'))),
      (this.centerList = h('div.nc-list')));
    document.body.appendChild(this.center);
    const r = anchor?.getBoundingClientRect();
    if (r) { this.center.style.right = `${Math.max(8, window.innerWidth - r.right)}px`; }
    this.renderCenter();
    const away = (ev: MouseEvent) => {
      if (this.center && !this.center.contains(ev.target as Node) && !anchor?.contains(ev.target as Node)) {
        this.closeCenter();
        document.removeEventListener('mousedown', away, true);
      }
    };
    document.addEventListener('mousedown', away, true);
  }

  // ------------------------------------------------------------------------------------------

  private add(severity: Severity, message: string, opts: NotifyOptions): NotificationHandle {
    if (opts.id) {
      const existing = this.entries.find((e) => e.id === opts.id);
      if (existing) this.remove(existing);
    }
    const entry: Entry = {
      uid: this.nextUid++, id: opts.id, severity, message, opts, time: Date.now(), el: null, timer: undefined, dismissedToast: false,
    };
    this.entries.push(entry);
    if (this.entries.length > MAX_HISTORY) this.entries.shift();
    this.showToast(entry);
    this.onDidChange.fire();
    if (severity === 'error') console.error('[scrub]', message);
    this.renderCenter();
    return {
      update: (m) => { entry.message = m; const t = entry.el?.querySelector('.toast-message'); if (t) t.textContent = m; this.renderCenter(); },
      dismiss: () => this.remove(entry),
    };
  }

  private defaultTimeout(s: Severity): number {
    return s === 'info' ? 6000 : s === 'warning' ? 12000 : 0;
  }

  private showToast(e: Entry): void {
    if (!this.toastHost) return;
    const live = this.entries.filter((x) => x.el);
    while (live.length >= MAX_TOASTS) this.hideToast(live.shift()!);
    const ic = e.severity === 'error' ? 'error' : e.severity === 'warning' ? 'warning' : 'info';
    const actions = e.opts.actions?.length
      ? h('div.toast-actions', null, e.opts.actions.map((a) => h(a.primary ? 'button.btn.primary' : 'button.btn', {
        onclick: () => { void Promise.resolve(a.run()).catch((err) => this.error(String(err?.message ?? err))); this.remove(e); },
      }, a.label)))
      : null;
    e.el = h(`div.toast.${e.severity}`, { role: e.severity === 'error' ? 'alert' : 'status' },
      h('span.toast-icon', null, icon(ic)),
      h('div.toast-body', null,
        h('div.toast-message', null, e.message),
        e.opts.hint ? h('div.toast-hint', null, e.opts.hint) : null,
        actions),
      h('button.toast-close', { title: 'Dismiss (Esc)', 'aria-label': 'Dismiss', onclick: () => this.hideToast(e) }, icon('close')));
    this.toastHost.appendChild(e.el);
    const t = e.opts.timeout ?? this.defaultTimeout(e.severity);
    if (t > 0) e.timer = window.setTimeout(() => this.hideToast(e), t);
    this.sync();
  }

  private hideToast(e: Entry): void {
    if (e.timer !== undefined) { window.clearTimeout(e.timer); e.timer = undefined; }
    e.el?.remove();
    e.el = null;
    e.dismissedToast = true;
    this.sync();
    this.onDidChange.fire();
  }

  private remove(e: Entry): void {
    this.hideToast(e);
    this.entries = this.entries.filter((x) => x !== e);
    this.renderCenter();
    this.onDidChange.fire();
  }

  private sync(): void {
    services.contextKeys?.set('notificationVisible', this.entries.some((e) => e.el));
  }

  private closeCenter(): void {
    this.center?.remove();
    this.center = null;
    this.centerList = null;
  }

  private renderCenter(): void {
    const list = this.centerList;
    if (!list) return;
    clear(list);
    if (this.entries.length === 0) list.appendChild(h('div.nc-empty', null, 'No notifications'));
    for (const e of [...this.entries].reverse()) {
      list.appendChild(h(`div.nc-item.${e.severity}`, null,
        icon(e.severity === 'error' ? 'error' : e.severity === 'warning' ? 'warning' : 'info'),
        h('div.nc-text', null, h('div', null, e.message), e.opts.hint ? h('div.toast-hint', null, e.opts.hint) : null,
          h('div.nc-time', null, new Date(e.time).toLocaleTimeString()))));
    }
  }
}
