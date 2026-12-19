// Popup menus (context menus and the menu bar's dropdowns): keyboard navigable, submenus, checks, shortcut labels.

import '../styles/menu.css';
import { executeCommand, services } from '../api.ts';
import { h, icon } from '../lib/dom.ts';
import { mnemonicOf, stripMnemonic } from '../../shared/menu-model.ts';

export interface MenuItem {
  label?: string;
  /** Command to run (its keybinding is shown). */
  command?: string;
  args?: unknown;
  /** Or a function. */
  run?: () => void | Promise<void>;
  separator?: boolean;
  submenu?: MenuItem[];
  disabled?: boolean;
  checked?: boolean;
  /** Codicon name shown in the gutter. */
  icon?: string;
  /** Overrides the shortcut label. */
  shortcut?: string;
}

export interface MenuHandle {
  close(): void;
}

export interface ShowOptions {
  onClose?: () => void;
  /** Position relative to an anchor element: below it (menu bar) or to its right. */
  align?: 'below' | 'beside';
  /** Called for ArrowLeft/ArrowRight at the top level (menu bar navigation). */
  onHorizontal?: (dir: -1 | 1) => void;
  focus?: boolean;
}

interface Level {
  el: HTMLElement;
  items: MenuItem[];
  rows: HTMLElement[];
  active: number;
  parent: Level | null;
}

export class ContextMenuService {
  private layer: HTMLElement | null = null;
  private levels: Level[] = [];
  private opts: ShowOptions = {};
  private cleanup: Array<() => void> = [];
  /** performance.now() of the last close (lets a toggle button ignore the click that closed the menu). */
  closedAt = 0;

  isOpen(): boolean {
    return this.layer !== null;
  }

  show(items: MenuItem[], at: { x: number; y: number } | HTMLElement, opts: ShowOptions = {}): MenuHandle {
    this.close();
    this.opts = opts;
    const layer = h('div.menu-layer');
    document.body.appendChild(layer);
    this.layer = layer;
    const root = this.buildLevel(items, null);
    let x: number;
    let y: number;
    if (at instanceof HTMLElement) {
      const r = at.getBoundingClientRect();
      if (opts.align === 'beside') { x = r.right; y = r.top; } else { x = r.left; y = r.bottom; }
    } else { x = at.x; y = at.y; }
    this.place(root, x, y);
    this.levels = [root];

    const onDown = (e: MouseEvent) => { if (!(e.target as HTMLElement).closest('.menu')) this.close(); };
    const onKey = (e: KeyboardEvent) => this.onKey(e);
    const onBlur = () => this.close();
    document.addEventListener('mousedown', onDown, true);
    document.addEventListener('keydown', onKey, true);
    window.addEventListener('blur', onBlur);
    this.cleanup = [
      () => document.removeEventListener('mousedown', onDown, true),
      () => document.removeEventListener('keydown', onKey, true),
      () => window.removeEventListener('blur', onBlur),
    ];
    if (opts.focus !== false) this.setActive(root, this.firstEnabled(root, 0, 1));
    return { close: () => this.close() };
  }

  close(): void {
    if (!this.layer) return;
    this.cleanup.forEach((f) => f());
    this.cleanup = [];
    this.layer.remove();
    this.layer = null;
    this.levels = [];
    this.closedAt = performance.now();
    const cb = this.opts.onClose;
    this.opts = {};
    cb?.();
  }

  // ------------------------------------------------------------------------------------------

  private buildLevel(items: MenuItem[], parent: Level | null): Level {
    const rows: HTMLElement[] = [];
    const el = h('div.menu', { role: 'menu' });
    const level: Level = { el, items, rows, active: -1, parent };
    items.forEach((it, i) => {
      if (it.separator) { el.appendChild(h('div.menu-sep', { role: 'separator' })); rows.push(el.lastElementChild as HTMLElement); return; }
      const shortcut = it.shortcut ?? (it.command ? services.keybindings?.labelFor(it.command) ?? '' : '');
      const mn = it.label ? mnemonicOf(it.label) : null;
      const row = h(`div.menu-item${it.disabled ? '.disabled' : ''}`, { role: it.checked !== undefined ? 'menuitemcheckbox' : 'menuitem', 'aria-disabled': it.disabled ? 'true' : null },
        h('span.menu-check', null, it.checked ? icon('check') : it.icon ? icon(it.icon) : null),
        h('span.menu-label', null, stripMnemonic(it.label ?? '')),
        h('span.menu-shortcut', null, shortcut),
        h('span.menu-arrow', null, it.submenu ? icon('chevron-right') : null));
      if (mn) row.dataset.mnemonic = mn;
      row.addEventListener('mouseenter', () => this.hover(level, i));
      row.addEventListener('click', (e) => { e.stopPropagation(); this.activate(level, i); });
      el.appendChild(row);
      rows.push(row);
    });
    this.layer!.appendChild(el);
    return level;
  }

  private place(level: Level, x: number, y: number): void {
    const { el } = level;
    el.style.left = '0px';
    el.style.top = '0px';
    const r = el.getBoundingClientRect();
    const W = window.innerWidth;
    const H = window.innerHeight;
    let left = x;
    let top = y;
    if (left + r.width > W - 4) left = Math.max(4, W - r.width - 4);
    if (top + r.height > H - 4) top = Math.max(4, H - r.height - 4);
    el.style.left = `${left}px`;
    el.style.top = `${top}px`;
  }

  private hover(level: Level, i: number): void {
    const it = level.items[i]!;
    if (it.separator) return;
    this.closeAfter(level);
    this.setActive(level, i);
    if (it.submenu && !it.disabled) this.openSub(level, i);
  }

  private openSub(level: Level, i: number): void {
    const it = level.items[i]!;
    if (!it.submenu) return;
    this.closeAfter(level);
    const sub = this.buildLevel(it.submenu, level);
    const r = level.rows[i]!.getBoundingClientRect();
    let x = r.right - 2;
    sub.el.style.left = '0px';
    const w = sub.el.getBoundingClientRect().width;
    if (x + w > window.innerWidth - 4) x = Math.max(4, r.left - w + 2);
    this.place(sub, x, r.top - 4);
    this.levels.push(sub);
    this.setActive(sub, this.firstEnabled(sub, 0, 1));
  }

  private closeAfter(level: Level): void {
    const idx = this.levels.indexOf(level);
    while (this.levels.length > idx + 1) this.levels.pop()!.el.remove();
  }

  private setActive(level: Level, i: number): void {
    level.rows.forEach((r, k) => r.classList.toggle('active', k === i));
    level.active = i;
  }

  private firstEnabled(level: Level, from: number, step: 1 | -1): number {
    const n = level.items.length;
    for (let k = 0; k < n; k++) {
      const i = (((from + k * step) % n) + n) % n;
      const it = level.items[i]!;
      if (!it.separator && !it.disabled) return i;
    }
    return -1;
  }

  private activate(level: Level, i: number): void {
    const it = level.items[i]!;
    if (it.separator || it.disabled) return;
    if (it.submenu) { this.openSub(level, i); return; }
    this.close();
    if (it.run) void Promise.resolve(it.run()).catch((e) => services.notifications.error(String((e as Error)?.message ?? e)));
    else if (it.command) void executeCommand(it.command, ...(it.args === undefined ? [] : [it.args])).catch(() => undefined);
  }

  private onKey(e: KeyboardEvent): void {
    const level = this.levels[this.levels.length - 1];
    if (!level) return;
    const stop = () => { e.preventDefault(); e.stopPropagation(); };
    switch (e.key) {
      case 'Escape': stop(); if (level.parent) { this.closeAfter(level.parent); } else this.close(); return;
      case 'ArrowDown': stop(); this.setActive(level, this.firstEnabled(level, level.active + 1, 1)); return;
      case 'ArrowUp': stop(); this.setActive(level, this.firstEnabled(level, level.active - 1 < 0 ? level.items.length - 1 : level.active - 1, -1)); return;
      case 'Home': stop(); this.setActive(level, this.firstEnabled(level, 0, 1)); return;
      case 'End': stop(); this.setActive(level, this.firstEnabled(level, level.items.length - 1, -1)); return;
      case 'ArrowRight':
        stop();
        if (level.active >= 0 && level.items[level.active]?.submenu) this.openSub(level, level.active);
        else if (!level.parent) this.opts.onHorizontal?.(1);
        return;
      case 'ArrowLeft':
        stop();
        if (level.parent) this.closeAfter(level.parent);
        else this.opts.onHorizontal?.(-1);
        return;
      case 'Enter': case ' ': stop(); if (level.active >= 0) this.activate(level, level.active); return;
      case 'Tab': stop(); return;
      default: {
        if (e.key.length === 1 && !e.ctrlKey && !e.metaKey) {
          const k = e.key.toLowerCase();
          const i = level.rows.findIndex((r) => r.dataset.mnemonic === k);
          if (i >= 0) { stop(); this.activate(level, i); }
        }
      }
    }
  }
}
