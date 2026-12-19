// A virtualized, size-capped text log (Output panel, engine log). Only the visible lines exist in the DOM.

import '../styles/log-view.css';
import { Emitter, DisposableStore } from '../lib/disposable.ts';
import { h } from '../lib/dom.ts';

export type LogKind = 'stdout' | 'stderr' | 'info' | 'error' | 'header' | 'ok';

export interface LogLine {
  text: string;
  kind: LogKind;
}

const ANSI = /\x1b\[[0-9;?]*[A-Za-z]/g;

/** Line storage with a character budget; trims the oldest lines first. */
export class LogModel {
  lines: LogLine[] = [];
  readonly onDidChange = new Emitter<void>();
  private chars = 0;
  /** True while the last line has no newline yet (stream continues). */
  private open = false;
  private openKind: LogKind = 'stdout';
  /** Count of lines trimmed from the head since the start (for scroll anchoring). */
  trimmed = 0;

  private readonly maxChars: number;

  constructor(maxChars = 2 * 1024 * 1024) {
    this.maxChars = maxChars;
  }

  append(text: string, kind: LogKind = 'stdout'): void {
    if (!text) return;
    const clean = text.replace(ANSI, '').replace(/\r\n/g, '\n').replace(/\r/g, '\n');
    const parts = clean.split('\n');
    if (this.open && this.openKind !== kind) this.open = false;
    let i = 0;
    if (this.open) {
      const tail = this.lines[this.lines.length - 1]!;
      tail.text += parts[0]!;
      this.chars += parts[0]!.length;
      i = 1;
      if (parts.length === 1) { this.onDidChange.fire(); return; }
      this.open = false;
    }
    for (; i < parts.length; i++) {
      const part = parts[i]!;
      const isLast = i === parts.length - 1;
      if (isLast && part === '') break; // the text ended with a newline
      this.lines.push({ text: part, kind });
      this.chars += part.length + 1;
      if (isLast) { this.open = true; this.openKind = kind; }
    }
    this.trim();
    this.onDidChange.fire();
  }

  appendLine(text: string, kind: LogKind = 'info'): void {
    if (this.open) this.open = false;
    this.append(text + '\n', kind);
  }

  clear(): void {
    this.lines = [];
    this.chars = 0;
    this.open = false;
    this.trimmed = 0;
    this.onDidChange.fire();
  }

  private trim(): void {
    if (this.chars <= this.maxChars) return;
    let drop = 0;
    while (this.chars > this.maxChars * 0.85 && drop < this.lines.length - 1) {
      this.chars -= this.lines[drop]!.text.length + 1;
      drop++;
    }
    this.lines.splice(0, drop);
    this.trimmed += drop;
  }
}

const LINE_HEIGHT = 18;
const OVERSCAN = 20;
const LOCATION = /^\s*(.*?\.[A-Za-z0-9]+):(\d+)(?::(\d+))?[:\s]/;

export interface LogViewOptions {
  /** Called when a line looks like `path:line:col: message`. */
  onLocation?(path: string, line: number, col: number): void;
}

export class LogView {
  readonly element: HTMLElement;
  private readonly scroller: HTMLElement;
  private readonly spacer: HTMLElement;
  private readonly win: HTMLElement;
  private model: LogModel | null = null;
  private readonly store = new DisposableStore();
  private follow = true;
  private pending = false;
  private lastTrimmed = 0;

  private readonly opts: LogViewOptions;

  constructor(opts: LogViewOptions = {}) {
    this.opts = opts;
    this.win = h('div.log-window');
    this.spacer = h('div.log-spacer');
    this.scroller = h('div.log-scroller', { tabindex: '0', role: 'log', 'aria-live': 'off' }, this.spacer, this.win);
    this.element = h('div.log-view', null, this.scroller);
    this.scroller.addEventListener('scroll', () => {
      const atBottom = this.scroller.scrollTop + this.scroller.clientHeight >= this.scroller.scrollHeight - 4;
      this.follow = atBottom;
      this.schedule();
    });
    this.scroller.addEventListener('click', (e) => {
      const row = (e.target as HTMLElement).closest<HTMLElement>('.log-line');
      if (!row || !this.opts.onLocation) return;
      const m = LOCATION.exec(row.textContent ?? '');
      if (m) this.opts.onLocation(m[1]!, Number(m[2]), Number(m[3] ?? 1));
    });
  }

  attach(model: LogModel | null): void {
    this.store.clear();
    this.model = model;
    if (model) {
      this.lastTrimmed = model.trimmed;
      this.store.add(model.onDidChange.event(() => this.schedule()));
    }
    this.follow = true;
    this.schedule();
  }

  layout(): void {
    this.schedule();
  }

  scrollToEnd(): void {
    this.follow = true;
    this.schedule();
  }

  private schedule(): void {
    if (this.pending) return;
    this.pending = true;
    requestAnimationFrame(() => { this.pending = false; this.render(); });
  }

  private render(): void {
    const lines = this.model?.lines ?? [];
    this.spacer.style.height = `${lines.length * LINE_HEIGHT}px`;
    if (this.model && this.model.trimmed !== this.lastTrimmed) this.lastTrimmed = this.model.trimmed;
    if (this.follow) this.scroller.scrollTop = this.scroller.scrollHeight;
    const top = this.scroller.scrollTop;
    const first = Math.max(0, Math.floor(top / LINE_HEIGHT) - OVERSCAN);
    const count = Math.ceil(this.scroller.clientHeight / LINE_HEIGHT) + OVERSCAN * 2;
    const last = Math.min(lines.length, first + count);
    this.win.style.transform = `translateY(${first * LINE_HEIGHT}px)`;
    const frag = document.createDocumentFragment();
    for (let i = first; i < last; i++) {
      const l = lines[i]!;
      const link = this.opts.onLocation && LOCATION.test(l.text) ? '.link' : '';
      const el = h(`div.log-line.${l.kind}${link}`);
      el.textContent = l.text === '' ? '\u200b' : l.text;
      frag.appendChild(el);
    }
    this.win.replaceChildren(frag);
  }

  dispose(): void {
    this.store.dispose();
  }
}
