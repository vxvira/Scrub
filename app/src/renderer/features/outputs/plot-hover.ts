// Hover lookup of the plot view: which data row is under the cursor and what the tooltip says. Uses the HoverSource
// each prepared layer exposes (src/lib/charts/prepare.ts); no DOM.

import type { HoverSource, PreparedPlot } from '../../../lib/charts/prepare.ts';
import { invertScale, makeMap } from '../../../lib/charts/scene.ts';
import { formatReadout, formatTimeFull } from '../../../lib/charts/ticks.ts';
import type { AxisScene, Scene } from '../../../lib/charts/types.ts';
import { nearest2d, nearestSorted } from './plot-model.ts';

export interface HoverLine {
  text: string;
  color?: string;
  head?: boolean;
}

export interface HoverResult {
  title: string;
  lines: HoverLine[];
  /** Pixel position of the snapped point (the crosshair follows it), when known. */
  snapX: number | null;
  snapY: number | null;
}

/** Axis-space x under pixel `px`, converted back to a time when `compress_gaps` remaps the axis. */
export function xValueAt(sc: Scene, px: number): number {
  const v = invertScale(sc.xAxis.scale, px);
  return sc.timeMap ? sc.timeMap.toTime(v) : v;
}

export function posToPx(sc: Scene, v: number): number {
  const map = makeMap(sc.xAxis.scale);
  return map(sc.timeMap ? sc.timeMap.toPos(v) : v);
}

export function formatX(sc: Scene, cats: readonly string[], v: number): string {
  if (sc.xAxis.kind === 'time' || sc.timeMap) return formatTimeFull(v);
  if (sc.xAxis.kind === 'category') return cats[Math.round(v)] ?? formatReadout(v);
  return formatReadout(v);
}

function lookup(sc: Scene, hs: HoverSource, axis: AxisScene | undefined, mx: number, my: number, xv: number): { rows: string[]; px: number; py: number } | null {
  const table = hs.table;
  const fmtCol = (name: string, i: number): string => {
    const col = table.cols[name];
    if (!col) return '';
    if (col.kind === 'text') return `${name}: ${(col.data as string[])[i] ?? ''}`;
    const v = (col.data as Float64Array)[i]!;
    if (col.kind === 'time') return `${name}: ${formatTimeFull(v)}`;
    if (col.kind === 'bool') return `${name}: ${v ? 'true' : 'false'}`;
    return `${name}: ${formatReadout(v, !!col.int)}`;
  };
  if (hs.cell) {
    const c = hs.cell;
    const yv = axis ? invertScale(axis.scale, my) : NaN;
    const ix = nearestSorted(c.xs, xv);
    const iy = nearestSorted(c.ys, yv);
    if (ix < 0 || iy < 0) return null;
    const z = c.z[ix * c.ys.length + iy]!;
    if (z !== z) return null;
    return {
      rows: [`x: ${formatReadout(c.xs[ix]!)}`, `y: ${formatReadout(c.ys[iy]!)}`, `value: ${formatReadout(z)}`],
      px: posToPx(sc, c.xs[ix]!), py: axis ? makeMap(axis.scale)(c.ys[iy]!) : my,
    };
  }
  let idx = -1;
  if (hs.axis === 'y') {
    if (!axis) return null;
    idx = nearestSorted(hs.pos, invertScale(axis.scale, my));
  } else if (hs.sorted) {
    idx = nearestSorted(hs.pos, xv);
  } else if (hs.pos2 && axis) {
    idx = nearest2d(hs.pos, hs.pos2, mx, my, (v) => posToPx(sc, v), makeMap(axis.scale));
  }
  if (idx < 0) return null;
  const rows: string[] = [];
  for (const name of hs.columns.slice(0, 10)) {
    const s = fmtCol(name, idx);
    if (s) rows.push(s);
  }
  const px = hs.axis === 'y' ? mx : posToPx(sc, hs.pos[idx]!);
  let py = my;
  if (axis && hs.axis === 'x') {
    // snap to the first numeric column (usually y / close)
    const yName = hs.columns.find((n) => table.cols[n]?.kind === 'num');
    if (yName) {
      const pyy = makeMap(axis.scale)((table.cols[yName]!.data as Float64Array)[idx]!);
      if (Number.isFinite(pyy)) py = pyy;
    }
  } else if (axis && hs.axis === 'y') {
    py = makeMap(axis.scale)(hs.pos[idx]!);
  }
  return { rows, px, py };
}

/** Everything the tooltip and crosshair need for a cursor position inside panel `panelIdx`. Null when nothing is near. */
export function collectHover(sc: Scene, prepared: PreparedPlot | null, panelIdx: number, mx: number, my: number): HoverResult | null {
  const panel = sc.panels[panelIdx];
  if (!panel) return null;
  const lines: HoverLine[] = [];
  let snapX: number | null = null;
  let snapY: number | null = null;
  const xv = xValueAt(sc, mx);
  for (const layer of sc.layers) {
    if (layer.hidden || layer.panel !== panelIdx) continue;
    const hs = prepared?.layers[layer.index]?.hover;
    if (!hs) continue;
    const axis = panel.yAxes.find((a) => a.id === layer.yAxisId) ?? panel.yAxes[0];
    const found = lookup(sc, hs, axis, mx, my, xv);
    if (!found) continue;
    if (snapX === null) { snapX = found.px; snapY = found.py; }
    if (sc.layers.length > 1) lines.push({ text: layer.label, color: layer.color, head: true });
    for (const t of found.rows) lines.push({ text: t });
  }
  if (lines.length === 0) return null;
  return { title: formatX(sc, prepared?.cats.xList ?? [], xv), lines, snapX, snapY };
}
