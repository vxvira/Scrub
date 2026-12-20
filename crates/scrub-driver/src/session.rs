//! Notebook sessions (FORMATS 9): `<cache>/sessions/<id>/` with datasets.json, vars/, symbols.json, defs.scrub and one
//! python worker per session.

use crate::env::Env;
use crate::python::Worker;
use crate::util::{blake3_short, path_str, sanitize, write_atomic};
use scrub_lang::SessionSymbols;
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};

pub struct Session {
    pub id: String,
    pub dir: PathBuf,
    /// cells of one session run one at a time (FIFO by lock acquisition order)
    pub run_lock: Mutex<()>,
    worker: Mutex<Option<Worker>>,
}

#[derive(Default)]
pub struct Sessions {
    map: Mutex<HashMap<PathBuf, Arc<Session>>>,
}

pub fn session_dir(cache_dir: &Path, id: &str) -> PathBuf {
    cache_dir.join("sessions").join(format!("{}-{}", sanitize(id), blake3_short(id.as_bytes())))
}

impl Sessions {
    pub fn get(&self, cache_dir: &Path, id: &str) -> Arc<Session> {
        let dir = session_dir(cache_dir, id);
        let mut m = self.map.lock().unwrap();
        m.entry(dir.clone())
            .or_insert_with(|| Arc::new(Session { id: id.to_string(), dir, run_lock: Mutex::new(()), worker: Mutex::new(None) }))
            .clone()
    }

    pub fn reset(&self, cache_dir: &Path, id: &str) {
        let s = self.get(cache_dir, id);
        s.reset_state();
    }

    /// Close: stop the worker, forget the registry entry, delete the state on disk.
    pub fn close(&self, cache_dir: &Path, id: &str) {
        let s = self.get(cache_dir, id);
        s.kill_worker();
        s.reset_state();
        self.map.lock().unwrap().remove(&s.dir);
        let _ = std::fs::remove_dir_all(&s.dir);
    }

    pub fn close_all_workers(&self) {
        let all: Vec<Arc<Session>> = self.map.lock().unwrap().values().cloned().collect();
        for s in all {
            s.kill_worker();
        }
    }
}

impl Session {
    pub fn symbols_path(&self) -> PathBuf {
        self.dir.join("symbols.json")
    }
    pub fn datasets_path(&self) -> PathBuf {
        self.dir.join("datasets.json")
    }
    pub fn vars_dir(&self) -> PathBuf {
        self.dir.join("vars")
    }

    pub fn symbols(&self) -> SessionSymbols {
        std::fs::read_to_string(self.symbols_path()).ok().and_then(|t| serde_json::from_str(&t).ok()).unwrap_or_default()
    }

    pub fn save_symbols(&self, s: &SessionSymbols) -> std::io::Result<()> {
        std::fs::create_dir_all(self.vars_dir())?;
        write_atomic(&self.symbols_path(), serde_json::to_string(s).unwrap_or_default().as_bytes())?;
        write_atomic(&self.dir.join("defs.scrub"), s.defs.as_bytes())
    }

    pub fn read_datasets(&self) -> serde_json::Map<String, Json> {
        std::fs::read_to_string(self.datasets_path())
            .ok()
            .and_then(|t| serde_json::from_str::<Json>(&t).ok())
            .and_then(|v| v.as_object().cloned())
            .unwrap_or_default()
    }

    pub fn save_datasets(&self, m: &serde_json::Map<String, Json>) -> std::io::Result<()> {
        write_atomic(&self.datasets_path(), Json::Object(m.clone()).to_string().as_bytes())
    }

    pub fn reset_state(&self) {
        self.kill_worker();
        let _ = std::fs::remove_dir_all(self.vars_dir());
        for f in ["symbols.json", "defs.scrub", "datasets.json"] {
            let _ = std::fs::remove_file(self.dir.join(f));
        }
    }

    /// Hash of everything a later cell can observe: symbols, definitions and the stored variable files.
    pub fn state_hash(&self) -> String {
        let mut h = blake3::Hasher::new();
        for f in ["symbols.json", "defs.scrub"] {
            h.update(f.as_bytes());
            if let Ok(b) = std::fs::read(self.dir.join(f)) {
                h.update(&b);
            }
        }
        let mut names: Vec<PathBuf> = std::fs::read_dir(self.vars_dir()).map(|rd| rd.flatten().map(|e| e.path()).collect()).unwrap_or_default();
        names.sort();
        for p in names {
            if !p.is_file() {
                continue;
            }
            h.update(p.file_name().unwrap_or_default().to_string_lossy().as_bytes());
            if let Ok(mut f) = std::fs::File::open(&p) {
                let _ = std::io::copy(&mut f, &mut HashWriter(&mut h));
            }
        }
        h.finalize().to_hex()[..16].to_string()
    }

    /// Address/token of this session's python worker, starting (or restarting a dead) one.
    pub fn ensure_worker(&self, env: &Env) -> Result<(String, String), String> {
        let mut g = self.worker.lock().unwrap();
        if let Some(w) = g.as_mut() {
            if w.alive() {
                return Ok((w.addr.clone(), w.token.clone()));
            }
            *g = None;
        }
        let w = Worker::spawn(&env.cfg.python, env.home.as_deref(), &env.cwd)?;
        let r = (w.addr.clone(), w.token.clone());
        *g = Some(w);
        Ok(r)
    }

    pub fn has_worker(&self) -> bool {
        self.worker.lock().unwrap().as_mut().is_some_and(|w| w.alive())
    }

    pub fn kill_worker(&self) {
        *self.worker.lock().unwrap() = None;
    }

    /// `session.vars` payload.
    pub fn vars_json(&self) -> Json {
        let sym = self.symbols();
        let size_of = |name: &str| std::fs::metadata(self.vars_dir().join(format!("{name}.val"))).map(|m| m.len()).ok();
        let mut vars = vec![];
        for (name, ty) in &sym.vars {
            let mut summary = ty.clone();
            if let Some(cols) = sym.tables.get(name) {
                summary = format!("table, {} cols", cols.len());
            }
            if let Some(sz) = size_of(name) {
                summary = format!("{summary}, {}", crate::util::fmt_size(sz));
            }
            vars.push(json!({"name": name, "type": ty, "summary": summary}));
        }
        for (name, cols) in &sym.tables {
            if sym.vars.contains_key(name) {
                continue;
            }
            let mut summary = format!("table, {} cols", cols.len());
            if let Some(sz) = size_of(name) {
                summary = format!("{summary}, {}", crate::util::fmt_size(sz));
            }
            vars.push(json!({"name": name, "type": "table", "summary": summary}));
        }
        let datasets: Vec<Json> = sym
            .datasets
            .iter()
            .map(|(alias, (u, s))| json!({"name": alias, "path": u.path, "rows": s.rows, "cols": s.columns.len()}))
            .collect();
        json!({"vars": vars, "datasets": datasets})
    }

    pub fn dir_str(&self) -> String {
        path_str(&self.dir)
    }
}

struct HashWriter<'a>(&'a mut blake3::Hasher);
impl std::io::Write for HashWriter<'_> {
    fn write(&mut self, b: &[u8]) -> std::io::Result<usize> {
        self.0.update(b);
        Ok(b.len())
    }
    fn flush(&mut self) -> std::io::Result<()> {
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use scrub_lang::{ColumnSchema, DatasetSchema, DatasetUse};

    #[test]
    fn session_dirs_are_distinct_and_safe() {
        let c = Path::new("C:/cache");
        let a = session_dir(c, "C:\\proj\\nb.scrubnb");
        let b = session_dir(c, "C:\\proj\\nb_scrubnb");
        assert_ne!(a, b);
        let name = a.file_name().unwrap().to_string_lossy().into_owned();
        assert!(name.chars().all(|c| c.is_ascii_alphanumeric() || c == '-' || c == '_'), "{name}");
    }

    #[test]
    fn symbols_round_trip_state_hash_and_vars() {
        let t = tempfile::tempdir().unwrap();
        let reg = Sessions::default();
        let s = reg.get(t.path(), "nb1");
        assert!(s.symbols().vars.is_empty());
        let h0 = s.state_hash();
        let mut sym = SessionSymbols::default();
        sym.vars.insert("x".into(), "float".into());
        sym.vars.insert("trades".into(), "table".into());
        sym.tables.insert("trades".into(), vec![ColumnSchema { name: "pnl".into(), dtype: "f64".into() }]);
        sym.datasets.insert(
            "nq".into(),
            (DatasetUse { alias: "nq".into(), path: "nq.csv".into(), using: None, tz: None, roll: None, book: None, columns: vec![] }, DatasetSchema { columns: vec![], primary_time: None, rows: Some(10) }),
        );
        sym.defs = "define f(a)\nend".into();
        s.save_symbols(&sym).unwrap();
        std::fs::write(s.vars_dir().join("x.val"), [1u8; 9]).unwrap();
        let h1 = s.state_hash();
        assert_ne!(h0, h1);
        assert_eq!(h1, s.state_hash());
        let back = s.symbols();
        assert_eq!(back.vars.get("x").unwrap(), "float");
        assert_eq!(back.defs, sym.defs);
        let v = s.vars_json();
        let vars = v["vars"].as_array().unwrap();
        assert!(vars.iter().any(|e| e["name"] == "x" && e["summary"].as_str().unwrap().contains("9 B")));
        assert!(vars.iter().any(|e| e["name"] == "trades" && e["summary"].as_str().unwrap().contains("1 cols")));
        assert_eq!(v["datasets"][0]["rows"], 10);
        std::fs::write(s.vars_dir().join("x.val"), [2u8; 9]).unwrap();
        assert_ne!(h1, s.state_hash());
        reg.reset(t.path(), "nb1");
        assert!(s.symbols().vars.is_empty());
        assert!(!s.vars_dir().exists());
        reg.close(t.path(), "nb1");
        assert!(!s.dir.exists());
    }
}
