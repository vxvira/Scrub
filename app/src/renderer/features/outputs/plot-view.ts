// Interactive plot: loads a plot.json, builds the scene with the chart engine and paints it on a canvas. Supports
// pan, wheel zoom, box zoom, double-click reset, hover crosshair with tooltip, legend toggles and PNG export.
// Geometry and zoom math: plot-model.ts. Painting: plot-draw.ts.

import { loadPlotData } from '../../../lib/charts/data.ts';
import { extentOf, fetchWindow, planWindowed, type RangeReader, type WinLayer } from '../../../lib/charts/windowed.ts';
import { services } from '../../api.ts';
import { preparePlot, type LayerInput, type PreparedPlot } from '../../../lib/charts/prepare.ts';
import { invertScale, sceneFromPrepared } from '../../../lib/charts/scene.ts';
import type { AxisScene, ChartTheme, PlotJson, Scene, Viewport } from '../../../lib/charts/types.ts';
import { DisposableStore, type Disposable } from '../../lib/disposable.ts';
import { h } from '../../lib/dom.ts';
import type { ResolvedTheme } from '../../theme/resolve.ts';
import { readBytes, readJson } from '../common/files.ts';
import { chartTheme } from '../common/theme.ts';
import { button } from '../common/ui.ts';
import { chartDef } from './chart-defs.ts';
import { drawScene, makeMeasure } from './plot-draw.ts';
import { collectHover } from './plot-hover.ts';
import {
  MIN_BOX_PX, clampDomain, columnPath, emptyView, imageFileName, isZoomed, panDomain, pixelsToDomain,
  resetView, toggleLayer, wheelFactor, zoomDomain, type Domain, type ViewState,
} from './plot-model.ts';
import '../styles/base.css';
import '../styles/plot.css';

export interface PlotViewOptions {
  theme?: ResolvedTheme | null;
  onTitle?: (title: string) => void;
  onError?: (message: string) => void;
}

type Mode = 'pan' | 'box';

interface Drag {
  kind: 'pan' | 'box';
  x0: number;
  y0: number;
  panel: number;
  xDomain: Domain;
  yDomains: Map<string, Domain>;
  scene: Scene;
  moved: boolean;
}

function axisSpan(a: AxisScene): Domain {
  return a.kind === 'log' ? [Math.log10(a.domain[0]), Math.log10(a.domain[1])] : [a.domain[0], a.domain[1]];
}

function fromAxisSpace(a: AxisScene, d: Domain): Domain {
  return a.kind === 'log' ? [Math.pow(10, d[0]), Math.pow(10, d[1])] : d;
}

function toAxisSpace(a: AxisScene, v: number): number {
  return a.kind === 'log' ? Math.log10(v) : v;
}

/** State of a plot whose big layers are read window by window (see lib/charts/windowed.ts). */
interface WindowState {
  layers: Map<number, WinLayer>;
  extent: [number, number];
  covered: { d0: number; d1: number; span: number; width: number } | null;
  token: number;
  timer: ReturnType<typeof setTimeout> | null;
}

const fileReader: RangeReader = {
  size: async (f) => (await window.scrub.fs.stat(f)).size,
  read: (f, offset, length) => window.scrub.fs.readFile(f, null, { limit: length, offset }),
};

export class PlotView implements Disposable {
  readonly element: HTMLElement;
  private readonly store = new DisposableStore();
  private readonly stage: HTMLElement;
  private readonly canvas: HTMLCanvasElement;
  private readonly overlay: HTMLCanvasElement;
  private readonly tip: HTMLElement;
  private readonly msg: HTMLElement;
  private readonly modeBtn: HTMLButtonElement;
  private readonly resetBtn: HTMLButtonElement;
  private readonly kbLegend: HTMLElement;
  private readonly file: string;
  private readonly opts: PlotViewOptions;
  private plot: PlotJson | null = null;
  private inputs: LayerInput[] = [];
  private prepared: PreparedPlot | null = null;
  private theme: ChartTheme;
  private measure: (t: string, s: number) => number;
  private view: ViewState = emptyView();
  private scene: Scene | null = null;
  private width = 0;
  private height = 0;
  private dpr = 1;
  private mode: Mode = 'pan';
  private drag: Drag | null = null;
  private hover: { x: number; y: number } | null = null;
  private raf = 0;
  private disposed = false;
  private title = '';
  private win: WindowState | null = null;

  constructor(file: string, opts: PlotViewOptions = {}) {
    this.file = file;
    this.opts = opts;
    this.theme = chartTheme(opts.theme);
    this.measure = makeMeasure(this.theme);
    this.canvas = h<HTMLCanvasElement>('canvas', { 'aria-hidden': 'true' });
    this.overlay = h<HTMLCanvasElement>('canvas', { 'aria-hidden': 'true' });
    this.tip = h('div.fx-plot-tip.fx-hidden', { role: 'tooltip' });
    this.msg = h('div.fx-plot-msg', null, 'Loading plot...');
    this.kbLegend = h('div.fx-sr');
    this.stage = h('div.fx-plot-stage', {
      tabindex: '0', role: 'img', 'aria-label': 'Plot. Plus and minus zoom, arrow keys pan, 0 resets the view.',
    }, this.canvas, this.overlay, this.tip, this.msg, this.kbLegend);
    this.modeBtn = button({ icon: 'move', title: 'Drag mode: pan. Click to switch to box zoom (Shift+drag always draws a zoom box)', onclick: () => this.setMode(this.mode === 'pan' ? 'box' : 'pan') });
    this.resetBtn = button({ icon: 'screen-normal', title: 'Reset zoom (double-click)', onclick: () => this.reset() });
    this.resetBtn.disabled = true;
    const bar = h('div.fx-toolbar', null,
      this.modeBtn, this.resetBtn,
      button({ icon: 'save', label: 'PNG', title: 'Save the plot as a PNG image', onclick: () => void this.savePng() }),
      h('span.fx-spacer'),
      h('span.fx-plot-hint', null, 'Wheel zooms, drag pans, Shift+drag zooms to a box, double-click resets'),
    );
    this.element = h('div.fx-plot', null, bar, this.stage);

    const ro = new ResizeObserver(() => this.resizeToStage());
    ro.observe(this.stage);
    this.store.addFn(() => ro.disconnect());
    this.bind();
  }

  // ------------------------------------------------------------------ loading

  async load(): Promise<void> {
    try {
      const plot = await readJson<PlotJson>(this.file);
      const threshold = services.config.get<number>('plots.window_rows', 100_000);
      const plan = await planWindowed(plot, threshold, (f) => columnPath(this.file, f), fileReader);
      // layers with millions of rows are read window by window; the rest load whole
      const eager = plan.size ? { ...plot, layers: (plot.layers ?? []).filter((_, i) => !plan.has(i)) } : plot;
      const loaded = await loadPlotData(eager, async (f) => readBytes(columnPath(this.file, f)));
      let extent: [number, number] = [Infinity, -Infinity];
      for (const wl of plan.values()) {
        const [a, b] = await extentOf(fileReader, wl);
        extent = [Math.min(extent[0], a), Math.max(extent[1], b)];
      }
      const inputs: LayerInput[] = [];
      let nextEager = 0;
      const nLayers = (plot.layers ?? []).length;
      for (let i = 0; i < nLayers; i++) {
        const wl = plan.get(i);
        const layer = plot.layers[i]!;
        if (wl) {
          const first = await fetchWindow(fileReader, wl, extent[0], extent[1], Math.max(400, this.width || 1000));
          const def = await chartDef(layer.type || plot.type);
          inputs.push({ def, data: first.data, options: { ...(layer.options ?? {}) }, ...(layer.title ? { title: layer.title } : {}) });
          continue;
        }
        const l = loaded[nextEager++]!;
        const def = await chartDef(l.type || plot.type);
        inputs.push({ def, data: l.data, options: l.options, ...(l.title ? { title: l.title } : {}) });
      }
      this.win = plan.size ? { layers: plan, extent, covered: { d0: extent[0], d1: extent[1], span: extent[1] - extent[0], width: Math.max(400, this.width || 1000) }, token: 0, timer: null } : null;
      if (this.disposed) return;
      if (inputs.length === 0) throw new Error('the plot has no layers');
      this.plot = plot;
      this.inputs = inputs;
      this.title = plot.title ?? (typeof plot.options?.plot_title === 'string' ? plot.options.plot_title : '');
      this.opts.onTitle?.(this.title);
      this.prepare();
      this.msg.classList.add('fx-hidden');
      this.resizeToStage();
      // The stage was usually measured before the data arrived (render() skipped it), and an unchanged size schedules nothing.
      this.schedule();
    } catch (e) {
      if (this.disposed) return;
      const text = (e as { message?: string }).message ?? String(e);
      this.msg.textContent = `Cannot show this plot: ${text}`;
      this.msg.classList.add('error');
      this.msg.classList.remove('fx-hidden');
      this.opts.onError?.(text);
    }
  }

  private prepare(): void {
    if (!this.plot) return;
    this.prepared = preparePlot(this.inputs, { ...(this.plot.options ?? {}) }, this.theme, this.title);
    if (this.prepared.warnings.length) this.opts.onError?.(this.prepared.warnings[0]!);
    this.rebuildKeyboardLegend();
  }

  setTheme(theme: ResolvedTheme | null): void {
    this.theme = chartTheme(theme);
    this.measure = makeMeasure(this.theme);
    if (this.plot) {
      try { this.prepare(); } catch (e) { this.opts.onError?.((e as Error).message); }
      this.schedule();
    }
  }

  layout(width?: number, height?: number): void {
    if (width && height) { this.element.style.width = `${width}px`; this.element.style.height = `${height}px`; }
    this.resizeToStage();
  }

  get currentTitle(): string { return this.title; }

  // ------------------------------------------------------------------ view state

  private setMode(m: Mode): void {
    this.mode = m;
    this.modeBtn.classList.toggle('active', m === 'box');
    this.modeBtn.title = m === 'pan'
      ? 'Drag mode: pan. Click to switch to box zoom (Shift+drag always draws a zoom box)'
      : 'Drag mode: box zoom. Click to switch to pan';
    this.modeBtn.firstElementChild?.setAttribute('class', `codicon codicon-${m === 'pan' ? 'move' : 'zoom-in'}`);
  }

  reset(): void {
    this.view = resetView(this.view);
    this.schedule();
    this.scheduleWindow();
  }

  private touchView(): void {
    this.resetBtn.disabled = !isZoomed(this.view);
    this.schedule();
    this.scheduleWindow();
  }

  /** After the view settles, read the rows of the new visible range (plots of very large tables only). */
  private scheduleWindow(): void {
    const w = this.win;
    if (!w || this.disposed) return;
    if (w.timer) clearTimeout(w.timer);
    w.timer = setTimeout(() => { w.timer = null; void this.refetchWindow(); }, 100);
  }

  private async refetchWindow(): Promise<void> {
    const w = this.win;
    if (!w || this.disposed || this.width < 40) return;
    const [v0, v1] = this.view.x ?? w.extent;
    const span = v1 - v0;
    if (!(span > 0)) return;
    const c = w.covered;
    const insideLo = !c || v0 >= c.d0 || c.d0 <= w.extent[0];
    const insideHi = !c || v1 <= c.d1 || c.d1 >= w.extent[1];
    if (c && insideLo && insideHi && span >= c.span * 0.6 && span <= c.span * 1.5 && this.width === c.width) return;
    const token = ++w.token;
    const d0 = Math.max(w.extent[0], v0 - span);
    const d1 = Math.min(w.extent[1], v1 + span);
    const buckets = Math.max(400, Math.ceil((this.width * (d1 - d0)) / span));
    try {
      const got = await Promise.all([...w.layers.values()].map(async (wl) => [wl.index, await fetchWindow(fileReader, wl, d0, d1, buckets)] as const));
      if (this.disposed || token !== w.token) return;
      for (const [i, res] of got) if (this.inputs[i]) this.inputs[i]!.data = res.data;
      w.covered = { d0, d1, span, width: this.width };
      this.prepare();
      this.schedule();
    } catch (e) {
      this.opts.onError?.((e as Error).message ?? String(e));
    }
  }

  private schedule(): void {
    if (this.raf || this.disposed) return;
    this.raf = requestAnimationFrame(() => { this.raf = 0; this.render(); });
  }

  private resizeToStage(): void {
    if (this.disposed) return;
    const w = Math.max(0, Math.floor(this.stage.clientWidth));
    const hgt = Math.max(0, Math.floor(this.stage.clientHeight));
    const dpr = window.devicePixelRatio || 1;
    if (w === this.width && hgt === this.height && dpr === this.dpr) return;
    this.width = w;
    this.height = hgt;
    this.dpr = dpr;
    for (const c of [this.canvas, this.overlay]) {
      c.width = Math.max(1, Math.round(w * dpr));
      c.height = Math.max(1, Math.round(hgt * dpr));
      c.style.width = `${w}px`;
      c.style.height = `${hgt}px`;
    }
    this.schedule();
    this.scheduleWindow();
  }

  // ------------------------------------------------------------------ rendering

  private viewport(w: number, hgt: number, dpr: number): Viewport {
    const vp: Viewport = { width: w, height: hgt, hidden: this.view.hidden, measure: this.measure, dpr };
    if (this.view.x) { vp.x0 = this.view.x[0]; vp.x1 = this.view.x[1]; }
    if (Object.keys(this.view.y).length) vp.y = { ...this.view.y };
    return vp;
  }

  private render(): void {
    if (this.disposed || !this.prepared || this.width < 40 || this.height < 40) return;
    try {
      this.scene = sceneFromPrepared(this.prepared, this.viewport(this.width, this.height, this.dpr));
    } catch (e) {
      this.msg.textContent = `Cannot draw this plot: ${(e as Error).message}`;
      this.msg.classList.add('error');
      this.msg.classList.remove('fx-hidden');
      return;
    }
    this.msg.classList.add('fx-hidden');
    const ctx = this.canvas.getContext('2d')!;
    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    drawScene(ctx, this.scene);
    this.drawOverlay();
  }

  private drawOverlay(): void {
    const ctx = this.overlay.getContext('2d')!;
    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    ctx.clearRect(0, 0, this.width, this.height);
    const sc = this.scene;
    if (!sc) return;
    if (this.drag?.kind === 'box' && this.drag.moved && this.hover) {
      const r = this.panelRect(this.drag.panel);
      if (r) {
        const x0 = Math.max(r.x, Math.min(this.drag.x0, this.hover.x));
        const x1 = Math.min(r.x + r.w, Math.max(this.drag.x0, this.hover.x));
        const y0 = Math.max(r.y, Math.min(this.drag.y0, this.hover.y));
        const y1 = Math.min(r.y + r.h, Math.max(this.drag.y0, this.hover.y));
        ctx.globalAlpha = 0.18;
        ctx.fillStyle = sc.theme.accent;
        ctx.fillRect(x0, y0, x1 - x0, y1 - y0);
        ctx.globalAlpha = 1;
        ctx.strokeStyle = sc.theme.accent;
        ctx.setLineDash([4, 3]);
        ctx.strokeRect(x0 + 0.5, y0 + 0.5, x1 - x0, y1 - y0);
      }
      this.tip.classList.add('fx-hidden');
      return;
    }
    if (this.drag?.kind === 'pan' && this.drag.moved) { this.tip.classList.add('fx-hidden'); return; }
    const hv = this.hover;
    const p = hv ? this.panelAt(hv.x, hv.y) : -1;
    if (!hv || p < 0) { this.tip.classList.add('fx-hidden'); return; }
    this.drawHover(ctx, sc, hv.x, hv.y, p);
  }

  // ------------------------------------------------------------------ hover

  private panelRect(i: number) {
    return this.scene?.panels[i]?.rect ?? null;
  }

  private panelAt(x: number, y: number): number {
    const sc = this.scene;
    if (!sc) return -1;
    return sc.panels.findIndex((p) => x >= p.rect.x && x <= p.rect.x + p.rect.w && y >= p.rect.y && y <= p.rect.y + p.rect.h);
  }

  private drawHover(ctx: CanvasRenderingContext2D, sc: Scene, mx: number, my: number, panelIdx: number): void {
    const res = collectHover(sc, this.prepared, panelIdx, mx, my);
    if (!res) { this.tip.classList.add('fx-hidden'); return; }
    const r = sc.panels[panelIdx]!.rect;
    ctx.save();
    ctx.strokeStyle = sc.theme.muted;
    ctx.globalAlpha = 0.7;
    ctx.setLineDash([3, 3]);
    ctx.lineWidth = 1;
    ctx.beginPath();
    const cx = Math.round(res.snapX ?? mx) + 0.5;
    ctx.moveTo(cx, r.y);
    ctx.lineTo(cx, r.y + r.h);
    const cy = Math.round(res.snapY ?? my) + 0.5;
    ctx.moveTo(r.x, cy);
    ctx.lineTo(r.x + r.w, cy);
    ctx.stroke();
    if (res.snapX !== null && res.snapY !== null && Number.isFinite(res.snapY)) {
      ctx.setLineDash([]);
      ctx.globalAlpha = 1;
      ctx.fillStyle = sc.theme.accent;
      ctx.beginPath();
      ctx.arc(res.snapX, res.snapY, 3.5, 0, Math.PI * 2);
      ctx.fill();
    }
    ctx.restore();

    this.tip.textContent = '';
    this.tip.appendChild(h('div.fx-tip-head', null, res.title));
    for (const l of res.lines) {
      this.tip.appendChild(h('div', l.head ? { class: 'fx-tip-head' } : null, l.color ? h('span.fx-tip-swatch', { style: `background:${l.color}` }) : null, l.text));
    }
    this.tip.classList.remove('fx-hidden');
    const tw = this.tip.offsetWidth;
    const th = this.tip.offsetHeight;
    let tx = mx + 14;
    let ty = my + 14;
    if (tx + tw > this.width - 4) tx = mx - tw - 14;
    if (ty + th > this.height - 4) ty = my - th - 14;
    this.tip.style.left = `${Math.max(4, tx)}px`;
    this.tip.style.top = `${Math.max(4, ty)}px`;
  }

  // ------------------------------------------------------------------ input

  private local(e: MouseEvent | WheelEvent): { x: number; y: number } {
    const r = this.stage.getBoundingClientRect();
    return { x: e.clientX - r.left, y: e.clientY - r.top };
  }

  private bind(): void {
    const on = (el: EventTarget, type: string, fn: (e: any) => void, opts?: AddEventListenerOptions) => {
      el.addEventListener(type, fn as EventListener, opts);
      this.store.addFn(() => el.removeEventListener(type, fn as EventListener, opts));
    };
    on(this.overlay, 'mousedown', (e: MouseEvent) => this.onDown(e));
    on(this.overlay, 'mousemove', (e: MouseEvent) => this.onMove(e));
    on(this.overlay, 'mouseleave', () => { if (!this.drag) { this.hover = null; this.drawOverlay(); } });
    on(this.overlay, 'dblclick', () => this.reset());
    on(this.overlay, 'wheel', (e: WheelEvent) => this.onWheel(e), { passive: false });
    on(this.stage, 'keydown', (e: KeyboardEvent) => this.onKey(e));
    on(window, 'mouseup', (e: MouseEvent) => this.onUp(e));
    on(window, 'mousemove', (e: MouseEvent) => { if (this.drag) this.onMove(e); });
  }

  private legendHit(x: number, y: number): number {
    const sc = this.scene;
    if (!sc) return -1;
    const it = sc.legend.find((l) => x >= l.rect.x && x <= l.rect.x + l.rect.w && y >= l.rect.y && y <= l.rect.y + l.rect.h);
    return it ? it.layer : -1;
  }

  private onDown(e: MouseEvent): void {
    if (e.button !== 0 && e.button !== 1) return;
    const sc = this.scene;
    if (!sc) return;
    this.stage.focus();
    const { x, y } = this.local(e);
    const legend = this.legendHit(x, y);
    if (legend >= 0 && e.button === 0) { this.toggle(legend); return; }
    const panel = this.panelAt(x, y);
    if (panel < 0) return;
    e.preventDefault();
    const kind: 'pan' | 'box' = e.button === 1 ? 'pan' : e.shiftKey ? 'box' : this.mode;
    const yDomains = new Map<string, Domain>();
    for (const a of sc.panels[panel]!.yAxes) yDomains.set(a.id, axisSpan(a));
    this.drag = { kind, x0: x, y0: y, panel, xDomain: [sc.xAxis.domain[0], sc.xAxis.domain[1]], yDomains, scene: sc, moved: false };
    this.hover = { x, y };
    this.overlay.className = kind === 'pan' ? 'cursor-grabbing' : 'cursor-cross';
  }

  private onMove(e: MouseEvent): void {
    const { x, y } = this.local(e);
    this.hover = { x, y };
    const d = this.drag;
    if (!d) {
      const over = this.legendHit(x, y) >= 0;
      this.overlay.className = over ? 'cursor-pointer' : this.mode === 'pan' ? 'cursor-grab' : 'cursor-cross';
      this.drawOverlay();
      return;
    }
    if (!d.moved && Math.hypot(x - d.x0, y - d.y0) < 3) return;
    d.moved = true;
    if (d.kind === 'pan') this.applyPan(d, x - d.x0, y - d.y0);
    else this.drawOverlay();
  }

  private applyPan(d: Drag, dx: number, dy: number): void {
    const sc = d.scene;
    const xs = sc.xAxis.scale;
    // the data under the cursor at mouse-down stays under the cursor
    const a = invertScale(xs, xs.p0 - dx);
    const b = invertScale(xs, xs.p1 - dx);
    const lim = clampDomain([Math.min(a, b), Math.max(a, b)], sc.xAxis.dataDomain, 3);
    this.view.x = lim;
    for (const ax of sc.panels[d.panel]!.yAxes) {
      if (!this.view.y[ax.id] && ax.auto) continue; // autoscaled y axes follow the visible x range
      const s = ax.scale;
      const lo = invertScale(s, s.p0 - dy);
      const hi = invertScale(s, s.p1 - dy);
      this.view.y[ax.id] = [Math.min(lo, hi), Math.max(lo, hi)];
    }
    this.touchView();
  }

  private onUp(e: MouseEvent): void {
    const d = this.drag;
    if (!d) return;
    this.drag = null;
    this.overlay.className = this.mode === 'pan' ? 'cursor-grab' : 'cursor-cross';
    const { x, y } = this.local(e);
    if (d.kind === 'box' && d.moved) {
      const r = this.panelRect(d.panel);
      if (r) {
        const x1 = Math.max(r.x, Math.min(r.x + r.w, x));
        const y1 = Math.max(r.y, Math.min(r.y + r.h, y));
        const x0 = Math.max(r.x, Math.min(r.x + r.w, d.x0));
        const y0 = Math.max(r.y, Math.min(r.y + r.h, d.y0));
        if (Math.abs(x1 - x0) >= MIN_BOX_PX && Math.abs(y1 - y0) >= MIN_BOX_PX) {
          this.view.x = pixelsToDomain((p) => invertScale(d.scene.xAxis.scale, p), x0, x1);
          for (const ax of d.scene.panels[d.panel]!.yAxes) {
            this.view.y[ax.id] = pixelsToDomain((p) => invertScale(ax.scale, p), y0, y1);
          }
          this.touchView();
          return;
        }
      }
    }
    this.drawOverlay();
  }

  private onWheel(e: WheelEvent): void {
    const sc = this.scene;
    if (!sc) return;
    const { x, y } = this.local(e);
    const factor = wheelFactor(e.deltaY, e.deltaMode);
    const panel = this.panelAt(x, y);
    const overX = panel >= 0 || (y > sc.plotRect.y + sc.plotRect.h && x >= sc.plotRect.x && x <= sc.plotRect.x + sc.plotRect.w);
    const yAxis = this.yGutterAt(sc, x, y);
    if (!overX && !yAxis) return;
    e.preventDefault();
    if (yAxis) this.zoomY(yAxis, y, factor);
    else {
      const xa = sc.xAxis;
      const anchor = invertScale(xa.scale, x);
      this.view.x = clampDomain(zoomDomain([xa.domain[0], xa.domain[1]], anchor, factor), xa.dataDomain, 3);
      if (e.ctrlKey && panel >= 0) for (const ax of sc.panels[panel]!.yAxes) this.zoomY(ax, y, factor, false);
    }
    this.touchView();
  }

  private yGutterAt(sc: Scene, x: number, y: number): AxisScene | null {
    for (const p of sc.panels) for (const a of p.yAxes) {
      const g = a.gutter;
      if (x >= g.x && x <= g.x + g.w && y >= g.y && y <= g.y + g.h) return a;
    }
    return null;
  }

  private zoomY(ax: AxisScene, py: number, factor: number, touch = true): void {
    const span = axisSpan(ax);
    const anchor = toAxisSpace(ax, invertScale(ax.scale, py));
    const z = zoomDomain(span, anchor, factor);
    const data = ax.kind === 'log' ? [Math.log10(ax.dataDomain[0]), Math.log10(ax.dataDomain[1])] as Domain : [ax.dataDomain[0], ax.dataDomain[1]] as Domain;
    this.view.y[ax.id] = fromAxisSpace(ax, clampDomain(z, data, 3));
    if (touch) this.touchView();
  }

  private onKey(e: KeyboardEvent): void {
    const sc = this.scene;
    if (!sc) return;
    const xa = sc.xAxis;
    const d: Domain = [xa.domain[0], xa.domain[1]];
    const mid = (d[0] + d[1]) / 2;
    const step = (d[1] - d[0]) * 0.1;
    let next: Domain | null = null;
    switch (e.key) {
      case '+': case '=': next = zoomDomain(d, mid, 0.8); break;
      case '-': case '_': next = zoomDomain(d, mid, 1.25); break;
      case 'ArrowLeft': next = panDomain(d, -step); break;
      case 'ArrowRight': next = panDomain(d, step); break;
      case '0': case 'Home': e.preventDefault(); this.reset(); return;
      case 'Escape': if (this.drag) { this.drag = null; this.drawOverlay(); e.preventDefault(); } return;
      default: return;
    }
    e.preventDefault();
    this.view.x = clampDomain(next, xa.dataDomain, 3);
    this.touchView();
  }

  // ------------------------------------------------------------------ legend

  private toggle(layer: number): void {
    const total = this.prepared?.layers.length ?? 0;
    this.view.hidden = toggleLayer(this.view.hidden, layer, total);
    this.rebuildKeyboardLegend();
    this.touchView();
  }

  private rebuildKeyboardLegend(): void {
    this.kbLegend.textContent = '';
    const layers = this.prepared?.layers ?? [];
    if (layers.length < 2) return;
    for (const l of layers) {
      const b = h<HTMLButtonElement>('button', { type: 'button', 'aria-pressed': String(!this.view.hidden.has(l.index)), onclick: () => this.toggle(l.index) }, `Show ${l.name}`);
      this.kbLegend.appendChild(b);
    }
  }

  // ------------------------------------------------------------------ export

  async savePng(): Promise<void> {
    if (!this.prepared) return;
    try {
      const scale = 2;
      const w = Math.max(200, this.width);
      const hgt = Math.max(150, this.height);
      const sc = sceneFromPrepared(this.prepared, this.viewport(w, hgt, scale));
      const off = document.createElement('canvas');
      off.width = w * scale;
      off.height = hgt * scale;
      const ctx = off.getContext('2d')!;
      ctx.setTransform(scale, 0, 0, scale, 0, 0);
      drawScene(ctx, sc);
      const blob: Blob | null = await new Promise((res) => off.toBlob(res, 'image/png'));
      off.width = off.height = 1; // release the pixels
      if (!blob) throw new Error('the browser could not encode the image');
      const target = await window.scrub.dialog.save({ title: 'Save plot', defaultPath: imageFileName(this.title), filters: [{ name: 'PNG image', extensions: ['png'] }] });
      if (!target) return;
      await window.scrub.fs.local.writeFile(target, new Uint8Array(await blob.arrayBuffer())); // saved on this device, not on a host
    } catch (e) {
      this.opts.onError?.((e as { message?: string }).message ?? String(e));
    }
  }

  dispose(): void {
    if (this.win?.timer) clearTimeout(this.win.timer);
    if (this.disposed) return;
    this.disposed = true;
    if (this.raf) cancelAnimationFrame(this.raf);
    this.store.dispose();
    for (const c of [this.canvas, this.overlay]) { c.width = c.height = 1; }
    this.scene = null;
    this.prepared = null;
    this.inputs = [];
    this.element.remove();
  }
}
