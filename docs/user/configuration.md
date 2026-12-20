# Configuration

Everything in Scrub has a default, and every configuration file is optional. Settings are plain text so you
can read them, share them and keep them in git.

| File | Where | What it holds |
|---|---|---|
| `scrub.toml` | config folder, and any project folder | settings. The project file overrides the global one |
| `themes.toml`, `themes/*.theme` | config folder, project folder | color themes |
| `charts/*.chart` | config folder, project folder | your own chart types, see [Charts](charts.md) |
| `keybindings.toml` | config folder, project folder | keyboard shortcuts |
| `snippets.toml` | config folder | code snippets |
| `rollover.toml` | project folder, config folder | futures contract roll rules, see [Rollover](rollover.md) |
| `mbo.toml` | project folder, config folder | order-book loader windows, see [Order-book data](order-book.md) |
| `<data>.scrubmap` | next to a data file, or `<project>/mappings/` | column maps, see [Data](data.md) |

The config folder is `%APPDATA%\Scrub` on Windows and `~/Library/Application Support/Scrub` on macOS. The command
**Preferences: Open Settings File (scrub.toml)** opens the global `scrub.toml`, and **Preferences: Open Settings** shows the same
settings as a form.

## scrub.toml

```toml
[ui]
theme = "Scrub Dark"
font = "Cascadia Code"
font_size = 14
minimap = true
word_wrap = false

[run]
optimize = "fast"          # fast (-O1, quick to compile) or max (-O3 -march=native, quick to run)
debug = false              # turn on debug output
max_branch_depth = 8
max_jumps = 100_000_000    # the budget for backward or zero-progress jumps
cwd = "file"               # relative paths resolve against the "file" folder or the "project" folder

[cache]
enabled = true             # the master switch
dir = "auto"
max_size = "10 GB"
compile = true             # keep compiled programs
data = true                # keep converted datasets
results = true             # keep cell and script outputs

[plots]
window_rows = 100_000   # layers with at least this many rows are read window by window (0 = never)

[terminal]
shell = "auto"             # Git Bash if it is installed, otherwise the system shell, or a path
args = []

[python]
exe = "auto"
paths = []
tables_as = "dict"         # dict | pandas | numpy

[toolchain]
cxx = "auto"               # auto, zig, clang, gcc, msvc, or a path to a compiler
zig_version = "0.17.1"
```

## Caching

Caching is on by default. There are three caches, and each can be switched off by itself:

- **compile** keeps compiled programs keyed on your code, the compiler version and the settings, so unchanged code
  never recompiles.
- **data** keeps the converted, memory-mappable form of every dataset you load.
- **results** keeps what a cell or script printed and produced, so rerunning an unchanged cell is instant.

`max_size` bounds the total; the least recently used entries go first. **Developer: Clear Caches** empties them.

## Themes

The app ships many themes (dark, light and high-contrast). Pick one with **Preferences: Color Theme**; moving
through the list previews it live and `Esc` goes back. Your choice is saved in `scrub.toml`.

To make your own, add a file such as `midnight.theme` to the `themes` folder of the config folder (or write it into
`themes.toml`; one file can hold many themes). It reloads as you save.

```toml
[midnight]
base = "dark"                    # missing colors are filled from the dark (or light) built-in

[midnight.ui]
background = "#0b0e14"
foreground = "#c8d3e6"
sidebar    = "#0f131a"
accent     = "#7aa2f7"
border     = "#1b2230"
selection  = "#2a3b5c"

[midnight.syntax]
keyword  = "#c792ea"
number   = "#f78c6c"
string   = "#c3e88d"
comment  = "#566176"

[midnight.chart]
up   = "#26a69a"
down = "#ef5350"
series = ["#7aa2f7", "#f78c6c", "#c3e88d", "#c792ea", "#ffcb6b", "#89ddff"]
```

`base`, `ui`, `syntax` and `chart` can each be left out. Colors are `#rrggbb` or `#rrggbbaa`. The built-in themes in the
`themes` folder of the install are complete examples that list every key. See [Themes](themes.md) for the full key list.

## Keyboard shortcuts

The defaults are VS Code's. Override or add your own in `keybindings.toml`:

```toml
[[keybinding]]
key = "ctrl+alt+r"
command = "scrub.run.file"

[[keybinding]]
key = "ctrl+shift+enter"
command = "scrub.notebook.runAll"
when = "notebookFocus"
```

**Preferences: Open Keyboard Shortcuts (TOML)** opens `keybindings.toml`.

## Project settings

Put a `scrub.toml` in a project folder to change settings for that project only, for example `[run] cwd = "project"` or a
different `[python] exe`. Only the keys you write are overridden.
