// File and editor-tab commands, folder opening and the window close protocol.

import { registerCommand, services } from '../api.ts';
import { basename } from '../lib/paths.ts';
import { registerMenuCheck } from '../workbench/menu-state.ts';
import type { QuickItem } from '../workbench/quickinput.ts';

/** Switches the workspace folder. Unsaved editors are dealt with first; returns false when the user cancelled. */
export async function openFolder(path: string): Promise<boolean> {
  if (services.workspace.root && services.workspace.root.toLowerCase() === path.toLowerCase()) {
    services.layout.showSidebarView('explorer');
    return true;
  }
  if (!(await services.editors.closeAll())) return false;
  const ok = await services.workspace.open(path);
  if (!ok) return false;
  services.layout.showSidebarView('explorer');
  await services.editors.restoreSession();
  return true;
}

export async function closeFolder(): Promise<void> {
  if (!(await services.editors.closeAll())) return;
  await services.workspace.close();
}

/** Opens a file or folder dropped on the window or passed on the command line. */
export async function openPath(path: string): Promise<void> {
  try {
    const st = await window.scrub.fs.stat(path);
    if (st.isDirectory) await openFolder(path);
    else {
      await services.editors.openFile(path, { preview: false });
      services.workspace.addRecent(path, 'file');
    }
  } catch (e) {
    services.notifications.error(`Cannot open ${path}: ${(e as { message?: string }).message ?? String(e)}`);
  }
}

export function activateFileCommands(): void {
  const cat = 'File';
  registerCommand('file.new', async () => { await services.editors.openUntitled(); }, { title: 'New File', category: cat });
  registerCommand('file.open', async () => {
    const picked = await window.scrub.dialog.open({ title: 'Open File', properties: ['openFile', 'multiSelections'], defaultPath: services.workspace.root ?? window.scrub.app.paths.documents });
    for (const p of picked ?? []) await services.editors.openFile(p, { preview: false });
  }, { title: 'Open File...', category: cat });
  registerCommand('file.openFolder', async () => {
    const picked = await window.scrub.dialog.open({ title: 'Open Folder', properties: ['openDirectory'], defaultPath: services.workspace.root ?? window.scrub.app.paths.documents });
    if (picked?.[0]) await openFolder(picked[0]);
  }, { title: 'Open Folder...', category: cat });
  registerCommand('file.openFolderPath', async (p: unknown) => { if (typeof p === 'string') await openFolder(p); });
  registerCommand('file.openRecent', async () => {
    const recent = services.workspace.recent();
    if (recent.length === 0) { services.notifications.info('There are no recent folders or files yet.'); return; }
    const items: Array<QuickItem & { path: string; kind: 'folder' | 'file' }> = recent.map((r) => ({
      label: basename(r.path), description: r.path, icon: r.kind === 'folder' ? 'folder' : 'file', path: r.path, kind: r.kind,
    }));
    const pick = await services.quickInput.pick({ placeholder: 'Open Recent', items });
    if (pick) await openPath(pick.path);
  }, { title: 'Open Recent...', category: cat });
  registerCommand('file.closeFolder', closeFolder, { title: 'Close Folder', category: cat });

  registerCommand('file.save', async () => { await services.editors.saveActive(); }, { title: 'Save', category: cat });
  registerCommand('file.saveAs', async () => { await services.editors.saveActiveAs(); }, { title: 'Save As...', category: cat });
  registerCommand('file.saveAll', async () => { await services.editors.saveAll(); }, { title: 'Save All', category: cat });
  registerCommand('file.revert', async () => {
    const ed = services.editors.activeEditor();
    if (!ed?.revert) return;
    if (ed.isDirty() && !(await services.dialogs.confirm<boolean>({
      title: 'Revert File', message: `Discard your changes to ${basename(ed.path)} and reload it from disk?`,
      buttons: [{ label: 'Revert', value: true, primary: true, danger: true }, { label: 'Cancel', value: false }], cancelValue: false,
    }))) return;
    await ed.revert();
  }, { title: 'Revert File', category: cat });
  registerCommand('file.toggleAutoSave', () => { services.documents.setAutoSave(!services.documents.autoSave); }, { title: 'Toggle Auto Save', category: cat });
  registerMenuCheck('file.toggleAutoSave', () => services.documents.autoSave);

  registerCommand('editor.close', async () => { await services.editors.closeActive(); }, { title: 'Close Editor', category: 'View' });
  registerCommand('editor.closeAll', async () => { await services.editors.closeAll(); }, { title: 'Close All Editors', category: 'View' });
  registerCommand('editor.closeSaved', async () => { await services.editors.closeSaved(); }, { title: 'Close Saved Editors', category: 'View' });
  registerCommand('editor.reopenClosed', async () => { await services.editors.reopenClosed(); }, { title: 'Reopen Closed Editor', category: 'View' });
  registerCommand('editor.nextTab', () => services.editors.cycleTab(1), { title: 'Open Next Editor', category: 'View' });
  registerCommand('editor.prevTab', () => services.editors.cycleTab(-1), { title: 'Open Previous Editor', category: 'View' });

  registerCommand('app.closeWindow', () => window.scrub.window.close(), { title: 'Close Window', category: cat });
  registerCommand('app.quit', () => window.scrub.window.action('quit'), { title: 'Exit', category: cat });
}
