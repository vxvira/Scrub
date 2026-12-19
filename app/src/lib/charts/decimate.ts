// Min/max decimation: at most two points per pixel column, keeping the extremes of every column.

export const GAP = -1;

/** growable Float64 buffer for pixel geometry */
export class PtsBuilder {
  buf: Float64Array;
  n = 0;
  constructor(cap = 256) { this.buf = new Float64Array(cap); }
  private grow(extra: number) {
    if (this.n + extra <= this.buf.length) return;
    const nb = new Float64Array(Math.max(this.buf.length * 2, this.n + extra));
    nb.set(this.buf.subarray(0, this.n));
    this.buf = nb;
  }
  push2(a: number, b: number) { this.grow(2); this.buf[this.n++] = a; this.buf[this.n++] = b; }
  push3(a: number, b: number, c: number) { this.grow(3); this.buf[this.n++] = a; this.buf[this.n++] = b; this.buf[this.n++] = c; }
  push4(a: number, b: number, c: number, d: number) {
    this.grow(4);
    const b0 = this.buf; let n = this.n;
    b0[n++] = a; b0[n++] = b; b0[n++] = c; b0[n++] = d;
    this.n = n;
  }
  get count(): number { return this.n; }
  finish(): Float64Array { return this.buf.slice(0, this.n); }
}

/**
 * Select the rows to draw for a polyline over rows [lo, hi).
 * `u` is the independent coordinate (ascending), `v` the dependent one. Rows are grouped into buckets of
 * `1 / scale` units starting at `u0`; each bucket keeps its minimum and maximum `v` (in row order).
 * A NaN `v` (or NaN in `v2`) breaks the line: GAP (-1) is emitted once per run of invalid rows.
 * If the range already has at most `2 * buckets` rows nothing is dropped.
 */
export function decimateIndices(
  u: ArrayLike<number>,
  v: ArrayLike<number>,
  lo: number,
  hi: number,
  u0: number,
  scale: number,
  tf?: ((x: number) => number) | null,
  v2?: ArrayLike<number> | null,
): number[] {
  const out: number[] = [];
  let curB = NaN;
  let iMin = -1, iMax = -1, vMin = 0, vMax = 0;
  let inGap = true;
  const flush = () => {
    if (iMin < 0) return;
    if (iMin === iMax) out.push(iMin);
    else if (iMin < iMax) out.push(iMin, iMax);
    else out.push(iMax, iMin);
    iMin = iMax = -1;
  };
  for (let i = lo; i < hi; i++) {
    const y = v[i];
    const x = u[i];
    if (y !== y || x !== x || (v2 && v2[i] !== v2[i])) {
      flush();
      curB = NaN;
      if (!inGap) { out.push(GAP); inGap = true; }
      continue;
    }
    inGap = false;
    const b = Math.floor(((tf ? tf(x) : x) - u0) * scale);
    if (b !== curB) {
      flush();
      curB = b;
      iMin = iMax = i;
      vMin = vMax = y;
    } else {
      if (y < vMin) { vMin = y; iMin = i; }
      if (y > vMax) { vMax = y; iMax = i; }
    }
  }
  flush();
  if (out.length > 0 && out[out.length - 1] === GAP) out.pop();
  return out;
}

/** all valid rows in [lo, hi) with GAP markers, no decimation */
export function allIndices(
  v: ArrayLike<number>, u: ArrayLike<number>, lo: number, hi: number, v2?: ArrayLike<number> | null,
): number[] {
  const out: number[] = [];
  let inGap = true;
  for (let i = lo; i < hi; i++) {
    if (v[i] !== v[i] || u[i] !== u[i] || (v2 && v2[i] !== v2[i])) {
      if (!inGap) { out.push(GAP); inGap = true; }
      continue;
    }
    inGap = false;
    out.push(i);
  }
  if (out.length > 0 && out[out.length - 1] === GAP) out.pop();
  return out;
}

/** first index with a[i] >= x (a ascending; NaN-tolerant enough for charts) */
export function lowerBound(a: ArrayLike<number>, x: number): number {
  let lo = 0, hi = a.length;
  while (lo < hi) {
    const mid = (lo + hi) >> 1;
    if (a[mid] < x) lo = mid + 1; else hi = mid;
  }
  return lo;
}

/** first index with a[i] > x */
export function upperBound(a: ArrayLike<number>, x: number): number {
  let lo = 0, hi = a.length;
  while (lo < hi) {
    const mid = (lo + hi) >> 1;
    if (a[mid] <= x) lo = mid + 1; else hi = mid;
  }
  return lo;
}

/** rows that can be visible for an ascending independent array, plus `margin` rows each side */
export function rowRange(u: ArrayLike<number>, sorted: boolean, d0: number, d1: number, margin = 1): [number, number] {
  const n = u.length;
  if (!sorted) return [0, n];
  const lo = Math.max(0, lowerBound(u, d0) - margin);
  const hi = Math.min(n, upperBound(u, d1) + margin);
  return [lo, Math.max(lo, hi)];
}
