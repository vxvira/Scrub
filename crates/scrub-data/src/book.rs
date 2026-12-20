//! Tick prices from market-by-order data: replays the order events of a parquet file (Add / Modify / Cancel / Trade /
//! Fill / Reset with `ts, action, side, price, size, order_id, snapshot` columns), keeps the order book, and writes one
//! row per `Trade` with the price, size, aggressor side and, when asked for, the best bid, best ask, mid and spread
//! just before the trade.
//!
//! It only reads what the program needs: parquet columns the output does not use are skipped, the order book is not
//! even maintained when no bid / ask / mid / spread column is used, and whole row groups outside the requested time
//! window are never read (the book starts at the beginning of the day of the window, where the daily snapshot is).

use std::collections::{BTreeMap, HashMap};
use std::fs::{self, File};
use std::hash::{BuildHasherDefault, Hasher};
use std::path::Path;
use std::time::UNIX_EPOCH;

use anyhow::{Context, Result, bail};
use arrow_array::cast::AsArray;
use arrow_array::types::*;
use arrow_array::{Array, ArrayRef};
use arrow_schema::DataType;
use chrono::{NaiveDate, NaiveDateTime};
use parquet::arrow::ProjectionMask;
use parquet::arrow::arrow_reader::ParquetRecordBatchReaderBuilder;
use parquet::file::statistics::Statistics;

use crate::coldata::{Chunk, ColData, TextData};
use crate::scol::{self, SinkSpec};
use crate::types::{CacheEntry, Dtype};

const NS_DAY: i64 = 86_400_000_000_000;
const CHUNK_ROWS: usize = 1 << 20;

/// Everything the loader can output, in order. `ts` is always kept.
pub const OUTPUTS: [(&str, Dtype); 8] = [
    ("ts", Dtype::Time),
    ("price", Dtype::F64),
    ("size", Dtype::I64),
    ("side", Dtype::Text),
    ("bid", Dtype::F64),
    ("ask", Dtype::F64),
    ("mid", Dtype::F64),
    ("spread", Dtype::F64),
];

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BookMode {
    /// Maintain the book only when a bid / ask / mid / spread column is used.
    Auto,
    On,
    Off,
}

#[derive(Clone, Debug)]
pub struct BookRules {
    pub name: String,
    /// Time window, ns since the epoch (UTC). `None` = unbounded.
    pub from: Option<i64>,
    pub to: Option<i64>,
    pub book: BookMode,
    pub max_rows: Option<u64>,
    /// A silence longer than this many seconds between two trades inserts one row of nan values, so plotted lines break
    /// instead of running straight across the gap (0 = off).
    pub break_gaps: f64,
    pub text: String,
}

fn parse_ts(s: &str) -> Result<i64> {
    let s = s.trim();
    let dt = if let Ok(d) = NaiveDate::parse_from_str(s, "%Y-%m-%d") {
        d.and_hms_opt(0, 0, 0).unwrap()
    } else {
        NaiveDateTime::parse_from_str(s, "%Y-%m-%d %H:%M:%S")
            .or_else(|_| NaiveDateTime::parse_from_str(s, "%Y-%m-%d %H:%M"))
            .or_else(|_| NaiveDateTime::parse_from_str(s, "%Y-%m-%dT%H:%M:%S"))
            .with_context(|| format!("'{s}' is not a date, write it like 2026-03-11 or \"2026-03-11 14:30\" (UTC)"))?
    };
    Ok(dt.and_utc().timestamp() * 1_000_000_000)
}

impl BookRules {
    /// Reads the `[name]` section of an `mbo.toml`.
    pub fn parse(file_text: &str, name: &str) -> Result<BookRules> {
        let doc: toml::Table = file_text.parse().context("mbo.toml is not valid TOML")?;
        let sec = match doc.get(name) {
            Some(toml::Value::Table(t)) => t,
            _ => {
                let have: Vec<&str> = doc.iter().filter(|(_, v)| v.is_table()).map(|(k, _)| k.as_str()).collect();
                bail!("mbo.toml has no [{name}] section{}", if have.is_empty() { String::new() } else { format!(" (it has: {})", have.join(", ")) });
            }
        };
        let st = |k: &str| sec.get(k).and_then(|v| v.as_str()).map(|x| x.trim().to_string()).filter(|x| !x.is_empty());
        let book = match sec.get("book") {
            None => BookMode::Auto,
            Some(toml::Value::Boolean(true)) => BookMode::On,
            Some(toml::Value::Boolean(false)) => BookMode::Off,
            Some(toml::Value::String(s)) if s == "auto" => BookMode::Auto,
            Some(_) => bail!("[{name}] book = true, false or \"auto\""),
        };
        let from = st("from").map(|s| parse_ts(&s)).transpose()?;
        let to = st("to").map(|s| parse_ts(&s)).transpose()?;
        if let (Some(a), Some(b)) = (from, to) {
            if b <= a {
                bail!("[{name}] `to` must be after `from`");
            }
        }
        Ok(BookRules {
            name: name.to_string(),
            from,
            to,
            book,
            break_gaps: sec.get("break_gaps").and_then(|v| v.as_float().or_else(|| v.as_integer().map(|i| i as f64))).filter(|x| *x > 0.0).unwrap_or(0.0),
            max_rows: sec.get("max_rows").and_then(|v| v.as_integer()).filter(|n| *n > 0).map(|n| n as u64),
            text: toml::to_string(sec).unwrap_or_default(),
        })
    }
}

// ---- the order book ---------------------------------------------------------------------------------------

#[derive(Default)]
struct IdHasher(u64);
impl Hasher for IdHasher {
    fn finish(&self) -> u64 {
        self.0
    }
    fn write(&mut self, b: &[u8]) {
        for &x in b {
            self.0 = (self.0 ^ x as u64).wrapping_mul(0x100000001b3);
        }
    }
    fn write_u64(&mut self, v: u64) {
        self.0 = v.wrapping_mul(0x9E37_79B9_7F4A_7C15);
    }
}

#[derive(Default)]
struct Book {
    orders: HashMap<u64, (bool, i64, i64), BuildHasherDefault<IdHasher>>,
    bids: BTreeMap<i64, i64>,
    asks: BTreeMap<i64, i64>,
}

fn key(price: f64) -> i64 {
    (price * 1000.0).round() as i64
}

impl Book {
    fn level(&mut self, bid: bool, k: i64, delta: i64) {
        let m = if bid { &mut self.bids } else { &mut self.asks };
        let e = m.entry(k).or_insert(0);
        *e += delta;
        if *e <= 0 {
            m.remove(&k);
        }
    }
    fn remove(&mut self, id: u64) {
        if let Some((bid, k, sz)) = self.orders.remove(&id) {
            self.level(bid, k, -sz);
        }
    }
    fn add(&mut self, id: u64, bid: bool, price: f64, size: i64) {
        self.remove(id);
        let k = key(price);
        self.orders.insert(id, (bid, k, size));
        self.level(bid, k, size);
    }
    fn clear(&mut self) {
        self.orders.clear();
        self.bids.clear();
        self.asks.clear();
    }
    fn best(&self) -> (f64, f64) {
        let b = self.bids.keys().next_back().map(|k| *k as f64 / 1000.0).unwrap_or(f64::NAN);
        let a = self.asks.keys().next().map(|k| *k as f64 / 1000.0).unwrap_or(f64::NAN);
        (b, a)
    }
}

// ---- reading ------------------------------------------------------------------------------------------------

fn cast_to(a: &ArrayRef, dt: &DataType) -> Result<ArrayRef> {
    if a.data_type() == dt { Ok(a.clone()) } else { Ok(arrow_cast::cast(a, dt)?) }
}

/// One small integer per row of a string column (dictionary or plain), through a lookup of the distinct values.
fn codes(a: &ArrayRef, f: &dyn Fn(&str) -> u8) -> Result<Vec<u8>> {
    if let DataType::Dictionary(k, _) = a.data_type() {
        if **k == DataType::Int8 {
            let d = a.as_dictionary::<Int8Type>();
            if let Some(vals) = d.values().as_string_opt::<i32>() {
                let lut: Vec<u8> = (0..vals.len()).map(|i| if vals.is_null(i) { 0 } else { f(vals.value(i)) }).collect();
                return Ok(d.keys().iter().map(|k| k.map(|k| lut[k as usize]).unwrap_or(0)).collect());
            }
        }
    }
    let s = cast_to(a, &DataType::Utf8)?;
    let s = s.as_string::<i32>();
    Ok((0..s.len()).map(|i| if s.is_null(i) { 0 } else { f(s.value(i)) }).collect())
}

const A_ADD: u8 = 1;
const A_CANCEL: u8 = 2;
const A_MODIFY: u8 = 3;
const A_TRADE: u8 = 4;
const A_RESET: u8 = 6;

fn action_code(s: &str) -> u8 {
    match s {
        "Add" => A_ADD,
        "Cancel" => A_CANCEL,
        "Modify" => A_MODIFY,
        "Trade" => A_TRADE,
        "Fill" => 5,
        "Reset" => A_RESET,
        _ => 0,
    }
}

fn side_code(s: &str) -> u8 {
    match s {
        "Buy" | "Bid" | "B" => 1,
        "Sell" | "Ask" | "A" | "S" => 2,
        _ => 0,
    }
}

fn stat_i64(s: Option<&Statistics>) -> Option<(i64, i64)> {
    match s? {
        Statistics::Int64(v) => Some((*v.min_opt()?, *v.max_opt()?)),
        _ => None,
    }
}

struct Out {
    names: Vec<&'static str>,
    ts: Vec<i64>,
    price: Vec<f64>,
    size: Vec<i64>,
    side: TextData,
    bid: Vec<f64>,
    ask: Vec<f64>,
    mid: Vec<f64>,
    spread: Vec<f64>,
}

impl Out {
    fn new(names: Vec<&'static str>) -> Out {
        Out { names, ts: vec![], price: vec![], size: vec![], side: TextData::new(), bid: vec![], ask: vec![], mid: vec![], spread: vec![] }
    }
    fn len(&self) -> usize {
        self.ts.len()
    }
    fn take(&mut self) -> Chunk {
        let rows = self.ts.len();
        let mut cols = Vec::new();
        for n in &self.names {
            cols.push(match *n {
                "ts" => ColData::Time(std::mem::take(&mut self.ts)),
                "price" => ColData::F64(std::mem::take(&mut self.price)),
                "size" => ColData::I64(std::mem::take(&mut self.size)),
                "side" => ColData::Text(std::mem::replace(&mut self.side, TextData::new())),
                "bid" => ColData::F64(std::mem::take(&mut self.bid)),
                "ask" => ColData::F64(std::mem::take(&mut self.ask)),
                "mid" => ColData::F64(std::mem::take(&mut self.mid)),
                _ => ColData::F64(std::mem::take(&mut self.spread)),
            });
        }
        let n = cols.len();
        // the unused column buffers stay empty; ts must be refilled when it is not an output (it always is)
        Chunk { rows, cols, nulls: vec![0; n], bad: vec![None; n], short_rows: 0, long_rows: 0, repaired_utf8: 0, notes: vec![] }
    }
}

/// Builds (or reuses) the tick table of `path`. `needed` lists the output columns the program uses (empty = all).
pub fn build(path: &Path, rules: &BookRules, needed: &[String], cache_dir: &Path) -> Result<CacheEntry> {
    let names: Vec<&'static str> = OUTPUTS
        .iter()
        .map(|(n, _)| *n)
        .filter(|n| *n == "ts" || needed.is_empty() || needed.iter().any(|x| x == n))
        .collect();
    let want_quotes = names.iter().any(|n| matches!(*n, "bid" | "ask" | "mid" | "spread"));
    let use_book = match rules.book {
        BookMode::On => true,
        BookMode::Off => false,
        BookMode::Auto => want_quotes,
    };
    let names: Vec<&'static str> = if use_book { names } else { names.into_iter().filter(|n| !matches!(*n, "bid" | "ask" | "mid" | "spread")).collect() };

    let abs = fs::canonicalize(path).with_context(|| format!("cannot open '{}'", path.display()))?;
    let md = fs::metadata(&abs)?;
    let mtime = md.modified().ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map(|d| d.as_nanos()).unwrap_or(0);
    let mut h = blake3::Hasher::new();
    h.update(b"scrub-book\0");
    h.update(&crate::types::INGEST_VERSION.to_le_bytes());
    h.update(scol::strip_verbatim(&abs).as_bytes());
    h.update(&md.len().to_le_bytes());
    h.update(&mtime.to_le_bytes());
    h.update(rules.text.as_bytes());
    h.update(names.join(",").as_bytes());
    h.update(&[use_book as u8]);
    let key = format!("b{}", &h.finalize().to_hex()[..15]);
    let root = scol::data_dir(cache_dir);
    fs::create_dir_all(&root)?;
    let final_dir = root.join(&key);
    if let Some(m) = scol::validate(&final_dir) {
        return Ok(CacheEntry { dir: final_dir, rows: m.rows, schema: m.schema(), hit: true, key });
    }

    let file = File::open(&abs)?;
    let builder = ParquetRecordBatchReaderBuilder::try_new(file).context("not a readable parquet file")?;
    let pq_schema = builder.parquet_schema().clone();
    let col_idx = |n: &str| -> Result<usize> {
        (0..pq_schema.num_columns()).find(|&i| pq_schema.column(i).path().string() == n).ok_or_else(|| anyhow::anyhow!("'{}' has no `{n}` column; the order-book loader needs ts, action, side, price, size, order_id", path.display()))
    };
    let (i_ts, i_action, i_side, i_price, i_size, i_oid) = (col_idx("ts")?, col_idx("action")?, col_idx("side")?, col_idx("price")?, col_idx("size")?, col_idx("order_id")?);
    let i_snap = col_idx("snapshot").ok();

    // which row groups: by the ts statistics of every group
    let start = rules.from.unwrap_or(i64::MIN);
    let end = rules.to.unwrap_or(i64::MAX);
    let book_from = if use_book && rules.from.is_some() { start.div_euclid(NS_DAY) * NS_DAY } else { start };
    let meta = builder.metadata().clone();
    let mut groups: Vec<usize> = Vec::new();
    for g in 0..meta.num_row_groups() {
        match stat_i64(meta.row_group(g).column(i_ts).statistics()) {
            Some((lo, hi)) => {
                if hi >= book_from && lo < end {
                    groups.push(g);
                }
            }
            None => groups.push(g),
        }
    }

    // columns to read
    let mut proj = vec![i_ts, i_action, i_price, i_size];
    if names.contains(&"side") || use_book {
        proj.push(i_side);
    }
    if use_book {
        proj.push(i_oid);
        if let Some(s) = i_snap {
            proj.push(s);
        }
    }
    proj.sort_unstable();
    proj.dedup();
    let mask = ProjectionMask::roots(&pq_schema, proj.iter().copied());
    let fields: Vec<String> = proj.iter().map(|&i| pq_schema.column(i).path().string()).collect();
    let pos = |n: &str| fields.iter().position(|f| f == n);
    let (p_ts, p_action, p_side, p_price, p_size, p_oid) = (pos("ts"), pos("action"), pos("side"), pos("price"), pos("size"), pos("order_id"));
    let reader = builder.with_projection(mask).with_row_groups(groups).with_batch_size(64 * 1024).build()?;

    let specs: Vec<SinkSpec> = names
        .iter()
        .enumerate()
        .map(|(i, n)| SinkSpec { name: n.to_string(), dtype: OUTPUTS.iter().find(|(o, _)| o == n).unwrap().1, source: "order book".into(), index: i })
        .collect();
    scol::sweep_stale_temps(&root);
    let tmp = scol::temp_dir_for(&root, &key);
    let run = || -> Result<scol::Meta> {
        let mut w = scol::ScolWriter::create(&tmp, specs.clone())?;
        let mut book = Book::default();
        let mut out = Out::new(names.clone());
        let mut emitted: u64 = 0;
        let gap_ns = (rules.break_gaps * 1e9) as i64;
        let mut last_t = i64::MIN;
        'batches: for batch in reader {
            let batch = batch?;
            let n = batch.num_rows();
            let ts_a = cast_to(batch.column(p_ts.unwrap()), &DataType::Int64)?;
            let ts = ts_a.as_primitive::<Int64Type>();
            let act = codes(batch.column(p_action.unwrap()), &action_code)?;
            let px_a = cast_to(batch.column(p_price.unwrap()), &DataType::Float64)?;
            let px = px_a.as_primitive::<Float64Type>();
            let sz_a = cast_to(batch.column(p_size.unwrap()), &DataType::Int64)?;
            let sz = sz_a.as_primitive::<Int64Type>();
            let side = match p_side {
                Some(p) => Some(codes(batch.column(p), &side_code)?),
                None => None,
            };
            let oid_a = match p_oid {
                Some(p) => Some(cast_to(batch.column(p), &DataType::UInt64)?),
                None => None,
            };
            let oid = oid_a.as_ref().map(|a| a.as_primitive::<UInt64Type>());
            for i in 0..n {
                let a = act[i];
                if use_book {
                    let id = oid.map(|o| o.value(i)).unwrap_or(0);
                    let bid = side.as_ref().map(|s| s[i] == 1).unwrap_or(true);
                    match a {
                        A_RESET => book.clear(),
                        A_ADD | A_MODIFY => {
                            if !px.is_null(i) {
                                book.add(id, bid, px.value(i), sz.value(i));
                            }
                        }
                        A_CANCEL => book.remove(id),
                        _ => {}
                    }
                }
                if a != A_TRADE || px.is_null(i) {
                    continue;
                }
                let t = ts.value(i);
                if t < start {
                    continue;
                }
                if t >= end {
                    // arrival order is not strictly time order, so keep going until a whole row group lies beyond `end`
                    continue;
                }
                if gap_ns > 0 && last_t != i64::MIN && t - last_t > gap_ns {
                    // a row of nan just after the last tick: plots break the line here
                    out.ts.push(last_t + 1);
                    for nm in &names {
                        match *nm {
                            "price" => out.price.push(f64::NAN),
                            "size" => out.size.push(0),
                            "side" => out.side.push(b""),
                            "bid" => out.bid.push(f64::NAN),
                            "ask" => out.ask.push(f64::NAN),
                            "mid" => out.mid.push(f64::NAN),
                            "spread" => out.spread.push(f64::NAN),
                            _ => {}
                        }
                    }
                }
                last_t = t;
                out.ts.push(t);
                for nm in &names {
                    match *nm {
                        "price" => out.price.push(px.value(i)),
                        "size" => out.size.push(sz.value(i)),
                        "side" => out.side.push(match side.as_ref().map(|s| s[i]) {
                            Some(1) => b"Buy",
                            Some(2) => b"Sell",
                            _ => b"",
                        }),
                        _ => {}
                    }
                }
                if use_book {
                    let (b, aa) = book.best();
                    if names.contains(&"bid") {
                        out.bid.push(b);
                    }
                    if names.contains(&"ask") {
                        out.ask.push(aa);
                    }
                    if names.contains(&"mid") {
                        out.mid.push((b + aa) / 2.0);
                    }
                    if names.contains(&"spread") {
                        out.spread.push(aa - b);
                    }
                }
                emitted += 1;
                if out.len() >= CHUNK_ROWS {
                    w.append(out.take())?;
                }
                if rules.max_rows.is_some_and(|m| emitted >= m) {
                    break 'batches;
                }
            }
        }
        if out.len() > 0 {
            w.append(out.take())?;
        }
        let mut warnings = Vec::new();
        if emitted == 0 {
            warnings.push("no trades fell inside the requested window".to_string());
        }
        w.finish(&abs, Some("ts".into()), "UTC", warnings)
    };
    let meta = match run() {
        Ok(m) => m,
        Err(e) => {
            let _ = fs::remove_dir_all(&tmp);
            return Err(e);
        }
    };
    scol::commit(&tmp, &final_dir)?;
    Ok(CacheEntry { dir: final_dir, rows: meta.rows, schema: meta.schema(), hit: false, key })
}

/// Column names and storage types the loader can produce, for the compiler (no file read).
pub fn schema_columns() -> Vec<(&'static str, Dtype)> {
    OUTPUTS.to_vec()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn book_tracks_best_prices() {
        let mut b = Book::default();
        b.add(1, true, 100.0, 5);
        b.add(2, true, 100.5, 2);
        b.add(3, false, 101.0, 3);
        assert_eq!(b.best(), (100.5, 101.0));
        b.remove(2);
        assert_eq!(b.best(), (100.0, 101.0));
        b.add(1, true, 100.25, 5); // modify re-prices
        assert_eq!(b.best().0, 100.25);
        b.clear();
        assert!(b.best().0.is_nan());
    }

    #[test]
    fn parses_rules() {
        let r = BookRules::parse("[nq]\nfrom=\"2026-03-11\"\nto=\"2026-03-11 14:30\"\nbook=false\n", "nq").unwrap();
        assert_eq!(r.book, BookMode::Off);
        assert_eq!(r.to.unwrap() - r.from.unwrap(), (14 * 3600 + 30 * 60) * 1_000_000_000);
        assert!(BookRules::parse("[nq]\nfrom=\"2026-03-12\"\nto=\"2026-03-11\"\n", "nq").is_err());
    }
}
