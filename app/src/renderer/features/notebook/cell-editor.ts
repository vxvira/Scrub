// The input of one cell: a static highlighted copy of its text while the cell is idle, a Monaco editor while it is in
// use. Monaco editors come from a small pool (see live-pool.ts) so a 300 cell notebook does not hold 300 editors.

import type { Disposable } from '../../lib/disposable.ts';
import { h } from '../../lib/dom.ts';
import { colorizeHtml, LANG_SCRUB, monaco, type CodeEditor, type TextModel } from '../common/monaco.ts';
import { svc } from '../host.ts';
import type { Diag } from './outputs-model.ts';
import type { Evictable, LivePool } from './live-pool.ts';

export type CellAction = 'exit' | 'run' | 'runAdvance' | 'runInsert' | 'up' | 'down';

export interface CellEditorHooks {
  /** The user typed. */
  onText(text: string): void;
  onFocusChange(focused: boolean): void;
  onAction(action: CellAction): void;
  /** Split the cell at this character offset. */
  onSplit(offset: number): void;
  /** The input area changed its height (live editor content grew). */
  onHeight(): void;
}

export interface FontSettings {
  family: string;
  size: number;
  lineHeight: number;
}

export function fontSettings(): FontSettings {
  const s = svc();
  const size = Number(s.storage.get<number | null>('pref.fontSize', null) ?? s.config.get('ui.font_size', 14)) || 14;
  const f = String(s.config.get('ui.font', 'Cascadia Code'));
  const family = f.includes(',') ? f : `'${f}', Consolas, 'Courier New', monospace`;
  return { family, size, lineHeight: Math.round(size * 1.5) };
}

const MAX_HEIGHT = 1400;
const PAD = 6;

function markerOf(d: Diag): monaco.editor.IMarkerData {
  return {
    severity: d.severity === 'error' ? monaco.MarkerSeverity.Error : d.severity === 'warning' ? monaco.MarkerSeverity.Warning : monaco.MarkerSeverity.Info,
    startLineNumber: d.line, startColumn: d.col, endLineNumber: d.endLine || d.line, endColumn: Math.max(d.endCol || d.col + 1, d.col + 1),
    message: d.hint ? `${d.message}\n${d.hint}` : d.message,
    code: d.code, source: 'scrub',
  };
}

interface Live {
  editor: CodeEditor;
  model: TextModel;
  subs: Disposable[];
  host: HTMLElement;
}

let modelCounter = 0;

export class CellEditor implements Evictable, Disposable {
  readonly element: HTMLElement;
  private readonly stat: HTMLPreElement;
  private readonly code: HTMLElement;
  private live: Live | null = null;
  private text: string;
  private lang: string;
  private focused = false;
  private suppress = false;
  private markers: Diag[] = [];
  private lastOffset = 0;
  private colorSeq = 0;
  private colored = '';
  private font: FontSettings;
  private readonly hooks: CellEditorHooks;
  private readonly pool: LivePool<CellEditor>;
  private disposed = false;
  private width = 0;

  constructor(text: string, lang: string, hooks: CellEditorHooks, pool: LivePool<CellEditor>) {
    this.text = text;
    this.lang = lang;
    this.hooks = hooks;
    this.pool = pool;
    this.font = fontSettings();
    this.code = h('code');
    this.stat = h<HTMLPreElement>('pre.nb-static', { tabindex: '-1', 'aria-hidden': 'true' }, this.code);
    this.element = h('div.nb-editor', null, this.stat);
    this.stat.addEventListener('mousedown', (e) => {
      if (e.button !== 0) return;
      e.preventDefault();
      this.upgrade({ focus: true, at: { x: e.clientX, y: e.clientY } });
    });
    this.paintStatic();
    this.applyFont();
  }

  // ------------------------------------------------------------------ Evictable

  get pinned(): boolean {
    return this.focused;
  }

  get isLive(): boolean {
    return this.live !== null;
  }

  get hasFocus(): boolean {
    return this.focused;
  }

  downgrade(): void {
    const l = this.live;
    if (!l) return;
    this.lastOffset = this.offset();
    this.live = null;
    this.focused = false;
    for (const s of l.subs) s.dispose();
    l.editor.dispose();
    monaco.editor.setModelMarkers(l.model, 'scrub-cell', []);
    l.model.dispose();
    l.host.remove();
    this.element.style.height = '';
    this.stat.classList.remove('fx-hidden');
    this.paintStatic();
  }

  // ------------------------------------------------------------------ static view

  private paintStatic(): void {
    const text = this.text;
    this.code.textContent = text === '' ? '\u200b' : text;
    this.colored = '';
    const seq = ++this.colorSeq;
    if (text === '' || this.lang === 'markdown') return;
    void colorizeHtml(text, this.lang).then((html) => {
      if (this.disposed || seq !== this.colorSeq || this.live) return;
      this.code.innerHTML = html;
      this.colored = text;
    });
  }

  // ------------------------------------------------------------------ live editor

  /** Creates the Monaco editor (taking a slot of the pool). */
  upgrade(opts: { focus?: boolean; at?: { x: number; y: number } } = {}): void {
    if (this.disposed) return;
    if (!this.live) this.createLive();
    this.pool.touch(this);
    const l = this.live;
    if (!l) return;
    if (opts.focus) {
      l.editor.focus();
      if (opts.at) {
        // the layout is applied synchronously by createLive; the target lookup needs it
        const t = l.editor.getTargetAtClientPoint(opts.at.x, opts.at.y);
        if (t?.position) l.editor.setPosition(t.position);
      }
    }
  }

  private createLive(): void {
    const model = monaco.editor.createModel(this.text, this.lang, monaco.Uri.parse(`inmemory://scrub-cell/${++modelCounter}`));
    const host = h('div.nb-monaco');
    this.element.appendChild(host);
    const f = this.font;
    const editor = monaco.editor.create(host, {
      model,
      automaticLayout: false,
      fontFamily: f.family, fontSize: f.size, lineHeight: f.lineHeight,
      minimap: { enabled: false },
      scrollBeyondLastLine: false,
      lineNumbers: 'on', lineNumbersMinChars: 3, glyphMargin: false, folding: false, lineDecorationsWidth: 6,
      overviewRulerLanes: 0, hideCursorInOverviewRuler: true, overviewRulerBorder: false,
      renderLineHighlight: 'none',
      scrollbar: { vertical: 'hidden', horizontal: 'auto', alwaysConsumeMouseWheel: false, useShadows: false, horizontalScrollbarSize: 8 },
      padding: { top: PAD, bottom: PAD },
      fixedOverflowWidgets: true,
      wordWrap: svc().config.get('ui.word_wrap', false) ? 'on' : 'off',
      renderWhitespace: 'selection',
      bracketPairColorization: { enabled: true },
      stickyScroll: { enabled: false },
      contextmenu: true,
      occurrencesHighlight: 'off',
      tabSize: 4,
      accessibilitySupport: 'auto',
    });
    const subs: Disposable[] = [];
    const live: Live = { editor, model, subs, host };
    this.live = live;
    this.stat.classList.add('fx-hidden');

    subs.push(model.onDidChangeContent(() => {
      if (this.suppress) return;
      this.text = model.getValue();
      this.hooks.onText(this.text);
    }));
    subs.push(editor.onDidContentSizeChange(() => this.fit()));
    subs.push(editor.onDidFocusEditorWidget(() => { this.focused = true; this.hooks.onFocusChange(true); }));
    subs.push(editor.onDidBlurEditorWidget(() => {
      this.focused = false;
      this.lastOffset = this.offset();
      this.hooks.onFocusChange(false);
    }));
    subs.push(editor.onKeyDown((e) => this.onKey(e)));
    const ro = new ResizeObserver(() => {
      const w = this.element.clientWidth;
      if (w !== this.width) { this.width = w; this.fit(); }
    });
    ro.observe(this.element);
    subs.push({ dispose: () => ro.disconnect() });

    const when = '!suggestWidgetVisible && !findWidgetVisible && !parameterHintsVisible && !inSnippetMode && !renameInputVisible';
    editor.addCommand(monaco.KeyCode.Escape, () => this.hooks.onAction('exit'), when);
    editor.addCommand(monaco.KeyMod.Alt | monaco.KeyCode.Enter, () => this.hooks.onAction('runInsert'));
    editor.addCommand(monaco.KeyMod.CtrlCmd | monaco.KeyCode.Enter, () => this.hooks.onAction('run'));
    editor.addCommand(monaco.KeyMod.Shift | monaco.KeyCode.Enter, () => this.hooks.onAction('runAdvance'));
    editor.addAction({
      id: 'scrub.cell.split', label: 'Split Cell at Cursor', contextMenuGroupId: '9_cutcopypaste', contextMenuOrder: 9,
      keybindings: [monaco.KeyMod.CtrlCmd | monaco.KeyMod.Shift | monaco.KeyCode.Minus],
      run: () => this.hooks.onSplit(this.offset()),
    });

    if (this.markers.length) this.setMarkers(this.markers);
    this.width = this.element.clientWidth;
    this.fit();
    const pos = model.getPositionAt(Math.min(this.lastOffset, model.getValueLength()));
    editor.setPosition(pos);
  }

  private onKey(e: monaco.IKeyboardEvent): void {
    const l = this.live;
    if (!l || e.ctrlKey || e.metaKey || e.altKey || e.shiftKey) return;
    const up = e.keyCode === monaco.KeyCode.UpArrow;
    const down = e.keyCode === monaco.KeyCode.DownArrow;
    if (!up && !down) return;
    const dom = l.editor.getDomNode();
    if (dom?.querySelector('.suggest-widget.visible, .parameter-hints-widget.visible')) return;
    const pos = l.editor.getPosition();
    if (!pos) return;
    const sel = l.editor.getSelection();
    if (sel && !sel.isEmpty()) return;
    // at the first/last visual line the arrow leaves the cell (wrapped lines move inside it first)
    const lastLine = l.model.getLineCount();
    if (up && pos.lineNumber === 1 && l.editor.getScrolledVisiblePosition(pos)?.top! <= PAD + 2) {
      e.preventDefault(); e.stopPropagation(); this.hooks.onAction('up');
    } else if (down && pos.lineNumber === lastLine && l.model.getLineMaxColumn(lastLine) >= pos.column) {
      const vis = l.editor.getScrolledVisiblePosition(pos);
      const total = l.editor.getContentHeight();
      if (vis && vis.top + vis.height >= total - PAD - 2) { e.preventDefault(); e.stopPropagation(); this.hooks.onAction('down'); }
    }
  }

  private fit(): void {
    const l = this.live;
    if (!l) return;
    const height = Math.min(MAX_HEIGHT, Math.max(this.font.lineHeight + 2 * PAD, l.editor.getContentHeight()));
    const w = this.element.clientWidth;
    l.host.style.height = `${height}px`;
    l.editor.layout({ width: Math.max(50, w), height });
    this.hooks.onHeight();
  }

  // ------------------------------------------------------------------ API used by the cell

  /** Text changed from outside (undo, split, merge, reload). */
  setText(text: string): void {
    if (text === this.text) return;
    this.text = text;
    const l = this.live;
    if (l) {
      this.suppress = true;
      try { l.model.setValue(text); } finally { this.suppress = false; }
    } else {
      this.paintStatic();
    }
  }

  getText(): string {
    return this.text;
  }

  setLanguage(lang: string): void {
    if (lang === this.lang) return;
    this.lang = lang;
    if (this.live) monaco.editor.setModelLanguage(this.live.model, lang);
    else this.paintStatic();
  }

  setMarkers(diags: readonly Diag[]): void {
    this.markers = [...diags];
    if (this.live) monaco.editor.setModelMarkers(this.live.model, 'scrub-cell', this.markers.map(markerOf));
  }

  applyFont(): void {
    this.font = fontSettings();
    const st = this.element.style;
    st.setProperty('--nb-font', this.font.family);
    st.setProperty('--nb-font-size', `${this.font.size}px`);
    st.setProperty('--nb-line-height', `${this.font.lineHeight}px`);
    if (this.live) {
      this.live.editor.updateOptions({ fontFamily: this.font.family, fontSize: this.font.size, lineHeight: this.font.lineHeight });
      this.fit();
    }
  }

  focus(atEnd = false): void {
    if (atEnd) this.lastOffset = this.text.length;
    this.upgrade({ focus: true });
  }

  blur(): void {
    const l = this.live;
    if (l && this.focused) (document.activeElement as HTMLElement | null)?.blur();
  }

  /** Caret as a character offset (the last known one when the editor is not live). */
  offset(): number {
    const l = this.live;
    if (!l) return this.lastOffset;
    const p = l.editor.getPosition();
    return p ? l.model.getOffsetAt(p) : this.lastOffset;
  }

  setCursor(line: number, col: number): void {
    this.upgrade({ focus: true });
    this.live?.editor.setPosition({ lineNumber: line, column: col });
    this.live?.editor.revealPositionInCenterIfOutsideViewport({ lineNumber: line, column: col });
  }

  /** The Monaco editor, when live (word under the cursor, tests). */
  editor(): CodeEditor | null {
    return this.live?.editor ?? null;
  }

  dispose(): void {
    if (this.disposed) return;
    this.pool.drop(this);
    this.downgrade();
    this.disposed = true;
    this.element.remove();
  }
}

export const CELL_LANG = { code: LANG_SCRUB, markdown: 'markdown' } as const;
