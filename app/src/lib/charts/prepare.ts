// Prepare stage: ChartDef + Dataset + options -> evaluated marks (typed arrays). Runs once per data/theme/options
// change; panning and zooming only re-run the cheap scene stage.

import { getPalette } from './colors.ts';
import { compileExpr, evalConst, fmtNum, materializeBool, materializeNum, materializeText, themeColor } from './expr.ts';
import type { Scope, Value, VType } from './expr.ts';
import { IMPLICIT_OPTIONS } from './funcs.ts';
import { suggest } from './parser.ts';
import { boxstats, grid, histogram, kde } from './stats.ts';
import { ChartError } from './types.ts';
import type {
  AxisKind, ChartDef, ChartTheme, Column, Dataset, Expr, MarkNode, Pos, TimeMap,
} from './types.ts';

// ---------------------------------------------------------------- types

export interface CellGrid {
  xs: Float64Array; // unique sorted centers
  ys: Float64Array;
  z: Float64Array; // z[ix * ny + iy]
  lo: number;
  hi: number;
  palette: string;
  regularX: boolean;
  regularY: boolean;
}

export interface PreparedMark {
  kind: MarkNode['kind'];
  sideways: boolean;
  n: number;
  xs: Float64Array | null;
  ys: Float64Array | null;
  x0: Float64Array | null;
  x1: Float64Array | null;
  y0: Float64Array | null;
  y1: Float64Array | null;
  z: Float64Array | null;
  sortedX: boolean;
  sortedY: boolean;
  color: string | string[];
  fill: string | string[] | null;
  stroke: string | string[] | null;
  width: number | Float64Array | null;
  widthUnit: 'px' | 'data' | 'slot';
  size: number | Float64Array | null;
  opacity: number | Float64Array;
  text: string | string[] | null;
  dash: number[] | null;
  align: 'left' | 'center' | 'right';
  reference: boolean; // excluded from autoscale
  baseline: boolean; // y0 / x0 is an implicit 0 baseline
  slot: number; // median spacing of the independent variable (data units)
  seriesKey?: string;
  legendLabel?: string;
  cell?: CellGrid;
  /** cached compress_gaps view of this mark */
  xsc?: { key: object; view: PreparedMark };
}

export interface HoverSource {
  axis: 'x' | 'y';
  pos: Float64Array;
  /** y positions for unsorted (scatter) layers: nearest point is found in 2D */
  pos2?: Float64Array | null;
  sorted: boolean;
  table: Dataset;
  columns: string[];
  cell?: CellGrid;
}

export interface AxisHint {
  lo: Float64Array | null;
  hi: Float64Array | null;
  loConst: number | null;
  hiConst: number | null;
}

export interface PreparedLayer {
  index: number;
  def: ChartDef;
  name: string;
  options: Record<string, Value>;
  rows: number;
  data: Dataset;
  marks: PreparedMark[];
  color: string;
  swatch: string;
  label: string;
  showLegend: boolean;
  legend: Array<{ label: string; color: string }>;
  panel: string | number;
  height: number | null;
  yaxis: 'left' | 'right';
  xKind: AxisKind;
  yKind: AxisKind;
  xLog: boolean;
  yLog: boolean;
  xLabel: string;
  yLabel: string;
  xHint: AxisHint | null;
  yHint: AxisHint | null;
  xTicks: { pos: Float64Array; labels: string[] } | null;
  yTicks: { pos: Float64Array; labels: string[] } | null;
  hover: HoverSource | null;
  colorbar: { palette: string; lo: number; hi: number; label: string } | null;
  warnings: string[];
}

export interface SharedCats {
  x: Map<string, number>;
  y: Map<string, number>;
  xList: string[];
  yList: string[];
}

export interface LayerInput {
  def: ChartDef;
  data: Dataset;
  options?: Record<string, unknown>;
  title?: string;
}

export interface PreparedPlot {
  layers: PreparedLayer[];
  theme: ChartTheme;
  title: string;
  options: Record<string, unknown>;
  xKind: AxisKind;
  cats: SharedCats;
  warnings: string[];
}

// ---------------------------------------------------------------- helpers

function isSorted(a: ArrayLike<number> | null): boolean {
  if (!a) return false;
  let prev = -Infinity;
  for (let i = 0; i < a.length; i++) {
    const v = a[i];
    if (v !== v) continue;
    if (v < prev) return false;
    prev = v;
  }
  return true;
}

export function medianSpacing(u: ArrayLike<number> | null): number {
  if (!u || u.length < 2) return 1;
  const n = u.length;
  const step = Math.max(1, Math.floor(n / 2049));
  const d: number[] = [];
  let prev = NaN;
  for (let i = 0; i < n; i += step) {
    const v = u[i];
    if (v !== v) continue;
    if (prev === prev && v > prev) d.push((v - prev) / step);
    prev = v;
  }
  if (d.length === 0) return 1;
  d.sort((a, b) => a - b);
  return d[Math.floor(d.length / 2)];
}

function parseDash(s: string): number[] | null {
  const t = s.trim().toLowerCase();
  if (t === '' || t === 'solid' || t === 'none') return null;
  if (t === 'dashed' || t === 'dash') return [6, 4];
  if (t === 'dotted' || t === 'dot') return [1.5, 3];
  if (t === 'dashdot') return [8, 3, 1.5, 3];
  const nums = t.split(/[\s,]+/).map(Number).filter((x) => Number.isFinite(x) && x >= 0);
  return nums.length > 0 ? nums : null;
}

function catIndex(map: Map<string, number>, list: string[], s: string): number {
  let id = map.get(s);
  if (id === undefined) { id = list.length; map.set(s, id); list.push(s); }
  return id;
}

function kindOfCol(t: VType): Column['kind'] {
  return t === 'time' ? 'time' : t === 'text' ? 'text' : t === 'bool' ? 'bool' : 'num';
}

function coerceOverride(v: unknown, theme: ChartTheme): Value | undefined {
  if (typeof v === 'string') {
    const m = /^theme\.(\w+)(?:\[(\d+)\])?$/.exec(v);
    if (m) return themeColor(theme, m[1], m[2] ? Number(m[2]) : 0);
    return v;
  }
  if (typeof v === 'number' || typeof v === 'boolean') return v;
  return undefined;
}

// ---------------------------------------------------------------- layer preparation

interface AxisNote { type: VType | null; hasText: boolean; hasTime: boolean }

export function prepareLayer(input: LayerInput, index: number, theme: ChartTheme, cats: SharedCats): PreparedLayer {
  const { def, data } = input;
  const chart = def.name;
  const warnings: string[] = [];
  const at: (pos: Pos, msg: string, hint?: string) => never = (pos, msg, hint) => { throw new ChartError(msg, pos, hint, chart); };

  // ---- columns
  const cols = new Map<string, Column>();
  const missing = new Set<string>();
  for (const name of def.takes) {
    const c = data.cols[name];
    if (!c) {
      throw new ChartError(`chart \`${chart}\` needs column \`${name}\` (it takes: ${def.takes.join(', ')})`,
        undefined, `supply it with \`using\`, or name a column \`${name}\``, chart);
    }
    cols.set(name, c);
  }
  for (const name of def.optional) {
    const c = data.cols[name];
    if (c) cols.set(name, c); else missing.add(name);
  }
  const rows = data.rows;

  // ---- options
  const consts = new Map<string, Value>();
  const overrides = input.options ?? {};
  const baseScope: Scope = { rows, theme, cols, consts, missing, tables: new Map(), chart };
  const color0 = themeColor(theme, 'series', index);
  const implicit: Record<string, Value> = {
    color: color0, opacity: 1, yaxis: def.axes.some((a) => a.axis === 'y2') ? 'right' : 'left', legend: true, grid: true,
    compress_gaps: false, xlog: false, ylog: false, padding: 0, panel: 0, tz_offset: 0, height: 0,
  };
  for (const [k, v] of Object.entries(implicit)) consts.set(k, v);
  for (const l of def.layout) consts.set(l.key, evalConst(l.expr, baseScope));
  const used = new Set<string>();
  for (const k of Object.keys(IMPLICIT_OPTIONS)) {
    if (k in overrides) {
      const v = coerceOverride(overrides[k], theme);
      if (v !== undefined) consts.set(k, v);
      used.add(k);
    }
  }
  for (const o of def.options) {
    if (o.name in overrides) {
      const v = coerceOverride(overrides[o.name], theme);
      used.add(o.name);
      if (v !== undefined) { consts.set(o.name, v); continue; }
    }
    consts.set(o.name, evalConst(o.expr, baseScope));
  }
  const declared = new Set(def.options.map((o) => o.name));
  for (const k of Object.keys(overrides)) {
    if (used.has(k) || declared.has(k) || k in IMPLICIT_OPTIONS) continue;
    const s = suggest(k, [...declared, ...Object.keys(IMPLICIT_OPTIONS)]);
    warnings.push(`chart \`${chart}\` has no option \`${k}\`${s ? ` (did you mean \`${s}\`?)` : ''}`);
  }
  const optNum = (k: string, d: number): number => {
    const v = consts.get(k);
    return typeof v === 'number' && Number.isFinite(v) ? v : d;
  };
  const optStr = (k: string): string | undefined => {
    const v = consts.get(k);
    return typeof v === 'string' ? v : undefined;
  };
  const optBool = (k: string, d: boolean): boolean => {
    const v = consts.get(k);
    return typeof v === 'boolean' ? v : typeof v === 'number' ? v !== 0 : d;
  };
  const layerColor = String(consts.get('color') ?? color0);
  const layerOpacity = optNum('opacity', 1);

  // ---- derived columns
  for (const d of def.derives) {
    const c = compileExpr(d.expr, baseScope);
    const kind = kindOfCol(c.type);
    if (c.len >= 0 && c.len !== rows) at(d.pos, `derived column \`${d.name}\` has ${c.len} rows, expected ${rows}`);
    const dataArr = kind === 'text' ? materializeText(c, rows) : materializeNum(c, rows);
    cols.set(d.name, { kind, data: dataArr });
  }

  // ---- stat tables
  const tables = new Map<string, Dataset>();
  baseScope.tables = tables;
  for (const s of def.stats) {
    const args = s.args.map((e) => compileExpr(e, baseScope));
    const numArg = (k: number, d?: number): Float64Array => {
      if (k >= args.length) return new Float64Array(0).fill(d ?? NaN);
      return materializeNum(args[k], rows);
    };
    const constArg = (k: number, d: number): number => {
      if (k >= args.length) return d;
      const a = args[k];
      if (!a.isConst || typeof a.value !== 'number') at(s.args[k].pos, `argument ${k + 1} of \`${s.fn}\` must be a constant number`);
      return a.value as number;
    };
    const textOrNum = (k: number): Float64Array | string[] | undefined => {
      if (k >= args.length) return undefined;
      const a = args[k];
      return a.type === 'text' ? materializeText(a, rows) : materializeNum(a, rows);
    };
    let out: Dataset[] = [];
    switch (s.fn) {
      case 'histogram': {
        const w = args.length > 2 ? materializeNum(args[2], rows) : undefined;
        out = [histogram(numArg(0), constArg(1, 0), w)];
        break;
      }
      case 'kde': out = [kde(numArg(0), constArg(1, 64), textOrNum(2))]; break;
      case 'boxstats': out = boxstats(numArg(0), textOrNum(1)); break;
      case 'grid': out = [grid(numArg(0), numArg(1), numArg(2), constArg(3, 0), constArg(4, 0))]; break;
    }
    s.names.forEach((n, i) => tables.set(n, out[i]));
  }

  // ---- axes
  const note: Record<'x' | 'y', AxisNote> = {
    x: { type: null, hasText: false, hasTime: false },
    y: { type: null, hasText: false, hasTime: false },
  };
  const noteType = (axis: 'x' | 'y', type: VType, isConst: boolean, pos: Pos) => {
    if (isConst && type !== 'text') return;
    const n = note[axis];
    if (type === 'text') n.hasText = true;
    if (type === 'time') n.hasTime = true;
    if (n.hasText && n.hasTime) at(pos, `the ${axis} axis mixes text and time values`, 'a chart axis is either categories or numbers/time');
  };
  const mapCat = (vals: string[], axis: 'x' | 'y'): Float64Array => {
    const out = new Float64Array(vals.length);
    const map = axis === 'x' ? cats.x : cats.y;
    const list = axis === 'x' ? cats.xList : cats.yList;
    for (let i = 0; i < vals.length; i++) out[i] = catIndex(map, list, vals[i]);
    return out;
  };

  const axisHint = (decl: { from?: Expr; to?: Expr } | undefined): AxisHint | null => {
    if (!decl || (!decl.from && !decl.to)) return null;
    const h: AxisHint = { lo: null, hi: null, loConst: null, hiConst: null };
    if (decl.from) {
      const c = compileExpr(decl.from, baseScope);
      if (c.isConst && typeof c.value === 'number') h.loConst = c.value;
      else h.lo = materializeNum(c, rows);
    }
    if (decl.to) {
      const c = compileExpr(decl.to, baseScope);
      if (c.isConst && typeof c.value === 'number') h.hiConst = c.value;
      else h.hi = materializeNum(c, rows);
    }
    return h;
  };
  const tickSpec = (decl: { ticks?: Expr; labels?: Expr } | undefined, axis: 'x' | 'y') => {
    if (!decl || !decl.ticks || !decl.labels) return null;
    const pc = compileExpr(decl.ticks, baseScope);
    const lc = compileExpr(decl.labels, baseScope);
    const len = Math.max(pc.len, lc.len, 0) || rows;
    const pos = pc.type === 'text' ? mapCat(materializeText(pc, len), axis) : materializeNum(pc, len);
    const labs = materializeText(lc, len);
    const seen = new Set<number>();
    const p: number[] = [];
    const l: string[] = [];
    for (let i = 0; i < pos.length; i++) {
      if (pos[i] !== pos[i] || seen.has(pos[i])) continue;
      seen.add(pos[i]);
      p.push(pos[i]);
      l.push(labs[i] ?? '');
    }
    return { pos: Float64Array.from(p), labels: l };
  };
  const xDecl = def.axes.find((a) => a.axis === 'x');
  const yDecl = def.axes.find((a) => a.axis === 'y' || a.axis === 'y2');
  const xHint = axisHint(xDecl);
  const yHint = axisHint(yDecl);
  const xTicks = tickSpec(xDecl, 'x');
  const yTicks = tickSpec(yDecl, 'y');

  // ---- marks
  const marks: PreparedMark[] = [];
  const legend: Array<{ label: string; color: string }> = [];
  let hover: HoverSource | null = null;
  let colorbar: PreparedLayer['colorbar'] = null;
  let hoverChosen = false;

  const defaultLabel = optStr('label') ?? optStr('title') ?? input.title ?? def.title ?? def.name;

  for (const block of def.blocks) {
    let scope: Scope;
    let n: number;
    let table: Dataset;
    if (block.table) {
      table = tables.get(block.table)!;
      n = table.rows;
      const tcols = new Map<string, Column>(Object.entries(table.cols));
      scope = { rows: n, theme, cols: tcols, consts, missing: new Set(), tables, chart };
    } else {
      table = { rows, cols: Object.fromEntries(cols) };
      n = rows;
      scope = baseScope;
    }
    const vecOf = (e: Expr | undefined, axis?: 'x' | 'y'): Float64Array | null => {
      if (!e) return null;
      const c = compileExpr(e, scope);
      if (c.len >= 0 && c.len !== n) {
        at(e.pos, `this expression reads a table with ${c.len} rows but the block draws ${n} rows`, 'use a `draw each <table>` block for that table');
      }
      if (axis) noteType(axis, c.type, c.isConst, e.pos);
      if (c.type === 'text') {
        if (!axis) at(e.pos, 'expected a number here, found text');
        return mapCat(materializeText(c, n), axis);
      }
      return materializeNum(c, n);
    };
    const strVec = (e: Expr | undefined, what: string): string | string[] | null => {
      if (!e) return null;
      const c = compileExpr(e, scope);
      if (c.type !== 'text') at(e.pos, `\`${what}\` must be text (a color or a name), found ${c.type === 'bool' ? 'a boolean' : 'a number'}`);
      if (c.isConst) return String(c.value);
      return materializeText(c, n);
    };
    const numAttr = (e: Expr | undefined): number | Float64Array | null => {
      if (!e) return null;
      const c = compileExpr(e, scope);
      if (c.isConst && typeof c.value === 'number') return c.value;
      return materializeNum(c, n);
    };

    for (const m of block.marks) {
      const a = m.attrs;
      const kind = m.kind;
      const sideways = m.sideways;
      const pm: PreparedMark = {
        kind, sideways, n,
        xs: null, ys: null, x0: null, x1: null, y0: null, y1: null, z: null,
        sortedX: false, sortedY: false,
        color: layerColor, fill: null, stroke: null, width: null, widthUnit: 'px', size: null,
        opacity: 1, text: null, dash: null, align: 'center',
        reference: kind === 'rule' || kind === 'vrule' || kind === 'vband' || kind === 'hband' || kind === 'text',
        baseline: false, slot: 1,
      };
      const one = (list: Expr[] | undefined, axis: 'x' | 'y') => vecOf(list?.[0], axis);
      const fill0 = (len: number, v: number) => new Float64Array(len).fill(v);

      switch (kind) {
        case 'line': case 'step': case 'area': case 'band': case 'bar': case 'box': {
          const u = one(a.at, sideways ? 'y' : 'x');
          const lo = one(a.from, sideways ? 'x' : 'y');
          const hi = one(a.to, sideways ? 'x' : 'y');
          const needBase = (kind === 'area' || kind === 'bar' || kind === 'box') && !lo;
          const base = needBase ? fill0(n, 0) : lo;
          if (sideways) { pm.ys = u; pm.x0 = base; pm.x1 = hi; } else { pm.xs = u; pm.y0 = base; pm.y1 = hi; }
          pm.baseline = needBase;
          break;
        }
        case 'dot': {
          pm.xs = one(a.at, 'x');
          pm.ys = a.at && a.at.length > 1 ? vecOf(a.at[1], 'y') : one(a.to, 'y');
          break;
        }
        case 'text': {
          pm.xs = one(a.at, 'x');
          pm.ys = vecOf(a.at![1], 'y');
          break;
        }
        case 'rule': pm.ys = one(a.at, 'y'); break;
        case 'vrule': pm.xs = one(a.at, 'x'); break;
        case 'arrow': {
          if (a.at) { pm.xs = one(a.at, 'x'); pm.y0 = one(a.from, 'y'); pm.y1 = one(a.to, 'y'); }
          else {
            pm.x0 = vecOf(a.from![0], 'x'); pm.y0 = vecOf(a.from![1], 'y');
            pm.x1 = vecOf(a.to![0], 'x'); pm.y1 = vecOf(a.to![1], 'y');
          }
          pm.reference = false;
          break;
        }
        case 'vband': pm.x0 = one(a.from, 'x'); pm.x1 = one(a.to, 'x'); break;
        case 'hband': pm.y0 = one(a.from, 'y'); pm.y1 = one(a.to, 'y'); break;
        case 'cell': {
          pm.xs = one(a.at, 'x');
          pm.ys = vecOf(a.at![1], 'y');
          pm.z = vecOf(a.value, undefined);
          break;
        }
      }

      // ---- style attributes
      const col = strVec(a.color, 'color');
      const explicitColor = col !== null;
      if (col !== null && kind !== 'cell') pm.color = col;
      pm.fill = strVec(a.fill, 'fill');
      pm.stroke = strVec(a.stroke, 'stroke');
      pm.width = numAttr(a.width);
      if (a.widthUnit) pm.widthUnit = a.widthUnit;
      else pm.widthUnit = kind === 'bar' || kind === 'box' ? 'slot' : 'px';
      pm.size = numAttr(a.size);
      const op = numAttr(a.opacity);
      const defAlpha = kind === 'area' || kind === 'band' ? 0.25 : kind === 'vband' || kind === 'hband' ? 0.12 : 1;
      if (op === null) pm.opacity = layerOpacity * defAlpha;
      else if (typeof op === 'number') pm.opacity = op * layerOpacity;
      else { const o = new Float64Array(op.length); for (let i = 0; i < o.length; i++) o[i] = op[i] * layerOpacity; pm.opacity = o; }
      if (a.dash) {
        const d = strVec(a.dash, 'dash');
        pm.dash = typeof d === 'string' ? parseDash(d) : null;
      }
      if (a.align) {
        const al = strVec(a.align, 'align');
        if (typeof al === 'string' && (al === 'left' || al === 'right' || al === 'center')) pm.align = al;
      }
      if (kind === 'text') pm.text = strVec(a.label, 'label') ?? '';
      else if (a.label) {
        const lv = strVec(a.label, 'label');
        pm.legendLabel = typeof lv === 'string' ? lv : undefined;
      }
      if (kind === 'cell') {
        const palName = typeof col === 'string' ? col : 'viridis';
        const zlo = a.from ? vecOf(a.from[0]) : null;
        const zhi = a.to ? vecOf(a.to[0]) : null;
        pm.cell = buildCellGrid(pm, palName, zlo ? zlo[0] : NaN, zhi ? zhi[0] : NaN);
        pm.reference = false;
        if (!colorbar) colorbar = { palette: palName, lo: pm.cell.lo, hi: pm.cell.hi, label: optStr('label') ?? '' };
      }

      // ---- row filter and series split
      const keepVec = a.where ? materializeBool(compileExpr(a.where, scope), n) : null;
      const byC = a.by ? compileExpr(a.by, scope) : null;
      let parts: PreparedMark[] = [pm];
      if (keepVec || byC) {
        parts = splitMark(pm, keepVec, byC ? (byC.type === 'text' ? materializeText(byC, n) : Array.from(materializeNum(byC, n), (v) => fmtNum(v))) : null,
          theme, explicitColor);
      }
      for (const p of parts) {
        p.sortedX = isSorted(p.xs);
        p.sortedY = isSorted(p.ys);
        const u = p.sideways ? p.ys : p.xs;
        p.slot = medianSpacing(u);
        marks.push(p);
      }
      if (!hoverChosen && !pm.reference && kind !== 'arrow') {
        hoverChosen = true;
        const ps = pm.cell ? null : (sideways ? pm.ys : pm.xs);
        const posVec = ps ?? pm.xs ?? pm.ys;
        if (pm.cell) {
          hover = { axis: 'x', pos: new Float64Array(0), sorted: true, table, columns: [], cell: pm.cell };
        } else if (posVec) {
          const isBase = block.table === null;
          const columns = isBase ? [...def.takes, ...def.optional.filter((o) => !missing.has(o))] : Object.keys(table.cols);
          const sortedPos = sideways ? isSorted(pm.ys) : isSorted(pm.xs);
          hover = { axis: sideways ? 'y' : 'x', pos: posVec, pos2: !sideways && !sortedPos ? pm.ys : null, sorted: sortedPos, table, columns };
        }
      }
    }
  }

  // ---- legend entries
  const swatch = optStr('swatch') ?? layerColor;
  const labeled = marks.filter((p) => p.legendLabel && p.kind !== 'text');
  const seriesMarks = marks.filter((p) => p.seriesKey !== undefined);
  if (seriesMarks.length > 0) {
    const seen = new Set<string>();
    for (const p of seriesMarks) {
      if (seen.has(p.seriesKey!)) continue;
      seen.add(p.seriesKey!);
      legend.push({ label: p.seriesKey!, color: typeof p.color === 'string' ? p.color : swatch });
    }
  } else if (labeled.length > 0) {
    const seen = new Set<string>();
    for (const p of labeled) {
      if (seen.has(p.legendLabel!)) continue;
      seen.add(p.legendLabel!);
      legend.push({ label: p.legendLabel!, color: typeof p.color === 'string' ? p.color : swatch });
    }
  } else {
    legend.push({ label: defaultLabel, color: swatch });
  }

  // ---- axis kinds
  const kindOf = (axis: 'x' | 'y', log: boolean): AxisKind =>
    note[axis].hasText ? 'category' : note[axis].hasTime ? 'time' : log ? 'log' : 'linear';
  const xLog = !!(xDecl?.log) || optBool('xlog', false);
  const yLog = !!(yDecl?.log) || optBool('ylog', false);

  let panel: string | number = 0;
  const pv = consts.get('panel');
  if (typeof pv === 'string' && pv !== 'main') panel = pv;
  else if (typeof pv === 'number') panel = pv;

  return {
    index, def, name: def.name, options: Object.fromEntries(consts), rows, data, marks,
    color: layerColor, swatch, label: defaultLabel, showLegend: optBool('legend', true), legend,
    panel, height: optNum('height', 0) > 0 ? optNum('height', 0) : null,
    yaxis: optStr('yaxis') === 'right' || optStr('yaxis') === 'y2' ? 'right' : 'left',
    xKind: kindOf('x', xLog), yKind: kindOf('y', yLog), xLog, yLog,
    xLabel: xDecl?.label ?? '', yLabel: yDecl?.label ?? '',
    xHint, yHint, xTicks, yTicks, hover, colorbar, warnings,
  };
}

function buildCellGrid(pm: PreparedMark, palette: string, zlo: number, zhi: number): CellGrid {
  const xs = pm.xs!, ys = pm.ys!, z = pm.z!;
  const n = pm.n;
  const ux = Array.from(new Set(Array.from(xs.subarray(0, n)).filter((v) => v === v))).sort((p, q) => p - q);
  const uy = Array.from(new Set(Array.from(ys.subarray(0, n)).filter((v) => v === v))).sort((p, q) => p - q);
  const ix = new Map<number, number>();
  const iy = new Map<number, number>();
  ux.forEach((v, i) => ix.set(v, i));
  uy.forEach((v, i) => iy.set(v, i));
  const grid = new Float64Array(ux.length * uy.length).fill(NaN);
  let lo = Infinity, hi = -Infinity;
  for (let i = 0; i < n; i++) {
    const a = ix.get(xs[i]), b = iy.get(ys[i]);
    if (a === undefined || b === undefined) continue;
    grid[a * uy.length + b] = z[i];
    if (z[i] === z[i]) { if (z[i] < lo) lo = z[i]; if (z[i] > hi) hi = z[i]; }
  }
  if (zlo === zlo) lo = zlo;
  if (zhi === zhi) hi = zhi;
  if (!Number.isFinite(lo)) { lo = 0; hi = 1; }
  if (hi <= lo) hi = lo + 1;
  const regular = (u: number[]) => {
    if (u.length < 3) return true;
    const d = (u[u.length - 1] - u[0]) / (u.length - 1);
    for (let i = 1; i < u.length; i++) if (Math.abs(u[i] - u[i - 1] - d) > Math.abs(d) * 1e-6) return false;
    return true;
  };
  return {
    xs: Float64Array.from(ux), ys: Float64Array.from(uy), z: grid, lo, hi, palette,
    regularX: regular(ux), regularY: regular(uy),
  };
}

function gatherVec(v: Float64Array | null, idx: ArrayLike<number>): Float64Array | null {
  if (!v) return null;
  const out = new Float64Array(idx.length);
  for (let i = 0; i < idx.length; i++) out[i] = v[idx[i]];
  return out;
}
function gatherAny<T extends string | number>(v: T | T[] | Float64Array | null, idx: ArrayLike<number>): T | T[] | Float64Array | null {
  if (v === null || typeof v === 'string' || typeof v === 'number') return v as T | null;
  if (v instanceof Float64Array) return gatherVec(v, idx)!;
  const out = new Array<T>(idx.length);
  for (let i = 0; i < idx.length; i++) out[i] = v[idx[i]];
  return out;
}

function isSeriesMark(pm: PreparedMark): boolean {
  if (pm.kind === 'step' || pm.kind === 'area' || pm.kind === 'band') return true;
  if (pm.kind === 'line') return pm.sideways ? !pm.x0 : !pm.y0;
  return false;
}

function gatherMark(pm: PreparedMark, idx: ArrayLike<number>): PreparedMark {
  return {
    ...pm,
    n: idx.length,
    xs: gatherVec(pm.xs, idx), ys: gatherVec(pm.ys, idx),
    x0: gatherVec(pm.x0, idx), x1: gatherVec(pm.x1, idx), y0: gatherVec(pm.y0, idx), y1: gatherVec(pm.y1, idx),
    z: gatherVec(pm.z, idx),
    color: gatherAny(pm.color, idx) as string | string[],
    fill: gatherAny(pm.fill, idx) as string | string[] | null,
    stroke: gatherAny(pm.stroke, idx) as string | string[] | null,
    width: gatherAny(pm.width as number | Float64Array | null, idx) as number | Float64Array | null,
    size: gatherAny(pm.size as number | Float64Array | null, idx) as number | Float64Array | null,
    opacity: gatherAny(pm.opacity, idx) as number | Float64Array,
    text: gatherAny(pm.text, idx) as string | string[] | null,
    xsc: undefined,
  };
}

function splitMark(
  pm: PreparedMark, keep: Uint8Array | null, by: string[] | null, theme: ChartTheme, explicitColor: boolean,
): PreparedMark[] {
  const rows: number[] = [];
  for (let i = 0; i < pm.n; i++) if (!keep || keep[i]) rows.push(i);
  if (pm.kind === 'cell') return [pm];
  if (keep && isSeriesMark(pm) && !by) {
    // series marks keep their rows; filtered rows become gaps so the line breaks there
    const out = gatherMark(pm, Array.from({ length: pm.n }, (_, i) => i));
    for (let i = 0; i < pm.n; i++) {
      if (keep[i]) continue;
      for (const v of [out.y1, out.y0, out.x1, out.x0]) if (v) v[i] = NaN;
    }
    return [out];
  }
  if (!by) return [gatherMark(pm, rows)];
  const groups = new Map<string, number[]>();
  for (const i of rows) {
    const k = by[i];
    let g = groups.get(k);
    if (!g) { g = []; groups.set(k, g); }
    g.push(i);
  }
  const out: PreparedMark[] = [];
  let gi = 0;
  for (const [key, idx] of groups) {
    const g = gatherMark(pm, idx);
    g.seriesKey = key;
    g.legendLabel = key;
    if (!explicitColor) g.color = themeColor(theme, 'series', gi);
    out.push(g);
    gi++;
  }
  return out;
}

// ---------------------------------------------------------------- plot preparation

export function preparePlot(
  layers: LayerInput[], plotOptions: Record<string, unknown>, theme: ChartTheme, title = '',
): PreparedPlot {
  const cats: SharedCats = { x: new Map(), y: new Map(), xList: [], yList: [] };
  const prepared = layers.map((l, i) => prepareLayer(l, i, theme, cats));
  const warnings = prepared.flatMap((l) => l.warnings);
  let xKind: AxisKind = 'linear';
  let seen: AxisKind | null = null;
  for (const l of prepared) {
    const empty = l.marks.every((m) => m.reference);
    if (empty && l.xKind === 'linear') continue;
    const k = l.xKind === 'log' ? 'linear' : l.xKind;
    if (seen === null) seen = k;
    else if (seen !== k && !(seen === 'time' && k === 'linear') && !(seen === 'linear' && k === 'time')) {
      throw new ChartError(`layers ${prepared[0].index + 1} and ${l.index + 1} use different x axes (${seen} vs ${k})`, undefined,
        'layers in one chart share an x axis: plot them against the same kind of column', l.name);
    }
    if (k === 'time' || seen === 'time') seen = 'time';
  }
  if (seen) xKind = seen;
  if (xKind === 'linear' && prepared.some((l) => l.xLog)) xKind = 'log';
  return { layers: prepared, theme, title, options: plotOptions, xKind, cats, warnings };
}

// ---------------------------------------------------------------- compress_gaps support

export function buildTimeMap(times: Float64Array): TimeMap {
  const n = times.length;
  // first index with times[i] >= t
  const lower = (t: number): number => {
    let lo = 0, hi = n;
    while (lo < hi) { const mid = (lo + hi) >> 1; if (times[mid] < t) lo = mid + 1; else hi = mid; }
    return lo;
  };
  return {
    times,
    toPos(t: number): number {
      if (n === 0) return 0;
      const i = lower(t);
      if (i === 0) return t === times[0] ? 0 : (t - times[0]) / Math.max(1, (times[Math.min(1, n - 1)] - times[0]) || 1);
      if (i >= n) return n - 1 + (t - times[n - 1]) / Math.max(1, (times[n - 1] - times[Math.max(0, n - 2)]) || 1);
      const a = times[i - 1], b = times[i];
      return b > a ? i - 1 + (t - a) / (b - a) : i;
    },
    toTime(p: number): number {
      if (n === 0) return 0;
      const i = Math.floor(p);
      if (i < 0) return times[0] + p * ((times[Math.min(1, n - 1)] - times[0]) || 1);
      if (i >= n - 1) return times[n - 1] + (p - (n - 1)) * ((times[n - 1] - times[Math.max(0, n - 2)]) || 1);
      return times[i] + (p - i) * (times[i + 1] - times[i]);
    },
  };
}

export { getPalette };
