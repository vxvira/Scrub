// Native application menu. On Windows/Linux the window is frameless and the renderer draws the menu bar from the same
// model (src/shared/menu-model.ts), so no native menu is installed there. On macOS the system menu bar is the only
// place a menu can live, so it is built here and every click is forwarded to the renderer as a command id.
// Accelerators are deliberately not registered natively: the renderer's keybinding resolver owns all shortcuts, which
// avoids double handling and keeps clipboard/undo inside Monaco's own stacks.

import { Menu, app, type MenuItemConstructorOptions } from 'electron';
import { MENU_BAR, stripMnemonic, type MenuEntry } from '../shared/menu-model.ts';

function convert(entries: MenuEntry[], send: (id: string, args?: unknown) => void): MenuItemConstructorOptions[] {
  return entries.map((e): MenuItemConstructorOptions => {
    if (e.separator) return { type: 'separator' };
    const label = stripMnemonic(e.label ?? '');
    if (e.submenu) return { label, submenu: convert(e.submenu, send) };
    const command = e.command!;
    return { label, click: () => send(command, e.args) };
  });
}

export function installMenu(send: (id: string, args?: unknown) => void): void {
  if (process.platform !== 'darwin') {
    Menu.setApplicationMenu(null);
    return;
  }
  const template: MenuItemConstructorOptions[] = [
    {
      label: app.name,
      submenu: [
        { label: `About ${app.name}`, click: () => send('help.about') },
        { type: 'separator' },
        { role: 'services' },
        { type: 'separator' },
        { role: 'hide' },
        { role: 'hideOthers' },
        { role: 'unhide' },
        { type: 'separator' },
        { label: `Quit ${app.name}`, click: () => send('app.quit') },
      ],
    },
    ...MENU_BAR.map((m): MenuItemConstructorOptions => ({
      label: stripMnemonic(m.label),
      submenu: convert(m.items.filter((i) => i.command !== 'app.quit' && i.command !== 'help.about'), send),
    })),
    { label: 'Window', role: 'windowMenu' },
  ];
  Menu.setApplicationMenu(Menu.buildFromTemplate(template));
}
