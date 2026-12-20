// Hover help for `plot <type> ...`: what the chart type draws, which columns `using` takes and which options it has.
// Mirrors the built-in table in docs/user/charts.md (stdlib/charts/*.chart).

export interface ChartHelp {
  takes: string;
  options: string;
  draws: string;
}

export const CHART_HELP: Record<string, ChartHelp> = {
  line: { takes: 'x, y', options: 'width (1.5), style ("solid", "dashed", "dotted", "dashdot")', draws: 'One series. x can be time, numbers or categories.' },
  step: { takes: 'x, y', options: 'width (1.5)', draws: 'Holds each value until the next row (positions, signals, rates).' },
  area: { takes: 'x, y', options: 'fade (0.25), width (1.5)', draws: 'A line with the region down to zero filled.' },
  bar: { takes: 'x, y', options: 'width (0.8), signed (false), negative', draws: 'One bar per row from zero to y. x can be categories.' },
  dots: { takes: 'x, y, [size], [group]', options: 'diameter (6), fade (0.85)', draws: 'Scatter plot. `size` scales each dot, `group` gives one colored series per value.' },
  candles: { takes: 'time, open, high, low, close', options: 'up, down, width (0.7)', draws: 'Candlesticks. For intraday data add `with compress_gaps: true`.' },
  ohlc: { takes: 'time, open, high, low, close', options: 'up, down, tick (0.35)', draws: 'OHLC bars: tick left at the open, right at the close.' },
  volume: { takes: 'time, volume, [open], [close]', options: 'up, down, neutral, width (0.8)', draws: 'Volume bars, colored by candle direction when open and close are given.' },
  histogram: { takes: 'values', options: 'bins (0 = auto), normalize (false)', draws: 'Distribution of one column.' },
  density: { takes: 'values, [group]', options: 'points (128), fade (0.2)', draws: 'Smoothed distribution, one curve per group.' },
  violin: { takes: 'values, [group]', options: 'spread (0.42), fade (0.45)', draws: 'A mirrored density per group.' },
  box: { takes: 'values, [group]', options: 'width (0.5)', draws: 'Median, quartile box, whiskers at 1.5 x IQR and outlier dots, one box per group.' },
  heatmap: { takes: 'x, y, z', options: 'palette ("viridis"), zmin, zmax', draws: 'One cell per (x, y) row colored by z.' },
  band: { takes: 'x, lo, hi, [mid]', options: 'edge (0.7)', draws: 'The region between `lo` and `hi`, with an optional middle line.' },
  equity: { takes: 'time, equity', options: 'width (1.8), shade', draws: 'Equity curve, its running peak (dotted) and the drawdown shaded between them.' },
  waterfall: { takes: 'step, change', options: 'up, down, width (0.7)', draws: 'Each step adds `change` to the running total.' },
};

export function chartHelpMarkdown(type: string): string | null {
  const h = CHART_HELP[type];
  if (!h) return null;
  const cols = h.takes.split(/,\s*/).map((c) => c.replace(/[\[\]]/g, '')).join(', ');
  return [
    `**plot ${type}**: ${h.draws}`,
    `\`\`\`scrub\nplot ${type} <table> using ${cols};\nplot ${type} <table> using ${cols} with color: "#ff9900";\n\`\`\``,
    `Columns: ${h.takes} (brackets are optional)`,
    `Options: ${h.options}`,
    'Without `using`, columns are matched by name.',
  ].join('\n\n');
}

/** The chart type when `word` is the `plot` keyword or the type right after it on this line, else null. */
export function chartTypeAt(line: string, word: string, startCol: number): string | null {
  const m = /^\s*(?:chart\s+"[^"]*"\s+)?plot\s+([A-Za-z_]\w*)/.exec(line) ?? /\bplot\s+([A-Za-z_]\w*)/.exec(line);
  if (!m) return null;
  const type = m[1];
  const typeStart = m.index + m[0].length - type.length + 1;
  if (word === 'plot' || (word === type && startCol === typeStart)) return type;
  return null;
}
