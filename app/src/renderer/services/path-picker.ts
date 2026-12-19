// Choosing files and folders. On this device's own engine that is the native dialog; while a window works on a host
// the files live on the host, so the native dialog (which shows this computer) is replaced by a small browser of the
// host's shared folders built on the quick pick.

import { services } from '../api.ts';
import { basename, dirname, isUnder, join } from '../lib/paths.ts';
import type { QuickItem } from '../workbench/quickinput.ts';

interface Item extends QuickItem {
  data: { kind: 'dir' | 'file' | 'here' | 'up' | 'new'; path: string };
}

interface DirEntry { name: string; path: string; isDirectory: boolean }

type Mode = 'folder' | 'file' | 'save';

function sameRoot(a: string, b: string): boolean {
  return a.replace(/[\\/]+$/, '').toLowerCase() === b.replace(/[\\/]+$/, '').toLowerCase();
}

/** Walks the host's shared folders with the quick pick until the user chooses (or cancels). */
async function browseHost(mode: Mode, title: string, start: string | undefined): Promise<string | undefined> {
  const roots = services.sync.roots;
  if (roots.length === 0) return undefined;
  let dir: string | null = start && roots.some((r) => isUnder(start, r)) ? start : roots.length === 1 ? roots[0]! : null;
  for (;;) {
    const items: Item[] = [];
    if (dir === null) {
      for (const r of roots) items.push({ label: basename(r) || r, description: r, icon: 'root-folder', data: { kind: 'dir', path: r } });
    } else {
      let entries: DirEntry[] = [];
      try {
        entries = (await window.scrub.fs.readDir(dir)) as DirEntry[];
      } catch (e) {
        services.notifications.error(`Cannot list ${dir}: ${(e as { message?: string }).message ?? String(e)}`);
        return undefined;
      }
      if (mode === 'folder') items.push({ label: '$(check) Select this folder', description: dir, icon: 'check', data: { kind: 'here', path: dir } });
      if (mode === 'save') items.push({ label: 'Save here under a new name...', description: dir, icon: 'new-file', data: { kind: 'new', path: dir } });
      if (!roots.some((r) => sameRoot(r, dir!)) || roots.length > 1) items.push({ label: '..', description: 'Up one folder', icon: 'arrow-up', data: { kind: 'up', path: dir } });
      const sorted = [...entries].sort((a, b) => Number(b.isDirectory) - Number(a.isDirectory) || a.name.localeCompare(b.name));
      for (const e of sorted) {
        if (e.isDirectory) items.push({ label: e.name, icon: 'folder', data: { kind: 'dir', path: e.path } });
        else if (mode !== 'folder') items.push({ label: e.name, icon: 'file', data: { kind: 'file', path: e.path } });
      }
    }
    const pick = await services.quickInput.pick<Item>({
      placeholder: `${title}${dir ? ` - ${dir}` : ''}`,
      items,
      emptyText: 'This folder is empty.',
    });
    if (!pick) return undefined;
    const d = pick.data;
    if (d.kind === 'here' || d.kind === 'file') return d.path;
    if (d.kind === 'dir') { dir = d.path; continue; }
    if (d.kind === 'up') {
      const parent = dirname(d.path);
      dir = roots.some((r) => sameRoot(r, d.path)) ? null : parent && roots.some((r) => isUnder(parent, r)) ? parent : null;
      continue;
    }
    if (d.kind === 'new') {
      const name = await services.quickInput.input({ prompt: `File name in ${d.path}`, value: start ? basename(start) : '', validate: (v) => (v.trim() && !/[\\/]/.test(v) ? null : 'Enter a file name without folders.') });
      if (name) return join(d.path, name.trim());
    }
  }
}

export async function pickFolder(title = 'Open Folder', start?: string): Promise<string | undefined> {
  if (services.sync.remote) return browseHost('folder', title, start);
  const r = await window.scrub.dialog.open({ title, properties: ['openDirectory'], defaultPath: start ?? services.workspace.root ?? window.scrub.app.paths.documents });
  return r?.[0];
}

export async function pickFile(title = 'Open File', opts: { start?: string; filters?: ScrubDialogFilter[] } = {}): Promise<string | undefined> {
  if (services.sync.remote) return browseHost('file', title, opts.start ?? services.workspace.root ?? undefined);
  const r = await window.scrub.dialog.open({
    title, properties: ['openFile'], defaultPath: opts.start ?? services.workspace.root ?? window.scrub.app.paths.documents,
    ...(opts.filters ? { filters: opts.filters } : {}),
  });
  return r?.[0];
}

export async function pickFiles(title = 'Open File'): Promise<string[]> {
  if (services.sync.remote) {
    const one = await browseHost('file', title, services.workspace.root ?? undefined);
    return one ? [one] : [];
  }
  return (await window.scrub.dialog.open({ title, properties: ['openFile', 'multiSelections'], defaultPath: services.workspace.root ?? window.scrub.app.paths.documents })) ?? [];
}

/** A path to write to: the native "save as" dialog, or the host's folders plus a file name. */
export async function pickSavePath(title: string, defaultPath: string, filters?: ScrubDialogFilter[]): Promise<string | undefined> {
  if (services.sync.remote) return browseHost('save', title, dirname(defaultPath) || undefined);
  const r = await window.scrub.dialog.save({ title, defaultPath, ...(filters ? { filters } : {}) });
  return r ?? undefined;
}
