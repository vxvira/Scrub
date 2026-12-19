//! In-memory column chunks produced by the readers and consumed by the cache writer.

use crate::types::Dtype;

#[derive(Clone, Debug, Default)]
pub struct TextData {
    /// `rows + 1` byte offsets into `bytes`, first entry 0 (relative to this chunk).
    pub off: Vec<u64>,
    pub bytes: Vec<u8>,
}

impl TextData {
    pub fn new() -> TextData {
        TextData { off: vec![0], bytes: Vec::new() }
    }
    pub fn with_capacity(rows: usize, bytes: usize) -> TextData {
        let mut off = Vec::with_capacity(rows + 1);
        off.push(0);
        TextData { off, bytes: Vec::with_capacity(bytes) }
    }
    #[inline]
    pub fn push(&mut self, s: &[u8]) {
        self.bytes.extend_from_slice(s);
        self.off.push(self.bytes.len() as u64);
    }
    pub fn len(&self) -> usize {
        self.off.len() - 1
    }
    pub fn get(&self, i: usize) -> &[u8] {
        &self.bytes[self.off[i] as usize..self.off[i + 1] as usize]
    }
}

#[derive(Clone, Debug)]
pub enum ColData {
    I64(Vec<i64>),
    F64(Vec<f64>),
    Bool(Vec<u8>),
    Time(Vec<i64>),
    I32(Vec<i32>),
    F32(Vec<f32>),
    Text(TextData),
}

impl ColData {
    pub fn empty(dt: Dtype) -> ColData {
        match dt {
            Dtype::I64 => ColData::I64(Vec::new()),
            Dtype::F64 => ColData::F64(Vec::new()),
            Dtype::Bool => ColData::Bool(Vec::new()),
            Dtype::Time => ColData::Time(Vec::new()),
            Dtype::I32 => ColData::I32(Vec::new()),
            Dtype::F32 => ColData::F32(Vec::new()),
            Dtype::Text => ColData::Text(TextData::new()),
        }
    }

    pub fn dtype(&self) -> Dtype {
        match self {
            ColData::I64(_) => Dtype::I64,
            ColData::F64(_) => Dtype::F64,
            ColData::Bool(_) => Dtype::Bool,
            ColData::Time(_) => Dtype::Time,
            ColData::I32(_) => Dtype::I32,
            ColData::F32(_) => Dtype::F32,
            ColData::Text(_) => Dtype::Text,
        }
    }

    pub fn len(&self) -> usize {
        match self {
            ColData::I64(v) | ColData::Time(v) => v.len(),
            ColData::F64(v) => v.len(),
            ColData::Bool(v) => v.len(),
            ColData::I32(v) => v.len(),
            ColData::F32(v) => v.len(),
            ColData::Text(t) => t.len(),
        }
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    /// Integers become floats (used when nulls show up in an integer column).
    pub fn promote_f64(&mut self) {
        let old = std::mem::replace(self, ColData::F64(Vec::new()));
        *self = match old {
            ColData::I64(v) => ColData::F64(v.into_iter().map(|x| x as f64).collect()),
            ColData::I32(v) => ColData::F64(v.into_iter().map(|x| x as f64).collect()),
            other => other,
        };
    }

    /// Appends `other`, widening integer -> float when the two disagree. Panics on incompatible kinds (callers
    /// only mix chunks of the same column).
    pub fn append(&mut self, other: ColData) {
        match (&mut *self, other) {
            (ColData::I64(a), ColData::I64(b)) | (ColData::Time(a), ColData::Time(b)) => a.extend(b),
            (ColData::F64(a), ColData::F64(b)) => a.extend(b),
            (ColData::Bool(a), ColData::Bool(b)) => a.extend(b),
            (ColData::I32(a), ColData::I32(b)) => a.extend(b),
            (ColData::F32(a), ColData::F32(b)) => a.extend(b),
            (ColData::Text(a), ColData::Text(b)) => {
                let base = a.bytes.len() as u64;
                a.bytes.extend_from_slice(&b.bytes);
                a.off.extend(b.off[1..].iter().map(|o| o + base));
            }
            (ColData::I64(_) | ColData::I32(_), ColData::F64(b)) => {
                self.promote_f64();
                if let ColData::F64(a) = self {
                    a.extend(b);
                }
            }
            (ColData::F64(a), ColData::I64(b)) => a.extend(b.into_iter().map(|x| x as f64)),
            (ColData::F64(a), ColData::I32(b)) => a.extend(b.into_iter().map(|x| x as f64)),
            (a, b) => panic!("cannot append {:?} column data to {:?}", b.dtype(), a.dtype()),
        }
    }
}

/// A value that could not be converted under a forced type.
#[derive(Clone, Debug)]
pub struct BadValue {
    pub count: u64,
    /// Row within the chunk of the first failure, and its text.
    pub first_row: usize,
    pub first_text: String,
}

/// A horizontal slice of the dataset: the same number of rows in every kept column.
#[derive(Debug)]
pub struct Chunk {
    pub rows: usize,
    pub cols: Vec<ColData>,
    /// Null count per column (empty text fields count as nulls for text columns).
    pub nulls: Vec<u64>,
    pub bad: Vec<Option<BadValue>>,
    /// Rows with fewer / more fields than the header.
    pub short_rows: u64,
    pub long_rows: u64,
    /// Non-UTF-8 text fields that were repaired.
    pub repaired_utf8: u64,
    /// Human-readable remarks about this chunk (merged and de-duplicated by the caller).
    pub notes: Vec<String>,
}

pub fn as_bytes<T: Copy>(v: &[T]) -> &[u8] {
    // Plain-old-data numeric slices only (i64/f64/i32/f32/u8).
    unsafe { std::slice::from_raw_parts(v.as_ptr() as *const u8, std::mem::size_of_val(v)) }
}

#[cfg(not(target_endian = "little"))]
compile_error!("the .scol format is little-endian; big-endian hosts are not supported");
