// Welcome tab: start actions, recent folders and files, a few pointers.

import { executeCommand, registerCommand, registerEditor, services, type EditorContext } from '../api.ts';
import { PageEditor } from '../editors/page-editor.ts';
import { clear, h, icon } from '../lib/dom.ts';
import { basename, dirname } from '../lib/paths.ts';

export const WELCOME_PATH = 'scrub:welcome';

class WelcomeEditor extends PageEditor {
  readonly type = 'welcome';

  constructor(path: string, ctx: EditorContext) {
    super(path, ctx, 'welcome');
    ctx.setTitle('Welcome');
    this.store.add(services.workspace.onDidChangeRoot.event(() => this.render()));
    this.render();
  }

  override onShow(): void { this.render(); }

  private action(iconName: string, label: string, command: string): HTMLElement {
    const key = services.keybindings.labelFor(command);
    return h('button.welcome-action', { onclick: () => void executeCommand(command).catch(() => undefined) },
      icon(iconName), h('span.wa-label', null, label), key ? h('span.wa-key', null, key) : null);
  }

  private render(): void {
    clear(this.body);
    const recent = services.workspace.recent();
    const recents = h('div.welcome-recent');
    if (recent.length === 0) recents.appendChild(h('div.welcome-empty', null, 'No recent folders yet.'));
    for (const r of recent.slice(0, 8)) {
      recents.appendChild(h('div.recent-row', null,
        h('button.recent-link', {
          title: r.path,
          onclick: () => void (r.kind === 'folder' ? executeCommand('file.openFolderPath', r.path) : services.editors.openFile(r.path, { preview: false })),
        }, icon(r.kind === 'folder' ? 'folder' : 'file'), h('span.recent-name', null, basename(r.path))),
        h('span.recent-path', null, dirname(r.path)),
        h('button.icon-btn.recent-remove', {
          title: 'Remove from recent', 'aria-label': 'Remove from recent',
          onclick: () => { services.workspace.removeRecent(r.path); this.render(); },
        }, icon('close'))));
    }
    this.body.append(
      h('h1', null, 'Scrub'),
      h('p.welcome-sub', null, 'Plain-English data work, compiled to C++.'),
      h('div.welcome-cols', null,
        h('section', null,
          h('h2', null, 'Start'),
          this.action('new-file', 'New File', 'file.new'),
          this.action('go-to-file', 'Open File...', 'file.open'),
          this.action('folder-opened', 'Open Folder...', 'file.openFolder'),
          h('h2', null, 'Recent'),
          recents),
        h('section', null,
          h('h2', null, 'Help'),
          this.action('book', 'Documentation', 'view.docs'),
          this.action('terminal', 'Open Terminal', 'terminal.toggle'),
          this.action('symbol-color', 'Color Theme', 'preferences.colorTheme'),
          this.action('settings-gear', 'Settings', 'preferences.openSettings'),
          this.action('keyboard', 'Keyboard Shortcuts', 'preferences.openKeybindings'),
          h('h2', null, 'Tips'),
          h('ul.welcome-tips', null,
            h('li', null, 'Press Ctrl+Shift+P for every command and Ctrl+P to jump to a file.'),
            h('li', null, 'Press Ctrl+Alt+R to run the current file; output appears in the panel below.')))));
  }
}

export function activateWelcome(): void {
  registerEditor({ id: 'welcome', label: 'Welcome', match: (p) => (p === WELCOME_PATH ? 1000 : 0), create: (p, ctx) => new WelcomeEditor(p, ctx) });
  registerCommand('help.welcome', async () => { await services.editors.openFile(WELCOME_PATH, { preview: false }); }, { title: 'Welcome', category: 'Help' });
}
