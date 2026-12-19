# The MCP server

`scrub mcp` lets an AI assistant use Scrub. It speaks the Model Context Protocol, so any MCP client (Claude Desktop,
Claude Code, Cursor, and others) can type-check and run Scrub code, read and edit files, search the math library and
read these docs. The assistant gets the same engine you use in the app, so it writes programs and sees the same
errors and outputs you would.

## Set it up

The server talks over standard input and output. Tell your client to start it:

```json
{
  "mcpServers": {
    "scrub": {
      "command": "scrub",
      "args": ["mcp", "--root", "C:\\Users\\you\\Projects\\analysis"]
    }
  }
}
```

For Claude Code, the same thing in one line:

```text
claude mcp add scrub -- scrub mcp --root C:\Users\you\Projects\analysis
```

Use the full path to `scrub.exe` if it is not on your `PATH` (the installer puts it in `resources\bin` next to the app).

`--root` is the folder the assistant may work in. Every path it gives is resolved inside it and it cannot read or write
anything outside. Without `--root`, the folder the client started the server in is used.

## What the assistant can do

| Tool | What it does |
|---|---|
| `scrub_check` | Type-check code or a file without running it. Fast. Returns errors with line, column and a hint. |
| `scrub_run` | Compile and run code or a `.scrub` file. Returns the output, diagnostics and any tables, values and chart files. In `cell` mode variables stay alive between calls, like a notebook. |
| `scrub_notebook_run` | Run the cells of a `.scrubnb` notebook in order (`all`, `3`, `2-5`, `1,3,4`) and report each cell. |
| `scrub_read_file`, `scrub_write_file`, `scrub_edit_file` | Read, replace or search-and-replace in a text file. |
| `scrub_list_files` | The project tree, without `.git`, `node_modules`, `target` and caches. |
| `scrub_math_search`, `scrub_math_describe` | Find a function by what it does ("rolling standard deviation", "black scholes put") and read its formula, parameters and example. |
| `scrub_docs` | List and read the pages of this guide. |
| `scrub_data_excerpt`, `scrub_data_schema` | The first rows and the columns of a CSV or Parquet file, as Scrub sees them after the `.scrubmap`. |
| `scrub_vars` | The variables of a notebook session. |
| `scrub_status` | How the server is connected, the version, and whether the C++ toolchain is ready. |

The pages of this guide are also offered as MCP *resources* (`scrub://docs/<page>`), so clients that can attach
resources can hand the language tour to the assistant up front.

## Work inside your open project (with live sync)

Without more options the server works on the files directly: if you have the same folder open in Scrub, the app picks
up what the assistant saved like any other change on disk.

To work in the app's editors instead, so that you see the assistant type, share the workspace first
([Syncing devices](sync.md)) and connect the server to it as a device:

```json
{
  "mcpServers": {
    "scrub": {
      "command": "scrub",
      "args": ["mcp", "--connect", "scrub://pair?h=192.168.1.20&p=47615&fp=...&t=...&n=Desk"]
    }
  }
}
```

The first time, give the pairing link (**Sync: Pair a Device...**). The server pairs, saves the pairing under
`sync/mcp-hosts.json` in the config folder, and prints the name it saved it under, so from then on:

```text
scrub mcp --connect "Desk"
```

In this mode:

- Code runs on the host, in the host's folders, and edits go through the same live document sync as your own typing.
  The assistant's change shows up in your editor instantly, keeps your cursor and undo history, and is merged with
  whatever you typed at the same moment. `scrub_write_file` and `scrub_edit_file` accept `save: false` to leave the
  change as an unsaved edit for you to review before you press Save.
- `scrub_read_file` returns the text *currently in the editor*, including unsaved changes.
- The pairing role decides what it may do. A *view* link lets it read, search and type-check only; use a *control*
  link to let it edit and run.
- Revoke it any time from **Sync: Manage Paired Devices...**.

Treat `mcp-hosts.json` like an SSH key: it holds the secret that lets this device reconnect.

## Options

```text
scrub mcp [--root DIR] [--connect <link | saved name>] [--device-name NAME]
```

`--device-name` is what the host shows in its device list (default *Scrub MCP*).

## Tips for good results

- Start the assistant with the `language-tour` page (`scrub_docs`). The language is small and plain English, and
  the assistant writes better programs after reading it than from memory.
- Ask it to run `scrub_check` before `scrub_run`: it takes milliseconds and the hints are precise.
- Use `cell` mode with a `session` for exploration, so it does not reload the data for every question.
- `scrub_status` says whether the C++ toolchain is ready. `scrub_check` works without it.
