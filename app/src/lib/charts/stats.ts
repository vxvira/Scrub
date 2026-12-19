// Table-producing statistics used by `stat` directives (histogram, kde, boxstats, grid).
// All functions are pure and work on whole columns.

import type { Column, Dataset } from './types.ts';

export interface StatSpec {
  min: number;
  max: number;
  outputs: string[][]; // column names per returned table
  doc: string;
}

export const STAT_SPECS: Record<string, StatSpec> = {
  histogram: {
    min: 1,
    max: 3,
    outputs: [['lo', 'hi', 'mid', 'count', 'density', 'peak']],
    doc: 'histogram(values, bins?, weights?)  bins=0 or omitted: automatic (Freedman-Diaconis)',
  },
  kde: {
    min: 1,
    max: 3,
    outputs: [['pos', 'label', 'y', 'density']],
    doc: 'kde(values, points?, groups?)  gaussian density per group, scaled to max 1',
  },
  boxstats: {
    min: 1,
    max: 2,
    outputs: [
      ['pos', 'label', 'n', 'q1', 'median', 'q3', 'lo', 'hi', 'mean'],
      ['pos', 'label', 'value'],
    ],
    doc: 'boxstats(values, groups?)  returns summary table and outlier table',
  },
  grid: {
    min: 3,
    max: 5,
    outputs: [['x', 'y', 'z']],
    doc: 'grid(x, y, z, xbins?, ybins?)  mean of z per cell; unique values form the grid when bins are 0',
  },
};

type Vec = Float64Array | string[];

function num(col: Float64Array): Column {
  return { kind: 'num', data: col };
}

function table(rows: number, cols: Record<string, Column>): Dataset {
  return { rows, cols };
}

function finiteSorted(v: ArrayLike<number>): Float64Array {
  let n = 0;
  for (let i = 0; i < v.length; i++) if (Number.isFinite(v[i])) n++;
  const out = new Float64Array(n);
  let k = 0;
  for (let i = 0; i < v.length; i++) if (Number.isFinite(v[i])) out[k++] = v[i];
  out.sort();
  return out;
}

/** linear-interpolated quantile (type 7) of an ascending array */
export function quantileSorted(s: ArrayLike<number>, q: number): number {
  const n = s.length;
  if (n === 0) return NaN;
  if (n === 1) return s[0];
  const h = (n - 1) * q;
  const lo = Math.floor(h);
  const hi = Math.ceil(h);
  return s[lo] + (s[hi] - s[lo]) * (h - lo);
}

export function stdDev(v: ArrayLike<number>): number {
  let n = 0, mean = 0, m2 = 0;
  for (let i = 0; i < v.length; i++) {
    const x = v[i];
    if (!Number.isFinite(x)) continue;
    n++;
    const d = x - mean;
    mean += d / n;
    m2 += d * (x - mean);
  }
  return n > 1 ? Math.sqrt(m2 / (n - 1)) : n === 1 ? 0 : NaN;
}

/** group assignment: group index per row plus labels; numbers ascend, text keeps first appearance */
export function groupRows(by: Vec | undefined, n: number): { g: Int32Array; labels: string[] } {
  const g = new Int32Array(n);
  if (!by) return { g, labels: [''] };
  if (typeof by[0] === 'string' || (by as string[]).length === 0 || Array.isArray(by)) {
    const map = new Map<string, number>();
    const labels: string[] = [];
    for (let i = 0; i < n; i++) {
      const k = String((by as string[])[i] ?? '');
      let id = map.get(k);
      if (id === undefined) { id = labels.length; map.set(k, id); labels.push(k); }
      g[i] = id;
    }
    return { g, labels };
  }
  const arr = by as Float64Array;
  const uniq = Array.from(new Set(Array.from(arr.subarray(0, n)).filter((x) => !Number.isNaN(x)))).sort((a, b) => a - b);
  const map = new Map<number, number>();
  uniq.forEach((u, i) => map.set(u, i));
  for (let i = 0; i < n; i++) g[i] = map.get(arr[i]) ?? -1;
  return { g, labels: uniq.map((u) => String(u)) };
}

export function histogram(values: Float64Array, bins: number, weights?: Float64Array): Dataset {
  const fin: number[] = [];
  for (let i = 0; i < values.length; i++) if (Number.isFinite(values[i])) fin.push(values[i]);
  if (fin.length === 0) {
    return table(0, { lo: num(new Float64Array(0)), hi: num(new Float64Array(0)), mid: num(new Float64Array(0)),
      count: num(new Float64Array(0)), density: num(new Float64Array(0)), peak: num(new Float64Array(0)) });
  }
  let mn = Infinity, mx = -Infinity;
  for (const v of fin) { if (v < mn) mn = v; if (v > mx) mx = v; }
  let nb = Math.floor(bins);
  if (!(nb >= 1)) {
    const s = Float64Array.from(fin).sort();
    const iqr = quantileSorted(s, 0.75) - quantileSorted(s, 0.25);
    const fd = iqr > 0 ? (2 * iqr) / Math.cbrt(fin.length) : 0;
    nb = fd > 0 ? Math.ceil((mx - mn) / fd) : Math.ceil(Math.log2(fin.length) + 1);
    nb = Math.max(1, Math.min(200, nb));
  }
  nb = Math.min(nb, 100000);
  const span = mx - mn;
  const width = span > 0 ? span / nb : 1;
  if (span === 0) nb = 1;
  const lo = new Float64Array(nb), hi = new Float64Array(nb), mid = new Float64Array(nb);
  const count = new Float64Array(nb);
  for (let b = 0; b < nb; b++) {
    lo[b] = mn + b * width;
    hi[b] = mn + (b + 1) * width;
    mid[b] = (lo[b] + hi[b]) / 2;
  }
  let total = 0;
  for (let i = 0; i < values.length; i++) {
    const v = values[i];
    if (!Number.isFinite(v)) continue;
    const w = weights ? weights[i] : 1;
    if (!Number.isFinite(w)) continue;
    let b = span > 0 ? Math.floor((v - mn) / width) : 0;
    if (b >= nb) b = nb - 1;
    if (b < 0) b = 0;
    count[b] += w;
    total += w;
  }
  const density = new Float64Array(nb);
  const peak = new Float64Array(nb);
  let top = -Infinity;
  for (let b = 0; b < nb; b++) if (count[b] > top) top = count[b];
  for (let b = 0; b < nb; b++) {
    density[b] = total > 0 ? count[b] / (total * width) : 0;
    peak[b] = count[b] === top ? 1 : 0;
  }
  return table(nb, { lo: num(lo), hi: num(hi), mid: num(mid), count: num(count), density: num(density), peak: num(peak) });
}

export function kde(values: Float64Array, points: number, by?: Vec): Dataset {
  const n = values.length;
  const P = Math.max(8, Math.min(1024, Math.floor(points) || 64));
  const { g, labels } = groupRows(by, n);
  const pos: number[] = [], label: string[] = [], y: number[] = [], dens: number[] = [];
  for (let gi = 0; gi < labels.length; gi++) {
    const vals: number[] = [];
    for (let i = 0; i < n; i++) if (g[i] === gi && Number.isFinite(values[i])) vals.push(values[i]);
    if (vals.length === 0) continue;
    // deterministic subsample for speed
    const stride = Math.ceil(vals.length / 4000);
    const sample: number[] = [];
    for (let i = 0; i < vals.length; i += stride) sample.push(vals[i]);
    const sorted = Float64Array.from(vals).sort();
    const sd = stdDev(sorted);
    const iqr = quantileSorted(sorted, 0.75) - quantileSorted(sorted, 0.25);
    let spread = Math.min(sd, iqr / 1.34);
    if (!(spread > 0)) spread = sd > 0 ? sd : 1;
    const h = Math.max(1e-12, 0.9 * spread * Math.pow(vals.length, -0.2));
    const lo = sorted[0] - h, hiV = sorted[sorted.length - 1] + h;
    const dens0: number[] = [];
    let mxd = 0;
    for (let p = 0; p < P; p++) {
      const yy = lo + ((hiV - lo) * p) / (P - 1);
      let s = 0;
      for (const v of sample) { const u = (yy - v) / h; s += Math.exp(-0.5 * u * u); }
      s /= sample.length * h * Math.sqrt(2 * Math.PI);
      dens0.push(s);
      if (s > mxd) mxd = s;
      y.push(yy);
      pos.push(gi);
      label.push(labels[gi]);
    }
    for (const s of dens0) dens.push(mxd > 0 ? s / mxd : 0);
  }
  return table(pos.length, {
    pos: num(Float64Array.from(pos)),
    label: { kind: 'text', data: label },
    y: num(Float64Array.from(y)),
    density: num(Float64Array.from(dens)),
  });
}

export function boxstats(values: Float64Array, by?: Vec): [Dataset, Dataset] {
  const n = values.length;
  const { g, labels } = groupRows(by, n);
  const sp: number[] = [], sl: string[] = [], sn: number[] = [], q1: number[] = [], med: number[] = [],
    q3: number[] = [], lo: number[] = [], hi: number[] = [], mean: number[] = [];
  const op: number[] = [], ol: string[] = [], ov: number[] = [];
  for (let gi = 0; gi < labels.length; gi++) {
    const vals: number[] = [];
    for (let i = 0; i < n; i++) if (g[i] === gi && Number.isFinite(values[i])) vals.push(values[i]);
    if (vals.length === 0) continue;
    const s = Float64Array.from(vals).sort();
    const a = quantileSorted(s, 0.25), m = quantileSorted(s, 0.5), b = quantileSorted(s, 0.75);
    const iqr = b - a;
    const fenceLo = a - 1.5 * iqr, fenceHi = b + 1.5 * iqr;
    let wl = Infinity, wh = -Infinity, sum = 0;
    for (const v of s) {
      sum += v;
      if (v >= fenceLo && v < wl) wl = v;
      if (v <= fenceHi && v > wh) wh = v;
      if (v < fenceLo || v > fenceHi) { op.push(gi); ol.push(labels[gi]); ov.push(v); }
    }
    sp.push(gi); sl.push(labels[gi]); sn.push(s.length);
    q1.push(a); med.push(m); q3.push(b); lo.push(wl); hi.push(wh); mean.push(sum / s.length);
  }
  const f = (a: number[]) => num(Float64Array.from(a));
  return [
    table(sp.length, { pos: f(sp), label: { kind: 'text', data: sl }, n: f(sn), q1: f(q1), median: f(med), q3: f(q3), lo: f(lo), hi: f(hi), mean: f(mean) }),
    table(op.length, { pos: f(op), label: { kind: 'text', data: ol }, value: f(ov) }),
  ];
}

export function grid(x: Float64Array, y: Float64Array, z: Float64Array, bx: number, by: number): Dataset {
  const n = Math.min(x.length, y.length, z.length);
  const axis = (v: Float64Array, bins: number): { centers: number[]; idx: (val: number) => number } => {
    let mn = Infinity, mx = -Infinity;
    for (let i = 0; i < n; i++) { const q = v[i]; if (Number.isFinite(q)) { if (q < mn) mn = q; if (q > mx) mx = q; } }
    if (!Number.isFinite(mn)) return { centers: [], idx: () => -1 };
    if (!(bins >= 1)) {
      const set = new Set<number>();
      for (let i = 0; i < n; i++) { if (Number.isFinite(v[i])) set.add(v[i]); if (set.size > 4096) break; }
      if (set.size <= 4096) {
        const u = Array.from(set).sort((a, b) => a - b);
        const m = new Map<number, number>();
        u.forEach((q, i) => m.set(q, i));
        return { centers: u, idx: (val) => m.get(val) ?? -1 };
      }
      bins = 100;
    }
    const nb = Math.floor(bins);
    const w = mx > mn ? (mx - mn) / nb : 1;
    const centers: number[] = [];
    for (let b = 0; b < nb; b++) centers.push(mn + (b + 0.5) * w);
    return { centers, idx: (val) => { if (!Number.isFinite(val)) return -1; const b = Math.floor((val - mn) / w); return b >= nb ? nb - 1 : b < 0 ? 0 : b; } };
  };
  const ax = axis(x, bx), ay = axis(y, by);
  const nx = ax.centers.length, ny = ay.centers.length;
  const sum = new Float64Array(nx * ny), cnt = new Float64Array(nx * ny);
  for (let i = 0; i < n; i++) {
    const a = ax.idx(x[i]), b = ay.idx(y[i]);
    if (a < 0 || b < 0 || !Number.isFinite(z[i])) continue;
    sum[a * ny + b] += z[i];
    cnt[a * ny + b]++;
  }
  const ox = new Float64Array(nx * ny), oy = new Float64Array(nx * ny), oz = new Float64Array(nx * ny);
  for (let a = 0; a < nx; a++) {
    for (let b = 0; b < ny; b++) {
      const k = a * ny + b;
      ox[k] = ax.centers[a];
      oy[k] = ay.centers[b];
      oz[k] = cnt[k] > 0 ? sum[k] / cnt[k] : NaN;
    }
  }
  return table(nx * ny, { x: num(ox), y: num(oy), z: num(oz) });
}

export { finiteSorted };
