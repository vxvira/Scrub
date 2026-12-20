//! `scrub serve`: the JSON-RPC (NDJSON over stdin/stdout) sidecar the Electron app talks to (docs/PROTOCOL.md).
//!
//! Threads: one reader (stdin); requests run on an elastic worker pool so a slow request never delays another;
//! `run` returns immediately and executes on its own thread; `run.stop`, the pty input methods and the `doc.*` calls
//! are handled inline on the reader thread because they are instant and must keep their order.
//!
//! One server can talk to several connections at once: the local one (stdin/stdout, the app on this machine) and any
//! number of paired devices when this machine is hosting (`serve/remote.rs`, docs/SYNC.md). Everything a connection
//! owns (its terminals, its runs, what it watches) lives in its `Conn`; the compile cache, sessions and open documents
//! are shared.

use crate::compile::{self, BuildReq};
use crate::config::{self, Optimize};
use crate::data;
use crate::env::Env;
use crate::events::Sink;
use crate::paths;
use crate::pty::PtyManager;
use crate::run::{self, RunSpec, Source};
use crate::session::Sessions;
use crate::toolchain;
use crate::util::{absolute, path_str};
use crate::watch::FileWatcher;
use scrub_sync::docs::{ConnId, DocStore, Peer};
use scrub_sync::host::RemoteConn;
use scrub_sync::pair::Role;
use scrub_lang::{DatasetUse, Mode};
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::io::{BufRead, Write};
mod remote;
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, Weak};
use std::time::{Duration, Instant};

pub struct RpcError {
    pub code: &'static str,
    pub message: String,
}

type RpcResult = Result<Json, RpcError>;

fn err(code: &'static str, message: impl Into<String>) -> RpcError {
    RpcError { code, message: message.into() }
}

pub struct StdoutSink;

impl StdoutSink {
    pub fn write_line(v: &Json) {
        let mut s = v.to_string();
        s.push('\n');
        let out = std::io::stdout();
        let mut l = out.lock();
        if l.write_all(s.as_bytes()).and_then(|_| l.flush()).is_err() {
            // the app is gone: nothing left to serve
            std::process::exit(0);
        }
    }
}

impl Sink for StdoutSink {
    fn emit(&self, event: &str, params: Json) {
        StdoutSink::write_line(&json!({"event": event, "params": params}));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// elastic worker pool

type Job = Box<dyn FnOnce() + Send + 'static>;

struct Pool {
    tx: crossbeam_channel::Sender<Job>,
    rx: crossbeam_channel::Receiver<Job>,
    idle: Arc<AtomicUsize>,
}

impl Pool {
    fn new() -> Pool {
        let (tx, rx) = crossbeam_channel::unbounded();
        Pool { tx, rx, idle: Arc::new(AtomicUsize::new(0)) }
    }

    fn execute(&self, job: Job) {
        // reserve an idle worker; none free -> a new thread takes the job directly
        if self.idle.fetch_update(Ordering::SeqCst, Ordering::SeqCst, |n| n.checked_sub(1)).is_ok() {
            let _ = self.tx.send(job);
            return;
        }
        let (rx, idle) = (self.rx.clone(), self.idle.clone());
        let _ = std::thread::Builder::new().name("rpc-worker".into()).spawn(move || {
            job();
            loop {
                idle.fetch_add(1, Ordering::SeqCst);
                match rx.recv_timeout(Duration::from_secs(10)) {
                    Ok(j) => j(),
                    Err(_) => {
                        // retire, unless a submitter reserved us in the meantime (then a job is on its way)
                        if idle.fetch_update(Ordering::SeqCst, Ordering::SeqCst, |n| n.checked_sub(1)).is_ok() {
                            return;
                        }
                    }
                }
            }
        });
    }
}

// ---------------------------------------------------------------------------------------------------------------

/// Id of the connection on stdin/stdout. Paired devices get ids from `FIRST_REMOTE_CONN` up.
pub const LOCAL_CONN: ConnId = 1;
pub const FIRST_REMOTE_CONN: ConnId = 100;

/// One client of the server and everything that belongs to it alone.
pub struct Conn {
    pub id: ConnId,
    /// `None` for the local connection.
    pub remote: Option<Arc<RemoteConn>>,
    pub role: Role,
    sink: Arc<dyn Sink>,
    peer: Arc<dyn Peer>,
    out: Arc<dyn Fn(&Json) + Send + Sync>,
    pty: PtyManager,
    runs: Mutex<HashMap<String, Arc<AtomicBool>>>,
    /// Folders this connection asked to watch (`file.watch`).
    watch_roots: Mutex<Vec<PathBuf>>,
    session_prefix: String,
    /// Where runs and terminals start when a remote device gives no folder: the first shared folder.
    default_dir: Option<PathBuf>,
}

impl Conn {
    fn local(sink: Arc<dyn Sink>) -> Arc<Conn> {
        Arc::new(Conn {
            id: LOCAL_CONN,
            remote: None,
            role: Role::Control,
            peer: Arc::new(remote::SinkPeer(sink.clone())),
            pty: PtyManager::new(sink.clone()),
            sink,
            out: Arc::new(|v: &Json| StdoutSink::write_line(v)),
            runs: Mutex::new(HashMap::new()),
            watch_roots: Mutex::new(vec![]),
            session_prefix: String::new(),
            default_dir: None,
        })
    }

    fn reply(&self, id: &Json, r: RpcResult) {
        let v = match r {
            Ok(result) => json!({"id": id, "result": result}),
            Err(e) => json!({"id": id, "error": {"code": e.code, "message": e.message}}),
        };
        (self.out)(&v);
    }

    /// Session ids of a remote device live in their own namespace (per device, so they survive a reconnect).
    fn sid(&self, id: &str) -> String {
        format!("{}{}", self.session_prefix, id)
    }

    fn stop_everything(&self) {
        for f in self.runs.lock().unwrap().values() {
            f.store(true, Ordering::SeqCst);
        }
        self.pty.close_all();
    }
}

pub struct Server {
    /// Events for the local connection that belong to no request (`log`).
    sink: Arc<dyn Sink>,
    local: Arc<Conn>,
    conns: Mutex<HashMap<ConnId, Arc<Conn>>>,
    sessions: Arc<Sessions>,
    docs: Arc<DocStore>,
    catalog: Mutex<Option<Arc<crate::catalog_search::Catalog>>>,
    active_runs: AtomicUsize,
    watcher: FileWatcher,
    hosting: Mutex<Option<remote::Hosting>>,
    pool: Pool,
    me: Weak<Server>,
}

fn s_param(p: &Json, k: &str) -> Option<String> {
    p.get(k).and_then(|v| v.as_str()).map(String::from)
}

fn req_str(p: &Json, k: &str) -> Result<String, RpcError> {
    s_param(p, k).ok_or_else(|| err("E_PARAMS", format!("missing string parameter '{k}'")))
}

fn path_param(p: &Json, k: &str) -> Option<PathBuf> {
    s_param(p, k).filter(|s| !s.is_empty()).map(|s| absolute(std::path::Path::new(&s)))
}

fn u16_param(p: &Json, k: &str, default: u16) -> u16 {
    p.get(k).and_then(|v| v.as_u64()).map(|v| v.min(u16::MAX as u64) as u16).unwrap_or(default)
}

impl Server {
    pub fn new(sink: Arc<dyn Sink>) -> Arc<Server> {
        let local = Conn::local(sink.clone());
        let server = Arc::new_cyclic(|me: &Weak<Server>| Server {
            watcher: FileWatcher::new(Arc::new(remote::HubSink(me.clone()))),
            conns: Mutex::new(HashMap::from([(LOCAL_CONN, local.clone())])),
            local,
            sink,
            sessions: Arc::new(Sessions::default()),
            docs: Arc::new(DocStore::new()),
            catalog: Mutex::new(None),
            active_runs: AtomicUsize::new(0),
            hosting: Mutex::new(None),
            pool: Pool::new(),
            me: me.clone(),
        });
        remote::start_sweeper(&server);
        server
    }

    fn log(&self, level: &str, message: &str) {
        self.sink.emit("log", json!({"level": level, "message": message}));
    }

    /// Dispatch one request line from the local connection.
    pub fn handle_line(self: &Arc<Self>, line: &str) {
        let conn = self.local.clone();
        self.handle_line_for(&conn, line);
    }

    /// Dispatch one request line from `conn`.
    fn handle_line_for(self: &Arc<Self>, conn: &Arc<Conn>, line: &str) {
        let req: Json = match serde_json::from_str(line) {
            Ok(v) => v,
            Err(e) => {
                conn.reply(&Json::Null, Err(err("E_PARSE", format!("invalid JSON: {e}"))));
                return;
            }
        };
        let id = req.get("id").cloned().unwrap_or(Json::Null);
        let Some(method) = req.get("method").and_then(|m| m.as_str()).map(String::from) else {
            conn.reply(&id, Err(err("E_PARAMS", "missing 'method'")));
            return;
        };
        let params = req.get("params").cloned().unwrap_or_else(|| json!({}));
        if let Err(e) = self.authorize(conn, &method, &params) {
            conn.reply(&id, Err(e));
            return;
        }
        // inline: instant and order sensitive
        match method.as_str() {
            "run.stop" => {
                conn.reply(&id, self.run_stop(conn, &params));
                return;
            }
            "pty.write" | "pty.resize" | "pty.close" => {
                conn.reply(&id, self.pty_inline(conn, &method, &params));
                return;
            }
            "run" => {
                conn.reply(&id, self.start_run(conn, &params));
                return;
            }
            m if m.starts_with("doc.") => {
                let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| self.doc_rpc(conn, m, &params)))
                    .unwrap_or_else(|_| Err(err("E_INTERNAL", format!("internal error while handling '{m}'"))));
                conn.reply(&id, r);
                return;
            }
            _ => {}
        }
        let (me, conn) = (self.clone(), conn.clone());
        self.pool.execute(Box::new(move || {
            let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| me.dispatch(&conn, &method, &params)))
                .unwrap_or_else(|_| Err(err("E_INTERNAL", format!("internal error while handling '{method}'"))));
            conn.reply(&id, r);
        }));
    }

    fn dispatch(&self, conn: &Arc<Conn>, method: &str, p: &Json) -> RpcResult {
        match method {
            "hello" => self.hello(),
            "config.load" => Ok(config::load_all(path_param(p, "projectDir").as_deref())),
            "config.save" => self.config_save(p),
            "config.paths" => Ok(json!({
                "configDir": path_str(&paths::config_dir()),
                "cacheDir": path_str(&config::load(None).cfg.cache_dir()),
                "globalToml": path_str(&config::global_toml()),
                "themesToml": path_str(&paths::config_dir().join("themes.toml")),
            })),
            "diagnose" => self.diagnose(conn, p),
            "format" => {
                let text = req_str(p, "text")?;
                match scrub_lang::format_source(&text) {
                    Ok(t) => Ok(json!({"text": t})),
                    Err(d) => Ok(json!({"text": text, "diagnostics": d})),
                }
            }
            "session.reset" => {
                let (env, id) = (Env::new(None, None, None), conn.sid(&req_str(p, "session")?));
                self.sessions.reset(&env.cache_dir, &id);
                Ok(json!({}))
            }
            "session.close" => {
                let (env, id) = (Env::new(None, None, None), conn.sid(&req_str(p, "session")?));
                self.sessions.close(&env.cache_dir, &id);
                Ok(json!({}))
            }
            "session.vars" => {
                let (env, id) = (Env::new(None, None, None), conn.sid(&req_str(p, "session")?));
                Ok(self.sessions.get(&env.cache_dir, &id).vars_json())
            }
            "data.excerpt" => self.data_excerpt(p),
            "data.mapDraft" => {
                let path = path_param(p, "path").ok_or_else(|| err("E_PARAMS", "missing 'path'"))?;
                data::draft(&path).map(|text| json!({"text": text})).map_err(|e| err("E_DATA", e))
            }
            "data.schema" => self.data_schema(p),
            "catalog.export" => {
                let env = Env::new(None, None, None);
                let home = env.home.clone().ok_or_else(|| err("E_NO_HOME", "SCRUB_HOME not found"))?;
                crate::catalog::export_to(&home.join("stdlib"), &env.cache_dir.join("catalog.json")).map_err(|e| err("E_CATALOG", e))
            }
            "catalog.search" => {
                let cat = self.catalog()?;
                let limit = p.get("limit").and_then(|v| v.as_u64()).unwrap_or(10) as usize;
                Ok(json!({"results": cat.search(&req_str(p, "query")?, limit, s_param(p, "kind").as_deref()), "total": cat.len()}))
            }
            "catalog.describe" => {
                let (cat, name) = (self.catalog()?, req_str(p, "name")?);
                cat.describe(&name).ok_or_else(|| err("E_NOT_FOUND", format!("nothing called '{name}' in the catalog; similar: {}", cat.suggest(&name, 5).join(", "))))
            }
            "docs.pages" => Ok(json!({"pages": self.catalog()?.pages})),
            "docs.page" => {
                let (cat, id) = (self.catalog()?, req_str(p, "id")?);
                let page = cat.pages.iter().find(|pg| pg["id"].as_str() == Some(id.as_str()) || pg["id"].as_str().map(|x| x.trim_start_matches("page:")) == Some(id.trim_start_matches("page:"))).ok_or_else(|| err("E_NOT_FOUND", format!("no documentation page '{id}'")))?;
                let file = page["path"].as_str().ok_or_else(|| err("E_CATALOG", "page without a path"))?;
                let text = std::fs::read_to_string(file).map_err(|e| err("E_IO", format!("{e}: {file}")))?;
                Ok(json!({"id": page["id"], "title": page["title"], "text": text}))
            }
            "chart.types" => {
                let env = Env::new(None, path_param(p, "projectDir").as_deref(), None);
                let types: Vec<Json> = crate::charts::list(env.home.as_deref(), Some(&env.project_dir)).iter().map(|c| c.to_json()).collect();
                Ok(json!({"types": types}))
            }
            "pty.open" => {
                let id = req_str(p, "id")?;
                let env = Env::new(None, None, None);
                let cwd = path_param(p, "cwd").or_else(|| conn.default_dir.clone());
                conn.pty
                    .open(&id, s_param(p, "shell").as_deref(), cwd.as_deref(), u16_param(p, "cols", 80), u16_param(p, "rows", 24), &env.cfg.terminal, env.home.as_deref())
                    .map_err(|e| err("E_PTY", e))
            }
            "toolchain.status" => Ok(toolchain::status_json(&Env::new(None, None, None).cfg)),
            "toolchain.install" => {
                let env = Env::new(None, None, None);
                let sink = conn.sink.clone();
                let mut prog = |phase: &str, done: u64, total: Option<u64>| sink.emit("toolchain.progress", json!({"phase": phase, "done": done, "total": total}));
                toolchain::install_zig(&env.cache_dir, &env.cfg.toolchain.zig_version, &mut prog)
                    .map(|p| json!({"path": path_str(&p)}))
                    .map_err(|e| err("E_TOOLCHAIN", e))
            }
            "file.watch" => self.file_watch(conn, p),
            m if m.starts_with("fs.") => self.fs_rpc(m, p),
            m if m.starts_with("host.") => self.host_rpc(m, p),
            _ => Err(err("E_METHOD", format!("unknown method '{method}'"))),
        }
    }

    /// The function catalog, loaded on first use.
    fn catalog(&self) -> Result<Arc<crate::catalog_search::Catalog>, RpcError> {
        let mut slot = self.catalog.lock().unwrap();
        if let Some(c) = slot.as_ref() {
            return Ok(c.clone());
        }
        let home = Env::new(None, None, None).home.ok_or_else(|| err("E_NO_HOME", "SCRUB_HOME not found"))?;
        let c = Arc::new(crate::catalog_search::Catalog::load(&home.join("stdlib")).map_err(|e| err("E_CATALOG", e))?);
        *slot = Some(c.clone());
        Ok(c)
    }

    /// Runs one request on the calling thread as the local connection (embedded use: the MCP server, tests).
    pub fn call_local(self: &Arc<Self>, method: &str, params: &Json) -> Result<Json, (String, String)> {
        let conn = self.local.clone();
        let r = match method {
            "run.stop" => self.run_stop(&conn, params),
            "pty.write" | "pty.resize" | "pty.close" => self.pty_inline(&conn, method, params),
            "run" => self.start_run(&conn, params),
            m if m.starts_with("doc.") => self.doc_rpc(&conn, m, params),
            _ => self.dispatch(&conn, method, params),
        };
        r.map_err(|e| (e.code.to_string(), e.message))
    }

    fn hello(&self) -> RpcResult {
        let env = Env::new(None, None, None);
        let tc = toolchain::detect(&env.cfg).map(|t| json!({"kind": t.kind.as_str(), "path": path_str(&t.path), "version": t.version}));
        Ok(json!({
            "version": env!("CARGO_PKG_VERSION"),
            "protocol": 1,
            "platform": paths::platform_name(),
            "configDir": path_str(&paths::config_dir()),
            "cacheDir": path_str(&env.cache_dir),
            "home": env.home.as_ref().map(|h| path_str(h)),
            "pid": std::process::id(),
            "dataSupport": data::available(),
            "toolchain": tc,
            // what this engine can do beyond the base protocol; a mock or older engine lacks these and the app falls back
            "features": ["doc.sync", "fs.remote", "host"],
        }))
    }

    fn config_save(&self, p: &Json) -> RpcResult {
        let scope = req_str(p, "scope")?;
        let patch = p.get("patch").ok_or_else(|| err("E_PARAMS", "missing 'patch'"))?;
        let target = match scope.as_str() {
            "global" => config::global_toml(),
            "project" => path_param(p, "projectDir").ok_or_else(|| err("E_PARAMS", "scope 'project' needs 'projectDir'"))?.join("scrub.toml"),
            other => return Err(err("E_PARAMS", format!("scope must be 'global' or 'project', got '{other}'"))),
        };
        config::save_patch(&target, patch).map_err(|e| err("E_CONFIG", e))?;
        Ok(json!({}))
    }

    fn diagnose(&self, conn: &Conn, p: &Json) -> RpcResult {
        let text = req_str(p, "text")?;
        let path = path_param(p, "path");
        let env = Env::new(path.as_deref(), path_param(p, "projectDir").as_deref(), None);
        let session = s_param(p, "session").map(|s| conn.sid(&s));
        let symbols = session.as_ref().map(|id| self.sessions.get(&env.cache_dir, id).symbols());
        let name = compile::display_name(path.as_deref(), "untitled.scrub");
        let req = BuildReq {
            source: &text,
            name: &name,
            mode: if session.is_some() { Mode::Cell } else { Mode::Script },
            session: symbols.as_ref(),
            debug: false,
            optimize: Optimize::Fast,
        };
        let d = compile::diagnose(&env, &req);
        Ok(json!({"diagnostics": d}))
    }

    fn mapping_for(&self, p: &Json, path: &std::path::Path) -> Result<data::MapHandle, RpcError> {
        let env = Env::new(Some(path), None, None);
        if let Some(t) = s_param(p, "mapText") {
            return data::parse_mapping(&t).map_err(|e| err("E_DATA", e));
        }
        let explicit = path_param(p, "mapPath");
        data::load_mapping(path, explicit.as_deref(), Some(&env.project_dir)).map_err(|e| err("E_DATA", e))
    }

    fn data_excerpt(&self, p: &Json) -> RpcResult {
        let path = path_param(p, "path").ok_or_else(|| err("E_PARAMS", "missing 'path'"))?;
        let rows = p.get("rows").and_then(|v| v.as_u64()).unwrap_or(40) as usize;
        let m = self.mapping_for(p, &path)?;
        data::excerpt(&path, Some(&m), rows).map_err(|e| err("E_DATA", e))
    }

    fn data_schema(&self, p: &Json) -> RpcResult {
        let path = path_param(p, "path").ok_or_else(|| err("E_PARAMS", "missing 'path'"))?;
        let m = self.mapping_for(p, &path)?;
        let s = data::probe(&path, &m).map_err(|e| err("E_DATA", e))?;
        Ok(json!({
            "rows": s.rows,
            "columns": s.columns.iter().map(|c| json!({"name": c.name, "dtype": c.dtype, "source": c.source})).collect::<Vec<_>>(),
        }))
    }

    fn run_stop(&self, conn: &Conn, p: &Json) -> RpcResult {
        let id = req_str(p, "runId")?;
        if let Some(flag) = conn.runs.lock().unwrap().get(&id) {
            flag.store(true, Ordering::SeqCst);
        }
        Ok(json!({}))
    }

    fn pty_inline(&self, conn: &Conn, method: &str, p: &Json) -> RpcResult {
        let id = req_str(p, "id")?;
        let r = match method {
            "pty.write" => conn.pty.write(&id, &req_str(p, "data")?),
            "pty.resize" => conn.pty.resize(&id, u16_param(p, "cols", 80), u16_param(p, "rows", 24)),
            _ => conn.pty.close(&id),
        };
        r.map(|_| json!({})).map_err(|e| err("E_PTY", e))
    }

    fn start_run(self: &Arc<Self>, conn: &Arc<Conn>, p: &Json) -> RpcResult {
        let run_id = req_str(p, "runId")?;
        let text = req_str(p, "text")?;
        let mode = s_param(p, "mode").unwrap_or_else(|| "script".into());
        let source = match mode.as_str() {
            "script" => Source::Scrub { mode: Mode::Script },
            "cell" => Source::Scrub { mode: Mode::Cell },
            // hidden: raw C++ through the same toolchain / cache / run / events machinery (tests, toolchain checks)
            "cpp" => Source::Cpp {
                deterministic: p.get("deterministic").and_then(|v| v.as_bool()).unwrap_or(false),
                datasets: p
                    .get("datasets")
                    .and_then(|v| v.as_array())
                    .map(|a| {
                        a.iter()
                            .filter_map(|d| {
                                Some(DatasetUse {
                                    alias: d.get("alias")?.as_str()?.to_string(),
                                    path: d.get("path")?.as_str()?.to_string(),
                                    using: d.get("using").and_then(|x| x.as_str()).map(String::from),
                                    tz: d.get("tz").and_then(|x| x.as_str()).map(String::from),
                                    roll: d.get("roll").and_then(|x| x.as_str()).map(String::from),
                                    book: d.get("book").and_then(|x| x.as_str()).map(String::from),
                                    columns: d.get("columns").and_then(|x| x.as_array()).map(|c| c.iter().filter_map(|s| s.as_str().map(String::from)).collect()).unwrap_or_default(),
                                })
                            })
                            .collect()
                    })
                    .unwrap_or_default(),
            },
            other => return Err(err("E_PARAMS", format!("mode must be 'script' or 'cell', got '{other}'"))),
        };
        let flag = Arc::new(AtomicBool::new(false));
        {
            let mut runs = conn.runs.lock().unwrap();
            if runs.contains_key(&run_id) {
                return Err(err("E_RUN", format!("run '{run_id}' is already active")));
            }
            runs.insert(run_id.clone(), flag.clone());
        }
        let spec = RunSpec {
            run_id: run_id.clone(),
            text,
            path: path_param(p, "path"),
            source,
            session: s_param(p, "session").map(|s| conn.sid(&s)),
            cell_id: s_param(p, "cellId"),
            optimize: s_param(p, "optimize").and_then(|s| Optimize::parse(&s)),
            debug: p.get("debug").and_then(|v| v.as_bool()),
            cwd: path_param(p, "cwd").or_else(|| conn.default_dir.clone()),
            project_dir: path_param(p, "projectDir").or_else(|| conn.default_dir.clone()),
            structured: true,
            timeout_secs: p.get("timeout").and_then(|v| v.as_f64()),
        };
        self.active_runs.fetch_add(1, Ordering::SeqCst);
        let (me, cn) = (self.clone(), conn.clone());
        let spawned = std::thread::Builder::new().name(format!("run-{run_id}")).spawn(move || {
            let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| run::execute(&me.sessions, &spec, &cn.sink, &flag)));
            let done = match r {
                Ok(o) => o.done_json(&spec.run_id),
                Err(_) => json!({"runId": spec.run_id, "ok": false, "exitCode": Json::Null, "ms": {"compile": 0, "ingest": 0, "run": 0, "total": 0},
                    "cache": {"compile": "none", "data": "none"}, "error": "internal error in the run pipeline"}),
            };
            cn.runs.lock().unwrap().remove(&spec.run_id);
            cn.sink.emit("run.done", done);
            me.active_runs.fetch_sub(1, Ordering::SeqCst);
        });
        if let Err(e) = spawned {
            conn.runs.lock().unwrap().remove(&run_id);
            self.active_runs.fetch_sub(1, Ordering::SeqCst);
            return Err(err("E_INTERNAL", format!("cannot start run thread: {e}")));
        }
        Ok(json!({"accepted": true}))
    }

    /// Called when stdin closes: stop everything this process started.
    pub fn shutdown(&self) {
        self.stop_hosting();
        let conns: Vec<Arc<Conn>> = self.conns.lock().unwrap().values().cloned().collect();
        for c in &conns {
            for f in c.runs.lock().unwrap().values() {
                f.store(true, Ordering::SeqCst);
            }
        }
        let t = Instant::now();
        while self.active_runs.load(Ordering::SeqCst) > 0 && t.elapsed() < Duration::from_secs(3) {
            std::thread::sleep(Duration::from_millis(20));
        }
        for c in &conns {
            c.pty.close_all();
        }
        self.sessions.close_all_workers();
    }
}

/// Housekeeping at startup: stale run directories and half-written cache temp dirs.
fn janitor() {
    std::thread::spawn(|| {
        let env = Env::new(None, None, None);
        let now = std::time::SystemTime::now();
        let old = |p: &std::path::Path, secs: u64| std::fs::metadata(p).and_then(|m| m.modified()).ok().and_then(|t| now.duration_since(t).ok()).is_some_and(|d| d.as_secs() > secs);
        if let Ok(rd) = std::fs::read_dir(env.cache_dir.join("runs")) {
            for e in rd.flatten() {
                if old(&e.path(), 24 * 3600) {
                    let _ = std::fs::remove_dir_all(e.path());
                }
            }
        }
        for sub in ["bin", "results", "toolchain"] {
            if let Ok(rd) = std::fs::read_dir(env.cache_dir.join(sub)) {
                for e in rd.flatten() {
                    let n = e.file_name().to_string_lossy().into_owned();
                    if n.starts_with(".tmp-") || n.starts_with(".extract-") || n.starts_with(".download-") {
                        if old(&e.path(), 3600) {
                            let p = e.path();
                            let _ = if p.is_dir() { std::fs::remove_dir_all(&p) } else { std::fs::remove_file(&p) };
                        }
                    }
                }
            }
        }
        crate::cache::evict_soon(env.cache_dir.clone(), env.cfg.cache.max_size);
    });
}

pub fn serve_stdio() -> i32 {
    let sink: Arc<dyn Sink> = Arc::new(StdoutSink);
    let server = Server::new(sink);
    server.log("info", &format!("scrub serve {} ready", env!("CARGO_PKG_VERSION")));
    janitor();
    let stdin = std::io::stdin();
    let mut lock = stdin.lock();
    let mut line = String::new();
    loop {
        line.clear();
        match lock.read_line(&mut line) {
            Ok(0) | Err(_) => break,
            Ok(_) => {
                let t = line.trim();
                if !t.is_empty() {
                    server.handle_line(t);
                }
            }
        }
    }
    server.shutdown();
    0
}
