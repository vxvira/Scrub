// The output area under a cell: streamed text blocks and the registered renderers (table, plot, value ...).

import { getOutputRenderer, onDidChangeOutputRenderers, type OutputRenderContext, type RunOutput } from '../../api.ts';
import { Emitter, type Disposable } from '../../lib/disposable.ts';
import { h } from '../../lib/dom.ts';
import { activeTheme } from '../common/theme.ts';
import { svc } from '../host.ts';
import { TextBlock } from '../outputs/text-view.ts';
import type { OutItem } from './outputs-model.ts';

interface Part {
  item: OutItem;
  el: HTMLElement;
  dispose(): void;
  block?: TextBlock;
}

export class CellOutputs implements Disposable {
  readonly element: HTMLElement;
  private parts: Part[] = [];
  private readonly resize = new Emitter<{ width: number; height: number }>();
  private readonly ro: ResizeObserver;
  private readonly sub: Disposable;

  constructor() {
    this.element = h('div.nb-outputs', { role: 'region', 'aria-label': 'Cell output' });
    this.ro = new ResizeObserver((entries) => {
      const r = entries[0]?.contentRect;
      if (r) this.resize.fire({ width: r.width, height: r.height });
    });
    this.ro.observe(this.element);
    // a renderer that registers late (a plugin) turns the placeholder of its outputs into the real thing
    this.sub = onDidChangeOutputRenderers(() => this.refreshUnknown());
  }

  get empty(): boolean {
    return this.parts.length === 0;
  }

  /** Replaces everything with the items of a state (after a restore or a redraw). */
  render(items: readonly OutItem[]): void {
    this.clear();
    for (const it of items) this.add(it);
  }

  /** Streamed text grew (or started): update its block. */
  text(item: OutItem): void {
    if (item.t !== 'text') return;
    let p = this.parts.find((x) => x.item === item);
    if (!p) { this.add(item); return; }
    p.block?.setText(item.text);
  }

  add(item: OutItem): void {
    if (this.parts.some((p) => p.item === item)) { if (item.t === 'text') this.text(item); return; }
    const slot = h('div.nb-out-item');
    this.element.appendChild(slot);
    let part: Part;
    if (item.t === 'text') {
      const block = new TextBlock(item.stream);
      block.setText(item.text);
      slot.appendChild(block.element);
      part = { item, el: slot, block, dispose: () => block.dispose() };
    } else {
      part = { item, el: slot, dispose: this.mount(item, slot) };
    }
    this.parts.push(part);
    this.element.classList.add('has-items');
  }

  private mount(item: Extract<OutItem, { t: 'output' }>, slot: HTMLElement): () => void {
    const out = item.output as unknown as RunOutput;
    const render = getOutputRenderer(out.kind);
    if (!render) {
      slot.appendChild(h('div.nb-out-unknown', null, `No viewer for "${out.kind}" output.`));
      slot.dataset.unknown = out.kind;
      return () => undefined;
    }
    const themeFire = new Emitter<ReturnType<typeof requireTheme>>();
    const themeSub = svc().theme.onDidChange.event((t) => themeFire.fire(t));
    const ctx: OutputRenderContext = {
      runId: item.runId ?? '',
      theme: requireTheme(),
      onDidChangeTheme: themeFire.event,
      onDidResize: this.resize.event,
    };
    let res: Disposable | void;
    try {
      res = render(out, slot, ctx);
    } catch (e) {
      slot.appendChild(h('div.nb-out-unknown.error', null, `The ${out.kind} viewer failed: ${(e as { message?: string }).message ?? String(e)}`));
    }
    return () => { themeSub.dispose(); themeFire.clear(); res?.dispose(); };
  }

  private refreshUnknown(): void {
    for (const p of this.parts) {
      if (p.item.t !== 'output' || !p.el.dataset.unknown) continue;
      if (!getOutputRenderer(p.el.dataset.unknown)) continue;
      p.el.textContent = '';
      delete p.el.dataset.unknown;
      p.dispose = this.mount(p.item, p.el);
    }
  }

  clear(): void {
    for (const p of this.parts) { try { p.dispose(); } catch { /* renderer already gone */ } p.el.remove(); }
    this.parts = [];
    this.element.textContent = '';
    this.element.classList.remove('has-items');
  }

  dispose(): void {
    this.clear();
    this.sub.dispose();
    this.ro.disconnect();
    this.resize.clear();
    this.element.remove();
  }
}

function requireTheme() {
  const t = activeTheme();
  if (!t) throw new Error('no theme');
  return t;
}
