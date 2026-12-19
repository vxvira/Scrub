// The default editor: Monaco. One Monaco instance per editor group (tabs swap models), one TextEditor object per tab that
// owns the tab's view state and a reference on the shared document.

import { bus, registerEditor, services, type Editor, type EditorContext, type Event } from '../api.ts';
import { Emitter, type Disposable } from '../lib/disposable.ts';
import { h } from '../lib/dom.ts';
import { monaco, type CodeEditor } from '../monaco/setup.ts';
import type { Doc } from './documents.ts';

// ------------------------------------------------------------------------------------------------
// Preferences shared by every Monaco instance: config (`[ui]`) plus view toggles saved locally.

export interface EditorPrefs {
  wordWrap: boolean;
  minimap: boolean;
  breadcrumbs: boolean;
  fontSize: number;
  fontFamily: string;
}

export function getPrefs(): EditorPrefs {
  const cfg = services.config;
  return {
    wordWrap: services.storage.get<boolean | null>('pref.wordWrap', null) ?? cfg.get('ui.word_wrap', false),
    minimap: services.storage.get<boolean | null>('pref.minimap', null) ?? cfg.get('ui.minimap', true),
    breadcrumbs: services.storage.get('pref.breadcrumbs', true),
    fontSize: services.storage.get<number | null>('pref.fontSize', null) ?? cfg.get('ui.font_size', 14),
    fontFamily: cfg.get('ui.font', 'Cascadia Code'),
  };
}

export function setPref(key: 'wordWrap' | 'minimap' | 'breadcrumbs' | 'fontSize', value: boolean | number): void {
  services.storage.set(`pref.${key}`, value);
  applyAllOptions();
  bus.emit('layout.changed', {});
}

const hosts = new Map<number, TextEditorHost>();

export function applyAllOptions(): void {
  for (const h of hosts.values()) h.applyOptions();
}

function monacoOptions(): monaco.editor.IEditorOptions & monaco.editor.IGlobalEditorOptions {
  const p = getPrefs();
  const family = p.fontFamily.includes(',') ? p.fontFamily : `'${p.fontFamily}', Consolas, 'Courier New', monospace`;
  return {
    fontFamily: family,
    fontSize: p.fontSize,
    minimap: { enabled: p.minimap, renderCharacters: false, maxColumn: 100 },
    wordWrap: p.wordWrap ? 'on' : 'off',
  };
}

// ------------------------------------------------------------------------------------------------

export class TextEditorHost {
  readonly groupId: number;
  readonly element: HTMLElement;
  readonly editor: CodeEditor;
  current: TextEditor | null = null;
  readonly onDidChangeCursor = new Emitter<void>();
  private width = 0;
  private height = 0;

  constructor(groupId: number) {
    this.groupId = groupId;
    this.element = h('div.text-editor-host');
    this.editor = monaco.editor.create(this.element, {
      model: null,
      automaticLayout: false,
      ...monacoOptions(),
      scrollBeyondLastLine: false,
      smoothScrolling: true,
      renderWhitespace: 'selection',
      bracketPairColorization: { enabled: true },
      guides: { indentation: true, bracketPairs: false },
      stickyScroll: { enabled: false },
      fixedOverflowWidgets: true,
      padding: { top: 6, bottom: 6 },
      lineNumbersMinChars: 3,
      tabSize: 2,
      insertSpaces: true,
      detectIndentation: true,
      folding: true,
      renderLineHighlight: 'line',
      overviewRulerBorder: false,
      hideCursorInOverviewRuler: true,
      matchBrackets: 'always',
      'semanticHighlighting.enabled': false,
      quickSuggestions: { other: true, comments: false, strings: true },
      suggest: { showWords: true },
      accessibilitySupport: 'auto',
      contextmenu: true,
      readOnly: services.sync.readOnly,
      readOnlyMessage: { value: 'This device is paired as view-only, so it cannot change files on the host.' },
    });
    this.editor.onDidChangeCursorPosition(() => this.onDidChangeCursor.fire());
    this.editor.onDidChangeCursorSelection(() => this.onDidChangeCursor.fire());
    hosts.set(groupId, this);
  }

  applyOptions(): void {
    this.editor.updateOptions(monacoOptions());
  }

  layout(width: number, height: number): void {
    if (width === this.width && height === this.height) return;
    this.width = width;
    this.height = height;
    this.editor.layout({ width, height });
  }

  dispose(): void {
    hosts.delete(this.groupId);
    this.editor.setModel(null);
    this.editor.dispose();
    this.onDidChangeCursor.clear();
    this.element.remove();
  }
}

export function ensureTextHost(groupId: number): TextEditorHost {
  return hosts.get(groupId) ?? new TextEditorHost(groupId);
}

export function disposeTextHost(groupId: number): void {
  hosts.get(groupId)?.dispose();
}

// ------------------------------------------------------------------------------------------------

export class TextEditor implements Editor {
  readonly type = 'text';
  readonly path: string;
  readonly doc: Doc;
  private readonly host: TextEditorHost;
  private readonly ctx: EditorContext;
  private viewState: monaco.editor.ICodeEditorViewState | null = null;
  private pendingReveal: { line: number; col: number } | null = null;
  private modelSub: Disposable | null = null;
  private cursorSub: Disposable | null = null;
  private readonly cursorEmitter = new Emitter<void>();
  readonly onDidChangeCursor: Event<void> = this.cursorEmitter.event;
  private shown = false;
  private disposed = false;

  constructor(path: string, doc: Doc, host: TextEditorHost, ctx: EditorContext) {
    this.path = path;
    this.doc = doc;
    this.host = host;
    this.ctx = ctx;
  }

  get element(): HTMLElement { return this.host.element; }

  onShow(): void {
    if (this.disposed) return;
    const ed = this.host.editor;
    const prev = this.host.current;
    if (prev && prev !== this) prev.captureViewState();
    this.host.current = this;
    ed.setModel(this.doc.model);
    if (this.viewState) ed.restoreViewState(this.viewState);
    this.modelSub?.dispose();
    this.modelSub = this.doc.model.onDidChangeContent(() => { if (this.shown) this.ctx.pin(); });
    this.cursorSub?.dispose();
    this.cursorSub = this.host.onDidChangeCursor.event(() => { if (this.host.current === this) this.cursorEmitter.fire(); });
    this.shown = true;
    if (this.pendingReveal) { const r = this.pendingReveal; this.pendingReveal = null; this.reveal(r.line, r.col); }
    this.cursorEmitter.fire();
  }

  onHide(): void {
    this.shown = false;
    this.captureViewState();
    this.modelSub?.dispose();
    this.modelSub = null;
    this.cursorSub?.dispose();
    this.cursorSub = null;
  }

  private captureViewState(): void {
    if (this.host.current === this && this.host.editor.getModel() === this.doc.model) this.viewState = this.host.editor.saveViewState();
  }

  layout(width: number, height: number): void { this.host.layout(width, height); }

  focus(): void { if (this.host.current === this) this.host.editor.focus(); }

  isDirty(): boolean { return this.doc.dirty; }

  async save(): Promise<boolean> {
    const doc = this.doc;
    if (this.path.startsWith('untitled:')) return this.saveAs();
    return services.documents.save(doc);
  }

  async saveAs(): Promise<boolean> {
    const target = await services.documents.saveAs(this.doc);
    if (!target) return false;
    await services.editors.replacePath(this, target);
    return true;
  }

  async revert(): Promise<void> {
    if (this.path.startsWith('untitled:')) { this.doc.model.setValue(''); return; }
    await services.documents.reload(this.doc);
  }

  reveal(line: number, col = 1): void {
    if (this.host.current !== this) { this.pendingReveal = { line, col }; return; }
    const ed = this.host.editor;
    ed.setPosition({ lineNumber: line, column: col });
    ed.revealLineInCenterIfOutsideViewport(line);
    ed.focus();
  }

  getCursor(): { line: number; col: number; selectionLength: number; selectionLines: number } | null {
    if (this.host.current !== this) return null;
    const ed = this.host.editor;
    const pos = ed.getPosition();
    const sel = ed.getSelection();
    if (!pos || !sel) return null;
    const model = this.doc.model;
    const empty = sel.isEmpty();
    return {
      line: pos.lineNumber,
      col: pos.column,
      selectionLength: empty ? 0 : model.getValueInRange(sel).length,
      selectionLines: empty ? 0 : sel.endLineNumber - sel.startLineNumber + 1,
    };
  }

  getMonaco(): CodeEditor { return this.host.editor; }

  getSymbolPath(): string[] {
    // Outline provider is a stub until the language server grows document symbols.
    return [];
  }

  dispose(): void {
    if (this.disposed) return;
    this.disposed = true;
    this.captureViewState();
    this.modelSub?.dispose();
    this.cursorSub?.dispose();
    if (this.host.current === this) { this.host.current = null; this.host.editor.setModel(null); }
    this.cursorEmitter.clear();
    services.documents.release(this.doc);
  }
}

export function activateTextEditor(): void {
  registerEditor({
    id: 'text',
    label: 'Text Editor',
    match: () => 1,
    async create(path, ctx) {
      const doc = await services.documents.acquire(path);
      return new TextEditor(path, doc, ensureTextHost(ctx.groupId), ctx);
    },
  });
}
