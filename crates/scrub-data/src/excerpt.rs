//! Data excerpts (docs/PROTOCOL.md `Excerpt`) and starter `.scrubmap` drafts.

use std::fs::File;
use std::io::Read;
use std::path::Path;

use anyhow::{Context, Result};
use arrow_cast::display::{ArrayFormatter, FormatOptions};
use parquet::arrow::arrow_reader::ParquetRecordBatchReaderBuilder;
use serde::Serialize;
use serde_json::{Value, json};

use crate::coldata::{ColData, Chunk};
use crate::csv::{CsvPlan, ParseParams, SniffOpts, build_plan, field_text, lossy, parse_chunk, parse_row, parse_setup};
use crate::mapping::Mapping;
use crate::pq;
use crate::time::{NAT, format_iso};
use crate::types::Dtype;

#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Excerpt {
    pub kind: String,
    pub rows_total: Option<u64>,
    pub raw: RawPart,
    pub mapped: MappedPart,
    pub warnings: Vec<String>,
}

#[derive(Clone, Debug, Serialize)]
pub struct RawPart {
    pub header: bool,
    pub delimiter: String,
    pub columns: Vec<RawCol>,
    pub rows: Vec<Vec<String>>,
}

#[derive(Clone, Debug, Serialize)]
pub struct RawCol {
    pub index: usize,
    pub label: String,
}

#[derive(Clone, Debug, Serialize)]
pub struct MappedPart {
    pub columns: Vec<MappedCol>,
    pub rows: Vec<Vec<Value>>,
}

#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct MappedCol {
    pub index: usize,
    pub source: String,
    pub name: String,
    pub dtype: String,
    pub mapped_by: String,
}

pub fn is_parquet(path: &Path) -> Result<bool> {
    let mut f = File::open(path).with_context(|| format!("cannot open '{}'", path.display()))?;
    let mut magic = [0u8; 4];
    let n = f.read(&mut magic)?;
    if n == 4 && &magic == b"PAR1" {
        return Ok(true);
    }
    let ext = path.extension().map(|e| e.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
    Ok(ext == "parquet" || ext == "pq")
}

fn json_cell(d: &ColData, i: usize) -> Value {
    match d {
        ColData::I64(v) => json!(v[i]),
        ColData::I32(v) => json!(v[i]),
        ColData::F64(v) => if v[i].is_finite() { json!(v[i]) } else { Value::Null },
        ColData::F32(v) => if v[i].is_finite() { json!(v[i]) } else { Value::Null },
        ColData::Bool(v) => json!(v[i] != 0),
        ColData::Time(v) => if v[i] == NAT { Value::Null } else { Value::String(format_iso(v[i])) },
        ColData::Text(t) => Value::String(lossy(t.get(i))),
    }
}

fn chunk_rows(chunk: &Chunk) -> Vec<Vec<Value>> {
    (0..chunk.rows).map(|r| chunk.cols.iter().map(|c| json_cell(c, r)).collect()).collect()
}

/// Counts data rows of a mid-sized CSV by streaming (quotes respected). Blank lines count; good enough for a header
/// line in the UI.
fn count_rows(path: &Path, plan: &CsvPlan) -> Result<u64> {
    let mut f = File::open(path)?;
    std::io::Seek::seek(&mut f, std::io::SeekFrom::Start(plan.layout.data_start))?;
    let q = plan.layout.dialect.quote;
    let mut buf = vec![0u8; 4 << 20];
    let (mut inside, mut rows, mut last_was_nl, mut any) = (false, 0u64, true, false);
    loop {
        let n = f.read(&mut buf)?;
        if n == 0 {
            break;
        }
        any = true;
        let b = &buf[..n];
        match q {
            None => rows += memchr::memchr_iter(b'\n', b).count() as u64,
            Some(q) => {
                for i in memchr::memchr2_iter(b'\n', q, b) {
                    if b[i] == q {
                        inside = !inside;
                    } else if !inside {
                        rows += 1;
                    }
                }
            }
        }
        last_was_nl = b[n - 1] == b'\n';
    }
    if any && !last_was_nl {
        rows += 1;
    }
    Ok(rows)
}

pub fn excerpt_csv(path: &Path, map: &Mapping, rows: usize) -> Result<Excerpt> {
    let plan = build_plan(path, map, &SniffOpts { tz_default: None, projection: None })?;
    let lay = &plan.layout;
    let q = lay.dialect.quote.unwrap_or(0);
    let delim = (lay.dialect.delim as char).to_string();
    let schema = plan.schema(map);
    let mut warnings = schema.warnings.clone();
    warnings.extend(plan.resolved.notes.iter().cloned());

    let n = rows.min(plan.head_row_ends.len());
    let end = if n == 0 { plan.head_data_start } else { plan.head_row_ends[n - 1] };
    let slice = &plan.head[plan.head_data_start.min(end)..end];

    // raw rows
    let mut raw_rows = Vec::with_capacity(n);
    {
        let mut pos = 0;
        let mut spans = Vec::new();
        let mut scratch = Vec::new();
        while pos < slice.len() && raw_rows.len() < n {
            if let Some(c) = &lay.dialect.comment {
                if slice[pos..].starts_with(c) {
                    pos = memchr::memchr(b'\n', &slice[pos..]).map(|i| pos + i + 1).unwrap_or(slice.len());
                    continue;
                }
            }
            pos = parse_row(slice, pos, &lay.dialect, &mut spans);
            if spans.len() == 1 && spans[0].start == spans[0].end && !spans[0].quoted {
                continue;
            }
            let mut row: Vec<String> = spans.iter().map(|s| lossy(field_text(slice, s, q, &mut scratch))).collect();
            row.resize(lay.ncols.max(row.len().min(lay.ncols)), String::new());
            row.truncate(lay.ncols);
            raw_rows.push(row);
        }
    }

    // mapped rows through the real parser, so they show exactly what ingest would store
    let mut mapped_rows = Vec::new();
    let mut mapped_cols = Vec::new();
    if !lay.empty {
        let (specs, field_map, _kept_src) = parse_setup(&plan, &[])?;
        let params = ParseParams {
            dialect: &lay.dialect,
            ncols: lay.ncols,
            field_map: &field_map,
            specs: &specs,
            nulls: &plan.nulls,
            decimal: plan.decimal,
            est_row_bytes: plan.avg_row_bytes,
        };
        let res = parse_chunk(slice, &params);
        mapped_rows = chunk_rows(&res.chunk);
        for c in plan.resolved.cols.iter().filter(|c| c.keep) {
            mapped_cols.push(MappedCol {
                index: c.index,
                source: c.source.clone(),
                name: c.name.clone(),
                dtype: plan.init[c.index].user_type_name().to_string(),
                mapped_by: if c.mapped { "map" } else { "auto" }.to_string(),
            });
        }
    }

    let rows_total = if plan.head_eof {
        Some(plan.head_row_ends.len() as u64)
    } else if plan.file_len <= (128 << 20) {
        count_rows(path, &plan).ok().map(|c| c.saturating_sub(if lay.header { 1 } else { 0 }))
    } else {
        None
    };

    Ok(Excerpt {
        kind: "csv".into(),
        rows_total,
        raw: RawPart {
            header: lay.header,
            delimiter: delim,
            columns: lay.labels.iter().enumerate().map(|(i, l)| RawCol { index: i, label: l.clone() }).collect(),
            rows: raw_rows,
        },
        mapped: MappedPart { columns: mapped_cols, rows: mapped_rows },
        warnings,
    })
}

pub fn excerpt_parquet(path: &Path, map: &Mapping, rows: usize) -> Result<Excerpt> {
    let plan = pq::build_plan(path, map, None, None)?;
    let schema = plan.schema();
    let mut warnings = schema.warnings.clone();
    warnings.extend(plan.resolved.notes.iter().cloned());
    let chunk = pq::read_head_chunk(&plan, rows)?;
    let mapped_rows = chunk_rows(&chunk);
    let mapped_cols: Vec<MappedCol> = plan
        .kept()
        .iter()
        .map(|c| MappedCol {
            index: c.index,
            source: c.source.clone(),
            name: c.name.clone(),
            dtype: plan.dtypes[c.index].user_type_name().to_string(),
            mapped_by: if c.mapped { "map" } else { "auto" }.to_string(),
        })
        .collect();

    // raw: every source column as display text
    let file = File::open(path)?;
    let reader = ParquetRecordBatchReaderBuilder::new_with_metadata(file, plan.meta.clone()).with_limit(rows).with_batch_size(rows.max(1)).build()?;
    let mut raw_rows: Vec<Vec<String>> = Vec::new();
    let opts = FormatOptions::default().with_display_error(true);
    for batch in reader {
        let batch = batch?;
        let fmts: Vec<ArrayFormatter> = batch.columns().iter().map(|a| ArrayFormatter::try_new(a.as_ref(), &opts)).collect::<std::result::Result<_, _>>()?;
        for r in 0..batch.num_rows() {
            if raw_rows.len() >= rows {
                break;
            }
            raw_rows.push(fmts.iter().map(|f| f.value(r).to_string()).collect());
        }
    }
    Ok(Excerpt {
        kind: "parquet".into(),
        rows_total: Some(plan.nrows),
        raw: RawPart {
            header: true,
            delimiter: String::new(),
            columns: plan.resolved.cols.iter().map(|c| RawCol { index: c.index, label: c.label.clone() }).collect(),
            rows: raw_rows,
        },
        mapped: MappedPart { columns: mapped_cols, rows: mapped_rows },
        warnings,
    })
}

pub fn excerpt(path: &Path, map: Option<&Mapping>, rows: usize) -> Result<Excerpt> {
    let empty = Mapping::empty();
    let map = map.unwrap_or(&empty);
    let rows = rows.clamp(1, 10_000);
    if is_parquet(path)? { excerpt_parquet(path, map, rows) } else { excerpt_csv(path, map, rows) }
}

// ---- draft mapping ----------------------------------------------------------------------------------------

/// Bare TOML key when possible. Digit-only header text stays quoted so it reads as a header name, not an index.
fn toml_key(k: &str) -> String {
    let bare = !k.is_empty() && k.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-');
    if bare && !k.bytes().all(|b| b.is_ascii_digit()) { k.to_string() } else { q(k) }
}

fn q(s: &str) -> String {
    Value::String(s.to_string()).to_string()
}

fn example_of(v: &Value) -> String {
    let s = match v {
        Value::Null => "(empty)".to_string(),
        Value::String(s) => s.clone(),
        other => other.to_string(),
    };
    if s.chars().count() > 28 { s.chars().take(28).collect::<String>() + "..." } else { s }
}

/// Starter `.scrubmap` for a data file: detected file options, every column with its auto name, and a comment with
/// the detected type and a sample value. Parsing the result yields the same names the auto mapping uses.
pub fn draft_mapping(data_path: &Path) -> Result<String> {
    let name = data_path.file_name().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
    let mut o = String::new();
    o.push_str(&format!("# Column mapping for {name}\n"));
    o.push_str("# Generated by Scrub. Left of '=' is the column in the file (header text, or 0-based index when the file has\n");
    o.push_str("# no header); right of '=' is the name your programs use. Edit the names, delete lines you do not care about.\n");
    o.push_str("# For a time column that needs a format, replace its line with a table:\n");
    o.push_str("#   [columns.stamp]\n#   source = \"Trade Date\"\n#   type = \"time\"\n#   format = \"%m/%d/%Y %H:%M\"\n\n");
    o.push_str("version = 1\n\n");
    let empty = Mapping::empty();
    let defaults = &empty.file;
    let (has_header, rows_info): (bool, Vec<(String, String, Dtype, String)>);
    if is_parquet(data_path)? {
        let plan = pq::build_plan(data_path, &empty, None, None)?;
        let chunk = pq::read_head_chunk(&plan, 1).ok();
        let kept = plan.kept();
        rows_info = kept
            .iter()
            .enumerate()
            .map(|(k, c)| {
                let ex = chunk.as_ref().filter(|ch| ch.rows > 0).map(|ch| example_of(&json_cell(&ch.cols[k], 0))).unwrap_or_default();
                (c.source.clone(), c.name.clone(), plan.dtypes[c.index], ex)
            })
            .collect();
        has_header = true;
        o.push_str("[file]\n# Parquet files carry their own schema; only tz applies (zone for timestamps stored without one).\n# tz = \"UTC\"\n\n");
    } else {
        let plan = build_plan(data_path, &empty, &SniffOpts { tz_default: None, projection: None })?;
        let lay = &plan.layout;
        let q_ = lay.dialect.quote.unwrap_or(0);
        let mut scratch = Vec::new();
        let mut spans = Vec::new();
        let first_row: Vec<String> = if !plan.head_row_ends.is_empty() {
            parse_row(&plan.head, plan.head_data_start, &lay.dialect, &mut spans);
            spans.iter().map(|s| lossy(field_text(&plan.head, s, q_, &mut scratch))).collect()
        } else {
            vec![]
        };
        rows_info = plan
            .resolved
            .cols
            .iter()
            .map(|c| (c.source.clone(), c.name.clone(), plan.init[c.index], first_row.get(c.index).cloned().map(|s| example_of(&Value::String(s))).unwrap_or_default()))
            .collect();
        has_header = lay.header;
        o.push_str("[file]\n");
        o.push_str(&format!("header = {}                       # detected\n", lay.header));
        o.push_str(&format!("delimiter = {}                    # detected\n", q(&(lay.dialect.delim as char).to_string().replace('\t', "\t"))));
        o.push_str(&format!("quote = {}\n", q(&(defaults.quote.unwrap_or(b'"') as char).to_string())));
        o.push_str("skip_rows = 0\n# comment = \"#\"                   # skip lines starting with this\n");
        let nulls: Vec<String> = defaults.null_values.iter().map(|s| q(s)).collect();
        o.push_str(&format!("null_values = [{}]\n", nulls.join(", ")));
        o.push_str("# decimal = \",\"                    # for 1,5 style numbers\n");
        o.push_str("# tz = \"UTC\"                        # zone of timestamps that carry no offset, e.g. \"America/New_York\"\n\n");
    }
    o.push_str("[columns]\n");
    let mut first_time: Option<String> = None;
    for (i, (source, name, dt, ex)) in rows_info.iter().enumerate() {
        let key = if has_header { toml_key(source) } else { i.to_string() };
        o.push_str(&format!("{key} = {}  # {}{}\n", q(name), dt.user_type_name(), if ex.is_empty() { String::new() } else { format!(", e.g. {ex}") }));
        if first_time.is_none() && *dt == Dtype::Time {
            first_time = Some(name.clone());
        }
    }
    o.push_str("\n[options]\nkeep_unmapped = true\n");
    match first_time {
        Some(t) => o.push_str(&format!("primary_time = {}               # column that clock/day/hour derive from\n", q(&t))),
        None => o.push_str("# primary_time = \"name\"             # column that clock/day/hour derive from (default: first time column)\n"),
    }
    Ok(o)
}
