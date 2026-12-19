// Run, terminal-adjacent, preferences and help commands.

import { executeCommand, registerCommand, services } from '../api.ts';
import { basename, dirname, join } from '../lib/paths.ts';
import type { CodeEditor } from '../monaco/setup.ts';

async function runActive(debug: boolean): Promise<void> {
  const ed = services.editors.activeEditor();
  // In a notebook, Run File means Run All Cells.
  if (ed?.type === 'notebook') { await executeCommand('notebook.runAll'); return; }
  const mon = ed?.getMonaco?.() as CodeEditor | undefined;
  const model = mon?.getModel();
  if (!ed || !model || model.getLanguageId() !== 'scrub') {
    services.notifications.warn('Open a .scrub file to run it.');
    return;
  }
  if (services.runs.isRunning()) {
    services.notifications.warn('A run is already in progress. Stop it first (Shift+F5).');
    return;
  }
  services.layout.showPanelView('output', false);
  const path = ed.path.startsWith('untitled:') ? null : ed.path;
  await services.runs.start({ text: model.getValue(), path, mode: 'script', debug, label: path ? basename(path) : ed.path.slice(9) });
}

/** Creates a config file with a header when it does not exist yet, then opens it. */
async function openConfigFile(path: string, header: string): Promise<void> {
  try {
    await window.scrub.fs.stat(path);
  } catch {
    try {
      await window.scrub.fs.mkdir(dirname(path), { recursive: true });
      await window.scrub.fs.writeFile(path, header);
    } catch (e) {
      services.notifications.error(`Cannot create ${path}: ${(e as { message?: string }).message ?? String(e)}`);
      return;
    }
  }
  await services.editors.openFile(path, { preview: false });
}

export function activateAppCommands(): void {
  registerCommand('scrub.run.file', () => runActive(false), { title: 'Run: Run File', category: 'Run', keywords: ['execute', 'compile'] });
  registerCommand('scrub.run.debug', () => runActive(true), { title: 'Run: Run File (Debug Build)', category: 'Run' });
  registerCommand('scrub.run.stop', async () => {
    if (services.editors.activeEditor()?.type === 'notebook') { await executeCommand('notebook.interrupt'); return; }
    if (!services.runs.isRunning()) return;
    await services.runs.stop();
  }, { title: 'Run: Stop', category: 'Run' });

  registerCommand('scrub.engine.restart', async () => {
    await services.rpc.restart();
  }, { title: 'Scrub: Restart Engine', category: 'Scrub' });

  registerCommand('scrub.toolchain.install', async () => {
    const p = services.notifications.progress('Installing the C++ toolchain');
    const sub = services.rpc.on<{ phase: string; done: number; total: number | null }>('toolchain.progress', (e) => {
      const pct = e.total ? ` ${Math.round((e.done / e.total) * 100)}%` : '';
      p.report(`${e.phase}${pct}`);
    });
    try {
      const r = await services.rpc.call<{ path: string }>('toolchain.install', {}, { silent: true });
      p.done(`Toolchain installed at ${r.path}.`);
    } catch (e) {
      p.done();
      throw e;
    } finally {
      sub.dispose();
    }
  }, { title: 'Scrub: Install Toolchain', category: 'Scrub', keywords: ['zig', 'compiler'] });

  // Preferences
  registerCommand('preferences.openSettingsFile', async () => {
    const f = services.config.files();
    if (!f) { services.notifications.warn('The configuration has not loaded yet.'); return; }
    await openConfigFile(f.globalToml, '# Scrub settings. See Settings (Ctrl+,) for the available keys.\n');
  }, { title: 'Preferences: Open Settings File (scrub.toml)', category: 'Preferences' });
  registerCommand('preferences.openProjectSettingsFile', async () => {
    const root = services.workspace.root;
    if (!root) { services.notifications.warn('Open a folder to edit its project settings.'); return; }
    await openConfigFile(join(root, 'scrub.toml'), '# Project settings: these override your user settings for this folder.\n');
  }, { title: 'Preferences: Open Project Settings File', category: 'Preferences' });
  registerCommand('preferences.openKeybindings', async () => {
    const f = services.config.files();
    if (!f) { services.notifications.warn('The configuration has not loaded yet.'); return; }
    await openConfigFile(f.keybindings, '# Custom keybindings. Example:\n# [[keybinding]]\n# key = "ctrl+alt+r"\n# command = "scrub.run.file"\n# A command starting with "-" removes a default binding: command = "-file.new"\n');
  }, { title: 'Preferences: Open Keyboard Shortcuts (TOML)', category: 'Preferences' });

  // Help
  registerCommand('help.about', async () => {
    const s = services.rpc.state;
    await services.dialogs.confirm<boolean>({
      title: 'About Scrub', severity: 'info',
      message: `Scrub ${window.scrub.app.version}`,
      detail: `Platform: ${window.scrub.app.platform}\nEngine: ${s.state}${s.message ? ` (${s.message})` : ''}`,
      buttons: [{ label: 'OK', value: true, primary: true }], cancelValue: true,
    });
  }, { title: 'About', category: 'Help' });
  registerCommand('help.openConfigFolder', async () => {
    const f = services.config.files();
    if (!f) return;
    await window.scrub.shell.showItemInFolder(f.globalToml);
  }, { title: 'Open Config Folder', category: 'Help' });
  registerCommand('help.reload', async () => {
    if (!(await services.editors.confirmClose())) return;
    await window.scrub.window.action('reload');
  }, { title: 'Developer: Reload Window', category: 'Developer' });
  registerCommand('help.toggleDevTools', () => window.scrub.window.action('toggleDevTools'), { title: 'Developer: Toggle Developer Tools', category: 'Developer' });
}
