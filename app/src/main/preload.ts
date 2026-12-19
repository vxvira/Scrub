// Preload script (sandboxed, bundled to one CommonJS file): exposes window.scrub.
// Contract: docs/PROTOCOL.md "Preload API" and src/shared/scrub-api.d.ts.
// contextBridge drops custom properties on Error objects, so failures reject with a plain {code, message, hint?} object.

import { contextBridge, ipcRenderer, webUtils } from 'electron';
import { CH, type Envelope, type ErrInfo } from '../shared/ipc.ts';

async function call<T>(channel: string, ...args: unknown[]): Promise<T> {
  let env: Envelope<T>;
  try {
    env = (await ipcRenderer.invoke(channel, ...args)) as Envelope<T>;
  } catch (e) {
    const err: ErrInfo = { code: 'E_IPC', message: e instanceof Error ? e.message : String(e) };
    throw err;
  }
  if (env.ok) return env.value;
  throw env.error;
}

// ---- events -----------------------------------------------------------------------------------

type Listener = (params: any) => void;
const listeners = new Map<string, Set<Listener>>();

ipcRenderer.on(CH.event, (_e, msg: { event: string; params: unknown }) => {
  const set = listeners.get(msg.event);
  if (!set) return;
  for (const cb of [...set]) {
    try { cb(msg.params); } catch (err) { console.error(`[scrub] listener for ${msg.event} threw`, err); }
  }
});

function on(event: string, cb: Listener): () => void {
  if (typeof event !== 'string' || typeof cb !== 'function') throw new TypeError('on(event, cb) expects a string and a function');
  let set = listeners.get(event);
  if (!set) { set = new Set(); listeners.set(event, set); }
  set.add(cb);
  // Main only intercepts window close once the renderer can answer the request.
  if (event === 'window.close-requested') ipcRenderer.send(CH.closeHandler);
  return () => {
    const s = listeners.get(event);
    if (!s) return;
    s.delete(cb);
    if (s.size === 0) listeners.delete(event);
  };
}

function isUnder(p: string, root: string): boolean {
  if (p === root) return true;
  const r = root.endsWith('/') || root.endsWith('\\') ? root : root + (root.includes('\\') ? '\\' : '/');
  return p.startsWith(r);
}

// ---- startup info (sync once; everything else is async) -----------------------------------------

interface AppInfo {
  version: string;
  platform: ScrubPlatform;
  paths: ScrubAppPaths;
  launchPaths: string[];
  sync: ScrubSyncStatus | null;
}
const info = ipcRenderer.sendSync(CH.appInfo) as AppInfo;

const api: ScrubApi = {
  rpc: (method, params) => call(CH.rpc, method, params ?? {}),
  on,
  fs: {
    readFile: ((path: string, encoding?: 'utf8' | null, opts?: ScrubReadOptions) =>
      call(CH.fs, 'readFile', [path, encoding ?? null, opts])) as ScrubFs['readFile'],
    writeFile: (path, data) => call(CH.fs, 'writeFile', [path, data]),
    readDir: (path) => call(CH.fs, 'readDir', [path]),
    stat: (path) => call(CH.fs, 'stat', [path]),
    mkdir: (path, opts) => call(CH.fs, 'mkdir', [path, opts]),
    rename: (from, to) => call(CH.fs, 'rename', [from, to]),
    copy: (from, to) => call(CH.fs, 'copy', [from, to]),
    remove: (path, opts) => call(CH.fs, 'remove', [path, opts]),
    local: {
      readFile: ((path: string, encoding?: 'utf8' | null, opts?: ScrubReadOptions) =>
        call(CH.fs, 'local:readFile', [path, encoding ?? null, opts])) as ScrubFs['readFile'],
      writeFile: (path, data) => call(CH.fs, 'local:writeFile', [path, data]),
      readDir: (path) => call(CH.fs, 'local:readDir', [path]),
      stat: (path) => call(CH.fs, 'local:stat', [path]),
      mkdir: (path, opts) => call(CH.fs, 'local:mkdir', [path, opts]),
      rename: (from, to) => call(CH.fs, 'local:rename', [from, to]),
      copy: (from, to) => call(CH.fs, 'local:copy', [from, to]),
      remove: (path, opts) => call(CH.fs, 'local:remove', [path, opts]),
    },
    watch(paths, cb) {
      const roots = [...paths];
      const off = on('file.changed', (p) => {
        const changed = (p as { path?: string } | null)?.path;
        if (typeof changed === 'string' && roots.some((r) => isUnder(changed, r))) cb(changed);
      });
      const id = call<number>(CH.fs, 'watch', [roots]).catch((e: ErrInfo) => {
        console.error('[scrub] fs.watch failed', e);
        return -1;
      });
      return () => {
        off();
        void id.then((n) => { if (n >= 0) return call(CH.fs, 'unwatch', [n]); });
      };
    },
  },
  dialog: {
    open: (opts) => call(CH.dialogOpen, opts ?? {}),
    save: (opts) => call(CH.dialogSave, opts ?? {}),
  },
  shell: {
    showItemInFolder: (path) => call(CH.showItem, path),
    openExternal: (url) => call(CH.openExternal, url),
  },
  app: {
    version: info.version,
    platform: info.platform,
    paths: info.paths,
    launchPaths: info.launchPaths,
    sync: info.sync,
    pathForFile: (file) => webUtils.getPathForFile(file),
  },
  window: {
    minimize: () => call(CH.winControl, 'minimize'),
    maximize: () => call(CH.winControl, 'maximize'),
    close: () => call(CH.winControl, 'close'),
    isMaximized: () => call(CH.winControl, 'isMaximized'),
    action: (name) => call(CH.winAction, name),
  },
};

contextBridge.exposeInMainWorld('scrub', api);
