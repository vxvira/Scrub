//! `load "mbo.parquet" as ticks book "mbo";`: tick prices (and best bid / ask) built from market-by-order data, using
//! one section of `mbo.toml` (project folder first, then the config folder).

use std::path::PathBuf;

use crate::data::{self, Ingested, SchemaInfo};
use crate::env::Env;
use crate::paths;

pub fn rules_text(env: &Env) -> Result<String, String> {
    let cands = [env.project_dir.join("mbo.toml"), paths::config_dir().join("mbo.toml")];
    for c in &cands {
        if c.is_file() {
            return std::fs::read_to_string(c).map_err(|e| format!("cannot read {}: {e}", c.display()));
        }
    }
    Err(format!("mbo.toml not found; create {} (see Help: Order-book data)", cands[0].display()))
}

/// Columns of the loader's output; the file is not opened.
pub fn probe(env: &Env, _path: &str, rules: &str) -> Result<SchemaInfo, String> {
    let text = rules_text(env)?;
    let doc: toml::Table = text.parse().map_err(|e| format!("mbo.toml: {e}"))?;
    if !matches!(doc.get(rules), Some(toml::Value::Table(_))) {
        let have: Vec<&str> = doc.iter().filter(|(_, v)| v.is_table()).map(|(k, _)| k.as_str()).collect();
        return Err(format!("mbo.toml has no [{rules}] section{}", if have.is_empty() { String::new() } else { format!(" (it has: {})", have.join(", ")) }));
    }
    Ok(SchemaInfo { rows: None, columns: data::book_columns(), primary_time: Some("ts".into()), warnings: vec![] })
}

pub fn ingest(env: &Env, path: &str, rules: &str, needed: &[String]) -> Result<(Ingested, PathBuf), String> {
    let file = env.resolve_path(path);
    if !file.is_file() {
        return Err(format!("file not found: {}", file.display()));
    }
    let text = rules_text(env)?;
    let ing = data::book(&file, &text, rules, needed, &env.cache_dir)?;
    Ok((ing, file))
}
