// Windowed loading for plots of very large tables. Instead of reading whole column files into memory, only the rows of
// the visible x-range are read (by byte range, found with a binary search over the sorted x column) and thinned to about
// one point per pixel column. Panning and zooming fetch a new window. Eligible chart types: the line family (line, step,
// area, band, equity), candles / ohlc and volume. Everything else, and plots with compress_gaps, load as before.

import type { Column, Dataset, PlotColumnJson, PlotJson, PlotLayerJson } from './types.ts';

export interface RangeReader {
  /** size of a file in bytes */
  size(file: string): Promise<number>;
  /** `length` bytes starting at `offset` (fewer at the end of the file) */
  read(file: string, offset: number, length: number): Promise<Uint8Array>;
}

export type WinKind = 'line' | 'ohlc' | 'volume';

export interface WinCol {
  role: string;
  file: string;
  dtype: string;
  source?: string;
}

export interface WinLayer {
  /** index into plot.layers */
  index: number;
  kind: WinKind;
  rows: number;
  xRole: string;
  /** the role whose extremes pick the kept rows of a line */
  primary: string;
  cols: WinCol[];
}

const LINE_TYPES = new Set(['line', 'step', 'area', 'band', 'equity']);
const OHLC_TYPES = new Set(['candles', 'ohlc']);
const FETCH_ROWS = 1 << 20;

function widthOf(dtype: string): number {
  switch (dtype) {
    case 'f64': case 'i64': case 'time': return 8;
    case 'i32': case 'f32': return 4;
    case 'bool': case 'u8': return 1;
    default: return 0;
  }
}

/** Raw column bytes -> numbers (time columns become epoch milliseconds, like data.ts does). */
export function decodeColumn(bytes: Uint8Array, dtype: string): Float64Array {
  const w = widthOf(dtype);
  const n = Math.floor(bytes.byteLength / w);
  let buf = bytes.buffer as ArrayBuffer;
  let off = bytes.byteOffset;
  if (off % w !== 0) { buf = buf.slice(off, off + n * w); off = 0; }
  const out = new Float64Array(n);
  switch (dtype) {
    case 'f64': out.set(new Float64Array(buf, off, n)); break;
    case 'f32': out.set(new Float32Array(buf, off, n)); break;
    case 'i32': out.set(new Int32Array(buf, off, n)); break;
    case 'bool': case 'u8': for (let i = 0; i < n; i++) out[i] = new Uint8Array(buf, off, n)[i] ? 1 : 0; break;
    case 'time': { const a = new BigInt64Array(buf, off, n); for (let i = 0; i < n; i++) out[i] = Number(a[i]) / 1e6; break; }
    default: { const a = new BigInt64Array(buf, off, n); for (let i = 0; i < n; i++) out[i] = Number(a[i]); }
  }
  return out;
}

function layerKind(l: PlotLayerJson): { kind: WinKind; xRole: string; primary: string } | null {
  const roles = Object.keys(l.columns ?? {});
  const has = (r: string) => roles.includes(r);
  if (OHLC_TYPES.has(l.type)) {
    return ['time', 'open', 'high', 'low', 'close'].every(has) ? { kind: 'ohlc', xRole: 'time', primary: 'close' } : null;
  }
  if (l.type === 'volume') return has('time') && has('volume') ? { kind: 'volume', xRole: 'time', primary: 'volume' } : null;
  if (LINE_TYPES.has(l.type)) {
    const xRole = has('time') ? 'time' : has('x') ? 'x' : '';
    if (!xRole) return null;
    const value = roles.filter((r) => r !== xRole);
    const primary = ['y', 'equity', 'mid', 'hi', 'lo'].find((r) => value.includes(r)) ?? value[0];
    return primary ? { kind: 'line', xRole, primary } : null;
  }
  return null;
}

async function sampledSorted(reader: RangeReader, c: WinCol, rows: number): Promise<boolean> {
  const w = widthOf(c.dtype);
  const probes = 48;
  let prev = -Infinity;
  for (let k = 0; k < probes; k++) {
    const i = Math.min(rows - 1, Math.floor((k * (rows - 1)) / (probes - 1)));
    const v = decodeColumn(await reader.read(c.file, i * w, w), c.dtype)[0]!;
    if (v !== v) return false;
    if (v < prev) return false;
    prev = v;
  }
  return true;
}

/** Layers of `plot` worth windowing (at least `threshold` rows, numeric columns in files, sorted x), by layer index. */
export async function planWindowed(
  plot: PlotJson, threshold: number, resolve: (file: string) => string, reader: RangeReader,
): Promise<Map<number, WinLayer>> {
  const out = new Map<number, WinLayer>();
  if (!(threshold > 0) || (plot.options as Record<string, unknown> | undefined)?.compress_gaps) return out;
  const layers = plot.layers ?? [];
  for (let index = 0; index < layers.length; index++) {
    const l = layers[index]!;
    if ((l.rows ?? plot.rows ?? 0) < threshold || (l.options as Record<string, unknown> | undefined)?.compress_gaps) continue;
    const k = layerKind(l);
    if (!k) continue;
    const cols: WinCol[] = [];
    let ok = true;
    for (const [role, c] of Object.entries(l.columns) as [string, PlotColumnJson][]) {
      if (!c.file || widthOf(c.dtype) === 0 || c.dtype === 'bool') { ok = false; break; }
      cols.push({ role, file: resolve(c.file), dtype: c.dtype, ...(c.source ? { source: c.source } : {}) });
    }
    if (!ok) continue;
    try {
      const x = cols.find((c) => c.role === k.xRole)!;
      const rows = Math.floor((await reader.size(x.file)) / widthOf(x.dtype));
      if (rows < threshold) continue;
      if (!(await sampledSorted(reader, x, rows))) continue;
      out.set(index, { index, kind: k.kind, rows, xRole: k.xRole, primary: k.primary, cols });
    } catch {
      /* unreadable: load it the usual way and let that report the error */
    }
  }
  return out;
}

async function valueAt(reader: RangeReader, c: WinCol, i: number): Promise<number> {
  const w = widthOf(c.dtype);
  return decodeColumn(await reader.read(c.file, i * w, w), c.dtype)[0]!;
}

/** [first, last] x of the layer */
export async function extentOf(reader: RangeReader, l: WinLayer): Promise<[number, number]> {
  const x = l.cols.find((c) => c.role === l.xRole)!;
  return [await valueAt(reader, x, 0), await valueAt(reader, x, l.rows - 1)];
}

/** first row with x >= v (rows if none) */
export async function lowerBoundRow(reader: RangeReader, l: WinLayer, v: number): Promise<number> {
  const x = l.cols.find((c) => c.role === l.xRole)!;
  let lo = 0, hi = l.rows;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    if ((await valueAt(reader, x, mid)) < v) lo = mid + 1; else hi = mid;
  }
  return lo;
}

/** first row with x > v */
export async function upperBoundRow(reader: RangeReader, l: WinLayer, v: number): Promise<number> {
  const x = l.cols.find((c) => c.role === l.xRole)!;
  let lo = 0, hi = l.rows;
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    if ((await valueAt(reader, x, mid)) <= v) lo = mid + 1; else hi = mid;
  }
  return lo;
}

async function readRows(reader: RangeReader, l: WinLayer, a: number, b: number): Promise<Record<string, Float64Array>> {
  const got = await Promise.all(l.cols.map(async (c) => {
    const w = widthOf(c.dtype);
    return [c.role, decodeColumn(await reader.read(c.file, a * w, (b - a) * w), c.dtype)] as const;
  }));
  const out: Record<string, Float64Array> = Object.create(null);
  for (const [r, d] of got) out[r] = d;
  return out;
}

function toDataset(l: WinLayer, cols: Record<string, number[] | Float64Array>, rows: number): Dataset {
  const out: Record<string, Column> = Object.create(null);
  for (const c of l.cols) {
    const d = cols[c.role]!;
    out[c.role] = {
      kind: c.dtype === 'time' ? 'time' : 'num',
      data: d instanceof Float64Array ? d : Float64Array.from(d),
      ...(c.dtype === 'i64' || c.dtype === 'i32' ? { int: true } : {}),
      ...(c.source ? { source: c.source } : {}),
    };
  }
  return { rows, cols: out };
}

export interface WindowResult {
  data: Dataset;
  /** x range actually covered by the fetch (for deciding when to fetch again) */
  d0: number;
  d1: number;
  /** rows read from the file for this window */
  scanned: number;
}

/**
 * Rows of `l` with x in [d0, d1] (plus one row each side), thinned to about `buckets` x positions:
 * lines keep each bucket's lowest and highest primary value, candles and volume bars aggregate each bucket.
 * A window with few enough rows is returned as it is.
 */
export async function fetchWindow(reader: RangeReader, l: WinLayer, d0: number, d1: number, buckets: number): Promise<WindowResult> {
  buckets = Math.max(16, Math.floor(buckets));
  const lo = Math.max(0, (await lowerBoundRow(reader, l, d0)) - 1);
  const hi = Math.min(l.rows, (await upperBoundRow(reader, l, d1)) + 1);
  const n = Math.max(0, hi - lo);
  const roles = l.cols.map((c) => c.role);
  const rawLimit = l.kind === 'line' ? buckets * 2 : buckets;
  if (n <= rawLimit) {
    const raw = n > 0 ? await readRows(reader, l, lo, hi) : Object.fromEntries(roles.map((r) => [r, new Float64Array(0)]));
    return { data: toDataset(l, raw, n), d0, d1, scanned: n };
  }
  const xr = l.xRole;
  const base = d0;
  const scale = buckets / Math.max(d1 - d0, 1e-9);
  const R = roles.length;
  const stat = (r: string) => roles.indexOf(r);
  const bi = (x: number) => Math.min(buckets - 1, Math.max(0, Math.floor((x - base) * scale)));
  // per bucket: rows (all roles) of the first / last / lowest / highest entry
  const first = new Float64Array(buckets * R).fill(NaN);
  const last = new Float64Array(buckets * R).fill(NaN);
  const lowRow = new Float64Array(buckets * R).fill(NaN);
  const highRow = new Float64Array(buckets * R).fill(NaN);
  const lowV = new Float64Array(buckets).fill(Infinity);
  const highV = new Float64Array(buckets).fill(-Infinity);
  const sumV = new Float64Array(buckets);
  const gapRow = new Float64Array(buckets * R).fill(NaN);
  const hasGap = new Uint8Array(buckets);
  const seen = new Uint8Array(buckets);
  const hiV = new Float64Array(buckets).fill(-Infinity);
  const loV = new Float64Array(buckets).fill(Infinity);
  const pIdx = stat(l.primary);
  const xi = stat(xr);
  const iH = stat('high'), iL = stat('low'), iV = stat('volume');

  for (let a = lo; a < hi; a += FETCH_ROWS) {
    const b = Math.min(hi, a + FETCH_ROWS);
    const raw = await readRows(reader, l, a, b);
    const arrs = roles.map((r) => raw[r]!);
    const xs = arrs[xi]!;
    for (let k = 0; k < xs.length; k++) {
      const x = xs[k]!;
      if (x !== x) continue;
      const bk = bi(x);
      const copy = (dst: Float64Array) => { for (let r = 0; r < R; r++) dst[bk * R + r] = arrs[r]![k]!; };
      if (l.kind === 'line') {
        const y = arrs[pIdx]![k]!;
        if (y !== y) {
          // a gap marker (a nan row): keep it so the line breaks here
          if (!hasGap[bk]) { hasGap[bk] = 1; copy(gapRow); }
          continue;
        }
        if (y < lowV[bk]!) { lowV[bk] = y; copy(lowRow); }
        if (y > highV[bk]!) { highV[bk] = y; copy(highRow); }
        seen[bk] = 1;
      } else {
        if (!seen[bk]) { seen[bk] = 1; copy(first); }
        copy(last);
        if (l.kind === 'ohlc') {
          const h = arrs[iH]![k]!, lo2 = arrs[iL]![k]!;
          if (h > hiV[bk]!) hiV[bk] = h;
          if (lo2 < loV[bk]!) loV[bk] = lo2;
        } else {
          sumV[bk] = sumV[bk]! + (arrs[iV]![k]! || 0);
        }
      }
    }
  }

  const out: Record<string, number[]> = Object.create(null);
  for (const r of roles) out[r] = [];
  let rows = 0;
  const push = (src: Float64Array, bk: number, patch?: (r: string, v: number) => number) => {
    for (let r = 0; r < R; r++) {
      const role = roles[r]!;
      out[role]!.push(patch ? patch(role, src[bk * R + r]!) : src[bk * R + r]!);
    }
    rows++;
  };
  for (let bk = 0; bk < buckets; bk++) {
    if (l.kind === 'line' && !seen[bk] && hasGap[bk]) { push(gapRow, bk); continue; }
    if (!seen[bk]) continue;
    if (l.kind === 'line') {
      const rowsHere: Array<[number, Float64Array]> = [];
      const lowX = lowRow[bk * R + xi]!, highX = highRow[bk * R + xi]!;
      if (seen[bk]) {
        rowsHere.push([lowX, lowRow]);
        if (lowX !== highX) rowsHere.push([highX, highRow]);
      }
      if (hasGap[bk]) rowsHere.push([gapRow[bk * R + xi]!, gapRow]);
      rowsHere.sort((p, q) => p[0] - q[0]);
      for (const [, src] of rowsHere) push(src, bk);
    } else if (l.kind === 'ohlc') {
      push(first, bk, (role, v) => {
        if (role === 'high') return hiV[bk]!;
        if (role === 'low') return loV[bk]!;
        if (role === 'close') return last[bk * R + stat('close')]!;
        return v;
      });
    } else {
      push(first, bk, (role, v) => {
        if (role === 'volume') return sumV[bk]!;
        if (role === 'close') return last[bk * R + stat('close')]!;
        return v;
      });
    }
  }
  return { data: toDataset(l, out, rows), d0, d1, scanned: n };
}
