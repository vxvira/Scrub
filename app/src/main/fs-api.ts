// File system handlers behind `window.scrub.fs`. Every path must be absolute. Errors carry the Node error code.

import fs from 'node:fs';
import fsp from 'node:fs/promises';
import path from 'node:path';
import { isAbsolutePathLike } from '../shared/ipc.ts';

export class FsError extends Error {
  code: string;
  constructor(code: string, message: string) {
    super(message);
    this.name = 'FsError';
    this.code = code;
  }
}

const DEFAULT_TEXT_MAX = 64 * 1024 * 1024;

export function assertAbsolute(p: unknown, what = 'path'): string {
  if (!isAbsolutePathLike(p)) throw new FsError('E_PATH', `Expected an absolute ${what}, got ${JSON.stringify(typeof p === 'string' ? p.slice(0, 200) : p)}`);
  return path.normalize(p);
}

function wrap(e: unknown): never {
  if (e instanceof FsError) throw e;
  const err = e as NodeJS.ErrnoException;
  throw new FsError(typeof err.code === 'string' ? err.code : 'E_IO', err.message ?? String(e));
}

export interface ReadOpts { maxBytes?: number; limit?: number; offset?: number }

async function readFile(p: string, encoding: 'utf8' | null | undefined, opts: ReadOpts | undefined): Promise<string | Uint8Array> {
  const file = assertAbsolute(p);
  try {
    const maxBytes = opts?.maxBytes ?? (encoding === 'utf8' ? DEFAULT_TEXT_MAX : Infinity);
    const limit = opts?.limit;
    if (limit !== undefined || Number.isFinite(maxBytes)) {
      const st = await fsp.stat(file);
      if (!st.isFile()) throw new FsError('EISDIR', `Not a file: ${file}`);
      if (limit === undefined && st.size > maxBytes) {
        throw new FsError('E_TOOBIG', `File is too large to open (${(st.size / 1048576).toFixed(1)} MB, limit ${(maxBytes / 1048576).toFixed(0)} MB): ${file}`);
      }
      if (limit !== undefined) {
        const fh = await fsp.open(file, 'r');
        try {
          const offset = Math.max(0, opts?.offset ?? 0);
          const len = Math.max(0, Math.min(limit, st.size - offset));
          const buf = Buffer.alloc(len);
          const { bytesRead } = len > 0 ? await fh.read(buf, 0, len, offset) : { bytesRead: 0 };
          const slice = buf.subarray(0, bytesRead);
          return encoding === 'utf8' ? slice.toString('utf8') : new Uint8Array(slice);
        } finally {
          await fh.close();
        }
      }
    }
    const buf = await fsp.readFile(file);
    return encoding === 'utf8' ? buf.toString('utf8') : new Uint8Array(buf.buffer, buf.byteOffset, buf.byteLength);
  } catch (e) {
    return wrap(e);
  }
}

async function writeFile(p: string, data: string | Uint8Array): Promise<void> {
  const file = assertAbsolute(p);
  if (typeof data !== 'string' && !(data instanceof Uint8Array)) throw new FsError('E_ARG', 'writeFile data must be a string or Uint8Array');
  try {
    await fsp.writeFile(file, data);
  } catch (e) {
    wrap(e);
  }
}

async function readDir(p: string) {
  const dir = assertAbsolute(p);
  try {
    const names = await fsp.readdir(dir, { withFileTypes: true });
    const out = await Promise.all(names.map(async (d) => {
      const full = path.join(dir, d.name);
      let isDirectory = d.isDirectory();
      let isFile = d.isFile();
      const isSymlink = d.isSymbolicLink();
      let size = 0;
      let mtimeMs = 0;
      try {
        const st = await fsp.stat(full); // follows symlinks
        isDirectory = st.isDirectory();
        isFile = st.isFile();
        size = st.size;
        mtimeMs = st.mtimeMs;
      } catch { /* broken symlink or permission error: keep the Dirent info */ }
      return { name: d.name, path: full, isDirectory, isFile, isSymlink, size, mtimeMs };
    }));
    return out;
  } catch (e) {
    return wrap(e);
  }
}

async function stat(p: string) {
  const file = assertAbsolute(p);
  try {
    const l = await fsp.lstat(file);
    const st = l.isSymbolicLink() ? await fsp.stat(file).catch(() => l) : l;
    return { size: st.size, mtimeMs: st.mtimeMs, isDirectory: st.isDirectory(), isFile: st.isFile(), isSymlink: l.isSymbolicLink() };
  } catch (e) {
    return wrap(e);
  }
}

async function mkdir(p: string, opts?: { recursive?: boolean }): Promise<void> {
  try {
    await fsp.mkdir(assertAbsolute(p), { recursive: opts?.recursive ?? false });
  } catch (e) {
    wrap(e);
  }
}

async function rename(from: string, to: string): Promise<void> {
  const a = assertAbsolute(from, 'source path');
  const b = assertAbsolute(to, 'target path');
  try {
    if (a !== b && fs.existsSync(b) && a.toLowerCase() !== b.toLowerCase()) throw new FsError('EEXIST', `Already exists: ${b}`);
    await fsp.rename(a, b);
  } catch (e) {
    wrap(e);
  }
}

async function copy(from: string, to: string): Promise<void> {
  const a = assertAbsolute(from, 'source path');
  const b = assertAbsolute(to, 'target path');
  try {
    if (fs.existsSync(b)) throw new FsError('EEXIST', `Already exists: ${b}`);
    await fsp.cp(a, b, { recursive: true, errorOnExist: true, force: false });
  } catch (e) {
    wrap(e);
  }
}

export type TrashFn = (p: string) => Promise<void>;

async function remove(p: string, opts: { recursive?: boolean; trash?: boolean } | undefined, trash: TrashFn): Promise<void> {
  const target = assertAbsolute(p);
  if (path.parse(target).root === target) throw new FsError('E_PATH', 'Refusing to delete a drive root');
  try {
    if (opts?.trash !== false) {
      await trash(target);
      return;
    }
    await fsp.rm(target, { recursive: opts?.recursive ?? false, force: false });
  } catch (e) {
    wrap(e);
  }
}

// -------------------------------------------------------------------------------------------------
// Watching: fs.watch (recursive for folders), debounced per path. Reference counted per root.

const IGNORED = /(^|[\\/])(node_modules|\.git|target|dist|__pycache__|\.scrub-cache)([\\/]|$)/;

interface Root {
  watcher: fs.FSWatcher;
  refs: number;
  isDir: boolean;
}

export class FsWatchHub {
  private roots = new Map<string, Root>();
  private subs = new Map<number, string[]>();
  private timers = new Map<string, NodeJS.Timeout>();
  private nextId = 1;
  private readonly onChange: (changedPath: string) => void;
  private readonly debounceMs: number;

  constructor(onChange: (changedPath: string) => void, debounceMs = 120) {
    this.onChange = onChange;
    this.debounceMs = debounceMs;
  }

  watch(paths: string[]): number {
    const id = this.nextId++;
    const roots: string[] = [];
    for (const raw of paths) {
      const root = assertAbsolute(raw);
      roots.push(root);
      const existing = this.roots.get(root);
      if (existing) { existing.refs++; continue; }
      let isDir = false;
      try { isDir = fs.statSync(root).isDirectory(); } catch { /* may not exist yet; watch fails below */ }
      const handler = (_ev: string, filename: string | Buffer | null) => {
        const rel = filename ? filename.toString() : '';
        const abs = isDir && rel ? path.join(root, rel) : root;
        if (isDir && IGNORED.test(rel)) return;
        const prev = this.timers.get(abs);
        if (prev) clearTimeout(prev);
        this.timers.set(abs, setTimeout(() => { this.timers.delete(abs); this.onChange(abs); }, this.debounceMs));
      };
      try {
        let watcher: fs.FSWatcher;
        try { watcher = fs.watch(root, { recursive: isDir, persistent: false }, handler); }
        catch { watcher = fs.watch(root, { persistent: false }, handler); }
        watcher.on('error', () => { watcher.close(); this.roots.delete(root); });
        this.roots.set(root, { watcher, refs: 1, isDir });
      } catch (e) {
        throw new FsError((e as NodeJS.ErrnoException).code ?? 'E_WATCH', `Cannot watch ${root}: ${(e as Error).message}`);
      }
    }
    this.subs.set(id, roots);
    return id;
  }

  unwatch(id: number): void {
    const roots = this.subs.get(id);
    if (!roots) return;
    this.subs.delete(id);
    for (const r of roots) {
      const entry = this.roots.get(r);
      if (!entry) continue;
      if (--entry.refs <= 0) { entry.watcher.close(); this.roots.delete(r); }
    }
  }

  closeAll(): void {
    for (const t of this.timers.values()) clearTimeout(t);
    this.timers.clear();
    for (const r of this.roots.values()) r.watcher.close();
    this.roots.clear();
    this.subs.clear();
  }
}

// -------------------------------------------------------------------------------------------------

export interface FsApiDeps {
  trash: TrashFn;
  watchHub: FsWatchHub;
}

/** Dispatches one `scrub:fs` call. `args` come straight from the renderer: validate everything. */
export async function handleFs(op: string, args: unknown[], deps: FsApiDeps): Promise<unknown> {
  switch (op) {
    case 'readFile': return readFile(args[0] as string, (args[1] as 'utf8' | null | undefined) ?? null, args[2] as ReadOpts | undefined);
    case 'writeFile': return writeFile(args[0] as string, args[1] as string | Uint8Array);
    case 'readDir': return readDir(args[0] as string);
    case 'stat': return stat(args[0] as string);
    case 'mkdir': return mkdir(args[0] as string, args[1] as { recursive?: boolean } | undefined);
    case 'rename': return rename(args[0] as string, args[1] as string);
    case 'copy': return copy(args[0] as string, args[1] as string);
    case 'remove': return remove(args[0] as string, args[1] as { recursive?: boolean; trash?: boolean } | undefined, deps.trash);
    case 'watch': {
      if (!Array.isArray(args[0])) throw new FsError('E_ARG', 'watch expects an array of paths');
      return deps.watchHub.watch(args[0] as string[]);
    }
    case 'unwatch': deps.watchHub.unwatch(Number(args[0])); return undefined;
    default: throw new FsError('E_METHOD', `unknown fs operation: ${String(op)}`);
  }
}
