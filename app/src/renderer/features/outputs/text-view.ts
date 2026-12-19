// Streamed text (stdout / stderr) of a cell: monospace, ANSI stripped, long output collapsed behind "show more".

import { h } from '../../lib/dom.ts';
import type { Disposable } from '../../lib/disposable.ts';
import { collapseText, stripAnsi } from '../notebook/outputs-model.ts';
import '../styles/text.css';

export const COLLAPSE_LINES = 30;
/** Text beyond this many characters is dropped (a runaway loop must not fill the renderer's memory). */
export const MAX_CHARS = 2_000_000;

export class TextBlock implements Disposable {
  readonly element: HTMLElement;
  private readonly pre: HTMLElement;
  private readonly more: HTMLButtonElement;
  private readonly note: HTMLElement;
  private text = '';
  private expanded = false;
  private truncated = false;
  private raf = 0;
  private readonly maxLines: number;

  readonly stream: 'stdout' | 'stderr' | 'text';

  constructor(stream: 'stdout' | 'stderr' | 'text' = 'stdout', maxLines = COLLAPSE_LINES) {
    this.stream = stream;
    this.maxLines = maxLines;
    this.pre = h('pre.fx-text', { class: stream === 'stderr' ? 'stderr' : '', tabindex: '0', 'aria-label': stream === 'stderr' ? 'error output' : 'output' });
    this.more = h<HTMLButtonElement>('button.fx-text-more', { type: 'button', onclick: () => { this.expanded = !this.expanded; this.paint(); } });
    this.note = h('div.fx-text-note.fx-hidden', null, 'Output was cut after 2 million characters.');
    this.element = h('div.fx-text-block', null, this.pre, this.more, this.note);
    this.more.classList.add('fx-hidden');
  }

  get length(): number { return this.text.length; }

  append(chunk: string): void {
    if (this.truncated) return;
    let t = stripAnsi(chunk);
    if (this.text.length + t.length > MAX_CHARS) {
      t = t.slice(0, Math.max(0, MAX_CHARS - this.text.length));
      this.truncated = true;
    }
    this.text += t;
    if (!this.raf) this.raf = requestAnimationFrame(() => { this.raf = 0; this.paint(); });
  }

  setText(text: string): void {
    this.text = '';
    this.truncated = false;
    this.append(text);
  }

  private paint(): void {
    const body = this.text.replace(/\n$/, '');
    const { shown, hidden } = this.expanded ? { shown: body, hidden: 0 } : collapseText(body, this.maxLines);
    this.pre.textContent = shown;
    const total = body.split('\n').length;
    if (total > this.maxLines) {
      this.more.classList.remove('fx-hidden');
      this.more.textContent = this.expanded ? 'Show less' : `Show ${hidden.toLocaleString('en-US')} more lines`;
      this.more.setAttribute('aria-expanded', String(this.expanded));
    } else this.more.classList.add('fx-hidden');
    this.note.classList.toggle('fx-hidden', !this.truncated);
  }

  dispose(): void {
    if (this.raf) cancelAnimationFrame(this.raf);
    this.raf = 0;
    this.element.remove();
    this.text = '';
  }
}

/** `name = text` row of the value renderer. */
export function valueRow(name: string | undefined, text: string): HTMLElement {
  return h('div.fx-value', null,
    name ? h('span.fx-value-name', null, name) : null,
    name ? h('span.fx-value-eq', null, '=') : null,
    h('span.fx-value-text', null, stripAnsi(text)));
}
