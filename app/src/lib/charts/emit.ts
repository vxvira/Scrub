// Mark emission: PreparedMark + scales -> DrawCmds in pixel space (CSS pixels).

import { getPalette } from './colors.ts';
import { GAP, PtsBuilder, allIndices, decimateIndices, rowRange } from './decimate.ts';
import type { CellGrid, PreparedMark } from './prepare.ts';
import type { ChartTheme, DrawCmd, Rect } from './types.ts';

export type MapFn = (v: number) => number;

export interface EmitCtx {
  rect: Rect;
  sx: MapFn;
  sy: MapFn;
  xd: [number, number];
  yd: [number, number];
  xLog: boolean;
  yLog: boolean;
  theme: ChartTheme;
  fontSize: number;
  stats: { points: number };
}

// ---------------------------------------------------------------- style grouping

interface Group {
  fill: string | null;
  stroke: string | null;
  alpha: number;
  b: PtsBuilder;
}

function strAt(v: string | string[] | null, i: number): string | null {
  if (v === null) return null;
  return typeof v === 'string' ? v : v[i] ?? null;
}
function numAt(v: number | Float64Array | null, i: number, d: number): number {
  if (v === null) return d;
  const x = typeof v === 'number' ? v : v[i];
  return x === x ? x : d;
}

class Grouper {
  groups: Group[] = [];
  private map = new Map<string, Group>();
  private last: Group | null = null;
  private lf: string | null = null;
  private ls: string | null = null;
  private la = NaN;
  private constant: Group | null = null;
  private fillSrc: string | string[] | null;
  private strokeSrc: string | string[] | null;
  private alphaSrc: number | Float64Array;
  constructor(fill: string | string[] | null, stroke: string | string[] | null, alpha: number | Float64Array) {
    this.fillSrc = fill; this.strokeSrc = stroke; this.alphaSrc = alpha;
    if ((fill === null || typeof fill === 'string') && (stroke === null || typeof stroke === 'string') && typeof alpha === 'number') {
      this.constant = { fill, stroke, alpha, b: new PtsBuilder(64) };
      this.groups.push(this.constant);
    }
  }
  get(i: number): Group {
    if (this.constant) return this.constant;
    const f = strAt(this.fillSrc, i);
    const s = strAt(this.strokeSrc, i);
    const a = typeof this.alphaSrc === 'number' ? this.alphaSrc : this.alphaSrc[i];
    if (this.last && f === this.lf && s === this.ls && a === this.la) return this.last;
    const key = `${f}\u0000${s}\u0000${a}`;
    let g = this.map.get(key);
    if (!g) {
      g = { fill: f, stroke: s, alpha: a, b: new PtsBuilder(64) };
      this.map.set(key, g);
      this.groups.push(g);
    }
    this.last = g; this.lf = f; this.ls = s; this.la = a;
    return g;
  }
}

// ---------------------------------------------------------------- helpers

function inRect(x: number, y: number, r: Rect, pad: number): boolean {
  return x >= r.x - pad && x <= r.x + r.w + pad && y >= r.y - pad && y <= r.y + r.h + pad;
}

/** thickness of a bar along the independent axis, in pixels */
function thicknessPx(pm: PreparedMark, i: number, u: number, su: MapFn, linearK: number): number {
  const w = numAt(pm.width, i, pm.widthUnit === 'slot' ? 0.8 : 1);
  if (pm.widthUnit === 'px') return w;
  const data = pm.widthUnit === 'slot' ? w * pm.slot : w;
  if (linearK > 0) return data * linearK;
  return Math.abs(su(u + data / 2) - su(u - data / 2));
}

function isLinearMap(su: MapFn): number {
  const a = su(0), b = su(1), c = su(2);
  return Math.abs(c - b - (b - a)) < 1e-6 * (Math.abs(b - a) + 1e-9) ? Math.abs(b - a) : 0;
}

// ---------------------------------------------------------------- series (line, step, area, band)

function seriesIndices(
  pm: PreparedMark, u: Float64Array, v: Float64Array, v2: Float64Array | null,
  du: [number, number], su: MapFn, widthPx: number, uLog: boolean,
): number[] {
  const sorted = pm.sideways ? pm.sortedY : pm.sortedX;
  const [lo, hi] = rowRange(u, sorted, du[0], du[1], 1);
  const count = hi - lo;
  if (sorted && count > widthPx * 2.5) {
    const p0 = su(du[0]);
    const pEnd = su(du[1]);
    const dir = pEnd >= p0 ? 1 : -1;
    // bucket by pixel column along u
    void uLog;
    return decimateIndices(u, v, lo, hi, p0, dir, su, v2);
  }
  return allIndices(v, u, lo, hi, v2);
}

function polyPts(
  idx: number[], u: Float64Array, v: Float64Array, su: MapFn, sv: MapFn, sideways: boolean, stats: { points: number },
): Float64Array {
  const b = new PtsBuilder(idx.length * 2 + 4);
  for (const i of idx) {
    if (i === GAP) { b.push2(NaN, NaN); continue; }
    const pu = su(u[i]), pv = sv(v[i]);
    if (sideways) b.push2(pv, pu); else b.push2(pu, pv);
  }
  stats.points += idx.length;
  return b.finish();
}

function toStep(pts: Float64Array): Float64Array {
  const b = new PtsBuilder(pts.length * 2);
  let px = NaN, py = NaN;
  for (let k = 0; k < pts.length; k += 2) {
    const x = pts[k], y = pts[k + 1];
    if (x !== x) { b.push2(NaN, NaN); px = NaN; continue; }
    if (px === px) b.push2(x, py);
    b.push2(x, y);
    px = x; py = y;
  }
  return b.finish();
}

function emitSeries(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const sideways = pm.sideways;
  const u = (sideways ? pm.ys : pm.xs) as Float64Array;
  const top = (sideways ? pm.x1 : pm.y1) as Float64Array;
  const lowArr = (sideways ? pm.x0 : pm.y0) as Float64Array | null;
  const su = sideways ? c.sy : c.sx;
  const sv = sideways ? c.sx : c.sy;
  const du = sideways ? c.yd : c.xd;
  const widthPx = sideways ? c.rect.h : c.rect.w;
  if (!u || !top) return;
  const isFill = pm.kind === 'area' || pm.kind === 'band';
  const colorAt = (i: number) => strAt(pm.color, i) ?? c.theme.fg;
  const alphaAt = (i: number) => numAt(pm.opacity, i, 1);

  if (!isFill) {
    const idx = seriesIndices(pm, u, top, null, du, su, widthPx, false);
    let pts = polyPts(idx, u, top, su, sv, sideways, c.stats);
    if (pm.kind === 'step') pts = toStep(pts);
    const width = numAt(pm.width, 0, 1.5);
    if (typeof pm.color === 'string') {
      if (pts.length >= 4) out.push({ k: 'poly', pts, color: pm.color, width, alpha: alphaAt(0), dash: pm.dash });
      return;
    }
    // per-row colors: split into runs of equal color, runs share their boundary point
    let runStart = 0;
    let curColor: string | null = null;
    const flushRun = (endPt: number) => {
      if (curColor === null || endPt - runStart < 2) return;
      out.push({ k: 'poly', pts: pts.slice(runStart * 2, endPt * 2), color: curColor, width, alpha: alphaAt(0), dash: pm.dash });
    };
    // map point index -> row index (before step expansion this is idx order; with step the colors follow rows approximately)
    let pi = 0;
    for (const i of idx) {
      if (i === GAP) { pi++; continue; }
      const col = colorAt(i);
      if (curColor === null) { curColor = col; runStart = pi; }
      else if (col !== curColor && pm.kind !== 'step') { flushRun(pi + 1); curColor = col; runStart = pi; }
      pi++;
    }
    flushRun(pts.length / 2);
    return;
  }

  // area / band: fill between `top` and `low` (or a baseline)
  const hasLow = !!lowArr && !pm.baseline;
  const baselineVal = (): number => {
    const dom = sideways ? c.xd : c.yd;
    const log = sideways ? c.xLog : c.yLog;
    if (log) return Math.min(dom[0], dom[1]);
    return pm.baseline ? 0 : NaN;
  };
  const sorted = sideways ? pm.sortedY : pm.sortedX;
  void sorted;
  const idxTop = seriesIndices(pm, u, top, hasLow ? lowArr : null, du, su, widthPx, false);
  const idxLow = hasLow ? seriesIndices(pm, u, lowArr!, top, du, su, widthPx, false) : null;
  const base = sv(baselineVal());
  const b = new PtsBuilder(idxTop.length * 4 + 8);
  // split into runs at GAP
  const runsTop: number[][] = [[]];
  for (const i of idxTop) { if (i === GAP) runsTop.push([]); else runsTop[runsTop.length - 1].push(i); }
  const runsLow: number[][] = [[]];
  if (idxLow) for (const i of idxLow) { if (i === GAP) runsLow.push([]); else runsLow[runsLow.length - 1].push(i); }
  const fillCol = strAt(pm.fill, 0) ?? strAt(pm.color, 0) ?? c.theme.accent;
  let first = true;
  for (let r = 0; r < runsTop.length; r++) {
    const tr = runsTop[r];
    if (tr.length === 0) continue;
    if (!first) b.push2(NaN, NaN);
    first = false;
    const pu = (i: number) => su(u[i]);
    const put = (pu0: number, pv0: number) => { if (sideways) b.push2(pv0, pu0); else b.push2(pu0, pv0); };
    for (const i of tr) put(pu(i), sv(top[i]));
    if (idxLow) {
      const lr = runsLow[r] ?? [];
      for (let k = lr.length - 1; k >= 0; k--) put(pu(lr[k]), sv(lowArr![lr[k]]));
    } else {
      put(pu(tr[tr.length - 1]), base);
      put(pu(tr[0]), base);
    }
  }
  c.stats.points += b.count / 2;
  if (b.count >= 6) out.push({ k: 'fillpoly', pts: b.finish(), fill: fillCol, alpha: alphaAt(0), stroke: null, strokeWidth: 0 });
}

// ---------------------------------------------------------------- bars / boxes / segments

function emitBars(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const sw = pm.sideways;
  const u = (sw ? pm.ys : pm.xs) as Float64Array;
  const a = (sw ? pm.x0 : pm.y0) as Float64Array | null;
  const bArr = (sw ? pm.x1 : pm.y1) as Float64Array;
  if (!u || !bArr) return;
  const su = sw ? c.sy : c.sx;
  const sv = sw ? c.sx : c.sy;
  const du = sw ? c.yd : c.xd;
  const sorted = sw ? pm.sortedY : pm.sortedX;
  const widthPx = sw ? c.rect.h : c.rect.w;
  const [lo, hi] = rowRange(u, sorted, du[0] - pm.slot, du[1] + pm.slot, 1);
  const k = isLinearMap(su);
  const base = sv(sw ? (c.xLog ? Math.min(...c.xd) : 0) : (c.yLog ? Math.min(...c.yd) : 0));
  const fillSrc = pm.fill ?? pm.color;
  const g = new Grouper(fillSrc, pm.stroke, pm.opacity);
  const uRectStart = sw ? c.rect.y : c.rect.x;
  const dense = (hi - lo) > widthPx * 1.2;
  const merged = dense ? new Map<Group, { mn: Float64Array; mx: Float64Array }>() : null;
  const span = Math.ceil(widthPx) + 3;
  let count = 0;
  for (let i = lo; i < hi; i++) {
    const uu = u[i], vb = bArr[i];
    if (uu !== uu || vb !== vb) continue;
    const va = a ? a[i] : 0;
    let pa = a ? sv(va) : base;
    if (pa !== pa) pa = base;
    const pb = sv(vb);
    const cu = su(uu);
    const th = thicknessPx(pm, i, uu, su, k);
    const grp = g.get(i);
    if (merged && th < 1.5) {
      const col = Math.floor(cu - uRectStart) + 1;
      if (col < 0 || col >= span) continue;
      let m = merged.get(grp);
      if (!m) { m = { mn: new Float64Array(span).fill(Infinity), mx: new Float64Array(span).fill(-Infinity) }; merged.set(grp, m); }
      const vlo = Math.min(pa, pb), vhi = Math.max(pa, pb);
      if (vlo < m.mn[col]) m.mn[col] = vlo;
      if (vhi > m.mx[col]) m.mx[col] = vhi;
      continue;
    }
    const v0 = Math.min(pa, pb);
    const h = Math.max(1, Math.abs(pb - pa));
    const u0 = cu - th / 2;
    if (sw) grp.b.push4(v0, u0, h, th);
    else grp.b.push4(u0, v0, th, h);
    count++;
  }
  if (merged) {
    for (const [grp, m] of merged) {
      for (let col = 0; col < span; col++) {
        if (m.mn[col] === Infinity) continue;
        const uu = uRectStart + col - 1;
        const h = Math.max(1, m.mx[col] - m.mn[col]);
        if (sw) grp.b.push4(m.mn[col], uu, h, 1); else grp.b.push4(uu, m.mn[col], 1, h);
        count++;
      }
    }
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    const thin = !!merged;
    out.push({
      k: 'rects', pts: grp.b.finish(), fill: grp.fill, stroke: thin ? null : grp.stroke, strokeWidth: 1, alpha: grp.alpha,
    });
  }
}

function emitSegments(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  // line with `from`: vertical (or horizontal if sideways) segment per row
  const sw = pm.sideways;
  const u = (sw ? pm.ys : pm.xs) as Float64Array;
  const a = (sw ? pm.x0 : pm.y0) as Float64Array;
  const bArr = (sw ? pm.x1 : pm.y1) as Float64Array;
  if (!u || !a || !bArr) return;
  const su = sw ? c.sy : c.sx;
  const sv = sw ? c.sx : c.sy;
  const du = sw ? c.yd : c.xd;
  const sorted = sw ? pm.sortedY : pm.sortedX;
  const widthPx = sw ? c.rect.h : c.rect.w;
  const [lo, hi] = rowRange(u, sorted, du[0], du[1], 1);
  const dense = (hi - lo) > widthPx * 1.2;
  const g = new Grouper(pm.color, null, pm.opacity);
  const lineW = numAt(pm.width, 0, 1);
  const merged = dense ? new Map<Group, { mn: Float64Array; mx: Float64Array }>() : null;
  const uStart = sw ? c.rect.y : c.rect.x;
  const span = Math.ceil(widthPx) + 3;
  let count = 0;
  for (let i = lo; i < hi; i++) {
    const uu = u[i], va = a[i], vb = bArr[i];
    if (uu !== uu || va !== va || vb !== vb) continue;
    const cu = su(uu);
    const pa = sv(va), pb = sv(vb);
    const grp = g.get(i);
    if (merged) {
      const col = Math.floor(cu - uStart) + 1;
      if (col < 0 || col >= span) continue;
      let m = merged.get(grp);
      if (!m) { m = { mn: new Float64Array(span).fill(Infinity), mx: new Float64Array(span).fill(-Infinity) }; merged.set(grp, m); }
      const vlo = Math.min(pa, pb), vhi = Math.max(pa, pb);
      if (vlo < m.mn[col]) m.mn[col] = vlo;
      if (vhi > m.mx[col]) m.mx[col] = vhi;
      continue;
    }
    if (sw) grp.b.push4(pa, cu, pb, cu); else grp.b.push4(cu, pa, cu, pb);
    count++;
  }
  if (merged) {
    for (const [grp, m] of merged) {
      for (let col = 0; col < span; col++) {
        if (m.mn[col] === Infinity) continue;
        const uu = uStart + col - 1 + 0.5;
        if (sw) grp.b.push4(m.mn[col], uu, m.mx[col], uu); else grp.b.push4(uu, m.mn[col], uu, m.mx[col]);
        count++;
      }
    }
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    out.push({ k: 'segs', pts: grp.b.finish(), color: grp.fill ?? c.theme.fg, width: lineW, alpha: grp.alpha, dash: pm.dash });
  }
}

// ---------------------------------------------------------------- dots, text, rules, arrows, bands

function emitDots(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const xs = pm.xs, ys = pm.ys;
  if (!xs || !ys) return;
  const [lo, hi] = rowRange(xs, pm.sortedX, c.xd[0], c.xd[1], 1);
  const g = new Grouper(pm.fill ?? pm.color, pm.stroke, pm.opacity);
  const r = c.rect;
  const dense = hi - lo > 30000;
  const W = Math.ceil(r.w) + 2, H = Math.ceil(r.h) + 2;
  const grid = dense ? new Uint16Array(W * H) : null;
  const ids = new Map<Group, number>();
  let count = 0;
  for (let i = lo; i < hi; i++) {
    if (xs[i] !== xs[i] || ys[i] !== ys[i]) continue;
    const x = c.sx(xs[i]), y = c.sy(ys[i]);
    const rad = numAt(pm.size, i, 5) / 2;
    if (!inRect(x, y, r, rad + 1)) continue;
    const grp = g.get(i);
    if (grid) {
      let id = ids.get(grp);
      if (!id) { id = ids.size + 1; ids.set(grp, id); }
      const key = Math.max(0, Math.min(W - 1, Math.floor(x - r.x))) + Math.max(0, Math.min(H - 1, Math.floor(y - r.y))) * W;
      if (grid[key] === id) continue;
      grid[key] = id;
    }
    grp.b.push3(x, y, rad);
    count++;
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    out.push({ k: 'dots', pts: grp.b.finish(), fill: grp.fill, stroke: grp.stroke, strokeWidth: 1, alpha: grp.alpha });
  }
}

function emitText(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const xs = pm.xs, ys = pm.ys;
  if (!xs || !ys) return;
  const [lo, hi] = rowRange(xs, pm.sortedX, c.xd[0], c.xd[1], 0);
  let count = 0;
  for (let i = lo; i < hi && count < 3000; i++) {
    if (xs[i] !== xs[i] || ys[i] !== ys[i]) continue;
    const x = c.sx(xs[i]), y = c.sy(ys[i]);
    if (!inRect(x, y, c.rect, 20)) continue;
    const text = strAt(pm.text, i) ?? '';
    if (text === '') continue;
    out.push({
      k: 'text', x, y, text, color: strAt(pm.color, i) ?? c.theme.fg, size: numAt(pm.size, i, c.fontSize),
      align: pm.align, alpha: numAt(pm.opacity, i, 1),
    });
    count++;
  }
  c.stats.points += count;
}

function emitRules(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const horiz = pm.kind === 'rule';
  const vals = horiz ? pm.ys : pm.xs;
  if (!vals) return;
  const g = new Grouper(pm.color, null, pm.opacity);
  const r = c.rect;
  const seen = new Set<number>();
  let count = 0;
  for (let i = 0; i < vals.length && count < 5000; i++) {
    const v = vals[i];
    if (v !== v) continue;
    const p = horiz ? c.sy(v) : c.sx(v);
    if (!Number.isFinite(p) || seen.has(Math.round(p * 4))) continue;
    if (horiz ? (p < r.y - 1 || p > r.y + r.h + 1) : (p < r.x - 1 || p > r.x + r.w + 1)) continue;
    seen.add(Math.round(p * 4));
    const grp = g.get(i);
    if (horiz) grp.b.push4(r.x, p, r.x + r.w, p); else grp.b.push4(p, r.y, p, r.y + r.h);
    count++;
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    out.push({ k: 'segs', pts: grp.b.finish(), color: grp.fill ?? c.theme.fg, width: numAt(pm.width, 0, 1), alpha: grp.alpha, dash: pm.dash });
  }
}

function emitArrows(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const n = pm.n;
  const g = new Grouper(pm.color, null, pm.opacity);
  const heads = new Map<Group, PtsBuilder>();
  const head = numAt(pm.size, 0, 7);
  const lineW = numAt(pm.width, 0, 1.5);
  let count = 0;
  for (let i = 0; i < n && count < 20000; i++) {
    let x0: number, y0: number, x1: number, y1: number;
    if (pm.xs) { x0 = x1 = c.sx(pm.xs[i]); y0 = c.sy(pm.y0![i]); y1 = c.sy(pm.y1![i]); }
    else { x0 = c.sx(pm.x0![i]); y0 = c.sy(pm.y0![i]); x1 = c.sx(pm.x1![i]); y1 = c.sy(pm.y1![i]); }
    if (!(x0 === x0 && y0 === y0 && x1 === x1 && y1 === y1)) continue;
    if (!inRect(x1, y1, c.rect, 40) && !inRect(x0, y0, c.rect, 40)) continue;
    const dx = x1 - x0, dy = y1 - y0;
    const len = Math.hypot(dx, dy);
    if (len < 1) continue;
    const ux = dx / len, uy = dy / len;
    const grp = g.get(i);
    const sx = x1 - ux * head * 0.8, sy = y1 - uy * head * 0.8;
    grp.b.push4(x0, y0, sx, sy);
    let hb = heads.get(grp);
    if (!hb) { hb = new PtsBuilder(64); heads.set(grp, hb); }
    const nx = -uy * head * 0.45, ny = ux * head * 0.45;
    hb.push2(x1, y1); hb.push2(sx + nx, sy + ny); hb.push2(sx - nx, sy - ny); hb.push2(NaN, NaN);
    count++;
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    const color = grp.fill ?? c.theme.fg;
    out.push({ k: 'segs', pts: grp.b.finish(), color, width: lineW, alpha: grp.alpha, dash: null });
    const hb = heads.get(grp);
    if (hb) out.push({ k: 'fillpoly', pts: hb.finish(), fill: color, alpha: grp.alpha, stroke: null, strokeWidth: 0 });
  }
}

function emitBands(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const vertical = pm.kind === 'vband'; // spans x range, full height
  const a = vertical ? pm.x0 : pm.y0, b = vertical ? pm.x1 : pm.y1;
  if (!a || !b) return;
  const g = new Grouper(pm.fill ?? pm.color, null, pm.opacity);
  const r = c.rect;
  let count = 0;
  for (let i = 0; i < a.length && count < 20000; i++) {
    if (a[i] !== a[i] || b[i] !== b[i]) continue;
    const p0 = vertical ? c.sx(a[i]) : c.sy(a[i]);
    const p1 = vertical ? c.sx(b[i]) : c.sy(b[i]);
    const lo = Math.min(p0, p1), hi = Math.max(p0, p1);
    if (vertical ? (hi < r.x || lo > r.x + r.w) : (hi < r.y || lo > r.y + r.h)) continue;
    const grp = g.get(i);
    const w = Math.max(1, hi - lo);
    if (vertical) grp.b.push4(lo, r.y, w, r.h); else grp.b.push4(r.x, lo, r.w, w);
    count++;
  }
  c.stats.points += count;
  for (const grp of g.groups) {
    if (grp.b.count === 0) continue;
    out.push({ k: 'rects', pts: grp.b.finish(), fill: grp.fill, stroke: null, strokeWidth: 0, alpha: grp.alpha });
  }
}

// ---------------------------------------------------------------- heatmap cells

const imageCache = new WeakMap<CellGrid, { key: string; w: number; h: number; data: Uint8ClampedArray }>();

function edgesOf(centers: Float64Array): Float64Array {
  const n = centers.length;
  const e = new Float64Array(n + 1);
  if (n === 1) { e[0] = centers[0] - 0.5; e[1] = centers[0] + 0.5; return e; }
  for (let i = 1; i < n; i++) e[i] = (centers[i - 1] + centers[i]) / 2;
  e[0] = centers[0] - (centers[1] - centers[0]) / 2;
  e[n] = centers[n - 1] + (centers[n - 1] - centers[n - 2]) / 2;
  return e;
}

export function cellImage(cell: CellGrid, theme: ChartTheme): { w: number; h: number; data: Uint8ClampedArray } {
  const pal = getPalette(cell.palette, theme);
  const key = `${cell.palette}|${theme.bg}|${theme.accent}`;
  const hit = imageCache.get(cell);
  if (hit && hit.key === key) return hit;
  const nx = cell.xs.length, ny = cell.ys.length;
  const data = new Uint8ClampedArray(nx * ny * 4);
  const span = cell.hi - cell.lo;
  for (let ix = 0; ix < nx; ix++) {
    for (let iy = 0; iy < ny; iy++) {
      const z = cell.z[ix * ny + iy];
      const row = ny - 1 - iy; // y grows upward
      const o = (row * nx + ix) * 4;
      if (z !== z) { data[o + 3] = 0; continue; }
      const t = Math.max(0, Math.min(255, Math.round(((z - cell.lo) / span) * 255)));
      data[o] = pal.rgba[t * 4]; data[o + 1] = pal.rgba[t * 4 + 1]; data[o + 2] = pal.rgba[t * 4 + 2]; data[o + 3] = 255;
    }
  }
  const img = { key, w: nx, h: ny, data };
  imageCache.set(cell, img);
  return img;
}

function emitCells(pm: PreparedMark, c: EmitCtx, out: DrawCmd[]): void {
  const cell = pm.cell;
  if (!cell || cell.xs.length === 0 || cell.ys.length === 0) return;
  const ex = edgesOf(cell.xs), ey = edgesOf(cell.ys);
  const nx = cell.xs.length, ny = cell.ys.length;
  const alpha = numAt(pm.opacity, 0, 1);
  if (!c.xLog && !c.yLog && cell.regularX && cell.regularY) {
    const img = cellImage(cell, c.theme);
    const xa = c.sx(ex[0]), xb = c.sx(ex[nx]);
    const ya = c.sy(ey[0]), yb = c.sy(ey[ny]);
    out.push({
      k: 'image', rect: { x: Math.min(xa, xb), y: Math.min(ya, yb), w: Math.abs(xb - xa), h: Math.abs(yb - ya) },
      w: img.w, h: img.h, data: img.data, alpha, smooth: false,
    });
    c.stats.points += nx * ny;
    return;
  }
  const pal = getPalette(cell.palette, c.theme);
  const span = cell.hi - cell.lo;
  const builders: PtsBuilder[] = [];
  for (let ix = 0; ix < nx; ix++) {
    const x0 = c.sx(ex[ix]), x1 = c.sx(ex[ix + 1]);
    if (Math.max(x0, x1) < c.rect.x || Math.min(x0, x1) > c.rect.x + c.rect.w) continue;
    for (let iy = 0; iy < ny; iy++) {
      const z = cell.z[ix * ny + iy];
      if (z !== z) continue;
      const y0 = c.sy(ey[iy]), y1 = c.sy(ey[iy + 1]);
      if (Math.max(y0, y1) < c.rect.y || Math.min(y0, y1) > c.rect.y + c.rect.h) continue;
      const t = Math.max(0, Math.min(255, Math.round(((z - cell.lo) / span) * 255)));
      (builders[t] ??= new PtsBuilder(64)).push4(Math.min(x0, x1), Math.min(y0, y1), Math.abs(x1 - x0) + 0.5, Math.abs(y1 - y0) + 0.5);
    }
  }
  builders.forEach((b, t) => {
    if (b && b.count > 0) out.push({ k: 'rects', pts: b.finish(), fill: pal.css[t], stroke: null, strokeWidth: 0, alpha });
  });
}

// ---------------------------------------------------------------- dispatcher

export function emitMark(pm: PreparedMark, c: EmitCtx): DrawCmd[] {
  const out: DrawCmd[] = [];
  switch (pm.kind) {
    case 'line':
      if ((pm.sideways ? pm.x0 : pm.y0)) emitSegments(pm, c, out); else emitSeries(pm, c, out);
      break;
    case 'step': case 'area': case 'band': emitSeries(pm, c, out); break;
    case 'bar': case 'box': emitBars(pm, c, out); break;
    case 'dot': emitDots(pm, c, out); break;
    case 'text': emitText(pm, c, out); break;
    case 'rule': case 'vrule': emitRules(pm, c, out); break;
    case 'arrow': emitArrows(pm, c, out); break;
    case 'vband': case 'hband': emitBands(pm, c, out); break;
    case 'cell': emitCells(pm, c, out); break;
  }
  return out;
}
