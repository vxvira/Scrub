//! `.scol` cache directories: writer (streaming, with numeric widening), reader (memory-mapped), keys, atomic commit.

use std::collections::HashSet;
use std::fs::{self, File};
use std::io::{BufWriter, Read, Write};
use std::path::{Path, PathBuf};
use std::time::UNIX_EPOCH;

use anyhow::{Context, Result, bail};
use memmap2::Mmap;
use serde::{Deserialize, Serialize};

use crate::coldata::{ColData, Chunk, as_bytes};
use crate::mapping::Mapping;
use crate::types::{ColInfo, Dtype, INGEST_VERSION, Schema};

pub const META_VERSION: u32 = 1;

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct MetaCol {
    pub name: String,
    pub dtype: Dtype,
    /// Data file (`<name>.f64`, ..., or `<name>.txt` for text).
    pub file: String,
    /// Text columns only: the `u64[rows+1]` offsets file.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub offsets: Option<String>,
    pub source: String,
    pub nulls: u64,
    #[serde(default)]
    pub index: usize,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Meta {
    pub version: u32,
    pub source: String,
    pub rows: u64,
    pub primary_time: Option<String>,
    pub tz: String,
    pub columns: Vec<MetaCol>,
    #[serde(default)]
    pub warnings: Vec<String>,
}

impl Meta {
    pub fn schema(&self) -> Schema {
        Schema {
            rows: Some(self.rows),
            columns: self
                .columns
                .iter()
                .map(|c| ColInfo { name: c.name.clone(), dtype: c.dtype, source: c.source.clone(), index: c.index })
                .collect(),
            primary_time: self.primary_time.clone(),
            warnings: self.warnings.clone(),
        }
    }
}

pub fn strip_verbatim(p: &Path) -> String {
    let s = p.to_string_lossy();
    s.strip_prefix(r"\\?\").unwrap_or(&s).to_string()
}

// ---- keys -------------------------------------------------------------------------------------------------

fn canon_map_text(text: &str) -> String {
    match Mapping::parse(text) {
        Ok(m) => m.to_text(),
        Err(_) => text.to_string(),
    }
}

/// blake3(abs path, size, mtime, mapping text, ingest version)[..16 hex], optionally extended with a projection and
/// a default zone. With `columns == None` and `tz_default == None` this is exactly [`crate::cache_key`].
pub fn cache_key_ext(path: &Path, map_text: &str, columns: Option<&[String]>, tz_default: Option<&str>) -> Result<String> {
    let abs = fs::canonicalize(path).with_context(|| format!("cannot open '{}'", path.display()))?;
    let md = fs::metadata(&abs)?;
    let mtime = md.modified().ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map(|d| d.as_nanos()).unwrap_or(0);
    let mut h = blake3::Hasher::new();
    h.update(b"scrub-data\0");
    h.update(&INGEST_VERSION.to_le_bytes());
    h.update(strip_verbatim(&abs).as_bytes());
    h.update(&[0]);
    h.update(&md.len().to_le_bytes());
    h.update(&mtime.to_le_bytes());
    h.update(canon_map_text(map_text).as_bytes());
    if let Some(tz) = tz_default {
        h.update(b"\0tz\0");
        h.update(tz.as_bytes());
    }
    if let Some(cols) = columns {
        let mut sorted: Vec<&str> = cols.iter().map(String::as_str).collect();
        sorted.sort_unstable();
        sorted.dedup();
        h.update(b"\0cols\0");
        for c in sorted {
            h.update(c.as_bytes());
            h.update(&[0]);
        }
    }
    Ok(h.finalize().to_hex()[..16].to_string())
}

pub fn data_dir(cache_root: &Path) -> PathBuf {
    cache_root.join("data")
}

// ---- file names -------------------------------------------------------------------------------------------

fn is_windows_reserved(stem: &str) -> bool {
    let l = stem.to_ascii_lowercase();
    matches!(l.as_str(), "con" | "prn" | "aux" | "nul")
        || ((l.starts_with("com") || l.starts_with("lpt")) && l.len() == 4 && l.as_bytes()[3].is_ascii_digit() && l.as_bytes()[3] != b'0')
}

/// File stems that are safe on Windows and macOS (reserved device names, case-insensitive collisions).
fn assign_stems(names: &[String]) -> Vec<String> {
    let mut taken: HashSet<String> = HashSet::new();
    names
        .iter()
        .map(|n| {
            let mut base: String = n.chars().map(|c| if c.is_ascii_alphanumeric() || c == '_' { c } else { '_' }).collect();
            if base.is_empty() {
                base.push('_');
            }
            if base.len() > 100 {
                base.truncate(100);
            }
            if is_windows_reserved(&base) {
                base.insert(0, '_');
            }
            let mut cand = base.clone();
            let mut k = 2;
            while !taken.insert(cand.to_ascii_lowercase()) {
                cand = format!("{base}~{k}");
                k += 1;
            }
            cand
        })
        .collect()
}

// ---- writer -----------------------------------------------------------------------------------------------

#[derive(Clone, Debug)]
pub struct SinkSpec {
    pub name: String,
    pub dtype: Dtype,
    pub source: String,
    pub index: usize,
}

struct ColSink {
    spec: SinkSpec,
    stem: String,
    dtype: Dtype,
    dir: PathBuf,
    data: Option<BufWriter<File>>,
    off: Option<BufWriter<File>>,
    rows: u64,
    nulls: u64,
    text_base: u64,
}

const BUF: usize = 1 << 20;

impl ColSink {
    fn data_name(&self) -> String {
        format!("{}.{}", self.stem, self.dtype.file_ext())
    }

    fn open(dir: &Path, spec: SinkSpec, stem: String) -> Result<ColSink> {
        let mut s = ColSink { dtype: spec.dtype, spec, stem, dir: dir.to_path_buf(), data: None, off: None, rows: 0, nulls: 0, text_base: 0 };
        let f = File::create(s.dir.join(s.data_name()))?;
        s.data = Some(BufWriter::with_capacity(BUF, f));
        if s.dtype == Dtype::Text {
            let mut w = BufWriter::with_capacity(BUF, File::create(s.dir.join(format!("{}.off", s.stem)))?);
            w.write_all(&0u64.to_le_bytes())?;
            s.off = Some(w);
        }
        Ok(s)
    }

    fn append(&mut self, data: ColData) -> Result<()> {
        let n = data.len() as u64;
        match (self.dtype, data) {
            (Dtype::Text, ColData::Text(t)) => {
                let off = self.off.as_mut().unwrap();
                let base = self.text_base;
                let mut buf = Vec::with_capacity(t.off.len().min(1 << 16) * 8);
                for chunk in t.off[1..].chunks(1 << 16) {
                    buf.clear();
                    for o in chunk {
                        buf.extend_from_slice(&(base + *o).to_le_bytes());
                    }
                    off.write_all(&buf)?;
                }
                self.data.as_mut().unwrap().write_all(&t.bytes)?;
                self.text_base += t.bytes.len() as u64;
            }
            (cur, data) if data.dtype() == cur => self.write_fixed(&data)?,
            (Dtype::I64 | Dtype::I32, ColData::F64(v)) => {
                self.widen_to_f64()?;
                self.data.as_mut().unwrap().write_all(as_bytes(&v))?;
            }
            (Dtype::F64, ColData::I64(v)) => {
                let f: Vec<f64> = v.iter().map(|x| *x as f64).collect();
                self.data.as_mut().unwrap().write_all(as_bytes(&f))?;
            }
            (Dtype::F64, ColData::I32(v)) => {
                let f: Vec<f64> = v.iter().map(|x| *x as f64).collect();
                self.data.as_mut().unwrap().write_all(as_bytes(&f))?;
            }
            (Dtype::I32, ColData::I64(v)) => {
                // widen the file from i32 to i64 by going through f64 would lose precision; do it directly
                self.widen_i32_to_i64()?;
                self.data.as_mut().unwrap().write_all(as_bytes(&v))?;
            }
            (Dtype::I64, ColData::I32(v)) => {
                let w: Vec<i64> = v.iter().map(|x| *x as i64).collect();
                self.data.as_mut().unwrap().write_all(as_bytes(&w))?;
            }
            (cur, other) => bail!("internal error: column '{}' changed type from {} to {}", self.spec.name, cur.as_str(), other.dtype().as_str()),
        }
        self.rows += n;
        Ok(())
    }

    fn write_fixed(&mut self, data: &ColData) -> Result<()> {
        let w = self.data.as_mut().unwrap();
        match data {
            ColData::I64(v) | ColData::Time(v) => w.write_all(as_bytes(v))?,
            ColData::F64(v) => w.write_all(as_bytes(v))?,
            ColData::Bool(v) => w.write_all(v)?,
            ColData::I32(v) => w.write_all(as_bytes(v))?,
            ColData::F32(v) => w.write_all(as_bytes(v))?,
            ColData::Text(_) => unreachable!(),
        }
        Ok(())
    }

    /// Rewrites the data file with a wider element type, streaming in fixed-size blocks.
    fn rewrite(&mut self, new_dtype: Dtype, conv: impl Fn(&[u8], &mut Vec<u8>)) -> Result<()> {
        if let Some(mut w) = self.data.take() {
            w.flush()?;
        }
        let old_path = self.dir.join(self.data_name());
        let old_w = self.dtype.width();
        let old_dtype = self.dtype;
        self.dtype = new_dtype;
        let new_path = self.dir.join(self.data_name());
        let tmp_path = self.dir.join(format!("{}.widen.tmp", self.stem));
        {
            let mut r = File::open(&old_path)?;
            let mut w = BufWriter::with_capacity(BUF, File::create(&tmp_path)?);
            let mut block = vec![0u8; old_w * (1 << 16)];
            let mut out = Vec::with_capacity(new_dtype.width() * (1 << 16));
            loop {
                let n = read_full(&mut r, &mut block)?;
                if n == 0 {
                    break;
                }
                out.clear();
                conv(&block[..n], &mut out);
                w.write_all(&out)?;
            }
            w.flush()?;
        }
        fs::remove_file(&old_path)?;
        fs::rename(&tmp_path, &new_path)?;
        let f = fs::OpenOptions::new().append(true).open(&new_path)?;
        self.data = Some(BufWriter::with_capacity(BUF, f));
        let _ = old_dtype;
        Ok(())
    }

    fn widen_to_f64(&mut self) -> Result<()> {
        let from = self.dtype;
        self.rewrite(Dtype::F64, move |src, out| {
            if from == Dtype::I64 {
                for c in src.chunks_exact(8) {
                    out.extend_from_slice(&(i64::from_le_bytes(c.try_into().unwrap()) as f64).to_le_bytes());
                }
            } else {
                for c in src.chunks_exact(4) {
                    out.extend_from_slice(&(i32::from_le_bytes(c.try_into().unwrap()) as f64).to_le_bytes());
                }
            }
        })
    }

    fn widen_i32_to_i64(&mut self) -> Result<()> {
        self.rewrite(Dtype::I64, |src, out| {
            for c in src.chunks_exact(4) {
                out.extend_from_slice(&(i32::from_le_bytes(c.try_into().unwrap()) as i64).to_le_bytes());
            }
        })
    }
}

fn read_full(r: &mut impl Read, buf: &mut [u8]) -> Result<usize> {
    let mut n = 0;
    while n < buf.len() {
        let k = r.read(&mut buf[n..])?;
        if k == 0 {
            break;
        }
        n += k;
    }
    Ok(n)
}

pub struct ScolWriter {
    dir: PathBuf,
    sinks: Vec<ColSink>,
    rows: u64,
}

impl ScolWriter {
    pub fn create(dir: &Path, specs: Vec<SinkSpec>) -> Result<ScolWriter> {
        fs::create_dir_all(dir).with_context(|| format!("creating {}", dir.display()))?;
        let names: Vec<String> = specs.iter().map(|s| s.name.clone()).collect();
        let stems = assign_stems(&names);
        let mut sinks = Vec::with_capacity(specs.len());
        for (spec, stem) in specs.into_iter().zip(stems) {
            sinks.push(ColSink::open(dir, spec, stem)?);
        }
        Ok(ScolWriter { dir: dir.to_path_buf(), sinks, rows: 0 })
    }

    pub fn rows(&self) -> u64 {
        self.rows
    }

    /// Current (name, dtype) of every column; dtypes can widen while appending.
    pub fn columns(&self) -> Vec<(String, Dtype)> {
        self.sinks.iter().map(|s| (s.spec.name.clone(), s.dtype)).collect()
    }

    pub fn null_counts(&self) -> Vec<u64> {
        self.sinks.iter().map(|s| s.nulls).collect()
    }

    pub fn append(&mut self, chunk: Chunk) -> Result<()> {
        if chunk.cols.len() != self.sinks.len() {
            bail!("internal error: chunk has {} columns, writer has {}", chunk.cols.len(), self.sinks.len());
        }
        let rows = chunk.rows as u64;
        for ((sink, data), nulls) in self.sinks.iter_mut().zip(chunk.cols).zip(chunk.nulls) {
            sink.append(data)?;
            sink.nulls += nulls;
        }
        self.rows += rows;
        Ok(())
    }

    /// Flushes everything and writes `meta.json`. Returns the final metadata.
    pub fn finish(mut self, source: &Path, primary_time: Option<String>, tz: &str, warnings: Vec<String>) -> Result<Meta> {
        let mut cols = Vec::new();
        for s in self.sinks.iter_mut() {
            if let Some(mut w) = s.data.take() {
                w.flush()?;
            }
            if let Some(mut w) = s.off.take() {
                w.flush()?;
            }
            if s.rows != self.rows {
                bail!("internal error: column '{}' has {} rows, expected {}", s.spec.name, s.rows, self.rows);
            }
            let (file, offsets) = if s.dtype == Dtype::Text {
                (format!("{}.txt", s.stem), Some(format!("{}.off", s.stem)))
            } else {
                (s.data_name(), None)
            };
            cols.push(MetaCol { name: s.spec.name.clone(), dtype: s.dtype, file, offsets, source: s.spec.source.clone(), nulls: s.nulls, index: s.spec.index });
        }
        let meta = Meta {
            version: META_VERSION,
            source: strip_verbatim(source),
            rows: self.rows,
            primary_time,
            tz: tz.to_string(),
            columns: cols,
            warnings,
        };
        let mut f = File::create(self.dir.join("meta.json"))?;
        f.write_all(serde_json::to_string_pretty(&meta)?.as_bytes())?;
        f.sync_all()?;
        Ok(meta)
    }
}

// ---- validation, commit -----------------------------------------------------------------------------------

pub fn read_meta(dir: &Path) -> Result<Meta> {
    let text = fs::read_to_string(dir.join("meta.json")).with_context(|| format!("reading {}/meta.json", dir.display()))?;
    let m: Meta = serde_json::from_str(&text).context("corrupt meta.json")?;
    if m.version != META_VERSION {
        bail!("unsupported .scol version {}", m.version);
    }
    Ok(m)
}

/// Returns the metadata when the cache directory is complete: every column file exists with the exact size.
pub fn validate(dir: &Path) -> Option<Meta> {
    let m = read_meta(dir).ok()?;
    for c in &m.columns {
        let size = fs::metadata(dir.join(&c.file)).ok()?.len();
        if c.dtype == Dtype::Text {
            let off = fs::metadata(dir.join(c.offsets.as_ref()?)).ok()?.len();
            if off != (m.rows + 1) * 8 {
                return None;
            }
        } else if size != m.rows * c.dtype.width() as u64 {
            return None;
        }
    }
    Some(m)
}

pub fn temp_dir_for(data_root: &Path, key: &str) -> PathBuf {
    let nanos = std::time::SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_nanos()).unwrap_or(0);
    data_root.join(format!(".tmp-{key}-{}-{nanos}", std::process::id()))
}

/// Removes abandoned temp directories (crashed ingests) older than a day.
pub fn sweep_stale_temps(data_root: &Path) {
    let Ok(rd) = fs::read_dir(data_root) else { return };
    for e in rd.flatten() {
        let name = e.file_name().to_string_lossy().into_owned();
        if !name.starts_with(".tmp-") {
            continue;
        }
        let old = e.metadata().and_then(|m| m.modified()).ok().and_then(|t| t.elapsed().ok()).map(|d| d.as_secs() > 86_400).unwrap_or(false);
        if old {
            let _ = fs::remove_dir_all(e.path());
        }
    }
}

/// Moves the finished temp directory into place. Returns the final directory (which may have been created by a
/// concurrent ingest of the same key, in which case ours is discarded).
pub fn commit(tmp: &Path, final_dir: &Path) -> Result<()> {
    if final_dir.exists() {
        if validate(final_dir).is_some() {
            let _ = fs::remove_dir_all(tmp);
            return Ok(());
        }
        let _ = fs::remove_dir_all(final_dir);
    }
    match fs::rename(tmp, final_dir) {
        Ok(()) => Ok(()),
        Err(e) => {
            if validate(final_dir).is_some() {
                let _ = fs::remove_dir_all(tmp);
                Ok(())
            } else {
                let _ = fs::remove_dir_all(tmp);
                Err(e).with_context(|| format!("moving cache into place at {}", final_dir.display()))
            }
        }
    }
}

// ---- reader -----------------------------------------------------------------------------------------------

enum Backing {
    Empty,
    Map(Mmap),
}

impl Backing {
    fn open(path: &Path) -> Result<Backing> {
        let f = File::open(path).with_context(|| format!("opening {}", path.display()))?;
        if f.metadata()?.len() == 0 {
            return Ok(Backing::Empty);
        }
        // SAFETY: cache files are immutable once committed.
        Ok(Backing::Map(unsafe { Mmap::map(&f)? }))
    }
    fn bytes(&self) -> &[u8] {
        match self {
            Backing::Empty => &[],
            Backing::Map(m) => m,
        }
    }
}

pub struct ScolColumn {
    pub meta: MetaCol,
    data: Backing,
    off: Option<Backing>,
}

pub struct ScolTable {
    pub meta: Meta,
    pub cols: Vec<ScolColumn>,
}

impl ScolTable {
    pub fn open(dir: &Path) -> Result<ScolTable> {
        let meta = read_meta(dir)?;
        let mut cols = Vec::new();
        for c in &meta.columns {
            let data = Backing::open(&dir.join(&c.file))?;
            let off = match &c.offsets {
                Some(o) => Some(Backing::open(&dir.join(o))?),
                None => None,
            };
            let exp = meta.rows as usize * c.dtype.width();
            if c.dtype != Dtype::Text && data.bytes().len() != exp {
                bail!("corrupt cache: {} has {} bytes, expected {exp}", c.file, data.bytes().len());
            }
            cols.push(ScolColumn { meta: c.clone(), data, off });
        }
        Ok(ScolTable { meta, cols })
    }

    pub fn rows(&self) -> usize {
        self.meta.rows as usize
    }

    pub fn find(&self, name: &str) -> Option<&ScolColumn> {
        self.cols.iter().find(|c| c.meta.name == name)
    }

    pub fn col(&self, name: &str) -> Result<&ScolColumn> {
        self.find(name).ok_or_else(|| anyhow::anyhow!("no column named '{name}' in the cache"))
    }
}

fn cast<T: Copy>(b: &[u8]) -> &[T] {
    if b.is_empty() {
        return &[];
    }
    let w = std::mem::size_of::<T>();
    debug_assert!(b.is_empty() || (b.as_ptr() as usize) % std::mem::align_of::<T>() == 0);
    unsafe { std::slice::from_raw_parts(b.as_ptr() as *const T, b.len() / w) }
}

impl ScolColumn {
    pub fn dtype(&self) -> Dtype {
        self.meta.dtype
    }
    pub fn i64s(&self) -> &[i64] {
        cast(self.data.bytes())
    }
    pub fn times(&self) -> &[i64] {
        cast(self.data.bytes())
    }
    pub fn f64s(&self) -> &[f64] {
        cast(self.data.bytes())
    }
    pub fn i32s(&self) -> &[i32] {
        cast(self.data.bytes())
    }
    pub fn f32s(&self) -> &[f32] {
        cast(self.data.bytes())
    }
    pub fn bools(&self) -> &[u8] {
        self.data.bytes()
    }
    pub fn text(&self, i: usize) -> &str {
        let off: &[u64] = cast(self.off.as_ref().map(|o| o.bytes()).unwrap_or(&[]));
        let b = self.data.bytes();
        std::str::from_utf8(&b[off[i] as usize..off[i + 1] as usize]).unwrap_or("")
    }
    pub fn text_bytes(&self, i: usize) -> &[u8] {
        let off: &[u64] = cast(self.off.as_ref().map(|o| o.bytes()).unwrap_or(&[]));
        &self.data.bytes()[off[i] as usize..off[i + 1] as usize]
    }
}
