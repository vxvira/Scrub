//! Result cache: stdout/stderr/events/out files (and the notebook variables a cell wrote) of a deterministic run,
//! replayed instead of running the program again. Entries live in `<cache>/results/<key>/`.

use crate::cache;
use crate::events::{Sink, normalize_output};
use crate::session::Session;
use crate::util::{copy_dir, nonce};
use serde_json::json;
use std::collections::HashMap;
use std::io;
use std::path::{Path, PathBuf};

/// Everything captured while a run executes.
#[derive(Default)]
pub struct Recording {
    pub stdout: String,
    pub stderr: String,
    pub events: Vec<String>,
    /// set when a stream grew past the cap: the run is not cached
    pub overflow: bool,
}

pub const CAP: usize = 8 << 20;

impl Recording {
    pub fn add_stdout(&mut self, s: &str) {
        if self.stdout.len() + s.len() > CAP {
            self.overflow = true;
        } else {
            self.stdout.push_str(s);
        }
    }
    pub fn add_stderr(&mut self, s: &str) {
        if self.stderr.len() + s.len() > CAP {
            self.overflow = true;
        } else {
            self.stderr.push_str(s);
        }
    }
}

pub fn result_key(cpp_hash: &str, dataset_keys: &[String], session_hash: &str, debug: bool, cwd: &Path) -> String {
    let mut ks = dataset_keys.to_vec();
    ks.sort();
    let mut h = blake3::Hasher::new();
    h.update(cpp_hash.as_bytes());
    for k in &ks {
        h.update(&[0]);
        h.update(k.as_bytes());
    }
    h.update(&[1]);
    h.update(session_hash.as_bytes());
    h.update(&[debug as u8]);
    h.update(cwd.to_string_lossy().as_bytes());
    h.finalize().to_hex()[..24].to_string()
}

pub fn entry_dir(cache_dir: &Path, key: &str) -> PathBuf {
    cache_dir.join("results").join(key)
}

pub type VarSnapshot = HashMap<String, (u64, std::time::SystemTime)>;

pub fn snapshot_vars(session: &Session) -> VarSnapshot {
    let mut m = HashMap::new();
    if let Ok(rd) = std::fs::read_dir(session.vars_dir()) {
        for e in rd.flatten() {
            if let Ok(md) = e.metadata() {
                if md.is_file() {
                    m.insert(e.file_name().to_string_lossy().into_owned(), (md.len(), md.modified().unwrap_or(std::time::UNIX_EPOCH)));
                }
            }
        }
    }
    m
}

pub struct Stored {
    pub dir: PathBuf,
    pub exit_code: i32,
    pub run_ms: u64,
}

pub fn lookup(cache_dir: &Path, key: &str) -> Option<Stored> {
    let dir = entry_dir(cache_dir, key);
    let meta: serde_json::Value = serde_json::from_str(&std::fs::read_to_string(dir.join("meta.json")).ok()?).ok()?;
    cache::touch(&dir);
    Some(Stored { dir, exit_code: meta["exitCode"].as_i64().unwrap_or(0) as i32, run_ms: meta["runMs"].as_u64().unwrap_or(0) })
}

#[allow(clippy::too_many_arguments)]
pub fn store(
    cache_dir: &Path,
    key: &str,
    rec: &Recording,
    out_dir: Option<&Path>,
    exit_code: i32,
    run_ms: u64,
    session: Option<(&Session, &VarSnapshot)>,
) -> io::Result<()> {
    if rec.overflow {
        return Ok(());
    }
    let root = cache_dir.join("results");
    std::fs::create_dir_all(&root)?;
    let tmp = root.join(format!(".tmp-{}", nonce()));
    std::fs::create_dir_all(&tmp)?;
    let r = (|| -> io::Result<()> {
        std::fs::write(tmp.join("stdout.txt"), &rec.stdout)?;
        std::fs::write(tmp.join("stderr.txt"), &rec.stderr)?;
        std::fs::write(tmp.join("events.ndjson"), rec.events.join("\n"))?;
        if let Some(o) = out_dir {
            if o.is_dir() {
                copy_dir(o, &tmp.join("out"))?;
            }
        }
        if let Some((s, before)) = session {
            let after = snapshot_vars(s);
            let vd = tmp.join("vars");
            for (name, st) in &after {
                if before.get(name) != Some(st) {
                    std::fs::create_dir_all(&vd)?;
                    std::fs::copy(s.vars_dir().join(name), vd.join(name))?;
                }
            }
        }
        std::fs::write(tmp.join("meta.json"), json!({"exitCode": exit_code, "runMs": run_ms, "created": crate::util::now_ms()}).to_string())?;
        cache::touch(&tmp);
        Ok(())
    })();
    if let Err(e) = r {
        let _ = std::fs::remove_dir_all(&tmp);
        return Err(e);
    }
    let dir = entry_dir(cache_dir, key);
    let _ = std::fs::remove_dir_all(&dir);
    if let Err(e) = std::fs::rename(&tmp, &dir) {
        let _ = std::fs::remove_dir_all(&tmp);
        if !dir.exists() {
            return Err(e);
        }
    }
    Ok(())
}

/// Emit the stored run through `sink` and restore the notebook variables it wrote.
pub fn replay(stored: &Stored, sink: &dyn Sink, run_id: &str, session: Option<&Session>) -> io::Result<()> {
    let d = &stored.dir;
    let so = std::fs::read_to_string(d.join("stdout.txt")).unwrap_or_default();
    let se = std::fs::read_to_string(d.join("stderr.txt")).unwrap_or_default();
    if !so.is_empty() {
        sink.emit("run.stdout", json!({"runId": run_id, "text": so}));
    }
    if !se.is_empty() {
        sink.emit("run.stderr", json!({"runId": run_id, "text": se}));
    }
    let out_dir = d.join("out");
    for line in std::fs::read_to_string(d.join("events.ndjson")).unwrap_or_default().lines() {
        if let Some(o) = normalize_output(line, &out_dir) {
            sink.emit("run.output", json!({"runId": run_id, "output": o}));
        }
    }
    if let Some(s) = session {
        let vd = d.join("vars");
        if vd.is_dir() {
            std::fs::create_dir_all(s.vars_dir())?;
            for e in std::fs::read_dir(&vd)?.flatten() {
                std::fs::copy(e.path(), s.vars_dir().join(e.file_name()))?;
            }
        }
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::events::Sink;
    use serde_json::Value;
    use std::sync::Mutex;

    struct Cap(Mutex<Vec<(String, Value)>>);
    impl Sink for Cap {
        fn emit(&self, e: &str, p: Value) {
            self.0.lock().unwrap().push((e.to_string(), p));
        }
    }

    #[test]
    fn key_depends_on_inputs() {
        let c = Path::new("C:/w");
        let a = result_key("h", &["k1".into(), "k2".into()], "s", false, c);
        assert_eq!(a, result_key("h", &["k2".into(), "k1".into()], "s", false, c));
        assert_ne!(a, result_key("h2", &["k1".into(), "k2".into()], "s", false, c));
        assert_ne!(a, result_key("h", &["k1".into()], "s", false, c));
        assert_ne!(a, result_key("h", &["k1".into(), "k2".into()], "s2", false, c));
        assert_ne!(a, result_key("h", &["k1".into(), "k2".into()], "s", true, c));
        assert_ne!(a, result_key("h", &["k1".into(), "k2".into()], "s", false, Path::new("C:/other")));
    }

    #[test]
    fn store_and_replay_round_trip_with_session_vars() {
        let cache = tempfile::tempdir().unwrap();
        let reg = crate::session::Sessions::default();
        let s = reg.get(cache.path(), "nb");
        std::fs::create_dir_all(s.vars_dir()).unwrap();
        std::fs::write(s.vars_dir().join("keep.val"), "old").unwrap();
        let before = snapshot_vars(&s);
        // the "cell" changes one var and adds another
        std::fs::write(s.vars_dir().join("new.val"), "fresh").unwrap();
        let out = cache.path().join("run").join("out");
        std::fs::create_dir_all(&out).unwrap();
        std::fs::write(out.join("1.table.json"), "{}").unwrap();
        let mut rec = Recording::default();
        rec.add_stdout("hello\n");
        rec.add_stderr("warn\n");
        rec.events.push("{\"kind\":\"table\",\"title\":\"t\",\"file\":\"1.table.json\",\"rows\":1,\"cols\":1}".into());
        store(cache.path(), "k1", &rec, Some(&out), 0, 42, Some((&s, &before))).unwrap();
        assert!(!out.parent().unwrap().join("nothing").exists());
        let st = lookup(cache.path(), "k1").expect("stored");
        assert_eq!(st.run_ms, 42);
        // wipe the session var, replay restores it
        std::fs::remove_file(s.vars_dir().join("new.val")).unwrap();
        let cap = Cap(Mutex::new(vec![]));
        replay(&st, &cap, "r1", Some(&s)).unwrap();
        assert_eq!(std::fs::read_to_string(s.vars_dir().join("new.val")).unwrap(), "fresh");
        let ev = cap.0.lock().unwrap();
        assert!(ev.iter().any(|(n, p)| n == "run.stdout" && p["text"] == "hello\n"));
        assert!(ev.iter().any(|(n, p)| n == "run.stderr" && p["text"] == "warn\n"));
        let o = ev.iter().find(|(n, _)| n == "run.output").unwrap();
        let f = o.1["output"]["file"].as_str().unwrap().replace('\\', "/");
        assert!(f.contains("results/k1/out/1.table.json"), "{f}");
        assert!(std::path::Path::new(o.1["output"]["file"].as_str().unwrap()).is_file());
        // overflow recordings are never stored
        let mut big = Recording::default();
        big.overflow = true;
        store(cache.path(), "k2", &big, None, 0, 1, None).unwrap();
        assert!(lookup(cache.path(), "k2").is_none());
    }
}
