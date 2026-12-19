# Sidecar protocol (app <-> `scrub serve`)

The Electron main process spawns `scrub serve` (the Rust sidecar, `target/release/scrub.exe`) and talks to it
over stdin/stdout. One JSON object per line (NDJSON), UTF-8. stderr is free-form logging.

```
request   {"id": 7, "method": "diagnose", "params": {...}}
response  {"id": 7, "result": {...}}      or      {"id": 7, "error": {"code": "E_X", "message": "..."}}
event     {"event": "run.stdout", "params": {...}}      (no id, any time)
```
Methods may be slow; the sidecar answers each request independently (concurrently). Unknown method → error code `E_METHOD`.
All paths are absolute. Line/column numbers are 1-based. Text offsets are UTF-16 code units for `col` (Monaco-compatible).

## Methods

| Method | Params | Result |
|---|---|---|
| `hello` | `{}` | `{version, platform:"win32"\|"darwin"\|"linux", configDir, cacheDir, toolchain: {kind, path, version} \| null}` |
| `config.load` | `{projectDir?}` | `{config: <merged scrub.toml as JSON>, themes: {<name>: {base, ui:{...}, syntax:{...}, chart:{...}, source: path}}, keybindings: [{key, command, when?}], snippets: {...}, files: {globalToml, themesToml, keybindings, chartsDirs:[path], themesDirs:[path]}, errors:[{file, message}]}` — the sidecar parses all TOML; the app never parses TOML |
| `config.save` | `{scope:"global"\|"project", projectDir?, patch:{...}}` | `{}` — deep-merges `patch` into the TOML file (creates it) |
| `config.paths` | `{}` | `{configDir, cacheDir, globalToml, themesToml}` |
| `diagnose` | `{text, path?, session?, cell?}` | `{diagnostics:[Diag]}` — fast: parse + type check only, no C++ |
| `format` | `{text}` | `{text}` |
| `run` | `{runId, text, path?, mode:"script"\|"cell", session?, cellId?, optimize?, debug?, cwd?}` | `{accepted:true}` then events below |
| `run.stop` | `{runId}` | `{}` |
| `session.reset` | `{session}` | `{}` (drops all notebook state) |
| `session.vars` | `{session}` | `{vars:[{name, type, summary}], datasets:[{name, path, rows, cols}]}` |
| `session.close` | `{session}` | `{}` |
| `data.excerpt` | `{path, mapPath?, mapText?, rows?:40}` | `Excerpt` (below) |
| `data.mapDraft` | `{path}` | `{text}` — a starter `.scrubmap` (TOML) with normalized names |
| `data.schema` | `{path, mapPath?}` | `{rows, columns:[{name, dtype, source}]}` |
| `catalog.export` | `{}` | `{path, functions, constants}` — writes `catalog.json` (see below) and returns its path |
| `chart.types` | `{projectDir?}` | `{types:[{name, path, takes:[string], optional:[string], builtin:boolean, title?}]}` |
| `pty.open` | `{id, shell?, cwd?, cols, rows}` | `{pid, shell}` |
| `pty.write` | `{id, data}` | `{}` (`data` is a UTF-8 string) |
| `pty.resize` | `{id, cols, rows}` | `{}` |
| `pty.close` | `{id}` | `{}` |
| `toolchain.status` | `{}` | `{kind, path, version, installed:boolean, candidates:[...]}` |
| `toolchain.install` | `{}` | `{path}` — downloads pinned zig, emits `toolchain.progress` |
| `file.watch` | `{paths:[string]}` | `{}` — emits `file.changed {path}` (debounced) |

### Diag

`{line, col, endLine, endCol, severity: "error"|"warning"|"info", code, message, hint?}`.

### Excerpt (`data.excerpt`)

```json
{
  "kind": "csv" | "parquet",
  "rowsTotal": 1234567 | null,
  "raw": {
    "header": true,
    "delimiter": ",",
    "columns": [{"index": 0, "label": "ts_event"}, ...],        // label = header text, or "" when there is no header
    "rows": [["2024-03-15 09:30:00", "4500.25", ...], ...]       // first N rows exactly as text
  },
  "mapped": {
    "columns": [{"index": 0, "source": "ts_event", "name": "clock", "dtype": "time", "mappedBy": "map"|"auto"}],
    "rows": [["2024-03-15T09:30:00.000Z", 4500.25, ...], ...]
  },
  "warnings": ["column 3 'Volume' unmapped, auto-named 'volume'", ...]
}
```
`mapped` reflects `mapText` (live, unsaved text in the editor) when given, else the file at `mapPath`, else auto.

### `run` events

```
run.stdout      {runId, text}                         # raw chunk
run.stderr      {runId, text}
run.diagnostic  {runId, diagnostics:[Diag]}           # compile errors/warnings (compile failed => run.done ok=false)
run.output      {runId, output}                       # structured output, see below
run.done        {runId, ok, exitCode, ms:{compile, run, total}, cache:{compile:"hit"|"miss"|"none", data:"hit"|"miss"|"none"}, error?}
run.progress    {runId, phase:"compiling"|"loading"|"running", message?}
```
`output`: `{kind:"table", title, file, rows, cols}` | `{kind:"plot", title, file}` | `{kind:"value", name, text}`. The
file is an absolute path of the JSON described in `docs/FORMATS.md` §8 (the renderer reads it through the preload API).

### Misc events

```
toolchain.progress  {phase:"download"|"extract"|"verify", done:int, total:int|null}
pty.data            {id, data}      # UTF-8 text chunk, lossy-decoded by the sidecar
pty.exit            {id, code}
file.changed        {path}
log                 {level, message}
```

## `catalog.json`

```json
{ "version": 1,
  "functions": [{"name","aliases","category","kind","sig","summary","formula","description","keywords","example","result","see_also","params":[{"name","type","default"}],"returns":"..."}],
  "constants": [{"name","aliases","category","type","value","unit","summary","keywords"}],
  "keywords": [{"name","summary","syntax","example"}],         // language keywords for hover/search
  "pages": [{"id","title","path","headings":[...]}]            // user docs pages (docs/user/*.md)
}
```

## Preload API (renderer ↔ main)

`window.scrub.rpc(method, params) -> Promise<result>`, `window.scrub.on(event, cb) -> unsubscribe`,
`window.scrub.fs.{readFile,writeFile,readDir,stat,mkdir,rename,remove,watch}`, `window.scrub.dialog.{open,save}`,
`window.scrub.shell.{showItemInFolder,openExternal}`, `window.scrub.app.{version,platform,paths}`, `window.scrub.window.{minimize,maximize,close,isMaximized}`.
