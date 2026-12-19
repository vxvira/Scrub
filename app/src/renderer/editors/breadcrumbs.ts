// Breadcrumb trail above an editor: folders relative to the workspace, the file, then the symbol path.
// Clicking a folder segment lists its entries in a quick pick; picking a file opens it.

import { services } from '../api.ts';
import { clear, h, icon } from '../lib/dom.ts';
import { basename, dirname, isUnder, join, relative, sepOf, splitPath } from '../lib/paths.ts';
import type { QuickItem } from '../workbench/quickinput.ts';

interface Segment {
  label: string;
  /** Absolute folder this segment stands for (folders only). */
  folder?: string;
  isFile?: boolean;
}

export function breadcrumbSegments(path: string, root: string | null, symbols: string[]): Segment[] {
  const segs: Segment[] = [];
  if (root && isUnder(path, root)) {
    segs.push({ label: basename(root), folder: root });
    const rel = relative(root, path) ?? '';
    const parts = splitPath(rel);
    let cur = root;
    parts.forEach((p, i) => {
      cur = join(cur, p);
      if (i === parts.length - 1) segs.push({ label: p, isFile: true });
      else segs.push({ label: p, folder: cur });
    });
  } else {
    const parts = splitPath(path);
    let cur = '';
    const sep = sepOf(path);
    parts.forEach((p, i) => {
      cur = i === 0 ? (path.startsWith('/') ? `/${p}` : p) : `${cur}${sep}${p}`;
      if (i === parts.length - 1) segs.push({ label: p, isFile: true });
      else if (i > 0) segs.push({ label: p, folder: cur });
    });
  }
  for (const s of symbols) segs.push({ label: s });
  return segs;
}

export function renderBreadcrumbs(el: HTMLElement, path: string, symbols: string[]): void {
  clear(el);
  const segs = breadcrumbSegments(path, services.workspace.root, symbols);
  segs.forEach((s, i) => {
    if (i > 0) el.appendChild(icon('chevron-right', 'bc-sep'));
    const item = h(`button.bc-item${s.isFile ? '.bc-file' : ''}`, { tabindex: '-1', title: s.folder ?? path }, s.label);
    if (s.folder) item.addEventListener('click', () => void browseFolder(s.folder!, item));
    else if (s.isFile) item.addEventListener('click', () => void browseFolder(dirname(path), item, basename(path)));
    el.appendChild(item);
  });
}

async function browseFolder(folder: string, _anchor: HTMLElement, activeName?: string): Promise<void> {
  let entries: ScrubFsEntry[];
  try {
    entries = await window.scrub.fs.readDir(folder);
  } catch (e) {
    services.notifications.error(`Cannot list ${folder}: ${(e as { message?: string }).message ?? String(e)}`);
    return;
  }
  entries.sort((a, b) => Number(b.isDirectory) - Number(a.isDirectory) || a.name.localeCompare(b.name));
  const items: Array<QuickItem & { entry: ScrubFsEntry }> = entries.map((en) => ({
    label: en.name, icon: en.isDirectory ? 'folder' : 'file', entry: en,
  }));
  const picked = await services.quickInput.pick({
    placeholder: basename(folder) || folder,
    items,
    ...(activeName ? { activeLabel: activeName } : {}),
  });
  if (!picked) return;
  if (picked.entry.isDirectory) await browseFolder(picked.entry.path, _anchor);
  else await services.editors.openFile(picked.entry.path, { preview: false });
}
