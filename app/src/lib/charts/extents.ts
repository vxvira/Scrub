// Data extents of prepared marks, used for axis autoscaling.

import { rowRange } from './decimate.ts';
import type { PreparedMark } from './prepare.ts';

export type Extent = [number, number];

function halfData(m: PreparedMark, i: number): number {
  if (m.kind !== 'bar' && m.kind !== 'box') return 0;
  if (m.widthUnit === 'px') return 0;
  const w = m.width === null ? (m.widthUnit === 'slot' ? 0.8 : 0) : typeof m.width === 'number' ? m.width : m.width[i];
  const wd = m.widthUnit === 'slot' ? w * m.slot : w;
  return wd === wd ? wd / 2 : 0;
}

function merge(e: Extent | null, lo: number, hi: number): Extent | null {
  if (!(lo <= hi)) return e;
  if (!e) return [lo, hi];
  if (lo < e[0]) e[0] = lo;
  if (hi > e[1]) e[1] = hi;
  return e;
}

function scan(a: Float64Array | null, from: number, to: number, log: boolean, e: Extent | null): Extent | null {
  if (!a) return e;
  let lo = Infinity, hi = -Infinity;
  for (let i = from; i < to; i++) {
    const v = a[i];
    if (v !== v || (log && v <= 0) || v === Infinity || v === -Infinity) continue;
    if (v < lo) lo = v;
    if (v > hi) hi = v;
  }
  return merge(e, lo, hi);
}

/** u +- half thickness (bars), over rows [from, to) */
function scanPadded(m: PreparedMark, a: Float64Array | null, from: number, to: number, log: boolean, e: Extent | null): Extent | null {
  if (!a) return e;
  if (m.kind !== 'bar' && m.kind !== 'box') return scan(a, from, to, log, e);
  let lo = Infinity, hi = -Infinity;
  for (let i = from; i < to; i++) {
    const v = a[i];
    if (v !== v) continue;
    const h = halfData(m, i);
    if (log && v - h <= 0) { if (v > 0 && v < lo) lo = v; if (v + h > hi) hi = v + h; continue; }
    if (v - h < lo) lo = v - h;
    if (v + h > hi) hi = v + h;
  }
  return merge(e, lo, hi);
}

const xCache = new WeakMap<PreparedMark, Extent | null>();
const yCache = new WeakMap<PreparedMark, Map<boolean, Extent | null>>();

export function markXExtent(m: PreparedMark): Extent | null {
  if (m.reference) return null;
  if (xCache.has(m)) return xCache.get(m)!;
  let e: Extent | null = null;
  if (m.cell) {
    const xs = m.cell.xs;
    if (xs.length > 0) {
      const d = xs.length > 1 ? (xs[1] - xs[0]) / 2 : 0.5;
      const dl = xs.length > 1 ? (xs[xs.length - 1] - xs[xs.length - 2]) / 2 : 0.5;
      e = [xs[0] - d, xs[xs.length - 1] + dl];
    }
  } else if (m.sideways) {
    e = scan(m.x0, 0, m.n, false, e);
    e = scan(m.x1, 0, m.n, false, e);
  } else {
    e = scanPadded(m, m.xs, 0, m.n, false, e);
    e = scan(m.x0, 0, m.n, false, e);
    e = scan(m.x1, 0, m.n, false, e);
  }
  xCache.set(m, e);
  return e;
}

/** y extent of the rows whose x is inside [x0, x1]; sideways marks use all rows */
export function markYExtent(m: PreparedMark, x0: number, x1: number, log: boolean): Extent | null {
  if (m.reference) return null;
  if (m.cell) {
    const ys = m.cell.ys;
    if (ys.length === 0) return null;
    const d = ys.length > 1 ? (ys[1] - ys[0]) / 2 : 0.5;
    const dl = ys.length > 1 ? (ys[ys.length - 1] - ys[ys.length - 2]) / 2 : 0.5;
    return [ys[0] - d, ys[ys.length - 1] + dl];
  }
  const full = (): Extent | null => {
    let e: Extent | null = null;
    if (m.sideways) e = scanPadded(m, m.ys, 0, m.n, log, e);
    else { e = scan(m.ys, 0, m.n, log, e); e = scan(m.y0, 0, m.n, log, e); e = scan(m.y1, 0, m.n, log, e); }
    return e;
  };
  if (m.sideways || !m.xs) {
    let c = yCache.get(m);
    if (!c) { c = new Map(); yCache.set(m, c); }
    if (!c.has(log)) c.set(log, full());
    return c.get(log) ?? null;
  }
  const xe = markXExtent(m);
  if (xe && x0 <= xe[0] && x1 >= xe[1]) {
    let c = yCache.get(m);
    if (!c) { c = new Map(); yCache.set(m, c); }
    if (!c.has(log)) c.set(log, full());
    return c.get(log) ?? null;
  }
  let from = 0, to = m.n;
  const xs = m.xs;
  let e: Extent | null = null;
  if (m.sortedX) {
    [from, to] = rowRange(xs, true, x0, x1, 0);
    e = scan(m.ys, from, to, log, e);
    e = scan(m.y0, from, to, log, e);
    e = scan(m.y1, from, to, log, e);
    return e;
  }
  // unsorted: filter rows by x
  let lo = Infinity, hi = -Infinity;
  const arrs = [m.ys, m.y0, m.y1].filter((a): a is Float64Array => !!a);
  for (let i = 0; i < m.n; i++) {
    const x = xs[i];
    if (!(x >= x0 && x <= x1)) continue;
    for (const a of arrs) {
      const v = a[i];
      if (v !== v || (log && v <= 0) || v === Infinity || v === -Infinity) continue;
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
  }
  return merge(e, lo, hi);
}
