//! `.scol` -> CSV / Parquet (used by the `save` statement and for tests).

use std::fs::File;
use std::io::{BufWriter, Write};
use std::path::Path;
use std::sync::Arc;

use anyhow::{Context, Result};
use arrow_array::{ArrayRef, BooleanArray, Float32Array, Float64Array, Int32Array, Int64Array, RecordBatch, StringArray, TimestampNanosecondArray};
use arrow_schema::{DataType, Field, Schema, TimeUnit};
use parquet::arrow::ArrowWriter;
use parquet::basic::{Compression, ZstdLevel};
use parquet::file::properties::WriterProperties;

use crate::scol::{ScolColumn, ScolTable};
use crate::time::{NAT, format_iso};
use crate::types::Dtype;

fn csv_field(out: &mut Vec<u8>, s: &[u8]) {
    let needs = s.iter().any(|&b| b == b',' || b == b'"' || b == b'\n' || b == b'\r') || s.first() == Some(&b' ') || s.last() == Some(&b' ');
    if !needs {
        out.extend_from_slice(s);
        return;
    }
    out.push(b'"');
    for &b in s {
        if b == b'"' {
            out.push(b'"');
        }
        out.push(b);
    }
    out.push(b'"');
}

fn write_f64(out: &mut Vec<u8>, x: f64) {
    if x.is_nan() {
        return;
    }
    let a = x.abs();
    let s = if x.is_infinite() {
        if x > 0.0 { "inf".to_string() } else { "-inf".to_string() }
    } else if a >= 1e16 || (a != 0.0 && a < 1e-5) {
        format!("{x:e}")
    } else {
        format!("{x}")
    };
    out.extend_from_slice(s.as_bytes());
}

/// Writes the cache as CSV: ISO-8601 UTC times, empty fields for nulls (NaN, NaT), `true`/`false` for booleans.
pub fn scol_to_csv(dir: &Path, out: &Path) -> Result<()> {
    let t = ScolTable::open(dir)?;
    let f = File::create(out).with_context(|| format!("cannot create '{}'", out.display()))?;
    let mut w = BufWriter::with_capacity(1 << 20, f);
    let mut line = Vec::with_capacity(256);
    for (i, c) in t.cols.iter().enumerate() {
        if i > 0 {
            line.push(b',');
        }
        csv_field(&mut line, c.meta.name.as_bytes());
    }
    line.push(b'\n');
    w.write_all(&line)?;
    let rows = t.rows();
    let mut buf = Vec::with_capacity(1 << 20);
    for r in 0..rows {
        for (i, c) in t.cols.iter().enumerate() {
            if i > 0 {
                buf.push(b',');
            }
            match c.dtype() {
                Dtype::I64 => buf.extend_from_slice(c.i64s()[r].to_string().as_bytes()),
                Dtype::I32 => buf.extend_from_slice(c.i32s()[r].to_string().as_bytes()),
                Dtype::F64 => write_f64(&mut buf, c.f64s()[r]),
                Dtype::F32 => write_f64(&mut buf, c.f32s()[r] as f64),
                Dtype::Bool => buf.extend_from_slice(if c.bools()[r] != 0 { b"true" } else { b"false" }),
                Dtype::Time => {
                    let v = c.times()[r];
                    if v != NAT {
                        buf.extend_from_slice(format_iso(v).as_bytes());
                    }
                }
                Dtype::Text => csv_field(&mut buf, c.text_bytes(r)),
            }
        }
        buf.push(b'\n');
        if buf.len() >= (1 << 20) - 4096 {
            w.write_all(&buf)?;
            buf.clear();
        }
    }
    w.write_all(&buf)?;
    w.flush()?;
    Ok(())
}

fn arrow_type(d: Dtype) -> DataType {
    match d {
        Dtype::I64 => DataType::Int64,
        Dtype::I32 => DataType::Int32,
        Dtype::F64 => DataType::Float64,
        Dtype::F32 => DataType::Float32,
        Dtype::Bool => DataType::Boolean,
        Dtype::Time => DataType::Timestamp(TimeUnit::Nanosecond, Some("UTC".into())),
        Dtype::Text => DataType::Utf8,
    }
}

fn array_for(c: &ScolColumn, lo: usize, hi: usize) -> ArrayRef {
    match c.dtype() {
        Dtype::I64 => Arc::new(Int64Array::from(c.i64s()[lo..hi].to_vec())),
        Dtype::I32 => Arc::new(Int32Array::from(c.i32s()[lo..hi].to_vec())),
        Dtype::F64 => Arc::new(Float64Array::from_iter(c.f64s()[lo..hi].iter().map(|&x| if x.is_nan() { None } else { Some(x) }))),
        Dtype::F32 => Arc::new(Float32Array::from_iter(c.f32s()[lo..hi].iter().map(|&x| if x.is_nan() { None } else { Some(x) }))),
        Dtype::Bool => Arc::new(BooleanArray::from(c.bools()[lo..hi].iter().map(|&b| b != 0).collect::<Vec<_>>())),
        Dtype::Time => Arc::new(
            TimestampNanosecondArray::from_iter(c.times()[lo..hi].iter().map(|&x| if x == NAT { None } else { Some(x) })).with_timezone("UTC"),
        ),
        Dtype::Text => Arc::new(StringArray::from_iter_values((lo..hi).map(|i| c.text(i)))),
    }
}

/// Writes the cache as a zstd-compressed Parquet file; times are UTC nanosecond timestamps, NaN/NaT become nulls.
pub fn scol_to_parquet(dir: &Path, out: &Path) -> Result<()> {
    let t = ScolTable::open(dir)?;
    let fields: Vec<Field> = t.cols.iter().map(|c| Field::new(&c.meta.name, arrow_type(c.dtype()), true)).collect();
    let schema = Arc::new(Schema::new(fields));
    let f = File::create(out).with_context(|| format!("cannot create '{}'", out.display()))?;
    let props = WriterProperties::builder().set_compression(Compression::ZSTD(ZstdLevel::try_new(3)?)).build();
    let mut w = ArrowWriter::try_new(f, schema.clone(), Some(props))?;
    let rows = t.rows();
    let step = 512 * 1024;
    let mut lo = 0;
    while lo < rows {
        let hi = (lo + step).min(rows);
        let cols: Vec<ArrayRef> = t.cols.iter().map(|c| array_for(c, lo, hi)).collect();
        w.write(&RecordBatch::try_new(schema.clone(), cols)?)?;
        lo = hi;
    }
    if rows == 0 {
        w.write(&RecordBatch::new_empty(schema.clone()))?;
    }
    w.close()?;
    Ok(())
}
