# Scrub: plan v0.2

Working name: **Scrub**, after scrubbing a cursor along a timeline. Renaming now is cheap and later is
painful, so say so if you dislike it.

## 1. What we are building

1. A **desktop app** for Windows and macOS that looks and feels like VS Code. It has an activity bar,
   explorer, tabs and splits, the Monaco editor, a command palette, a status bar and a bottom panel
   with terminals. It also has notebook files with cells, themes and a global config.
2. **Scrub, a plain-English language** for walking over a dataset (CSV or Parquet). One logic block
   loops over every row. `jmp` moves the cursor to another row. `branch` runs a nested piece of logic at
   another row, reads or changes things, returns values, and leaves the main cursor where it was.
3. The language **compiles to C++**, so it runs at native speed. It caches compiled code, converted data
   and notebook results by default.
4. **Everything is configurable by files**: themes, chart types, keybindings and settings.
5. **Docs** are written once the thing works.

## 2. Decisions at a glance (veto any of these)

| Topic | Choice | Why |
|---|---|---|
| Name and extensions | `Scrub`; `.scrub` script, `.scrubnb` notebook, `.chart` chart type, `.theme` theme | `.scr` is taken by Windows screensavers, so I avoided it |
| App shell | **Electron** + TypeScript UI | The renderer is identical on Windows and macOS, so a Mac we cannot test visually behaves like the Windows build we did test. Tauri is smaller but uses WebView2 on Windows and WKWebView on Mac, and the Mac side could only be verified once in CI |
| Editor | **Monaco** (the VS Code editor) | Same editor, minimap, find, multi-cursor and folding for free |
| Terminal | xterm.js, with the PTY owned by the Rust sidecar | No native Node addon to rebuild per OS. Default shell is Git Bash if installed, else PowerShell or cmd (zsh on Mac) |
| Engine | **Rust sidecar** `scrub` (compiler, driver, ingestion, PTY, file watching) | One binary that is also a CLI, so it is testable with no UI |
| Generated code | C++20 plus a small header-only runtime | Compiles quickly and has no Arrow dependency |
| C++ toolchain | **Managed Zig** (`zig c++`, i.e. clang): found on PATH, else a pinned download on first run | Same flags on Windows and Mac, no MSVC or Xcode needed. Zig 0.17.1 is already installed here. MSVC 14.51 and clang are accepted by config |
| Data ingestion | Rust reads CSV and Parquet once and writes a memory-mappable columnar cache. C++ only maps it | Fast loads, instant re-opens, tiny runtime, 4 GB cap respected by streaming in chunks |
| Blocks | `end`-terminated blocks; `{expr}` inside strings | Reads like English, copy-pastes cleanly into notebook cells |
| Repo | Private GitHub repo `vxvira/Scrub` | See section 10 on CI minutes |

Considered and rejected: forking Code-OSS. It gives literal VS Code, but the build is huge, the CI cost
would be heavy, and the Microsoft marketplace and branding terms get in the way. A VS Code extension is
not a standalone app.

## 3. The language

### 3.1 Principles

- **One cursor, one dataset in focus.** Columns are plain variables for the current row.
- **No arrays, no pointers.** Rolling windows (`avg(close, 20)`), offsets (`close 1 ago`) and
  `record` (auto-built result tables) replace manual array handling.
- **English words, ordinary math symbols.** `and`, `or`, `not`, `is`, `when`, `otherwise`; math keeps `+ - * /`.
- **Typed but inferred.** `x = 5` is an `int`. Types never change after the first assignment.
- **Errors in your words.** Line, column, what was expected, a "did you mean". Raw C++ errors are
  never shown; they map back through `#line` directives.

### 3.2 Types

| Type | Meaning | Behind the scenes |
|---|---|---|
| `int` | whole number | 64-bit by default; the compiler narrows it when it can prove the range. Overflow is an error naming the row (debug and fast builds) |
| `float` | decimal number | computed as `double`. A column stored as 32-bit stays 32-bit in memory but computes as `double`. Mixed `int`/`float` becomes `float`. The compiler widens automatically and never narrows silently |
| `bool` | true or false | |
| `text` | string | |
| `time` | timestamp | nanoseconds, with `clock` (time of day) and `day` (date) as derived values |

**Pinning with `!`** forces the exact C++ type with no clever management: `!float` is a 32-bit float,
`!double`, `!int` is a 32-bit int that wraps like C++ with defined behaviour, and `!long` is a 64-bit
int. `/` always gives a float (`7 / 2` is `3.5`); `div` and `mod` are the integer forms.

```
count = 0                  # int
price = 4500.25            # float
!float tick = 0.25         # exactly a 32-bit float, never widened
!int   lots = 3            # exactly a 32-bit int
name  = "NQ"               # text
live  = false              # bool
float fee = 2              # explicit type, 2 becomes 2.0
```

### 3.3 Program shape

Top-level code runs once. `over <dataset> ... end` is the **logic block**: its body runs once per row.
Variables declared **outside** the block persist across rows; variables declared **inside** are fresh
each row.

Inside the block you have every column by name, plus `idx` (current index), `rows`, `first` and `last`.
`close 1 ago` reads a column from an earlier row, and `close at 500` reads it at an absolute row.

### 3.4 Syntax examples

**A. First program: find breakouts**

```
load "nq_1m.parquet" as nq

over nq from 50
    when close > avg(close, 50) and volume > 2 * avg(volume, 50)
        say "{time}  breakout at {close}"
    end
end
```

`load` picks the reader from the extension (`.csv` or `.parquet`). Column names are normalised
(`Close` becomes `close`). `say` prints a line to stdout.

**B. `jmp`: move the cursor**

```
load "nq_1m.csv" as nq tz "America/New_York"

cooldown = 20

over nq
    when clock is between 12:00 and 13:00
        jmp to next clock >= 13:00          # lunch is dead, hop over it
    end

    when close crosses above avg(close, 50)
        record trades: time, close
        jmp +cooldown                       # next iteration runs at idx + 20
    end
end
```

The forms are `jmp 500` (absolute), `jmp +20` or `jmp -5` (relative), `jmp mark` (any index expression)
and `jmp to next <condition>` or `jmp to prev <condition>` (search; if nothing matches, the block
ends). `jmp` ends the current iteration, and the next one runs at the target. Jumping before row 0 is
an error. Jumping past the end finishes the block. A step budget (`max_jumps`) catches infinite
backward jumps and prints the jump chain.

**C. `branch`: look into the future, come back with a value**

```
load "nq_1m.parquet" as nq

reward = 10.0
risk   = 5.0

over nq from 50
    when close crosses above avg(close, 50)
        entry = close

        outcome, held = branch at idx + 1
            walk limit 300
                when high >= entry + reward then give "win", steps
                when low  <= entry - risk   then give "loss", steps
            end
        otherwise
            give "timeout", 300
        end

        record trades: time, entry, outcome, held
        jmp +held                           # skip the bars the trade was open
    end
end

show trades
wins = count(trades where outcome is "win")
say "win rate: {wins / count(trades) as percent}"
```

How a branch behaves:
- It gets **its own cursor**, starting at the row you name. Inside it, columns mean the *branch's* row.
  The parent's row is `outer.close`.
- `walk [limit N] ... end` advances the branch cursor row by row. `steps` counts rows walked.
  Without `walk` the body runs once at the target row.
- `give a, b` ends the branch and returns values. `otherwise` runs only if the body finished without
  giving, and it must `give`. `give` with no value just ends the branch.
- A branch **never moves the parent cursor**. The parent decides what to do with the answer (`jmp +held`).
- It can read any outer variable. It can **change** an outer variable only through `outer.name`, so
  external manipulation is always visible.
- Branches nest (depth limit `max_branch_depth`, default 8). A branch can target another dataset with
  `branch at 12 in other_data`.

One-liners: `future = close at idx + 60` is sugar for a one-shot branch that gives `close`.

```
best = 0.0
over nq
    branch at idx + 30
        when high > outer.best then outer.best = high
    end
end
say "highest high any look-ahead saw: {best}"
```

**D. Functions**

```
define rr(entry, cutoff, target) gives float
    give (target - entry) / (entry - cutoff)
end
```

Parameter types are inferred per call (the compiler emits a C++ template). Type annotations are
optional, e.g. `define rr(float entry, float cutoff, float target) gives float`. Reserved words such
as `stop`, `skip`, `give` and `end` cannot be used as variable names.

**E. Results, output and debugging**

```
record trades: time, entry, outcome, held   # creates a typed table from the first call
show trades                                  # pretty table (virtualised in the app)
save trades "trades.parquet"                 # .csv or .parquet by extension
say  "{count(trades)} trades"                # stdout
debug "idx={idx} entry={entry}"              # only when debug is on (run --debug, or [run] debug = true)
```

**F. Plotting**

```
plot candles nq from 1000 to 1400
plot line trades using time, entry with title: "Entries"

chart "Breakouts"                            # layers
    plot candles nq from 1000 to 1400
    plot dots trades using time, entry with color: green
end
```

`plot <type> <data> [using cols] [from..to] [with option: value, ...]`. `<type>` is any `.chart`
file the app can see (section 6.3).

### 3.5 What the C++ looks like

Compilation is a straightforward translation, so it stays fast and debuggable:

```cpp
// generated from trades.scrub  (#line directives map errors back to the .scrub file)
SCRUB_MAIN {
  auto nq = rt::dataset("nq", "nq_1m.parquet");
  auto& close = nq.col<double>("close");  auto& high = nq.col<double>("high");  /* ... */
  for (int64_t idx = 50, next; idx < nq.rows(); idx = next) {
    next = idx + 1;                                    // default step
    if (rt::crosses_above(close, rt::avg(close, 50, idx), idx)) {
      double entry = close[idx];
      auto [outcome, held] = [&]() -> std::tuple<rt::text, int64_t> {   // branch = lambda
        for (int64_t b = idx + 1, steps = 1; steps <= 300 && b < nq.rows(); ++b, ++steps) {
          if (high[b] >= entry + reward) return {"win", steps};
          if (low[b]  <= entry - risk)   return {"loss", steps};
        }
        return {"timeout", 300};                       // `otherwise`
      }();
      trades.add(nq.time[idx], entry, outcome, held);
      next = idx + held;                               // jmp +held
    }
  }
}
```

Rolling functions are index functions: `avg(close, 50, idx)`. They have an O(1) fast path when the
cursor advances by one, and recompute correctly after a `jmp` or inside a branch.

## 4. Pipeline and speed

```
.scrub text -> lexer/parser -> type inference -> C++ codegen -> zig c++ -> exe/dll -> run
                                  ^ dataset schema probe (parquet footer / CSV sniff)
data:   CSV/Parquet -> (Rust, chunked, multi-threaded) -> columnar cache (.scol) -> mmap in C++
```

- **Zero parse cost after first load.** The `.scol` cache is one file per column, memory-mapped.
  The schema probe tells the compiler which columns the script uses, so only those get converted.
- **Small TUs.** The runtime is header-only and lean (no Arrow, no heavy std headers), so a cell
  compiles in roughly a second. This is a goal to measure in M1, not a promise.
- **Two optimisation levels.** `fast` (`-O1`, quick compile) while editing; `max` (`-O3 -march=native`)
  for runs you care about. Set in `[run] optimize`.
- **Notebook kernel.** A persistent native host process holds datasets and variables. Each cell is
  compiled to a library and loaded into it, so re-running a cell recompiles only that cell and never
  reloads data. A crash restarts the kernel; data re-maps instantly.
- **Targets (measured and reported in M1, not promised):** hot loop within about 1.2x of hand-written
  C++; cached dataset open in under 100 ms; CSV ingestion of at least 1 GB/s on this machine.

### Caching (all on by default, all in `[cache]`)

| Cache | Key | Saves |
|---|---|---|
| Compile | hash of generated C++, runtime version, toolchain, flags | the compiler run |
| Data | path, size, mtime, content probe, column | CSV/Parquet parsing |
| Results | cell source, upstream cell hashes, dataset fingerprints | re-running unchanged cells |

## 5. Notebooks

- `.scrub` is a plain script. `.scrubnb` is a notebook, stored as **text** so it diffs well in git:

  ```
  #%% markdown
  # NQ breakout study

  #%% code
  load "nq_1m.parquet" as nq

  #%% code
  over nq from 50 ... end
  ```
- Outputs live beside the file in `.scrubnb.out/` (gitignored by default), which doubles as the result cache.
- Cells share one kernel: datasets, variables and tables persist between cells. Type-aware
  staleness: if a cell changes a variable's type, the cells that use it are marked stale.
- UI: run cell, run above/below, run all, per-cell timing, variable and dataset inspector, restart kernel.

## 6. Configuration files

Global config lives in `%APPDATA%\Scrub\` (macOS: `~/Library/Application Support/Scrub/`). A
`scrub.toml` in a project folder overrides it. Everything has a default; every file is optional.

### 6.1 `scrub.toml`

```toml
[ui]
theme = "midnight"          # name of any theme the app can see
font = "JetBrains Mono"
font_size = 14

[run]
optimize = "fast"           # "fast" | "max"
debug = false
max_branch_depth = 8
max_jumps = 100_000_000

[cache]
enabled = true
dir = "auto"
max_size = "10 GB"
compile = true
data = true
results = true

[terminal]
shell = "auto"              # Git Bash if installed, else the system shell; or a path
```

### 6.2 Themes (`themes.toml` and/or any `*.theme`)

One file can hold many themes; the app lists them all and you pick one from a menu or the palette.
VS Code theme JSON can also be imported and converted.

```toml
[midnight]
base = "dark"
[midnight.ui]
background = "#0b0e14"
sidebar    = "#0f131a"
accent     = "#7aa2f7"
[midnight.syntax]
keyword = "#c792ea"
number  = "#f78c6c"
string  = "#c3e88d"
```

### 6.3 Chart types (any `*.chart`)

A `.chart` file defines a chart type. The file name is the type name, and every `.chart` file in the
project `charts/` folder, the global `charts/` folder or the built-ins becomes available to `plot`.
Built-ins (`line`, `bar`, `dots`, `candles`, `histogram`, `heatmap`) are shipped as `.chart` files,
so they are also the documentation.

```
# candles.chart  ->  plot candles nq
takes time, open, high, low, close            # columns needed (matched by name, or `using`)
option up    = theme.green                    # overridable:  with up: "#00ff88"
option down  = theme.red
option width = 0.7

axis x is time
axis y is price from low to high

draw each row
    line at time from low to high       color (close >= open then up otherwise down)
    box  at time from open to close     width width   color (close >= open then up otherwise down)
end
```

Marks: `line`, `box`, `dot`, `area`, `bar`, `rule`, `text`. Expressions use the same syntax as scripts;
the renderer evaluates them. Large data is decimated kernel-side to the visible range.

## 7. UI plan (VS Code look and feel)

Activity bar (Explorer, Search, Datasets, Variables, Settings), sidebar, editor groups with tabs and
splits, breadcrumbs, minimap, command palette (`Ctrl+Shift+P`), quick open (`Ctrl+P`), status bar
(kernel state, theme, line/col, cache hit), bottom panel (Terminal, Output, Problems, Plots), and a
`keybindings.toml` using VS Code's default bindings. Monaco gets a Scrub grammar, completions, hover
docs, diagnostics from the compiler and a formatter (`scrub fmt`).

## 8. Repo layout

```
Scrub/
  crates/
    scrub-lang/     lexer, parser, types, diagnostics, formatter
    scrub-cpp/      C++ codegen, #line mapping, schema probe
    scrub-data/     CSV/Parquet ingestion -> .scol cache
    scrub-driver/   toolchain detection, compile cache, kernel host control, CLI `scrub`
  runtime/          header-only C++ runtime and kernel host
  app/              Electron main + TypeScript UI (workbench, notebook, charts)
  stdlib/           built-in .chart and .theme files
  docs/             PLAN.md, then the user docs
  tests/            golden tests (source -> C++ -> stdout), end-to-end, benchmarks
```

## 9. Milestones and commits

Commits are big and sparse: one commit per milestone, committed only when it works.

| # | Milestone | Contents | Status |
|---|---|---|---|
| M1 | Language core v0.1 | parser, types, codegen, runtime, ingestion, `over`/`jmp`/`branch`, output, CLI `scrub run`, golden tests, **spike results** (compile latency, zig PCH, DLL-per-cell) and benchmarks | done; first benchmarks in [BENCHMARKS.md](BENCHMARKS.md) (Parquet and `branch`-heavy runs not measured yet) |
| M2 | Kernel and caching v0.2 | persistent kernel, cell libraries, three caches, `scrub.toml` loader | done |
| M3 | Workbench v0.3 | Electron shell, Monaco, explorer, tabs, palette, themes and picker, terminals | done |
| M4 | Notebooks and charts v0.4 | notebook editor, outputs, plot panel, `.chart` engine, built-in charts | done |
| M5 | Docs and Windows release v1.0-rc | user docs (in-app and `docs/`), installer, full Windows test pass | in progress: docs, math library (3100+ functions) and tests done; installer packaging check and final test pass left |
| **Gate** | **You ask for it** | Nothing is built on the Mac before you ask | waiting |
| M6 | macOS build | built on your Mac over SSH, binary copied back, the Mac left clean (CI workflow `.github/workflows/macos.yml` is an opt-in fallback, never run) | not started |

As built, M1 to M4 landed together as one working version, so they share one commit rather than four.

**Test plan (all local, Windows):** parser fuzzing, golden tests (source to C++ to stdout), runtime
unit tests, end-to-end CLI tests on generated CSV and Parquet fixtures, UI end-to-end tests with
Playwright driving Electron, and a manual checklist. Tests stay under the 4 GB memory cap.

## 10. macOS build plan

**Default: your Mac over SSH.** When you ask for a macOS build, the sources are copied to a fresh temporary
folder on the Mac, built there, the binary is copied back, and everything that was added (the folder, anything
installed for the build) is deleted again. No CI minutes are used. The rest of this section describes the opt-in
CI fallback, used only if you ask for it.

- One workflow, `workflow_dispatch` only, written in M5 and run **once**, after your request.
- One job on an arm64 macOS runner (Apple silicon). Intel or universal builds double the compile
  and only happen if you ask.
- Cache the cargo registry, `target/` and `node_modules`. Download the pinned Zig for the smoke test.
- Steps: build the sidecar, build the Electron app, run the headless engine tests, compile and run
  a sample `.scrub` program, then upload the `.dmg`.
- Cost: macOS minutes bill at 10x on private repos (the free tier is about 200 macOS minutes a month),
  and are free on public repos. The repo is private for now; decide before the run whether to flip it.
- The build will be **unsigned** (Gatekeeper asks for right-click, then Open). Signing and notarising
  needs an Apple Developer account.
- UI automation cannot run on macOS in this setup, so the Mac UI is only verified to build and launch.
  Plan on a quick manual look on a real Mac.

## 11. Risks to spike in M1

1. C++ compile latency per cell with `zig c++` (target about 1 s). The fallback is a thinner runtime
   or MSVC and clang through config.
2. Precompiled headers under `zig c++` are unproven. The fallback is a lean header-only runtime.
3. Per-cell libraries on Windows need unique file names (hash-based). `zig c++ -shared` and a shared runtime
   DLL need checking; the fallback is exe-per-run with the kernel holding only data.
4. Parquet coverage (compression codecs, nested types): flat columns first, nested types unsupported.

## 12. Assumptions I made

- `!float` and friends mean "exactly this C++ type, do not manage it" (section 3.2).
- A branch reads outer variables freely and writes them only through `outer.` (section 3.4 C).
- Dataset time columns are UTC unless `tz` is given on `load`.
- Single-dataset `over` loops in v1; multi-dataset branches (`in other_data`) are designed in but
  land after the first milestone if they threaten the schedule.
