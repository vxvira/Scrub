// Function catalogue shared by the parser (static arity/name checks) and the evaluator.

export interface FuncInfo {
  min: number;
  max: number; // Infinity for variadic
  doc: string;
}

export const FUNCS: Record<string, FuncInfo> = {
  // scalar math
  abs: { min: 1, max: 1, doc: 'absolute value' },
  sqrt: { min: 1, max: 1, doc: 'square root (nan for negatives)' },
  log: { min: 1, max: 1, doc: 'natural logarithm' },
  log10: { min: 1, max: 1, doc: 'base-10 logarithm' },
  log2: { min: 1, max: 1, doc: 'base-2 logarithm' },
  exp: { min: 1, max: 1, doc: 'e to the power x' },
  floor: { min: 1, max: 1, doc: 'round down' },
  ceil: { min: 1, max: 1, doc: 'round up' },
  round: { min: 1, max: 2, doc: 'round to nearest (optional digits)' },
  pow: { min: 2, max: 2, doc: 'pow(x, y) = x to the power y' },
  sign: { min: 1, max: 1, doc: '-1, 0 or 1' },
  clamp: { min: 3, max: 3, doc: 'clamp(x, lo, hi)' },
  isnan: { min: 1, max: 1, doc: 'true if x is nan' },
  ifnan: { min: 2, max: 2, doc: 'ifnan(x, fallback)' },
  sin: { min: 1, max: 1, doc: 'sine (radians)' },
  cos: { min: 1, max: 1, doc: 'cosine (radians)' },
  // min/max: scalar with 2+ args, whole column with 1 arg, rolling with (column, window>=2)
  min: { min: 1, max: Infinity, doc: 'min(a, b, ...) | min(col) | min(col, window)' },
  max: { min: 1, max: Infinity, doc: 'max(a, b, ...) | max(col) | max(col, window)' },
  // aggregates / rolling
  mean: { min: 1, max: 2, doc: 'mean(col) whole column | mean(col, window) rolling' },
  sum: { min: 1, max: 2, doc: 'sum(col) | sum(col, window)' },
  median: { min: 1, max: 1, doc: 'median of a column' },
  std: { min: 1, max: 1, doc: 'standard deviation of a column' },
  first: { min: 1, max: 1, doc: 'first finite value of a column' },
  last: { min: 1, max: 1, doc: 'last finite value of a column' },
  rolling_mean: { min: 2, max: 2, doc: 'rolling mean over a window' },
  rolling_sum: { min: 2, max: 2, doc: 'rolling sum over a window' },
  rolling_min: { min: 2, max: 2, doc: 'rolling minimum over a window' },
  rolling_max: { min: 2, max: 2, doc: 'rolling maximum over a window' },
  cum: { min: 1, max: 1, doc: 'cumulative sum (nan counts as 0)' },
  runmax: { min: 1, max: 1, doc: 'running maximum' },
  runmin: { min: 1, max: 1, doc: 'running minimum' },
  prev: { min: 1, max: 2, doc: 'value from the previous row (or n rows back)' },
  next: { min: 1, max: 2, doc: 'value from the next row (or n rows ahead)' },
  norm: { min: 1, max: 1, doc: 'rescale a column to 0..1' },
  code: { min: 1, max: 1, doc: 'category number (0,1,2...) in order of first appearance' },
  // helpers for colors / presence / text
  ramp: { min: 1, max: 2, doc: 'ramp(t, palette) color for t in 0..1' },
  series: { min: 1, max: 1, doc: 'series(k) k-th color of the theme palette' },
  given: { min: 1, max: 1, doc: 'true when an optional column was supplied' },
  text: { min: 1, max: 1, doc: 'convert to text' },
  fmt: { min: 1, max: 2, doc: 'fmt(x, digits) number as text' },
};

export const CONSTANTS: Record<string, number> = {
  pi: Math.PI,
  e: Math.E,
  tau: Math.PI * 2,
  nan: NaN,
  inf: Infinity,
};

/** names always in scope inside expressions (besides columns / options) */
export const BUILTIN_NAMES = ['idx', 'rows', 'pi', 'e', 'tau', 'nan', 'inf'];

/** options every chart type understands, with their documented meaning */
export const IMPLICIT_OPTIONS: Record<string, string> = {
  color: 'layer color (default: next theme series color)',
  swatch: 'legend swatch color (default: color)',
  label: 'legend label (default: the chart title)',
  title: 'alias of label',
  opacity: 'multiplier for every mark of the layer',
  yaxis: '"left" or "right": which y axis the layer uses',
  panel: 'panel number (0 = main) or name; panels stack vertically sharing x',
  height: 'relative height of the panel this layer opens',
  legend: 'show the legend entry / legend',
  grid: 'show grid lines',
  compress_gaps: 'remove non-trading gaps on time axes',
  xlog: 'logarithmic x axis',
  ylog: 'logarithmic y axis',
  padding: 'inner padding of the plot in pixels',
  tz_offset: 'minutes added to UTC for time axis labels',
};

export const THEME_KEYS = [
  'up', 'down', 'fg', 'bg', 'grid', 'accent', 'muted', 'series', 'green', 'red',
];

export const PALETTE_NAMES = [
  'viridis', 'magma', 'plasma', 'inferno', 'coolwarm', 'blues', 'greens', 'reds', 'gray', 'theme',
];
