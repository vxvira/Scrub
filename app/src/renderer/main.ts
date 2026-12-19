// Renderer entry: builds the services, mounts the workbench, registers the built-in modules and restores the session.
//
// Adding a feature module (notebook editor, chart renderer, variable inspector ...): create `src/renderer/<area>/<x>.ts`
// exporting `activate(store: DisposableStore)` (see FeatureModule in api.ts), import it and append it to FEATURES below.
// It runs after every service exists and before the session is restored, so editors/views it registers are available
// when tabs reopen. A feature that throws is reported in a notification; the rest of the workbench still starts.

// Global styles first, so component styles imported later by feature modules can refine them.
import './styles/workbench.css';
import './styles/editor.css';
import './styles/views.css';
import './styles/panels.css';

import { bus, executeCommand, services, type FeatureModule } from './api.ts';
import { activateFileCommands, openPath } from './commands/file.ts';
import { activateAppCommands } from './commands/app.ts';
import { activateSyncCommands } from './commands/sync.ts';
import { activateViewCommands } from './commands/view.ts';
import { DocumentService } from './editors/documents.ts';
import { EditorService } from './editors/editor-service.ts';
import { activateTextEditor } from './editors/text-editor.ts';
import { DisposableStore } from './lib/disposable.ts';
import { dirname, isUnder } from './lib/paths.ts';
import { CatalogService } from './monaco/catalog.ts';
import { registerProviders } from './monaco/providers.ts';
import { registerLanguages } from './monaco/scrub-language.ts';
import { activateOutput, OutputService } from './panels/output.ts';
import { activatePlots } from './panels/plots.ts';
import { activateProblems } from './panels/problems.ts';
import { activateTerminal } from './panels/terminal.ts';
import { ConfigService } from './services/config.ts';
import { ContextKeyService } from './services/context-keys.ts';
import { DiagnosticsService } from './services/diagnostics.ts';
import { DialogService } from './services/dialogs.ts';
import { KeybindingService } from './services/keybindings.ts';
import { NotificationService } from './services/notifications.ts';
import { RpcService } from './services/rpc.ts';
import { RunService } from './services/run.ts';
import { StorageService } from './services/storage.ts';
import { SyncService } from './services/sync.ts';
import { WorkspaceService } from './services/workspace.ts';
import { activateThemeCommands, ThemeService } from './theme/theme-service.ts';
import { activate as activateNotebookFeatures } from './features/index.ts';
import { activateExplorer } from './views/explorer.ts';
import { activatePlaceholders } from './views/placeholders.ts';
import { activateSearch } from './views/search.ts';
import { activateSettings } from './views/settings.ts';
import { createActivityBar } from './workbench/activitybar.ts';
import { ContextMenuService } from './workbench/context-menu.ts';
import { LayoutService } from './workbench/layout.ts';
import { QuickInputService } from './workbench/quickinput.ts';
import { activateStatusItems } from './workbench/status-items.ts';
import { StatusBarService } from './workbench/statusbar.ts';
import { createTitleBar } from './workbench/titlebar.ts';
import { activateWelcome, WELCOME_PATH } from './workbench/welcome.ts';

/** Built-in and later feature modules, activated in order once the workbench exists. */
const FEATURES: Array<FeatureModule['activate']> = [
  activateTextEditor,
  activateOutput,
  activateExplorer,
  activateSearch,
  activatePlaceholders,
  activateTerminal,
  activateProblems,
  activatePlots,
  activateWelcome,
  activateSettings,
  activateThemeCommands,
  activateFileCommands,
  activateViewCommands,
  activateAppCommands,
  activateSyncCommands,
  // Notebook editor, output renderers, Plots, data tools and Docs. Last, so the views it registers replace the stand-ins.
  activateNotebookFeatures,
];

function activateFeatures(): void {
  const store = new DisposableStore();
  const report = (e: unknown) => {
    console.error('[scrub] feature failed to activate', e);
    services.notifications.error(`A feature failed to load: ${(e as Error)?.message ?? String(e)}`, { hint: 'The rest of Scrub keeps working. Details are in the developer tools (Ctrl+Shift+I).' });
  };
  for (const activate of FEATURES) {
    try {
      const r = activate(store);
      if (r) void r.catch(report);
    } catch (e) {
      report(e);
    }
  }
}

function createServices(root: HTMLElement): LayoutService {
  const isMac = window.scrub.app.platform === 'darwin';
  const storage = new StorageService(window.scrub.app.sync?.hostId ?? null);
  const contextKeys = new ContextKeyService();
  // Constructors of the later services read storage (and documents ask `sync`), so both must be on `services` first.
  Object.assign(services, { storage, contextKeys, sync: new SyncService() });
  Object.assign(services, {
    notifications: new NotificationService(),
    dialogs: new DialogService(),
    contextMenu: new ContextMenuService(),
    quickInput: new QuickInputService(),
    statusBar: new StatusBarService(),
    diagnostics: new DiagnosticsService(),
    output: new OutputService(),
    rpc: new RpcService(),
    config: new ConfigService(),
    workspace: new WorkspaceService(),
    documents: new DocumentService(),
    editors: new EditorService(),
    theme: new ThemeService(),
    keybindings: new KeybindingService(isMac),
    catalog: new CatalogService(),
    runs: new RunService(),
  });
  contextKeys.install();
  contextKeys.set('isMac', isMac);
  contextKeys.set('platform', window.scrub.app.platform);
  const layout = new LayoutService(root);
  services.layout = layout;
  return layout;
}

function installGlobalErrorHandlers(): void {
  window.addEventListener('error', (e) => {
    // Chromium raises this whenever a resize handler changes layout again in the same frame (every splitter drag and
    // editor layout). Nothing is lost and nobody can act on it, so it is not an error for the user.
    if (/^ResizeObserver loop/.test(e.message)) { e.stopImmediatePropagation(); return; }
    console.error('[scrub] uncaught error', e.error ?? e.message);
    services.notifications?.error(`Unexpected error: ${e.message}`, { id: 'uncaught', hint: 'Details are in the developer tools (Ctrl+Shift+I).' });
  });
  window.addEventListener('unhandledrejection', (e) => {
    const msg = (e.reason as { message?: string } | undefined)?.message ?? String(e.reason);
    console.error('[scrub] unhandled rejection', e.reason);
    services.notifications?.error(`Unexpected error: ${msg}`, { id: 'unhandled', hint: 'Details are in the developer tools (Ctrl+Shift+I).' });
  });
}

/** Opens a dropped file or folder; shows a drop hint while dragging files over the window. */
function installFileDrop(): void {
  const hasFiles = (e: DragEvent) => !!e.dataTransfer?.types.includes('Files');
  document.addEventListener('dragover', (e) => { if (hasFiles(e)) { e.preventDefault(); document.body.classList.add('drop-files'); } });
  document.addEventListener('dragleave', (e) => { if (!e.relatedTarget) document.body.classList.remove('drop-files'); });
  document.addEventListener('drop', (e) => {
    document.body.classList.remove('drop-files');
    if (!hasFiles(e)) return;
    e.preventDefault();
    for (const f of Array.from(e.dataTransfer?.files ?? [])) {
      const p = window.scrub.app.pathForFile(f);
      if (p) void openPath(p);
    }
  });
}

/** Reloads the configuration when files in the config folder or the project change (theme and settings hot reload). */
function installConfigWatch(): void {
  let watched: string | null = null;
  let unwatch: (() => void) | null = null;
  let timer: number | undefined;
  const reload = () => {
    if (timer !== undefined) window.clearTimeout(timer);
    timer = window.setTimeout(() => { void services.config.load().catch(() => undefined); }, 250);
  };
  const watchConfigDir = async () => {
    const f = services.config.files();
    if (!f) return;
    const dir = dirname(f.globalToml);
    if (dir === watched) return;
    try { await window.scrub.fs.stat(dir); } catch { return; }
    unwatch?.();
    watched = dir;
    unwatch = window.scrub.fs.watch([dir], reload);
  };
  services.config.onDidChange.event(() => void watchConfigDir());
  const isConfigFile = (p: string) => /(?:^|[\\/])(scrub\.toml|themes\.toml|keybindings\.toml)$/i.test(p) || /\.theme$/i.test(p);
  services.workspace.onDidChangeFiles.event((p) => { if (isConfigFile(p)) reload(); });
}

async function loadInitialConfig(): Promise<void> {
  const remote = services.sync.remote;
  const roots = services.sync.roots;
  let last = services.storage.get<string | null>('lastFolder', null);
  // on a host the folder must be one it still shares; the first time, start in its first shared folder
  if (remote && (!last || !roots.some((r) => isUnder(last!, r)))) last = roots[0] ?? null;
  const launch = remote ? [] : window.scrub.app.launchPaths; // command-line paths are files of this device
  let opened = false;
  if (launch.length === 0 && last) opened = await services.workspace.open(last);
  if (!opened) {
    try { await services.config.load(null); } catch { /* shown by the rpc layer */ }
  }
}

async function restoreWorkspace(): Promise<void> {
  const launch = services.sync.remote ? [] : window.scrub.app.launchPaths;
  if (launch.length > 0) {
    for (const p of launch) await openPath(p);
  } else if (services.workspace.root) {
    await services.editors.restoreSession();
  }
  if (services.editors.allTabs().length === 0) await services.editors.openFile(WELCOME_PATH, { preview: false });
}

async function boot(): Promise<void> {
  const root = document.getElementById('workbench');
  if (!root) throw new Error('index.html has no #workbench element');
  installGlobalErrorHandlers();
  const layout = createServices(root);

  services.notifications.mount(layout.overlays);
  services.statusBar.mount(layout.statusbar);
  services.editors.mount(layout.editorArea);
  createTitleBar(layout.titlebar);

  registerLanguages();
  registerProviders();
  services.config.onDidChange.event(() => { services.theme.refresh(); });
  activateFeatures();
  createActivityBar(layout.activitybar);
  activateStatusItems();
  layout.restoreViews();
  services.keybindings.install();
  installFileDrop();

  window.scrub.on<{ id: string; args?: unknown }>('menu.command', (m) => { void executeCommand(m.id, ...(m.args === undefined ? [] : [m.args])).catch(() => undefined); });
  window.scrub.on<{ paths: string[] }>('app.open-paths', (m) => { if (!services.sync.remote) for (const p of m.paths) void openPath(p); });
  window.scrub.on('window.close-requested', () => {
    void services.editors.confirmClose().then((ok) => { if (ok) void window.scrub.window.action('forceClose'); });
  });

  await services.rpc.init();
  services.sync.init();
  services.runs.init();
  installConfigWatch();
  await loadInitialConfig();
  services.theme.refresh();
  void services.catalog.load();
  bus.on('sidecar.restarted', () => { void services.config.load().catch(() => undefined); void services.catalog.load(); });
  bus.on('sidecar.state', (s) => {
    // The engine came up after a failed first start: load what was missing.
    if ((s as { state: string }).state === 'ready' && !services.config.data) void loadInitialConfig().then(() => services.theme.refresh());
    if ((s as { state: string }).state === 'ready' && !services.catalog.catalog) void services.catalog.load();
  });
  await restoreWorkspace();
  document.body.classList.add('ready');
}

boot().catch((e) => {
  console.error('[scrub] boot failed', e);
  const msg = (e as Error).message ?? String(e);
  document.body.textContent = '';
  const pre = document.createElement('pre');
  pre.style.cssText = 'padding:24px;color:#f48771;white-space:pre-wrap;font:13px monospace';
  pre.textContent = `Scrub could not start.\n\n${msg}\n\nOpen the developer tools (Ctrl+Shift+I) for details.`;
  document.body.appendChild(pre);
});
