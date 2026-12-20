//! Command line interface of the `scrub` binary.

use crate::compile::{self, BuildReq};
use crate::config::Optimize;
use crate::data::{self, IngestReq};
use crate::env::Env;
use crate::events::Sink;
use crate::notebook;
use crate::run::{self, RunSpec, Source};
use crate::serve;
use crate::session::Sessions;
use crate::toolchain;
use crate::util::path_str;
use clap::{Parser, Subcommand};
use scrub_lang::{Diagnostic, Mode, Severity};
use serde_json::{Value as Json, json};
use std::io::Write;
use std::path::{Path, PathBuf};
use std::sync::Arc;
use std::sync::atomic::AtomicBool;

#[derive(Parser)]
#[command(name = "scrub", version, about = "Scrub: plain-English data scripting that compiles to C++")]
struct Cli {
    #[command(subcommand)]
    cmd: Cmd,
}

#[derive(Subcommand)]
enum Cmd {
    /// Compile and run a .scrub script (or every code cell of a .scrubnb notebook)
    Run {
        file: PathBuf,
        #[arg(long)]
        debug: bool,
        /// fast (-O1) or max (-O3 -march=native)
        #[arg(long, value_parser = ["fast", "max"])]
        opt: Option<String>,
        #[arg(long)]
        cwd: Option<PathBuf>,
    },
    /// Compile to an executable without running it
    Build {
        file: PathBuf,
        #[arg(short, long)]
        out: PathBuf,
        #[arg(long)]
        debug: bool,
        #[arg(long, value_parser = ["fast", "max"])]
        opt: Option<String>,
        #[arg(long)]
        cwd: Option<PathBuf>,
    },
    /// Parse and type check only
    Check {
        file: PathBuf,
        #[arg(long)]
        json: bool,
    },
    /// Format a source file
    Fmt {
        file: PathBuf,
        #[arg(long)]
        write: bool,
    },
    /// Add the `;` that old sources lack (reads stdin when no file is given)
    #[command(hide = true)]
    DevSemi {
        file: Option<PathBuf>,
        #[arg(long)]
        write: bool,
    },
    /// JSON-RPC sidecar for the app (NDJSON on stdin/stdout)
    Serve,
    /// Share folders with paired devices from this machine (headless; the desktop app can do this too)
    Host {
        /// Folder to share (repeat for several)
        #[arg(long = "root", required = true)]
        roots: Vec<PathBuf>,
        /// lan = reachable from the network, local = this machine only
        #[arg(long, default_value = "lan", value_parser = ["lan", "local"])]
        bind: String,
        #[arg(long)]
        port: Option<u16>,
        /// Name shown on devices
        #[arg(long)]
        name: Option<String>,
        /// Role of the first pairing link
        #[arg(long, default_value = "control", value_parser = ["control", "view"])]
        role: String,
        /// Do not print a pairing link at start
        #[arg(long)]
        no_pair: bool,
    },
    /// Model Context Protocol server on stdin/stdout, for AI assistants (docs/user/mcp.md)
    Mcp {
        /// Folder the assistant may work in (default: the current folder)
        #[arg(long)]
        root: Option<PathBuf>,
        /// Work on a Scrub host as a paired device: a pairing link (scrub://pair?...) or the name of a saved host
        #[arg(long)]
        connect: Option<String>,
        /// Name this device shows on the host
        #[arg(long, default_value = "Scrub MCP")]
        device_name: String,
    },
    /// Function catalog
    Catalog {
        #[command(subcommand)]
        cmd: CatalogCmd,
    },
    /// Dataset tools (scrub-data)
    Data {
        #[command(subcommand)]
        cmd: DataCmd,
    },
    /// C++ toolchain
    Toolchain {
        #[command(subcommand)]
        cmd: ToolchainCmd,
    },
    /// Print version and environment
    Version,
    /// Compile and run raw C++ through the same toolchain/cache/run machinery (development aid)
    #[command(hide = true)]
    DevCpp {
        file: PathBuf,
        #[arg(long)]
        debug: bool,
        #[arg(long, value_parser = ["fast", "max"])]
        opt: Option<String>,
        #[arg(long)]
        cwd: Option<PathBuf>,
        /// capture output and print the run events as NDJSON instead of inheriting stdio
        #[arg(long)]
        events: bool,
    },
}

#[derive(Subcommand)]
enum CatalogCmd {
    /// Write catalog.json
    Export {
        #[arg(long)]
        out: Option<PathBuf>,
    },
    /// Validate the catalog (names, aliases, summaries)
    Check,
}

#[derive(Subcommand)]
enum DataCmd {
    /// Print the schema of a dataset
    Probe {
        path: PathBuf,
        #[arg(long)]
        map: Option<PathBuf>,
    },
    /// Convert into the columnar cache and print the cache entry
    Ingest {
        path: PathBuf,
        #[arg(long)]
        map: Option<PathBuf>,
        /// comma separated projection (mapped names)
        #[arg(long)]
        columns: Option<String>,
        #[arg(long)]
        tz: Option<String>,
    },
    /// First rows, raw and mapped
    Excerpt {
        path: PathBuf,
        #[arg(long)]
        map: Option<PathBuf>,
        #[arg(long, default_value_t = 40)]
        rows: usize,
    },
    /// Starter .scrubmap text
    Draft { path: PathBuf },
    /// Columnar cache directory -> CSV
    Tocsv { dir: PathBuf, out: PathBuf },
    /// Columnar cache directory -> Parquet
    Toparquet { dir: PathBuf, out: PathBuf },
    /// Cache key of a dataset
    Key {
        path: PathBuf,
        #[arg(long)]
        map: Option<PathBuf>,
    },
}

#[derive(Subcommand)]
enum ToolchainCmd {
    Status,
    /// Download the pinned Zig compiler into the cache
    Install,
}

// ---------------------------------------------------------------------------------------------------------------

/// Human output for CLI runs: compile diagnostics and slow-compile notes on stderr.
struct CliSink;

impl Sink for CliSink {
    fn emit(&self, event: &str, params: Json) {
        match event {
            "run.diagnostic" => {
                if let Some(arr) = params.get("diagnostics").and_then(|d| d.as_array()) {
                    let file = CURRENT_FILE.lock().unwrap().clone();
                    for d in arr {
                        if let Ok(d) = serde_json::from_value::<Diagnostic>(d.clone()) {
                            eprintln!("{}", format_diag(&file, &d));
                        }
                    }
                }
            }
            "run.progress" => {
                if let Some(m) = params.get("message").and_then(|m| m.as_str()) {
                    eprintln!("scrub: {m}");
                }
            }
            "run.stderr" => {
                // compiler output of a failed C++ build / scrub messages
                eprint!("{}", params.get("text").and_then(|t| t.as_str()).unwrap_or(""));
            }
            _ => {}
        }
    }
}

/// `--events`: print every event as one JSON line on stdout.
struct JsonSink;
impl Sink for JsonSink {
    fn emit(&self, event: &str, params: Json) {
        let mut l = std::io::stdout().lock();
        let _ = writeln!(l, "{}", json!({"event": event, "params": params}));
    }
}

static CURRENT_FILE: std::sync::Mutex<String> = std::sync::Mutex::new(String::new());

pub fn format_diag(file: &str, d: &Diagnostic) -> String {
    let sev = match d.severity {
        Severity::Error => "error",
        Severity::Warning => "warning",
        Severity::Info => "info",
    };
    let mut s = format!("{file}:{}:{}: {sev}[{}]: {}", d.line, d.col, d.code, d.message);
    if let Some(h) = &d.hint {
        s.push_str(&format!("\n  hint: {h}"));
    }
    s
}

fn opt_of(s: &Option<String>) -> Option<Optimize> {
    s.as_deref().and_then(Optimize::parse)
}

fn read_source(file: &Path) -> Result<String, String> {
    std::fs::read_to_string(file).map(|t| t.trim_start_matches('\u{feff}').to_string()).map_err(|e| format!("{}: {e}", file.display()))
}

fn is_notebook(p: &Path) -> bool {
    p.extension().is_some_and(|e| e.eq_ignore_ascii_case("scrubnb"))
}

fn cmd_run(file: PathBuf, debug: bool, opt: Option<String>, cwd: Option<PathBuf>) -> i32 {
    let text = match read_source(&file) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scrub: {e}");
            return 2;
        }
    };
    *CURRENT_FILE.lock().unwrap() = path_str(&file);
    let sink: Arc<dyn Sink> = Arc::new(CliSink);
    let sessions = Sessions::default();
    let cancel = AtomicBool::new(false);
    let mk = |text: String, source: Source, session: Option<String>| {
        let mut spec = RunSpec::new("cli", text, source);
        spec.path = Some(file.clone());
        spec.structured = false;
        spec.debug = debug.then_some(true);
        spec.optimize = opt_of(&opt);
        spec.cwd = cwd.clone();
        spec.session = session;
        spec
    };
    if is_notebook(&file) {
        let cells = match notebook::parse(&text) {
            Ok(c) => c,
            Err(e) => {
                eprintln!("scrub: {}: {e}", file.display());
                return 2;
            }
        };
        let sid = format!("cli-{}", std::process::id());
        let mut code = 0;
        for (i, c) in cells.iter().enumerate().filter(|(_, c)| c.code) {
            let spec = mk(c.text.clone(), Source::Scrub { mode: Mode::Cell }, Some(sid.clone()));
            let o = run::execute(&sessions, &spec, &sink, &cancel);
            if !o.ok {
                eprintln!("scrub: cell {} failed: {}", i + 1, o.error.unwrap_or_default());
                code = o.exit_code.filter(|c| *c != 0).unwrap_or(1);
                break;
            }
        }
        let env = Env::new(Some(&file), None, cwd.as_deref());
        sessions.close(&env.cache_dir, &sid);
        return code;
    }
    let spec = mk(text, Source::Scrub { mode: Mode::Script }, None);
    let o = run::execute(&sessions, &spec, &sink, &cancel);
    finish_cli(o)
}

fn finish_cli(o: run::Outcome) -> i32 {
    if o.ok {
        return 0;
    }
    if let Some(e) = &o.error {
        // compile errors were already printed as diagnostics
        if o.exit_code.is_some() || o.diagnostics.is_empty() {
            eprintln!("scrub: {e}");
        }
    }
    o.exit_code.filter(|c| *c != 0).unwrap_or(1)
}

fn cmd_build(file: PathBuf, out: PathBuf, debug: bool, opt: Option<String>, cwd: Option<PathBuf>) -> i32 {
    let text = match read_source(&file) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scrub: {e}");
            return 2;
        }
    };
    let env = Env::new(Some(&file), None, cwd.as_deref());
    let name = compile::display_name(Some(&file), "untitled.scrub");
    let cancel = AtomicBool::new(false);
    let mut note = |m: Option<String>| {
        if let Some(m) = m {
            eprintln!("scrub: {m}");
        }
    };
    let b = compile::build(
        &env,
        &BuildReq { source: &text, name: &name, mode: Mode::Script, session: None, debug: debug || env.cfg.run.debug, optimize: opt_of(&opt).unwrap_or(env.cfg.run.optimize) },
        &cancel,
        &mut note,
    );
    for d in &b.diagnostics {
        eprintln!("{}", format_diag(&path_str(&file), d));
    }
    if !b.ok {
        if !b.raw_output.trim().is_empty() {
            eprint!("{}", b.raw_output);
        }
        return 1;
    }
    let exe = b.exe.expect("exe");
    if let Some(p) = out.parent().filter(|p| !p.as_os_str().is_empty()) {
        let _ = std::fs::create_dir_all(p);
    }
    if let Err(e) = std::fs::copy(&exe, &out) {
        eprintln!("scrub: cannot write {}: {e}", out.display());
        return 2;
    }
    eprintln!("built {} ({})", out.display(), if b.cache_hit { "compile cache hit" } else { "compiled" });
    0
}

fn cmd_check(file: PathBuf, as_json: bool) -> i32 {
    let text = match read_source(&file) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scrub: {e}");
            return 2;
        }
    };
    let env = Env::new(Some(&file), None, None);
    let name = compile::display_name(Some(&file), "untitled.scrub");
    let diags = if is_notebook(&file) {
        // check every code cell as a cell in one fresh session state (no cross-cell symbols without running them)
        let mut all = vec![];
        match notebook::parse(&text) {
            Ok(cells) => {
                for c in cells.iter().filter(|c| c.code) {
                    all.extend(compile::diagnose(&env, &BuildReq { source: &c.text, name: &name, mode: Mode::Cell, session: None, debug: false, optimize: Optimize::Fast }));
                }
            }
            Err(e) => {
                eprintln!("scrub: {e}");
                return 2;
            }
        }
        all
    } else {
        compile::diagnose(&env, &BuildReq { source: &text, name: &name, mode: Mode::Script, session: None, debug: false, optimize: Optimize::Fast })
    };
    let errors = diags.iter().filter(|d| d.severity == Severity::Error).count();
    if as_json {
        println!("{}", json!({"ok": errors == 0, "diagnostics": diags}));
    } else {
        for d in &diags {
            println!("{}", format_diag(&path_str(&file), d));
        }
        if diags.is_empty() {
            println!("{}: ok", file.display());
        }
    }
    if errors > 0 { 1 } else { 0 }
}

fn cmd_dev_semi(file: Option<PathBuf>, write: bool) -> i32 {
    use std::io::Read;
    let (name, text) = match &file {
        Some(f) => match read_source(f) {
            Ok(t) => (path_str(f), t),
            Err(e) => {
                eprintln!("scrub: {e}");
                return 2;
            }
        },
        None => {
            let mut t = String::new();
            if std::io::stdin().read_to_string(&mut t).is_err() {
                return 2;
            }
            ("<stdin>".to_string(), t)
        }
    };
    match scrub_lang::add_semicolons(&text) {
        Ok(out) => {
            match (&file, write) {
                (Some(f), true) => {
                    if out != text && std::fs::write(f, &out).is_err() {
                        return 2;
                    }
                }
                _ => print!("{out}"),
            }
            0
        }
        Err(diags) => {
            for d in &diags {
                eprintln!("{}", format_diag(&name, d));
            }
            1
        }
    }
}

fn cmd_fmt(file: PathBuf, write: bool) -> i32 {
    let text = match read_source(&file) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scrub: {e}");
            return 2;
        }
    };
    match scrub_lang::format_source(&text) {
        Ok(out) => {
            if write {
                if out != text {
                    if let Err(e) = std::fs::write(&file, &out) {
                        eprintln!("scrub: {}: {e}", file.display());
                        return 2;
                    }
                    eprintln!("formatted {}", file.display());
                }
            } else {
                print!("{out}");
            }
            0
        }
        Err(diags) => {
            for d in &diags {
                eprintln!("{}", format_diag(&path_str(&file), d));
            }
            1
        }
    }
}

fn cmd_catalog(cmd: CatalogCmd) -> i32 {
    let env = Env::new(None, None, None);
    let Some(home) = env.home.clone() else {
        eprintln!("scrub: SCRUB_HOME not found (directory with runtime/ and stdlib/)");
        return 2;
    };
    let stdlib = home.join("stdlib");
    match cmd {
        CatalogCmd::Export { out } => {
            let out = out.unwrap_or_else(|| env.cache_dir.join("catalog.json"));
            match crate::catalog::export_to(&stdlib, &out) {
                Ok(j) => {
                    println!("{j}");
                    0
                }
                Err(e) => {
                    eprintln!("scrub: {e}");
                    1
                }
            }
        }
        CatalogCmd::Check => {
            let problems = crate::catalog::check_text(&crate::catalog::export_text(&stdlib));
            if problems.is_empty() {
                let (f, c) = crate::catalog::counts(&stdlib);
                println!("catalog ok: {f} functions, {c} constants");
                0
            } else {
                for p in &problems {
                    eprintln!("catalog: {p}");
                }
                1
            }
        }
    }
}

fn data_err(e: String) -> i32 {
    eprintln!("scrub: {e}");
    1
}

fn load_map(env: &Env, path: &Path, map: Option<&Path>) -> Result<data::MapHandle, String> {
    data::load_mapping(path, map, Some(&env.project_dir))
}

fn cmd_data(cmd: DataCmd) -> i32 {
    let env = Env::new(None, None, None);
    match cmd {
        DataCmd::Probe { path, map } => {
            let r = load_map(&env, &path, map.as_deref()).and_then(|m| data::probe(&path, &m));
            match r {
                Ok(s) => {
                    println!(
                        "{}",
                        serde_json::to_string_pretty(&json!({
                            "rows": s.rows, "primaryTime": s.primary_time, "warnings": s.warnings,
                            "columns": s.columns.iter().map(|c| json!({"name": c.name, "dtype": c.dtype, "source": c.source})).collect::<Vec<_>>(),
                        }))
                        .unwrap()
                    );
                    0
                }
                Err(e) => data_err(e),
            }
        }
        DataCmd::Ingest { path, map, columns, tz } => {
            let cols: Vec<String> = columns.map(|c| c.split(',').map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect()).unwrap_or_default();
            let r = load_map(&env, &path, map.as_deref()).and_then(|m| data::ingest(&path, &m, &IngestReq { cache_dir: env.cache_dir.clone(), columns: cols, tz }));
            match r {
                Ok(i) => {
                    println!("{}", serde_json::to_string_pretty(&json!({"dir": path_str(&i.dir), "rows": i.rows, "hit": i.hit, "key": i.key})).unwrap());
                    0
                }
                Err(e) => data_err(e),
            }
        }
        DataCmd::Excerpt { path, map, rows } => {
            let r = load_map(&env, &path, map.as_deref()).and_then(|m| data::excerpt(&path, Some(&m), rows));
            match r {
                Ok(j) => {
                    println!("{}", serde_json::to_string_pretty(&j).unwrap());
                    0
                }
                Err(e) => data_err(e),
            }
        }
        DataCmd::Draft { path } => match data::draft(&path) {
            Ok(t) => {
                print!("{t}");
                0
            }
            Err(e) => data_err(e),
        },
        DataCmd::Tocsv { dir, out } => match data::scol_to_csv(&dir, &out) {
            Ok(()) => 0,
            Err(e) => data_err(e),
        },
        DataCmd::Toparquet { dir, out } => match data::scol_to_parquet(&dir, &out) {
            Ok(()) => 0,
            Err(e) => data_err(e),
        },
        DataCmd::Key { path, map } => match load_map(&env, &path, map.as_deref()).and_then(|m| data::cache_key(&path, &m)) {
            Ok(k) => {
                println!("{k}");
                0
            }
            Err(e) => data_err(e),
        },
    }
}

fn cmd_toolchain(cmd: ToolchainCmd) -> i32 {
    let env = Env::new(None, None, None);
    match cmd {
        ToolchainCmd::Status => {
            println!("{}", serde_json::to_string_pretty(&toolchain::status_json(&env.cfg)).unwrap());
            0
        }
        ToolchainCmd::Install => {
            let mut last_line = std::time::Instant::now() - std::time::Duration::from_secs(1);
            let mut prog = |phase: &str, done: u64, total: Option<u64>| {
                if last_line.elapsed() < std::time::Duration::from_millis(500) && total != Some(done) {
                    return;
                }
                last_line = std::time::Instant::now();
                match total {
                    Some(t) if t > 0 => eprintln!("{phase}: {done}/{t} ({}%)", done * 100 / t),
                    _ => eprintln!("{phase}: {done}"),
                }
            };
            match toolchain::install_zig(&env.cache_dir, &env.cfg.toolchain.zig_version, &mut prog) {
                Ok(p) => {
                    println!("{}", p.display());
                    0
                }
                Err(e) => {
                    eprintln!("scrub: {e}");
                    1
                }
            }
        }
    }
}

fn cmd_version() -> i32 {
    let env = Env::new(None, None, None);
    println!("scrub {}", env!("CARGO_PKG_VERSION"));
    println!("home:      {}", env.home.as_ref().map(|h| path_str(h)).unwrap_or_else(|| "not found".into()));
    println!("config:    {}", path_str(&crate::paths::config_dir()));
    println!("cache:     {}", path_str(&env.cache_dir));
    match toolchain::detect(&env.cfg) {
        Some(t) => println!("toolchain: {} {} ({})", t.kind.as_str(), t.version, t.path.display()),
        None => println!("toolchain: none (run `scrub toolchain install`)"),
    }
    println!("datasets:  {}", if data::available() { "enabled" } else { "not linked" });
    0
}

fn cmd_dev_cpp(file: PathBuf, debug: bool, opt: Option<String>, cwd: Option<PathBuf>, events: bool) -> i32 {
    let text = match read_source(&file) {
        Ok(t) => t,
        Err(e) => {
            eprintln!("scrub: {e}");
            return 2;
        }
    };
    let sink: Arc<dyn Sink> = if events { Arc::new(JsonSink) } else { Arc::new(CliSink) };
    let mut spec = RunSpec::new("dev-cpp", text, Source::Cpp { deterministic: false, datasets: vec![] });
    spec.path = Some(file);
    spec.structured = events;
    spec.debug = debug.then_some(true);
    spec.optimize = opt_of(&opt);
    spec.cwd = cwd;
    let o = run::execute(&Sessions::default(), &spec, &sink, &AtomicBool::new(false));
    if events {
        sink.emit("run.done", o.done_json("dev-cpp"));
    }
    finish_cli(o)
}

pub fn main_with_args() -> i32 {
    let cli = match Cli::try_parse() {
        Ok(c) => c,
        Err(e) => {
            let code = if e.use_stderr() { 2 } else { 0 };
            let _ = e.print();
            return code;
        }
    };
    match cli.cmd {
        Cmd::Run { file, debug, opt, cwd } => cmd_run(file, debug, opt, cwd),
        Cmd::Build { file, out, debug, opt, cwd } => cmd_build(file, out, debug, opt, cwd),
        Cmd::Check { file, json } => cmd_check(file, json),
        Cmd::Fmt { file, write } => cmd_fmt(file, write),
        Cmd::DevSemi { file, write } => cmd_dev_semi(file, write),
        Cmd::Serve => serve::serve_stdio(),
        Cmd::Host { roots, bind, port, name, role, no_pair } => crate::hostcli::run_host(crate::hostcli::HostArgs { roots, bind, port, name, role, no_pair }),
        Cmd::Mcp { root, connect, device_name } => crate::mcp::serve_mcp(crate::mcp::McpOpts { root, connect, device_name }),
        Cmd::Catalog { cmd } => cmd_catalog(cmd),
        Cmd::Data { cmd } => cmd_data(cmd),
        Cmd::Toolchain { cmd } => cmd_toolchain(cmd),
        Cmd::Version => cmd_version(),
        Cmd::DevCpp { file, debug, opt, cwd, events } => cmd_dev_cpp(file, debug, opt, cwd, events),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn diag_formatting() {
        let d = Diagnostic { line: 3, col: 7, end_line: 3, end_col: 9, severity: Severity::Error, code: "E_TYPE".into(), message: "bad".into(), hint: Some("try x".into()) };
        assert_eq!(format_diag("a.scrub", &d), "a.scrub:3:7: error[E_TYPE]: bad\n  hint: try x");
    }
}
