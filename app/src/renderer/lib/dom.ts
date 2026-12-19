// DOM helpers: a hyperscript-style element builder, codicon helper and listener utilities.

import { toDisposable, type Disposable } from './disposable.ts';

export type Child = Node | string | number | null | undefined | false | Child[];

export interface Props {
  class?: string;
  style?: string | Partial<CSSStyleDeclaration>;
  dataset?: Record<string, string>;
  /** `onclick`, `onkeydown` ... are added as event listeners. */
  [key: string]: unknown;
}

/**
 * h('div.tab.active#id', { title: 'x', onclick: fn }, child, ...). The tag may carry classes and an id.
 * Falsy children are skipped; arrays are flattened.
 */
export function h<T extends HTMLElement = HTMLElement>(selector: string, props?: Props | null, ...children: Child[]): T {
  const m = /^([a-zA-Z][\w-]*)((?:[.#][\w-]+)*)$/.exec(selector);
  const tag = m ? m[1]! : 'div';
  const el = document.createElement(tag);
  if (m && m[2]) {
    for (const part of m[2].match(/[.#][\w-]+/g) ?? []) {
      if (part[0] === '.') el.classList.add(part.slice(1));
      else el.id = part.slice(1);
    }
  }
  if (props) {
    for (const [k, v] of Object.entries(props)) {
      if (v === undefined || v === null || v === false) continue;
      if (k === 'class') el.classList.add(...String(v).split(/\s+/).filter(Boolean));
      else if (k === 'style') {
        if (typeof v === 'string') el.style.cssText = v;
        else Object.assign(el.style, v);
      } else if (k === 'dataset') Object.assign(el.dataset, v as Record<string, string>);
      else if (k.startsWith('on') && typeof v === 'function') el.addEventListener(k.slice(2), v as EventListener);
      else if (v === true) el.setAttribute(k, '');
      else el.setAttribute(k, String(v));
    }
  }
  append(el, children);
  return el as T;
}

export function append(parent: Node, children: Child[]): void {
  for (const c of children) {
    if (c === null || c === undefined || c === false) continue;
    if (Array.isArray(c)) append(parent, c);
    else parent.appendChild(typeof c === 'object' ? c : document.createTextNode(String(c)));
  }
}

export function clear(el: Node): void {
  while (el.firstChild) el.removeChild(el.firstChild);
}

/** `<span class="codicon codicon-name">`. Pass a name without the `codicon-` prefix. */
export function icon(name: string, extra = ''): HTMLSpanElement {
  const s = document.createElement('span');
  s.className = `codicon codicon-${name}${extra ? ' ' + extra : ''}`;
  s.setAttribute('aria-hidden', 'true');
  return s;
}

export function listen<K extends keyof HTMLElementEventMap>(el: EventTarget, type: K, handler: (e: HTMLElementEventMap[K]) => void, opts?: boolean | AddEventListenerOptions): Disposable;
export function listen(el: EventTarget, type: string, handler: (e: any) => void, opts?: boolean | AddEventListenerOptions): Disposable;
export function listen(el: EventTarget, type: string, handler: (e: any) => void, opts?: boolean | AddEventListenerOptions): Disposable {
  el.addEventListener(type, handler, opts);
  return toDisposable(() => el.removeEventListener(type, handler, opts));
}

export function setClass(el: Element, cls: string, on: boolean): void {
  el.classList.toggle(cls, on);
}

export function show(el: HTMLElement, visible: boolean): void {
  el.style.display = visible ? '' : 'none';
}

/** Text with the matched positions wrapped in <b class="hl">. */
export function highlighted(text: string, positions: readonly number[]): DocumentFragment {
  const frag = document.createDocumentFragment();
  if (positions.length === 0) {
    frag.append(text);
    return frag;
  }
  const set = new Set(positions);
  let run = '';
  let inMatch = false;
  const flush = () => {
    if (!run) return;
    if (inMatch) {
      const b = document.createElement('b');
      b.className = 'hl';
      b.textContent = run;
      frag.append(b);
    } else frag.append(run);
    run = '';
  };
  for (let i = 0; i < text.length; i++) {
    const hit = set.has(i);
    if (hit !== inMatch) { flush(); inMatch = hit; }
    run += text[i];
  }
  flush();
  return frag;
}

export function isInside(el: Element | null, container: Element): boolean {
  return !!el && container.contains(el);
}

export function px(n: number): string {
  return `${Math.round(n)}px`;
}

/** Runs `fn` at most once per animation frame. */
export function rafThrottle(fn: () => void): () => void {
  let queued = false;
  return () => {
    if (queued) return;
    queued = true;
    requestAnimationFrame(() => { queued = false; fn(); });
  };
}

export function debounce<A extends unknown[]>(fn: (...a: A) => void, ms: number): ((...a: A) => void) & { cancel(): void } {
  let t: number | undefined;
  const wrapped = (...a: A) => {
    if (t !== undefined) window.clearTimeout(t);
    t = window.setTimeout(() => { t = undefined; fn(...a); }, ms);
  };
  wrapped.cancel = () => { if (t !== undefined) { window.clearTimeout(t); t = undefined; } };
  return wrapped;
}
