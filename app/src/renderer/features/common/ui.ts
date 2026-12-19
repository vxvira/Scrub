// Small DOM widgets used across the features. Colors come from CSS variables in the feature stylesheets.

import { h, icon } from '../../lib/dom.ts';

export interface BtnOpts {
  icon?: string;
  label?: string;
  title?: string;
  primary?: boolean;
  disabled?: boolean;
  class?: string;
  onclick?: (e: MouseEvent) => void;
}

/** A real <button> (keyboard accessible) with an optional codicon and text. */
export function button(o: BtnOpts): HTMLButtonElement {
  const el = h<HTMLButtonElement>('button.fx-btn', {
    type: 'button',
    ...(o.title ? { title: o.title, 'aria-label': o.title } : o.label ? { 'aria-label': o.label } : {}),
    ...(o.disabled ? { disabled: true } : {}),
    ...(o.onclick ? { onclick: o.onclick } : {}),
  }, o.icon ? icon(o.icon) : null, o.label ? h('span.fx-btn-label', null, o.label) : null);
  if (o.primary) el.classList.add('primary');
  if (!o.label) el.classList.add('icon-only');
  if (o.class) el.classList.add(...o.class.split(' '));
  return el;
}

export function copyText(text: string): Promise<void> {
  return navigator.clipboard.writeText(text).catch(() => {
    const ta = h<HTMLTextAreaElement>('textarea', { style: 'position:fixed;opacity:0' });
    ta.value = text;
    document.body.appendChild(ta);
    ta.select();
    document.execCommand('copy');
    ta.remove();
  });
}

export function fmtMs(ms: number): string {
  if (!Number.isFinite(ms)) return '';
  if (ms < 1000) return `${Math.round(ms)} ms`;
  if (ms < 60000) return `${(ms / 1000).toFixed(ms < 10000 ? 2 : 1)} s`;
  return `${Math.floor(ms / 60000)} min ${Math.round((ms % 60000) / 1000)} s`;
}

export function fmtCount(n: number): string {
  return Number.isFinite(n) ? n.toLocaleString('en-US') : '';
}

/** Moves roving focus between `items` with the arrow keys / Home / End. */
export function rovingKeys(e: KeyboardEvent, items: HTMLElement[], vertical = true): boolean {
  const i = items.indexOf(document.activeElement as HTMLElement);
  const next = vertical ? 'ArrowDown' : 'ArrowRight';
  const prev = vertical ? 'ArrowUp' : 'ArrowLeft';
  let to = -1;
  if (e.key === next) to = Math.min(items.length - 1, i + 1);
  else if (e.key === prev) to = Math.max(0, i - 1);
  else if (e.key === 'Home') to = 0;
  else if (e.key === 'End') to = items.length - 1;
  if (to < 0 || !items[to]) return false;
  e.preventDefault();
  items[to]!.focus();
  return true;
}
