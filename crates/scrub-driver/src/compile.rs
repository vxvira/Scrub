//! Compile pipeline: Scrub -> C++ (scrub-lang) -> executable (managed toolchain), with the content-addressed
//! compile cache under `<cache>/bin/<hash>/` and mapping of compiler errors back to Scrub diagnostics.

use crate::cache;
use crate::config::Optimize;
use crate::cppdiag;
use crate::data;
use crate::env::Env;
use crate::proc;
use crate::python;
use crate::toolchain::{self, BuildOpts};
use crate::util::nonce;
use scrub_lang::{ColumnSchema, CompileOutput, CompileRequest, DatasetSchema, Diagnostic, Mode, PyFunc, Resolver, SessionSymbols, Severity};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::atomic::AtomicBool;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

// ---------------------------------------------------------------------------------------------------------------
// resolver handed to the compiler

pub struct DriverResolver<'a> {
    pub env: &'a Env,
}

type ProbeMemo = HashMap<String, (String, DatasetSchema)>;
static PROBE_MEMO: Mutex<Option<ProbeMemo>> = Mutex::new(None);

fn stamp(p: &Path) -> String {
    match std::fs::metadata(p) {
        Ok(m) => {
            let mt = m.modified().ok().and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map(|d| d.as_nanos()).unwrap_or(0);
            format!("{}:{}", m.len(), mt)
        }
        Err(_) => "-".into(),
    }
}

pub fn to_dataset_schema(s: &data::SchemaInfo) -> DatasetSchema {
    DatasetSchema {
        columns: s.columns.iter().map(|c| ColumnSchema { name: c.name.clone(), dtype: c.dtype.clone() }).collect(),
        primary_time: s.primary_time.clone(),
        rows: s.rows,
    }
}

impl Resolver for DriverResolver<'_> {
    fn dataset_schema(&self, path: &str, using: Option<&str>, tz: Option<&str>, roll: Option<&str>, book: Option<&str>) -> Result<DatasetSchema, String> {
        if let Some(b) = book {
            return crate::bookload::probe(self.env, path, b).map(|i| to_dataset_schema(&i));
        }
        if let Some(r) = roll {
            return crate::rollover::probe(self.env, path, using, r).map(|i| to_dataset_schema(&i));
        }
        let data_path = self.env.resolve_path(path);
        if !data_path.is_file() {
            return Err(format!("dataset file not found: {}", data_path.display()));
        }
        let explicit = using.map(|u| self.env.resolve_mapping(u, &data_path));
        let m = data::load_mapping(&data_path, explicit.as_deref(), Some(&self.env.project_dir))?;
        // diagnose runs on every keystroke: probing is memoized on the file stamps and the effective mapping
        let key = format!("{}|{}|{}", data_path.display(), m.fingerprint(), tz.unwrap_or(""));
        let st = format!("{}|{}", stamp(&data_path), m.source_path().map(stamp).unwrap_or_default());
        if let Some(memo) = PROBE_MEMO.lock().unwrap().as_ref() {
            if let Some((s, v)) = memo.get(&key) {
                if *s == st {
                    return Ok(v.clone());
                }
            }
        }
        let info = data::probe(&data_path, &m)?;
        let schema = to_dataset_schema(&info);
        PROBE_MEMO.lock().unwrap().get_or_insert_with(Default::default).insert(key, (st, schema.clone()));
        Ok(schema)
    }

    fn python_describe(&self, target: &str, is_module: bool) -> Result<Vec<PyFunc>, String> {
        python::describe(&self.env.cfg.python, self.env.home.as_deref(), &self.env.cwd, target, is_module)
    }

    fn chart_takes(&self, chart_type: &str) -> Option<Vec<String>> {
        crate::charts::takes_for(self.env.home.as_deref(), Some(&self.env.project_dir), chart_type)
    }

    fn chart_optional(&self, chart_type: &str) -> Vec<String> {
        crate::charts::optional_for(self.env.home.as_deref(), Some(&self.env.project_dir), chart_type)
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C++ build

pub struct CppBuild {
    pub ok: bool,
    pub exe: Option<PathBuf>,
    pub dir: Option<PathBuf>,
    pub hit: bool,
    pub hash: String,
    pub diagnostics: Vec<Diagnostic>,
    /// raw compiler output of a failed build (kept for the Output panel)
    pub raw_output: String,
    pub cancelled: bool,
}

fn fail(msg: &str, code: &str) -> CppBuild {
    CppBuild {
        ok: false,
        exe: None,
        dir: None,
        hit: false,
        hash: String::new(),
        diagnostics: vec![Diagnostic { line: 1, col: 1, end_line: 1, end_col: 2, severity: Severity::Error, code: code.into(), message: msg.into(), hint: None }],
        raw_output: String::new(),
        cancelled: false,
    }
}

static KEY_LOCKS: Mutex<Option<HashMap<String, Arc<Mutex<()>>>>> = Mutex::new(None);

fn key_lock(key: &str) -> Arc<Mutex<()>> {
    KEY_LOCKS.lock().unwrap().get_or_insert_with(Default::default).entry(key.to_string()).or_default().clone()
}

pub fn exe_name() -> &'static str {
    if cfg!(windows) { "prog.exe" } else { "prog" }
}

/// Cache key for one build (see task: cpp + compiler id/version + flags + runtime stamp; CPU id for -march=native).
pub fn build_key(cpp: &str, tc_id: &str, flags: &[String], runtime_stamp: &str, optimize: Optimize) -> String {
    let mut h = blake3::Hasher::new();
    h.update(cpp.as_bytes());
    h.update(&[0]);
    h.update(tc_id.as_bytes());
    h.update(&[0]);
    h.update(flags.join("\u{1}").as_bytes());
    h.update(&[0]);
    h.update(runtime_stamp.as_bytes());
    if optimize == Optimize::Max {
        h.update(&[0]);
        h.update(cache::cpu_id().as_bytes());
    }
    h.finalize().to_hex()[..24].to_string()
}

/// `scrub_name`/`scrub_source`: the `.scrub` file name used in `#line` directives and its text, so compiler errors can
/// be mapped back; both empty for raw C++ (`dev-cpp`).
#[allow(clippy::too_many_arguments)]
pub fn build_cpp(
    env: &Env,
    cpp: &str,
    link_flags: &[String],
    opts: &BuildOpts,
    scrub_name: &str,
    scrub_source: &str,
    cancel: &AtomicBool,
    progress: &mut dyn FnMut(Option<String>),
) -> CppBuild {
    let Some(tc) = toolchain::detect(&env.cfg) else {
        return fail("no C++ compiler found. Run `scrub toolchain install` (downloads a pinned Zig) or set [toolchain] cxx in scrub.toml", "E_NO_TOOLCHAIN");
    };
    let Some(home) = env.home.clone() else {
        return fail("SCRUB_HOME not found: cannot locate runtime/include (set SCRUB_HOME to the directory containing runtime/ and stdlib/)", "E_NO_HOME");
    };
    let include = crate::paths::runtime_include(&home);
    let flags = toolchain::stable_flags(&tc, opts, link_flags);
    let key = build_key(cpp, &tc.id(), &flags, &cache::runtime_stamp(&home), opts.optimize);
    let bin_root = env.cache_dir.join("bin");
    let dir = bin_root.join(&key);
    let exe = dir.join(exe_name());
    let use_cache = env.cfg.cache.enabled && env.cfg.cache.compile;
    if use_cache && exe.is_file() {
        cache::touch(&dir);
        return CppBuild { ok: true, exe: Some(exe), dir: Some(dir), hit: true, hash: key, diagnostics: vec![], raw_output: String::new(), cancelled: false };
    }
    // one compile per key at a time; the second waiter finds the finished entry
    let lock = key_lock(&key);
    let _guard = lock.lock().unwrap();
    if use_cache && exe.is_file() {
        cache::touch(&dir);
        return CppBuild { ok: true, exe: Some(exe), dir: Some(dir), hit: true, hash: key, diagnostics: vec![], raw_output: String::new(), cancelled: false };
    }
    if let Err(e) = std::fs::create_dir_all(&bin_root) {
        return fail(&format!("cannot create cache dir {}: {e}", bin_root.display()), "E_CACHE");
    }
    let tmp = bin_root.join(format!(".tmp-{}", nonce()));
    if let Err(e) = std::fs::create_dir_all(&tmp) {
        return fail(&format!("cannot create {}: {e}", tmp.display()), "E_CACHE");
    }
    let cpp_path = tmp.join("prog.cpp");
    let exe_tmp = tmp.join(exe_name());
    if let Err(e) = std::fs::write(&cpp_path, cpp) {
        let _ = std::fs::remove_dir_all(&tmp);
        return fail(&format!("cannot write {}: {e}", cpp_path.display()), "E_CACHE");
    }
    let mut cmd: Command = toolchain::compile_command(&tc, &cpp_path, &exe_tmp, &include, opts, link_flags);
    cmd.current_dir(&tmp);
    if tc.kind == toolchain::Kind::Zig {
        // a stable local cache: otherwise every temp dir starts a cold one
        cmd.env("ZIG_LOCAL_CACHE_DIR", env.cache_dir.join("toolchain").join("zig-local"));
    }
    let started = Instant::now();
    let mut next_note = Duration::from_secs(10);
    let cap = proc::run_captured(cmd, Some(cancel), None, |el| {
        if el >= next_note {
            let msg = if next_note == Duration::from_secs(10) {
                "first-time toolchain setup, this can take several minutes".to_string()
            } else {
                format!("still compiling ({} s)", el.as_secs())
            };
            next_note = el + Duration::from_secs(30);
            progress(Some(msg));
        }
    });
    let _ = started;
    let cap = match cap {
        Ok(c) => c,
        Err(e) => {
            let _ = std::fs::remove_dir_all(&tmp);
            return fail(&format!("cannot run the C++ compiler {}: {e}", tc.path.display()), "E_CPP_INTERNAL");
        }
    };
    if cap.killed {
        let _ = std::fs::remove_dir_all(&tmp);
        let mut b = fail("build cancelled", "E_CANCELLED");
        b.cancelled = true;
        return b;
    }
    let output = format!("{}{}", cap.stderr, cap.stdout);
    let success = cap.status.is_some_and(|s| s.success()) && exe_tmp.is_file();
    if !success {
        let _ = std::fs::remove_dir_all(&tmp);
        let raw = cppdiag::parse_compiler_output(&output);
        let mapped = cppdiag::map_diagnostics(&raw, scrub_name, scrub_source);
        let mut diags = mapped.diagnostics;
        if !diags.iter().any(|d| d.severity == Severity::Error) {
            diags.push(cppdiag::generic_failure(&output, cap.status.and_then(|s| s.code())));
        }
        return CppBuild { ok: false, exe: None, dir: None, hit: false, hash: key, diagnostics: diags, raw_output: output, cancelled: false };
    }
    let _ = std::fs::write(
        tmp.join("meta.json"),
        serde_json::json!({"compiler": tc.id(), "flags": flags, "created": crate::util::now_ms(), "name": scrub_name}).to_string(),
    );
    cache::touch(&tmp);
    // publish atomically; if an older (or racing) entry exists, replace it only when we forced a rebuild
    if dir.exists() {
        if exe.is_file() && use_cache {
            let _ = std::fs::remove_dir_all(&tmp);
            return CppBuild { ok: true, exe: Some(exe), dir: Some(dir), hit: true, hash: key, diagnostics: vec![], raw_output: String::new(), cancelled: false };
        }
        let _ = std::fs::remove_dir_all(&dir);
    }
    if let Err(e) = std::fs::rename(&tmp, &dir) {
        // the loser of a cross-process race: use the winner's entry when it is complete
        if exe.is_file() {
            let _ = std::fs::remove_dir_all(&tmp);
        } else {
            let _ = std::fs::remove_dir_all(&tmp);
            return fail(&format!("cannot publish build: {e}"), "E_CACHE");
        }
    }
    cache::evict_soon(env.cache_dir.clone(), env.cfg.cache.max_size);
    CppBuild { ok: true, exe: Some(exe), dir: Some(dir), hit: false, hash: key, diagnostics: vec![], raw_output: String::new(), cancelled: false }
}

// ---------------------------------------------------------------------------------------------------------------
// full Scrub build

pub struct BuildReq<'a> {
    pub source: &'a str,
    /// name used in `#line` directives (file name of the script)
    pub name: &'a str,
    pub mode: Mode,
    pub session: Option<&'a SessionSymbols>,
    pub debug: bool,
    pub optimize: Optimize,
}

pub struct Built {
    pub ok: bool,
    pub out: CompileOutput,
    pub diagnostics: Vec<Diagnostic>,
    pub exe: Option<PathBuf>,
    pub cpp_hash: String,
    pub cache_hit: bool,
    pub raw_output: String,
    pub cancelled: bool,
    pub frontend_ms: u64,
}

pub fn compile_request<'a>(env: &'a Env, req: &'a BuildReq, resolver: &'a DriverResolver<'a>) -> CompileRequest<'a> {
    let _ = env;
    CompileRequest { source: req.source, file_name: req.name, mode: req.mode, session: req.session, resolver, debug: req.debug }
}

/// Frontend only: diagnostics for the editor.
pub fn diagnose(env: &Env, req: &BuildReq) -> Vec<Diagnostic> {
    let resolver = DriverResolver { env };
    scrub_lang::diagnose(&compile_request(env, req, &resolver))
}

pub fn build(env: &Env, req: &BuildReq, cancel: &AtomicBool, progress: &mut dyn FnMut(Option<String>)) -> Built {
    let t0 = Instant::now();
    let resolver = DriverResolver { env };
    let out = scrub_lang::compile(&compile_request(env, req, &resolver));
    let frontend_ms = t0.elapsed().as_millis() as u64;
    if !out.ok {
        let diagnostics = out.diagnostics.clone();
        return Built { ok: false, out, diagnostics, exe: None, cpp_hash: String::new(), cache_hit: false, raw_output: String::new(), cancelled: false, frontend_ms };
    }
    let opts = BuildOpts { optimize: req.optimize, debug: req.debug };
    let b = build_cpp(env, &out.cpp, &out.link_flags, &opts, req.name, req.source, cancel, progress);
    // keep compiler warnings from the frontend next to a successful build
    let mut diagnostics = out.diagnostics.clone();
    diagnostics.extend(b.diagnostics.clone());
    Built { ok: b.ok, out, diagnostics, exe: b.exe, cpp_hash: b.hash, cache_hit: b.hit, raw_output: b.raw_output, cancelled: b.cancelled, frontend_ms }
}

pub fn display_name(path: Option<&Path>, fallback: &str) -> String {
    path.and_then(|p| p.file_name()).map(|n| n.to_string_lossy().into_owned()).unwrap_or_else(|| fallback.to_string())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn build_key_depends_on_everything_that_matters() {
        let f = vec!["-O1".to_string()];
        let a = build_key("int main(){}", "zig-0.17.1", &f, "stamp", Optimize::Fast);
        assert_eq!(a, build_key("int main(){}", "zig-0.17.1", &f, "stamp", Optimize::Fast));
        assert_ne!(a, build_key("int main(){ }", "zig-0.17.1", &f, "stamp", Optimize::Fast));
        assert_ne!(a, build_key("int main(){}", "zig-0.17.2", &f, "stamp", Optimize::Fast));
        assert_ne!(a, build_key("int main(){}", "zig-0.17.1", &["-O3".to_string()], "stamp", Optimize::Fast));
        assert_ne!(a, build_key("int main(){}", "zig-0.17.1", &f, "stamp2", Optimize::Fast));
        assert_eq!(a.len(), 24);
        // max adds the cpu identity; the digest differs from the fast one for identical other inputs
        assert_ne!(a, build_key("int main(){}", "zig-0.17.1", &f, "stamp", Optimize::Max));
    }

    #[test]
    fn display_names() {
        assert_eq!(display_name(Some(Path::new("C:/x/y/demo.scrub")), "u.scrub"), "demo.scrub");
        assert_eq!(display_name(None, "untitled.scrub"), "untitled.scrub");
    }
}
