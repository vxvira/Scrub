// Electron main process: single instance, secure frameless window, IPC to the renderer, sidecar lifecycle.

import { app, BrowserWindow, dialog, ipcMain, safeStorage, screen, session, shell, type IpcMainEvent, type IpcMainInvokeEvent, type OpenDialogOptions, type SaveDialogOptions } from 'electron';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { pathToFileURL } from 'node:url';
import { CH, fail, ok, isAbsolutePathLike, type Envelope, type SidecarStateEvent } from '../shared/ipc.ts';
import { FsWatchHub, handleFs } from './fs-api.ts';
import { installMenu } from './menu.ts';
import { missingSidecarMessage, repoRootOf, resolveSidecar } from './paths.ts';
import { HostStore, isLocalEngineEvent, parsePairLink, RemoteBackend, runsLocally, type SyncState } from './remote.ts';
import { Sidecar } from './sidecar.ts';

const IS_MAC = process.platform === 'darwin';
const APP_PATH = path.resolve(__dirname, '..', '..'); // <app>/dist/main -> <app>
const INDEX_FILE = path.join(APP_PATH, 'dist', 'renderer', 'index.html');
const INDEX_URL = pathToFileURL(INDEX_FILE).href;
const MOCK = process.argv.includes('--mock') || process.env.SCRUB_MOCK === '1';
const E2E = process.env.SCRUB_E2E === '1';

// --------------------------------------------------------------------------------------------------
// Single instance + command line

const gotLock = app.requestSingleInstanceLock();
if (!gotLock) {
  app.quit();
}

function launchPathsFrom(argv: string[], cwd: string): string[] {
  const rest = argv.slice(process.defaultApp ? 2 : 1);
  const out: string[] = [];
  for (const a of rest) {
    if (!a || a.startsWith('-')) continue;
    const abs = path.resolve(cwd, a);
    if (fs.existsSync(abs) && abs !== APP_PATH) out.push(abs);
  }
  return out;
}

const launchPaths = launchPathsFrom(process.argv, process.cwd());

// --------------------------------------------------------------------------------------------------
// Sidecar

const sidecar = new Sidecar({
  resolve() {
    const r = resolveSidecar({
      env: process.env,
      platform: process.platform,
      isPackaged: app.isPackaged,
      resourcesPath: process.resourcesPath,
      appPath: APP_PATH,
      execPath: process.execPath,
      mock: MOCK,
      exists: (p) => fs.existsSync(p),
    });
    return r.launch ? { launch: r.launch } : { launch: null, error: missingSidecarMessage(r.tried) };
  },
});

function broadcast(event: string, params: unknown): void {
  for (const w of BrowserWindow.getAllWindows()) sendTo(w, event, params);
}

function sendTo(w: BrowserWindow, event: string, params: unknown): void {
  if (w.isDestroyed() || w.webContents.isDestroyed()) return;
  w.webContents.send(CH.event, { event, params });
}

// While a host is in charge, the local engine's run, terminal and file events are not for this window.
sidecar.on('event', (event: string, params: unknown) => {
  if (backend.active && isLocalEngineEvent(event)) return;
  broadcast(event, params);
});
sidecar.on('state', (ev: SidecarStateEvent) => broadcast('sidecar.state', ev));
sidecar.on('stderr', (line: string) => broadcast('sidecar.stderr', { text: line }));

const watchHub = new FsWatchHub((changed) => broadcast('file.changed', { path: changed }));

// --------------------------------------------------------------------------------------------------
// Remote host (device sync): when connected, engine calls and file operations go to the host (docs/SYNC.md)

const backend = new RemoteBackend(
  new HostStore(path.join(app.getPath('userData'), 'sync-hosts.json'), {
    encrypt: (plain) => (safeStorage.isEncryptionAvailable() ? safeStorage.encryptString(plain).toString('base64') : null),
    decrypt: (blob) => {
      try { return safeStorage.decryptString(Buffer.from(blob, 'base64')); } catch { return null; }
    },
  }),
  () => os.hostname() || 'device',
);

interface SyncStatus {
  mode: 'local' | 'remote';
  state: SyncState['state'];
  hostId?: string;
  name?: string;
  role?: string;
  roots?: string[];
  platform?: string;
  attempt?: number;
  message?: string;
}

function syncStatus(): SyncStatus {
  const s = backend.state;
  if (s.state === 'local') return { mode: 'local', state: 'local' };
  if (s.state === 'connecting') return { mode: 'local', state: 'connecting', hostId: s.hostId, name: s.name };
  const base: SyncStatus = {
    mode: 'remote', state: s.state, hostId: s.hostId, name: s.name, role: s.role, roots: backend.roots,
    ...(typeof s.info.platform === 'string' ? { platform: s.info.platform } : {}),
  };
  return s.state === 'reconnecting' ? { ...base, attempt: s.attempt, message: s.message } : base;
}

backend.on('event', (event: string, params: unknown) => broadcast(event, params));
// Going between local and remote swaps the whole world under the window (files, terminals, runs): reload it, the
// renderer boots into the right mode from `app.sync`. Reconnecting after a dropped link does not reload.
let lastMode: 'local' | 'remote' = 'local';
let starting = true; // no window to reload yet while the app reconnects to the last host
backend.on('state', () => {
  const st = syncStatus();
  broadcast('sync.state', st);
  if (st.mode !== lastMode && st.state !== 'connecting') {
    lastMode = st.mode;
    if (!starting) reloadWindows();
  }
});
backend.on('revoked', (message: string) => broadcast('sync.revoked', { message }));

function reloadWindows(): void {
  watchHub.closeAll();
  setTimeout(() => {
    for (const w of BrowserWindow.getAllWindows()) if (!w.isDestroyed()) w.webContents.reload();
  }, 60);
}

const MAX_WAIT_AUTOCONNECT_MS = 3000;

/** Reconnects to the host of the last session before the window opens (bounded, so a missing host does not stall start). */
async function autoConnect(): Promise<void> {
  const id = backend.store.auto;
  if (!id || E2E) return;
  let timer: NodeJS.Timeout | undefined;
  try {
    await Promise.race([
      backend.connectSaved(id),
      new Promise<void>((_, rej) => { timer = setTimeout(() => rej(new Error('timed out')), MAX_WAIT_AUTOCONNECT_MS); }),
    ]);
  } catch (e) {
    console.error('[scrub] could not reconnect to the last host:', (e as Error).message);
    pendingSyncNotice = `Could not reach the host from last time (${(e as Error).message}). Working on this device.`;
  } finally {
    if (timer) clearTimeout(timer);
  }
}

let pendingSyncNotice: string | null = null;

// --------------------------------------------------------------------------------------------------
// Window state

interface WinState { x?: number; y?: number; width: number; height: number; maximized: boolean }

function stateFile(): string {
  return path.join(app.getPath('userData'), 'window-state.json');
}

function loadWinState(): WinState {
  const fallback: WinState = { width: 1360, height: 860, maximized: false };
  if (E2E) return { width: 1280, height: 800, maximized: false };
  try {
    const s = JSON.parse(fs.readFileSync(stateFile(), 'utf8')) as Partial<WinState>;
    if (typeof s.width !== 'number' || typeof s.height !== 'number') return fallback;
    const st: WinState = { width: Math.max(720, s.width), height: Math.max(480, s.height), maximized: !!s.maximized };
    if (typeof s.x === 'number' && typeof s.y === 'number') {
      const visible = screen.getAllDisplays().some((d) => {
        const b = d.workArea;
        return s.x! < b.x + b.width - 80 && s.x! + st.width > b.x + 80 && s.y! >= b.y - 8 && s.y! < b.y + b.height - 80;
      });
      if (visible) { st.x = s.x; st.y = s.y; }
    }
    return st;
  } catch {
    return fallback;
  }
}

function saveWinState(win: BrowserWindow): void {
  if (E2E || win.isDestroyed()) return;
  const b = win.isMaximized() || win.isFullScreen() ? win.getNormalBounds() : win.getBounds();
  const st: WinState = { x: b.x, y: b.y, width: b.width, height: b.height, maximized: win.isMaximized() };
  try { fs.writeFileSync(stateFile(), JSON.stringify(st)); } catch { /* best effort */ }
}

// --------------------------------------------------------------------------------------------------
// Windows

const forceClose = new Set<number>();
const closeHandlers = new Set<number>();
let mainWindow: BrowserWindow | null = null;

function createWindow(): BrowserWindow {
  const st = loadWinState();
  const win = new BrowserWindow({
    ...(st.x !== undefined && st.y !== undefined ? { x: st.x, y: st.y } : {}),
    width: st.width,
    height: st.height,
    minWidth: 720,
    minHeight: 480,
    show: false,
    title: 'Scrub',
    backgroundColor: '#1e1e1e',
    frame: IS_MAC,
    ...(IS_MAC ? { titleBarStyle: 'hiddenInset' as const, trafficLightPosition: { x: 12, y: 9 } } : {}),
    webPreferences: {
      preload: path.join(__dirname, 'preload.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true,
      webSecurity: true,
      spellcheck: false,
      webviewTag: false,
      backgroundThrottling: false,
    },
  });
  mainWindow = win;
  if (st.maximized) win.maximize();

  const wc = win.webContents;
  wc.setWindowOpenHandler(({ url }) => {
    if (/^https?:\/\//i.test(url)) void shell.openExternal(url);
    return { action: 'deny' };
  });
  wc.on('will-navigate', (e, url) => {
    if (url.split(/[?#]/)[0] !== INDEX_URL) e.preventDefault();
  });
  wc.on('will-attach-webview', (e) => e.preventDefault());
  wc.on('did-start-navigation', (_e, _url, _inPlace, isMainFrame) => {
    if (isMainFrame) closeHandlers.delete(win.id);
  });

  win.once('ready-to-show', () => win.show());
  const sendMax = () => sendTo(win, 'window.maximized', { maximized: win.isMaximized(), fullscreen: win.isFullScreen() });
  win.on('maximize', sendMax);
  win.on('unmaximize', sendMax);
  win.on('enter-full-screen', sendMax);
  win.on('leave-full-screen', sendMax);
  win.on('close', (e) => {
    saveWinState(win);
    if (forceClose.has(win.id) || wc.isCrashed() || !closeHandlers.has(win.id)) return;
    e.preventDefault();
    sendTo(win, 'window.close-requested', {});
  });
  win.on('closed', () => {
    forceClose.delete(win.id);
    closeHandlers.delete(win.id);
    if (mainWindow === win) mainWindow = null;
  });

  void win.loadFile(INDEX_FILE);
  if (process.env.SCRUB_DEVTOOLS === '1') wc.openDevTools({ mode: 'detach' });
  return win;
}

// --------------------------------------------------------------------------------------------------
// IPC

function trusted(e: IpcMainEvent | IpcMainInvokeEvent): boolean {
  const url = e.senderFrame?.url ?? '';
  return url.split(/[?#]/)[0] === INDEX_URL;
}

function windowOf(e: IpcMainEvent | IpcMainInvokeEvent): BrowserWindow | null {
  return BrowserWindow.fromWebContents(e.sender);
}

function handle<T>(channel: string, fn: (e: IpcMainInvokeEvent, ...args: any[]) => Promise<T> | T): void {
  ipcMain.handle(channel, async (e, ...args): Promise<Envelope<T>> => {
    if (!trusted(e)) return fail({ code: 'E_UNTRUSTED', message: 'IPC call from an untrusted frame was rejected' });
    try {
      return ok(await fn(e, ...args));
    } catch (err) {
      return fail(err);
    }
  });
}

async function syncRpc(method: string, p: Record<string, unknown>): Promise<unknown> {
  const bad = (m: string) => Object.assign(new Error(m), { code: 'E_PARAMS' });
  switch (method) {
    case 'sync.status':
      return { ...syncStatus(), hosts: backend.store.list(), deviceName: os.hostname() || 'device', notice: pendingSyncNotice };
    case 'sync.pair': {
      if (typeof p.link !== 'string') throw bad('sync.pair needs the pairing link');
      const h = await backend.connectNew(parsePairLink(p.link));
      return { host: h };
    }
    case 'sync.connect': {
      if (typeof p.id !== 'string') throw bad('sync.connect needs a host id');
      return { host: await backend.connectSaved(p.id) };
    }
    case 'sync.disconnect':
      backend.disconnect(p.forget === true);
      return {};
    case 'sync.forget':
      if (typeof p.id !== 'string') throw bad('sync.forget needs a host id');
      {
        const st = backend.state;
        if (st.state !== 'local' && st.hostId === p.id) backend.disconnect(true);
        else backend.store.forget(p.id);
      }
      return {};
    case 'sync.debugDrop':
      if (!E2E) throw Object.assign(new Error('only available in end-to-end test runs'), { code: 'E_METHOD' });
      backend.dropLinkForTest();
      return {};
    case 'sync.dismissNotice':
      pendingSyncNotice = null;
      return {};
    default:
      throw Object.assign(new Error(`unknown method ${method}`), { code: 'E_METHOD' });
  }
}

function registerIpc(): void {
  handle(CH.rpc, async (_e, method: unknown, params: unknown) => {
    if (typeof method !== 'string' || !method) throw Object.assign(new Error('rpc: method must be a non-empty string'), { code: 'E_PARAMS' });
    if (method === 'sidecar.status') return sidecar.stateEvent();
    if (method === 'sidecar.restart') { await sidecar.restart(); return {}; }
    if (method === 'sidecar.stderr') return { text: sidecar.recentStderr() };
    if (method.startsWith('sync.')) return syncRpc(method, (params ?? {}) as Record<string, unknown>);
    if (backend.active && !runsLocally(method)) return backend.request(method, params);
    return sidecar.request(method, params);
  });

  handle(CH.fs, (_e, op: string, args: unknown[]) => {
    const a = Array.isArray(args) ? args : [];
    // `local:` operations always touch this device (saving an exported chart or CSV next to the user, not on the host)
    if (typeof op === 'string' && op.startsWith('local:')) return handleFs(op.slice(6), a, { trash: (p) => shell.trashItem(p), watchHub });
    if (backend.active) return backend.fs(String(op), a);
    return handleFs(String(op), a, { trash: (p) => shell.trashItem(p), watchHub });
  });

  handle(CH.dialogOpen, async (e, opts: Record<string, unknown>) => {
    const win = windowOf(e);
    const allowed = ['openFile', 'openDirectory', 'multiSelections', 'createDirectory'] as const;
    const asked = Array.isArray(opts.properties) ? (opts.properties as unknown[]) : [];
    const props = allowed.filter((a) => asked.includes(a));
    if (!props.includes('openFile') && !props.includes('openDirectory')) props.push('openFile');
    const o: OpenDialogOptions = {
      title: typeof opts.title === 'string' ? opts.title : undefined,
      defaultPath: typeof opts.defaultPath === 'string' && isAbsolutePathLike(opts.defaultPath) ? opts.defaultPath : undefined,
      filters: Array.isArray(opts.filters) ? (opts.filters as OpenDialogOptions['filters']) : undefined,
      properties: props,
    };
    const r = win ? await dialog.showOpenDialog(win, o) : await dialog.showOpenDialog(o);
    return r.canceled ? null : r.filePaths;
  });

  handle(CH.dialogSave, async (e, opts: Record<string, unknown>) => {
    const win = windowOf(e);
    const o: SaveDialogOptions = {
      title: typeof opts.title === 'string' ? opts.title : undefined,
      defaultPath: typeof opts.defaultPath === 'string' && isAbsolutePathLike(opts.defaultPath) ? opts.defaultPath : undefined,
      filters: Array.isArray(opts.filters) ? (opts.filters as SaveDialogOptions['filters']) : undefined,
    };
    const r = win ? await dialog.showSaveDialog(win, o) : await dialog.showSaveDialog(o);
    return r.canceled || !r.filePath ? null : r.filePath;
  });

  handle(CH.showItem, (_e, p: unknown) => {
    if (!isAbsolutePathLike(p)) throw Object.assign(new Error('showItemInFolder needs an absolute path'), { code: 'E_PATH' });
    shell.showItemInFolder(p);
  });

  handle(CH.openExternal, async (_e, url: unknown) => {
    if (typeof url !== 'string' || !/^(https?:|mailto:)/i.test(url)) {
      throw Object.assign(new Error('openExternal only accepts http, https and mailto URLs'), { code: 'E_URL' });
    }
    await shell.openExternal(url);
  });

  handle(CH.winControl, (e, what: string) => {
    const win = windowOf(e);
    if (!win) return false;
    switch (what) {
      case 'minimize': win.minimize(); return undefined;
      case 'maximize': if (win.isMaximized()) win.unmaximize(); else win.maximize(); return undefined;
      case 'close': win.close(); return undefined;
      case 'isMaximized': return win.isMaximized();
      default: throw Object.assign(new Error(`unknown window control ${String(what)}`), { code: 'E_ARG' });
    }
  });

  handle(CH.winAction, (e, name: string) => {
    const win = windowOf(e);
    if (!win) return;
    const wc = win.webContents;
    switch (name) {
      case 'reload': wc.reload(); break;
      case 'toggleDevTools': wc.toggleDevTools(); break;
      case 'toggleFullScreen': win.setFullScreen(!win.isFullScreen()); break;
      case 'zoomIn': wc.setZoomLevel(Math.min(5, wc.getZoomLevel() + 0.5)); break;
      case 'zoomOut': wc.setZoomLevel(Math.max(-3, wc.getZoomLevel() - 0.5)); break;
      case 'zoomReset': wc.setZoomLevel(0); break;
      case 'quit': app.quit(); break;
      case 'forceClose': forceClose.add(win.id); win.close(); break;
      default: throw Object.assign(new Error(`unknown window action ${String(name)}`), { code: 'E_ARG' });
    }
  });

  ipcMain.on(CH.appInfo, (e) => {
    if (!trusted(e)) { e.returnValue = null; return; }
    const home = app.getPath('home');
    e.returnValue = {
      version: app.getVersion(),
      platform: process.platform,
      paths: {
        home,
        appData: app.getPath('appData'),
        userData: app.getPath('userData'),
        documents: app.getPath('documents'),
        desktop: app.getPath('desktop'),
        temp: app.getPath('temp'),
        appRoot: app.isPackaged ? process.resourcesPath : repoRootOf(APP_PATH),
      },
      launchPaths,
      sync: backend.active ? syncStatus() : null,
    };
  });

  ipcMain.on(CH.closeHandler, (e) => {
    if (!trusted(e)) return;
    const win = windowOf(e);
    if (win) closeHandlers.add(win.id);
  });
}

// --------------------------------------------------------------------------------------------------
// Security: permissions and global navigation guards

function hardenSession(): void {
  const ses = session.defaultSession;
  const allowed = new Set(['clipboard-read', 'clipboard-sanitized-write']);
  ses.setPermissionRequestHandler((_wc, permission, cb) => cb(allowed.has(permission)));
  ses.setPermissionCheckHandler((_wc, permission) => allowed.has(permission));
}

app.on('web-contents-created', (_e, contents) => {
  contents.on('will-attach-webview', (ev) => ev.preventDefault());
});

// --------------------------------------------------------------------------------------------------
// Lifecycle

let quitting = false;

app.on('second-instance', (_e, argv, cwd) => {
  const w = mainWindow;
  if (!w) return;
  if (w.isMinimized()) w.restore();
  w.focus();
  const paths = launchPathsFrom(argv, cwd);
  if (paths.length) sendTo(w, 'app.open-paths', { paths });
});

app.on('before-quit', (e) => {
  if (quitting) return;
  e.preventDefault();
  quitting = true;
  watchHub.closeAll();
  backend.closeAll();
  void sidecar.stop().finally(() => app.quit());
});

app.on('window-all-closed', () => {
  if (!IS_MAC) app.quit();
});

app.on('activate', () => {
  if (BrowserWindow.getAllWindows().length === 0) createWindow();
});

process.on('uncaughtException', (err) => {
  console.error('[scrub] uncaught exception in main:', err);
});

if (gotLock) {
  void app.whenReady().then(async () => {
    if (process.platform === 'win32') app.setAppUserModelId('app.scrub.desktop');
    hardenSession();
    registerIpc();
    installMenu((id, args) => { if (mainWindow) sendTo(mainWindow, 'menu.command', { id, args }); });
    sidecar.start();
    await autoConnect();
    starting = false;
    createWindow();
  });
}
