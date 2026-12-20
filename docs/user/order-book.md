# Order-book data (tick prices from market-by-order)

Market-by-order (MBO) files hold every order event: adds, modifies, cancels, trades. They are huge (hundreds of millions
of rows), and most programs only want the trade prices. The order-book loader reads such a file and builds a small tick table.

```scrub nocheck
load "nq_mbo.parquet" as ticks book "mbo";

chart "NQ ticks"
  plot line ticks using ts, price;
  plot line ticks using ts, bid with color: "#3fb950", opacity: 0.5;
  plot line ticks using ts, ask with color: "#f85149", opacity: 0.5;
end
```

`book "mbo"` turns the loader on for that `load` and picks the `[mbo]` section of `mbo.toml`. The file needs the columns
`ts, action, side, price, size, order_id` (and `snapshot`, if present). `action` holds `Add`, `Modify`, `Cancel`, `Trade`,
`Fill` and `Reset`. A `Trade` row is the aggressor, a `Fill` is the resting order that was hit.

## The table you get

One row per trade:

| Column | Meaning |
|---|---|
| `ts` | time of the trade |
| `price`, `size` | trade price and size |
| `side` | `Buy` or `Sell`, the aggressor |
| `bid`, `ask`, `mid`, `spread` | the best bid and ask in the order book just before the trade |

## mbo.toml

Scrub reads `mbo.toml` from the project folder, then from the config folder. Each section is a named rule set.

```toml
[mbo]
from = "2026-03-11"        # only this window is read (UTC): a date, or "2026-03-11 14:30"
to = "2026-03-12"
book = "auto"              # auto | true | false
# break_gaps = 120         # a silence longer than this many seconds breaks plotted lines (adds one row of nan)
# max_rows = 1000000       # stop after this many ticks
```

## It only loads what you use

- **Only the columns you use.** If your program never mentions `bid`, `ask`, `mid` or `spread`, the order book is not even
  built and the loader just filters trades, which is much faster. `book = true` or `false` forces it either way.
- **Only the time window.** Parts of the file outside `from` / `to` are never read. When the book is needed, reading starts at
  the beginning of the day of `from`, because the book is seeded from that day's snapshot.
- **Only parquet columns it needs.** Columns such as `ts_orig` or `gap_ms` are skipped.
- The result is cached like any dataset, per window and per set of columns used.

Without `from` and `to` the whole file is read once, which for a file of hundreds of millions of rows takes a while and
makes a large table. Set a window.

## Plotting millions of ticks

A plot of a table with millions of rows does not load every tick: the Plots panel reads only the visible range from disk and thins it
to about a point per pixel, then reads again as you pan and zoom. See [Very large tables](charts.md#very-large-tables).

## Notes

- Order events are replayed in file order. `Reset` clears the book, `Add` and `Modify` set an order's price and size, `Cancel`
  removes it, and `Trade` and `Fill` do not change it (the `Cancel` that follows a fill does).
- `bid` and `ask` are the book just before the trade is applied, so a trade that sweeps several levels or prints as the book moves
  can fall outside them. Gaps in the feed show up as stale quotes. A side with no orders gives `nan`.
- Times are UTC.
