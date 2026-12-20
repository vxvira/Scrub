# Getting started

## Install and open

Scrub runs on Windows 10 and later and on macOS. Install it, open it, and choose **File > Open Folder** to pick
a project folder. Scrub looks for a C++ compiler the first time you run something. If it does not find one it
offers to download a small, pinned compiler (Zig) into its own cache, about 100 MB, with no admin rights.

The window looks like VS Code: an activity bar on the left (Explorer, Search, Datasets, Variables, Docs), the
editor in the middle, and a panel at the bottom with **Terminal**, **Output**, **Problems** and **Plots**.
`Ctrl+Shift+P` opens the command palette and `Ctrl+P` opens a file by name.

## Your first program

Create `hello.scrub`:

```scrub
x = 3;
y = 4.5;
say "x plus y is {x + y}";

total = 0;
for each n in [1, 2, 3, 4]
    total += n;
end
say "total = {total}";
```

Press `F5` (or **Run > Run File**). The output panel shows:

```text
x plus y is 7.5
total = 10
```

Text inside `{ }` in a string is an expression. `{x + y}` is replaced by its value.

## Your first dataset

Put `prices.csv` next to your script. It needs a header row; Scrub also reads files without one (see
[Data and column maps](data.md)).

```scrub
load "prices.csv" as px;

say "rows: {count(px)}";

over px from 20
    when close crosses above sma(close, 5)
        say "{time_}  cross above the 5-bar average at {close}";
    end
end
```

What happened:

1. `load` converted the file once into a memory-mapped cache, so later runs open it instantly.
2. `over px` ran the indented block once per row. Inside it, `close`, `open`, `volume` and the rest are the
   values on the current row.
3. `sma(close, 5)` is a 5-row simple moving average. It stays correct even if you jump around the data.
4. The column called `time` is shown as `time_`, because `time` is a word the language uses for a type. See
   [Data and column maps](data.md) for how names are chosen, and how to pick your own.

## A notebook

Create `study.scrubnb` (or **File > New Notebook**). A notebook is a list of cells. Code cells share their
variables and datasets, so a table you build in one cell is there in the next. `Shift+Enter` runs a cell and
moves to the next one. See [Notebooks](notebooks.md).

## Where things are stored

| What | Windows | macOS |
|---|---|---|
| Settings, themes, chart types | `%APPDATA%\Scrub` | `~/Library/Application Support/Scrub` |
| Caches (compiled programs, converted data) | `%LOCALAPPDATA%\Scrub\cache` | `~/Library/Caches/Scrub` |

A `scrub.toml` inside a project folder overrides the global one for that project. See
[Configuration](configuration.md).

## When something goes wrong

Errors point at your own line and column, say what is wrong in plain words, and often suggest a fix. See
[Errors](errors.md).
