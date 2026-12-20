# Tables

A table is a set of named, typed columns. Datasets are tables, and so are the results of `record`, `summarize`, `join` and
the tables Python hands back. Every verb below takes a table and gives a new one, so you can chain them.

```scrub
load "prices.csv" as px;

big     = px where volume > 1500;
ranked  = sort px by volume desc, close;
head    = first 5 of px;
tail    = last 5 of px;
more    = px with range = high - low, up = close > open;
slim    = select px: time_, c2 = close * 2;
lean    = drop px: open, high, low;
renamed = rename px: close to last_price;
```

| Verb | What it does |
|---|---|
| `t where cond` | keeps rows for which `cond` is true. `cond` sees the table's columns |
| `sort t by a [desc], b` | orders rows |
| `first n of t`, `last n of t` | the first or last rows |
| `t with c = expr, d = expr` | adds columns (or replaces ones with the same name) |
| `select t: a, b = expr` | keeps listed columns, with optional computed ones |
| `drop t: a, b` | removes columns |
| `rename t: old to new, ...` | renames columns |
| `summarize t [by k1, k2]: n = count(), total = sum(x)` | aggregate, optionally per group |
| `join a with b on key [left]` | match rows by a key column. `left` keeps unmatched rows of `a` |
| `stack a and b` | put the rows of `b` under the rows of `a` |
| `describe t` | count, mean, std, min, quartiles, max, unique count and nulls for every column |

## summarize

```scrub
stats = summarize px: n = count(), avg = mean(close), hi = max(high), volume = sum(volume);

by_direction = summarize px with up = close > open by up: n = count(), v = sum(volume);
```

Inside `summarize`, `count()` counts rows and any math function that takes a column works: `mean`, `sum`, `max`, `median`,
`p50`, `stdev`, `corr(a, b)` and so on.

## Counting and columns

- `count(t)` is the number of rows, and `count(t where cond)` counts matches.
- `t.close` is the whole column as a list, `t.close at 5` is one value.
- `unique(t.col)` is the distinct values.
- Math on columns is element-wise: `px.high - px.low`.

## Building a table row by row

```scrub
over px
    when close > open and volume >= 1500
        win = close - open;
        record big_up: time_, close, win, label = "up", n = idx;
    end
end
show big_up;
```

`record name: fields` appends a row to the table `name`, creating it the first time. A bare field name takes the variable or
column of that name, and `name = expr` gives it a value. Every `record` of one table must use the same field names and
types (ints widen to floats). `record kept: row` appends the whole current row.

## Looking at a table

`show t` prints the table with its name, row count, column names and types. In the app it becomes a grid you can sort,
scroll and search, and a `.csv` or `.parquet` export button is on its toolbar. Large tables send only the head to the
display (the first 1000 rows) and say so.
