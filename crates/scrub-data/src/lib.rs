//! Dataset ingestion: CSV/Parquet -> `.scol` columnar cache, `.scrubmap` mappings, excerpts.
//!
//! Typical use:
//! ```no_run
//! use scrub_data::*;
//! let path = std::path::Path::new("nq_1m.csv");
//! let (map, _) = load_mapping_for(path, None, None).unwrap();
//! let entry = ingest(path, &map, &IngestOpts::new("C:/cache")).unwrap();
//! println!("{} rows in {}", entry.rows, entry.dir.display());
//! ```
//!
//! Cache layout, naming and parsing rules are specified in docs/FORMATS.md sections 3 and 4. Decisions worth knowing:
//! * `IngestOpts::cache_dir` is the cache root; entries live in `<cache_dir>/data/<key>/` (`CacheEntry::dir`).
//! * Naive timestamps use the mapping's `tz`, else `IngestOpts::tz_default`, else UTC. DST ambiguity resolves to the
//!   first occurrence; nonexistent local times shift forward by the gap (see `time.rs`).
//! * A request with a column projection reuses a full cache of the same file when one exists.

use std::path::Path;
use std::sync::atomic::{AtomicUsize, Ordering};

use anyhow::{Context, Result};

pub mod book;
pub mod coldata;
pub mod csv;
pub mod csv_ingest;
pub mod excerpt;
pub mod export;
pub mod fields;
pub mod mapping;
pub mod names;
pub mod plan;
pub mod pq;
pub mod roll;
pub mod scol;
pub mod time;
pub mod types;

pub use excerpt::{Excerpt, draft_mapping, excerpt};
pub use export::{scol_to_csv, scol_to_parquet};
pub use mapping::{ColKey, ColMap, FileOpts, HeaderMode, Mapping, load_mapping_for};
pub use names::normalize_name;
pub use types::{CacheEntry, ColInfo, Dtype, IngestOpts, Schema};

static CHUNK_BYTES: AtomicUsize = AtomicUsize::new(csv_ingest::DEFAULT_CHUNK_BYTES);

/// Window size for CSV reading (default 64 MiB). The `SCRUB_CHUNK_MB` environment variable overrides it.
pub fn set_chunk_bytes(n: usize) {
    CHUNK_BYTES.store(n.max(1 << 16), Ordering::Relaxed);
}

fn chunk_bytes() -> usize {
    if let Ok(v) = std::env::var("SCRUB_CHUNK_MB") {
        if let Ok(mb) = v.trim().parse::<f64>() {
            if mb > 0.0 {
                return (mb * 1048576.0) as usize;
            }
        }
    }
    CHUNK_BYTES.load(Ordering::Relaxed)
}

/// Cheap schema: parquet footer, or a sample of the first ~20k CSV rows.
pub fn probe(path: &Path, map: &Mapping) -> Result<Schema> {
    if excerpt::is_parquet(path)? {
        Ok(pq::build_plan(path, map, None, None)?.schema())
    } else {
        let plan = csv::build_plan(path, map, &csv::SniffOpts { tz_default: None, projection: None })?;
        Ok(plan.schema(map))
    }
}

/// `blake3(abs path, size, mtime, mapping text, ingest version)[..16 hex]`. The mapping text is canonicalized when
/// it parses, so comment and whitespace edits do not change the key.
pub fn cache_key(path: &Path, map_text: &str) -> Result<String> {
    scol::cache_key_ext(path, map_text, None, None)
}

fn effective_tz_default<'a>(map: &Mapping, opts: &'a IngestOpts) -> Option<&'a str> {
    if map.file.tz.is_some() {
        return None;
    }
    opts.tz_default.as_deref().filter(|t| !t.trim().is_empty() && !t.trim().eq_ignore_ascii_case("utc"))
}

/// Builds (or reuses) the columnar cache for `path` under `opts.cache_dir`. Idempotent and atomic: data is written
/// to a temporary directory and renamed into place only when complete.
pub fn ingest(path: &Path, map: &Mapping, opts: &IngestOpts) -> Result<CacheEntry> {
    let root = scol::data_dir(&opts.cache_dir);
    std::fs::create_dir_all(&root).with_context(|| format!("creating cache directory {}", root.display()))?;
    let map_text = map.to_text();
    let tz_def = effective_tz_default(map, opts);
    let full_key = scol::cache_key_ext(path, &map_text, None, tz_def)?;
    let hit = |key: &str| -> Option<CacheEntry> {
        let dir = root.join(key);
        scol::validate(&dir).map(|m| CacheEntry { dir, rows: m.rows, schema: m.schema(), hit: true, key: key.to_string() })
    };
    // A full cache answers any projection.
    if let Some(e) = hit(&full_key) {
        return Ok(e);
    }
    let projection = opts.columns.as_deref();
    let key = match projection {
        Some(cols) => scol::cache_key_ext(path, &map_text, Some(cols), tz_def)?,
        None => full_key,
    };
    if projection.is_some() {
        if let Some(e) = hit(&key) {
            return Ok(e);
        }
    }

    scol::sweep_stale_temps(&root);
    let tmp = scol::temp_dir_for(&root, &key);
    let run = || -> Result<scol::Meta> {
        if excerpt::is_parquet(path)? {
            let plan = pq::build_plan(path, map, tz_def, projection)?;
            pq::ingest_parquet(&plan, opts.threads, chunk_bytes(), &tmp)
        } else {
            let plan = csv::build_plan(path, map, &csv::SniffOpts { tz_default: tz_def, projection })?;
            csv_ingest::ingest_csv(path, &plan, opts.threads, chunk_bytes(), &tmp)
        }
    };
    let meta = match run() {
        Ok(m) => m,
        Err(e) => {
            let _ = std::fs::remove_dir_all(&tmp);
            return Err(e);
        }
    };
    let dir = root.join(&key);
    scol::commit(&tmp, &dir)?;
    Ok(CacheEntry { dir, rows: meta.rows, schema: meta.schema(), hit: false, key })
}
