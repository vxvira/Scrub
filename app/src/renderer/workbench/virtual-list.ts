// Fixed-row-height virtualized list: only the rows near the viewport exist in the DOM.

import { h, rafThrottle } from '../lib/dom.ts';

export interface VirtualListOptions<T> {
  rowHeight: number;
  render(item: T, index: number): HTMLElement;
  ariaLabel?: string;
  overscan?: number;
}

export class VirtualList<T> {
  readonly element: HTMLElement;
  private canvas: HTMLElement;
  private rowsEl: HTMLElement;
  private data: T[] = [];
  private opts: VirtualListOptions<T>;
  private resizeObs: ResizeObserver;
  private schedule = rafThrottle(() => this.draw());

  constructor(opts: VirtualListOptions<T>) {
    this.opts = opts;
    this.rowsEl = h('div.tree-rows');
    this.canvas = h('div.tree-canvas', null, this.rowsEl);
    this.element = h('div.tree-scroller', { role: 'list', tabindex: '0', ...(opts.ariaLabel ? { 'aria-label': opts.ariaLabel } : {}) }, this.canvas);
    this.element.addEventListener('scroll', () => this.schedule());
    this.resizeObs = new ResizeObserver(() => this.schedule());
    this.resizeObs.observe(this.element);
  }

  get items(): readonly T[] { return this.data; }

  setItems(items: T[]): void {
    this.data = items;
    this.draw();
  }

  refresh(): void { this.draw(); }

  scrollToIndex(i: number): void {
    const rh = this.opts.rowHeight;
    const top = i * rh;
    const el = this.element;
    if (top < el.scrollTop) el.scrollTop = top;
    else if (top + rh > el.scrollTop + el.clientHeight) el.scrollTop = top + rh - el.clientHeight;
  }

  private draw(): void {
    const rh = this.opts.rowHeight;
    const over = this.opts.overscan ?? 6;
    this.canvas.style.height = `${this.data.length * rh}px`;
    const top = this.element.scrollTop;
    const vh = this.element.clientHeight || 400;
    const first = Math.max(0, Math.floor(top / rh) - over);
    const last = Math.min(this.data.length, Math.ceil((top + vh) / rh) + over);
    const frag = document.createDocumentFragment();
    for (let i = first; i < last; i++) {
      const el = this.opts.render(this.data[i]!, i);
      el.style.position = 'absolute';
      el.style.top = `${i * rh}px`;
      el.style.height = `${rh}px`;
      el.style.left = '0';
      el.style.right = '0';
      frag.appendChild(el);
    }
    this.rowsEl.replaceChildren(frag);
  }

  dispose(): void {
    this.resizeObs.disconnect();
  }
}
