//! `file.watch`: debounced file change notifications (150 ms per path).

use crate::events::Sink;
use crate::util::{absolute, path_str};
use notify::{EventKind, RecommendedWatcher, RecursiveMode, Watcher as _};
use serde_json::json;
use std::collections::{HashMap, HashSet};
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

pub const DEBOUNCE: Duration = Duration::from_millis(150);

type Pending = Arc<Mutex<HashMap<PathBuf, (Instant, &'static str)>>>;

pub struct FileWatcher {
    inner: Mutex<Option<RecommendedWatcher>>,
    watched: Mutex<HashSet<PathBuf>>,
    pending: Pending,
    sink: Arc<dyn Sink>,
    started: Mutex<bool>,
}

fn ignored(p: &std::path::Path) -> bool {
    p.components().any(|c| {
        let s = c.as_os_str().to_string_lossy();
        s == ".git" || s == "node_modules" || s == ".scrub-cache"
    })
}

impl FileWatcher {
    pub fn new(sink: Arc<dyn Sink>) -> FileWatcher {
        FileWatcher { inner: Mutex::new(None), watched: Mutex::new(HashSet::new()), pending: Arc::new(Mutex::new(HashMap::new())), sink, started: Mutex::new(false) }
    }

    fn start_flusher(&self) {
        let mut st = self.started.lock().unwrap();
        if *st {
            return;
        }
        *st = true;
        let (pending, sink) = (self.pending.clone(), self.sink.clone());
        std::thread::spawn(move || {
            loop {
                std::thread::sleep(Duration::from_millis(40));
                let due: Vec<(PathBuf, &'static str)> = {
                    let mut p = pending.lock().unwrap();
                    let keys: Vec<PathBuf> = p.iter().filter(|(_, (t, _))| t.elapsed() >= DEBOUNCE).map(|(k, _)| k.clone()).collect();
                    keys.into_iter().filter_map(|k| p.remove(&k).map(|(_, kind)| (k, kind))).collect()
                };
                for (path, kind) in due {
                    sink.emit("file.changed", json!({"path": path_str(&path), "kind": kind}));
                }
            }
        });
    }

    /// Makes the watch set exactly `paths`, touching only what changed (several clients share one watcher).
    /// A path that cannot be watched (it may not exist) does not stop the others; the first error is returned.
    pub fn set(&self, paths: &[PathBuf]) -> Result<(), String> {
        self.watch(&[], false)?; // starts the flusher and creates the watcher
        let want: HashSet<PathBuf> = paths.iter().map(|p| absolute(p)).collect();
        let mut inner = self.inner.lock().unwrap();
        let Some(w) = inner.as_mut() else { return Ok(()) };
        let mut set = self.watched.lock().unwrap();
        for old in set.iter().filter(|p| !want.contains(*p)).cloned().collect::<Vec<_>>() {
            let _ = w.unwatch(&old);
            set.remove(&old);
        }
        let mut first_err = None;
        for p in want {
            if set.contains(&p) {
                continue;
            }
            let mode = if p.is_dir() { RecursiveMode::Recursive } else { RecursiveMode::NonRecursive };
            match w.watch(&p, mode) {
                Ok(_) => {
                    set.insert(p);
                }
                Err(e) => {
                    first_err.get_or_insert(format!("cannot watch {}: {e}", p.display()));
                }
            }
        }
        first_err.map_or(Ok(()), Err)
    }

    /// Adds `paths` (directories recursively) to the watch set; `replace` first drops everything watched before.
    pub fn watch(&self, paths: &[PathBuf], replace: bool) -> Result<(), String> {
        self.start_flusher();
        let mut inner = self.inner.lock().unwrap();
        if inner.is_none() {
            let pending = self.pending.clone();
            let w = notify::recommended_watcher(move |res: notify::Result<notify::Event>| {
                let Ok(ev) = res else { return };
                let kind = match ev.kind {
                    EventKind::Create(_) => "create",
                    EventKind::Modify(_) => "modify",
                    EventKind::Remove(_) => "remove",
                    _ => return,
                };
                let mut p = pending.lock().unwrap();
                for path in ev.paths {
                    if !ignored(&path) {
                        // a create followed by modifies stays a create; remove always wins
                        let k = match (p.get(&path).map(|x| x.1), kind) {
                            (_, "remove") => "remove",
                            (Some("create"), "modify") => "create",
                            _ => kind,
                        };
                        p.insert(path, (Instant::now(), k));
                    }
                }
            })
            .map_err(|e| format!("cannot start the file watcher: {e}"))?;
            *inner = Some(w);
        }
        let w = inner.as_mut().unwrap();
        let mut set = self.watched.lock().unwrap();
        if replace {
            for old in set.drain() {
                let _ = w.unwatch(&old);
            }
        }
        for p in paths {
            let p = absolute(p);
            if set.contains(&p) {
                continue;
            }
            let mode = if p.is_dir() { RecursiveMode::Recursive } else { RecursiveMode::NonRecursive };
            w.watch(&p, mode).map_err(|e| format!("cannot watch {}: {e}", p.display()))?;
            set.insert(p);
        }
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::Value;

    struct Cap(Mutex<Vec<(String, Value)>>);
    impl Sink for Cap {
        fn emit(&self, e: &str, p: Value) {
            self.0.lock().unwrap().push((e.to_string(), p));
        }
    }

    #[test]
    fn debounced_change_events() {
        let dir = tempfile::tempdir().unwrap();
        let file = dir.path().join("a.scrub");
        std::fs::write(&file, "1").unwrap();
        let cap = Arc::new(Cap(Mutex::new(vec![])));
        let w = FileWatcher::new(cap.clone());
        w.watch(&[dir.path().to_path_buf()], false).unwrap();
        std::thread::sleep(Duration::from_millis(200));
        // a burst of writes must collapse into (about) one event
        for i in 0..6 {
            std::fs::write(&file, format!("v{i}")).unwrap();
            std::thread::sleep(Duration::from_millis(15));
        }
        let t = Instant::now();
        loop {
            let n = cap.0.lock().unwrap().iter().filter(|(e, p)| e == "file.changed" && p["path"].as_str().unwrap().ends_with("a.scrub")).count();
            if n > 0 {
                break;
            }
            assert!(t.elapsed() < Duration::from_secs(5), "no file.changed event");
            std::thread::sleep(Duration::from_millis(20));
        }
        std::thread::sleep(Duration::from_millis(400));
        let n = cap.0.lock().unwrap().iter().filter(|(e, p)| e == "file.changed" && p["path"].as_str().unwrap().ends_with("a.scrub")).count();
        assert!(n <= 2, "burst should be debounced, got {n}");
        // ignored dirs stay quiet
        assert!(ignored(std::path::Path::new("C:/x/.git/HEAD")));
        assert!(!ignored(std::path::Path::new("C:/x/src/a.scrub")));
    }
}
