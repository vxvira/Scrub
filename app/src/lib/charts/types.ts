// Shared types for the Scrub charting engine. Erasable TypeScript only (Node strips types in tests).

export interface Pos {
  line: number; // 1-based
  col: number; // 1-based
  endCol: number; // exclusive
}

export interface ParseError {
  message: string;
  line: number;
  col: number;
  endCol: number;
  hint?: string;
  chart?: string;
}

/** Thrown by the evaluator / scene builder; same shape as ParseError. */
export class ChartError extends Error {
  line: number;
  col: number;
  endCol: number;
  hint?: string;
  chart?: string;
  constructor(message: string, pos?: Pos, hint?: string, chart?: string) {
    super(message);
    this.name = 'ChartError';
    this.line = pos ? pos.line : 0;
    this.col = pos ? pos.col : 0;
    this.endCol = pos ? pos.endCol : 0;
    this.hint = hint;
    this.chart = chart;
  }
  describe(): string {
    const loc = this.line ? ` (line ${this.line}, col ${this.col})` : '';
    return `${this.message}${loc}${this.hint ? `  hint: ${this.hint}` : ''}`;
  }
}

// ---------------------------------------------------------------- expressions

export type BinOp =
  | '+' | '-' | '*' | '/' | '%' | '^' | 'div' | 'mod'
  | '<' | '<=' | '>' | '>=' | '==' | '!=' | 'and' | 'or';

export type Expr =
  | { t: 'num'; v: number; pos: Pos }
  | { t: 'str'; v: string; pos: Pos }
  | { t: 'bool'; v: boolean; pos: Pos }
  | { t: 'ref'; name: string; pos: Pos }
  | { t: 'dot'; base: string; field: string; pos: Pos } // table.column or theme.key
  | { t: 'index'; base: Expr; index: Expr; pos: Pos } // theme.series[i]
  | { t: 'un'; op: '-' | 'not'; a: Expr; pos: Pos }
  | { t: 'bin'; op: BinOp; a: Expr; b: Expr; pos: Pos }
  | { t: 'between'; x: Expr; lo: Expr; hi: Expr; pos: Pos }
  | { t: 'cond'; c: Expr; a: Expr; b: Expr; pos: Pos }
  | { t: 'call'; fn: string; args: Expr[]; pos: Pos };

// ---------------------------------------------------------------- chart definition

export type MarkKind =
  | 'line' | 'step' | 'area' | 'band' | 'bar' | 'box' | 'dot' | 'rule' | 'vrule'
  | 'text' | 'arrow' | 'vband' | 'hband' | 'cell';

export interface MarkAttrs {
  at?: Expr[];
  from?: Expr[];
  to?: Expr[];
  color?: Expr;
  width?: Expr;
  widthUnit?: 'px' | 'data' | 'slot';
  size?: Expr;
  opacity?: Expr;
  label?: Expr;
  dash?: Expr;
  fill?: Expr;
  stroke?: Expr;
  by?: Expr;
  where?: Expr;
  value?: Expr;
  align?: Expr;
}

export interface MarkNode {
  kind: MarkKind;
  sideways: boolean;
  attrs: MarkAttrs;
  pos: Pos;
}

export interface DrawBlock {
  mode: 'each' | 'all';
  table: string | null; // null = the layer's own rows
  marks: MarkNode[];
  pos: Pos;
}

export interface OptionDecl { name: string; expr: Expr; pos: Pos }
export interface DeriveDecl { name: string; expr: Expr; pos: Pos }
export interface StatDecl { names: string[]; fn: string; args: Expr[]; pos: Pos }
export interface AxisDecl {
  axis: 'x' | 'y' | 'y2';
  label: string;
  from?: Expr;
  to?: Expr;
  log: boolean;
  ticks?: Expr;
  labels?: Expr;
  pos: Pos;
}
export interface LayoutDecl { key: string; expr: Expr; pos: Pos }

export interface ChartDef {
  name: string;
  title?: string;
  takes: string[];
  optional: string[];
  options: OptionDecl[];
  axes: AxisDecl[];
  layout: LayoutDecl[];
  derives: DeriveDecl[];
  stats: StatDecl[];
  blocks: DrawBlock[];
}

// ---------------------------------------------------------------- data

export type ColKind = 'num' | 'time' | 'text' | 'bool';

export interface Column {
  kind: ColKind;
  /** num/bool: Float64Array (bool 0/1, NaN = null); time: Float64Array epoch milliseconds; text: string[] */
  data: Float64Array | string[];
  /** integer-valued source (affects hover formatting only) */
  int?: boolean;
  /** original column header, used for default legend labels */
  source?: string;
}

export interface Dataset {
  rows: number;
  cols: Record<string, Column>;
}

// ---------------------------------------------------------------- theme

export interface ChartTheme {
  name?: string;
  bg: string;
  fg: string;
  muted: string;
  grid: string;
  accent: string;
  up: string;
  down: string;
  series: string[];
  font: string;
  fontSize: number;
  tooltipBg: string;
}

// ---------------------------------------------------------------- plot.json

export interface PlotColumnJson {
  dtype: string;
  file?: string;
  values?: unknown[];
  source?: string;
}

export interface PlotLayerJson {
  type: string;
  title?: string;
  columns: Record<string, PlotColumnJson>;
  options?: Record<string, unknown>;
  rows?: number;
}

export interface PlotJson {
  type: string;
  title?: string;
  options?: Record<string, unknown>;
  layers: PlotLayerJson[];
  rows?: number;
}

export type RawColumn =
  | Float64Array | Float32Array | Int32Array | Uint32Array | Int16Array | Uint16Array
  | Int8Array | Uint8Array | BigInt64Array | BigUint64Array | ArrayBuffer | string[] | number[];

export type ColumnLoader = (file: string, dtype: string) => Promise<RawColumn> | RawColumn;

// ---------------------------------------------------------------- scene

export interface Rect { x: number; y: number; w: number; h: number }

export type Pts = Float64Array | Float32Array | number[];

export type DrawCmd =
  | { k: 'poly'; pts: Pts; color: string; width: number; alpha: number; dash: number[] | null }
  | { k: 'fillpoly'; pts: Pts; fill: string; alpha: number; stroke: string | null; strokeWidth: number }
  | { k: 'segs'; pts: Pts; color: string; width: number; alpha: number; dash: number[] | null }
  | { k: 'rects'; pts: Pts; fill: string | null; stroke: string | null; strokeWidth: number; alpha: number }
  | { k: 'dots'; pts: Pts; fill: string | null; stroke: string | null; strokeWidth: number; alpha: number }
  | { k: 'text'; x: number; y: number; text: string; color: string; size: number; align: 'left' | 'center' | 'right'; alpha: number }
  | { k: 'image'; rect: Rect; w: number; h: number; data: Uint8ClampedArray; alpha: number; smooth: boolean };

export interface Tick {
  value: number; // axis-space value (data value, or position in compress mode)
  pos: number; // pixel along the axis
  label: string;
  major: boolean;
}

export type AxisKind = 'linear' | 'log' | 'time' | 'category';

export interface Scale {
  kind: AxisKind;
  d0: number;
  d1: number;
  p0: number; // pixel for d0
  p1: number; // pixel for d1
}

export interface AxisScene {
  id: string; // 'x', 'p0.left', 'p0.right', ...
  side: 'bottom' | 'left' | 'right';
  kind: AxisKind;
  domain: [number, number];
  dataDomain: [number, number];
  auto: boolean;
  label: string;
  ticks: Tick[];
  minor: number[]; // pixel positions of minor ticks
  scale: Scale;
  gutter: Rect;
}

export interface PanelScene {
  index: number;
  rect: Rect;
  yAxes: AxisScene[];
  cmds: DrawCmd[];
  gridY: number[]; // pixel y of horizontal grid lines (primary axis)
  layers: number[];
}

export interface LegendItem {
  layer: number;
  label: string;
  color: string;
  hidden: boolean;
  rect: Rect;
}

export interface ColorbarScene {
  rect: Rect;
  stops: string[];
  lo: number;
  hi: number;
  ticks: Tick[];
  label: string;
}

export interface SceneLayer {
  index: number;
  label: string;
  color: string;
  hidden: boolean;
  panel: number;
  yAxisId: string;
}

export interface Scene {
  width: number;
  height: number;
  theme: ChartTheme;
  title: string;
  plotRect: Rect; // union of all panels (x extent + total y extent)
  xAxis: AxisScene;
  panels: PanelScene[];
  legend: LegendItem[];
  colorbar: ColorbarScene | null;
  layers: SceneLayer[];
  gridX: number[]; // pixel x of vertical grid lines
  grid: { x: boolean; y: boolean };
  /** compress_gaps: master time array used to map x positions back to time */
  timeMap: TimeMap | null;
  fontSize: number;
  stats: { points: number; cmds: number };
}

export interface TimeMap {
  times: Float64Array; // sorted ms
  toPos(t: number): number;
  toTime(pos: number): number;
}

export interface Viewport {
  width: number;
  height: number;
  /** x range in axis space: data units (ms for time), or positions when compress_gaps is on */
  x0?: number;
  x1?: number;
  /** manual y ranges by axis id; absent = autoscale to the visible x range */
  y?: Record<string, [number, number] | undefined>;
  hidden?: ReadonlySet<number>;
  measure?: (text: string, size: number) => number;
  /** device pixel ratio hint (only used to size 1px hairlines) */
  dpr?: number;
}
