//! Public value types shared by every module.

use std::path::PathBuf;

use serde::{Deserialize, Serialize};

/// Storage type of one column in a `.scol` cache. Serialized as `i64`, `f64`, `bool`, `time`, `text`, `i32`, `f32`.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Dtype {
    I64,
    F64,
    Bool,
    Time,
    Text,
    I32,
    F32,
}

impl Dtype {
    /// Name used in `meta.json`.
    pub fn as_str(self) -> &'static str {
        match self {
            Dtype::I64 => "i64",
            Dtype::F64 => "f64",
            Dtype::Bool => "bool",
            Dtype::Time => "time",
            Dtype::Text => "text",
            Dtype::I32 => "i32",
            Dtype::F32 => "f32",
        }
    }

    /// Inverse of [`Dtype::as_str`].
    pub fn from_storage_name(s: &str) -> Option<Dtype> {
        Some(match s {
            "i64" => Dtype::I64,
            "f64" => Dtype::F64,
            "bool" => Dtype::Bool,
            "time" => Dtype::Time,
            "text" => Dtype::Text,
            "i32" => Dtype::I32,
            "f32" => Dtype::F32,
            _ => return None,
        })
    }

    /// Parses the type names a `.scrubmap` accepts in `type = "..."` (user names plus common aliases).
    pub fn from_user_name(s: &str) -> Option<Dtype> {
        Some(match s.trim().to_ascii_lowercase().as_str() {
            "int" | "integer" | "long" | "i64" | "int64" => Dtype::I64,
            "float" | "double" | "f64" | "float64" | "number" => Dtype::F64,
            "bool" | "boolean" => Dtype::Bool,
            "text" | "string" | "str" => Dtype::Text,
            "time" | "datetime" | "timestamp" => Dtype::Time,
            "int32" | "i32" => Dtype::I32,
            "float32" | "f32" | "single" => Dtype::F32,
            _ => return None,
        })
    }

    /// Name shown to users and used in `.scrubmap` files: `int|float|bool|time|text|int32|float32`.
    pub fn user_type_name(self) -> &'static str {
        match self {
            Dtype::I64 => "int",
            Dtype::F64 => "float",
            Dtype::Bool => "bool",
            Dtype::Time => "time",
            Dtype::Text => "text",
            Dtype::I32 => "int32",
            Dtype::F32 => "float32",
        }
    }

    /// File extension of the column file (`.off` + `.txt` for text; this returns the data extension).
    pub fn file_ext(self) -> &'static str {
        match self {
            Dtype::I64 => "i64",
            Dtype::F64 => "f64",
            Dtype::Bool => "u8",
            Dtype::Time => "time",
            Dtype::Text => "txt",
            Dtype::I32 => "i32",
            Dtype::F32 => "f32",
        }
    }

    /// Bytes per row for fixed-width types, 0 for text.
    pub fn width(self) -> usize {
        match self {
            Dtype::I64 | Dtype::F64 | Dtype::Time => 8,
            Dtype::I32 | Dtype::F32 => 4,
            Dtype::Bool => 1,
            Dtype::Text => 0,
        }
    }
}

/// One column of a dataset after mapping.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub struct ColInfo {
    /// Name programs use (custom or normalized).
    pub name: String,
    pub dtype: Dtype,
    /// Header text of the source column, or its 0-based index as a decimal string when the file has no header.
    pub source: String,
    /// 0-based position of the column in the source file.
    pub index: usize,
}

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Schema {
    /// Row count when known without a full scan (parquet footer, finished ingest). `None` for a CSV probe.
    pub rows: Option<u64>,
    pub columns: Vec<ColInfo>,
    pub primary_time: Option<String>,
    pub warnings: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct IngestOpts {
    /// Root cache directory (`%LOCALAPPDATA%\Scrub\cache`); entries live in `<cache_dir>/data/<key>/`.
    pub cache_dir: PathBuf,
    /// Projection: keep only these (mapped) column names. `None` keeps every column.
    pub columns: Option<Vec<String>>,
    /// Worker threads; 0 means all cores.
    pub threads: usize,
    /// Zone for naive timestamps when the mapping does not set `tz`. `None` means UTC.
    pub tz_default: Option<String>,
}

impl IngestOpts {
    pub fn new(cache_dir: impl Into<PathBuf>) -> Self {
        IngestOpts { cache_dir: cache_dir.into(), columns: None, threads: 0, tz_default: None }
    }
}

#[derive(Clone, Debug, Serialize)]
pub struct CacheEntry {
    /// Directory holding `meta.json` and the column files.
    pub dir: PathBuf,
    pub rows: u64,
    pub schema: Schema,
    /// True when an existing cache was reused.
    pub hit: bool,
    pub key: String,
}

/// Bumped whenever the on-disk layout or the parsing rules change; part of every cache key.
pub const INGEST_VERSION: u32 = 1;
