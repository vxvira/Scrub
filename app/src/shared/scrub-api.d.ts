// Ambient types for the preload bridge `window.scrub` (docs/PROTOCOL.md, "Preload API").
// Shared by src/main/preload.ts and the renderer. This file is a global script (no imports/exports).

/** A failed RPC or fs call rejects with a plain object of this shape (contextBridge drops custom Error properties). */
interface ScrubErrorInfo {
  code: string;
  message: string;
  /** Present when the sidecar supplies one (diagnostic style hint). */
  hint?: string;
}

interface ScrubFsEntry {
  name: string;
  path: string;
  isDirectory: boolean;
  isFile: boolean;
  isSymlink: boolean;
  size: number;
  mtimeMs: number;
}

interface ScrubFsStat {
  size: number;
  mtimeMs: number;
  isDirectory: boolean;
  isFile: boolean;
  isSymlink: boolean;
}

interface ScrubReadOptions {
  /** Refuse (error E_TOOBIG) when the file is larger. Default 64 MiB for text, unlimited for binary. */
  maxBytes?: number;
  /** Read only the first `limit` bytes (no error when the file is larger). */
  limit?: number;
  /** With `limit`: start reading at this byte (a range read). Default 0. */
  offset?: number;
}

interface ScrubFs {
  /** Text read (UTF-8, BOM stripped by the caller). */
  readFile(path: string, encoding: 'utf8', opts?: ScrubReadOptions): Promise<string>;
  readFile(path: string, encoding?: null, opts?: ScrubReadOptions): Promise<Uint8Array>;
  writeFile(path: string, data: string | Uint8Array): Promise<void>;
  readDir(path: string): Promise<ScrubFsEntry[]>;
  stat(path: string): Promise<ScrubFsStat>;
  mkdir(path: string, opts?: { recursive?: boolean }): Promise<void>;
  rename(from: string, to: string): Promise<void>;
  /** Recursive copy (files and folders). Fails when `to` exists. */
  copy(from: string, to: string): Promise<void>;
  /** `trash: true` (default) moves to the recycle bin / trash instead of deleting permanently. */
  remove(path: string, opts?: { recursive?: boolean; trash?: boolean }): Promise<void>;
  /** Watches files/folders (folders recursively). `cb` receives the changed absolute path, debounced. Returns unsubscribe. */
  watch(paths: string[], cb: (path: string) => void): () => void;
  /**
   * The same operations, always on THIS device even while a host is in charge (exporting a chart or a CSV next to the
   * user rather than onto the host). Without a host this is identical to the methods above.
   */
  local: Omit<ScrubFs, 'watch' | 'local'>;
}

/** Device sync state (docs/SYNC.md). `mode: 'remote'` means every engine call and file operation goes to a host. */
interface ScrubSyncStatus {
  mode: 'local' | 'remote';
  state: 'local' | 'connecting' | 'connected' | 'reconnecting';
  hostId?: string;
  name?: string;
  role?: 'control' | 'view';
  /** The host's shared folders (absolute paths on the host). */
  roots?: string[];
  /** The host's operating system. */
  platform?: string;
  attempt?: number;
  message?: string;
}

interface ScrubDialogFilter {
  name: string;
  extensions: string[];
}

interface ScrubOpenDialogOptions {
  title?: string;
  defaultPath?: string;
  filters?: ScrubDialogFilter[];
  properties?: Array<'openFile' | 'openDirectory' | 'multiSelections' | 'createDirectory'>;
}

interface ScrubSaveDialogOptions {
  title?: string;
  defaultPath?: string;
  filters?: ScrubDialogFilter[];
}

interface ScrubAppPaths {
  home: string;
  appData: string;
  userData: string;
  documents: string;
  desktop: string;
  temp: string;
  /** Repo root in development, the resources dir when packaged. */
  appRoot: string;
}

type ScrubPlatform = 'win32' | 'darwin' | 'linux';

type ScrubWindowAction =
  | 'reload'
  | 'toggleDevTools'
  | 'toggleFullScreen'
  | 'zoomIn'
  | 'zoomOut'
  | 'zoomReset'
  | 'quit'
  /** Used by the renderer after it confirmed unsaved changes: closes without asking again. */
  | 'forceClose';

interface ScrubApi {
  /**
   * Calls a sidecar method. Rejects with a `ScrubErrorInfo` object ({code, message, hint?}).
   * Pseudo-methods answered by the main process: `sidecar.status`, `sidecar.restart`.
   */
  rpc<T = any>(method: string, params?: object): Promise<T>;
  /**
   * Subscribes to an event. Sidecar events keep their protocol names (`run.stdout`, `pty.data`, `file.changed`...).
   * Main-process events: `sidecar.state`, `sidecar.stderr`, `menu.command`, `window.maximized`, `window.close-requested`,
   * `app.open-paths`. Returns an unsubscribe function.
   */
  on<T = any>(event: string, cb: (params: T) => void): () => void;
  fs: ScrubFs;
  dialog: {
    open(opts?: ScrubOpenDialogOptions): Promise<string[] | null>;
    save(opts?: ScrubSaveDialogOptions): Promise<string | null>;
  };
  shell: {
    showItemInFolder(path: string): Promise<void>;
    /** http, https and mailto only. */
    openExternal(url: string): Promise<void>;
  };
  app: {
    version: string;
    platform: ScrubPlatform;
    paths: ScrubAppPaths;
    /** Absolute path of a dropped/selected File (Electron no longer exposes `file.path`). */
    pathForFile(file: File): string;
    /** Absolute paths passed on the command line (opened by the renderer at start). */
    launchPaths: string[];
    /** Set when the window was opened while connected to a host; undefined/null on this device's own engine. */
    sync: ScrubSyncStatus | null;
  };
  window: {
    minimize(): Promise<void>;
    /** Toggles maximize/restore. */
    maximize(): Promise<void>;
    /** Asks the window to close; the renderer may veto through `window.close-requested`. */
    close(): Promise<void>;
    isMaximized(): Promise<boolean>;
    action(name: ScrubWindowAction): Promise<void>;
  };
}

interface Window {
  scrub: ScrubApi;
}
