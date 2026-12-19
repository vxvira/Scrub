//! Where things live: SCRUB_HOME (runtime + stdlib), config dir, cache dir.

use crate::util::absolute;
use std::path::{Path, PathBuf};

const MARKER: &str = "runtime/include/scrub/core.hpp";

fn has_runtime(dir: &Path) -> bool {
    dir.join(MARKER).is_file()
}

/// SCRUB_HOME = a directory containing `runtime/` and `stdlib/`. Order: env, exe dir, then walking up from the
/// exe dir (dev builds live in `<repo>/target/<profile>/`, packaged builds in `<app>/resources/`).
pub fn find_home() -> Option<PathBuf> {
    if let Some(h) = std::env::var_os("SCRUB_HOME") {
        let p = PathBuf::from(h);
        if has_runtime(&p) {
            return Some(absolute(&p));
        }
    }
    let exe = std::env::current_exe().ok()?;
    let mut dir = exe.parent()?.to_path_buf();
    for _ in 0..8 {
        if has_runtime(&dir) {
            return Some(dir);
        }
        let res = dir.join("resources");
        if has_runtime(&res) {
            return Some(res);
        }
        if !dir.pop() {
            break;
        }
    }
    None
}

pub fn config_dir() -> PathBuf {
    if let Some(d) = std::env::var_os("SCRUB_CONFIG_DIR") {
        return absolute(Path::new(&d));
    }
    dirs::config_dir().unwrap_or_else(|| PathBuf::from(".")).join("Scrub")
}

/// Platform default cache dir (before config/env overrides).
pub fn default_cache_dir() -> PathBuf {
    let base = dirs::cache_dir().unwrap_or_else(|| std::env::temp_dir());
    if cfg!(target_os = "macos") { base.join("Scrub") } else { base.join("Scrub").join("cache") }
}

pub fn runtime_include(home: &Path) -> PathBuf {
    home.join("runtime").join("include")
}

pub fn python_worker(home: &Path) -> PathBuf {
    home.join("runtime").join("python").join("scrub_worker.py")
}

pub fn platform_name() -> &'static str {
    if cfg!(windows) {
        "win32"
    } else if cfg!(target_os = "macos") {
        "darwin"
    } else {
        "linux"
    }
}

/// Walk up from `start` looking for a directory holding `scrub.toml`; fall back to `start` itself.
pub fn find_project_dir(start: &Path) -> PathBuf {
    let start = absolute(start);
    let mut d = Some(start.as_path());
    while let Some(dir) = d {
        if dir.join("scrub.toml").is_file() {
            return dir.to_path_buf();
        }
        d = dir.parent();
    }
    start
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn project_dir_walks_up() {
        let t = tempfile::tempdir().unwrap();
        let deep = t.path().join("a").join("b");
        std::fs::create_dir_all(&deep).unwrap();
        std::fs::write(t.path().join("a").join("scrub.toml"), "").unwrap();
        assert_eq!(find_project_dir(&deep), absolute(&t.path().join("a")));
        let none = t.path().join("x");
        std::fs::create_dir_all(&none).unwrap();
        assert_eq!(find_project_dir(&none), absolute(&none));
    }

    #[test]
    fn home_found_from_repo() {
        // the test binary lives in <repo>/target/agent-driver/debug/deps: the walk-up finds the repo
        let h = find_home();
        assert!(h.is_some(), "SCRUB_HOME not discovered");
        assert!(has_runtime(&h.unwrap()));
    }
}
