//! `scrub mcp`: a Model Context Protocol server (JSON-RPC 2.0, one message per line on stdin/stdout) that lets an AI
//! assistant use Scrub: type-check and run code, edit files, search the math library, read the docs.
//!
//! Two modes, same tools:
//!  * standalone (default): the engine runs inside this process, confined to `--root` (default: the current folder).
//!    Edits go to the files; an open editor in the app picks them up like any other change on disk.
//!  * `--connect <pairing link | saved host>`: this process is a paired device of a Scrub host. Code, files and runs
//!    live on the host, and edits go through the same live document sync as the app's own editors, so the person
//!    at the host sees the assistant type (docs/SYNC.md).

use crate::fsops::{self, Sandbox};
use crate::serve::Server;
use scrub_sync::client::{Client, ConnectOpts, Credentials};
use scrub_sync::ot::{TextOp, to_u16};
use scrub_sync::pair::{PairLink, Role, hex, unhex};
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::io::{BufRead, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

pub const SUPPORTED_PROTOCOLS: &[&str] = &["2025-06-18", "2025-03-26", "2024-11-05"];

type CallErr = (String, String);
type Event = (String, Json);

// ---------------------------------------------------------------------------------------------------------------
// the engine behind the tools

/// Delivers `run.*` events to whoever started the run.
#[derive(Default)]
struct Router {
    runs: Mutex<HashMap<String, crossbeam_channel::Sender<Event>>>,
}

impl Router {
    fn dispatch(&self, ev: String, params: Json) {
        if let Some(id) = params.get("runId").and_then(|v| v.as_str()) {
            if let Some(tx) = self.runs.lock().unwrap().get(id) {
                let _ = tx.send((ev, params));
            }
        }
    }
}

struct ChanSink(Arc<Router>);
impl crate::events::Sink for ChanSink {
    fn emit(&self, event: &str, params: Json) {
        self.0.dispatch(event.to_string(), params);
    }
}

struct SavedHost {
    name: String,
    hosts: Vec<String>,
    port: u16,
    fp: String,
    device: String,
    secret: Vec<u8>,
}

fn hosts_file() -> PathBuf {
    crate::paths::config_dir().join("sync").join("mcp-hosts.json")
}

fn load_saved() -> Vec<SavedHost> {
    let Ok(text) = std::fs::read_to_string(hosts_file()) else { return vec![] };
    let Ok(v) = serde_json::from_str::<Json>(&text) else { return vec![] };
    v.as_array()
        .map(|a| {
            a.iter()
                .filter_map(|h| {
                    Some(SavedHost {
                        name: h["name"].as_str()?.to_string(),
                        hosts: h["hosts"].as_array()?.iter().filter_map(|x| x.as_str().map(String::from)).collect(),
                        port: h["port"].as_u64()? as u16,
                        fp: h["fp"].as_str()?.to_string(),
                        device: h["device"].as_str()?.to_string(),
                        secret: unhex(h["secret"].as_str()?)?,
                    })
                })
                .collect()
        })
        .unwrap_or_default()
}

fn store_saved(all: &[SavedHost]) {
    let arr: Vec<Json> = all.iter().map(|h| json!({"name": h.name, "hosts": h.hosts, "port": h.port, "fp": h.fp, "device": h.device, "secret": hex(&h.secret)})).collect();
    let f = hosts_file();
    if let Some(d) = f.parent() {
        let _ = std::fs::create_dir_all(d);
    }
    let _ = std::fs::write(f, serde_json::to_vec_pretty(&arr).unwrap_or_default());
}

enum Backend {
    Local { server: Arc<Server>, sandbox: Sandbox, trash: PathBuf },
    Remote { client: Mutex<Option<Arc<Client>>>, saved: SavedHost, name: String },
}

pub struct Engine {
    backend: Backend,
    router: Arc<Router>,
    root: String,
    pub label: String,
    pub role: Role,
    next_run: AtomicU64,
}

fn norm_root(p: &Path) -> String {
    crate::util::path_str(&crate::util::absolute(p))
}

impl Engine {
    pub fn local(root: &Path) -> Result<Engine, String> {
        if !root.is_dir() {
            return Err(format!("--root {} is not a folder", root.display()));
        }
        let router = Arc::new(Router::default());
        let server = Server::new(Arc::new(ChanSink(router.clone())));
        let cache = crate::env::Env::new(None, None, None).cache_dir;
        let root_abs = crate::util::absolute(root);
        Ok(Engine {
            backend: Backend::Local { server, sandbox: Sandbox::new(vec![root_abs.clone()], vec![cache]), trash: crate::paths::config_dir().join("sync").join("trash") },
            router,
            root: norm_root(&root_abs),
            label: format!("standalone, working in {}", root_abs.display()),
            role: Role::Control,
            next_run: AtomicU64::new(1),
        })
    }

    pub fn remote(target: &str, device_name: &str) -> Result<Engine, String> {
        let mut saved = load_saved();
        let host = if target.starts_with("scrub://") {
            let l = PairLink::parse(target)?;
            let opts = ConnectOpts { hosts: l.hosts.clone(), port: l.port, fp: l.fp.clone(), name: device_name.into(), creds: None, pair_token: Some(l.token.clone()) };
            let (client, w) = Client::connect(&opts)?;
            let creds = w.paired.clone().ok_or("the host did not return credentials")?;
            let name = if l.name.is_empty() { w.host["name"].as_str().unwrap_or("host").to_string() } else { l.name.clone() };
            saved.retain(|h| !h.name.eq_ignore_ascii_case(&name));
            let h = SavedHost { name, hosts: l.hosts, port: l.port, fp: l.fp, device: creds.device, secret: creds.secret };
            saved.push(SavedHost { name: h.name.clone(), hosts: h.hosts.clone(), port: h.port, fp: h.fp.clone(), device: h.device.clone(), secret: h.secret.clone() });
            store_saved(&saved);
            eprintln!("scrub mcp: paired with '{}' and saved it; next time use --connect \"{}\"", h.name, h.name);
            return Engine::finish_remote(h, client, w);
        } else {
            let i = saved.iter().position(|h| h.name.eq_ignore_ascii_case(target)).ok_or_else(|| {
                format!("no saved host called '{target}' (saved: {}); pass a pairing link (scrub://pair?...) to pair a new one", saved.iter().map(|h| h.name.as_str()).collect::<Vec<_>>().join(", "))
            })?;
            saved.remove(i)
        };
        let opts = ConnectOpts { hosts: host.hosts.clone(), port: host.port, fp: host.fp.clone(), name: device_name.into(), creds: Some(Credentials { device: host.device.clone(), secret: host.secret.clone() }), pair_token: None };
        let (client, w) = Client::connect(&opts)?;
        Engine::finish_remote(host, client, w)
    }

    fn finish_remote(saved: SavedHost, client: Client, w: scrub_sync::client::Welcome) -> Result<Engine, String> {
        let router = Arc::new(Router::default());
        let client = Arc::new(client);
        spawn_router(&client, &router);
        let root = w.host["roots"][0].as_str().unwrap_or("").to_string();
        let name = w.host["name"].as_str().unwrap_or(&saved.name).to_string();
        Ok(Engine {
            label: format!("connected to {name} as {} (files live on the host: {})", w.role.as_str(), root),
            backend: Backend::Remote { client: Mutex::new(Some(client)), saved, name },
            router,
            root,
            role: w.role,
            next_run: AtomicU64::new(1),
        })
    }

    fn client(&self) -> Result<Arc<Client>, CallErr> {
        let Backend::Remote { client, saved, name } = &self.backend else { unreachable!() };
        let mut slot = client.lock().unwrap();
        if let Some(c) = slot.as_ref() {
            if !c.is_closed() {
                return Ok(c.clone());
            }
        }
        let opts = ConnectOpts { hosts: saved.hosts.clone(), port: saved.port, fp: saved.fp.clone(), name: "Scrub MCP".into(), creds: Some(Credentials { device: saved.device.clone(), secret: saved.secret.clone() }), pair_token: None };
        let (c, _) = Client::connect(&opts).map_err(|e| ("E_DISCONNECTED".to_string(), format!("lost the connection to {name} and could not reconnect: {e}")))?;
        let c = Arc::new(c);
        spawn_router(&c, &self.router);
        *slot = Some(c.clone());
        Ok(c)
    }

    pub fn call(&self, method: &str, params: Json, timeout: Duration) -> Result<Json, CallErr> {
        match &self.backend {
            Backend::Local { server, sandbox, trash } => {
                if method.starts_with("fs.") {
                    return fsops::handle(method, &params, sandbox, trash).map_err(|e| (e.code.to_string(), e.message));
                }
                let write = matches!(method, "run" | "pty.open" | "doc.op" | "doc.save" | "doc.reload");
                fsops::check_params(sandbox, &params, write).map_err(|e| (e.code.to_string(), e.message))?;
                server.call_local(method, &params)
            }
            Backend::Remote { .. } => self.client()?.request(method, params, timeout).map_err(|e| (e.code, e.message)),
        }
    }

    fn quick(&self, method: &str, params: Json) -> Result<Json, String> {
        self.call(method, params, Duration::from_secs(60)).map_err(|(c, m)| format!("{m} [{c}]"))
    }

    /// `path` as the engine sees it: absolute, relative names resolved against the working root.
    pub fn resolve(&self, p: &str) -> String {
        let pb = Path::new(p);
        if pb.is_absolute() || (p.len() > 2 && p.as_bytes()[1] == b':') || p.starts_with('/') || p.starts_with('\\') {
            return p.to_string();
        }
        let sep = if self.root.contains('\\') { '\\' } else { '/' };
        format!("{}{}{}", self.root.trim_end_matches(['/', '\\']), sep, p.replace(['/', '\\'], &sep.to_string()))
    }

    /// Runs code and waits for the result.
    fn run(&self, mut params: Json, timeout: Duration) -> Result<RunResult, String> {
        let run_id = format!("mcp-{}-{}", std::process::id(), self.next_run.fetch_add(1, Ordering::SeqCst));
        params["runId"] = json!(run_id);
        let (tx, rx) = crossbeam_channel::unbounded();
        self.router.runs.lock().unwrap().insert(run_id.clone(), tx);
        let done = (|| -> Result<RunResult, String> {
            self.quick("run", params)?;
            let mut r = RunResult::default();
            let t0 = Instant::now();
            let mut stopped = false;
            loop {
                let left = if stopped { Duration::from_secs(15) } else { timeout.saturating_sub(t0.elapsed()) };
                match rx.recv_timeout(left.max(Duration::from_millis(1))) {
                    Ok((ev, p)) => match ev.as_str() {
                        "run.stdout" => r.stdout.push_str(p["text"].as_str().unwrap_or("")),
                        "run.stderr" => r.stderr.push_str(p["text"].as_str().unwrap_or("")),
                        "run.diagnostic" => r.diagnostics.extend(p["diagnostics"].as_array().cloned().unwrap_or_default()),
                        "run.output" => r.outputs.push(p["output"].clone()),
                        "run.done" => {
                            r.done = Some(p);
                            r.timed_out = stopped;
                            return Ok(r);
                        }
                        _ => {}
                    },
                    Err(_) if !stopped => {
                        // out of time: ask the run to stop, then wait a little for its last events
                        stopped = true;
                        let _ = self.call("run.stop", json!({"runId": run_id}), Duration::from_secs(10));
                    }
                    Err(_) => {
                        r.timed_out = true;
                        return Ok(r);
                    }
                }
            }
        })();
        self.router.runs.lock().unwrap().remove(&run_id);
        done
    }
}

fn spawn_router(client: &Arc<Client>, router: &Arc<Router>) {
    let (rx, router) = (client.events.clone(), router.clone());
    let _ = std::thread::Builder::new().name("mcp-events".into()).spawn(move || {
        for (ev, p) in rx.iter() {
            router.dispatch(ev, p);
        }
    });
}

#[derive(Default)]
struct RunResult {
    stdout: String,
    stderr: String,
    diagnostics: Vec<Json>,
    outputs: Vec<Json>,
    done: Option<Json>,
    timed_out: bool,
}

// ---------------------------------------------------------------------------------------------------------------
// formatting

const MAX_TEXT: usize = 60_000;

fn clip(s: &str, max: usize) -> String {
    if s.len() <= max {
        return s.to_string();
    }
    let mut cut = max;
    while !s.is_char_boundary(cut) {
        cut -= 1;
    }
    format!("{}\n... [{} more characters not shown]", &s[..cut], s.len() - cut)
}

fn fmt_diag(file: &str, d: &Json) -> String {
    let mut s = format!("{}:{}:{}: {}[{}]: {}", file, d["line"], d["col"], d["severity"].as_str().unwrap_or("error"), d["code"].as_str().unwrap_or(""), d["message"].as_str().unwrap_or(""));
    if let Some(h) = d["hint"].as_str() {
        s.push_str(&format!("\n  hint: {h}"));
    }
    s
}

fn cell_text(v: &Json) -> String {
    match v {
        Json::Null => "NaN".into(),
        Json::String(s) => s.clone(),
        other => other.to_string(),
    }
}

fn fmt_table(columns: &[String], rows: &[Json], max_rows: usize) -> String {
    let mut out = columns.join("\t");
    for r in rows.iter().take(max_rows) {
        out.push('\n');
        out.push_str(&r.as_array().map(|c| c.iter().map(cell_text).collect::<Vec<_>>().join("\t")).unwrap_or_default());
    }
    if rows.len() > max_rows {
        out.push_str(&format!("\n... {} more rows in the file", rows.len() - max_rows));
    }
    out
}

impl Engine {
    fn fmt_run(&self, r: &RunResult, label: &str) -> String {
        let mut out = String::new();
        match &r.done {
            Some(d) => {
                let ok = d["ok"].as_bool().unwrap_or(false);
                out.push_str(&format!(
                    "{label}: {} (exit code {}; compile {} ms, run {} ms; compile cache {}, data cache {})\n",
                    if ok { "ok" } else { "FAILED" },
                    d["exitCode"],
                    d["ms"]["compile"],
                    d["ms"]["run"],
                    d["cache"]["compile"].as_str().unwrap_or("none"),
                    d["cache"]["data"].as_str().unwrap_or("none"),
                ));
                if let Some(e) = d["error"].as_str() {
                    out.push_str(&format!("error: {e}\n"));
                }
            }
            None => out.push_str(&format!("{label}: no result (the run was stopped after the time limit)\n")),
        }
        if r.timed_out {
            out.push_str("The run hit the time limit and was stopped.\n");
        }
        if !r.diagnostics.is_empty() {
            out.push_str("\ndiagnostics:\n");
            for d in &r.diagnostics {
                out.push_str(&fmt_diag(label, d));
                out.push('\n');
            }
        }
        if !r.stdout.is_empty() {
            out.push_str(&format!("\nstdout:\n{}\n", clip(r.stdout.trim_end(), MAX_TEXT)));
        }
        if !r.stderr.is_empty() {
            out.push_str(&format!("\nstderr:\n{}\n", clip(r.stderr.trim_end(), MAX_TEXT / 2)));
        }
        for o in &r.outputs {
            match o["kind"].as_str() {
                Some("value") => out.push_str(&format!("\nvalue {} = {}\n", o["name"].as_str().unwrap_or(""), o["text"].as_str().unwrap_or(""))),
                Some("plot") => out.push_str(&format!("\nplot \"{}\" (chart data: {})\n", o["title"].as_str().unwrap_or(""), o["file"].as_str().unwrap_or(""))),
                Some("table") => {
                    out.push_str(&format!("\ntable \"{}\": {} rows x {} columns\n", o["title"].as_str().unwrap_or(""), o["rows"], o["cols"]));
                    if let Some(f) = o["file"].as_str() {
                        if let Ok(t) = self.read_table_preview(f) {
                            out.push_str(&t);
                            out.push('\n');
                        }
                    }
                }
                _ => {}
            }
        }
        out.trim_end().to_string()
    }

    fn read_table_preview(&self, file: &str) -> Result<String, String> {
        let r = self.quick("fs.readFile", json!({"path": file, "encoding": "utf8", "maxBytes": 8 * 1024 * 1024}))?;
        let v: Json = serde_json::from_str(r["data"].as_str().unwrap_or("")).map_err(|e| e.to_string())?;
        let cols: Vec<String> = v["columns"].as_array().map(|a| a.iter().map(|c| c["name"].as_str().unwrap_or("").to_string()).collect()).unwrap_or_default();
        let rows = v["rows"].as_array().cloned().unwrap_or_default();
        Ok(fmt_table(&cols, &rows, 20))
    }
}

// ---------------------------------------------------------------------------------------------------------------
// tools

type ToolResult = Result<String, String>;

fn a_str(a: &Json, k: &str) -> Option<String> {
    a.get(k).and_then(|v| v.as_str()).map(String::from)
}

fn need_str(a: &Json, k: &str) -> Result<String, String> {
    a_str(a, k).ok_or_else(|| format!("missing required argument '{k}'"))
}

fn a_u64(a: &Json, k: &str) -> Option<u64> {
    a.get(k).and_then(|v| v.as_u64().or_else(|| v.as_f64().map(|f| f as u64)))
}

fn a_bool(a: &Json, k: &str, default: bool) -> bool {
    a.get(k).and_then(|v| v.as_bool()).unwrap_or(default)
}

fn require_control(e: &Engine, what: &str) -> Result<(), String> {
    if e.role == Role::Control {
        Ok(())
    } else {
        Err(format!("{what} needs a device paired with the 'control' role; this one is view-only"))
    }
}

fn tool_defs() -> Json {
    let s = |d: &str| json!({"type": "string", "description": d});
    let tool = |name: &str, desc: &str, props: Json, req: &[&str]| json!({"name": name, "description": desc, "inputSchema": {"type": "object", "properties": props, "required": req}});
    json!([
        tool("scrub_run", "Compile and run Scrub code (a plain-English data language that compiles to C++) and return stdout, stderr, diagnostics and structured outputs (tables, values, chart files). Give `code` or the `path` of a .scrub file. mode 'script' (default) runs a whole program; mode 'cell' runs a notebook cell inside a persistent `session`, so variables survive between calls.",
            json!({"code": s("Scrub source text"), "path": s("a .scrub file instead of `code` (relative to the working folder)"), "mode": json!({"type": "string", "enum": ["script", "cell"]}), "session": s("notebook session id for mode 'cell' (default 'mcp')"), "timeout_seconds": json!({"type": "number", "description": "stop the run after this long (default 120, max 900)"}), "cwd": s("working folder of the program (relative paths in the code resolve here)")}), &[]),
        tool("scrub_check", "Type-check Scrub code without running it. Returns the diagnostics (errors and warnings with line:column and hints), or 'no problems'. Fast: use it before scrub_run.",
            json!({"code": s("Scrub source text"), "path": s("a .scrub file instead of `code`"), "session": s("check as a notebook cell that can see the variables of this session")}), &[]),
        tool("scrub_notebook_run", "Run the code cells of a .scrubnb notebook in order in one session and return each cell's output. Stops at the first failing cell unless stop_on_error is false.",
            json!({"path": s("the .scrubnb file"), "cells": json!({"type": "string", "description": "which code cells, 1-based: 'all' (default), '3', '2-5' or '1,3,4'"}), "reset": json!({"type": "boolean", "description": "start from a fresh session (default true)"}), "stop_on_error": json!({"type": "boolean"}), "timeout_seconds": json!({"type": "number"})}), &["path"]),
        tool("scrub_read_file", "Read a text file. If the file is open in an editor (on the host, when connected) you get its current, possibly unsaved, text.",
            json!({"path": s("file path, relative to the working folder or absolute"), "start_line": json!({"type": "integer"}), "end_line": json!({"type": "integer"})}), &["path"]),
        tool("scrub_write_file", "Create a file or replace its whole content. Existing files are changed through live document sync, so an open editor updates instantly and keeps the cursor and undo history of its user.",
            json!({"path": s("file path"), "content": s("the new full content"), "save": json!({"type": "boolean", "description": "save to disk (default true). With false the change stays an unsaved edit in the editor that has the file open"})}), &["path", "content"]),
        tool("scrub_edit_file", "Replace exact text in a file (like a search/replace). `old_text` must occur exactly once unless replace_all is true. Goes through live document sync like scrub_write_file.",
            json!({"path": s("file path"), "old_text": s("exact text to find (include enough context to be unique)"), "new_text": s("replacement text"), "replace_all": json!({"type": "boolean"}), "save": json!({"type": "boolean"})}), &["path", "old_text", "new_text"]),
        tool("scrub_list_files", "List files and folders under a folder (default: the working folder), without .git, node_modules, target and caches.",
            json!({"path": s("folder"), "depth": json!({"type": "integer", "description": "how many levels (default 2, max 6)"})}), &[]),
        tool("scrub_math_search", "Search the built-in math/statistics/finance/signal library (3000+ functions, constants, language keywords) by plain words, e.g. 'rolling standard deviation', 'black scholes put', 'autocorrelation'. Returns names with signatures; use scrub_math_describe for details.",
            json!({"query": s("what you are looking for"), "limit": json!({"type": "integer", "description": "default 10, max 50"}), "kind": json!({"type": "string", "enum": ["function", "constant", "keyword"]})}), &["query"]),
        tool("scrub_math_describe", "Full documentation of one function, constant or keyword: signature, formula, description, parameters, a runnable example and its result, related names.",
            json!({"name": s("exact name or alias, e.g. 'stdev'")}), &["name"]),
        tool("scrub_docs", "Read the Scrub user documentation. Without `page` lists the pages; with a page id (e.g. 'language-tour', 'over-jmp-branch', 'tables', 'data') returns it. Start with 'language-tour'.",
            json!({"page": s("page id")}), &[]),
        tool("scrub_data_excerpt", "Show the first rows of a CSV or Parquet file, raw and as Scrub will see it (column names after the .scrubmap mapping, types).",
            json!({"path": s("data file"), "rows": json!({"type": "integer", "description": "default 15"})}), &["path"]),
        tool("scrub_data_schema", "Row count and column names/types of a CSV or Parquet file.",
            json!({"path": s("data file")}), &["path"]),
        tool("scrub_vars", "List the variables of a notebook session with their types and values.",
            json!({"session": s("session id (default 'mcp')")}), &[]),
        tool("scrub_status", "Show how this server is connected (standalone or to a host), the engine version, platform and whether the C++ toolchain is ready.", json!({}), &[]),
    ])
}

fn call_tool(e: &Engine, name: &str, a: &Json) -> ToolResult {
    match name {
        "scrub_run" => {
            require_control(e, "running code")?;
            let (text, path) = match (a_str(a, "code"), a_str(a, "path")) {
                (Some(c), p) => (c, p.map(|p| e.resolve(&p))),
                (None, Some(p)) => {
                    let p = e.resolve(&p);
                    (read_text(e, &p)?, Some(p))
                }
                _ => return Err("give either `code` or `path`".into()),
            };
            let mode = a_str(a, "mode").unwrap_or_else(|| "script".into());
            let mut p = json!({"text": text, "mode": mode});
            if let Some(path) = &path {
                p["path"] = json!(path);
            }
            if mode == "cell" {
                p["session"] = json!(a_str(a, "session").unwrap_or_else(|| "mcp".into()));
            }
            if let Some(c) = a_str(a, "cwd") {
                p["cwd"] = json!(e.resolve(&c));
            }
            let secs = a.get("timeout_seconds").and_then(|v| v.as_f64()).unwrap_or(120.0).clamp(1.0, 900.0);
            p["timeout"] = json!(secs);
            let r = e.run(p, Duration::from_secs_f64(secs + 5.0))?;
            Ok(e.fmt_run(&r, path.as_deref().map(|p| p.rsplit(['/', '\\']).next().unwrap_or(p)).unwrap_or("program.scrub")))
        }
        "scrub_check" => {
            let (text, path) = match (a_str(a, "code"), a_str(a, "path")) {
                (Some(c), p) => (c, p.map(|p| e.resolve(&p))),
                (None, Some(p)) => {
                    let p = e.resolve(&p);
                    (read_text(e, &p)?, Some(p))
                }
                _ => return Err("give either `code` or `path`".into()),
            };
            let mut p = json!({"text": text});
            if let Some(path) = &path {
                p["path"] = json!(path);
            }
            if let Some(s) = a_str(a, "session") {
                p["session"] = json!(s);
            }
            let r = e.quick("diagnose", p)?;
            let name = path.as_deref().map(|p| p.rsplit(['/', '\\']).next().unwrap_or(p)).unwrap_or("program.scrub").to_string();
            let d = r["diagnostics"].as_array().cloned().unwrap_or_default();
            if d.is_empty() {
                Ok("no problems".into())
            } else {
                let errors = d.iter().filter(|x| x["severity"] == "error").count();
                Ok(format!("{} diagnostics ({errors} errors):\n{}", d.len(), d.iter().map(|x| fmt_diag(&name, x)).collect::<Vec<_>>().join("\n")))
            }
        }
        "scrub_notebook_run" => {
            require_control(e, "running a notebook")?;
            let path = e.resolve(&need_str(a, "path")?);
            let cells = crate::notebook::parse(&read_text(e, &path)?)?;
            let code_idx: Vec<usize> = cells.iter().enumerate().filter(|(_, c)| c.code).map(|(i, _)| i).collect();
            let pick = parse_cell_spec(a_str(a, "cells").as_deref().unwrap_or("all"), code_idx.len())?;
            let session = format!("mcp:{path}");
            if a_bool(a, "reset", true) {
                let _ = e.quick("session.reset", json!({"session": session}));
            }
            let stop = a_bool(a, "stop_on_error", true);
            let secs = a.get("timeout_seconds").and_then(|v| v.as_f64()).unwrap_or(120.0).clamp(1.0, 900.0);
            let mut out = vec![];
            for n in pick {
                let cell = &cells[code_idx[n - 1]];
                let p = json!({"text": cell.text, "mode": "cell", "session": session, "cellId": format!("cell-{n}"), "path": path, "timeout": secs});
                let r = e.run(p, Duration::from_secs_f64(secs + 5.0))?;
                let ok = r.done.as_ref().and_then(|d| d["ok"].as_bool()).unwrap_or(false);
                out.push(format!("--- code cell {n} ---\n{}", e.fmt_run(&r, &format!("cell {n}"))));
                if !ok && stop {
                    out.push(format!("stopped: cell {n} failed"));
                    break;
                }
            }
            Ok(out.join("\n\n"))
        }
        "scrub_read_file" => {
            let path = e.resolve(&need_str(a, "path")?);
            let text = read_text(e, &path)?;
            let lines: Vec<&str> = text.lines().collect();
            let (s, t) = (a_u64(a, "start_line").unwrap_or(1).max(1) as usize, a_u64(a, "end_line").map(|n| n as usize).unwrap_or(lines.len()));
            if a.get("start_line").is_some() || a.get("end_line").is_some() {
                let sel = lines.get(s - 1..t.min(lines.len()).max(s - 1)).unwrap_or(&[]);
                return Ok(clip(&format!("{path} lines {s}-{} of {}\n{}", s - 1 + sel.len(), lines.len(), sel.join("\n")), MAX_TEXT));
            }
            Ok(clip(&text, MAX_TEXT))
        }
        "scrub_write_file" => {
            require_control(e, "writing files")?;
            let path = e.resolve(&need_str(a, "path")?);
            let content = need_str(a, "content")?;
            let save = a_bool(a, "save", true);
            let exists = e.call("fs.stat", json!({"path": path}), Duration::from_secs(30)).is_ok();
            if !exists {
                if let Some(parent) = Path::new(&path).parent().map(|p| p.to_string_lossy().into_owned()).filter(|p| !p.is_empty()) {
                    e.quick("fs.mkdir", json!({"path": parent, "recursive": true}))?;
                }
                e.quick("fs.writeFile", json!({"path": path, "text": content}))?;
                return Ok(format!("created {path} ({} bytes)", content.len()));
            }
            let n = content.len();
            let info = edit_text(e, &path, save, &mut |_old| Ok(content.clone()))?;
            Ok(format!("{} {path} ({n} bytes){}", if info.changed { "replaced the content of" } else { "no change to" }, if info.changed && !save { ", left as an unsaved edit" } else { "" }))
        }
        "scrub_edit_file" => {
            require_control(e, "editing files")?;
            let path = e.resolve(&need_str(a, "path")?);
            let (old, new) = (need_str(a, "old_text")?, need_str(a, "new_text")?);
            if old.is_empty() {
                return Err("old_text must not be empty".into());
            }
            let all = a_bool(a, "replace_all", false);
            let save = a_bool(a, "save", true);
            let mut count = 0;
            let info = edit_text(e, &path, save, &mut |text| {
                // documents are LF inside the engine; accept CRLF in what was typed
                let (old, new) = (old.replace("\r\n", "\n"), new.replace("\r\n", "\n"));
                count = text.matches(old.as_str()).count();
                match (count, all) {
                    (0, _) => Err(format!("old_text was not found in {path}")),
                    (1, _) => Ok(text.replacen(old.as_str(), &new, 1)),
                    (n, false) => Err(format!("old_text occurs {n} times in {path}; add context to make it unique or set replace_all")),
                    (_, true) => Ok(text.replace(old.as_str(), &new)),
                }
            })?;
            Ok(format!("edited {path}: {count} replacement{}{}", if count == 1 { "" } else { "s" }, if info.changed && !save { ", left as an unsaved edit" } else { "" }))
        }
        "scrub_list_files" => {
            let dir = match a_str(a, "path").filter(|p| !p.is_empty() && p != ".") {
                Some(p) => e.resolve(&p),
                None => e.root.clone(),
            };
            let dir = if dir.len() > 3 { dir.trim_end_matches(['/', '\\']).to_string() } else { dir };
            let depth = a_u64(a, "depth").unwrap_or(2).clamp(1, 6) as usize;
            let mut lines = vec![];
            walk(e, &dir, 0, depth, &mut lines)?;
            Ok(if lines.is_empty() { "(empty)".into() } else { format!("{dir}\n{}", lines.join("\n")) })
        }
        "scrub_math_search" => {
            let mut p = json!({"query": need_str(a, "query")?, "limit": a_u64(a, "limit").unwrap_or(10)});
            if let Some(k) = a_str(a, "kind") {
                p["kind"] = json!(k);
            }
            let r = e.quick("catalog.search", p)?;
            let res = r["results"].as_array().cloned().unwrap_or_default();
            if res.is_empty() {
                return Ok("no matches; try other words (synonyms, the common name of the quantity)".into());
            }
            Ok(res
                .iter()
                .map(|x| {
                    let sig = x["sig"].as_str().or_else(|| x["syntax"].as_str()).or_else(|| x["type"].as_str()).unwrap_or("");
                    format!("{} {} [{}] {}\n    {}", x["name"].as_str().unwrap_or(""), sig, x["kind"].as_str().unwrap_or(""), x["category"].as_str().unwrap_or(""), x["summary"].as_str().unwrap_or(""))
                })
                .collect::<Vec<_>>()
                .join("\n"))
        }
        "scrub_math_describe" => {
            let r = e.quick("catalog.describe", json!({"name": need_str(a, "name")?}))?;
            let g = |k: &str| r[k].as_str().filter(|s| !s.is_empty()).map(String::from);
            let mut out = format!("{} ({})", r["name"].as_str().unwrap_or(""), r["kind"].as_str().unwrap_or(""));
            if let Some(al) = r["aliases"].as_array().filter(|a| !a.is_empty()) {
                out.push_str(&format!("   aliases: {}", al.iter().filter_map(|x| x.as_str()).collect::<Vec<_>>().join(", ")));
            }
            for (label, key) in [("signature", "sig"), ("syntax", "syntax"), ("type", "type"), ("value", "value"), ("unit", "unit"), ("returns", "returns"), ("category", "category"), ("summary", "summary"), ("formula (LaTeX)", "formula"), ("description", "description"), ("example", "example"), ("result", "result")] {
                if let Some(v) = g(key) {
                    out.push_str(&format!("\n{label}: {v}"));
                }
            }
            if let Some(ps) = r["params"].as_array().filter(|p| !p.is_empty()) {
                out.push_str("\nparameters:");
                for p in ps {
                    out.push_str(&format!("\n  {}: {}{}", p["name"].as_str().unwrap_or(""), p["type"].as_str().unwrap_or(""), p["default"].as_str().map(|d| format!(" = {d}")).unwrap_or_default()));
                }
            }
            if let Some(sa) = r["see_also"].as_array().filter(|p| !p.is_empty()) {
                out.push_str(&format!("\nsee also: {}", sa.iter().filter_map(|x| x.as_str()).collect::<Vec<_>>().join(", ")));
            }
            Ok(out)
        }
        "scrub_docs" => match a_str(a, "page") {
            Some(id) => Ok(clip(e.quick("docs.page", json!({"id": id}))?["text"].as_str().unwrap_or(""), MAX_TEXT)),
            None => {
                let r = e.quick("docs.pages", json!({}))?;
                Ok(r["pages"].as_array().cloned().unwrap_or_default().iter().map(|p| format!("{}: {}", p["id"].as_str().unwrap_or("").trim_start_matches("page:"), p["title"].as_str().unwrap_or(""))).collect::<Vec<_>>().join("\n"))
            }
        },
        "scrub_data_excerpt" => {
            let rows = a_u64(a, "rows").unwrap_or(15).clamp(1, 200);
            let r = e.quick("data.excerpt", json!({"path": e.resolve(&need_str(a, "path")?), "rows": rows}))?;
            let mut out = format!("{} file, {} rows total\n", r["kind"].as_str().unwrap_or("?"), if r["rowsTotal"].is_null() { "unknown number of".to_string() } else { r["rowsTotal"].to_string() });
            if let Some(m) = r["mapped"].as_object() {
                let cols: Vec<String> = m["columns"].as_array().map(|c| c.iter().map(|c| format!("{} ({})", c["name"].as_str().unwrap_or(""), c["dtype"].as_str().unwrap_or(""))).collect()).unwrap_or_default();
                out.push_str("as Scrub sees it:\n");
                out.push_str(&fmt_table(&cols, m["rows"].as_array().map(|v| v.as_slice()).unwrap_or(&[]), rows as usize));
            }
            if let Some(w) = r["warnings"].as_array().filter(|w| !w.is_empty()) {
                out.push_str(&format!("\nwarnings:\n{}", w.iter().filter_map(|x| x.as_str()).collect::<Vec<_>>().join("\n")));
            }
            Ok(out)
        }
        "scrub_data_schema" => {
            let r = e.quick("data.schema", json!({"path": e.resolve(&need_str(a, "path")?)}))?;
            let mut out = format!("{} rows\n", r["rows"]);
            for c in r["columns"].as_array().cloned().unwrap_or_default() {
                out.push_str(&format!("{}: {}  (from '{}')\n", c["name"].as_str().unwrap_or(""), c["dtype"].as_str().unwrap_or(""), c["source"].as_str().unwrap_or("")));
            }
            Ok(out.trim_end().to_string())
        }
        "scrub_vars" => {
            let r = e.quick("session.vars", json!({"session": a_str(a, "session").unwrap_or_else(|| "mcp".into())}))?;
            Ok(serde_json::to_string_pretty(&r).unwrap_or_default())
        }
        "scrub_status" => {
            let h = e.quick("hello", json!({}))?;
            Ok(format!(
                "mode: {}\nrole: {}\nengine: scrub {} on {}\nC++ toolchain: {}\ndata support (CSV/Parquet): {}\nworking folder: {}",
                e.label,
                e.role.as_str(),
                h["version"].as_str().unwrap_or("?"),
                h["platform"].as_str().unwrap_or("?"),
                if h["toolchain"].is_null() { "not installed yet (installed automatically on the first run)".to_string() } else { format!("{} {}", h["toolchain"]["kind"].as_str().unwrap_or(""), h["toolchain"]["version"].as_str().unwrap_or("")) },
                h["dataSupport"],
                e.root
            ))
        }
        other => Err(format!("unknown tool '{other}'")),
    }
}

fn parse_cell_spec(spec: &str, n: usize) -> Result<Vec<usize>, String> {
    if n == 0 {
        return Err("the notebook has no code cells".into());
    }
    let spec = spec.trim();
    if spec.is_empty() || spec == "all" {
        return Ok((1..=n).collect());
    }
    let mut out = vec![];
    for part in spec.split(',') {
        let part = part.trim();
        let (a, b) = match part.split_once('-') {
            Some((a, b)) => (a.trim().parse::<usize>(), b.trim().parse::<usize>()),
            None => (part.parse::<usize>(), part.parse::<usize>()),
        };
        let (a, b) = (a.map_err(|_| format!("bad cell spec '{part}'"))?, b.map_err(|_| format!("bad cell spec '{part}'"))?);
        if a == 0 || b < a || b > n {
            return Err(format!("cell spec '{part}' is outside 1-{n}"));
        }
        out.extend(a..=b);
    }
    Ok(out)
}

fn walk(e: &Engine, dir: &str, level: usize, max: usize, out: &mut Vec<String>) -> Result<(), String> {
    const SKIP: &[&str] = &[".git", "node_modules", "target", "__pycache__", ".scrub-cache", "dist"];
    let r = e.quick("fs.readDir", json!({"path": dir}))?;
    let mut entries = r.as_array().cloned().unwrap_or_default();
    entries.sort_by(|a, b| (b["isDirectory"].as_bool(), a["name"].as_str()).partial_cmp(&(a["isDirectory"].as_bool(), b["name"].as_str())).unwrap_or(std::cmp::Ordering::Equal).then_with(|| a["name"].as_str().cmp(&b["name"].as_str())));
    for en in entries {
        if out.len() >= 500 {
            out.push("... (more not shown)".into());
            return Ok(());
        }
        let name = en["name"].as_str().unwrap_or("");
        if SKIP.contains(&name) {
            continue;
        }
        let is_dir = en["isDirectory"].as_bool().unwrap_or(false);
        out.push(format!("{}{}{}", "  ".repeat(level), name, if is_dir { "/".to_string() } else { format!("  ({} bytes)", en["size"]) }));
        if is_dir && level + 1 < max {
            walk(e, en["path"].as_str().unwrap_or(""), level + 1, max, out)?;
        }
    }
    Ok(())
}

/// Text of a file: the live document if someone has it open, else the file.
fn read_text(e: &Engine, path: &str) -> Result<String, String> {
    if let Ok(s) = e.call("doc.snapshot", json!({"path": path}), Duration::from_secs(30)) {
        if s["open"].as_bool() == Some(true) {
            return Ok(s["text"].as_str().unwrap_or("").to_string());
        }
    }
    let r = e.quick("fs.readFile", json!({"path": path, "encoding": "utf8"}))?;
    let t = r["data"].as_str().unwrap_or("");
    Ok(t.strip_prefix('\u{feff}').unwrap_or(t).replace("\r\n", "\n"))
}

static OPID: AtomicU64 = AtomicU64::new(1);

struct EditInfo {
    changed: bool,
}

/// Changes a document through live sync: open it, compute the new text from the current one, send the difference as
/// one operation, save. A concurrent edit by someone else between open and send is retried on fresh text.
fn edit_text(e: &Engine, path: &str, save: bool, f: &mut dyn FnMut(&str) -> Result<String, String>) -> Result<EditInfo, String> {
    let call = |m: &str, p: Json| e.call(m, p, Duration::from_secs(60));
    for attempt in 0..5 {
        let open = call("doc.open", json!({"path": path})).map_err(|(c, m)| format!("{m} [{c}]"))?;
        let (rev, old) = (open["rev"].as_u64().unwrap_or(0), open["text"].as_str().unwrap_or("").to_string());
        let new = match f(&old) {
            Ok(n) => n.replace("\r\n", "\n"),
            Err(m) => {
                let _ = call("doc.close", json!({"path": path}));
                return Err(m);
            }
        };
        if new == old {
            let _ = call("doc.close", json!({"path": path}));
            return Ok(EditInfo { changed: false });
        }
        let op = TextOp::diff(&to_u16(&old), &to_u16(&new));
        let opid = format!("mcp-{}-{}-{}", std::process::id(), OPID.fetch_add(1, Ordering::SeqCst), attempt);
        match call("doc.op", json!({"path": path, "rev": rev, "ops": op.to_json(), "opid": opid})) {
            Ok(_) => {}
            Err((c, _)) if c == "E_RESYNC" || c == "E_OP" => {
                let _ = call("doc.close", json!({"path": path}));
                continue;
            }
            Err((c, m)) => {
                let _ = call("doc.close", json!({"path": path}));
                return Err(format!("{m} [{c}]"));
            }
        }
        if save {
            if let Err((c, m)) = call("doc.save", json!({"path": path})) {
                let _ = call("doc.close", json!({"path": path}));
                return Err(format!("edited but could not save: {m} [{c}]"));
            }
        }
        let _ = call("doc.close", json!({"path": path}));
        return Ok(EditInfo { changed: true });
    }
    Err(format!("{path} kept changing while it was being edited; try again"))
}

// ---------------------------------------------------------------------------------------------------------------
// the protocol loop

const INSTRUCTIONS: &str = "Scrub is a notebook-style desktop app with a small plain-English data language that compiles to C++ \
(loops over CSV/Parquet rows with `over`, `jmp` and `branch`; 3000+ built-in math/finance/stats functions). \
Workflow: scrub_docs page 'language-tour' for the language, scrub_math_search to find functions, scrub_check to type-check, \
scrub_run to run. Files are edited through live document sync: if the person has the file open in the app, they see your edit appear immediately.";

struct McpServer {
    engine: Arc<Engine>,
    out: Mutex<std::io::Stdout>,
}

impl McpServer {
    fn send(&self, v: &Json) {
        let mut o = self.out.lock().unwrap();
        let _ = writeln!(o, "{v}");
        let _ = o.flush();
    }

    fn reply(&self, id: &Json, result: Json) {
        self.send(&json!({"jsonrpc": "2.0", "id": id, "result": result}));
    }

    fn error(&self, id: &Json, code: i64, message: &str) {
        self.send(&json!({"jsonrpc": "2.0", "id": id, "error": {"code": code, "message": message}}));
    }
}

fn handle(s: &Arc<McpServer>, msg: Json) {
    let Some(method) = msg.get("method").and_then(|m| m.as_str()).map(String::from) else { return }; // a response to us: none expected
    let id = msg.get("id").cloned();
    let params = msg.get("params").cloned().unwrap_or_else(|| json!({}));
    let Some(id) = id else {
        // notifications: nothing to do (cancelled requests simply finish)
        return;
    };
    match method.as_str() {
        "initialize" => {
            let want = params["protocolVersion"].as_str().unwrap_or("");
            let version = if SUPPORTED_PROTOCOLS.contains(&want) { want } else { SUPPORTED_PROTOCOLS[0] };
            s.reply(
                &id,
                json!({
                    "protocolVersion": version,
                    "capabilities": {"tools": {"listChanged": false}, "resources": {"listChanged": false, "subscribe": false}},
                    "serverInfo": {"name": "scrub", "title": "Scrub", "version": env!("CARGO_PKG_VERSION")},
                    "instructions": format!("{INSTRUCTIONS}\n\nThis session: {}.", s.engine.label),
                }),
            );
        }
        "ping" => s.reply(&id, json!({})),
        "tools/list" => s.reply(&id, json!({"tools": tool_defs()})),
        "tools/call" => {
            // tool calls can take minutes (a run): each gets its own thread so the others stay responsive
            let s = s.clone();
            let _ = std::thread::Builder::new().name("mcp-call".into()).spawn(move || {
                let name = params["name"].as_str().unwrap_or("").to_string();
                let args = params.get("arguments").cloned().unwrap_or_else(|| json!({}));
                let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| call_tool(&s.engine, &name, &args))).unwrap_or_else(|_| Err("internal error while running the tool".into()));
                let (text, is_error) = match r {
                    Ok(t) => (t, false),
                    Err(e) => (e, true),
                };
                s.reply(&id, json!({"content": [{"type": "text", "text": text}], "isError": is_error}));
            });
        }
        "resources/list" => {
            let pages = s.engine.quick("docs.pages", json!({})).map(|r| r["pages"].as_array().cloned().unwrap_or_default()).unwrap_or_default();
            let res: Vec<Json> = pages
                .iter()
                .map(|p| {
                    let pid = p["id"].as_str().unwrap_or("").trim_start_matches("page:").to_string();
                    json!({"uri": format!("scrub://docs/{pid}"), "name": pid, "title": p["title"], "description": format!("Scrub documentation: {}", p["title"].as_str().unwrap_or("")), "mimeType": "text/markdown"})
                })
                .collect();
            s.reply(&id, json!({"resources": res}));
        }
        "resources/read" => {
            let uri = params["uri"].as_str().unwrap_or("");
            match uri.strip_prefix("scrub://docs/") {
                Some(pid) => match s.engine.quick("docs.page", json!({"id": pid})) {
                    Ok(r) => s.reply(&id, json!({"contents": [{"uri": uri, "mimeType": "text/markdown", "text": r["text"]}]})),
                    Err(m) => s.error(&id, -32002, &m),
                },
                None => s.error(&id, -32002, &format!("unknown resource '{uri}'")),
            }
        }
        "resources/templates/list" => s.reply(&id, json!({"resourceTemplates": []})),
        "prompts/list" => s.reply(&id, json!({"prompts": []})),
        other => s.error(&id, -32601, &format!("method not found: {other}")),
    }
}

pub struct McpOpts {
    pub root: Option<PathBuf>,
    pub connect: Option<String>,
    pub device_name: String,
}

pub fn serve_mcp(opts: McpOpts) -> i32 {
    let engine = match &opts.connect {
        Some(target) => Engine::remote(target, &opts.device_name),
        None => Engine::local(&opts.root.clone().unwrap_or_else(|| std::env::current_dir().unwrap_or_else(|_| PathBuf::from(".")))),
    };
    let engine = match engine {
        Ok(e) => Arc::new(e),
        Err(m) => {
            eprintln!("scrub mcp: {m}");
            return 1;
        }
    };
    eprintln!("scrub mcp {}: {}", env!("CARGO_PKG_VERSION"), engine.label);
    let server = Arc::new(McpServer { engine, out: Mutex::new(std::io::stdout()) });
    let stdin = std::io::stdin();
    let mut line = String::new();
    loop {
        line.clear();
        match stdin.lock().read_line(&mut line) {
            Ok(0) | Err(_) => break,
            Ok(_) => {
                let t = line.trim();
                if t.is_empty() {
                    continue;
                }
                match serde_json::from_str::<Json>(t) {
                    Ok(Json::Array(batch)) => {
                        for m in batch {
                            handle(&server, m);
                        }
                    }
                    Ok(m) => handle(&server, m),
                    Err(e) => server.error(&Json::Null, -32700, &format!("parse error: {e}")),
                }
            }
        }
    }
    0
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cell_specs() {
        assert_eq!(parse_cell_spec("all", 3).unwrap(), vec![1, 2, 3]);
        assert_eq!(parse_cell_spec("2-3", 3).unwrap(), vec![2, 3]);
        assert_eq!(parse_cell_spec("1, 3", 3).unwrap(), vec![1, 3]);
        assert!(parse_cell_spec("4", 3).is_err() && parse_cell_spec("0", 3).is_err() && parse_cell_spec("x", 3).is_err() && parse_cell_spec("all", 0).is_err());
    }

    #[test]
    fn tools_have_valid_schemas() {
        let defs = tool_defs();
        let names: Vec<&str> = defs.as_array().unwrap().iter().map(|t| t["name"].as_str().unwrap()).collect();
        assert!(names.iter().all(|n| n.starts_with("scrub_")));
        let mut sorted = names.clone();
        sorted.sort();
        sorted.dedup();
        assert_eq!(sorted.len(), names.len(), "duplicate tool names");
        for t in defs.as_array().unwrap() {
            assert_eq!(t["inputSchema"]["type"], "object");
            assert!(!t["description"].as_str().unwrap().is_empty());
            for r in t["inputSchema"]["required"].as_array().unwrap() {
                assert!(t["inputSchema"]["properties"].get(r.as_str().unwrap()).is_some(), "{}: required '{r}' is not a property", t["name"]);
            }
        }
    }

    #[test]
    fn standalone_tools_edit_search_and_stay_in_the_root() {
        let work = tempfile::tempdir().unwrap();
        let root = work.path().join("proj");
        std::fs::create_dir_all(root.join("sub")).unwrap();
        std::fs::write(root.join("a.scrub"), "x = 1\r\ny = 2\r\n").unwrap();
        std::fs::write(work.path().join("outside.txt"), "secret").unwrap();
        let e = Engine::local(&root).unwrap();
        let call = |name: &str, a: Json| call_tool(&e, name, &a);

        // reading (line endings are shown as plain \n), listing, line ranges
        assert_eq!(call("scrub_read_file", json!({"path": "a.scrub"})).unwrap(), "x = 1\ny = 2\n");
        assert!(call("scrub_read_file", json!({"path": "a.scrub", "start_line": 2, "end_line": 2})).unwrap().ends_with("\ny = 2"));
        let list = call("scrub_list_files", json!({})).unwrap();
        assert!(list.contains("sub/") && list.contains("a.scrub"), "{list}");

        // edits keep the file's CRLF line endings and demand a unique match
        assert!(call("scrub_edit_file", json!({"path": "a.scrub", "old_text": "x = 1", "new_text": "x = 10"})).unwrap().contains("1 replacement"));
        assert_eq!(std::fs::read_to_string(root.join("a.scrub")).unwrap(), "x = 10\r\ny = 2\r\n");
        assert!(call("scrub_edit_file", json!({"path": "a.scrub", "old_text": " = ", "new_text": "="})).unwrap_err().contains("2 times"));
        assert!(call("scrub_edit_file", json!({"path": "a.scrub", "old_text": "nope", "new_text": "x"})).unwrap_err().contains("not found"));
        assert!(call("scrub_edit_file", json!({"path": "a.scrub", "old_text": " = ", "new_text": "=", "replace_all": true})).unwrap().contains("2 replacements"));
        assert_eq!(std::fs::read_to_string(root.join("a.scrub")).unwrap(), "x=10\r\ny=2\r\n");
        // unsaved edit: the disk keeps the old text
        call("scrub_write_file", json!({"path": "a.scrub", "content": "z = 3\n", "save": false})).unwrap();
        assert_eq!(std::fs::read_to_string(root.join("a.scrub")).unwrap(), "x=10\r\ny=2\r\n");
        // new files, also in new folders
        assert!(call("scrub_write_file", json!({"path": "sub/deep/new.scrub", "content": "say \"hi\";\n"})).unwrap().starts_with("created"));
        assert_eq!(std::fs::read_to_string(root.join("sub/deep/new.scrub")).unwrap(), "say \"hi\";\n");

        // nothing outside the working folder
        let err = call("scrub_read_file", json!({"path": "../outside.txt"})).unwrap_err();
        assert!(err.contains("E_FORBIDDEN"), "{err}");
        assert!(call("scrub_write_file", json!({"path": work.path().join("outside.txt").to_string_lossy(), "content": "x"})).is_err());
        assert_eq!(std::fs::read_to_string(work.path().join("outside.txt")).unwrap(), "secret");

        // the type checker, the math library and the docs
        assert_eq!(call("scrub_check", json!({"code": "say \"hi\";\n"})).unwrap(), "no problems");
        let bad = call("scrub_check", json!({"code": "say nope;\n"})).unwrap();
        assert!(bad.contains("error[") && bad.contains("program.scrub:1:"), "{bad}");
        let found = call("scrub_math_search", json!({"query": "moving average", "limit": 5})).unwrap();
        assert!(found.lines().next().unwrap().starts_with("sma") || found.contains("\nema") || found.contains("sma "), "{found}");
        let d = call("scrub_math_describe", json!({"name": "STDEV"})).unwrap();
        assert!(d.contains("signature:") && d.contains("formula") && d.contains("example:"), "{d}");
        assert!(call("scrub_math_describe", json!({"name": "stdevv"})).unwrap_err().contains("stdev"));
        assert!(call("scrub_docs", json!({})).unwrap().contains("language-tour"));
        assert!(call("scrub_docs", json!({"page": "language-tour"})).unwrap().contains("Scrub"));
        assert!(call("scrub_status", json!({})).unwrap().contains("standalone"));
        assert!(call("no_such_tool", json!({})).unwrap_err().contains("unknown tool"));
    }
}
