# Scrub

Scrub is a desktop app for working with data the way a notebook does, driven by a small plain-English
language. You write what should happen to each row, and Scrub turns it into C++, compiles it and runs it
at native speed.

```scrub
load "prices.csv" as px;

over px from 20
    when close crosses above sma(close, 5)
        say "{time_}  cross at {close}";
    end
end
```

## Where to start

| If you want to... | Read |
|---|---|
| Run your first program | [Getting started](getting-started.md) |
| Learn the language in ten minutes | [Language tour](language-tour.md) |
| Load CSV or Parquet files and rename columns | [Data and column maps](data.md) |
| Stitch futures contracts into one series | [Contract rollover](rollover.md) |
| Build tick prices from market-by-order data | [Order-book data](order-book.md) |
| Loop over rows, jump around and look ahead | [over, jmp and branch](over-jmp-branch.md) |
| Filter, sort, join and summarize tables | [Tables](tables.md) |
| Find a formula or an indicator | [The math library](math.md) |
| Call your own Python functions | [Python](python.md) |
| Work in notebook cells | [Notebooks](notebooks.md) |
| Draw charts or define your own chart types | [Charts](charts.md) |
| Change themes, fonts, caching and shortcuts | [Configuration](configuration.md) |
| Work on one machine from another, or with a colleague | [Syncing devices](sync.md) |
| Let an AI assistant use Scrub | [The MCP server](mcp.md) |
| Understand an error message | [Errors](errors.md) |
| Use Scrub from a terminal | [Command line](cli.md) |
| Look up every function | [Math reference](math-reference.md) |

## Ideas worth knowing up front

- **You never manage arrays.** A column is a name. Inside a loop over a table, `close` is the value on the
  current row. `close 3 ago` and `close at idx + 3` read other rows.
- **Types are simple.** `int`, `float`, `bool`, `text`, `time`, `clock`, `list`, `table`. Scrub picks the
  machine type for you. Write `!float` or `!int` only when you need an exact C++ type.
- **Looping is a block.** `over table ... end` visits rows. `jmp` moves the cursor, and `branch` runs a small
  side-trip at another row (a look-ahead, for example) and brings back an answer.
- **Everything is configurable with plain files.** Themes, chart types, column maps and settings are text files you can
  edit, share and keep in git.
- **It is fast by default.** Compiled programs, converted datasets and results are cached. A rerun of an
  unchanged cell does almost nothing.
