# The math library

Scrub ships with a very large library of math, so you rarely have to write a formula yourself. It covers elementary
and special functions, number theory, statistics, rolling windows, moving averages and indicators, returns,
drawdowns and trading performance ratios, date and time arithmetic, polynomials, interpolation, and linear algebra,
with more areas arriving all the time. The full list is in the [Math reference](math-reference.md).

## Finding what you need

Open the **Docs** view (the book icon, or `Ctrl+Shift+D`) and type what you are after. The search understands:

- **names and near-names**: `sharpe`, `shrp`, `sma`, `rolling mean`;
- **plain words**: `how far a value is from the average`, `volatility`, `compound growth`;
- **formulas and symbols**: `sqrt(n)`, `sum (x - mean)^2`, `1 - SS_res / SS_tot`;
- **signatures**: `(series, int) -> series` shows everything that takes a series and a window;
- **a category**: `statistics/robust`, or `kind:stream`.

Each result shows the signature, the formula typeset, a short description, a working example with its result, related
functions, and an **Insert** button that puts a call with placeholders into your editor. Hover over any function name in the
editor to see the same card, and press `Ctrl+Space` for completions with signature help.

## Three kinds of function

| Kind | Looks like | What it does |
|---|---|---|
| **pure** | `sqrt(x)`, `normcdf(z)`, `gcd(a, b)` | a number (or a few) in, a number out |
| **series** | `mean(xs)`, `corr(a, b)`, `percentile(xs, 90)` | takes a whole column or list and gives one value, or a list |
| **stream** | `sma(close, 20)`, `rsi(close, 14)`, `atr(high, low, close, 14)` | used on every row inside `over`: gives a value per row |

```scrub
load "prices.csv" as px;

say "mean {mean(px.close)}  stdev {stdev(px.close)}  median {median(px.close)}";
say "return {(px.close at 299) / (px.close at 0) - 1 as percent}";

over px from 14
    r = rsi(close, 14);
    when r < 30 and close crosses above sma(close, 5)
        say "{idx}: oversold bounce, rsi {r to 1 places}";
    end
end
```

The same name can exist as a series function and a stream function. `mean(px.close)` (a column) is the mean of the
column. `rolling_mean(close, 20)` or `sma(close, 20)` is the per-row rolling version. The argument decides.

## Rules the whole library follows

- **Missing values are `nan`.** Series aggregates (`mean`, `stdev`, `median`, `quantile` and so on) skip `nan`.
  Two-series functions such as `corr` and `beta` use only the positions where both values exist.
- **Bad input gives `nan`, not a crash.** The square root of -1, an empty list, series of different lengths all give `nan`
  (or an empty list). A function never aborts your program.
- **Streams start empty.** A 20-row window gives `nan` for the first 19 rows.
- **Stream functions follow the data, not your loop.** After a `jmp` an indicator has the same value it would have had
  if every row had been visited.
- **Results are checked.** Every function has at least one worked example in the catalog, and the test suite runs all of
  them and compares the answer with an independent implementation.

## Constants

`pi`, `e`, `tau`, `nan`, `inf` and a set of physical and financial constants are available everywhere:

```scrub
say "circle of radius 2: {pi * 2 ^ 2}";
```

## Adding your own functions

- A formula you use often: write it with `define` and put it in a file you share between scripts.
- Anything in Python: call it from a file or module, see [Python](python.md).
- A function that should appear in the search and in hover help like the built-in ones: add a `.toml` entry to the
  catalog. The format is in `docs/CATALOG.md` in the source tree, and entries need a signature, a summary, keywords and
  a worked example.
