//! Chart type registry: any `*.chart` file in the project `charts/`, the config `charts/` or the built-in
//! `stdlib/charts/` is a type named by its file stem (project > config > built-in).

use crate::paths;
use crate::util::path_str;
use serde_json::{Value as Json, json};
use std::path::{Path, PathBuf};

#[derive(Clone, Debug)]
pub struct ChartType {
    pub name: String,
    pub path: PathBuf,
    pub takes: Vec<String>,
    /// roles declared with `optional a, b`: drawn when a column fills them, never required
    pub optional: Vec<String>,
    pub builtin: bool,
    pub title: Option<String>,
}

impl ChartType {
    pub fn to_json(&self) -> Json {
        json!({"name": self.name, "path": path_str(&self.path), "takes": self.takes, "optional": self.optional, "builtin": self.builtin, "title": self.title})
    }
}

fn role_list(rest: &str) -> Vec<String> {
    let body = rest.split('#').next().unwrap_or("");
    body.split(',').map(|s| s.trim().to_string()).filter(|s| !s.is_empty()).collect()
}

/// (title, takes, optional) from a `.chart` file body.
pub fn parse_chart(text: &str) -> (Option<String>, Vec<String>, Vec<String>) {
    let mut title = None;
    let mut takes = vec![];
    let mut optional = vec![];
    for line in text.lines() {
        let t = line.trim();
        if let Some(rest) = t.strip_prefix("title") {
            if rest.starts_with(char::is_whitespace) {
                let r = rest.trim();
                let q = r.strip_prefix('"').and_then(|x| x.split('"').next());
                title = Some(q.map(String::from).unwrap_or_else(|| r.split('#').next().unwrap_or("").trim().to_string()));
            }
        } else if let Some(rest) = t.strip_prefix("takes") {
            if rest.starts_with(char::is_whitespace) {
                takes = role_list(rest);
            }
        } else if let Some(rest) = t.strip_prefix("optional") {
            if rest.starts_with(char::is_whitespace) {
                optional.extend(role_list(rest));
            }
        }
    }
    (title, takes, optional)
}

/// Directories in increasing precedence: (dir, builtin).
pub fn chart_dirs(home: Option<&Path>, project_dir: Option<&Path>) -> Vec<(PathBuf, bool)> {
    let mut v = vec![];
    if let Some(h) = home {
        v.push((h.join("stdlib").join("charts"), true));
    }
    v.push((paths::config_dir().join("charts"), false));
    if let Some(p) = project_dir {
        v.push((p.join("charts"), false));
    }
    v
}

pub fn list(home: Option<&Path>, project_dir: Option<&Path>) -> Vec<ChartType> {
    let mut by_name: std::collections::BTreeMap<String, ChartType> = Default::default();
    for (dir, builtin) in chart_dirs(home, project_dir) {
        let Ok(rd) = std::fs::read_dir(&dir) else { continue };
        let mut files: Vec<PathBuf> =
            rd.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("chart"))).collect();
        files.sort();
        for f in files {
            let Some(stem) = f.file_stem().map(|s| s.to_string_lossy().into_owned()) else { continue };
            let text = std::fs::read_to_string(&f).unwrap_or_default();
            let (title, takes, optional) = parse_chart(&text);
            by_name.insert(stem.clone(), ChartType { name: stem, path: f, takes, optional, builtin, title });
        }
    }
    by_name.into_values().collect()
}

pub fn takes_for(home: Option<&Path>, project_dir: Option<&Path>, name: &str) -> Option<Vec<String>> {
    list(home, project_dir).into_iter().find(|c| c.name == name).map(|c| c.takes)
}

pub fn optional_for(home: Option<&Path>, project_dir: Option<&Path>, name: &str) -> Vec<String> {
    list(home, project_dir).into_iter().find(|c| c.name == name).map(|c| c.optional).unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_takes_and_title() {
        let (t, k, o) = parse_chart("# c\ntitle \"Candles\"  # x\ntakes time, open, high, low, close   # needed\noption up = theme.up\n");
        assert_eq!(t.as_deref(), Some("Candles"));
        assert_eq!(k, vec!["time", "open", "high", "low", "close"]);
        assert!(o.is_empty());
        let (t, k, o) = parse_chart("draw all\nend");
        assert!(t.is_none() && k.is_empty() && o.is_empty());
        let (_, k, o) = parse_chart("takes values\noptional group   # one box per value\noptional size\n");
        assert_eq!(k, vec!["values"]);
        assert_eq!(o, vec!["group", "size"]);
    }

    #[test]
    fn project_overrides_builtin() {
        let home = tempfile::tempdir().unwrap();
        let proj = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(home.path().join("stdlib/charts")).unwrap();
        std::fs::create_dir_all(proj.path().join("charts")).unwrap();
        std::fs::write(home.path().join("stdlib/charts/line.chart"), "takes x, y\n").unwrap();
        std::fs::write(home.path().join("stdlib/charts/bar.chart"), "takes x\n").unwrap();
        std::fs::write(proj.path().join("charts/line.chart"), "title \"Mine\"\ntakes t, v\n").unwrap();
        std::fs::write(proj.path().join("charts/custom.chart"), "takes a\n").unwrap();
        let l = list(Some(home.path()), Some(proj.path()));
        let names: Vec<_> = l.iter().map(|c| c.name.as_str()).collect();
        assert!(names.contains(&"bar") && names.contains(&"custom") && names.contains(&"line"));
        let line = l.iter().find(|c| c.name == "line").unwrap();
        assert!(!line.builtin);
        assert_eq!(line.takes, vec!["t", "v"]);
        assert!(l.iter().find(|c| c.name == "bar").unwrap().builtin);
        assert_eq!(takes_for(Some(home.path()), Some(proj.path()), "line").unwrap(), vec!["t", "v"]);
        assert!(takes_for(Some(home.path()), None, "nope").is_none());
    }
}
