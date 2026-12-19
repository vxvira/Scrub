// Interaction math of the plot view: zoom, pan, box zoom, nearest point lookup, plot.json column paths. Pure.

export type Domain = [number, number];

/** Scales the span of `d` by `factor` (below 1 zooms in) keeping the value `anchor` at the same screen position. */
export function zoomDomain(d: Domain, anchor: number, factor: number): Domain {
  return [anchor + (d[0] - anchor) * factor, anchor + (d[1] - anchor) * factor];
}

export function panDomain(d: Domain, delta: number): Domain {
  return [d[0] + delta, d[1] + delta];
}

/**
 * Keeps a view inside sensible limits: the span stays between `minSpan` and `maxFactor` times the data span, and the
 * view cannot be moved so far that no data is visible.
 */
export function clampDomain(d: Domain, data: Domain, maxFactor = 2, minSpan = 0): Domain {
  const dataSpan = Math.max(data[1] - data[0], 1e-12);
  let span = d[1] - d[0];
  const center = (d[0] + d[1]) / 2;
  const maxSpan = dataSpan * maxFactor;
  const floor = Math.max(minSpan, dataSpan * 1e-9, Number.EPSILON * Math.max(Math.abs(center), 1) * 8);
  if (span > maxSpan) span = maxSpan;
  if (span < floor) span = floor;
  let lo = center - span / 2;
  let hi = center + span / 2;
  // keep at least 10% of the view overlapping the data
  const keep = span * 0.1;
  if (hi < data[0] + keep) { hi = data[0] + keep; lo = hi - span; }
  if (lo > data[1] - keep) { lo = data[1] - keep; hi = lo + span; }
  return [lo, hi];
}

/** Zoom factor of a wheel event: smooth for trackpads, steady for wheels. */
export function wheelFactor(deltaY: number, deltaMode = 0): number {
  const px = deltaMode === 1 ? deltaY * 16 : deltaMode === 2 ? deltaY * 400 : deltaY;
  const f = Math.exp(Math.max(-600, Math.min(600, px)) * 0.0015);
  return Math.max(0.5, Math.min(2, f));
}

/** The domain covered by the pixel interval [a, b] of a scale, ordered. */
export function pixelsToDomain(invert: (p: number) => number, a: number, b: number): Domain {
  const x = invert(a);
  const y = invert(b);
  return x <= y ? [x, y] : [y, x];
}

/** A drag rectangle smaller than this (in pixels) is a click, not a box zoom. */
export const MIN_BOX_PX = 6;

export interface ViewState {
  /** Manual x range in axis space, null while autoscaled. */
  x: Domain | null;
  /** Manual y ranges by axis id; absent axes autoscale to the visible x range. */
  y: Record<string, Domain>;
  hidden: Set<number>;
}

export function emptyView(): ViewState {
  return { x: null, y: {}, hidden: new Set() };
}

export function isZoomed(v: ViewState): boolean {
  return v.x !== null || Object.keys(v.y).length > 0;
}

/** Reset keeps the legend toggles. */
export function resetView(v: ViewState): ViewState {
  return { x: null, y: {}, hidden: v.hidden };
}

export function toggleLayer(hidden: ReadonlySet<number>, layer: number, total: number): Set<number> {
  const next = new Set(hidden);
  if (next.has(layer)) next.delete(layer);
  else if (next.size < total - 1) next.add(layer); // never hide the last visible layer
  return next;
}

// ---------------------------------------------------------------- nearest point

/** Index of the value closest to `v` in an ascending array that may contain NaN. -1 when there is no finite value. */
export function nearestSorted(pos: ArrayLike<number>, v: number): number {
  const n = pos.length;
  if (n === 0 || v !== v) return -1;
  let lo = 0;
  let hi = n;
  // binary search that steps over NaN
  while (lo < hi) {
    let mid = (lo + hi) >> 1;
    let probe = mid;
    while (probe < hi && pos[probe] !== pos[probe]) probe++;
    if (probe === hi) { hi = mid; continue; }
    mid = probe;
    if (pos[mid]! < v) lo = mid + 1; else hi = mid;
  }
  let best = -1;
  let bestD = Infinity;
  for (let i = lo - 1; i >= 0 && i >= lo - 8; i--) {
    if (pos[i] === pos[i]) { const d = Math.abs(pos[i]! - v); if (d < bestD) { bestD = d; best = i; } break; }
  }
  for (let i = lo; i < n && i < lo + 8; i++) {
    if (pos[i] === pos[i]) { const d = Math.abs(pos[i]! - v); if (d < bestD) { bestD = d; best = i; } break; }
  }
  return best;
}

/** Nearest point in pixel space (scatter plots). `toPx` and `toPy` map data to pixels. Gives up past `maxDist`. */
export function nearest2d(
  xs: ArrayLike<number>, ys: ArrayLike<number>, px: number, py: number,
  toPx: (v: number) => number, toPy: (v: number) => number, maxDist = 40,
): number {
  let best = -1;
  let bestD = maxDist * maxDist;
  const n = Math.min(xs.length, ys.length);
  for (let i = 0; i < n; i++) {
    const x = xs[i]!;
    const y = ys[i]!;
    if (x !== x || y !== y) continue;
    const dx = toPx(x) - px;
    if (dx * dx > bestD) continue;
    const dy = toPy(y) - py;
    const d = dx * dx + dy * dy;
    if (d < bestD) { bestD = d; best = i; }
  }
  return best;
}

/** Index of the cell of a regular or irregular grid axis containing `v` (nearest center). */
export function nearestCell(centers: ArrayLike<number>, v: number): number {
  return nearestSorted(centers, v);
}

// ---------------------------------------------------------------- plot.json files

/** Column files in plot.json are relative to the folder of plot.json. */
export function columnPath(plotFile: string, file: string): string {
  if (/^([A-Za-z]:[\\/]|[\\/]{2}|\/)/.test(file)) return file;
  const sep = plotFile.includes('\\') && !plotFile.includes('/') ? '\\' : plotFile.includes('\\') ? '\\' : '/';
  const i = Math.max(plotFile.lastIndexOf('/'), plotFile.lastIndexOf('\\'));
  const dir = i < 0 ? '' : plotFile.slice(0, i);
  return `${dir}${sep}${file.replace(/[\\/]/g, sep)}`;
}

/** Default file name when saving an image: `Equity.png`. */
export function imageFileName(title: string): string {
  const base = title.trim().replace(/[\\/:*?"<>|\u0000-\u001f]+/g, '_').replace(/\s+/g, '_').replace(/^\.+|[. ]+$/g, '');
  return `${base || 'plot'}.png`;
}
