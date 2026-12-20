# Charts

```scrub nocheck
plot candles px from 1000 to 1400;
plot line trades using time_, entry with title: "Entries";

chart "Breakouts"
    plot candles px from 1000 to 1400;
    plot dots trades using time_, entry with color: "#ff9900";
end
```

`plot <type> <table> [using col, col] [from a to b] [with option: value, ...]`

- `<type>` is the name of a chart type, which is the name of a `.chart` file (see below).
- `using` chooses which columns feed the chart, in the order the chart's `takes` line lists them. Without it, columns are
  matched by name.
- `from a to b` plots only rows `a` up to (not including) `b`.
- `with` sets options the chart type declares, such as colors and widths.
- `chart "title" ... end` puts several plots on one set of axes as layers.

In the app a plot appears under the cell (or in the **Plots** panel for scripts) and you can pan, zoom, hover and
save it as an image. Big datasets are thinned to the visible range, so plotting a million rows is smooth. Run without the
app (`scrub run`) a plot prints a one-line summary instead.

## Built-in chart types

Sixteen chart types ship with Scrub. They are ordinary `.chart` files (the `stdlib/charts` folder): open one to see how it
is made, copy it into your project's `charts` folder, and change it. `using` takes the columns in the order shown in the
Columns column below; columns in brackets are optional.

| Type | Columns | Options (default) | What it draws |
|---|---|---|---|
| `line` | x, y | `width` (1.5), `style` ("solid", "dashed", "dotted", "dashdot") | one series; x can be time, numbers or categories |
| `step` | x, y | `width` (1.5) | holds each value until the next row (positions, signals, rates) |
| `area` | x, y | `fade` (0.25), `width` (1.5) | a line with the region down to zero filled |
| `bar` | x, y | `width` (0.8), `signed` (false), `negative` (theme down color) | one bar per row from zero to y; x can be categories; with `signed: true` negative bars use `negative` |
| `dots` | x, y, [size], [group] | `diameter` (6), `fade` (0.85) | scatter plot; `size` scales each dot, `group` gives one colored series per value and a legend |
| `candles` | time, open, high, low, close | `up`, `down` (theme), `width` (0.7) | candlesticks; rising use `up`, falling `down` |
| `ohlc` | time, open, high, low, close | `up`, `down` (theme), `tick` (0.35) | OHLC bars: ticks left at the open, right at the close |
| `volume` | time, volume, [open], [close] | `up`, `down`, `neutral` (theme), `width` (0.8) | volume bars, colored by candle direction when open and close are given |
| `histogram` | values | `bins` (0 = automatic), `normalize` (false) | distribution of one column; `normalize: true` shows density instead of counts |
| `density` | values, [group] | `points` (128), `fade` (0.2) | smoothed distribution (gaussian kernel), one curve per group, each scaled to peak at 1 |
| `violin` | values, [group] | `spread` (0.42), `fade` (0.45) | a mirrored density per group, for comparing distributions side by side |
| `box` | values, [group] | `width` (0.5) | median, quartile box, whiskers at 1.5 x IQR and outlier dots, one box per group |
| `heatmap` | x, y, z | `palette` ("viridis"), `zmin`, `zmax` (data range) | one cell per (x, y) row colored by z; palettes: viridis, magma, plasma, inferno, coolwarm, blues, greens, reds, gray, theme |
| `band` | x, lo, hi, [mid] | `edge` (0.7) | the region between `lo` and `hi` with edge lines and an optional middle line |
| `equity` | time, equity | `width` (1.8), `shade` (theme down color) | equity curve, its running peak (dotted) and the drawdown shaded between them |
| `waterfall` | step, change | `up`, `down` (theme), `width` (0.7) | each step adds `change` to the running total (pnl by month, attribution) |

```scrub nocheck
plot histogram trades using pnl with bins: 30;
plot box trades using pnl, side;
plot heatmap grid using hour, weekday, pnl with palette: "coolwarm";
plot equity curve using time_, equity;
```

Options every chart type understands (set with `with name: value`):

| Option | Meaning |
|---|---|
| `color` | layer color (default: the next theme series color) |
| `label` / `title` | legend label (default: the chart type's title) |
| `opacity` | multiplier for every mark of the layer |
| `yaxis` | `"left"` or `"right"`: which y axis the layer uses |
| `panel`, `height` | stack layers in separate panels that share the x axis; `height` is the relative height of the panel the layer opens |
| `legend`, `grid` | show or hide the legend and the grid lines |
| `compress_gaps` | remove non-trading gaps on a time axis (for intraday candles: `with compress_gaps: true`) |
| `xlog`, `ylog` | logarithmic axes |
| `tz_offset` | minutes added to UTC for time axis labels |
| `padding` | inner padding of the plot in pixels |

An option a chart does not know produces a warning with a "did you mean" suggestion instead of being ignored silently.

## Very large tables

A plot of a table with millions of rows does not load every row. When a layer of type `line`, `step`, `area`, `band`, `equity`,
`candles`, `ohlc` or `volume` has at least `[plots] window_rows` rows (100,000 by default, see
[Configuration](configuration.md)), the Plots panel reads only the rows of the visible range from disk and thins them to about
one point per pixel: a line keeps the lowest and highest value of every pixel column, candles and volume bars are combined
per pixel column. When you pan or zoom (and the view settles) it reads the new range. Memory use stays small however large the table is.

Conditions: the x column must be sorted ascending (time columns are), the layer's columns must be numbers, and the plot must
not use `compress_gaps` (its positions depend on all the data). Other chart types, and smaller layers, load whole as before.
The hover tooltip snaps to the thinned points when zoomed out, and to the real rows once you zoom in far enough.

## Your own chart types

A chart type is a text file ending in `.chart`. Its file name is its name. Put it in:

1. the `charts` folder of your project (highest priority),
2. the `charts` folder of your config directory (`%APPDATA%\Scrub\charts`),
3. nothing else: the built-ins are the fallback.

Every `.chart` file found there becomes a type you can pass to `plot`. A chart named `volatility_cone.chart` is used as
`plot volatility_cone px`.

```text
# candles.chart
title "Candles"
takes time, open, high, low, close            # required columns
option up    = theme.up                       # can be changed with:  with up: "#00ff88"
option down  = theme.down
option width = 0.7

axis x is time
axis y is price from low to high

draw each row
    line at time from low to high    color (close >= open then up otherwise down)
    box  at time from open to close  width width  color (close >= open then up otherwise down)
end
```

| Line | Meaning |
|---|---|
| `title "..."` | the name shown to people |
| `takes a, b, c` | the columns this chart needs |
| `option name = value` | a setting, with a default, that `with name: value` can override |
| `axis x is ...` / `axis y is label [from e to e]` | axis labels and ranges |
| `draw each row ... end` | draw marks once per row |
| `draw all ... end` | draw once with whole columns (for lines and areas that connect rows) |

Marks: `line`, `box`, `dot`, `area`, `bar`, `rule`, `text`, with attributes `at`, `from`, `to`, `color`, `width`, `size`,
`opacity` and `label`. Expressions use the same syntax as scripts (arithmetic, comparisons, `and`, `or`, `not`,
`cond then a otherwise b`, `min`, `max`, `abs`, `sqrt`, `log`, `exp`) over the chart's columns, its options and `theme.*`
colors, so every chart follows the active theme.

Mistakes in a `.chart` file show up with the file's line and column, just like script errors.
