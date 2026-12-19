/**
 * Scrub workbench extension API. Everything a feature module (notebook editor, .scrubmap editor, variable inspector,
 * docs panel, chart/table output renderers ...) needs to plug into the workbench lives here.
 *
 *   registerCommand(id, handler, meta?)      commands: palette, menus, keybindings, executeCommand(id, ...args)
 *   registerView('sidebar' | 'panel', desc)  a sidebar view gets an activity bar icon; a panel view a tab in the bottom panel
 *   registerEditor(provider)                 a custom editor for some files, e.g. match: p => p.endsWith('.scrubnb')
 *   registerOutputRenderer(kind, render)     draws run outputs of that kind ('table', 'plot', 'value', ...)
 *   bus                                      app-wide events (see AppEvents), bus.on / bus.emit
 *   services                                 the workbench services (rpc, editors, theme, config, statusBar, ...)
 *
 * Minimal examples:
 *
 *   registerCommand('scrub.hello', () => services.notifications.info('hello'), { title: 'Say Hello', category: 'Scrub' });
 *
 *   registerView('sidebar', {
 *     id: 'scrub.variables', title: 'Variables', icon: 'symbol-variable', order: 40,
 *     render(container, ctx) { container.textContent = 'hello'; ctx.setBadge(3); return { dispose() {} }; },
 *   });
 *
 *   registerEditor({
 *     id: 'scrub.notebook', label: 'Notebook', match: (p) => p.endsWith('.scrubnb') ? 100 : 0,
 *     create: (path, ctx) => new NotebookEditor(path, ctx),
 *   });
 *
 *   registerOutputRenderer('plot', (output, container, ctx) => { ... return disposable; });
 *
 * Registration may happen at any time; views and editors register from their own module's `activate()` which main.ts
 * calls after the services exist. Keep modules small and dispose what you create.
 *
 * Context keys usable in keybinding `when` clauses and menu enablement (services.contextKeys.set(key, value)):
 *   activeEditorType ('text', 'notebook', ...), editorFocus, editorTextFocus, terminalFocus, sidebarVisible, panelVisible,
 *   panelMaximized, hasFolder, notificationVisible, inQuickOpen, sidecarReady, plus any key you set.
 */

import type { Catalog } from '../lib/search/types.ts';
import type { SidecarStateEvent } from '../shared/ipc.ts';
import type { ConfigService } from './services/config.ts';
import type { ContextKeyService } from './services/context-keys.ts';
import type { DiagnosticsService } from './services/diagnostics.ts';
import type { DialogService } from './services/dialogs.ts';
import type { KeybindingService } from './services/keybindings.ts';
import type { NotificationService } from './services/notifications.ts';
import type { RpcService } from './services/rpc.ts';
import type { RunService } from './services/run.ts';
import type { StorageService } from './services/storage.ts';
import type { SyncService } from './services/sync.ts';
import type { WorkspaceService } from './services/workspace.ts';
import type { ThemeService } from './theme/theme-service.ts';
import type { ResolvedTheme } from './theme/resolve.ts';
import type { EditorService } from './editors/editor-service.ts';
import type { DocumentService } from './editors/documents.ts';
import type { OutputService } from './panels/output.ts';
import type { LayoutService } from './workbench/layout.ts';
import type { StatusBarService } from './workbench/statusbar.ts';
import type { QuickInputService } from './workbench/quickinput.ts';
import type { ContextMenuService } from './workbench/context-menu.ts';
import type { CatalogService } from './monaco/catalog.ts';
import { DisposableStore, toDisposable, type Disposable, type Event } from './lib/disposable.ts';

export type { Disposable, Event } from './lib/disposable.ts';

// ------------------------------------------------------------------------------------------------
// Event bus

export interface RunOutput {
  /** 'table' | 'plot' | 'value' | any kind a renderer is registered for. */
  kind: string;
  title?: string;
  file?: string;
  name?: string;
  text?: string;
  rows?: number;
  cols?: number;
  [key: string]: unknown;
}

export interface RunDoneInfo {
  runId: string;
  ok: boolean;
  exitCode: number;
  ms: { compile: number; run: number; total: number };
  cache: { compile: string; data: string };
  error?: string;
}

export interface AppEvents {
  'workspace.changed': { root: string | null };
  'editor.activeChanged': { path: string | null; type: string | null };
  'editor.opened': { path: string };
  'editor.closed': { path: string };
  'document.saved': { path: string };
  'document.dirtyChanged': { path: string; dirty: boolean };
  'diagnostics.changed': { path: string | null };
  'theme.changed': { theme: ResolvedTheme };
  'config.changed': Record<string, never>;
  'sidecar.state': SidecarStateEvent;
  /** The sidecar came back after a crash: ptys and sessions are gone, re-register watchers. */
  'sidecar.restarted': Record<string, never>;
  'run.started': { runId: string; path: string | null; mode: 'script' | 'cell'; cellId?: string };
  'run.output': { runId: string; output: RunOutput };
  'run.done': RunDoneInfo;
  'catalog.loaded': { catalog: Catalog };
  'layout.changed': Record<string, never>;
  [custom: string]: unknown;
}

type Handler<T> = (payload: T) => void;

export class EventBus {
  private handlers = new Map<string, Set<Handler<any>>>();

  on<K extends keyof AppEvents & string>(name: K, fn: Handler<AppEvents[K]>): Disposable;
  on(name: string, fn: Handler<any>): Disposable;
  on(name: string, fn: Handler<any>): Disposable {
    let set = this.handlers.get(name);
    if (!set) { set = new Set(); this.handlers.set(name, set); }
    set.add(fn);
    return toDisposable(() => { this.handlers.get(name)?.delete(fn); });
  }

  emit<K extends keyof AppEvents & string>(name: K, payload: AppEvents[K]): void;
  emit(name: string, payload?: unknown): void;
  emit(name: string, payload?: unknown): void {
    const set = this.handlers.get(name);
    if (!set) return;
    for (const fn of [...set]) {
      try { fn(payload); } catch (e) { console.error(`[scrub] handler for ${name} threw`, e); }
    }
  }
}

export const bus = new EventBus();

// ------------------------------------------------------------------------------------------------
// Commands

export type CommandHandler = (...args: any[]) => unknown | Promise<unknown>;

export interface CommandMeta {
  /** Shown in the command palette. Commands without a title are not listed. */
  title?: string;
  /** Palette prefix: "File: Save". */
  category?: string;
  /** Extra search terms. */
  keywords?: string[];
}

export interface CommandInfo extends CommandMeta {
  id: string;
}

interface CommandEntry extends CommandMeta {
  handler: CommandHandler;
}

const commands = new Map<string, CommandEntry>();
const commandsChanged = new Set<() => void>();

export function registerCommand(id: string, handler: CommandHandler, meta: CommandMeta = {}): Disposable {
  if (commands.has(id)) console.warn(`[scrub] command ${id} is registered twice; the later registration wins`);
  const entry: CommandEntry = { handler, ...meta };
  commands.set(id, entry);
  commandsChanged.forEach((f) => f());
  return toDisposable(() => {
    if (commands.get(id) === entry) { commands.delete(id); commandsChanged.forEach((f) => f()); }
  });
}

export function hasCommand(id: string): boolean {
  return commands.has(id);
}

/** Runs a command. Rejects when it does not exist. Handler errors are shown as notifications. */
export async function executeCommand(id: string, ...args: unknown[]): Promise<unknown> {
  const c = commands.get(id);
  if (!c) {
    const msg = `Command "${id}" is not available.`;
    services.notifications?.warn(msg);
    throw new Error(msg);
  }
  try {
    return await c.handler(...args);
  } catch (e) {
    services.notifications?.error(`${c.title ?? id} failed: ${(e as Error)?.message ?? String(e)}`, { hint: (e as { hint?: string })?.hint });
    throw e;
  }
}

export function listCommands(): CommandInfo[] {
  return [...commands.entries()].map(([id, c]) => ({ id, ...(c.title !== undefined ? { title: c.title } : {}), ...(c.category ? { category: c.category } : {}), ...(c.keywords ? { keywords: c.keywords } : {}) }));
}

export function onDidChangeCommands(fn: () => void): Disposable {
  commandsChanged.add(fn);
  return toDisposable(() => { commandsChanged.delete(fn); });
}

// ------------------------------------------------------------------------------------------------
// Views

export type ViewLocation = 'sidebar' | 'panel';

export interface ViewAction {
  icon: string;
  title: string;
  run(): void | Promise<void>;
}

export interface ViewContext {
  readonly id: string;
  /** Badge on the activity bar icon (sidebar) or panel tab (panel). null clears it. */
  setBadge(value: number | string | null): void;
  setTitle(title: string): void;
  /** Buttons in the view's title bar. */
  setActions(actions: ViewAction[]): void;
  isVisible(): boolean;
  readonly onDidShow: Event<void>;
  readonly onDidHide: Event<void>;
  readonly onDidResize: Event<{ width: number; height: number }>;
  /** Disposed together with the view. */
  readonly store: DisposableStore;
}

export interface ViewDescriptor {
  id: string;
  title: string;
  /** Codicon name without prefix, e.g. 'files', 'search', 'database'. */
  icon: string;
  /** Sort position (activity bar order / panel tab order). Built-ins use 10, 20, 30... */
  order?: number;
  /** Called once, the first time the view is shown. Return a disposable to clean up. */
  render(container: HTMLElement, ctx: ViewContext): void | Disposable;
  /** Keep the sidebar view out of the activity bar (it can still be opened by id). */
  hidden?: boolean;
  /** Render at registration instead of on first show (the view keeps a badge up to date, like Problems). */
  eager?: boolean;
  /**
   * A built-in stand-in (Plots, Variables, Docs). It disappears as soon as another view with the same title is
   * registered in the same location, so a feature module only has to register its own "Plots" / "Variables" / "Docs".
   */
  fallback?: boolean;
}

const views: Record<ViewLocation, Map<string, ViewDescriptor>> = { sidebar: new Map(), panel: new Map() };
const viewListeners = new Set<(loc: ViewLocation) => void>();

export function registerView(location: ViewLocation, desc: ViewDescriptor): Disposable {
  const map = views[location];
  if (map.has(desc.id)) console.warn(`[scrub] view ${desc.id} is registered twice; the later registration wins`);
  map.set(desc.id, desc);
  viewListeners.forEach((f) => f(location));
  return toDisposable(() => {
    if (map.get(desc.id) === desc) { map.delete(desc.id); viewListeners.forEach((f) => f(location)); }
  });
}

export function getViews(location: ViewLocation): ViewDescriptor[] {
  const all = [...views[location].values()];
  const real = new Set(all.filter((v) => !v.fallback).map((v) => v.title.toLowerCase()));
  return all.filter((v) => !v.fallback || !real.has(v.title.toLowerCase())).sort((a, b) => (a.order ?? 1000) - (b.order ?? 1000));
}

/** Finds a registered view by exact id, or by a module-prefixed id ("plots" finds "scrub.plots"). */
export function resolveViewId(location: ViewLocation, id: string): string | null {
  const list = getViews(location);
  return list.find((v) => v.id === id)?.id ?? list.find((v) => v.id.endsWith(`.${id}`))?.id ?? null;
}

export function onDidChangeViews(fn: (loc: ViewLocation) => void): Disposable {
  viewListeners.add(fn);
  return toDisposable(() => { viewListeners.delete(fn); });
}

// ------------------------------------------------------------------------------------------------
// Editors

export interface EditorContext {
  readonly path: string;
  /** Id of the group (split) hosting this editor. */
  readonly groupId: number;
  setDirty(dirty: boolean): void;
  /** Overrides the tab label (null restores the file name). */
  setTitle(title: string | null): void;
  /** Turns a preview (italic) tab into a permanent one. Call when the user edits. */
  pin(): void;
  /** Closes this tab without asking (use after the user decided). */
  close(): void;
  /** Opens another file in the workbench. */
  open(path: string, opts?: OpenOptions): Promise<void>;
}

export interface OpenOptions {
  /** Open as a preview tab (replaced by the next preview). Default: true for single clicks in the explorer. */
  preview?: boolean;
  /** Keep focus where it is. */
  background?: boolean;
  line?: number;
  col?: number;
  /** 'side' opens in a new group to the right; a number selects a group id. */
  group?: 'active' | 'side' | number;
  /** Force an editor provider id (e.g. 'text' to bypass a custom editor). */
  editorId?: string;
}

export interface Editor extends Disposable {
  /** 'text', 'notebook', 'scrubmap' ... Feeds the `activeEditorType` context key. */
  readonly type: string;
  readonly path: string;
  /** Root element placed in the group's content area (hidden while inactive). Text editors share one element per group. */
  readonly element: HTMLElement;
  /** The tab became the visible one of its group. */
  onShow(): void;
  /** Another tab replaced it (or the group is being hidden). Save scroll/selection here. */
  onHide(): void;
  layout(width: number, height: number): void;
  focus(): void;
  isDirty(): boolean;
  /** Returns false when the save was cancelled or failed (the error is already shown). */
  save?(): Promise<boolean>;
  saveAs?(): Promise<boolean>;
  revert?(): Promise<void>;
  /** Move the caret/selection to a 1-based position. */
  reveal?(line: number, col?: number): void;
  /** Used by "Go to Line", status bar, breadcrumbs. Return null when not applicable. */
  getCursor?(): { line: number; col: number; selectionLength: number; selectionLines: number } | null;
  /** The Monaco instance (text editors only), for commands and tests. */
  getMonaco?(): unknown;
  /** Breadcrumb symbol trail for the cursor position (after the file path). */
  getSymbolPath?(): string[];
  /** Fires when the caret or selection moves (status bar, breadcrumbs). */
  readonly onDidChangeCursor?: Event<void>;
}

export interface EditorProvider {
  id: string;
  label: string;
  /** Return a positive number (higher wins) or true to claim a file. */
  match(path: string): boolean | number;
  create(path: string, ctx: EditorContext): Editor | Promise<Editor>;
}

const editorProviders = new Map<string, EditorProvider>();

export function registerEditor(provider: EditorProvider): Disposable {
  editorProviders.set(provider.id, provider);
  return toDisposable(() => { if (editorProviders.get(provider.id) === provider) editorProviders.delete(provider.id); });
}

export function findEditorProvider(path: string, forceId?: string): EditorProvider | null {
  if (forceId) return editorProviders.get(forceId) ?? null;
  let best: EditorProvider | null = null;
  let bestScore = 0;
  for (const p of editorProviders.values()) {
    const m = p.match(path);
    const score = m === true ? 1 : m === false ? 0 : m;
    if (score > bestScore) { best = p; bestScore = score; }
  }
  return best;
}

export function listEditorProviders(): EditorProvider[] {
  return [...editorProviders.values()];
}

// ------------------------------------------------------------------------------------------------
// Output renderers (run outputs: tables, plots, values ...)

export interface OutputRenderContext {
  readonly runId: string;
  readonly theme: ResolvedTheme;
  /** Fires when the theme changes while the output is on screen. */
  readonly onDidChangeTheme: Event<ResolvedTheme>;
  /** Fires when the container is resized (charts re-layout). */
  readonly onDidResize: Event<{ width: number; height: number }>;
}

export type OutputRenderer = (output: RunOutput, container: HTMLElement, ctx: OutputRenderContext) => Disposable | void;

const outputRenderers = new Map<string, OutputRenderer>();
const rendererListeners = new Set<() => void>();

export function registerOutputRenderer(kind: string, render: OutputRenderer): Disposable {
  outputRenderers.set(kind, render);
  rendererListeners.forEach((f) => f());
  return toDisposable(() => {
    if (outputRenderers.get(kind) === render) { outputRenderers.delete(kind); rendererListeners.forEach((f) => f()); }
  });
}

export function getOutputRenderer(kind: string): OutputRenderer | undefined {
  return outputRenderers.get(kind);
}

export function onDidChangeOutputRenderers(fn: () => void): Disposable {
  rendererListeners.add(fn);
  return toDisposable(() => { rendererListeners.delete(fn); });
}

// ------------------------------------------------------------------------------------------------
// Services (populated by main.ts before any feature module activates)

export interface Services {
  rpc: RpcService;
  config: ConfigService;
  theme: ThemeService;
  workspace: WorkspaceService;
  editors: EditorService;
  notifications: NotificationService;
  dialogs: DialogService;
  quickInput: QuickInputService;
  contextKeys: ContextKeyService;
  keybindings: KeybindingService;
  layout: LayoutService;
  statusBar: StatusBarService;
  diagnostics: DiagnosticsService;
  runs: RunService;
  contextMenu: ContextMenuService;
  catalog: CatalogService;
  storage: StorageService;
  /** Device sync: whether this window works on a host, the connection state, hosting (docs/SYNC.md). */
  sync: SyncService;
  /** Open text documents (models, dirty state, saving). */
  documents: DocumentService;
  /** Named output channels shown in the Output panel (services.output.channel('Run').appendLine(...)). */
  output: OutputService;
}

export const services = {} as Services;

/** A feature module exports `activate(ctx)`; main.ts calls it once the workbench exists. */
export interface FeatureModule {
  activate(store: DisposableStore): void | Promise<void>;
}
