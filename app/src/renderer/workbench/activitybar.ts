// Activity bar: one button per sidebar view, plus the Settings gear at the bottom.

import { services } from '../api.ts';
import { clear, h, icon } from '../lib/dom.ts';
import type { MenuItem } from './context-menu.ts';

export function createActivityBar(bar: HTMLElement): void {
  const layout = services.layout;
  const top = h('div.ab-top');
  const bottom = h('div.ab-bottom');
  bar.append(top, bottom);

  const gear = h<HTMLButtonElement>('button.ab-item', { title: 'Manage', 'aria-label': 'Manage', 'aria-haspopup': 'true', tabindex: '-1' }, icon('settings-gear'));
  gear.addEventListener('click', () => {
    const items: MenuItem[] = [
      { label: 'Command Palette...', command: 'view.commandPalette' },
      { separator: true },
      { label: 'Settings', command: 'preferences.openSettings' },
      { label: 'Keyboard Shortcuts', command: 'preferences.openKeybindings' },
      { label: 'Color Theme', command: 'preferences.colorTheme' },
      { separator: true },
      { label: 'Open Settings File (scrub.toml)', command: 'preferences.openSettingsFile' },
      { label: 'Open Config Folder', command: 'help.openConfigFolder' },
    ];
    services.contextMenu.show(items, gear, { align: 'beside' });
  });
  bottom.appendChild(gear);

  const render = () => {
    clear(top);
    const active = layout.sidebarVisible ? layout.sidebarHost.active : null;
    for (const v of layout.sidebarHost.list()) {
      if (v.hidden) continue;
      const m = layout.sidebarHost.meta(v.id);
      const key = services.keybindings?.labelFor(`view.${v.id}`) ?? '';
      const label = `${m?.title ?? v.title}${key ? ` (${key})` : ''}`;
      const btn = h<HTMLButtonElement>(`button.ab-item${v.id === active ? '.active' : ''}`, {
        title: label, 'aria-label': m?.title ?? v.title, 'aria-pressed': v.id === active ? 'true' : 'false',
        tabindex: '-1', dataset: { view: v.id },
        onclick: () => layout.toggleSidebarView(v.id),
      }, icon(v.icon));
      if (m?.badge !== null && m?.badge !== undefined && m.badge !== 0 && m.badge !== '') {
        btn.appendChild(h('span.ab-badge', null, typeof m.badge === 'number' && m.badge > 99 ? '99+' : String(m.badge)));
      }
      top.appendChild(btn);
    }
    roving();
  };

  // One tab stop for the whole bar; arrows move within it.
  const roving = () => {
    const items = [...bar.querySelectorAll<HTMLButtonElement>('.ab-item')];
    const current = items.find((b) => b.tabIndex === 0) ?? items.find((b) => b.classList.contains('active')) ?? items[0];
    items.forEach((b) => { b.tabIndex = b === current ? 0 : -1; });
  };
  bar.addEventListener('keydown', (e) => {
    if (e.key !== 'ArrowDown' && e.key !== 'ArrowUp') return;
    const items = [...bar.querySelectorAll<HTMLButtonElement>('.ab-item')];
    const i = items.indexOf(document.activeElement as HTMLButtonElement);
    if (i < 0) return;
    e.preventDefault();
    const next = items[(i + (e.key === 'ArrowDown' ? 1 : -1) + items.length) % items.length]!;
    items.forEach((b) => { b.tabIndex = b === next ? 0 : -1; });
    next.focus();
  });

  layout.sidebarHost.onDidChangeActive.event(render);
  layout.sidebarHost.onDidChangeMeta.event(render);
  layout.onDidChange.event(render);
  render();
}
