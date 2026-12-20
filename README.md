<img width="2559" height="1439" alt="Screenshot 2026-12-20 000612" src="https://github.com/user-attachments/assets/ad7a0448-1121-49d0-aeec-d010eeb76568" />

# Scrub

This is vibecoded btw, apologies for any bugs and such

Key advantages before you read (some re-specified below, but whatever):
- A lot of math built in
- Easy to write and read
- Focus on logic > boilerplate (everything is behind the scenes (configurable) magic, caching, lazy loading, etc, is all handled by scrub)
- The editor itself is nice to use across devices and will eventually fully integrate cloud support (so you can buy a cheap vps and host your data & code there, only editing from your machine)
- Plotting is super simple

Something I think scrub handles really well compared to general purpose languages is data management; you dont have to do anything yourself and should you want changes you can edit the config files. This theme persists too, for example the auto-rollover logic lets you use a toml to decide when to rollover in just a few lines. 


A VS Code-style desktop app (Windows, macOS) for notebook-like data work, driven by a plain-English
language that compiles to C++. Point it at a CSV or Parquet file, write a logic block that walks the
rows, `jmp` to other rows, and `branch` ahead to look at the future without losing your place.

```scrub
load "prices.csv" as px;

over px from 20
    when close crosses above sma(close, 5)
        say "{time_}  cross above the 5-bar average at {close}";
    end
end

plot candles px;
```

## What is in it

- **The language.** Plain English, simple typed variables (`float`, `int`, `bool`, `text`, with `!float x` to force a
  type), tables instead of arrays, `over` blocks that loop over a dataset, `jmp`, and `branch` for look-ahead.
  It compiles to readable, `#line`-mapped C++20 and builds with a bundled `zig c++`, with three caches on by default.
- **A very large math library.** About 3,100 functions (statistics, distributions and hypothesis tests, regression and time series,
  technical indicators, finance and risk, signal processing, geometry, units, numerical methods,
  text, calendar, random numbers, ...), all searchable inside the app with their formulas (`Ctrl+Shift+D`).
- **Data.** CSV and Parquet, column maps (`.scrubmap`) with a live excerpt of the file, non-market datasets, and calls
  into your Python files whose results come back as ordinary Scrub values.
- **Charts.** Sixteen built-in chart types. A chart type is a `.chart` file, so you can add your own and `plot` it by name.
- **The app.** Electron, Monaco and xterm.js with the VS Code layout: explorer, tabs, split editors, command palette,
  quick open, notebooks (`.scrubnb`), a data viewer, Plots, Problems and Output panels, and a terminal that opens
  Git Bash when it is installed. Themes are plain files; sixteen ship with the app.
- **Device sync.** Pair devices and edit the same files live (operational transformation over pinned TLS 1.3); code,
  runs and terminals live on one host, other devices are thin editors, and `scrub host` shares a machine without the app.
- **An MCP server.** `scrub mcp` gives AI assistants tools to type-check and run Scrub code, edit files, search the math
  library and read the docs, standalone or as a paired device that types into your open editors.

## Documentation

- [User guide](docs/user/index.md): also available inside the app (**Help**).
- [Language spec](docs/SPEC.md), [file formats](docs/FORMATS.md), [math catalog contract](docs/CATALOG.md),
  [sidecar protocol](docs/PROTOCOL.md), [device sync design](docs/SYNC.md).
- [Design and milestones](docs/PLAN.md).

## Layout

| Folder | Contents |
|---|---|
| `crates/` | Rust: compiler (`scrub-lang`), data ingestion, driver and CLI (`scrub`) |
| `runtime/` | header-only C++ runtime the generated code links against |
| `stdlib/` | math catalog (`math/*.toml`), chart types, built-in themes |
| `app/` | the Electron app (renderer, main process, end-to-end tests) |
| `tests/` | golden language tests, C++ runtime tests, math checks |
| `tools/` | test runners, the memory-capped job runner, doc generators |

## Developing

Everything heavy runs through `tools/serial.py`, which takes a lock (one heavy job at a time) and caps memory with a
Windows job object:

```powershell
python tools/serial.py --mem-gb 3.5 -- cargo build -p scrub-driver --features data
python tools/lang_tests.py        # golden language tests
python tools/cpp_tests.py         # C++ runtime tests
python tools/catalog_check.py     # math catalog consistency
cd app; npm test                  # unit tests
cd app; npm run test:e2e          # UI tests with the mock engine
$env:SCRUB_E2E_REAL = "1"; npm run test:e2e -- real   # UI tests with the real engine
```

Commit and CI rules are in [CONTRIBUTING.md](CONTRIBUTING.md); `.githooks/commit-msg` enforces the no-trailers rule once
you run `git config core.hooksPath .githooks`.

## Status

Windows build working end to end (language, math library, app, notebooks, charts, docs). The macOS build has not
been run yet; it is a single manual workflow that runs only after the Windows release is fully tested and approved.
