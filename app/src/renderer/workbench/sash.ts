// Draggable splitter between two regions.

import { h } from '../lib/dom.ts';

export interface SashOptions {
  orientation: 'vertical' | 'horizontal';
  /** Called with the pointer position delta (px) since the drag started. */
  onDrag(delta: number): void;
  onStart?(): void;
  onEnd?(): void;
  onReset?(): void;
}

/** `vertical` = a vertical bar dragged left/right; `horizontal` = a horizontal bar dragged up/down. */
export function createSash(o: SashOptions): HTMLElement {
  const el = h(`div.sash.${o.orientation}`, { role: 'separator', 'aria-orientation': o.orientation === 'vertical' ? 'vertical' : 'horizontal' });
  el.addEventListener('pointerdown', (e: PointerEvent) => {
    if (e.button !== 0) return;
    e.preventDefault();
    const start = o.orientation === 'vertical' ? e.clientX : e.clientY;
    el.setPointerCapture(e.pointerId);
    el.classList.add('active');
    document.body.classList.add(o.orientation === 'vertical' ? 'resizing-col' : 'resizing-row');
    o.onStart?.();
    const move = (ev: PointerEvent) => o.onDrag((o.orientation === 'vertical' ? ev.clientX : ev.clientY) - start);
    const up = (ev: PointerEvent) => {
      el.releasePointerCapture(ev.pointerId);
      el.removeEventListener('pointermove', move);
      el.removeEventListener('pointerup', up);
      el.removeEventListener('pointercancel', up);
      el.classList.remove('active');
      document.body.classList.remove('resizing-col', 'resizing-row');
      o.onEnd?.();
    };
    el.addEventListener('pointermove', move);
    el.addEventListener('pointerup', up);
    el.addEventListener('pointercancel', up);
  });
  if (o.onReset) el.addEventListener('dblclick', () => o.onReset!());
  return el;
}
