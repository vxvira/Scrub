# Syncing devices

You can pair two or more devices so they work on the same files. **The code lives and runs on one machine, the
host.** Every other device is a thin editor: it shows the host's folders, opens the host's files, and runs programs,
notebooks and terminals *on the host*. What you type on one device appears on the others as you type it, and two
people can edit the same file at the same time without losing anyone's changes.

Use it to keep a fast desktop as the machine that crunches data while you edit from a laptop, or to let a colleague
or an AI assistant (see [The MCP server](mcp.md)) work in the same project as you.

## Share a workspace (on the host)

1. Open the project folder you want to share.
2. Run **Sync: Share This Workspace...** from the command palette (`Ctrl+Shift+P`), or click the sync item in the
   status bar.
3. Confirm the warning, then choose what the other device may do: *Can edit and run* (a **control** device can edit,
   save, run code and use the terminal) or *View only* (it can read files and watch edits, but change nothing).
4. Scrub shows a **pairing link**. Press Enter to copy it. It starts with `scrub://pair?` and works once, for ten
   minutes.

Run **Sync: Pair a Device...** for another link whenever you want to add a device; you pick the role again each time.
The workspace is shared on your network (all interfaces). To share on this computer only, use `scrub host --bind local`
(below).

**Sync: Manage Paired Devices...** lists the devices, shows which are connected, and revokes one. A revoked device
is disconnected at once and has to be paired again. **Sync: Stop Sharing** disconnects everyone.

Sharing is remembered: after a restart Scrub shares the same folders again, and devices that were paired before
reconnect by themselves.

## Connect (on the other device)

1. Run **Sync: Connect to Host...** and paste the pairing link.
2. The window reloads and now shows the host's folders. The status bar names the host.

From then on:

- The Explorer, Quick Open, search and every Open/Save dialog browse the **host's** shared folders.
- Running a script, a notebook cell or a terminal happens on the host. Charts and tables you create come back to your
  window.
- Your themes, settings and shortcuts stay your own. Each host also has its own list of recent folders and open tabs.
- **Sync: Disconnect from Host** returns the window to this computer's own files. **Sync: Forget a Paired Host...**
  also deletes the saved pairing. Scrub reconnects to the last host when it starts, until you disconnect.

If the connection drops, the status bar says *reconnecting* and you can keep typing. When the connection is back your
edits are merged with whatever happened on the host in the meantime. If the host was restarted and had lost your
unsaved text, your version is kept in a new untitled file instead, so nothing disappears silently.

## Editing together

Everyone edits the same text. If two people type at the same place at the same moment, both changes are kept. A few
things to know:

- A file is **unsaved** (the dot on the tab) when its text differs from the file on the host. Saving on any device
  writes the file for everybody, and the dot disappears everywhere.
- If another program changes a file on the host that has unsaved edits, Scrub asks whether to load the version from disk
  or keep the text in the editor. Files without unsaved edits simply follow the disk.
- The line ending (`LF` or `CRLF`) shown in the status bar is shared too, and changing it counts as an edit.
- **Undo** can step back over a collaborator's latest change, because undo history is local to each editor.
- Notebooks (`.scrubnb`) sync when saved, which autosave does about once a second. Scripts, text files and settings
  files sync live as you type.
- A *view* device cannot edit: its editors are read-only.

## Security

Pairing a *control* device is like giving it a shell on the host: it can read and change every file in the shared
folders and run any program there. A device cannot reach files outside the shared folders through Scrub, but
the programs it runs are normal programs. So:

- Share only on networks you trust, such as your home LAN, a VPN or Tailscale. There is no relay: a device must be
  able to reach the host's address and port directly (the default port is 47615).
- A pairing link works once and expires after ten minutes. Anyone who has it before you use it could pair, so do not
  post it.
- The connection is TLS 1.3. The link contains the host's certificate fingerprint, and the device refuses any other
  certificate, so a device cannot be tricked into talking to an impostor.
- Files that a device deletes go to the host's `sync/trash` folder (inside the config folder) and can be recovered.
- Revoke a device when it is lost; the secret it holds is useless afterwards.

Where Scrub keeps the secrets: on the host, the paired devices are in `devices.json` and the certificate key in
`host-key.pem`, both in the `sync` folder of the config folder. On a device, the app stores them in the system's secure
storage when it has one.

## Hosting without the app

A machine without a screen can host too:

```text
scrub host --root D:\research --name "Research PC" --bind lan
```

It prints a pairing link and then accepts commands on its input: `pair` (or `pair view`) prints another link,
`devices` lists devices, `revoke <id>` removes one and `quit` stops. Options: `--root` (repeat for several folders),
`--bind lan|local`, `--port`, `--name`, `--role control|view` for the first link, and `--no-pair` to print none.

## When it does not connect

| You see | Try |
|---|---|
| *Cannot reach the host* | The device cannot reach any address in the link. Check that the host is running, that both are on the same network or VPN, and that the firewall allows the port (default 47615). |
| *The host presented a different certificate than the one you paired with* | The host was reinstalled or reset, or something else is answering. Create a new pairing link on the host. |
| *the pairing code is wrong, already used or expired* | Links work once for ten minutes. Create a new one. |
| *this device is not paired (it may have been removed)* | The host revoked it. Pair again. |
| *authentication failed* | The saved secret does not match the host's. Forget the host and pair again. Five failures in a minute lock the address out for a minute. |
| *port 47615 is in use* | Another program owns the port. Scrub picks a free port and warns you; devices paired before need a new link. |

The full design and protocol are in [SYNC.md](../SYNC.md).
