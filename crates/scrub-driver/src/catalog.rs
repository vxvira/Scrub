//! Adapter over `scrub_lang::catalog` (the math/function catalog owned by the compiler crate): export to
//! `<cache>/catalog.json` for the app's docs search, and a consistency check for CI.

use crate::util::{path_str, write_atomic};
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::path::Path;

pub fn export_text(stdlib_dir: &Path) -> String {
    scrub_lang::catalog::export_json(stdlib_dir)
}

pub fn counts(stdlib_dir: &Path) -> (usize, usize) {
    scrub_lang::catalog::counts(stdlib_dir)
}

/// `catalog.export`: write the catalog and report counts.
pub fn export_to(stdlib_dir: &Path, out: &Path) -> Result<Json, String> {
    let text = export_text(stdlib_dir);
    // never publish something the app cannot parse
    serde_json::from_str::<Json>(&text).map_err(|e| format!("catalog export produced invalid JSON: {e}"))?;
    write_atomic(out, text.as_bytes()).map_err(|e| format!("{}: {e}", out.display()))?;
    let (functions, constants) = counts(stdlib_dir);
    Ok(json!({"path": path_str(out), "functions": functions, "constants": constants}))
}

/// Structural problems of the exported catalog (empty list = fine).
pub fn check_text(text: &str) -> Vec<String> {
    let mut problems = vec![];
    let v: Json = match serde_json::from_str(text) {
        Ok(v) => v,
        Err(e) => return vec![format!("catalog is not valid JSON: {e}")],
    };
    let mut seen: HashMap<String, String> = HashMap::new();
    let mut note = |name: &str, owner: &str, problems: &mut Vec<String>| {
        let key = name.to_ascii_lowercase();
        if let Some(prev) = seen.insert(key, owner.to_string()) {
            problems.push(format!("name '{name}' of {owner} collides with {prev}"));
        }
    };
    for (section, required) in [("functions", &["name", "sig", "summary"][..]), ("constants", &["name", "summary"][..])] {
        let Some(arr) = v.get(section).and_then(|x| x.as_array()) else {
            problems.push(format!("missing '{section}' array"));
            continue;
        };
        if arr.is_empty() {
            problems.push(format!("'{section}' is empty"));
        }
        for e in arr {
            let name = e.get("name").and_then(|x| x.as_str()).unwrap_or("");
            for r in required {
                if e.get(*r).and_then(|x| x.as_str()).is_none_or(|s| s.trim().is_empty()) {
                    problems.push(format!("{section} '{name}': empty or missing '{r}'"));
                }
            }
            if !name.is_empty() {
                note(name, &format!("{section} '{name}'"), &mut problems);
            }
            for a in e.get("aliases").and_then(|x| x.as_array()).into_iter().flatten().filter_map(|a| a.as_str()) {
                note(a, &format!("alias of {section} '{name}'"), &mut problems);
            }
        }
    }
    problems
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn check_finds_problems() {
        let ok = json!({"functions": [{"name": "sma", "aliases": ["mean_ma"], "sig": "sma(x, n)", "summary": "avg"}], "constants": [{"name": "pi", "summary": "3.14"}]});
        assert!(check_text(&ok.to_string()).is_empty());
        let bad = json!({"functions": [
            {"name": "sma", "sig": "sma(x)", "summary": "a"},
            {"name": "SMA", "sig": "x", "summary": ""},
            {"name": "ema", "aliases": ["sma"], "sig": "ema(x)", "summary": "e"}],
            "constants": []});
        let p = check_text(&bad.to_string());
        assert!(p.iter().any(|m| m.contains("collides")), "{p:?}");
        assert!(p.iter().any(|m| m.contains("empty or missing 'summary'")), "{p:?}");
        assert!(p.iter().any(|m| m.contains("'constants' is empty")), "{p:?}");
        assert!(!check_text("{").is_empty());
    }

    #[test]
    fn export_writes_parseable_file() {
        let t = tempfile::tempdir().unwrap();
        let home = crate::paths::find_home().expect("repo home");
        let out = t.path().join("catalog.json");
        let r = export_to(&home.join("stdlib"), &out).unwrap();
        assert!(r["functions"].as_u64().unwrap() > 0);
        let parsed: Json = serde_json::from_str(&std::fs::read_to_string(&out).unwrap()).unwrap();
        assert_eq!(parsed["version"], 1);
    }
}
