// File operations behind the explorer: create, rename, move, delete. Each one reports failures to the user and
// keeps open editors in step.

import { services } from '../api.ts';
import { basename, dirname, isUnder, join, pathKey, validFileName } from '../lib/paths.ts';

function msg(e: unknown): string {
  return (e as { message?: string }).message ?? String(e);
}

export async function exists(path: string): Promise<boolean> {
  try { await window.scrub.fs.stat(path); return true; } catch { return false; }
}

/** Validation text for a new name inside `parent`, or null when fine. */
export async function checkName(parent: string, name: string, current?: string): Promise<string | null> {
  const bad = validFileName(name);
  if (bad) return bad;
  if (current !== undefined && name === current) return null;
  if (await exists(join(parent, name))) return `A file or folder named "${name}" already exists here.`;
  return null;
}

export async function createFile(parent: string, name: string): Promise<string | null> {
  const path = join(parent, name);
  try {
    await window.scrub.fs.writeFile(path, '');
    return path;
  } catch (e) {
    services.notifications.error(`Could not create ${name}: ${msg(e)}`);
    return null;
  }
}

export async function createFolder(parent: string, name: string): Promise<string | null> {
  const path = join(parent, name);
  try {
    await window.scrub.fs.mkdir(path, { recursive: true });
    return path;
  } catch (e) {
    services.notifications.error(`Could not create folder ${name}: ${msg(e)}`);
    return null;
  }
}

function hasUnsavedUnder(path: string): string | null {
  for (const d of services.documents.all()) {
    if (d.dirty && (pathKey(d.path) === pathKey(path) || isUnder(d.path, path))) return basename(d.path);
  }
  return null;
}

export async function renamePath(from: string, to: string): Promise<boolean> {
  const dirty = hasUnsavedUnder(from);
  if (dirty) {
    services.notifications.warn(`Save or close ${dirty} before renaming or moving it.`);
    return false;
  }
  try {
    await window.scrub.fs.rename(from, to);
  } catch (e) {
    services.notifications.error(`Could not rename ${basename(from)}: ${msg(e)}`);
    return false;
  }
  await services.editors.pathRenamed(from, to);
  return true;
}

/** Moves `src` into folder `destDir`. */
export async function movePath(src: string, destDir: string): Promise<string | null> {
  if (pathKey(dirname(src)) === pathKey(destDir)) return null;
  if (pathKey(src) === pathKey(destDir) || isUnder(destDir, src)) {
    services.notifications.warn('A folder cannot be moved into itself.');
    return null;
  }
  const target = join(destDir, basename(src));
  if (await exists(target)) {
    services.notifications.warn(`"${basename(src)}" already exists in ${basename(destDir) || destDir}.`);
    return null;
  }
  return (await renamePath(src, target)) ? target : null;
}

export async function deletePath(path: string, isDir: boolean): Promise<boolean> {
  const ok = await services.dialogs.confirmDelete(basename(path), isDir, true);
  if (!ok) return false;
  try {
    await window.scrub.fs.remove(path, { recursive: true, trash: true });
  } catch (e) {
    services.notifications.error(`Could not delete ${basename(path)}: ${msg(e)}`, { hint: 'The file may be open in another program.' });
    return false;
  }
  await services.editors.pathDeleted(path);
  return true;
}
