//! Python integration: locating the interpreter, `--describe` for the compiler, and the per-session worker process.

use crate::config::PythonCfg;
use crate::proc::{self, Tree};
use crate::util::{find_in_path, path_str};
use scrub_lang::{PyFunc};
use std::io::{BufRead, BufReader, Read};
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::sync::{Arc, Mutex};
use std::time::Duration;

static EXE_MEMO: Mutex<Option<(String, PathBuf)>> = Mutex::new(None);

/// Run `<cmd> -c "import sys; print(sys.executable)"` and return the real interpreter path.
fn real_executable(cmd: &Path, pre_args: &[&str]) -> Option<PathBuf> {
    let mut c = Command::new(cmd);
    c.args(pre_args).args(["-c", "import sys; print(sys.executable)"]);
    let r = proc::quick(c, Duration::from_secs(20))?;
    if !r.status?.success() {
        return None;
    }
    let line = r.stdout.lines().next()?.trim().to_string();
    if line.is_empty() {
        return None;
    }
    let p = PathBuf::from(line);
    if p.is_file() { Some(p) } else { None }
}

/// Resolution: SCRUB_PYTHON, `[python] exe`, then `python`/`python3` on PATH and the Windows `py` launcher.
/// Candidates are verified by running them (the Microsoft Store stub on PATH fails that check).
pub fn resolve_exe(cfg: &PythonCfg) -> Result<PathBuf, String> {
    let env = std::env::var("SCRUB_PYTHON").unwrap_or_default();
    let key = format!("{env}|{}", cfg.exe);
    if let Some((k, p)) = EXE_MEMO.lock().unwrap().as_ref() {
        if *k == key {
            return Ok(p.clone());
        }
    }
    let mut tried = vec![];
    let mut explicit: Vec<String> = vec![];
    if !env.trim().is_empty() {
        explicit.push(env.trim().to_string());
    }
    if !cfg.exe.is_empty() && !cfg.exe.eq_ignore_ascii_case("auto") {
        explicit.push(cfg.exe.clone());
    }
    for e in &explicit {
        tried.push(e.clone());
        if let Some(p) = find_in_path(e).and_then(|p| real_executable(&p, &[])) {
            *EXE_MEMO.lock().unwrap() = Some((key, p.clone()));
            return Ok(p);
        }
    }
    if explicit.is_empty() {
        for name in ["python", "python3"] {
            tried.push(name.into());
            if let Some(p) = find_in_path(name).and_then(|p| real_executable(&p, &[])) {
                *EXE_MEMO.lock().unwrap() = Some((key, p.clone()));
                return Ok(p);
            }
        }
        if cfg!(windows) {
            tried.push("py -3".into());
            if let Some(p) = find_in_path("py").and_then(|p| real_executable(&p, &["-3"])) {
                *EXE_MEMO.lock().unwrap() = Some((key, p.clone()));
                return Ok(p);
            }
        }
    }
    Err(format!("python not found (tried: {}). Install Python 3 or set [python] exe in scrub.toml", tried.join(", ")))
}

fn sep() -> &'static str {
    if cfg!(windows) { ";" } else { ":" }
}

/// Environment shared by describe, the session worker and compiled programs.
pub fn base_env(cfg: &PythonCfg, base_dir: &Path) -> Vec<(String, String)> {
    let mut paths: Vec<String> = cfg
        .paths
        .iter()
        .map(|p| {
            let pb = PathBuf::from(p);
            path_str(&if pb.is_absolute() { pb } else { base_dir.join(pb) })
        })
        .collect();
    paths.push(path_str(base_dir));
    let joined = paths.join(sep());
    let mut v = vec![
        ("PYTHONUTF8".to_string(), "1".to_string()),
        ("PYTHONIOENCODING".to_string(), "utf-8".to_string()),
        ("PYTHONUNBUFFERED".to_string(), "1".to_string()),
        ("SCRUB_PY_PATHS".to_string(), joined.clone()),
        ("SCRUB_PY_TABLES_AS".to_string(), cfg.tables_as.clone()),
    ];
    let existing = std::env::var("PYTHONPATH").unwrap_or_default();
    v.push(("PYTHONPATH".to_string(), if existing.is_empty() { joined } else { format!("{joined}{}{existing}", sep()) }));
    v
}

fn parse_describe(stdout: &str) -> Result<Vec<PyFunc>, String> {
    if let Ok(v) = serde_json::from_str::<Vec<PyFunc>>(stdout.trim()) {
        return Ok(v);
    }
    // the module may print while importing: the JSON array is the last line that parses
    for line in stdout.lines().rev() {
        let l = line.trim();
        if l.starts_with('[') {
            if let Ok(v) = serde_json::from_str::<Vec<PyFunc>>(l) {
                return Ok(v);
            }
        }
    }
    Err(format!("could not parse the python description: {}", stdout.chars().take(200).collect::<String>()))
}

type DescribeKey = (String, String, u64, u64);
static DESCRIBE_MEMO: Mutex<Option<std::collections::HashMap<DescribeKey, Vec<PyFunc>>>> = Mutex::new(None);

pub fn describe(cfg: &PythonCfg, home: Option<&Path>, base_dir: &Path, target: &str, is_module: bool) -> Result<Vec<PyFunc>, String> {
    let exe = resolve_exe(cfg)?;
    let home = home.ok_or("SCRUB_HOME not found: cannot locate runtime/python/scrub_worker.py")?;
    let worker = crate::paths::python_worker(home);
    if !worker.is_file() {
        return Err(format!("python worker script not found: {}", worker.display()));
    }
    let (target_arg, stamp) = if is_module {
        (target.to_string(), (0, 0))
    } else {
        let p = Path::new(target);
        let abs = if p.is_absolute() { p.to_path_buf() } else { base_dir.join(p) };
        let md = std::fs::metadata(&abs).map_err(|e| format!("python file {}: {e}", abs.display()))?;
        let mt = md.modified().ok().and_then(|t| t.duration_since(std::time::UNIX_EPOCH).ok()).map(|d| d.as_nanos() as u64).unwrap_or(0);
        (path_str(&abs), (md.len(), mt))
    };
    let key: DescribeKey = (path_str(&exe), target_arg.clone(), stamp.0, stamp.1);
    if let Some(m) = DESCRIBE_MEMO.lock().unwrap().as_ref() {
        if let Some(v) = m.get(&key) {
            return Ok(v.clone());
        }
    }
    let mut c = Command::new(&exe);
    c.arg("-X").arg("utf8").arg(&worker).arg("--describe").arg(&target_arg).current_dir(base_dir);
    for (k, v) in base_env(cfg, base_dir) {
        c.env(k, v);
    }
    let r = proc::run_captured(c, None, Some(Duration::from_secs(60)), |_| {}).map_err(|e| format!("cannot run python: {e}"))?;
    if r.timed_out {
        return Err(format!("python describe of {target} timed out"));
    }
    let ok = r.status.is_some_and(|s| s.success());
    if !ok {
        let msg = r.stderr.lines().rev().find(|l| !l.trim().is_empty()).unwrap_or("describe failed").trim().to_string();
        return Err(format!("{target}: {msg}"));
    }
    let v = parse_describe(&r.stdout)?;
    DESCRIBE_MEMO.lock().unwrap().get_or_insert_with(Default::default).insert(key, v.clone());
    Ok(v)
}

/// 32 hex chars from the OS-seeded hasher (a loopback-only shared secret, no extra dependency).
pub fn random_token() -> String {
    use std::hash::{BuildHasher, Hasher};
    let mut s = String::new();
    for i in 0..4u64 {
        let mut h = std::collections::hash_map::RandomState::new().build_hasher();
        h.write_u64(i);
        h.write_u128(std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_nanos()).unwrap_or(0));
        s.push_str(&format!("{:016x}", h.finish()));
    }
    s.truncate(32);
    s
}

/// A session's python worker. Dropping it kills the process tree.
pub struct Worker {
    pub addr: String,
    pub token: String,
    tree: Arc<Tree>,
    child: Child,
    pub stderr_tail: Arc<Mutex<String>>,
}

impl Worker {
    pub fn spawn(cfg: &PythonCfg, home: Option<&Path>, base_dir: &Path) -> Result<Worker, String> {
        let exe = resolve_exe(cfg)?;
        let home = home.ok_or("SCRUB_HOME not found: cannot locate runtime/python/scrub_worker.py")?;
        let script = crate::paths::python_worker(home);
        if !script.is_file() {
            return Err(format!("python worker script not found: {}", script.display()));
        }
        let token = random_token();
        let mut c = Command::new(&exe);
        c.arg("-X").arg("utf8").arg("-u").arg(&script).args(["--port", "0", "--token", &token]).current_dir(base_dir);
        for (k, v) in base_env(cfg, base_dir) {
            c.env(k, v);
        }
        c.stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped());
        let sp = proc::spawn(&mut c, None, true).map_err(|e| format!("cannot start python worker: {e}"))?;
        let mut child = sp.child;
        let tree = sp.tree;
        let stderr_tail = Arc::new(Mutex::new(String::new()));
        let mut se = child.stderr.take().unwrap();
        let tail = stderr_tail.clone();
        std::thread::spawn(move || {
            let mut buf = [0u8; 4096];
            while let Ok(n) = se.read(&mut buf) {
                if n == 0 {
                    break;
                }
                let mut t = tail.lock().unwrap();
                t.push_str(&String::from_utf8_lossy(&buf[..n]));
                if t.len() > 8192 {
                    let cut = t.len() - 8192;
                    let cut = (cut..t.len()).find(|i| t.is_char_boundary(*i)).unwrap_or(t.len());
                    t.drain(..cut);
                }
            }
        });
        let so = child.stdout.take().unwrap();
        let (tx, rx) = crossbeam_channel::bounded::<Option<u16>>(1);
        std::thread::spawn(move || {
            let mut r = BufReader::new(so);
            let mut line = String::new();
            let mut sent = false;
            loop {
                line.clear();
                match r.read_line(&mut line) {
                    Ok(0) | Err(_) => {
                        if !sent {
                            let _ = tx.send(None);
                        }
                        return;
                    }
                    Ok(_) => {
                        if !sent {
                            if let Some(p) = line.trim().strip_prefix("READY") {
                                if let Ok(port) = p.trim().parse::<u16>() {
                                    sent = true;
                                    let _ = tx.send(Some(port));
                                }
                            }
                        }
                    }
                }
            }
        });
        match rx.recv_timeout(Duration::from_secs(60)) {
            Ok(Some(port)) => Ok(Worker { addr: format!("127.0.0.1:{port}"), token, tree, child, stderr_tail }),
            other => {
                tree.kill();
                let _ = child.kill();
                let _ = child.wait();
                std::thread::sleep(Duration::from_millis(50));
                let err = stderr_tail.lock().unwrap().trim().to_string();
                let why = if other.is_err() { "timed out waiting for READY" } else { "exited before READY" };
                Err(format!("python worker {why}{}", if err.is_empty() { String::new() } else { format!(": {}", err.lines().last().unwrap_or("")) }))
            }
        }
    }

    pub fn alive(&mut self) -> bool {
        matches!(self.child.try_wait(), Ok(None))
    }
}

impl Drop for Worker {
    fn drop(&mut self) {
        self.tree.kill();
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn describe_parse_tolerates_noise() {
        let out = "importing helpers...\n[{\"name\":\"f\",\"params\":[{\"name\":\"x\",\"type\":\"float\",\"default\":null}],\"returns\":\"float\"}]\n";
        let v = parse_describe(out).unwrap();
        assert_eq!(v[0].name, "f");
        assert_eq!(v[0].params[0].ty, "float");
        assert!(parse_describe("nope").is_err());
    }

    #[test]
    fn tokens_differ() {
        assert_ne!(random_token(), random_token());
        assert_eq!(random_token().len(), 32);
    }

    #[test]
    fn env_has_paths() {
        let cfg = PythonCfg { exe: "auto".into(), paths: vec!["libs".into()], tables_as: "numpy".into() };
        let e = base_env(&cfg, Path::new("C:/proj"));
        let get = |k: &str| e.iter().find(|(a, _)| a == k).map(|(_, v)| v.clone()).unwrap();
        assert!(get("SCRUB_PY_PATHS").contains("libs"));
        assert_eq!(get("SCRUB_PY_TABLES_AS"), "numpy");
        assert!(get("PYTHONPATH").contains("proj"));
    }
}
