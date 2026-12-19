// The open folder: recent list, file watching, config reload and a cached file list for quick open.
// Also exports walkFiles(), the folder crawler shared with find-in-files.

import { bus, services } from '../api.ts';
import { Emitter, type Disposable } from '../lib/disposable.ts';
import { compileGlobs, type Matcher } from '../lib/glob.ts';
import { basename, dirname, join, pathKey, relative } from '../lib/paths.ts';

export const DEFAULT_EXCLUDES = [
  '**/node_modules', '**/.git', '**/target', '**/dist', '**/__pycache__', '**/.scrub-cache', '**/*.scrubnb.out',
  '**/.DS_Store', '**/Thumbs.db', '**/.venv', '**/.idea',
];

export const BINARY_EXTENSIONS = new Set([
  '.png', '.jpg', '.jpeg', '.gif', '.bmp', '.ico', '.webp', '.pdf', '.zip', '.gz', '.7z', '.tar', '.exe', '.dll', '.obj',
  '.lib', '.pdb', '.so', '.dylib', '.parquet', '.scol', '.bin', '.dat', '.woff', '.woff2', '.ttf', '.otf', '.mp3',
  '.mp4', '.mov', '.wasm', '.pyc', '.o', '.a', '.xlsx', '.docx',
]);

export interface WalkedFile {
  path: string;
  rel: string;
  size: number;
}

export interface WalkOptions {
  exclude?: Matcher;
  include?: Matcher | null;
  isCancelled?: () => boolean;
  maxFiles?: number;
  /** Return false to stop. */
  onBatch(files: WalkedFile[]): boolean | void;
}

/** Breadth-first crawl with bounded parallelism. Reports files in batches as they are found. */
export async function walkFiles(root: string, opts: WalkOptions): Promise<{ truncated: boolean }> {
  const exclude = opts.exclude ?? compileGlobs(DEFAULT_EXCLUDES);
  const maxFiles = opts.maxFiles ?? Infinity;
  const queue: string[] = [root];
  let found = 0;
  let stopped = false;
  let inFlight = 0;
  const worker = async (): Promise<void> => {
    for (;;) {
      if (stopped) return;
      const dir = queue.shift();
      if (dir === undefined) {
        if (inFlight === 0) return;
        await new Promise((r) => setTimeout(r, 2)); // another worker may still discover folders
        continue;
      }
      if (opts.isCancelled?.()) { stopped = true; return; }
      inFlight++;
      try {
        let entries: ScrubFsEntry[];
        try {
          entries = await window.scrub.fs.readDir(dir);
        } catch {
          continue; // unreadable folder: skip
        }
        const batch: WalkedFile[] = [];
        for (const e of entries) {
          const rel = relative(root, e.path);
          if (rel === null || exclude(rel)) continue;
          if (e.isDirectory) queue.push(e.path);
          else if (e.isFile && (!opts.include || opts.include(rel))) batch.push({ path: e.path, rel, size: e.size });
        }
        if (batch.length) {
          found += batch.length;
          if (opts.onBatch(batch) === false || found >= maxFiles) stopped = true;
        }
      } finally {
        inFlight--;
      }
    }
  };
  await Promise.all(Array.from({ length: 6 }, worker));
  return { truncated: found >= maxFiles };
}

interface Recent {
  path: string;
  kind: 'folder' | 'file';
}

const MAX_RECENT = 12;
const MAX_QUICK_FILES = 50_000;

export class WorkspaceService {
  root: string | null = null;
  readonly onDidChangeRoot = new Emitter<string | null>();
  /** A file or folder inside the workspace changed on disk (debounced by the main process). */
  readonly onDidChangeFiles = new Emitter<string>();

  private unwatch: (() => void) | null = null;
  private fileCache: string[] | null = null;
  private fileSet = new Set<string>();
  private building: Promise<string[]> | null = null;
  private stale = true;

  name(): string {
    return this.root ? basename(this.root) : '';
  }

  recent(): Recent[] {
    return services.storage.get<Recent[]>('recent', []);
  }

  addRecent(path: string, kind: 'folder' | 'file'): void {
    const list = this.recent().filter((r) => pathKey(r.path) !== pathKey(path));
    list.unshift({ path, kind });
    services.storage.set('recent', list.slice(0, MAX_RECENT));
  }

  removeRecent(path: string): void {
    services.storage.set('recent', this.recent().filter((r) => pathKey(r.path) !== pathKey(path)));
  }

  clearRecent(): void {
    services.storage.set('recent', []);
  }

  async open(path: string): Promise<boolean> {
    try {
      const st = await window.scrub.fs.stat(path);
      if (!st.isDirectory) {
        services.notifications.error(`Cannot open folder: ${path} is not a folder.`);
        return false;
      }
    } catch (e) {
      services.notifications.error(`Cannot open folder ${path}: ${(e as { message?: string }).message ?? String(e)}`);
      this.removeRecent(path);
      return false;
    }
    this.setRoot(path);
    this.addRecent(path, 'folder');
    services.storage.set('lastFolder', path);
    try { await services.config.load(path); } catch { /* reported by the rpc layer */ }
    return true;
  }

  async close(): Promise<void> {
    this.setRoot(null);
    services.storage.remove('lastFolder');
    try { await services.config.load(null); } catch { /* reported */ }
  }

  private setRoot(root: string | null): void {
    this.unwatch?.();
    this.unwatch = null;
    this.root = root;
    this.fileCache = null;
    this.fileSet.clear();
    this.stale = true;
    this.building = null;
    services.contextKeys.set('hasFolder', root !== null);
    if (root) {
      this.unwatch = window.scrub.fs.watch([root], (p) => this.onChanged(p));
    }
    this.onDidChangeRoot.fire(root);
    bus.emit('workspace.changed', { root });
  }

  private onChanged(p: string): void {
    if (this.fileCache && !this.stale) {
      const rel = this.root ? relative(this.root, p) : null;
      if (rel !== null) {
        if (!this.fileSet.has(rel)) this.stale = true;
        else void window.scrub.fs.stat(p).catch(() => { this.stale = true; });
      }
    }
    this.onDidChangeFiles.fire(p);
  }

  /** Relative ('/'-separated) paths of all files for quick open (excludes node_modules, .git, target ...). */
  async listFiles(): Promise<string[]> {
    const root = this.root;
    if (!root) return [];
    if (this.fileCache && !this.stale) return this.fileCache;
    if (this.building) return this.building;
    const build = (async () => {
      const out: string[] = [];
      await walkFiles(root, {
        maxFiles: MAX_QUICK_FILES,
        isCancelled: () => this.root !== root,
        onBatch: (files) => { for (const f of files) out.push(f.rel); },
      });
      if (this.root === root) {
        this.fileCache = out;
        this.fileSet = new Set(out);
        this.stale = false;
      }
      return out;
    })();
    this.building = build;
    try { return await build; } finally { if (this.building === build) this.building = null; }
  }

  resolve(rel: string): string {
    return this.root ? join(this.root, ...rel.split('/')) : rel;
  }

  /** Folder containing `path`, for relative-path displays. */
  parentOf(path: string): string {
    return dirname(path);
  }

  onChangeFilesDisposable(fn: (p: string) => void): Disposable {
    return this.onDidChangeFiles.event(fn);
  }
}
