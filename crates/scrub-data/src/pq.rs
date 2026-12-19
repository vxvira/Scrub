//! Parquet reading: footer probe, Arrow -> column conversion, parallel row-group ingest.

use std::fs::File;
use std::path::{Path, PathBuf};

use anyhow::{Context, Result, anyhow, bail};
use arrow_array::cast::AsArray;
use arrow_array::types::*;
use arrow_array::{Array, ArrayRef};
use arrow_schema::{DataType, TimeUnit as ATimeUnit};
use parquet::arrow::ProjectionMask;
use parquet::arrow::arrow_reader::{ArrowReaderMetadata, ParquetRecordBatchReaderBuilder};
use rayon::prelude::*;

use crate::coldata::{BadValue, Chunk, ColData, TextData};
use crate::fields::{parse_bool, parse_f64, parse_i64, trim_ascii};
use crate::mapping::Mapping;
use crate::plan::{ColPlan, Resolved, TimeSpec, resolve};
use crate::scol::{Meta, ScolWriter, SinkSpec};
use crate::time::{NAT, NS, TimeParser, TimeUnit, TzCtx, auto_unit, format_iso};
use crate::types::{ColInfo, Dtype, Schema};

pub struct PqPlan {
    pub path: PathBuf,
    pub meta: ArrowReaderMetadata,
    pub nrows: u64,
    pub resolved: Resolved,
    /// Storage type each source column converts to by default.
    pub natural: Vec<Dtype>,
    /// After `type = ...` overrides.
    pub dtypes: Vec<Dtype>,
    pub arrow_types: Vec<DataType>,
    pub rg_rows: Vec<usize>,
    pub rg_bytes: Vec<u64>,
    pub tz: String,
    pub warnings: Vec<String>,
    pub map_primary_time: Option<String>,
}

fn is_nested(dt: &DataType) -> bool {
    matches!(
        dt,
        DataType::List(_)
            | DataType::LargeList(_)
            | DataType::FixedSizeList(_, _)
            | DataType::ListView(_)
            | DataType::LargeListView(_)
            | DataType::Struct(_)
            | DataType::Map(_, _)
            | DataType::Union(_, _)
            | DataType::RunEndEncoded(_, _)
    )
}

/// Natural storage type of an Arrow type plus an optional note for the warnings list.
fn natural_dtype(dt: &DataType) -> Option<(Dtype, Option<&'static str>)> {
    Some(match dt {
        DataType::Boolean => (Dtype::Bool, None),
        DataType::Int8 | DataType::Int16 | DataType::Int32 | DataType::UInt8 | DataType::UInt16 => (Dtype::I32, None),
        DataType::UInt32 | DataType::Int64 | DataType::UInt64 => (Dtype::I64, None),
        DataType::Float16 | DataType::Float32 => (Dtype::F32, None),
        DataType::Float64 => (Dtype::F64, None),
        DataType::Decimal32(_, _) | DataType::Decimal64(_, _) | DataType::Decimal128(_, _) | DataType::Decimal256(_, _) => (Dtype::F64, None),
        DataType::Timestamp(_, _) | DataType::Date32 | DataType::Date64 => (Dtype::Time, None),
        DataType::Time32(_) | DataType::Time64(_) => (Dtype::I64, Some("time-of-day stored as int nanoseconds since midnight")),
        DataType::Duration(_) => (Dtype::I64, Some("duration stored as int nanoseconds")),
        DataType::Utf8
        | DataType::LargeUtf8
        | DataType::Utf8View
        | DataType::Binary
        | DataType::LargeBinary
        | DataType::BinaryView
        | DataType::FixedSizeBinary(_) => (Dtype::Text, None),
        DataType::Null => (Dtype::F64, None),
        DataType::Dictionary(_, v) => return natural_dtype(v),
        _ => return None,
    })
}

pub fn build_plan(path: &Path, map: &Mapping, tz_default: Option<&str>, projection: Option<&[String]>) -> Result<PqPlan> {
    let file = File::open(path).with_context(|| format!("cannot open '{}'", path.display()))?;
    let meta = ArrowReaderMetadata::load(&file, Default::default()).with_context(|| format!("'{}' is not a readable Parquet file", path.display()))?;
    let schema = meta.schema().clone();
    let fields = schema.fields();
    let labels: Vec<String> = fields.iter().map(|f| f.name().clone()).collect();
    let resolved = resolve(map, &labels, true, projection)?;
    let tz = map.file.tz.clone().or_else(|| tz_default.map(str::to_string)).unwrap_or_else(|| "UTC".into());
    TzCtx::new(Some(&tz)).context("time zone")?;
    let mut warnings = resolved.warnings.clone();
    let mut natural = Vec::new();
    let mut dtypes = Vec::new();
    let mut arrow_types = Vec::new();
    for (i, f) in fields.iter().enumerate() {
        let c = &resolved.cols[i];
        let dt = f.data_type().clone();
        if is_nested(&dt) {
            if c.keep {
                bail!(
                    "column '{}' has the nested type {dt}, which Scrub does not support; flatten the file, or leave the column out \
                     (list the columns you need in the .scrubmap and set keep_unmapped = false)",
                    f.name()
                );
            }
            natural.push(Dtype::Text);
            dtypes.push(Dtype::Text);
            arrow_types.push(dt);
            continue;
        }
        let Some((nat, note)) = natural_dtype(&dt) else {
            if c.keep {
                bail!("column '{}' has the unsupported Arrow type {dt}", f.name());
            }
            natural.push(Dtype::Text);
            dtypes.push(Dtype::Text);
            arrow_types.push(dt);
            continue;
        };
        if c.keep {
            if let Some(n) = note {
                warnings.push(format!("column '{}': {n}", c.name));
            }
        }
        natural.push(nat);
        dtypes.push(c.forced.unwrap_or(nat));
        arrow_types.push(dt);
    }
    let md = meta.metadata();
    let rg_rows: Vec<usize> = (0..md.num_row_groups()).map(|i| md.row_group(i).num_rows() as usize).collect();
    let rg_bytes: Vec<u64> = (0..md.num_row_groups()).map(|i| md.row_group(i).total_byte_size().max(0) as u64).collect();
    Ok(PqPlan {
        path: path.to_path_buf(),
        nrows: md.file_metadata().num_rows().max(0) as u64,
        meta,
        resolved,
        natural,
        dtypes,
        arrow_types,
        rg_rows,
        rg_bytes,
        tz,
        warnings,
        map_primary_time: map.primary_time.clone(),
    })
}

impl PqPlan {
    pub fn kept(&self) -> Vec<&ColPlan> {
        self.resolved.cols.iter().filter(|c| c.keep).collect()
    }

    pub fn schema(&self) -> Schema {
        let columns: Vec<ColInfo> =
            self.kept().iter().map(|c| ColInfo { name: c.name.clone(), dtype: self.dtypes[c.index], source: c.source.clone(), index: c.index }).collect();
        let pairs: Vec<(String, Dtype)> = columns.iter().map(|c| (c.name.clone(), c.dtype)).collect();
        let (primary_time, pw) = crate::plan::choose_primary_time(self.map_primary_time.as_deref(), &pairs);
        let mut warnings = self.warnings.clone();
        warnings.extend(pw);
        Schema { rows: Some(self.nrows), columns, primary_time, warnings }
    }
}

// ---- Arrow -> ColData -------------------------------------------------------------------------------------

struct Conv {
    data: ColData,
    nulls: u64,
    bad_note: Option<String>,
}

fn normalize(arr: &ArrayRef) -> Result<ArrayRef> {
    Ok(match arr.data_type() {
        DataType::Dictionary(_, v) => {
            let v = (**v).clone();
            let c = arrow_cast::cast(arr, &v).map_err(|e| anyhow!("dictionary column: {e}"))?;
            normalize(&c)?
        }
        DataType::Decimal32(_, _) | DataType::Decimal64(_, _) | DataType::Decimal128(_, _) | DataType::Decimal256(_, _) => {
            arrow_cast::cast(arr, &DataType::Float64).map_err(|e| anyhow!("decimal column: {e}"))?
        }
        DataType::Float16 => arrow_cast::cast(arr, &DataType::Float32).map_err(|e| anyhow!("{e}"))?,
        DataType::Null => arrow_cast::cast(arr, &DataType::Float64).map_err(|e| anyhow!("{e}"))?,
        _ => arr.clone(),
    })
}

fn unit_mult(u: &ATimeUnit) -> i64 {
    match u {
        ATimeUnit::Second => NS,
        ATimeUnit::Millisecond => 1_000_000,
        ATimeUnit::Microsecond => 1_000,
        ATimeUnit::Nanosecond => 1,
    }
}

fn is_null(arr: &dyn Array, i: usize) -> bool {
    arr.nulls().map(|n| n.is_null(i)).unwrap_or(false)
}

/// Converts one Arrow array into the natural column type. `tz` places naive timestamps and dates.
fn convert(arr0: &ArrayRef, natural: Dtype, tz: &mut TzCtx) -> Result<Conv> {
    let arr = normalize(arr0)?;
    let a: &dyn Array = arr.as_ref();
    let n = a.len();
    let nc = a.null_count();
    let mut bad = 0u64;
    let mut bad_note = None;
    let data = match a.data_type() {
        DataType::Boolean => {
            let b = a.as_boolean();
            ColData::Bool((0..n).map(|i| if b.is_valid(i) && b.value(i) { 1u8 } else { 0 }).collect())
        }
        dt @ (DataType::Int8 | DataType::Int16 | DataType::Int32 | DataType::UInt8 | DataType::UInt16 | DataType::UInt32 | DataType::Int64
        | DataType::UInt64 | DataType::Time32(_) | DataType::Time64(_) | DataType::Duration(_)) => {
            let vals: Vec<i64> = match dt {
                DataType::Int8 => a.as_primitive::<Int8Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::Int16 => a.as_primitive::<Int16Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::Int32 => a.as_primitive::<Int32Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::UInt8 => a.as_primitive::<UInt8Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::UInt16 => a.as_primitive::<UInt16Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::UInt32 => a.as_primitive::<UInt32Type>().values().iter().map(|&x| x as i64).collect(),
                DataType::Int64 => a.as_primitive::<Int64Type>().values().to_vec(),
                DataType::UInt64 => {
                    let v = a.as_primitive::<UInt64Type>().values();
                    if v.iter().any(|&x| x > i64::MAX as u64) {
                        bad_note = Some("unsigned values above the int64 range were converted to float".to_string());
                        let f: Vec<f64> = (0..n).map(|i| if is_null(a, i) { f64::NAN } else { v[i] as f64 }).collect();
                        return Ok(Conv { data: ColData::F64(f), nulls: nc as u64, bad_note });
                    }
                    v.iter().map(|&x| x as i64).collect()
                }
                DataType::Time32(u) => {
                    let m = unit_mult(u);
                    match u {
                        ATimeUnit::Second => a.as_primitive::<Time32SecondType>().values().iter().map(|&x| x as i64 * m).collect(),
                        _ => a.as_primitive::<Time32MillisecondType>().values().iter().map(|&x| x as i64 * m).collect(),
                    }
                }
                DataType::Time64(u) => {
                    let m = unit_mult(u);
                    match u {
                        ATimeUnit::Microsecond => a.as_primitive::<Time64MicrosecondType>().values().iter().map(|&x| x * m).collect(),
                        _ => a.as_primitive::<Time64NanosecondType>().values().to_vec(),
                    }
                }
                DataType::Duration(u) => {
                    let m = unit_mult(u);
                    let raw: Vec<i64> = match u {
                        ATimeUnit::Second => a.as_primitive::<DurationSecondType>().values().to_vec(),
                        ATimeUnit::Millisecond => a.as_primitive::<DurationMillisecondType>().values().to_vec(),
                        ATimeUnit::Microsecond => a.as_primitive::<DurationMicrosecondType>().values().to_vec(),
                        ATimeUnit::Nanosecond => a.as_primitive::<DurationNanosecondType>().values().to_vec(),
                    };
                    raw.into_iter().map(|x| x.saturating_mul(m)).collect()
                }
                _ => unreachable!(),
            };
            if nc > 0 {
                // integer column with nulls: promoted to float, nulls are NaN
                ColData::F64((0..n).map(|i| if is_null(a, i) { f64::NAN } else { vals[i] as f64 }).collect())
            } else if natural == Dtype::I32 {
                ColData::I32(vals.into_iter().map(|x| x as i32).collect())
            } else {
                ColData::I64(vals)
            }
        }
        DataType::Float32 => {
            let v = a.as_primitive::<Float32Type>().values();
            ColData::F32((0..n).map(|i| if is_null(a, i) { f32::NAN } else { v[i] }).collect())
        }
        DataType::Float64 => {
            let v = a.as_primitive::<Float64Type>().values();
            if nc == 0 { ColData::F64(v.to_vec()) } else { ColData::F64((0..n).map(|i| if is_null(a, i) { f64::NAN } else { v[i] }).collect()) }
        }
        DataType::Timestamp(u, zone) => {
            let m = unit_mult(u);
            let vals: &[i64] = match u {
                ATimeUnit::Second => a.as_primitive::<TimestampSecondType>().values(),
                ATimeUnit::Millisecond => a.as_primitive::<TimestampMillisecondType>().values(),
                ATimeUnit::Microsecond => a.as_primitive::<TimestampMicrosecondType>().values(),
                ATimeUnit::Nanosecond => a.as_primitive::<TimestampNanosecondType>().values(),
            };
            let naive = zone.is_none() && !tz.is_utc();
            let mut out = Vec::with_capacity(n);
            for i in 0..n {
                if is_null(a, i) {
                    out.push(NAT);
                    continue;
                }
                match vals[i].checked_mul(m) {
                    Some(x) => out.push(if naive { tz.to_utc(x).unwrap_or(NAT) } else { x }),
                    None => {
                        bad += 1;
                        out.push(NAT);
                    }
                }
            }
            if bad > 0 {
                bad_note = Some("timestamps outside the nanosecond range (years 1677-2262) were stored as NaT".to_string());
            }
            ColData::Time(out)
        }
        DataType::Date32 => {
            let v = a.as_primitive::<Date32Type>().values();
            let mut out = Vec::with_capacity(n);
            for i in 0..n {
                if is_null(a, i) {
                    out.push(NAT);
                    continue;
                }
                let x = v[i] as i64 * 86_400 * NS;
                out.push(if tz.is_utc() { x } else { tz.to_utc(x).unwrap_or(NAT) });
            }
            ColData::Time(out)
        }
        DataType::Date64 => {
            let v = a.as_primitive::<Date64Type>().values();
            let mut out = Vec::with_capacity(n);
            for i in 0..n {
                if is_null(a, i) {
                    out.push(NAT);
                    continue;
                }
                let x = v[i].saturating_mul(1_000_000);
                out.push(if tz.is_utc() { x } else { tz.to_utc(x).unwrap_or(NAT) });
            }
            ColData::Time(out)
        }
        DataType::Utf8 => text_from(n, |i| if is_null(a, i) { b"" } else { a.as_string::<i32>().value(i).as_bytes() }),
        DataType::LargeUtf8 => text_from(n, |i| if is_null(a, i) { b"" } else { a.as_string::<i64>().value(i).as_bytes() }),
        DataType::Utf8View => text_from(n, |i| if is_null(a, i) { b"" } else { a.as_string_view().value(i).as_bytes() }),
        DataType::Binary => binary_text(n, |i| if is_null(a, i) { &[] } else { a.as_binary::<i32>().value(i) }),
        DataType::LargeBinary => binary_text(n, |i| if is_null(a, i) { &[] } else { a.as_binary::<i64>().value(i) }),
        DataType::BinaryView => binary_text(n, |i| if is_null(a, i) { &[] } else { a.as_binary_view().value(i) }),
        DataType::FixedSizeBinary(_) => binary_text(n, |i| if is_null(a, i) { &[] } else { a.as_fixed_size_binary().value(i) }),
        other => bail!("unsupported Arrow type {other}"),
    };
    let _ = natural;
    Ok(Conv { data, nulls: nc as u64, bad_note })
}

fn text_from<'a>(n: usize, f: impl Fn(usize) -> &'a [u8]) -> ColData {
    let mut t = TextData::with_capacity(n, n * 8);
    for i in 0..n {
        t.push(f(i));
    }
    ColData::Text(t)
}

fn binary_text<'a>(n: usize, f: impl Fn(usize) -> &'a [u8]) -> ColData {
    let mut t = TextData::with_capacity(n, n * 8);
    for i in 0..n {
        let b = f(i);
        if std::str::from_utf8(b).is_ok() {
            t.push(b);
        } else {
            t.push(String::from_utf8_lossy(b).as_bytes());
        }
    }
    ColData::Text(t)
}

// ---- forced type overrides --------------------------------------------------------------------------------

enum Cell<'a> {
    Null,
    I(i64),
    F(f64),
    B(bool),
    T(i64),
    S(&'a [u8]),
}

fn cell(d: &ColData, i: usize) -> Cell<'_> {
    match d {
        ColData::I64(v) => Cell::I(v[i]),
        ColData::I32(v) => Cell::I(v[i] as i64),
        ColData::F64(v) => if v[i].is_nan() { Cell::Null } else { Cell::F(v[i]) },
        ColData::F32(v) => if v[i].is_nan() { Cell::Null } else { Cell::F(v[i] as f64) },
        ColData::Bool(v) => Cell::B(v[i] != 0),
        ColData::Time(v) => if v[i] == NAT { Cell::Null } else { Cell::T(v[i]) },
        ColData::Text(t) => Cell::S(t.get(i)),
    }
}

/// Converts a column to a forced type (`type = ...` on a Parquet column). Values that cannot be converted become
/// null and are counted.
fn cast_col(data: ColData, target: Dtype, spec: &TimeSpec, tzname: &str) -> Result<(ColData, u64, Option<BadValue>)> {
    if data.dtype() == target {
        return Ok((data, 0, None));
    }
    let n = data.len();
    let mut bad: Option<BadValue> = None;
    let note = |i: usize, text: String, bad: &mut Option<BadValue>| match bad {
        Some(b) => b.count += 1,
        None => *bad = Some(BadValue { count: 1, first_row: i, first_text: text }),
    };
    let mut nulls = 0u64;
    let out = match target {
        Dtype::I64 | Dtype::I32 => {
            let mut v: Vec<i64> = Vec::with_capacity(n);
            let mut has_null = false;
            let mut nan_mask = vec![false; 0];
            for i in 0..n {
                let r = match cell(&data, i) {
                    Cell::I(x) | Cell::T(x) => Some(x),
                    Cell::F(x) if x.is_finite() => Some(x as i64),
                    Cell::B(b) => Some(b as i64),
                    Cell::S(s) => {
                        let t = trim_ascii(s);
                        if t.is_empty() {
                            None
                        } else {
                            let r = parse_i64(t);
                            if r.is_none() {
                                note(i, String::from_utf8_lossy(s).into_owned(), &mut bad);
                            }
                            r
                        }
                    }
                    _ => None,
                };
                if r.is_none() {
                    if !has_null {
                        has_null = true;
                        nan_mask = vec![false; n];
                    }
                    nan_mask[i] = true;
                    nulls += 1;
                }
                v.push(r.unwrap_or(0));
            }
            if has_null {
                ColData::F64(v.iter().enumerate().map(|(i, x)| if nan_mask[i] { f64::NAN } else { *x as f64 }).collect())
            } else if target == Dtype::I32 {
                let mut out = Vec::with_capacity(n);
                for (i, x) in v.iter().enumerate() {
                    match i32::try_from(*x) {
                        Ok(y) => out.push(y),
                        Err(_) => bail!("value {x} at row {i} does not fit in int32"),
                    }
                }
                ColData::I32(out)
            } else {
                ColData::I64(v)
            }
        }
        Dtype::F64 | Dtype::F32 => {
            let mut v: Vec<f64> = Vec::with_capacity(n);
            for i in 0..n {
                let r = match cell(&data, i) {
                    Cell::I(x) | Cell::T(x) => x as f64,
                    Cell::F(x) => x,
                    Cell::B(b) => b as i64 as f64,
                    Cell::S(s) => {
                        let t = trim_ascii(s);
                        match parse_f64(t, b'.') {
                            Some(x) => x,
                            None => {
                                if !t.is_empty() {
                                    note(i, String::from_utf8_lossy(s).into_owned(), &mut bad);
                                }
                                f64::NAN
                            }
                        }
                    }
                    Cell::Null => f64::NAN,
                };
                if r.is_nan() {
                    nulls += 1;
                }
                v.push(r);
            }
            if target == Dtype::F32 { ColData::F32(v.into_iter().map(|x| x as f32).collect()) } else { ColData::F64(v) }
        }
        Dtype::Bool => {
            let mut v = Vec::with_capacity(n);
            for i in 0..n {
                let r = match cell(&data, i) {
                    Cell::I(x) => Some(x != 0),
                    Cell::F(x) => Some(x != 0.0),
                    Cell::B(b) => Some(b),
                    Cell::S(s) => {
                        let r = parse_bool(trim_ascii(s), true);
                        if r.is_none() && !s.is_empty() {
                            note(i, String::from_utf8_lossy(s).into_owned(), &mut bad);
                        }
                        r
                    }
                    _ => None,
                };
                if r.is_none() {
                    nulls += 1;
                }
                v.push(r.unwrap_or(false) as u8);
            }
            ColData::Bool(v)
        }
        Dtype::Time => {
            let tz = TzCtx::new(Some(spec.tz.as_deref().unwrap_or(tzname)))?;
            let mut parser = match &spec.format {
                Some(f) => TimeParser::with_format(f, tz)?,
                None => TimeParser::epoch(spec.unit, tz),
            };
            let mut v = Vec::with_capacity(n);
            for i in 0..n {
                let r = match cell(&data, i) {
                    Cell::I(x) => {
                        let u = spec.unit.unwrap_or_else(|| auto_unit(x));
                        x.checked_mul(u.ns())
                    }
                    Cell::F(x) => {
                        let u = spec.unit.unwrap_or(TimeUnit::S);
                        Some((x * u.ns() as f64) as i64)
                    }
                    Cell::T(x) => Some(x),
                    Cell::S(s) => {
                        let r = parser.parse(trim_ascii(s));
                        if r.is_none() && !s.is_empty() {
                            note(i, String::from_utf8_lossy(s).into_owned(), &mut bad);
                        }
                        r
                    }
                    _ => None,
                };
                if r.is_none() {
                    nulls += 1;
                }
                v.push(r.unwrap_or(NAT));
            }
            ColData::Time(v)
        }
        Dtype::Text => {
            let mut t = TextData::with_capacity(n, n * 8);
            for i in 0..n {
                match cell(&data, i) {
                    Cell::Null => t.push(b""),
                    Cell::I(x) => t.push(x.to_string().as_bytes()),
                    Cell::F(x) => t.push(x.to_string().as_bytes()),
                    Cell::B(b) => t.push(if b { b"true" } else { b"false" }),
                    Cell::T(x) => t.push(format_iso(x).as_bytes()),
                    Cell::S(s) => t.push(s),
                }
            }
            ColData::Text(t)
        }
    };
    Ok((out, nulls, bad))
}

// ---- reading ----------------------------------------------------------------------------------------------

/// Reads row group `rg` (or the first `limit` rows of the file when `rg` is None) into one chunk of the kept columns.
fn read_chunk(plan: &PqPlan, rg: Option<usize>, limit: Option<usize>, file: File) -> Result<Chunk> {
    let kept = plan.kept();
    let proj: Vec<usize> = kept.iter().map(|c| c.index).collect();
    let mut builder = ParquetRecordBatchReaderBuilder::new_with_metadata(file, plan.meta.clone()).with_batch_size(64 * 1024);
    if let Some(r) = rg {
        builder = builder.with_row_groups(vec![r]);
    }
    if let Some(l) = limit {
        builder = builder.with_limit(l);
    }
    let mask = ProjectionMask::roots(builder.parquet_schema(), proj.iter().copied());
    let reader = builder.with_projection(mask).build()?;
    let mut tzs: Vec<TzCtx> = Vec::with_capacity(kept.len());
    for c in &kept {
        tzs.push(TzCtx::new(Some(c.time.tz.as_deref().unwrap_or(&plan.tz)))?);
    }
    let mut accum: Vec<Option<ColData>> = (0..kept.len()).map(|_| None).collect();
    let mut nulls = vec![0u64; kept.len()];
    let mut bads: Vec<Option<BadValue>> = (0..kept.len()).map(|_| None).collect();
    let mut notes: Vec<String> = Vec::new();
    let mut rows = 0usize;
    for batch in reader {
        let batch = batch?;
        if batch.num_columns() != kept.len() {
            bail!("internal error: parquet batch has {} columns, expected {}", batch.num_columns(), kept.len());
        }
        for (k, c) in kept.iter().enumerate() {
            let conv = convert(batch.column(k), plan.natural[c.index], &mut tzs[k])
                .with_context(|| format!("column '{}'", c.name))?;
            let (mut data, mut nl) = (conv.data, conv.nulls);
            let target = plan.dtypes[c.index];
            if let Some(note) = conv.bad_note {
                let line = format!("column '{}': {note}", c.name);
                if !notes.contains(&line) {
                    notes.push(line);
                }
            }
            if data.dtype() != target && c.forced.is_some() {
                let (d2, n2, bad) = cast_col(data, target, &c.time, &plan.tz).with_context(|| format!("column '{}'", c.name))?;
                data = d2;
                nl = n2;
                if let Some(b) = bad {
                    match &mut bads[k] {
                        Some(e) => e.count += b.count,
                        slot @ None => *slot = Some(BadValue { first_row: rows + b.first_row, ..b }),
                    }
                }
            }
            nulls[k] += nl;
            match &mut accum[k] {
                Some(acc) => acc.append(data),
                slot @ None => *slot = Some(data),
            }
        }
        rows += batch.num_rows();
    }
    let cols: Vec<ColData> = accum
        .into_iter()
        .enumerate()
        .map(|(k, a)| a.unwrap_or_else(|| ColData::empty(plan.dtypes[kept[k].index])))
        .collect();
    Ok(Chunk { rows, cols, nulls, bad: bads, short_rows: 0, long_rows: 0, repaired_utf8: 0, notes })
}

/// First `rows` rows of the file as one chunk (for excerpts). Does not touch the cache.
pub fn read_head_chunk(plan: &PqPlan, rows: usize) -> Result<Chunk> {
    let file = File::open(&plan.path)?;
    read_chunk(plan, None, Some(rows), file)
}

pub fn ingest_parquet(plan: &PqPlan, threads: usize, chunk_bytes: usize, tmp: &Path) -> Result<Meta> {
    let kept = plan.kept();
    let threads = if threads == 0 { std::thread::available_parallelism().map(|n| n.get()).unwrap_or(4) } else { threads };
    let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().context("starting worker threads")?;
    let specs: Vec<SinkSpec> = kept
        .iter()
        .map(|c| SinkSpec { name: c.name.clone(), dtype: plan.dtypes[c.index], source: c.source.clone(), index: c.index })
        .collect();
    let _ = std::fs::remove_dir_all(tmp);
    let mut writer = ScolWriter::create(tmp, specs)?;
    let budget = (chunk_bytes as u64).saturating_mul(4).max(256 << 20);
    let n_rg = plan.rg_rows.len();
    let mut bad_total: Vec<Option<BadValue>> = vec![None; kept.len()];
    let mut notes: Vec<String> = Vec::new();
    let mut file_rows = 0u64;
    let mut next = 0usize;
    while next < n_rg {
        // Window of row groups decoded in parallel; bounded by thread count and an estimate of decoded bytes.
        let mut window = vec![next];
        let mut bytes = plan.rg_bytes[next];
        next += 1;
        while next < n_rg && window.len() < threads && bytes + plan.rg_bytes[next] <= budget {
            bytes += plan.rg_bytes[next];
            window.push(next);
            next += 1;
        }
        let chunks: Vec<Result<Chunk>> = pool.install(|| {
            window
                .par_iter()
                .map(|&rg| {
                    let f = File::open(&plan.path)?;
                    read_chunk(plan, Some(rg), None, f).with_context(|| format!("row group {rg}"))
                })
                .collect()
        });
        for ch in chunks {
            let ch = ch?;
            for (k, b) in ch.bad.iter().enumerate() {
                if let Some(b) = b {
                    match &mut bad_total[k] {
                        Some(e) => e.count += b.count,
                        slot @ None => *slot = Some(BadValue { first_row: (file_rows + b.first_row as u64) as usize, ..b.clone() }),
                    }
                }
            }
            file_rows += ch.rows as u64;
            for n in &ch.notes {
                if !notes.contains(n) {
                    notes.push(n.clone());
                }
            }
            writer.append(ch)?;
        }
    }
    let pairs = writer.columns();
    let (primary, pw) = crate::plan::choose_primary_time(plan.map_primary_time.as_deref(), &pairs);
    let mut warnings = plan.warnings.clone();
    warnings.extend(pw);
    warnings.extend(notes);
    let nulls = writer.null_counts();
    for (k, (name, dt)) in pairs.iter().enumerate() {
        if let Some(b) = &bad_total[k] {
            warnings.push(format!("column '{name}': {} value(s) could not be converted to {}; stored as null (first: '{}')", b.count, dt.user_type_name(), b.first_text));
        }
        if nulls[k] > 0 {
            let promoted = *dt == Dtype::F64 && matches!(plan.natural[kept[k].index], Dtype::I32 | Dtype::I64) && plan.dtypes[kept[k].index] != Dtype::F64;
            warnings.push(match dt {
                Dtype::Text => continue,
                Dtype::Bool => format!("column '{name}': {} null value(s) read as false", nulls[k]),
                Dtype::Time => format!("column '{name}': {} null value(s) stored as NaT (minimum int64)", nulls[k]),
                Dtype::F64 | Dtype::F32 if promoted => format!("column '{name}': {} null value(s); integer column promoted to float, nulls are NaN", nulls[k]),
                _ => format!("column '{name}': {} null value(s) stored as NaN", nulls[k]),
            });
        }
    }
    writer.finish(&plan.path, primary, &plan.tz, warnings)
}
