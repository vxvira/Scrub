//! Run orchestration: compile -> ingest datasets -> (result cache) -> start the program -> stream stdout/stderr and
//! structured output events -> enforce limits -> report timings and cache flags.

use crate::compile::{self, BuildReq};
use crate::config::Optimize;
use crate::data::{self, IngestReq};
use crate::env::Env;
use crate::events::{Sink, Tailer};
use crate::proc;
use crate::python;
use crate::results::{self, Recording};
use crate::session::{Session, Sessions};
use crate::toolchain::BuildOpts;
use crate::util::{fmt_size, nonce, path_str, sanitize};
use scrub_lang::{CompileOutput, DatasetUse, Diagnostic, Mode, Severity};
use serde_json::{Value as Json, json};
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

pub enum Source {
    Scrub { mode: Mode },
    /// raw C++ (hidden `dev-cpp` mode used by tests and toolchain checks)
    Cpp { deterministic: bool, datasets: Vec<DatasetUse> },
}

pub struct RunSpec {
    pub run_id: String,
    pub text: String,
    pub path: Option<PathBuf>,
    pub source: Source,
    pub session: Option<String>,
    pub cell_id: Option<String>,
    pub optimize: Option<Optimize>,
    pub debug: Option<bool>,
    pub cwd: Option<PathBuf>,
    pub project_dir: Option<PathBuf>,
    /// serve mode: pipe stdout/stderr, set SCRUB_OUT_DIR/SCRUB_EVENTS, no console, stdin closed.
    /// CLI mode: inherit stdio, human text from the program.
    pub structured: bool,
    pub timeout_secs: Option<f64>,
}

impl RunSpec {
    pub fn new(run_id: &str, text: String, source: Source) -> RunSpec {
        RunSpec {
            run_id: run_id.to_string(),
            text,
            path: None,
            source,
            session: None,
            cell_id: None,
            optimize: None,
            debug: None,
            cwd: None,
            project_dir: None,
            structured: true,
            timeout_secs: None,
        }
    }
}

#[derive(Default, Clone, Debug)]
pub struct Timings {
    pub compile: u64,
    pub ingest: u64,
    pub run: u64,
    pub total: u64,
}

#[derive(Clone, Debug)]
pub struct Outcome {
    pub ok: bool,
    pub exit_code: Option<i32>,
    pub ms: Timings,
    pub cache_compile: &'static str,
    pub cache_data: &'static str,
    pub cache_results: Option<&'static str>,
    pub error: Option<String>,
    pub cancelled: bool,
    pub diagnostics: Vec<Diagnostic>,
}

impl Outcome {
    fn new() -> Outcome {
        Outcome {
            ok: false,
            exit_code: None,
            ms: Timings::default(),
            cache_compile: "none",
            cache_data: "none",
            cache_results: None,
            error: None,
            cancelled: false,
            diagnostics: vec![],
        }
    }

    /// `run.done` params.
    pub fn done_json(&self, run_id: &str) -> Json {
        let mut cache = json!({"compile": self.cache_compile, "data": self.cache_data});
        if let Some(r) = self.cache_results {
            cache["results"] = json!(r);
        }
        let mut v = json!({
            "runId": run_id, "ok": self.ok, "exitCode": self.exit_code,
            "ms": {"compile": self.ms.compile, "ingest": self.ms.ingest, "run": self.ms.run, "total": self.ms.total},
            "cache": cache,
        });
        if let Some(e) = &self.error {
            v["error"] = json!(e);
        }
        v
    }
}

fn progress(sink: &dyn Sink, run_id: &str, phase: &str, message: Option<&str>) {
    let mut p = json!({"runId": run_id, "phase": phase});
    if let Some(m) = message {
        p["message"] = json!(m);
    }
    sink.emit("run.progress", p);
}

enum Chunk {
    Out(Vec<u8>),
    Err(Vec<u8>),
}

const FORWARD_CAP: usize = 64 << 20;

/// Coalesces the two pipes into few, ordered `run.stdout`/`run.stderr` events (10 ms windows) and records the text for
/// the result cache. Returns the last bytes of stderr (memory-limit detection).
fn batcher(rx: crossbeam_channel::Receiver<Chunk>, sink: Arc<dyn Sink>, run_id: String, rec: Arc<Mutex<Recording>>) -> String {
    use crate::util::Utf8Chunker;
    let mut out_dec = Utf8Chunker::default();
    let mut err_dec = Utf8Chunker::default();
    let mut cur: Option<(bool, String)> = None; // (is_err, text)
    let mut forwarded = 0usize;
    let mut truncated = false;
    let mut tail = String::new();
    let flush = |cur: &mut Option<(bool, String)>, forwarded: &mut usize, truncated: &mut bool| {
        if let Some((is_err, text)) = cur.take() {
            if text.is_empty() {
                return;
            }
            {
                let mut r = rec.lock().unwrap();
                if is_err { r.add_stderr(&text) } else { r.add_stdout(&text) }
            }
            if *forwarded >= FORWARD_CAP {
                if !*truncated {
                    *truncated = true;
                    sink.emit("run.stderr", json!({"runId": run_id, "text": "\n[output truncated: more than 64 MB, the rest is discarded]\n"}));
                }
                return;
            }
            *forwarded += text.len();
            sink.emit(if is_err { "run.stderr" } else { "run.stdout" }, json!({"runId": run_id, "text": text}));
        }
    };
    loop {
        match rx.recv_timeout(Duration::from_millis(10)) {
            Ok(c) => {
                let (is_err, text) = match c {
                    Chunk::Out(b) => (false, out_dec.push(&b)),
                    Chunk::Err(b) => (true, err_dec.push(&b)),
                };
                if is_err {
                    tail.push_str(&text);
                    if tail.len() > 4096 {
                        let cut = (tail.len() - 4096..tail.len()).find(|i| tail.is_char_boundary(*i)).unwrap_or(tail.len());
                        tail.drain(..cut);
                    }
                }
                match &mut cur {
                    Some((e, t)) if *e == is_err && t.len() < 64 * 1024 => t.push_str(&text),
                    _ => {
                        flush(&mut cur, &mut forwarded, &mut truncated);
                        cur = Some((is_err, text));
                    }
                }
            }
            Err(crossbeam_channel::RecvTimeoutError::Timeout) => flush(&mut cur, &mut forwarded, &mut truncated),
            Err(crossbeam_channel::RecvTimeoutError::Disconnected) => {
                flush(&mut cur, &mut forwarded, &mut truncated);
                for (is_err, rest) in [(false, out_dec.finish()), (true, err_dec.finish())] {
                    if !rest.is_empty() {
                        cur = Some((is_err, rest));
                        flush(&mut cur, &mut forwarded, &mut truncated);
                    }
                }
                return tail;
            }
        }
    }
}

struct Prepared {
    ok: bool,
    out: CompileOutput,
    diagnostics: Vec<Diagnostic>,
    exe: Option<PathBuf>,
    cpp_hash: String,
    cache_hit: bool,
    raw_output: String,
    cancelled: bool,
}

fn lock_session<'a>(s: &'a Session, sink: &dyn Sink, run_id: &str) -> std::sync::MutexGuard<'a, ()> {
    match s.run_lock.try_lock() {
        Ok(g) => g,
        Err(std::sync::TryLockError::Poisoned(p)) => p.into_inner(),
        Err(std::sync::TryLockError::WouldBlock) => {
            progress(sink, run_id, "compiling", Some("waiting for the previous cell of this session to finish"));
            s.run_lock.lock().unwrap_or_else(|e| e.into_inner())
        }
    }
}

/// Ingest every dataset the program uses; returns (alias -> {dir, path}) plus the cache keys and whether all were hits.
fn ingest_all(env: &Env, sink: &dyn Sink, run_id: &str, uses: &[DatasetUse]) -> Result<(serde_json::Map<String, Json>, Vec<String>, bool), String> {
    let mut map = serde_json::Map::new();
    let mut keys = vec![];
    let mut all_hit = true;
    for du in uses {
        if let Some(b) = du.book.as_deref() {
            progress(sink, run_id, "loading", Some(&format!("building tick prices of {}", du.alias)));
            let (ing, file) = crate::bookload::ingest(env, &du.path, b, &du.columns).map_err(|e| format!("dataset '{}': {e}", du.alias))?;
            all_hit &= ing.hit;
            keys.push(ing.key.clone());
            map.insert(du.alias.clone(), json!({"dir": path_str(&ing.dir), "path": path_str(&file)}));
            continue;
        }
        if let Some(r) = du.roll.as_deref() {
            progress(sink, run_id, "loading", Some(&format!("rolling contracts of {}", du.alias)));
            let (rolled, first, ks) = crate::rollover::ingest(env, &du.path, du.using.as_deref(), du.tz.as_deref(), r).map_err(|e| format!("dataset '{}': {e}", du.alias))?;
            all_hit &= rolled.hit;
            keys.extend(ks);
            map.insert(du.alias.clone(), json!({"dir": path_str(&rolled.dir), "path": path_str(&first)}));
            continue;
        }
        let path = env.resolve_path(&du.path);
        if !path.is_file() {
            return Err(format!("dataset '{}': file not found: {}", du.alias, path.display()));
        }
        let explicit = du.using.as_deref().map(|u| env.resolve_mapping(u, &path));
        let m = data::load_mapping(&path, explicit.as_deref(), Some(&env.project_dir)).map_err(|e| format!("dataset '{}': {e}", du.alias))?;
        progress(sink, run_id, "loading", Some(&format!("loading {}", du.alias)));
        let ing = data::ingest(&path, &m, &IngestReq { cache_dir: env.cache_dir.clone(), columns: du.columns.clone(), tz: du.tz.clone() })
            .map_err(|e| format!("dataset '{}': {e}", du.alias))?;
        all_hit &= ing.hit;
        keys.push(ing.key.clone());
        map.insert(du.alias.clone(), json!({"dir": path_str(&ing.dir), "path": path_str(&path)}));
    }
    Ok((map, keys, all_hit))
}

pub fn execute(sessions: &Sessions, spec: &RunSpec, sink: &Arc<dyn Sink>, cancel: &AtomicBool) -> Outcome {
    let t_total = Instant::now();
    let rid = spec.run_id.as_str();
    let mut oc = Outcome::new();
    let env = Env::new(spec.path.as_deref(), spec.project_dir.as_deref(), spec.cwd.as_deref());
    let optimize = spec.optimize.unwrap_or(env.cfg.run.optimize);
    let debug = spec.debug.unwrap_or(env.cfg.run.debug);
    let finish = |mut oc: Outcome| -> Outcome {
        oc.ms.total = t_total.elapsed().as_millis() as u64;
        oc
    };
    progress(sink.as_ref(), rid, "compiling", None);

    let session: Option<Arc<Session>> = match (&spec.source, &spec.session) {
        (Source::Scrub { mode: Mode::Cell }, Some(id)) => Some(sessions.get(&env.cache_dir, id)),
        _ => None,
    };
    let _session_guard = session.as_ref().map(|s| lock_session(s, sink.as_ref(), rid));
    if cancel.load(Ordering::SeqCst) {
        oc.cancelled = true;
        oc.error = Some("stopped".into());
        return finish(oc);
    }
    let symbols = session.as_ref().map(|s| s.symbols());

    // ---- compile
    let t0 = Instant::now();
    let name = compile::display_name(spec.path.as_deref(), if matches!(spec.source, Source::Cpp { .. }) { "dev.cpp" } else { "untitled.scrub" });
    let mut note = |msg: Option<String>| progress(sink.as_ref(), rid, "compiling", msg.as_deref());
    let prep = match &spec.source {
        Source::Scrub { mode } => {
            let b = compile::build(&env, &BuildReq { source: &spec.text, name: &name, mode: *mode, session: symbols.as_ref(), debug, optimize }, cancel, &mut note);
            Prepared { ok: b.ok, out: b.out, diagnostics: b.diagnostics, exe: b.exe, cpp_hash: b.cpp_hash, cache_hit: b.cache_hit, raw_output: b.raw_output, cancelled: b.cancelled }
        }
        Source::Cpp { deterministic, datasets } => {
            let opts = BuildOpts { optimize, debug };
            let b = compile::build_cpp(&env, &spec.text, &[], &opts, "", "", cancel, &mut note);
            let out = CompileOutput { cpp: spec.text.clone(), ok: b.ok, datasets: datasets.clone(), deterministic: *deterministic, ..Default::default() };
            Prepared { ok: b.ok, out, diagnostics: b.diagnostics, exe: b.exe, cpp_hash: b.hash, cache_hit: b.hit, raw_output: b.raw_output, cancelled: b.cancelled }
        }
    };
    oc.ms.compile = t0.elapsed().as_millis() as u64;
    oc.diagnostics = prep.diagnostics.clone();
    if !prep.diagnostics.is_empty() {
        sink.emit("run.diagnostic", json!({"runId": rid, "diagnostics": prep.diagnostics}));
    }
    if !prep.ok {
        if !prep.raw_output.trim().is_empty() {
            sink.emit("run.stderr", json!({"runId": rid, "text": prep.raw_output}));
        }
        oc.cancelled = prep.cancelled;
        oc.error = Some(if prep.cancelled { "stopped".into() } else { first_error(&prep.diagnostics).unwrap_or_else(|| "compile failed".into()) });
        return finish(oc);
    }
    oc.cache_compile = if prep.cache_hit { "hit" } else { "miss" };
    let exe = prep.exe.clone().expect("ok build has an exe");
    let out = &prep.out;

    // ---- per-run directories
    let runs_root = env.cache_dir.join("runs");
    let run_dir = runs_root.join(format!("{}-{}", sanitize(rid), nonce()));
    let out_dir = run_dir.join("out");
    let events_path = run_dir.join("events.ndjson");
    if let Err(e) = std::fs::create_dir_all(if spec.structured { &out_dir } else { &run_dir }) {
        oc.error = Some(format!("cannot create {}: {e}", run_dir.display()));
        return finish(oc);
    }
    let cleanup = |dir: &Path, structured: bool| {
        if !structured {
            let _ = std::fs::remove_dir_all(dir);
        }
    };

    // ---- datasets
    let t1 = Instant::now();
    let mut uses: Vec<DatasetUse> = out.datasets.clone();
    // notebook: datasets loaded by earlier cells stay available (their cache dirs are re-resolved, a hit is cheap)
    if let Some(sym) = &symbols {
        for (alias, (du, _)) in &sym.datasets {
            if !uses.iter().any(|u| &u.alias == alias) {
                uses.push(du.clone());
            }
        }
    }
    let (mut ds_map, ds_keys, all_hit) = match ingest_all(&env, sink.as_ref(), rid, &uses) {
        Ok(r) => r,
        Err(e) => {
            sink.emit("run.stderr", json!({"runId": rid, "text": format!("scrub: {e}\n")}));
            oc.error = Some(e);
            cleanup(&run_dir, spec.structured);
            return finish(oc);
        }
    };
    oc.ms.ingest = t1.elapsed().as_millis() as u64;
    oc.cache_data = if uses.is_empty() { "none" } else if all_hit { "hit" } else { "miss" };
    let datasets_path = match &session {
        Some(s) => {
            let mut all = s.read_datasets();
            for (k, v) in &ds_map {
                all.insert(k.clone(), v.clone());
            }
            ds_map = all.clone();
            let _ = s.save_datasets(&all);
            s.datasets_path()
        }
        None => {
            let p = run_dir.join("datasets.json");
            let _ = std::fs::write(&p, Json::Object(ds_map.clone()).to_string());
            p
        }
    };

    // ---- result cache
    let cache_on = env.cfg.cache.enabled && env.cfg.cache.results && spec.structured && out.deterministic && !out.uses_python;
    let mut result_key = None;
    if cache_on {
        let sess_hash = session.as_ref().map(|s| s.state_hash()).unwrap_or_default();
        let key = results::result_key(&prep.cpp_hash, &ds_keys, &sess_hash, debug, &env.cwd);
        if let Some(st) = results::lookup(&env.cache_dir, &key) {
            progress(sink.as_ref(), rid, "running", Some("replaying cached result"));
            let t2 = Instant::now();
            if results::replay(&st, sink.as_ref(), rid, session.as_deref()).is_ok() {
                oc.ms.run = t2.elapsed().as_millis() as u64;
                oc.ok = st.exit_code == 0;
                oc.exit_code = Some(st.exit_code);
                oc.cache_results = Some("hit");
                if oc.ok {
                    commit_session(session.as_deref(), out);
                }
                cleanup(&run_dir, spec.structured);
                return finish(oc);
            }
        }
        result_key = Some(key);
        oc.cache_results = Some("miss");
    }

    // ---- the program
    if !env.cwd.is_dir() {
        oc.error = Some(format!("working directory does not exist: {}", env.cwd.display()));
        return finish(oc);
    }
    let mut cmd = Command::new(&exe);
    cmd.current_dir(&env.cwd);
    cmd.env("SCRUB_DATASETS", &datasets_path);
    cmd.env("SCRUB_CWD", &env.cwd);
    cmd.env("SCRUB_MAX_JUMPS", env.cfg.run.max_jumps.to_string());
    cmd.env("SCRUB_MAX_BRANCH_DEPTH", env.cfg.run.max_branch_depth.to_string());
    if debug {
        cmd.env("SCRUB_DEBUG", "1");
    }
    if let Ok(me) = std::env::current_exe() {
        cmd.env("SCRUB_EXE", me);
    }
    if let Some(h) = &env.home {
        cmd.env("SCRUB_HOME", h);
    }
    if spec.structured {
        cmd.env("SCRUB_OUT_DIR", &out_dir);
        cmd.env("SCRUB_EVENTS", &events_path);
    }
    if let Some(s) = &session {
        cmd.env("SCRUB_SESSION_DIR", &s.dir);
    }
    if out.uses_python {
        match python::resolve_exe(&env.cfg.python) {
            Ok(py) => {
                cmd.env("SCRUB_PYTHON", &py);
                if let Some(h) = &env.home {
                    cmd.env("SCRUB_PY_WORKER", crate::paths::python_worker(h));
                }
                for (k, v) in python::base_env(&env.cfg.python, &env.cwd) {
                    cmd.env(k, v);
                }
            }
            Err(e) => {
                sink.emit("run.stderr", json!({"runId": rid, "text": format!("scrub: {e}\n")}));
                oc.error = Some(e);
                cleanup(&run_dir, spec.structured);
                return finish(oc);
            }
        }
        if let Some(s) = &session {
            match s.ensure_worker(&env) {
                Ok((addr, token)) => {
                    cmd.env("SCRUB_PY_ADDR", addr).env("SCRUB_PY_TOKEN", token);
                }
                Err(e) => {
                    sink.emit("run.stderr", json!({"runId": rid, "text": format!("scrub: {e}\n")}));
                    oc.error = Some(e);
                    cleanup(&run_dir, spec.structured);
                    return finish(oc);
                }
            }
        }
    }
    if spec.structured {
        cmd.stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped());
    }
    let mem_limit = if env.cfg.run.memory_limit > 0 { Some(env.cfg.run.memory_limit) } else { None };
    let var_snapshot = session.as_ref().map(|s| results::snapshot_vars(s));
    progress(sink.as_ref(), rid, "running", None);
    let t2 = Instant::now();
    let spawned = match proc::spawn(&mut cmd, mem_limit, spec.structured) {
        Ok(s) => s,
        Err(e) => {
            oc.error = Some(format!("cannot start {}: {e}", exe.display()));
            cleanup(&run_dir, spec.structured);
            return finish(oc);
        }
    };
    let proc::Spawned { mut child, tree } = spawned;

    let rec = Arc::new(Mutex::new(Recording::default()));
    let mut io_threads = vec![];
    let mut batch_handle = None;
    let mut tailer = None;
    if spec.structured {
        let (tx, rx) = crossbeam_channel::unbounded::<Chunk>();
        for (is_err, stream) in [(false, child.stdout.take().map(|s| Box::new(s) as Box<dyn std::io::Read + Send>)), (true, child.stderr.take().map(|s| Box::new(s) as Box<dyn std::io::Read + Send>))] {
            let Some(mut stream) = stream else { continue };
            let tx = tx.clone();
            io_threads.push(std::thread::spawn(move || {
                let mut buf = vec![0u8; 32 * 1024];
                while let Ok(n) = stream.read(&mut buf) {
                    if n == 0 {
                        break;
                    }
                    let c = if is_err { Chunk::Err(buf[..n].to_vec()) } else { Chunk::Out(buf[..n].to_vec()) };
                    if tx.send(c).is_err() {
                        break;
                    }
                }
            }));
        }
        drop(tx);
        let (s2, r2, rec2) = (sink.clone(), rid.to_string(), rec.clone());
        batch_handle = Some(std::thread::spawn(move || batcher(rx, s2, r2, rec2)));
        let (s3, r3, rec3) = (sink.clone(), rid.to_string(), rec.clone());
        tailer = Some(Tailer::start(
            events_path.clone(),
            out_dir.clone(),
            Arc::new(move |raw, norm| {
                rec3.lock().unwrap().events.push(raw.to_string());
                if let Some(o) = norm {
                    s3.emit("run.output", json!({"runId": r3, "output": o}));
                }
            }),
        ));
    }

    let timeout = spec.timeout_secs.or(env.cfg.run.timeout_secs).map(Duration::from_secs_f64);
    let mut killed_by_us = false;
    let mut timed_out = false;
    let status = loop {
        match child.try_wait() {
            Ok(Some(s)) => break Some(s),
            Ok(None) => {}
            Err(_) => break None,
        }
        if !killed_by_us {
            if cancel.load(Ordering::SeqCst) {
                tree.kill();
                let _ = child.kill();
                killed_by_us = true;
            } else if timeout.is_some_and(|t| t2.elapsed() > t) {
                tree.kill();
                let _ = child.kill();
                killed_by_us = true;
                timed_out = true;
            }
        }
        std::thread::sleep(Duration::from_millis(3));
    };
    let peak = tree.peak_memory();
    let mem_flag = tree.killed_for_memory();
    // stragglers (grandchildren holding the pipes) die with the tree so the readers can finish
    tree.kill();
    for h in io_threads {
        let _ = h.join();
    }
    let stderr_tail = batch_handle.map(|h| h.join().unwrap_or_default()).unwrap_or_default();
    if let Some(t) = tailer {
        t.finish();
    }
    oc.ms.run = t2.elapsed().as_millis() as u64;
    let code = status.as_ref().map(proc::exit_code);
    oc.exit_code = code;
    oc.ok = code == Some(0) && !killed_by_us;
    if killed_by_us {
        oc.cancelled = !timed_out;
        oc.error = Some(if timed_out { format!("timed out after {} s", timeout.map(|t| t.as_secs()).unwrap_or(0)) } else { "stopped".into() });
    } else if let (false, Some(limit)) = (oc.ok, mem_limit) {
        let near = peak.is_some_and(|p| p as f64 >= limit as f64 * 0.85);
        let oom_text = stderr_tail.contains("bad_alloc") || stderr_tail.to_ascii_lowercase().contains("out of memory");
        if mem_flag || near || oom_text {
            oc.error = Some(format!(
                "memory limit exceeded: the program was stopped at {} (peak {}). Raise [run] memory_limit in scrub.toml or work on less data at once",
                fmt_size(limit),
                peak.map(fmt_size).unwrap_or_else(|| "n/a".into())
            ));
        }
    }
    if !oc.ok && oc.error.is_none() {
        oc.error = Some(match code {
            Some(c) => format!("program exited with code {c}"),
            None => "program ended abnormally".into(),
        });
    }
    if oc.ok {
        commit_session(session.as_deref(), out);
        if let Some(key) = &result_key {
            let r = rec.lock().unwrap();
            let sess = session.as_deref().zip(var_snapshot.as_ref());
            let _ = results::store(&env.cache_dir, key, &r, if spec.structured { Some(out_dir.as_path()) } else { None }, 0, oc.ms.run, sess);
        }
    }
    cleanup(&run_dir, spec.structured);
    finish(oc)
}

/// A successful cell publishes its symbols (what later cells may use).
fn commit_session(session: Option<&Session>, out: &CompileOutput) {
    if let Some(s) = session {
        if let Err(e) = s.save_symbols(&out.symbols) {
            eprintln!("scrub: cannot save session symbols: {e}");
        }
    }
}

pub fn first_error(d: &[Diagnostic]) -> Option<String> {
    d.iter().find(|x| x.severity == Severity::Error).map(|x| format!("{} (line {}, col {})", x.message, x.line, x.col))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn done_json_shape() {
        let mut o = Outcome::new();
        o.ok = true;
        o.exit_code = Some(0);
        o.cache_compile = "hit";
        o.cache_data = "none";
        o.cache_results = Some("hit");
        o.ms = Timings { compile: 3, ingest: 0, run: 5, total: 9 };
        let j = o.done_json("r1");
        assert_eq!(j["runId"], "r1");
        assert_eq!(j["cache"]["results"], "hit");
        assert_eq!(j["cache"]["compile"], "hit");
        assert_eq!(j["ms"]["total"], 9);
        assert!(j.get("error").is_none());
        let mut f = Outcome::new();
        f.error = Some("compile failed".into());
        let j = f.done_json("r2");
        assert_eq!(j["ok"], false);
        assert_eq!(j["exitCode"], Json::Null);
        assert_eq!(j["error"], "compile failed");
        assert!(j["cache"].get("results").is_none());
    }
}
