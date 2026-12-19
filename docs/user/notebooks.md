# Notebooks

A `.scrubnb` file is a notebook: a list of markdown cells and code cells that share one running session.
It is stored as plain text, so it diffs and merges in git.

```text
#%% scrub-notebook v1
#%% markdown
# NQ breakout study
Looking at crosses of the 50-bar average.

#%% code
load "nq_1m.parquet" as nq

#%% code
over nq from 50
    when close crosses above avg(close, 50)
        record signals: time_, close
    end
end
show signals
```

## Working in cells

| Action | Keys |
|---|---|
| Run the cell | `Ctrl+Enter` |
| Run the cell and move to the next | `Shift+Enter` |
| Run all cells / run above / run below | toolbar, or the command palette |
| Add a code cell / markdown cell | `B` below, `A` above in command mode, or the `+ Code` / `+ Markdown` buttons |
| Restart the session | toolbar. This forgets every variable and dataset |

All code cells share **one session**. Datasets you load, variables you set and tables you `record` are there in later
cells. Functions you `define` are available in later cells too. Each cell is compiled and run as its own small
program, which loads the variables it uses and saves the ones it changes, so a cell never slows down because the
notebook is large.

Markdown cells use ordinary Markdown, with `$...$` and `$$...$$` for math.

## What you see under a cell

- `say` text, in order, as the program prints it.
- `show` tables as sortable, scrollable grids. Click a column header to sort. Long tables show the first 1000 rows.
- `plot` and `chart` as interactive charts: pan, zoom, hover for values.
- Errors with the offending line highlighted and the hint under it.
- A timing line: compile time, run time, and whether the compiled program or the loaded data came from the cache.

## Variables and datasets

The **Variables** view lists every global in the session with its type and a short summary, and the datasets that are
loaded with their rows and columns. Clicking a table opens it as a grid.

If a cell changes a variable's type, the cells that use it are marked **stale** until you run them again.

## Caching

A cell that has not changed, and whose inputs have not changed, is not recompiled or rerun: its output appears
instantly. Outputs live next to the notebook in `<notebook>.scrubnb.out/`, which is ignored by git by default.
Turn caching off, or limit its size, under `[cache]` in [Configuration](configuration.md).

## Plain scripts too

Everything works the same in a plain `.scrub` file. The difference is that a script runs top to bottom in one go and
exits, while a notebook keeps its session. Open either type from the Explorer.
