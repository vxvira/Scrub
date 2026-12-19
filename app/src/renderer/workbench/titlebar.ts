// Custom title bar: app icon, menu bar (Windows/Linux), title, window controls. On macOS the traffic lights are native
// (hiddenInset), the menu lives in the system menu bar and only the title is drawn here.

import '../styles/titlebar.css';
import { MENU_BAR, mnemonicOf, stripMnemonic, type MenuEntry } from '../../shared/menu-model.ts';
import { bus, services } from '../api.ts';
import { h, icon, clear } from '../lib/dom.ts';
import { basename } from '../lib/paths.ts';
import type { MenuItem } from './context-menu.ts';
import { menuChecked } from './menu-state.ts';

const LOGO = `<svg viewBox="0 0 16 16" width="16" height="16" aria-hidden="true"><rect x="1" y="1" width="14" height="14" rx="3.5" fill="var(--accent)"/><path d="M10.6 5.4c-.5-.8-1.4-1.2-2.6-1.2-1.5 0-2.6.8-2.6 2 0 1.1.8 1.6 2.3 2l.9.2c.9.2 1.2.5 1.2.9 0 .5-.5.9-1.4.9-.9 0-1.5-.4-1.8-1.1l-1.2.6c.5 1.1 1.6 1.7 3 1.7 1.7 0 2.8-.9 2.8-2.1 0-1.1-.7-1.7-2.2-2l-.9-.2c-.8-.2-1.2-.4-1.2-.9 0-.4.5-.8 1.2-.8.7 0 1.2.3 1.5.8z" fill="var(--accent-foreground)"/></svg>`;

function toItems(entries: MenuEntry[]): MenuItem[] {
  return entries.map((e): MenuItem => {
    if (e.separator) return { separator: true };
    const item: MenuItem = { label: e.label ?? '' };
    if (e.submenu) item.submenu = toItems(e.submenu);
    if (e.command) {
      item.command = e.command;
      if (e.args !== undefined) item.args = e.args;
      const c = menuChecked(e.command);
      if (c !== undefined) item.checked = c;
    }
    return item;
  });
}

export function createTitleBar(root: HTMLElement): void {
  const platform = window.scrub.app.platform;
  const isMac = platform === 'darwin';
  const bar = root;
  bar.classList.add(isMac ? 'mac' : 'custom');

  const title = h('div.tb-title', { 'aria-live': 'polite' });
  const updateTitle = () => {
    const ed = services.editors?.activeEditor();
    const path = ed?.path ?? null;
    const dirty = ed?.isDirty() ? '\u25CF ' : '';
    const file = path ? (path.startsWith('untitled:') ? path.slice(9) : basename(path)) : '';
    const folder = services.workspace.name();
    const parts = [file && dirty + file, folder, 'Scrub'].filter(Boolean);
    title.textContent = parts.join(' - ');
    document.title = parts.join(' - ');
  };

  if (isMac) {
    bar.append(h('div.tb-mac-spacer'), title);
  } else {
    const logo = h('div.tb-icon', { 'aria-hidden': 'true' });
    logo.innerHTML = LOGO;
    const menubar = h('div.menubar', { role: 'menubar', 'aria-label': 'Application menu' });
    setupMenubar(menubar);
    const minimize = h('button.win-btn', { title: 'Minimize', 'aria-label': 'Minimize', onclick: () => void window.scrub.window.minimize() }, icon('chrome-minimize'));
    const maximize = h('button.win-btn', { title: 'Maximize', 'aria-label': 'Maximize', onclick: () => void window.scrub.window.maximize() }, icon('chrome-maximize'));
    const close = h('button.win-btn.close', { title: 'Close', 'aria-label': 'Close', onclick: () => void window.scrub.window.close() }, icon('chrome-close'));
    const setMax = (m: boolean) => {
      clear(maximize);
      maximize.appendChild(icon(m ? 'chrome-restore' : 'chrome-maximize'));
      maximize.title = m ? 'Restore' : 'Maximize';
      maximize.setAttribute('aria-label', maximize.title);
    };
    void window.scrub.window.isMaximized().then(setMax);
    window.scrub.on<{ maximized: boolean }>('window.maximized', (e) => setMax(e.maximized));
    bar.append(logo, menubar, title, h('div.win-controls', null, minimize, maximize, close));
  }

  bus.on('editor.activeChanged', updateTitle);
  bus.on('document.dirtyChanged', updateTitle);
  bus.on('workspace.changed', updateTitle);
  updateTitle();
}

function setupMenubar(menubar: HTMLElement): void {
  const buttons: HTMLButtonElement[] = [];
  let openIndex = -1;
  let lastClosedIndex = -1;
  let altArmed = false;

  const close = () => { services.contextMenu.close(); };

  const open = (i: number, focusFirst = true) => {
    const m = MENU_BAR[i]!;
    openIndex = i;
    buttons.forEach((b, k) => { b.classList.toggle('open', k === i); b.setAttribute('aria-expanded', k === i ? 'true' : 'false'); });
    services.contextMenu.show(toItems(m.items), buttons[i]!, {
      align: 'below',
      focus: focusFirst,
      onClose: () => {
        if (openIndex === i) { openIndex = -1; lastClosedIndex = i; buttons.forEach((b) => { b.classList.remove('open'); b.setAttribute('aria-expanded', 'false'); }); }
      },
      onHorizontal: (dir) => {
        const next = (i + dir + MENU_BAR.length) % MENU_BAR.length;
        open(next);
      },
    });
  };

  MENU_BAR.forEach((m, i) => {
    const mn = mnemonicOf(m.label);
    const label = stripMnemonic(m.label);
    const btn = h<HTMLButtonElement>('button.menu-btn', { role: 'menuitem', 'aria-haspopup': 'true', 'aria-expanded': 'false', tabindex: '-1', dataset: { menu: m.id } });
    if (mn) {
      const idx = label.toLowerCase().indexOf(mn);
      btn.append(label.slice(0, idx), h('u.mnemonic', null, label[idx]!), label.slice(idx + 1));
    } else btn.textContent = label;
    btn.addEventListener('click', () => {
      // The mousedown that reached this button already closed its own open menu: that click toggles it off.
      if (lastClosedIndex === i && performance.now() - services.contextMenu.closedAt < 250) { lastClosedIndex = -1; return; }
      open(i);
    });
    btn.addEventListener('mouseenter', () => { if (openIndex >= 0 && openIndex !== i) open(i, false); });
    menubar.appendChild(btn);
    buttons.push(btn);
  });

  // Alt alone arms the menu bar; Alt+letter opens a menu; Escape disarms.
  window.addEventListener('keydown', (e) => {
    if (e.key === 'Alt') { altArmed = true; menubar.classList.add('alt'); return; }
    if (e.altKey && !e.ctrlKey && !e.metaKey && e.key.length === 1) {
      const k = e.key.toLowerCase();
      const i = MENU_BAR.findIndex((m) => mnemonicOf(m.label) === k);
      if (i >= 0) { e.preventDefault(); e.stopPropagation(); altArmed = false; open(i); return; }
    }
    altArmed = false;
    if (e.key === 'Escape') menubar.classList.remove('alt');
  }, true);
  window.addEventListener('keyup', (e) => {
    if (e.key === 'Alt') {
      menubar.classList.toggle('alt', false);
      if (altArmed && !services.contextMenu.isOpen()) { altArmed = false; open(0); } else altArmed = false;
    }
  }, true);
  window.addEventListener('blur', () => { altArmed = false; menubar.classList.remove('alt'); close(); });
}
