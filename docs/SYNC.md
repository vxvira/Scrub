# Device sync (design and protocol)

Scrub can pair devices so that the code you edit lives and runs on **one host machine** while any number of other
devices are thin editors and viewers of that workspace. Edits travel keystroke by keystroke and converge by
operational transformation, so two people (or a person and an AI assistant) can type in the same file at the same time.
User-facing description: [user/sync.md](user/sync.md). The AI assistant server (`scrub mcp`) is a device like any other:
[user/mcp.md](user/mcp.md).

## Model

```
 host machine                                   other devices
 ┌──────────────────────────────────────┐       ┌───────────────────────┐
 │ scrub engine (serve)                 │  TLS  │ Electron app (thin)   │
 │   DocStore  (live documents, OT)     │◄─────►│   Monaco + DocSync    │
 │   compile cache, sessions, ptys      │       ├───────────────────────┤
 │   FileWatcher                        │  TLS  │ scrub mcp --connect   │
 │   shared folders (the only data      │◄─────►│   (AI assistant)      │
 │   a device can touch)                │       └───────────────────────┘
 └──────────────────────────────────────┘
```

- **Host-authoritative.** Files, compiling, running, terminals and the text of every open document live on the host.
  A device never runs code locally for a host workspace; it sends requests and receives events.
- **The host's own editor is a participant**, not a special case: the desktop app talks to its own engine through the
  same document protocol, so an edit made on the host's screen reaches devices exactly like a device's edit does.
- **Pairing = trust.** A control device can read and write every file under the shared folders and run programs and
  terminals on the host. Treat a pairing link like an SSH key. There is no account system, relay or discovery: the host
  prints a link, the device connects to it directly (LAN, VPN, Tailscale).

## Transport and handshake

Raw TLS 1.3 over TCP (default port 47615; a random free port when that one is busy and none was requested). After the
handshake the stream is the [sidecar protocol](PROTOCOL.md) unchanged: one JSON object per line, requests, responses and
events, plus `{"t":"ping"}` / `{"t":"pong"}` keep-alives (a client pings every 15 s; a host drops a silent connection
after 60 s and a connection that has not finished the handshake after 10 s).

**Certificate.** The host creates a self-signed ECDSA P-256 certificate on first use (`<config>/sync/host-cert.pem`,
`host-key.pem`). Its SHA-256 fingerprint is part of every pairing link and is **pinned** by the device: no chain
validation, any other certificate is refused (`E_CERT`).

**Pairing link**

```
scrub://pair?h=<addr,addr>&p=<port>&fp=<64 hex>&t=<token>&n=<host name>
```

`t` is a 128-bit random token, valid 10 minutes, single use, carrying the role (`control` or `view`). `h` lists the
host's LAN addresses (percent-encoded), tried in order with a 3 s connect timeout each.

**Handshake lines**

```
device → host   {"t":"hello","v":1,"name":"Laptop","pair":"<token>"}        first contact
                {"t":"hello","v":1,"name":"Laptop","device":"<id>"}         known device
host → device   {"t":"paired","device":"<id>","secret":"<64 hex>","role":"control","host":{…}}   then "ready"
                {"t":"challenge","nonce":"<hex>"}
device → host   {"t":"auth","mac":"<hex>"}      HMAC-SHA256(secret, nonce ‖ fingerprint bytes ‖ "scrub-sync-v1")
host → device   {"t":"ready","role":"control","conn":N,"host":{name,platform,version,roots,cacheDir}}
                {"t":"denied","reason":"…"}
```

The MAC covers the certificate fingerprint, so a device only proves itself to the certificate it pinned. A device gets
`{id, secret}` (32 random bytes) at pairing and presents the MAC from then on; the host stores devices in
`<config>/sync/devices.json`. Five failed authentications from one address within a minute lock that address out for the
rest of the minute. Revoking a device (`host.revoke`) disconnects it at once and deletes its secret.

**Where secrets live.** Host: `devices.json` and the key file (user-only files). Electron device: `sync-hosts.json` in the
app's data folder, the secret sealed with Electron `safeStorage` (OS keychain / DPAPI) when available. `scrub mcp`:
`<config>/sync/mcp-hosts.json`, plain hex (a headless tool has no keychain): protect that file like an SSH key.

## What a remote connection may do

Each remote connection has its own terminals and runs, and they are stopped when it disconnects. Notebook session ids
are namespaced per device (`@<device id>:<name>`, so they survive a reconnect but devices cannot see each other's
variables). Everything else (compile cache, document store, file watcher) is shared.

| Role | Allowed |
|---|---|
| `view` | `hello`, `format`, `chart.types`, `catalog.*`, `docs.*`, `toolchain.status`, `diagnose`, `session.vars`, `data.excerpt/schema/mapDraft`, `file.watch`, `fs.readFile/readDir/stat`, `doc.open/close/cursor/snapshot` |
| `control` | all of the above, plus `run`, `run.stop`, `pty.*`, `session.reset/close`, `toolchain.install`, `fs.writeFile/mkdir/rename/copy/remove`, `doc.op/save/reload/eol` |
| neither | `config.*` (settings are per device), `host.*`, anything unknown: `E_FORBIDDEN` |

**The sandbox.** Every path in a request (`path`, `cwd`, `projectDir`, `mapPath`, `paths[]`, `from`, `to`) must lie inside
a shared folder (read and write) or the host's cache folder (read only, so charts and tables of a run can be shown).
Paths are checked lexically (`..` and mixed separators) and again after resolving symlinks. A shared folder itself cannot
be deleted or renamed from a device. `fs.remove` from a device moves into `<config>/sync/trash` instead of deleting.
Runs and terminals start in the first shared folder unless a path inside the share is given.

This sandbox protects *files*. Code that a control device runs is ordinary code on the host and is not confined: that is
what pairing a control device means.

## Live documents

The host keeps one `Doc` per open file: canonical text (LF; the file's real line ending and BOM are remembered and put
back on save), a revision counter, a history of operations (4096 kept), and the set of subscribed connections. A client
holds a Monaco model with the same text and an `OtClient` state machine.

**Operations** (ot.js style, positions are UTF-16 code units, the unit of JavaScript and Monaco): an operation covers
the whole document. Wire format, a JSON array: a positive integer retains that many units, a negative integer deletes
that many, a string inserts it. `[3,"x",-2,10]` keeps 3, inserts `x`, deletes 2, keeps 10. Where two inserts meet at the
same position the incoming client's insert goes first (the same rule on host and clients, so every replica converges).
The Rust (`crates/scrub-sync/src/ot.rs`) and TypeScript (`app/src/lib/sync/ot.ts`) implementations are checked against
each other with generated vectors (`app/test/fixtures/ot-vectors.json`) and both against a convergence fuzz test.

**Client state machine** (`client_state.rs`, `ot-client.ts`): at most one operation is in flight; everything typed
meanwhile is composed into one buffer, sent when the acknowledgement arrives. Remote operations are transformed against
both before they are applied locally. The acknowledgement can be overtaken by later events (the host assigns revisions in
the order it applies operations, the responses and events travel separately), so events wait until they are next in line.

| Method | Params | Result / effect |
|---|---|---|
| `doc.open` | `{path, since?, epoch?, opid?}` | `{path, rev, eol:"lf"\|"crlf", bom, mtime, dirty, epoch, text}` or, when `since` and `epoch` still name this very copy of the document: `{…, ops:[{rev,ops,by}], ack?}` |
| `doc.op` | `{path, rev, ops, opid}` | `{rev}`; the other subscribers get event `doc.op {path, rev, ops, by}` |
| `doc.save` | `{path}` | `{rev, mtime}`; every subscriber gets `doc.saved {path, rev, mtime, by}` |
| `doc.reload` | `{path}` | takes the disk's content as the new text (an edit by the host): `{rev, changed}` |
| `doc.eol` | `{path, eol}` | changes the line ending the file is saved with; event `doc.eol` to the others |
| `doc.close` | `{path}` | leaves the document |
| `doc.cursor` | `{path, …}` | relayed to the others as event `doc.cursor` (presence; not stored) |
| `doc.snapshot` | `{path}` | `{rev, text, open}` without joining |

Errors: `E_RESYNC` (the base revision is in the future or older than the kept history), `E_OP` (the operation does not
fit the document), `E_DOC` (this connection has not opened the document), `E_TOOBIG`.

- `dirty` means the text differs from what is on disk, including a changed line ending. An editor shows a document as
  clean exactly when it sits at the revision a `doc.saved` named with nothing in flight.
- **Disk changes.** A clean document follows the file on disk (the host applies the difference as an operation by
  connection `0`, then `doc.saved`). A document with unsaved edits gets one `doc.disk {path, mtime}` event instead; the
  user chooses "load from disk" (`doc.reload`) or keeps their text.
- **Retransmission.** Every operation has an `opid` that the host remembers (512 per document). After a reconnect a client
  re-opens with `since` (its revision), `epoch` and the `opid` of its unacknowledged operation: the host answers with the
  operations it missed, and with `ack: <rev>` when it had already applied the operation before the connection dropped, so
  nothing is applied twice.
- **Epoch.** Revisions only mean something inside one in-memory copy of a document. Every copy has an `epoch`; if the
  client's epoch differs (the host restarted, or the document was dropped and re-read), it receives the full text.
  Unsaved work that the host no longer has is not dropped silently: the editor keeps it in a new untitled file.
- A document with unsaved edits and no subscribers is kept 15 minutes; a clean one is dropped when its last subscriber
  leaves.

## Files

`fs.readFile {path, encoding?, maxBytes?, limit?}` → `{encoding:"utf8"|"base64", data}`; `fs.writeFile {path, text|base64}`;
`fs.readDir`, `fs.stat`, `fs.mkdir {path, recursive?}`, `fs.rename {from,to}` (refuses to overwrite), `fs.copy {from,to}`,
`fs.remove {path, recursive?, trash?}`. Errors carry Node's codes (`ENOENT`, `EEXIST`, `EISDIR`, `ENOTEMPTY`, …) plus
`E_PATH` (not absolute), `E_FORBIDDEN` (outside the share, read-only, or role), `E_TOOBIG`. `file.watch {paths, replace?}`
(extended: with `replace` the connection's watch list is replaced) emits `file.changed {path}` to the connections whose
folders contain the path. One watcher serves everybody (the union of all connections' folders and all open documents).

## Hosting RPCs (local connection only)

| Method | Params | Result |
|---|---|---|
| `host.start` | `{roots, bind:"lan"\|"local", port?, name?}` | the status below. Already hosting: only the shared folders change |
| `host.stop` | `{}` | status; every device is disconnected |
| `host.status` | `{}` | `{running, name, port, fingerprint, bind, addresses, roots, devices:[{id,name,role,created,lastSeen,connected}], connections, warning?}` |
| `host.newPairing` | `{role:"control"\|"view"}` | `{link, role, expiresInSec, hosts, port, fingerprint}` |
| `host.revoke` | `{device}` | `{revoked}` |

`bind:"lan"` listens on all interfaces, `"local"` on 127.0.0.1 only. The event `host.changed` fires when devices connect,
disconnect, or hosting starts/stops. `scrub host --root DIR… [--bind] [--port] [--name] [--role] [--no-pair]` runs the same
engine headless (commands on stdin: `pair [control|view]`, `devices`, `revoke <id>`, `quit`).

## The desktop app as a device

`app/src/main/remote-link.ts` (TLS client with certificate pinning and the handshake above) and `remote.ts` (saved hosts,
reconnecting backend, routing) live in the Electron main process; the renderer never sees secrets or sockets.

- **Routing.** While connected, `CH.rpc` goes to the host except for `hello, format, config.*, catalog.*, docs.*, sidecar.*,
  sync.*, host.*` (this device's own: settings, themes, the function catalog). `CH.fs` goes to the host's `fs.*`; the
  preload also offers `window.scrub.fs.local` for the few things that belong on this device (saving an exported chart or
  CSV). `file.watch` is the union of what the window watches. Run, terminal, file and document events of the local engine
  are suppressed while a host is in charge.
- **Modes.** Connecting or disconnecting swaps the world under the window (files, terminals, runs), so the window
  reloads and boots into the new mode from `window.scrub.app.sync`; workspace state (recent folders, last folder, open
  tabs) is kept per host. A dropped connection does not reload: the status bar shows "reconnecting", the backend retries
  after 1, 2, 4, 8 and then every 15 s, edits keep being typed and are merged when it is back. A host that no longer
  knows the device (revoked) ends the session for good.
- **Auto-reconnect.** The host connected last is reconnected at startup (3 s limit) until the user disconnects.
- **Pseudo-methods** (answered by the main process): `sync.status`, `sync.pair {link}`, `sync.connect {id}`,
  `sync.disconnect {forget?}`, `sync.forget {id}`, `sync.dismissNotice`. Events: `sync.state` (`{mode, state, name, role,
  roots, attempt?, message?}`), `sync.revoked`.
- **Dialogs.** Native open/save dialogs show this computer, so while connected the app browses the host's shared folders in a
  quick pick instead (`renderer/services/path-picker.ts`).
- **Notebooks** (`.scrubnb`) are synchronised when saved (autosave makes that about a second), not per keystroke: a save
  on one device is a file change that every other device follows. Text files, scripts and configs sync live.

## Limits and non-goals

- No internet relay, discovery, NAT traversal or accounts. Use a LAN, a VPN or Tailscale; the TLS pin and the MAC make the
  link safe to expose to a network you do not trust, but a host that is reachable from the open internet is a bigger target
  than a link needs it to be.
- One host per window. A window cannot mix files of two hosts.
- Undo in a synchronised editor can step back over another device's edit when that was the latest change (the undo stack
  is Monaco's own; remote edits are applied as normal edits so it never corrupts the text).
- Presence (other devices' cursors) is relayed by the protocol (`doc.cursor`) but not drawn yet.
- Text documents are limited to 16 MB in the editor (setting `pref.maxFileMb`) and 32 M UTF-16 units in the document store.

## Tests

| What | Where |
|---|---|
| OT, document store, client state machine incl. random-delay convergence, pairing, TLS pinning, lock-out | `cargo test -p scrub-sync` |
| Hosting end to end: pairing, role checks, sandbox, runs, namespacing | `cargo test -p scrub-driver --lib remote` |
| Real processes: headless host, MCP server, a second device, a compile and run on the host | `cargo test -p scrub-driver --test sync_e2e` |
| TypeScript OT against Rust vectors; Electron-side client against a real host (pairing, pinning, files, watch, reconnect, revoke) | `node --test app/test/features/sync-ot.test.mjs app/test/sync/remote.test.mjs` |
| The whole app: live editing between the editor, a second device and a thin-client window; save, disk change, dropped connection, restarted host | `SCRUB_E2E_REAL=1 npx playwright test sync` |
