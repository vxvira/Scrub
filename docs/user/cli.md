# Command line

The app uses the same engine as the `scrub` command, so anything you do in the app works from a terminal, in scripts
and in CI.

```text
scrub run <file>          compile and run a .scrub script (or every code cell of a .scrubnb notebook)
scrub build <file> -o out compile to an executable without running it
scrub check <file>        parse and type check only (fast, no C++ compiler needed)
scrub fmt <file>          print the formatted source (add --write to change the file)
scrub catalog export      write catalog.json: every function, constant and keyword
scrub catalog check       validate the function catalog
scrub data probe <file>   print the schema of a dataset
scrub data excerpt <file> the first rows, raw and mapped
scrub data draft <file>   a starter .scrubmap
scrub data ingest <file>  convert into the column cache
scrub data tocsv <dir>    cache folder to CSV
scrub toolchain status    which C++ compiler Scrub will use
scrub toolchain install   download the pinned Zig compiler into the cache
scrub version             version and environment
scrub serve               the JSON-RPC server the app talks to
scrub host --root <dir>   share folders with paired devices, without the app (see Syncing devices)
scrub mcp                 Model Context Protocol server for AI assistants (see The MCP server)
```

## Options

| Option | Commands | Meaning |
|---|---|---|
| `--debug` | `run`, `build` | turn on `debug` output and runtime checks |
| `--opt fast` or `--opt max` | `run`, `build` | `fast` compiles quickly, `max` runs fastest (`-O3 -march=native`) |
| `--cwd <dir>` | `run`, `build` | where relative paths in the program resolve |
| `--json` | `check` | machine-readable diagnostics |
| `--write` | `fmt` | rewrite the file in place |

`scrub host` and `scrub mcp` are described in [Syncing devices](sync.md) and [The MCP server](mcp.md).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | success |
| 1 | a compile error, or a runtime error in your program (the message names the row and line) |
| 2 | usage or internal problem |

## Environment

A few environment variables adjust a run: `SCRUB_HOME` (where the runtime headers are), `SCRUB_CWD`, `SCRUB_DEBUG=1`,
`SCRUB_MAX_JUMPS`, `SCRUB_MAX_BRANCH_DEPTH`, and `SCRUB_PYTHON` for the Python used for imports.
Without these, a program prints plain text to the terminal, which is what `scrub run` does.

## Using Scrub in a CI job

```text
scrub check analysis.scrub
scrub run analysis.scrub --opt max
```

`check` is fast enough to run on every commit. Both return a non-zero exit code on any error.
