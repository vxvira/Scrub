# File formats and conventions

## 1. Directories

| Purpose | Windows | macOS |
|---|---|---|
| Config dir | `%APPDATA%\Scrub\` | `~/Library/Application Support/Scrub/` |
| Cache dir | `%LOCALAPPDATA%\Scrub\cache\` | `~/Library/Caches/Scrub/` |
| Project config | `<project>/scrub.toml` (overrides global) | same |

Under the config dir (all optional): `scrub.toml`, `themes.toml`, `themes/*.theme`, `charts/*.chart`,
`keybindings.toml`, `snippets.toml`. Project dirs may also contain `charts/` and `themes/`.
Under the cache dir: `data/` (columnar caches), `bin/` (compiled programs by hash), `toolchain/`,
`sessions/<id>/` (notebook state), `catalog.json`.

## 2. `scrub.toml`

```toml
[ui]
theme = "Scrub Dark"
font = "Cascadia Code"
font_size = 14
minimap = true
word_wrap = false

[run]
optimize = "fast"          # fast (-O1) | max (-O3 -march=native)
debug = false
max_branch_depth = 8
max_jumps = 100_000_000
cwd = "file"               # file | project

[cache]
enabled = true
dir = "auto"
max_size = "10 GB"
compile = true
data = true
results = true

[terminal]
shell = "auto"             # git bash if installed, else system shell; or a path
args = []

[python]
exe = "auto"               # path to python, or "auto" (py launcher / python on PATH)
paths = []                 # extra sys.path entries
tables_as = "dict"         # dict | pandas | numpy  — how tables are passed to python

[toolchain]
cxx = "auto"               # auto | zig | clang | gcc | msvc | /path/to/compiler
zig_version = "0.17.1"
```

## 3. `.scrubmap` — per-dataset column mapping

Sits next to the data file as `<datafile>.scrubmap` (e.g. `nq_1m.csv.scrubmap`), or is named in
`load ... using "x.scrubmap"`, or lives in `<project>/mappings/<datafile>.scrubmap`. TOML.

```toml
version = 1

[file]
header = "auto"                    # true | false | "auto". With false (or no header) use indexes below
delimiter = "auto"                 # "," ";" "\t" "|" or "auto"
quote = "\""
skip_rows = 0
comment = ""                       # line comment prefix, e.g. "#"
null_values = ["", "NA", "N/A", "null", "NaN", "-"]
decimal = "."
tz = "UTC"                         # zone applied to timestamps without an offset

[columns]                          # <source header | 0-based index> = <custom name>
"Last Px" = "close"
"ts_event" = "clock"
5 = "volume"                       # index form (needed when there is no header)

[columns.when]                     # table form for extra control
source = "Trade Date"
type = "time"                      # int | float | bool | text | time (overrides inference)
format = "%m/%d/%Y %H:%M"          # strptime-style: %Y %m %d %H %M %S %f %z, %b %B %y %p %j %s(epoch sec) %Q(epoch ms)

[options]
keep_unmapped = true               # unmapped columns remain, with normalized names
primary_time = "when"              # custom name of the column `clock/day/hour...` derive from
```

**Name normalization** for unmapped headers: trim → lowercase → replace runs of non-`[a-z0-9]` with
`_` → strip `_` at ends → prefix `c_` if empty or starts with a digit → append `_2`, `_3`... on
collision → append `_` if it is a reserved word. Headerless unmapped columns are named `c0`, `c1`, ...
A custom name must be a valid identifier and not reserved.

Type inference (CSV): int if all non-null values parse as integers; float if numbers (including
`1e5`, `1,000.5` is NOT a number); bool for `true/false` (case-insensitive); time for ISO-8601
(`2024-03-15`, `2024-03-15 09:30:00`, `2024-03-15T09:30:00.123456789Z`, with offsets) or epoch
ints when `type = "time"` is requested; otherwise text. Time values are stored as int64 ns since the
Unix epoch, UTC (naive timestamps are interpreted in `tz`).

## 4. `.scol` — memory-mappable columnar cache

Directory `<cache>/data/<key>/`, `key` = blake3(abs path, size, mtime, mapping text, ingest version)[..16 hex].

```
meta.json   { "version": 1, "source": "...", "rows": N, "primary_time": "time"|null, "tz": "UTC",
              "columns": [ {"name":"close","dtype":"f64","file":"close.f64","source":"Last Px","nulls":12}, ... ] }
<name>.f64 .f32 .i64 .i32 .u8 (bool, 0/1)  .time (i64 ns UTC)   raw little-endian, rows*width bytes, no header
<name>.off (u64[rows+1] byte offsets)  +  <name>.txt (UTF-8 bytes)          text columns
```

Floats use NaN for null. Integer columns with nulls are promoted to `f64`. Text nulls are empty strings.
Parquet columns map: INT32→i32, INT64→i64, FLOAT→f32, DOUBLE→f64, BOOLEAN→u8, TIMESTAMP(*)→time,
DATE32→time, STRING/BINARY→text, DECIMAL→f64. Nested types are rejected with a clear error. CSV ingestion is a
single streaming pass in bounded memory (chunked); parquet reads row groups, only the requested
columns. Writes go to a temp dir and are renamed atomically so a crash never leaves a half-written cache.

## 5. `.scrubnb` — notebook (text)

```
#%% scrub-notebook v1
#%% markdown
# Title
Some *markdown* text.

#%% code
load "nq_1m.parquet" as nq

#%% code
over nq ... end
```
First line is the header. Cells begin with `#%% markdown` or `#%% code`; the body is the following lines up to the
next `#%%` line. Cell ids are positional. Outputs are never stored in this file; they live in
`<file>.scrubnb.out/<cellindex>/` (result cache). Leading/trailing blank lines in a cell are trimmed.

## 6. `*.theme` and `themes.toml`

`themes.toml` holds any number of themes as top-level tables; a `*.theme` file holds one theme as a
top-level table named by the file stem (or `name = "..."`). `base` is `"dark"` or `"light"` (fills gaps).

```toml
[midnight]
base = "dark"
[midnight.ui]            # workbench colors (see docs/user/themes.md for the full key list)
background = "#0b0e14"  foreground = "#c8d3e6"  sidebar = "#0f131a"  activity_bar = "#0b0e14"
accent = "#7aa2f7"  border = "#1b2230"  tab_active = "#141a26"  tab_inactive = "#0f131a"
status_bar = "#0f131a"  panel = "#0d1119"  input = "#141a26"  selection = "#2a3b5c"
[midnight.syntax]        # tokens: keyword, number, string, comment, type, function, operator, constant, variable, error
keyword = "#c792ea"  number = "#f78c6c"  string = "#c3e88d"  comment = "#566176"
[midnight.chart]         # palette used by charts: up, down, series = [...]
up = "#26a69a"  down = "#ef5350"  series = ["#7aa2f7", "#f78c6c", "#c3e88d", "#c792ea", "#ffcb6b", "#89ddff"]
```

## 7. `*.chart` — chart types

Any `*.chart` file in the project `charts/`, the config `charts/`, or built-ins (`stdlib/charts/`) defines a type
named by the file stem. Project > config > built-in on name clash.

```
# comment
title "Candles"                                   # optional human name
takes time, open, high, low, close                # required columns (matched by name, or `using`)
optional volume                                   # columns drawn only when given (by name, or after the required ones in `using`)
option up    = theme.up                           # overridable via `with up: "#00ff88"`
option down  = theme.down
option width = 0.7
axis x is time
axis y is price from low to high                  # label, then optional range expression
draw each row
    line at time from low to high    color (close >= open then up otherwise down)
    box  at time from open to close  width width  color (close >= open then up otherwise down)
end
```
`using` fills the roles in order: first the `takes` roles, then the `optional` ones (`plot dots t using x, y, size, group`).
Without `using`, an optional role is filled by a column of the same name when the table has one.
Marks: `line`, `box`, `dot`, `area`, `bar`, `rule`, `text` with attributes `at`, `from`, `to`, `color`, `width`, `size`,
`opacity`, `label`. Expressions are Scrub expressions over columns, options and `theme.*` (renderer-evaluated
subset: arithmetic, comparisons, `and/or/not`, `then/otherwise` conditional, `min/max/abs/sqrt/log/exp`). `draw each row`
runs per row; `draw all` runs once with whole columns (for `line` series, `area`). `layout`-level keys: `legend = true`.

## 8. Run outputs (exe ↔ sidecar)

The sidecar sets `SCRUB_OUT_DIR` (a fresh dir per run) and `SCRUB_EVENTS` (an NDJSON file). When set, structured
outputs are written there instead of pretty-printed; the sidecar tails `SCRUB_EVENTS`. Without them, the runtime
prints human text to stdout (so `scrub run` works in a terminal).

```
{"kind":"table","title":"trades","file":"3.table.json","rows":123,"cols":4}
{"kind":"plot","title":"Equity","file":"4.plot/plot.json"}
{"kind":"value","name":"x","text":"3.14"}
```
`table.json`: `{"title","rows_total","columns":[{"name","dtype"}],"rows":[[...]]}` — up to 1000 rows (head), cell values are
JSON numbers/strings/bools, NaN as `null`, times as ISO-8601 strings.
`plot.json`: `{"type":"candles","title":"","options":{...},"layers":[{"type","columns":{"time":{"dtype":"time","file":"time.col"},...},"options":{...}}],"rows":N}`;
column files are raw little-endian arrays (`f64`, `i64`, `time` = i64 ns, text as JSON array in `values`).

## 9. Notebook session state

`<cache>/sessions/<id>/` holds `datasets.json` (name → cache key + mapping path), `vars/<name>.val` (encoded
`Value`s for global variables and tables), `defs.scrub` (accumulated `define`s), `symbols.json` (name → type).
Each cell is a separate compiled program that loads referenced globals at start and saves assigned ones at end.
A python worker (one per session) keeps python state; programs find it via `SCRUB_PY_ADDR=127.0.0.1:port` and
`SCRUB_PY_TOKEN`.

## 10. Python worker wire protocol

Worker: `python runtime/python/scrub_worker.py [--port P] [--token T]` prints `READY <port>` to stdout, serves TCP
on 127.0.0.1 with the token required in the first frame. Frames: `u32 LE length` + payload. Payload is a
`Value` in the binary encoding defined by `runtime/include/scrub/value.hpp` and `runtime/python/scrub_value.py`
(tag byte + data: null, bool, int64, float64, text, list, record, f64-array, i64-array, text-array, table).
Requests are records: `{op: "import"|"call"|"describe"|"ping"|"shutdown", ...}`; responses `{ok: true, value}` or
`{ok: false, error, traceback}`. Describe mode without a server: `python scrub_worker.py --describe <file.py|module>`
prints JSON `[{"name","params":[{"name","type","default"}],"returns":"float"|"list[float]"|"any"|...}]` derived
from annotations (unannotated → `"any"`). Annotations map: `int→int`, `float→float`, `bool→bool`, `str→text`,
`list[float]`/`np.ndarray`/`pd.Series→list of float`, `list[int]`, `list[str]`, `tuple[float,int]→(float,int)`,
`dict→any(record)`, `pd.DataFrame→table`, everything else → `any`. Returned numpy arrays/pandas objects/tuples are
converted by the worker to the encoding (arrays → typed arrays, DataFrame → table, tuple → list marked as tuple).

## 11. Program environment (driver -> compiled program)

The driver starts every compiled program with these environment variables (all optional unless noted):

| Variable | Meaning |
|---|---|
| `SCRUB_OUT_DIR` | fresh directory for structured outputs (tables, plots). Absent => print human text to stdout |
| `SCRUB_EVENTS` | NDJSON file the program appends output events to (see section 8) |
| `SCRUB_DATASETS` | path of `datasets.json`: `{"<alias>": {"dir": "<scol cache dir>", "path": "<source file>"}}` (required when the program loads data) |
| `SCRUB_SESSION_DIR` | notebook session dir (cells only): `vars/`, `symbols.json` |
| `SCRUB_DEBUG` | `1` enables `debug` output |
| `SCRUB_MAX_JUMPS`, `SCRUB_MAX_BRANCH_DEPTH` | limits from `[run]` |
| `SCRUB_PYTHON`, `SCRUB_PY_WORKER`, `SCRUB_PY_PATHS`, `SCRUB_PY_TABLES_AS` | python executable, worker script, extra `sys.path` (os path-separator joined), table passing mode |
| `SCRUB_PY_ADDR`, `SCRUB_PY_TOKEN` | session python worker to connect to (when set, the program does not spawn its own) |
| `SCRUB_EXE` | path of the `scrub` executable (used by `save` for parquet) |
| `SCRUB_CWD` | directory relative paths in the program resolve against (also the process cwd) |

Exit codes: 0 ok; 1 runtime error (message on stderr in the form `runtime error at row N in over T (line L): ...`); 2 usage/internal.
Program stdout is line-buffered text; stderr carries `debug` and error messages.

## 12. Compile flags (driver -> C++ compiler)

`-std=c++20 -O1|-O3 [-march=native] -I<runtime>/include -DSCRUB_DEBUG_BUILD=0|1`, link flags from `CompileOutput.link_flags`
(`-lws2_32` on Windows when python is used). Generated code uses `#line N "file.scrub"` so compiler diagnostics
(`file.scrub:LINE:COL: error: ...`) map straight back to the user's source. `<runtime>` is `$SCRUB_HOME/runtime` or the
`runtime/` directory next to the executable's resources.
