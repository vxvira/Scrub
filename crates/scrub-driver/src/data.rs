//! Thin adapter over `scrub-data`. Everything else in the driver talks to this module only, so a change in the
//! scrub-data API is a change of one `backend` block. Without the `data` cargo feature every call reports that
//! datasets are unavailable (used while scrub-data was still being written).

use serde_json::Value as Json;
use std::path::{Path, PathBuf};

#[derive(Clone, Debug)]
pub struct ColInfo {
    pub name: String,
    /// storage dtype text: f64 f32 i64 i32 bool time text
    pub dtype: String,
    pub source: String,
}

#[derive(Clone, Debug, Default)]
pub struct SchemaInfo {
    pub rows: Option<u64>,
    pub columns: Vec<ColInfo>,
    pub primary_time: Option<String>,
    pub warnings: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct Ingested {
    pub dir: PathBuf,
    pub rows: u64,
    pub key: String,
    pub hit: bool,
    pub schema: SchemaInfo,
}

#[derive(Clone, Debug, Default)]
pub struct IngestReq {
    pub cache_dir: PathBuf,
    /// projection (mapped names); empty = all columns
    pub columns: Vec<String>,
    pub tz: Option<String>,
}

pub use backend::MapHandle;

impl MapHandle {
    /// Text identifying the effective mapping (for in-process memo keys).
    pub fn fingerprint(&self) -> String {
        backend::fingerprint(self)
    }
    pub fn source_path(&self) -> Option<&Path> {
        self.path.as_deref()
    }
}

pub fn load_mapping(data_path: &Path, explicit: Option<&Path>, project_dir: Option<&Path>) -> Result<MapHandle, String> {
    backend::load_mapping(data_path, explicit, project_dir)
}
pub fn parse_mapping(text: &str) -> Result<MapHandle, String> {
    backend::parse_mapping(text)
}
pub fn probe(path: &Path, m: &MapHandle) -> Result<SchemaInfo, String> {
    backend::probe(path, m)
}
pub fn ingest(path: &Path, m: &MapHandle, req: &IngestReq) -> Result<Ingested, String> {
    let r = backend::ingest(path, m, req)?;
    // LRU bookkeeping for the cache evictor
    let _ = std::fs::write(r.dir.join(".used"), crate::util::now_ms().to_string());
    Ok(r)
}
pub fn excerpt(path: &Path, m: Option<&MapHandle>, rows: usize) -> Result<Json, String> {
    backend::excerpt(path, m, rows)
}
pub fn draft(path: &Path) -> Result<String, String> {
    backend::draft(path)
}
pub fn scol_to_csv(dir: &Path, out: &Path) -> Result<(), String> {
    backend::scol_to_csv(dir, out)
}
pub fn scol_to_parquet(dir: &Path, out: &Path) -> Result<(), String> {
    backend::scol_to_parquet(dir, out)
}
pub fn cache_key(path: &Path, m: &MapHandle) -> Result<String, String> {
    backend::cache_key(path, m)
}
/// Builds the tick table of an order-book (market-by-order) parquet file with one section of an mbo.toml.
pub fn book(path: &Path, rules_text: &str, rule_name: &str, needed: &[String], cache_dir: &Path) -> Result<Ingested, String> {
    let r = backend::book(path, rules_text, rule_name, needed, cache_dir)?;
    let _ = std::fs::write(r.dir.join(".used"), crate::util::now_ms().to_string());
    Ok(r)
}
/// Stitches already ingested contract caches (name, scol dir) into one continuous dataset using one section of a rollover.toml.
pub fn roll(contracts: &[(String, PathBuf)], rules_text: &str, rule_name: &str, cache_dir: &Path) -> Result<Ingested, String> {
    let r = backend::roll(contracts, rules_text, rule_name, cache_dir)?;
    let _ = std::fs::write(r.dir.join(".used"), crate::util::now_ms().to_string());
    Ok(r)
}
/// Output columns of the order-book loader.
pub fn book_columns() -> Vec<ColInfo> {
    backend::schema_columns()
}
pub fn available() -> bool {
    backend::AVAILABLE
}

#[cfg(not(feature = "data"))]
mod backend {
    use super::*;

    pub const AVAILABLE: bool = false;
    const NA: &str = "dataset support is not built into this scrub binary (scrub-data not linked)";

    #[derive(Clone, Debug)]
    pub struct MapHandle {
        pub path: Option<PathBuf>,
        pub text: String,
    }
    pub fn fingerprint(m: &MapHandle) -> String {
        m.text.clone()
    }
    pub fn load_mapping(_d: &Path, explicit: Option<&Path>, _p: Option<&Path>) -> Result<MapHandle, String> {
        Ok(MapHandle { path: explicit.map(|p| p.to_path_buf()), text: explicit.and_then(|p| std::fs::read_to_string(p).ok()).unwrap_or_default() })
    }
    pub fn parse_mapping(text: &str) -> Result<MapHandle, String> {
        Ok(MapHandle { path: None, text: text.to_string() })
    }
    pub fn probe(_p: &Path, _m: &MapHandle) -> Result<SchemaInfo, String> {
        Err(NA.into())
    }
    pub fn ingest(_p: &Path, _m: &MapHandle, _r: &IngestReq) -> Result<Ingested, String> {
        Err(NA.into())
    }
    pub fn excerpt(_p: &Path, _m: Option<&MapHandle>, _rows: usize) -> Result<Json, String> {
        Err(NA.into())
    }
    pub fn draft(_p: &Path) -> Result<String, String> {
        Err(NA.into())
    }
    pub fn scol_to_csv(_d: &Path, _o: &Path) -> Result<(), String> {
        Err(NA.into())
    }
    pub fn scol_to_parquet(_d: &Path, _o: &Path) -> Result<(), String> {
        Err(NA.into())
    }
    pub fn cache_key(_p: &Path, _m: &MapHandle) -> Result<String, String> {
        Err(NA.into())
    }
    pub fn schema_columns() -> Vec<ColInfo> {
        vec![]
    }
    pub fn book(_p: &Path, _t: &str, _n: &str, _c: &[String], _d: &Path) -> Result<Ingested, String> {
        Err(NA.into())
    }
    pub fn roll(_c: &[(String, PathBuf)], _t: &str, _n: &str, _d: &Path) -> Result<Ingested, String> {
        Err(NA.into())
    }
}

#[cfg(feature = "data")]
mod backend {
    use super::*;
    use scrub_data as sd;

    pub const AVAILABLE: bool = true;

    #[derive(Clone, Debug)]
    pub struct MapHandle {
        pub path: Option<PathBuf>,
        pub inner: sd::mapping::Mapping,
        pub text: String,
    }
    pub fn fingerprint(m: &MapHandle) -> String {
        m.text.clone()
    }

    fn conv(s: sd::types::Schema) -> SchemaInfo {
        SchemaInfo {
            rows: s.rows,
            columns: s.columns.into_iter().map(|c| ColInfo { name: c.name, dtype: c.dtype.as_str().to_string(), source: c.source }).collect(),
            primary_time: s.primary_time,
            warnings: s.warnings,
        }
    }

    pub fn load_mapping(data: &Path, explicit: Option<&Path>, project: Option<&Path>) -> Result<MapHandle, String> {
        let (m, path) = sd::mapping::load_mapping_for(data, explicit, project).map_err(|e| format!("{e:#}"))?;
        let text = m.to_text();
        Ok(MapHandle { path, inner: m, text })
    }
    pub fn parse_mapping(text: &str) -> Result<MapHandle, String> {
        let m = sd::mapping::Mapping::parse(text).map_err(|e| format!("{e:#}"))?;
        Ok(MapHandle { path: None, inner: m, text: text.to_string() })
    }
    pub fn probe(p: &Path, m: &MapHandle) -> Result<SchemaInfo, String> {
        sd::probe(p, &m.inner).map(conv).map_err(|e| format!("{e:#}"))
    }
    pub fn ingest(p: &Path, m: &MapHandle, r: &IngestReq) -> Result<Ingested, String> {
        let mut o = sd::types::IngestOpts::new(&r.cache_dir);
        o.columns = if r.columns.is_empty() { None } else { Some(r.columns.clone()) };
        o.tz_default = r.tz.clone();
        let e = sd::ingest(p, &m.inner, &o).map_err(|e| format!("{e:#}"))?;
        Ok(Ingested { dir: e.dir, rows: e.rows, key: e.key, hit: e.hit, schema: conv(e.schema) })
    }
    pub fn excerpt(p: &Path, m: Option<&MapHandle>, rows: usize) -> Result<Json, String> {
        let e = sd::excerpt(p, m.map(|m| &m.inner), rows).map_err(|e| format!("{e:#}"))?;
        serde_json::to_value(&e).map_err(|e| e.to_string())
    }
    pub fn draft(p: &Path) -> Result<String, String> {
        sd::draft_mapping(p).map_err(|e| format!("{e:#}"))
    }
    pub fn scol_to_csv(d: &Path, o: &Path) -> Result<(), String> {
        sd::scol_to_csv(d, o).map_err(|e| format!("{e:#}"))
    }
    pub fn scol_to_parquet(d: &Path, o: &Path) -> Result<(), String> {
        sd::scol_to_parquet(d, o).map_err(|e| format!("{e:#}"))
    }
    pub fn cache_key(p: &Path, m: &MapHandle) -> Result<String, String> {
        sd::cache_key(p, &m.inner.to_text()).map_err(|e| format!("{e:#}"))
    }
    pub fn book(path: &Path, rules_text: &str, rule_name: &str, needed: &[String], cache_dir: &Path) -> Result<Ingested, String> {
        let rules = sd::book::BookRules::parse(rules_text, rule_name).map_err(|e| format!("{e:#}"))?;
        let e = sd::book::build(path, &rules, needed, cache_dir).map_err(|e| format!("{e:#}"))?;
        Ok(Ingested { dir: e.dir, rows: e.rows, key: e.key, hit: e.hit, schema: conv(e.schema) })
    }
    pub fn schema_columns() -> Vec<ColInfo> {
        sd::book::schema_columns().into_iter().map(|(n, d)| ColInfo { name: n.to_string(), dtype: d.as_str().to_string(), source: "order book".into() }).collect()
    }
    pub fn roll(contracts: &[(String, PathBuf)], rules_text: &str, rule_name: &str, cache_dir: &Path) -> Result<Ingested, String> {
        let rules = sd::roll::RollRules::parse(rules_text, rule_name).map_err(|e| format!("{e:#}"))?;
        let cs: Vec<sd::roll::Contract> = contracts.iter().map(|(n, d)| sd::roll::Contract { name: n.clone(), dir: d.clone() }).collect();
        let e = sd::roll::roll(&cs, &rules, cache_dir).map_err(|e| format!("{e:#}"))?;
        Ok(Ingested { dir: e.dir, rows: e.rows, key: e.key, hit: e.hit, schema: conv(e.schema) })
    }
}
