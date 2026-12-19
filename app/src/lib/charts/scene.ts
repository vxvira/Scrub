// Scene builder: PreparedPlot + Viewport -> Scene (axes, ticks, legend, decimated draw commands).
// Pure: no DOM. Text widths come from `viewport.measure` (a canvas measurer in the browser).

import { emitMark } from './emit.ts';
import type { EmitCtx, MapFn } from './emit.ts';
import { markXExtent, markYExtent } from './extents.ts';
import type { Extent } from './extents.ts';
import { buildTimeMap, preparePlot } from './prepare.ts';
import type { LayerInput, PreparedLayer, PreparedMark, PreparedPlot } from './prepare.ts';
import { getPalette } from './colors.ts';
import { formatTickNumber, logTicks, numericTicks, timeTicks } from './ticks.ts';
import type {
  AxisKind, AxisScene, ChartDef, ChartTheme, ColorbarScene, DrawCmd, LegendItem, PanelScene, Rect, Scale, Scene,
  SceneLayer, Tick, TimeMap, Viewport,
} from './types.ts';
import type { Dataset } from './types.ts';

const EMPTY: ReadonlySet<number> = new Set();

export function makeMap(s: Scale): MapFn {
  const k = (s.p1 - s.p0) / (s.d1 - s.d0 || 1);
  if (s.kind === 'log') {
    const l0 = Math.log10(s.d0);
    const kl = (s.p1 - s.p0) / ((Math.log10(s.d1) - l0) || 1);
    return (v) => (v > 0 ? s.p0 + (Math.log10(v) - l0) * kl : NaN);
  }
  return (v) => s.p0 + (v - s.d0) * k;
}

export function invertScale(s: Scale, p: number): number {
  const t = (p - s.p0) / (s.p1 - s.p0 || 1);
  if (s.kind === 'log') {
    const l0 = Math.log10(s.d0), l1 = Math.log10(s.d1);
    return Math.pow(10, l0 + t * (l1 - l0));
  }
  return s.d0 + t * (s.d1 - s.d0);
}

// ---------------------------------------------------------------- compress_gaps views

const timeMaps = new WeakMap<Float64Array, TimeMap>();
const iotas = new WeakMap<TimeMap, Float64Array>();

function masterTimeMap(pp: PreparedPlot): TimeMap | null {
  for (const l of pp.layers) {
    if (l.xKind !== 'time') continue;
    for (const m of l.marks) {
      if (m.reference || m.sideways || !m.xs || !m.sortedX || m.cell) continue;
      let tm = timeMaps.get(m.xs);
      if (!tm) { tm = buildTimeMap(m.xs); timeMaps.set(m.xs, tm); }
      return tm;
    }
  }
  return null;
}

function transformX(a: Float64Array | null, tm: TimeMap): Float64Array | null {
  if (!a) return null;
  if (a === tm.times) {
    let io = iotas.get(tm);
    if (!io) { io = new Float64Array(a.length); for (let i = 0; i < io.length; i++) io[i] = i; iotas.set(tm, io); }
    return io;
  }
  const out = new Float64Array(a.length);
  for (let i = 0; i < a.length; i++) out[i] = tm.toPos(a[i]);
  return out;
}

function viewMark(pm: PreparedMark, tm: TimeMap | null): PreparedMark {
  if (!tm || pm.cell) return pm;
  if (pm.xsc && pm.xsc.key === tm) return pm.xsc.view;
  const view: PreparedMark = { ...pm, xs: transformX(pm.xs, tm), x0: transformX(pm.x0, tm), x1: transformX(pm.x1, tm), xsc: undefined };
  if (view.xs && !pm.sideways) {
    const sample = view.xs;
    let spacing = 1;
    if (sample.length > 1) {
      const d: number[] = [];
      const step = Math.max(1, Math.floor(sample.length / 1025));
      for (let i = step; i < sample.length; i += step) if (sample[i] > sample[i - step]) d.push((sample[i] - sample[i - step]) / step);
      d.sort((a, b) => a - b);
      if (d.length) spacing = d[d.length >> 1];
    }
    view.slot = spacing;
  }
  pm.xsc = { key: tm, view };
  return view;
}

// ---------------------------------------------------------------- helpers

function isTruthy(v: unknown): boolean {
  return v === true || (typeof v === 'number' && v !== 0 && v === v);
}

function clamp(v: number, lo: number, hi: number): number { return v < lo ? lo : v > hi ? hi : v; }

interface AxisSpec {
  id: string;
  panel: number;
  side: 'left' | 'right';
  layers: PreparedLayer[];
  kind: AxisKind;
  domain: [number, number];
  dataDomain: [number, number];
  auto: boolean;
  label: string;
  ticks: Tick[];
  minor: number[];
  scale: Scale;
  gutter: Rect;
}

function yKindOf(layers: PreparedLayer[]): AxisKind {
  if (layers.some((l) => l.yKind === 'category')) return 'category';
  if (layers.some((l) => l.yKind === 'time')) return 'time';
  if (layers.some((l) => l.yLog)) return 'log';
  return 'linear';
}

function uniqueJoin(a: string[]): string {
  return [...new Set(a.filter((s) => s))].slice(0, 2).join(' / ');
}

// ---------------------------------------------------------------- the scene

export function sceneFromPrepared(pp: PreparedPlot, vp: Viewport): Scene {
  const theme = pp.theme;
  const fs = theme.fontSize;
  const measure = vp.measure ?? ((t: string, s: number) => t.length * s * 0.58);
  const W = Math.max(40, vp.width), H = Math.max(40, vp.height);
  const hidden = vp.hidden ?? EMPTY;
  const layers = pp.layers;
  const visible = layers.filter((l) => !hidden.has(l.index));
  const popts = pp.options;

  const optAny = (key: string, d: boolean): boolean => {
    if (key in popts) return isTruthy(popts[key]);
    const vals = layers.map((l) => l.options[key]).filter((v) => v !== undefined);
    return vals.length ? vals.some(isTruthy) : d;
  };
  const gridOn = key2(popts, layers, 'grid', true);
  const padOpt = Math.max(0, ...layers.map((l) => Number(l.options.padding) || 0), Number(popts.padding) || 0);
  const tzOff = Number('tz_offset' in popts ? popts.tz_offset : layers[0]?.options.tz_offset) || 0;
  const compress = pp.xKind === 'time' && optAny('compress_gaps', false);
  const tm = compress ? masterTimeMap(pp) : null;

  // marks by layer, transformed when compressing gaps
  const marksOf = (l: PreparedLayer): PreparedMark[] => l.marks.map((m) => viewMark(m, tm));

  // ---- x domain
  const xKind: AxisKind = tm ? 'time' : pp.xKind;
  const xCats = pp.cats.xList;
  let xData: Extent | null = null;
  for (const l of visible) {
    for (const m of marksOf(l)) {
      const e = markXExtent(m);
      if (e) xData = xData ? [Math.min(xData[0], e[0]), Math.max(xData[1], e[1])] : [e[0], e[1]];
    }
    for (const h of [l.xHint]) {
      if (!h) continue;
      const take = (a: Float64Array | null) => {
        if (!a) return;
        for (let i = 0; i < a.length; i++) if (a[i] === a[i]) xData = xData ? [Math.min(xData[0], a[i]), Math.max(xData[1], a[i])] : [a[i], a[i]];
      };
      take(h.lo); take(h.hi);
      for (const c of [h.loConst, h.hiConst]) if (c !== null) xData = xData ? [Math.min(xData[0], c), Math.max(xData[1], c)] : [c, c];
    }
  }
  let xDataDomain: [number, number];
  if (xKind === 'category') xDataDomain = [-0.5, Math.max(1, xCats.length) - 0.5];
  else if (xData) {
    let [lo, hi] = xData;
    if (hi <= lo) { const p = Math.abs(lo) * 0.05 || 1; lo -= p; hi += p; }
    else if (!visible.some((l) => marksOf(l).some((m) => m.kind === 'bar' || m.kind === 'box' || m.cell))) {
      const p = (hi - lo) * 0.005;
      lo -= p; hi += p;
    }
    if (xKind === 'log' && lo <= 0) lo = Math.max(hi / 1e6, Number.MIN_VALUE);
    xDataDomain = [lo, hi];
  } else xDataDomain = [0, 1];
  let xDomain: [number, number] = xDataDomain;
  const xManual = Number.isFinite(vp.x0) && Number.isFinite(vp.x1) && (vp.x1 as number) > (vp.x0 as number);
  if (xManual) xDomain = [vp.x0 as number, vp.x1 as number];

  // ---- panels
  const keys: Array<string | number> = [];
  for (const l of layers) if (!keys.includes(l.panel)) keys.push(l.panel);
  const numeric = keys.filter((k): k is number => typeof k === 'number').sort((a, b) => a - b);
  const named = keys.filter((k): k is string => typeof k === 'string');
  const order: Array<string | number> = [...numeric, ...named];
  const panelOf = (l: PreparedLayer) => order.indexOf(l.panel);
  const nPanels = Math.max(1, order.length);
  const weights = order.map((k, i) => {
    const l = layers.find((x) => x.panel === k && x.height !== null);
    return l ? (l.height as number) : i === 0 ? 3 : 1;
  });
  if (order.length === 0) weights.push(1);

  // ---- y axes
  const specs: AxisSpec[] = [];
  const specFor = (panel: number, side: 'left' | 'right'): AxisSpec => {
    let s = specs.find((x) => x.panel === panel && x.side === side);
    if (!s) {
      s = {
        id: `p${panel}.${side}`, panel, side, layers: [], kind: 'linear', domain: [0, 1], dataDomain: [0, 1], auto: true,
        label: '', ticks: [], minor: [], scale: { kind: 'linear', d0: 0, d1: 1, p0: 0, p1: 1 }, gutter: { x: 0, y: 0, w: 0, h: 0 },
      };
      specs.push(s);
    }
    return s;
  };
  for (const l of layers) specFor(panelOf(l), l.yaxis).layers.push(l);
  specs.sort((a, b) => a.panel - b.panel || (a.side === 'left' ? -1 : 1));
  const yCats = pp.cats.yList;

  for (const s of specs) {
    s.kind = yKindOf(s.layers);
    s.label = uniqueJoin(s.layers.map((l) => l.yLabel));
    const log = s.kind === 'log';
    const vis = s.layers.filter((l) => !hidden.has(l.index));
    let e: Extent | null = null;
    let snapLo = false, snapHi = false;
    let fixedLo: number | null = null, fixedHi: number | null = null;
    const addExtent = (x: Extent | null) => { if (x) e = e ? [Math.min(e[0], x[0]), Math.max(e[1], x[1])] : [x[0], x[1]]; };
    for (const l of vis) {
      for (const m of marksOf(l)) {
        addExtent(markYExtent(m, xDomain[0], xDomain[1], log));
        if (m.baseline) { snapLo = true; snapHi = true; }
      }
      const h = l.yHint;
      if (h) {
        if (h.loConst !== null) fixedLo = h.loConst;
        if (h.hiConst !== null) fixedHi = h.hiConst;
        for (const a of [h.lo, h.hi]) {
          if (!a) continue;
          let lo = Infinity, hi = -Infinity;
          for (let i = 0; i < a.length; i++) { const v = a[i]; if (v === v && (!log || v > 0)) { if (v < lo) lo = v; if (v > hi) hi = v; } }
          if (lo <= hi) addExtent([lo, hi]);
        }
      }
    }
    let domain: [number, number];
    if (s.kind === 'category') domain = [-0.5, Math.max(1, yCats.length) - 0.5];
    else {
      let lo = e ? (e as Extent)[0] : 0, hi = e ? (e as Extent)[1] : 1;
      if (fixedLo !== null) lo = fixedLo;
      if (fixedHi !== null) hi = fixedHi;
      if (log) {
        if (!(lo > 0)) lo = hi > 0 ? hi / 1e3 : 1;
        if (!(hi > lo)) hi = lo * 10;
        const l0 = Math.log10(lo), l1 = Math.log10(hi);
        const p = (l1 - l0) * 0.04;
        domain = [fixedLo !== null ? lo : Math.pow(10, l0 - p), fixedHi !== null ? hi : Math.pow(10, l1 + p)];
      } else {
        if (hi <= lo) { const p = Math.abs(lo) * 0.05 || 1; lo -= p; hi += p; }
        else {
          const p = (hi - lo) * 0.04;
          const keepLo = fixedLo !== null || (snapLo && lo === 0);
          const keepHi = fixedHi !== null || (snapHi && hi === 0);
          if (!keepLo) lo -= p;
          if (!keepHi) hi += p;
        }
        domain = [lo, hi];
      }
    }
    s.dataDomain = domain;
    const manual = vp.y?.[s.id];
    if (manual && Number.isFinite(manual[0]) && Number.isFinite(manual[1]) && manual[1] > manual[0]) {
      s.domain = [manual[0], manual[1]];
      s.auto = false;
    } else s.domain = domain;
  }

  // ---- layout
  const pad = 8 + padOpt;
  const title = pp.title || '';
  const titleH = title ? Math.round(fs * 1.5) + 8 : 0;
  const xLabel = layers.map((l) => l.xLabel).find((t) => t && t !== 'time' && t !== 'date') ?? '';
  const colorLayer = visible.find((l) => l.colorbar);
  const colorbarW = colorLayer ? 74 : 0;
  const axisH = fs + 12 + (xLabel ? fs + 6 : 0);
  const top = pad + titleH;
  const bottom = H - pad - axisH;
  const gap = 6;
  const totalH = Math.max(20, bottom - top - gap * (nPanels - 1));
  const wsum = weights.reduce((a, b) => a + b, 0) || 1;
  const panelRects: Rect[] = [];
  let yy = top;
  for (let i = 0; i < nPanels; i++) {
    const h = (totalH * weights[i]) / wsum;
    panelRects.push({ x: 0, y: yy, w: 0, h });
    yy += h + gap;
  }

  // y ticks and gutter widths (need panel heights only)
  let leftW = 0, rightW = 0;
  const yTickLabelFont = fs;
  for (const s of specs) {
    const h = panelRects[s.panel].h;
    const count = clamp(Math.round(h / (fs * 3.4)), 2, 10);
    const custom = s.layers.find((l) => l.yTicks)?.yTicks;
    let ticks: Tick[] = [];
    let minor: number[] = [];
    const [d0, d1] = s.domain;
    const rawTicks: Array<{ value: number; label: string; major: boolean }> = [];
    if (custom) {
      custom.pos.forEach((p, i) => { if (p >= d0 && p <= d1) rawTicks.push({ value: p, label: custom.labels[i], major: true }); });
    } else if (s.kind === 'category') {
      const stride = Math.max(1, Math.ceil(yCats.length / Math.max(2, Math.floor(h / (fs * 1.8)))));
      yCats.forEach((c, i) => { if (i % stride === 0 && i >= d0 && i <= d1) rawTicks.push({ value: i, label: c, major: true }); });
    } else if (s.kind === 'log') {
      const lt = logTicks(d0, d1, count);
      rawTicks.push(...lt.ticks);
      minor = lt.minor;
    } else if (s.kind === 'time') {
      const tt = timeTicks(d0, d1, count, tzOff);
      for (const t of tt.ticks) rawTicks.push({ value: t.t, label: t.label, major: t.major });
    } else {
      const nt = numericTicks(d0, d1, count);
      rawTicks.push(...nt.ticks);
    }
    s.scale = { kind: s.kind === 'log' ? 'log' : s.kind, d0, d1, p0: panelRects[s.panel].y + panelRects[s.panel].h, p1: panelRects[s.panel].y };
    const map = makeMap(s.scale);
    ticks = rawTicks.map((t) => ({ value: t.value, pos: map(t.value), label: t.label, major: t.major })).filter((t) => t.pos === t.pos);
    s.ticks = ticks;
    s.minor = minor.map((v) => map(v)).filter((p) => p === p);
    let w = 0;
    for (const t of ticks) w = Math.max(w, measure(t.label, yTickLabelFont));
    const labelCol = s.label ? fs + 6 : 0;
    const g = Math.ceil(w) + 12 + labelCol;
    if (s.side === 'left') leftW = Math.max(leftW, g); else rightW = Math.max(rightW, g);
  }
  if (leftW === 0) leftW = 6;
  const plotX = pad + leftW;
  const plotW = Math.max(40, W - pad - rightW - colorbarW - plotX);
  for (const r of panelRects) { r.x = plotX; r.w = plotW; }
  for (const s of specs) {
    const r = panelRects[s.panel];
    s.gutter = s.side === 'left' ? { x: pad, y: r.y, w: leftW, h: r.h } : { x: plotX + plotW, y: r.y, w: rightW, h: r.h };
  }

  // ---- x axis ticks
  const xScale: Scale = { kind: xKind === 'category' ? 'category' : xKind, d0: xDomain[0], d1: xDomain[1], p0: plotX, p1: plotX + plotW };
  const xMap = makeMap(xScale);
  let xTicks: Tick[] = [];
  let xMinor: number[] = [];
  const customX = layers.find((l) => l.xTicks)?.xTicks;
  const maxX = Math.max(2, Math.floor(plotW / (measure('0000.00', fs) + 28)));
  if (customX) {
    customX.pos.forEach((p, i) => { if (p >= xDomain[0] && p <= xDomain[1]) xTicks.push({ value: p, pos: xMap(p), label: customX.labels[i], major: true }); });
  } else if (xKind === 'category') {
    const widest = xCats.reduce((m, c) => Math.max(m, measure(c, fs)), 0);
    const slotPx = plotW / Math.max(1, xDomain[1] - xDomain[0]);
    const stride = Math.max(1, Math.ceil((widest + 10) / Math.max(1, slotPx)));
    xCats.forEach((c, i) => {
      if (i % stride === 0 && i >= xDomain[0] && i <= xDomain[1]) {
        let label = c;
        const maxW = slotPx * stride - 8;
        if (measure(label, fs) > maxW && label.length > 3) {
          while (label.length > 2 && measure(label + '..', fs) > maxW) label = label.slice(0, -1);
          label += '..';
        }
        xTicks.push({ value: i, pos: xMap(i), label, major: true });
      }
    });
  } else if (xKind === 'time') {
    const lw = (s: string) => measure(s, fs);
    if (tm) {
      const t0 = tm.toTime(xDomain[0]), t1 = tm.toTime(xDomain[1]);
      const set = timeTicks(t0, t1, maxX, tzOff, lw, plotW);
      const seen = new Map<number, Tick>();
      for (const t of set.ticks) {
        // snap to the first row at/after the tick; ticks inside a trading gap are dropped
        let lo = 0, hi = tm.times.length;
        while (lo < hi) { const mid = (lo + hi) >> 1; if (tm.times[mid] < t.t) lo = mid + 1; else hi = mid; }
        if (lo >= tm.times.length) continue;
        const near = tm.times[lo] - t.t;
        if (near > set.stepMs * 0.5) continue;
        const prev = seen.get(lo);
        const tick: Tick = { value: lo, pos: xMap(lo), label: t.label, major: t.major };
        if (!prev || t.major) seen.set(lo, tick);
      }
      xTicks = [...seen.values()].filter((t) => t.value >= xDomain[0] && t.value <= xDomain[1]);
    } else {
      const set = timeTicks(xDomain[0], xDomain[1], maxX, tzOff, lw, plotW);
      xTicks = set.ticks.map((t) => ({ value: t.t, pos: xMap(t.t), label: t.label, major: t.major }));
    }
  } else if (xKind === 'log') {
    const lt = logTicks(xDomain[0], xDomain[1], maxX);
    xTicks = lt.ticks.map((t) => ({ value: t.value, pos: xMap(t.value), label: t.label, major: t.major }));
    xMinor = lt.minor.map((v) => xMap(v));
  } else {
    const nt = numericTicks(xDomain[0], xDomain[1], maxX);
    xTicks = nt.ticks.map((t) => ({ value: t.value, pos: xMap(t.value), label: t.label, major: true }));
  }
  const xAxis: AxisScene = {
    id: 'x', side: 'bottom', kind: xKind, domain: xDomain, dataDomain: xDataDomain, auto: !xManual,
    label: xLabel, ticks: xTicks, minor: xMinor, scale: xScale,
    gutter: { x: plotX, y: bottom + gap, w: plotW, h: axisH },
  };

  // ---- panels with draw commands
  const stats = { points: 0 };
  const panels: PanelScene[] = [];
  let cmdCount = 0;
  for (let p = 0; p < nPanels; p++) {
    const rect = panelRects[p];
    const pSpecs = specs.filter((s) => s.panel === p);
    const cmds: DrawCmd[] = [];
    const layerIdx: number[] = [];
    for (const s of pSpecs) {
      const sy = makeMap(s.scale);
      for (const l of s.layers) {
        layerIdx.push(l.index);
        if (hidden.has(l.index)) continue;
        const ctx: EmitCtx = {
          rect, sx: xMap, sy, xd: xDomain, yd: s.domain, xLog: xKind === 'log', yLog: s.kind === 'log',
          theme, fontSize: fs, stats,
        };
        for (const m of marksOf(l)) {
          const out = emitMark(m, ctx);
          for (const c of out) cmds.push(c);
        }
      }
    }
    cmdCount += cmds.length;
    const primary = pSpecs[0];
    panels.push({
      index: p, rect, yAxes: pSpecs.map(toAxisScene), cmds,
      gridY: primary ? primary.ticks.map((t) => t.pos) : [], layers: layerIdx,
    });
  }

  // ---- legend
  const legend: LegendItem[] = [];
  const wantLegend = popts.legend === false ? false : true;
  const entries: Array<{ layer: number; label: string; color: string }> = [];
  for (const l of layers) {
    if (!l.showLegend) continue;
    for (const e of l.legend) entries.push({ layer: l.index, label: e.label, color: e.color });
  }
  if (wantLegend && (entries.length >= 2 || popts.legend === true) && entries.length > 0) {
    const r0 = panelRects[0];
    let lx = r0.x + 8, ly = r0.y + 6;
    const rowH = fs + 8;
    for (const e of entries) {
      const tw = measure(e.label, fs);
      const iw = 14 + tw + 12;
      if (lx + iw > r0.x + r0.w - 8 && lx > r0.x + 8) { lx = r0.x + 8; ly += rowH; }
      legend.push({ layer: e.layer, label: e.label, color: e.color, hidden: hidden.has(e.layer), rect: { x: lx, y: ly, w: iw, h: rowH - 2 } });
      lx += iw;
    }
  }

  // ---- colorbar
  let colorbar: ColorbarScene | null = null;
  if (colorLayer && colorLayer.colorbar) {
    const cb = colorLayer.colorbar;
    const r0 = panelRects[0];
    const h = Math.min(r0.h - 8, 240);
    const rect: Rect = { x: plotX + plotW + rightW + 14, y: r0.y + 4, w: 12, h };
    const pal = getPalette(cb.palette, theme);
    const stops: string[] = [];
    for (let i = 0; i < 48; i++) stops.push(pal.css[Math.round(((47 - i) / 47) * 255)]);
    const nt = numericTicks(cb.lo, cb.hi, Math.max(2, Math.round(h / 40)));
    const maxAbs = Math.max(Math.abs(cb.lo), Math.abs(cb.hi));
    colorbar = {
      rect, stops, lo: cb.lo, hi: cb.hi, label: cb.label,
      ticks: nt.ticks.map((t) => ({
        value: t.value, pos: rect.y + rect.h - ((t.value - cb.lo) / (cb.hi - cb.lo)) * rect.h,
        label: formatTickNumber(t.value, nt.step, maxAbs), major: true,
      })),
    };
  }

  const sceneLayers: SceneLayer[] = layers.map((l) => ({
    index: l.index, label: l.label, color: l.color, hidden: hidden.has(l.index), panel: panelOf(l),
    yAxisId: `p${panelOf(l)}.${l.yaxis}`,
  }));
  const plotRect: Rect = { x: plotX, y: top, w: plotW, h: panelRects[nPanels - 1].y + panelRects[nPanels - 1].h - top };

  return {
    width: W, height: H, theme, title, plotRect, xAxis, panels, legend, colorbar, layers: sceneLayers,
    gridX: xTicks.map((t) => t.pos), grid: { x: gridOn, y: gridOn }, timeMap: tm, fontSize: fs,
    stats: { points: stats.points, cmds: cmdCount },
  };

  function toAxisScene(s: AxisSpec): AxisScene {
    return {
      id: s.id, side: s.side, kind: s.kind, domain: s.domain, dataDomain: s.dataDomain, auto: s.auto, label: s.label,
      ticks: s.ticks, minor: s.minor, scale: s.scale, gutter: s.gutter,
    };
  }
}

function key2(popts: Record<string, unknown>, layers: PreparedLayer[], key: string, d: boolean): boolean {
  if (key in popts) return isTruthy(popts[key]);
  const vals = layers.map((l) => l.options[key]).filter((v) => v !== undefined);
  return vals.length ? vals.some(isTruthy) : d;
}

// ---------------------------------------------------------------- convenience entry points

export function buildPlotScene(
  layers: LayerInput[], plotOptions: Record<string, unknown>, theme: ChartTheme, viewport: Viewport, title = '',
): Scene {
  return sceneFromPrepared(preparePlot(layers, plotOptions, theme, title), viewport);
}

/** one chart type over one dataset: `buildScene(def, data, options, theme, viewport)` */
export function buildScene(
  def: ChartDef, data: Dataset, options: Record<string, unknown>, theme: ChartTheme, viewport: Viewport,
): Scene {
  const title = typeof options.plot_title === 'string' ? options.plot_title : '';
  return buildPlotScene([{ def, data, options }], options, theme, viewport, title);
}
