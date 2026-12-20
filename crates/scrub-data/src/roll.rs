//! Contract rollover: stitches the per-contract `.scol` caches of a futures series into one continuous table.
//!
//! Rules come from a `rollover.toml` section (see docs/user/rollover.md). Contracts are ordered, a roll time is chosen
//! for every pair of neighbours (by volume, by days before expiry, or from a fixed schedule), each contract supplies
//! the rows between its two roll times, and the price columns of the older segments can be back-adjusted so the
//! series has no gap at the joins. A `contract` column names the contract each row came from.

use std::collections::BTreeMap;
use std::fs;
use std::path::{Path, PathBuf};

use anyhow::{Context, Result, bail};
use chrono::{Datelike, NaiveDate, Weekday};

use crate::coldata::{Chunk, ColData, TextData};
use crate::scol::{self, ScolColumn, ScolTable, SinkSpec};
use crate::types::{CacheEntry, Dtype};

const NS_DAY: i64 = 86_400_000_000_000;
const CHUNK_ROWS: usize = 1 << 20;
pub const CONTRACT_COL: &str = "contract";

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum RollKind {
    Volume,
    Date,
    Schedule,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Adjust {
    None,
    Difference,
    Ratio,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Order {
    FirstTime,
    Name,
    Expiry,
}

#[derive(Clone, Debug)]
pub struct RollRules {
    pub name: String,
    pub kind: RollKind,
    pub order: Order,
    /// Volume column; `None` counts rows per day instead.
    pub volume: Option<String>,
    pub confirm_days: usize,
    pub days_before_expiry: i64,
    /// Contract name -> expiry day (days since 1970-01-01). Missing names are inferred from the name.
    pub expiry: BTreeMap<String, i64>,
    /// Roll days (days since 1970-01-01), one per join, for `schedule`.
    pub schedule: Vec<i64>,
    pub adjust: Adjust,
    pub adjust_on: Option<String>,
    pub price: Option<Vec<String>>,
    pub time: Option<String>,
    /// Text of the section, for cache keys.
    pub text: String,
}

fn day_of(s: &str) -> Result<i64> {
    let d = NaiveDate::parse_from_str(s.trim(), "%Y-%m-%d").with_context(|| format!("'{s}' is not a date, write it like 2026-03-20"))?;
    Ok(days_since_epoch(d))
}

fn days_since_epoch(d: NaiveDate) -> i64 {
    (d - NaiveDate::from_ymd_opt(1970, 1, 1).unwrap()).num_days()
}

impl RollRules {
    /// Reads the `[name]` section of a `rollover.toml`.
    pub fn parse(file_text: &str, name: &str) -> Result<RollRules> {
        let doc: toml::Table = file_text.parse().context("rollover.toml is not valid TOML")?;
        let sec = match doc.get(name) {
            Some(toml::Value::Table(t)) => t,
            _ => {
                let have: Vec<&str> = doc.iter().filter(|(_, v)| v.is_table()).map(|(k, _)| k.as_str()).collect();
                bail!("rollover.toml has no [{name}] section{}", if have.is_empty() { String::new() } else { format!(" (it has: {})", have.join(", ")) });
            }
        };
        let s = |k: &str| sec.get(k).and_then(|v| v.as_str()).map(|x| x.trim().to_string()).filter(|x| !x.is_empty());
        let int = |k: &str| sec.get(k).and_then(|v| v.as_integer());
        let kind = match s("rule").as_deref().unwrap_or("volume") {
            "volume" => RollKind::Volume,
            "date" => RollKind::Date,
            "schedule" => RollKind::Schedule,
            o => bail!("[{name}] rule = \"{o}\": use volume, date or schedule"),
        };
        let order = match s("order").as_deref().unwrap_or("first_time") {
            "first_time" => Order::FirstTime,
            "name" => Order::Name,
            "expiry" => Order::Expiry,
            o => bail!("[{name}] order = \"{o}\": use first_time, name or expiry"),
        };
        let adjust = match s("adjust").as_deref().unwrap_or("none") {
            "none" => Adjust::None,
            "difference" | "diff" | "panama" => Adjust::Difference,
            "ratio" | "proportional" => Adjust::Ratio,
            o => bail!("[{name}] adjust = \"{o}\": use none, difference or ratio"),
        };
        let mut expiry = BTreeMap::new();
        if let Some(toml::Value::Table(t)) = sec.get("expiry") {
            for (k, v) in t {
                let d = v.as_str().ok_or_else(|| anyhow::anyhow!("[{name}.expiry] {k} must be a date like \"2026-03-20\""))?;
                expiry.insert(k.clone(), day_of(d)?);
            }
        }
        let mut schedule = Vec::new();
        if let Some(toml::Value::Array(a)) = sec.get("schedule") {
            for v in a {
                schedule.push(day_of(v.as_str().ok_or_else(|| anyhow::anyhow!("[{name}] schedule holds dates like \"2026-03-12\""))?)?);
            }
        }
        let price = sec.get("price").and_then(|v| v.as_array()).map(|a| a.iter().filter_map(|x| x.as_str().map(String::from)).collect());
        let rules = RollRules {
            name: name.to_string(),
            kind,
            order,
            volume: s("volume"),
            confirm_days: int("confirm_days").unwrap_or(1).max(1) as usize,
            days_before_expiry: int("days_before_expiry").unwrap_or(8).max(0),
            expiry,
            schedule,
            adjust,
            adjust_on: s("adjust_on"),
            price,
            time: s("time"),
            text: toml::to_string(sec).unwrap_or_default(),
        };
        if rules.kind == RollKind::Schedule && rules.schedule.is_empty() {
            bail!("[{name}] rule = \"schedule\" needs schedule = [\"2026-03-12\", ...] (one date per roll)");
        }
        Ok(rules)
    }
}

/// `NQH6`, `NQH26`, `NQ_H2026`, `NQ-2026-03`, `NQ_202603` -> the third Friday of that month, as a day number.
pub fn infer_expiry(contract: &str) -> Option<i64> {
    const CODES: &str = "FGHJKMNQUVXZ";
    let b: Vec<char> = contract.chars().collect();
    let digits_tail = b.iter().rev().take_while(|c| c.is_ascii_digit()).count();
    let (year, month) = if digits_tail >= 6 && b.len() >= 6 {
        // ...YYYYMM or ...YYYY-MM
        let t: String = b[b.len() - 6..].iter().collect();
        (t[..4].parse::<i32>().ok()?, t[4..].parse::<u32>().ok()?)
    } else if b.len() > digits_tail && digits_tail >= 1 && digits_tail <= 4 && CODES.contains(b[b.len() - digits_tail - 1]) {
        let m = CODES.find(b[b.len() - digits_tail - 1])? as u32 + 1;
        let d: String = b[b.len() - digits_tail..].iter().collect();
        let n: i32 = d.parse().ok()?;
        let y = match digits_tail {
            1 => 2020 + n,
            2 => 2000 + n,
            4 => n,
            _ => return None,
        };
        (y, m)
    } else if b.len() >= 7 && b[b.len() - 3] == '-' {
        let t: String = b[b.len() - 7..].iter().collect();
        (t[..4].parse::<i32>().ok()?, t[5..].parse::<u32>().ok()?)
    } else {
        return None;
    };
    let first = NaiveDate::from_ymd_opt(year, month, 1)?;
    let to_fri = (7 + Weekday::Fri.num_days_from_monday() as i64 - first.weekday().num_days_from_monday() as i64) % 7;
    Some(days_since_epoch(first) + to_fri + 14)
}

#[derive(Clone, Debug)]
pub struct Contract {
    /// Contract name (the file stem).
    pub name: String,
    /// Ingested `.scol` directory of the contract's file.
    pub dir: PathBuf,
}

fn f64_at(c: &ScolColumn, i: usize) -> f64 {
    match c.dtype() {
        Dtype::F64 => c.f64s()[i],
        Dtype::F32 => c.f32s()[i] as f64,
        Dtype::I64 | Dtype::Time => c.i64s()[i] as f64,
        Dtype::I32 => c.i32s()[i] as f64,
        _ => f64::NAN,
    }
}

fn is_float(d: Dtype) -> bool {
    matches!(d, Dtype::F64 | Dtype::F32)
}

struct Loaded {
    name: String,
    t: ScolTable,
}

fn days_volume(l: &Loaded, time_col: &str, vol: Option<&str>) -> Result<BTreeMap<i64, f64>> {
    let times = l.t.col(time_col)?.times();
    let vc = l.t.find(vol.unwrap_or("volume"));
    let mut m: BTreeMap<i64, f64> = BTreeMap::new();
    for (i, &t) in times.iter().enumerate() {
        let w = match vc {
            Some(c) => {
                let x = f64_at(c, i);
                if x.is_finite() { x } else { 0.0 }
            }
            None => 1.0,
        };
        *m.entry(t.div_euclid(NS_DAY)).or_insert(0.0) += w;
    }
    Ok(m)
}

/// Roll time (ns, start of a UTC day) for every join between neighbouring contracts. Non-decreasing.
fn roll_times(ls: &[Loaded], time_col: &str, rules: &RollRules) -> Result<Vec<i64>> {
    let n = ls.len();
    let mut out: Vec<i64> = Vec::with_capacity(n.saturating_sub(1));
    let vols: Vec<BTreeMap<i64, f64>> = if rules.kind == RollKind::Volume {
        ls.iter().map(|l| days_volume(l, time_col, rules.volume.as_deref())).collect::<Result<_>>()?
    } else {
        Vec::new()
    };
    let mut prev_day = i64::MIN;
    for i in 0..n.saturating_sub(1) {
        let day = match rules.kind {
            RollKind::Schedule => *rules.schedule.get(i).ok_or_else(|| anyhow::anyhow!("schedule has {} dates but {} contracts need {} rolls", rules.schedule.len(), n, n - 1))?,
            RollKind::Date => {
                let ex = rules
                    .expiry
                    .get(&ls[i].name)
                    .copied()
                    .or_else(|| infer_expiry(&ls[i].name))
                    .ok_or_else(|| anyhow::anyhow!("cannot tell when contract '{}' expires; add it under [{}.expiry], e.g. {} = \"2026-03-20\"", ls[i].name, rules.name, ls[i].name))?;
                ex - rules.days_before_expiry
            }
            RollKind::Volume => {
                let (a, b) = (&vols[i], &vols[i + 1]);
                let last_a = a.keys().next_back().copied().unwrap_or(i64::MIN);
                let mut days: Vec<i64> = a.keys().chain(b.keys()).copied().filter(|d| *d >= prev_day).collect();
                days.sort_unstable();
                days.dedup();
                let mut found = None;
                let mut streak_start = None;
                let mut streak = 0usize;
                for d in days {
                    let (va, vb) = (a.get(&d).copied().unwrap_or(0.0), b.get(&d).copied().unwrap_or(0.0));
                    if vb > va && vb > 0.0 {
                        if streak == 0 {
                            streak_start = Some(d);
                        }
                        streak += 1;
                        if streak >= rules.confirm_days {
                            found = streak_start;
                            break;
                        }
                    } else {
                        streak = 0;
                    }
                }
                // never overtaken: stay on the older contract until its data ends
                found.unwrap_or(last_a.saturating_add(1))
            }
        };
        let day = day.max(prev_day);
        prev_day = day;
        out.push(day.saturating_mul(NS_DAY));
    }
    Ok(out)
}

fn push_slice(dst: &mut ColData, src: &ScolColumn, lo: usize, hi: usize, adj: Option<(Adjust, f64)>) {
    let apply = |x: f64| match adj {
        Some((Adjust::Difference, v)) => x + v,
        Some((Adjust::Ratio, v)) => x * v,
        _ => x,
    };
    match dst {
        ColData::F64(v) => v.extend(src.f64s()[lo..hi].iter().map(|&x| apply(x))),
        ColData::F32(v) => v.extend(src.f32s()[lo..hi].iter().map(|&x| apply(x as f64) as f32)),
        ColData::I64(v) => v.extend_from_slice(&src.i64s()[lo..hi]),
        ColData::Time(v) => v.extend_from_slice(&src.times()[lo..hi]),
        ColData::I32(v) => v.extend_from_slice(&src.i32s()[lo..hi]),
        ColData::Bool(v) => v.extend_from_slice(&src.bools()[lo..hi]),
        ColData::Text(t) => {
            for i in lo..hi {
                t.push(src.text_bytes(i));
            }
        }
    }
}

/// Stitches `contracts` (already ingested) into `<cache_dir>/data/<key>/` and returns the new cache entry.
pub fn roll(contracts: &[Contract], rules: &RollRules, cache_dir: &Path) -> Result<CacheEntry> {
    if contracts.is_empty() {
        bail!("rollover '{}': no contract files matched", rules.name);
    }
    let mut h = blake3::Hasher::new();
    h.update(b"scrub-roll\0");
    h.update(&crate::types::INGEST_VERSION.to_le_bytes());
    h.update(rules.text.as_bytes());
    for c in contracts {
        h.update(c.name.as_bytes());
        h.update(&[0]);
        h.update(c.dir.to_string_lossy().as_bytes());
        h.update(&[0]);
    }
    let key = format!("r{}", &h.finalize().to_hex()[..15]);
    let root = scol::data_dir(cache_dir);
    fs::create_dir_all(&root)?;
    let final_dir = root.join(&key);
    if let Some(m) = scol::validate(&final_dir) {
        return Ok(CacheEntry { dir: final_dir, rows: m.rows, schema: m.schema(), hit: true, key });
    }

    let mut ls: Vec<Loaded> = Vec::new();
    for c in contracts {
        ls.push(Loaded { name: c.name.clone(), t: ScolTable::open(&c.dir).with_context(|| format!("contract '{}'", c.name))? });
    }
    let first = &ls[0].t;
    let time_col = rules
        .time
        .clone()
        .or_else(|| first.meta.primary_time.clone())
        .ok_or_else(|| anyhow::anyhow!("rollover '{}': the data has no time column; set time = \"column\" in rollover.toml", rules.name))?;
    for l in &ls {
        if l.t.cols.len() != first.cols.len() || l.t.cols.iter().zip(&first.cols).any(|(a, b)| a.meta.name != b.meta.name || a.dtype() != b.dtype()) {
            bail!("contract '{}' has different columns from '{}'; every contract file needs the same columns (use one .scrubmap)", l.name, ls[0].name);
        }
        l.t.col(&time_col)?;
    }
    if first.find(CONTRACT_COL).is_some() {
        bail!("the data already has a column named `{CONTRACT_COL}`; rename it in the .scrubmap");
    }

    // order the contracts
    let tcol = |l: &Loaded| l.t.find(&time_col).map(|c| c.times().first().copied().unwrap_or(i64::MAX)).unwrap_or(i64::MAX);
    match rules.order {
        Order::FirstTime => ls.sort_by_key(|l| tcol(l)),
        Order::Name => ls.sort_by(|a, b| a.name.cmp(&b.name)),
        Order::Expiry => ls.sort_by_key(|l| rules.expiry.get(&l.name).copied().or_else(|| infer_expiry(&l.name)).unwrap_or(i64::MAX)),
    }

    let first = &ls[0].t;
    let rolls = roll_times(&ls, &time_col, rules)?;
    let bounds = |i: usize| -> (i64, i64) { (if i == 0 { i64::MIN } else { rolls[i - 1] }, if i + 1 == ls.len() { i64::MAX } else { rolls[i] }) };
    // row range of every contract
    let ranges: Vec<(usize, usize)> = ls
        .iter()
        .enumerate()
        .map(|(i, l)| {
            let t = l.t.col(&time_col).unwrap().times();
            let (lo, hi) = bounds(i);
            (t.partition_point(|&x| x < lo), t.partition_point(|&x| x < hi))
        })
        .collect();

    // price adjustment, from the newest join backwards
    let float_cols: Vec<&str> = first.cols.iter().filter(|c| is_float(c.dtype())).map(|c| c.meta.name.as_str()).collect();
    let adjust_on = rules.adjust_on.clone().or_else(|| ["close", "price", "last", "trade_price"].iter().find(|n| float_cols.contains(n)).map(|s| s.to_string()));
    let price_cols: Vec<String> = match &rules.price {
        Some(p) => p.clone(),
        None => ["open", "high", "low", "close", "price", "last", "bid", "ask", "trade_price"].iter().filter(|n| float_cols.contains(n)).map(|s| s.to_string()).collect(),
    };
    for p in &price_cols {
        match first.find(p) {
            Some(c) if is_float(c.dtype()) => {}
            Some(_) => bail!("rollover '{}': price column '{p}' must be a float column to adjust", rules.name),
            None => bail!("rollover '{}': price column '{p}' does not exist", rules.name),
        }
    }
    let mut seg_adj: Vec<f64> = vec![if rules.adjust == Adjust::Ratio { 1.0 } else { 0.0 }; ls.len()];
    let mut warnings: Vec<String> = Vec::new();
    if rules.adjust != Adjust::None {
        let col = adjust_on.clone().ok_or_else(|| anyhow::anyhow!("rollover '{}': set adjust_on = \"column\" (no close/price/last column found)", rules.name))?;
        let mut acc = seg_adj[ls.len() - 1];
        for i in (0..ls.len().saturating_sub(1)).rev() {
            let (a_lo, a_hi) = ranges[i];
            // next non-empty segment after i
            let nxt = (i + 1..ls.len()).find(|&j| ranges[j].1 > ranges[j].0);
            if let (true, Some(j)) = (a_hi > a_lo, nxt) {
                let old = f64_at(ls[i].t.col(&col)?, a_hi - 1);
                let new = f64_at(ls[j].t.col(&col)?, ranges[j].0);
                if old.is_finite() && new.is_finite() && (rules.adjust == Adjust::Difference || old != 0.0) {
                    match rules.adjust {
                        Adjust::Difference => acc += new - old,
                        Adjust::Ratio => acc *= new / old,
                        Adjust::None => {}
                    }
                }
            } else if a_hi > a_lo {
                // nothing after: no join to adjust
            }
            seg_adj[i] = acc;
        }
        if rules.adjust == Adjust::Ratio && seg_adj.iter().any(|v| !(*v > 0.0 && v.is_finite())) {
            warnings.push("ratio adjustment produced a non-positive factor; check the prices at the joins".into());
        }
    }

    // write
    let mut specs: Vec<SinkSpec> = first.cols.iter().map(|c| SinkSpec { name: c.meta.name.clone(), dtype: c.dtype(), source: c.meta.source.clone(), index: c.meta.index }).collect();
    specs.push(SinkSpec { name: CONTRACT_COL.into(), dtype: Dtype::Text, source: "rollover".into(), index: first.cols.len() });
    scol::sweep_stale_temps(&root);
    let tmp = scol::temp_dir_for(&root, &key);
    let run = || -> Result<scol::Meta> {
        let mut w = scol::ScolWriter::create(&tmp, specs.clone())?;
        for (i, l) in ls.iter().enumerate() {
            let (lo_all, hi_all) = ranges[i];
            let mut lo = lo_all;
            while lo < hi_all {
                let hi = (lo + CHUNK_ROWS).min(hi_all);
                let mut cols: Vec<ColData> = Vec::with_capacity(specs.len());
                for c in &l.t.cols {
                    let mut d = ColData::empty(c.dtype());
                    let adj = if rules.adjust != Adjust::None && price_cols.iter().any(|p| *p == c.meta.name) { Some((rules.adjust, seg_adj[i])) } else { None };
                    push_slice(&mut d, c, lo, hi, adj);
                    cols.push(d);
                }
                let mut names = TextData::with_capacity(hi - lo, (hi - lo) * l.name.len());
                for _ in lo..hi {
                    names.push(l.name.as_bytes());
                }
                cols.push(ColData::Text(names));
                let n = cols.len();
                w.append(Chunk { rows: hi - lo, cols, nulls: vec![0; n], bad: vec![None; n], short_rows: 0, long_rows: 0, repaired_utf8: 0, notes: vec![] })?;
                lo = hi;
            }
        }
        w.finish(Path::new(&format!("rollover:{}", rules.name)), Some(time_col.clone()), &first.meta.tz, warnings.clone())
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn expiry_inference() {
        // 2026-03-20 is the third Friday of March 2026
        let d = NaiveDate::from_ymd_opt(2026, 3, 20).unwrap();
        assert_eq!(infer_expiry("NQH6"), Some(days_since_epoch(d)));
        assert_eq!(infer_expiry("NQH26"), Some(days_since_epoch(d)));
        assert_eq!(infer_expiry("NQ_H2026"), Some(days_since_epoch(d)));
        assert_eq!(infer_expiry("NQ_202603"), Some(days_since_epoch(d)));
        assert_eq!(infer_expiry("NQ-2026-03"), Some(days_since_epoch(d)));
        assert_eq!(infer_expiry("prices"), None);
    }

    #[test]
    fn parse_rules() {
        let r = RollRules::parse("[nq]\nrule=\"date\"\ndays_before_expiry=5\nadjust=\"difference\"\n[nq.expiry]\nNQH6=\"2026-03-20\"\n", "nq").unwrap();
        assert_eq!(r.kind, RollKind::Date);
        assert_eq!(r.days_before_expiry, 5);
        assert_eq!(r.adjust, Adjust::Difference);
        assert_eq!(r.expiry.len(), 1);
        assert!(RollRules::parse("[nq]\n", "es").unwrap_err().to_string().contains("no [es] section"));
        assert!(RollRules::parse("[x]\nrule=\"schedule\"\n", "x").is_err());
    }

    fn csv(path: &Path, rows: &[(&str, f64, f64)]) {
        let mut t = String::from("time,close,volume\n");
        for (ts, c, v) in rows {
            t += &format!("{ts},{c},{v}\n");
        }
        fs::write(path, t).unwrap();
    }

    #[test]
    fn roll_end_to_end() {
        let dir = tempfile::tempdir().unwrap();
        let cache = dir.path().join("cache");
        let (a, b) = (dir.path().join("NQH6.csv"), dir.path().join("NQM6.csv"));
        csv(&a, &[("2026-03-02T10:00:00Z", 100.5, 9.0), ("2026-03-03T10:00:00Z", 101.5, 9.0), ("2026-03-04T10:00:00Z", 102.5, 2.0), ("2026-03-05T10:00:00Z", 103.5, 1.0)]);
        csv(&b, &[("2026-03-03T10:00:00Z", 110.5, 1.0), ("2026-03-04T10:00:00Z", 111.5, 5.0), ("2026-03-05T10:00:00Z", 112.5, 6.0), ("2026-03-06T10:00:00Z", 113.5, 6.0)]);
        let map = crate::Mapping::parse("").unwrap();
        let mut cs = vec![];
        for p in [&a, &b] {
            let e = crate::ingest(p, &map, &crate::IngestOpts::new(&cache)).unwrap();
            cs.push(Contract { name: p.file_stem().unwrap().to_string_lossy().into(), dir: e.dir });
        }
        let rules = RollRules::parse("[nq]\nrule=\"volume\"\nadjust=\"difference\"\n", "nq").unwrap();
        let out = roll(&cs, &rules, &cache).unwrap();
        // volume of M6 first passes H6 on 03-04, so H6 supplies 03-02 and 03-03 and M6 the rest
        assert_eq!(out.rows, 5);
        let t = ScolTable::open(&out.dir).unwrap();
        let close = t.col("close").unwrap().f64s().to_vec();
        // old = 101.5, new = 111.5: earlier rows shift by +10
        assert_eq!(close, vec![110.5, 111.5, 111.5, 112.5, 113.5]);
        let c = t.col("contract").unwrap();
        assert_eq!((c.text(0), c.text(1), c.text(2), c.text(4)), ("NQH6", "NQH6", "NQM6", "NQM6"));
        // second call reuses the cache
        assert!(roll(&cs, &rules, &cache).unwrap().hit);
    }
}
