//! Per-invocation environment: resolved config, project dir, working dir, cache dir, SCRUB_HOME.

use crate::config::{self, CfgError, Config};
use crate::paths;
use crate::util::absolute;
use std::path::{Path, PathBuf};

#[derive(Clone, Debug)]
pub struct Env {
    pub home: Option<PathBuf>,
    pub cfg: Config,
    pub cfg_errors: Vec<String>,
    pub project_dir: PathBuf,
    /// directory relative paths in the program (and `load`) resolve against; also the process cwd
    pub cwd: PathBuf,
    pub cache_dir: PathBuf,
}

impl Env {
    /// `file`: the script/notebook being worked on (its directory decides project and cwd defaults).
    /// `project_dir`: explicit project (serve `projectDir`); `cwd`: explicit override (`--cwd`, run param).
    pub fn new(file: Option<&Path>, project_dir: Option<&Path>, cwd: Option<&Path>) -> Env {
        let file_dir = file.and_then(|f| absolute(f).parent().map(|p| p.to_path_buf()));
        let here = std::env::current_dir().unwrap_or_else(|_| PathBuf::from("."));
        let start = file_dir.clone().unwrap_or_else(|| here.clone());
        let project = match project_dir {
            Some(p) => absolute(p),
            None => paths::find_project_dir(&start),
        };
        let loaded = config::load(Some(&project));
        let cfg = loaded.cfg;
        let cwd = match cwd {
            Some(c) => absolute(c),
            None if cfg.run.cwd_project => project.clone(),
            None => start,
        };
        let cache_dir = cfg.cache_dir();
        Env {
            home: paths::find_home(),
            cfg,
            cfg_errors: loaded.errors.iter().map(|CfgError { file, message }| format!("{file}: {message}")).collect(),
            project_dir: project,
            cwd,
            cache_dir,
        }
    }

    pub fn resolve_path(&self, p: &str) -> PathBuf {
        let pb = Path::new(p);
        if pb.is_absolute() { absolute(pb) } else { absolute(&self.cwd.join(pb)) }
    }

    /// Mapping named in `load ... using "x.scrubmap"`: next to the cwd, next to the data file, or in `<project>/mappings/`.
    pub fn resolve_mapping(&self, using: &str, data: &Path) -> PathBuf {
        let pb = Path::new(using);
        if pb.is_absolute() {
            return pb.to_path_buf();
        }
        let cands = [self.cwd.join(pb), data.parent().map(|d| d.join(pb)).unwrap_or_default(), self.project_dir.join("mappings").join(pb)];
        for c in &cands {
            if c.is_file() {
                return absolute(c);
            }
        }
        absolute(&cands[0])
    }

    pub fn runtime_include(&self) -> Option<PathBuf> {
        self.home.as_ref().map(|h| paths::runtime_include(h))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn project_and_cwd_defaults() {
        let t = tempfile::tempdir().unwrap();
        let proj = t.path().join("proj");
        let sub = proj.join("scripts");
        std::fs::create_dir_all(&sub).unwrap();
        std::fs::write(proj.join("scrub.toml"), "[run]\ncwd = \"project\"\n").unwrap();
        let f = sub.join("a.scrub");
        let e = Env::new(Some(&f), None, None);
        assert_eq!(e.project_dir, absolute(&proj));
        assert_eq!(e.cwd, absolute(&proj)); // cwd = "project"
        let e = Env::new(Some(&f), None, Some(&sub));
        assert_eq!(e.cwd, absolute(&sub));
        std::fs::write(proj.join("scrub.toml"), "").unwrap();
        let e = Env::new(Some(&f), None, None);
        assert_eq!(e.cwd, absolute(&sub)); // default: file dir
        assert_eq!(e.resolve_path("d/x.csv"), absolute(&sub.join("d").join("x.csv")));
    }

    #[test]
    fn mapping_lookup_order() {
        let t = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(t.path().join("mappings")).unwrap();
        std::fs::write(t.path().join("mappings").join("m.scrubmap"), "").unwrap();
        let e = Env::new(Some(&t.path().join("a.scrub")), Some(t.path()), None);
        let got = e.resolve_mapping("m.scrubmap", &t.path().join("x.csv"));
        assert!(got.ends_with(Path::new("mappings").join("m.scrubmap")));
    }
}
