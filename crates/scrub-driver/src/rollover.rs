//! `load "NQ*.parquet" as nq roll "nq";`: finds the contract files, reads the rules from `rollover.toml` (project folder
//! first, then the config folder) and stitches the contracts into one continuous dataset.

use std::path::{Path, PathBuf};

use crate::data::{self, IngestReq, Ingested, SchemaInfo};
use crate::env::Env;
use crate::paths;

/// `*` and `?` wildcards, case-insensitive on Windows-style names.
fn wild(pat: &[char], name: &[char]) -> bool {
    match (pat.first(), name.first()) {
        (None, None) => true,
        (Some('*'), _) => wild(&pat[1..], name) || (!name.is_empty() && wild(pat, &name[1..])),
        (Some('?'), Some(_)) => wild(&pat[1..], &name[1..]),
        (Some(p), Some(n)) => p.eq_ignore_ascii_case(n) && wild(&pat[1..], &name[1..]),
        _ => false,
    }
}

/// The contract files named by `path`: a folder (every .csv / .parquet in it) or a pattern in the last path part.
pub fn contract_files(env: &Env, path: &str) -> Result<Vec<PathBuf>, String> {
    let full = env.resolve_path(path);
    let mut found: Vec<PathBuf> = Vec::new();
    let is_data = |p: &Path| p.is_file() && matches!(p.extension().and_then(|e| e.to_str()).map(|e| e.to_ascii_lowercase()).as_deref(), Some("csv") | Some("parquet") | Some("pq"));
    if full.is_dir() {
        for e in std::fs::read_dir(&full).map_err(|e| format!("cannot read {}: {e}", full.display()))?.flatten() {
            if is_data(&e.path()) {
                found.push(e.path());
            }
        }
    } else {
        let name = full.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_default();
        let dir = full.parent().map(|p| p.to_path_buf()).unwrap_or_default();
        if name.contains('*') || name.contains('?') {
            let pat: Vec<char> = name.chars().collect();
            let rd = std::fs::read_dir(&dir).map_err(|e| format!("cannot read {}: {e}", dir.display()))?;
            for e in rd.flatten() {
                let n: Vec<char> = e.file_name().to_string_lossy().chars().collect();
                if e.path().is_file() && wild(&pat, &n) {
                    found.push(e.path());
                }
            }
        } else if full.is_file() {
            found.push(full.clone());
        }
    }
    found.sort();
    if found.is_empty() {
        return Err(format!("no contract files match '{path}' (use a folder, or a pattern such as data/NQ*.parquet)"));
    }
    Ok(found)
}

/// Text of the rollover.toml that applies: `<project>/rollover.toml`, else the config folder's.
pub fn rules_text(env: &Env) -> Result<String, String> {
    let cands = [env.project_dir.join("rollover.toml"), paths::config_dir().join("rollover.toml")];
    for c in &cands {
        if c.is_file() {
            return std::fs::read_to_string(c).map_err(|e| format!("cannot read {}: {e}", c.display()));
        }
    }
    Err(format!("rollover.toml not found; create {} (see Help: Rollover)", cands[0].display()))
}

fn stem(p: &Path) -> String {
    p.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default()
}

/// Schema of the rolled series without reading the data: the first contract's columns plus `contract`.
pub fn probe(env: &Env, path: &str, using: Option<&str>, roll: &str) -> Result<SchemaInfo, String> {
    rules_text(env).and_then(|t| check_name(&t, roll))?;
    let files = contract_files(env, path)?;
    let explicit = using.map(|u| env.resolve_mapping(u, &files[0]));
    let m = data::load_mapping(&files[0], explicit.as_deref(), Some(&env.project_dir))?;
    let mut info = data::probe(&files[0], &m)?;
    info.rows = None;
    info.columns.push(data::ColInfo { name: "contract".into(), dtype: "text".into(), source: "rollover".into() });
    Ok(info)
}

fn check_name(text: &str, roll: &str) -> Result<(), String> {
    let doc: toml::Table = text.parse().map_err(|e| format!("rollover.toml: {e}"))?;
    match doc.get(roll) {
        Some(toml::Value::Table(_)) => Ok(()),
        _ => {
            let have: Vec<&str> = doc.iter().filter(|(_, v)| v.is_table()).map(|(k, _)| k.as_str()).collect();
            Err(format!("rollover.toml has no [{roll}] section{}", if have.is_empty() { String::new() } else { format!(" (it has: {})", have.join(", ")) }))
        }
    }
}

/// Ingests every contract file, then stitches them. Returns the rolled dataset and the first file (for display).
pub fn ingest(env: &Env, path: &str, using: Option<&str>, tz: Option<&str>, roll: &str) -> Result<(Ingested, PathBuf, Vec<String>), String> {
    let text = rules_text(env)?;
    check_name(&text, roll)?;
    let files = contract_files(env, path)?;
    let mut contracts: Vec<(String, PathBuf)> = Vec::new();
    let mut keys = Vec::new();
    for f in &files {
        let explicit = using.map(|u| env.resolve_mapping(u, f));
        let m = data::load_mapping(f, explicit.as_deref(), Some(&env.project_dir)).map_err(|e| format!("{}: {e}", f.display()))?;
        let ing = data::ingest(f, &m, &IngestReq { cache_dir: env.cache_dir.clone(), columns: vec![], tz: tz.map(String::from) }).map_err(|e| format!("{}: {e}", f.display()))?;
        keys.push(ing.key.clone());
        contracts.push((stem(f), ing.dir));
    }
    let rolled = data::roll(&contracts, &text, roll, &env.cache_dir)?;
    keys.push(rolled.key.clone());
    Ok((rolled, files[0].clone(), keys))
}
