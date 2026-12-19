//! Streaming, parallel CSV -> `.scol` ingestion in bounded memory.
//!
//! Pipeline: reader thread (windows of `chunk_bytes`, cut at record boundaries) -> rayon parse of sub-chunks of a
//! window (cut at record boundaries too) -> writer thread appending chunks in order.

use std::fs::File;
use std::io::{Read, Seek, SeekFrom};
use std::path::{Path, PathBuf};
use std::sync::mpsc::{Receiver, SyncSender, channel, sync_channel};

use anyhow::{Context, Result, anyhow, bail};
use rayon::prelude::*;

use crate::coldata::Chunk;
use crate::csv::{CsvPlan, ParseParams, ChunkResult, parse_chunk, parse_setup};
use crate::scol::{Meta, ScolWriter, SinkSpec};
use crate::types::Dtype;

pub const DEFAULT_CHUNK_BYTES: usize = 64 << 20;

pub enum PassError {
    /// Source-column indices whose values do not fit the sampled type; rerun with them as text.
    Restart(Vec<usize>),
    Fail(anyhow::Error),
}

impl From<anyhow::Error> for PassError {
    fn from(e: anyhow::Error) -> Self {
        PassError::Fail(e)
    }
}

#[derive(Default)]
pub struct PassStats {
    pub short_rows: u64,
    pub long_rows: u64,
    pub repaired: u64,
    /// Per kept column: (count, global 0-based data row of the first failure, text).
    pub bad: Vec<Option<(u64, u64, String)>>,
}

/// Last record boundary in `buf` (position right after a newline that is outside quotes).
fn last_row_boundary(buf: &[u8], quote: Option<u8>) -> Option<usize> {
    let nl = |hi: usize| memchr::memrchr(b'\n', &buf[..hi]);
    let Some(q) = quote else { return nl(buf.len()).map(|i| i + 1) };
    if memchr::memchr(q, buf).is_none() {
        return nl(buf.len()).map(|i| i + 1);
    }
    let total = count_byte(q, buf);
    let mut after = 0usize;
    let mut hi = buf.len();
    loop {
        let i = nl(hi)?;
        after += count_byte(q, &buf[i + 1..hi]);
        if (total - after) % 2 == 0 {
            return Some(i + 1);
        }
        hi = i;
    }
}

fn count_byte(b: u8, buf: &[u8]) -> usize {
    buf.iter().filter(|&&x| x == b).count()
}

/// Record-aligned cut points `[0, ..., len]` for splitting a window across threads.
fn split_points(buf: &[u8], target: usize, quote: Option<u8>) -> Vec<usize> {
    let len = buf.len();
    let n = (len / target.max(1)).max(1);
    if n == 1 {
        return vec![0, len];
    }
    let cands: Vec<usize> = (1..n).map(|k| k * len / n).collect();
    let has_quotes = quote.map(|q| memchr::memchr(q, buf).is_some()).unwrap_or(false);
    // inside-quotes state at each candidate = parity of quotes before it
    let parity: Vec<bool> = if has_quotes {
        let q = quote.unwrap();
        let mut edges = vec![0usize];
        edges.extend(&cands);
        edges.push(len);
        let counts: Vec<usize> = edges.par_windows(2).map(|w| count_byte(q, &buf[w[0]..w[1]])).collect();
        let mut acc = 0usize;
        cands
            .iter()
            .enumerate()
            .map(|(k, _)| {
                acc += counts[k];
                acc % 2 == 1
            })
            .collect()
    } else {
        vec![false; cands.len()]
    };
    let mut cuts = vec![0usize];
    for (k, &c) in cands.iter().enumerate() {
        let mut inside = parity[k];
        let mut p = c;
        let b = loop {
            let hit = match quote {
                Some(q) if has_quotes => memchr::memchr2(b'\n', q, &buf[p..]),
                _ => memchr::memchr(b'\n', &buf[p..]),
            };
            match hit {
                None => break len,
                Some(i) => {
                    let at = p + i;
                    if buf[at] == b'\n' {
                        if !inside {
                            break at + 1;
                        }
                    } else {
                        inside = !inside;
                    }
                    p = at + 1;
                }
            }
        };
        if b > *cuts.last().unwrap() && b < len {
            cuts.push(b);
        }
    }
    cuts.push(len);
    cuts
}

fn reader_thread(
    path: PathBuf,
    start: u64,
    chunk_bytes: usize,
    quote: Option<u8>,
    tx: SyncSender<Result<Vec<u8>>>,
    pool_rx: Receiver<Vec<u8>>,
) {
    let run = || -> Result<()> {
        let mut f = File::open(&path).with_context(|| format!("cannot open '{}'", path.display()))?;
        f.seek(SeekFrom::Start(start))?;
        let mut carry: Vec<u8> = Vec::new();
        loop {
            let mut buf = pool_rx.try_recv().unwrap_or_default();
            buf.clear();
            buf.reserve(chunk_bytes + carry.len());
            buf.append(&mut carry);
            let mut eof = false;
            let end;
            loop {
                let n = Read::by_ref(&mut f).take(chunk_bytes as u64).read_to_end(&mut buf)?;
                if n < chunk_bytes {
                    eof = true;
                    end = buf.len();
                    break;
                }
                if let Some(e) = last_row_boundary(&buf, quote) {
                    if e > 0 {
                        end = e;
                        break;
                    }
                }
                // a single record larger than the window: read more
            }
            carry.extend_from_slice(&buf[end..]);
            buf.truncate(end);
            if !buf.is_empty() && tx.send(Ok(buf)).is_err() {
                return Ok(());
            }
            if eof {
                return Ok(());
            }
        }
    };
    if let Err(e) = run() {
        let _ = tx.send(Err(e));
    }
}

fn writer_thread(mut w: ScolWriter, rx: Receiver<Vec<Chunk>>, kept: usize) -> Result<(ScolWriter, PassStats)> {
    let mut stats = PassStats { bad: vec![None; kept], ..Default::default() };
    for chunks in rx {
        for ch in chunks {
            stats.short_rows += ch.short_rows;
            stats.long_rows += ch.long_rows;
            stats.repaired += ch.repaired_utf8;
            for (k, b) in ch.bad.iter().enumerate() {
                if let Some(b) = b {
                    match &mut stats.bad[k] {
                        Some(e) => e.0 += b.count,
                        slot @ None => *slot = Some((b.count, w.rows() + b.first_row as u64, b.first_text.clone())),
                    }
                }
            }
            w.append(ch)?;
        }
    }
    Ok((w, stats))
}

fn parse_window(buf: &[u8], p: &ParseParams, threads: usize) -> Vec<ChunkResult> {
    let target = (buf.len() / (threads * 4).max(1)).clamp(256 << 10, 8 << 20);
    let cuts = split_points(buf, target, p.dialect.quote);
    cuts.par_windows(2).map(|w| parse_chunk(&buf[w[0]..w[1]], p)).collect()
}

pub fn run_pass(
    path: &Path,
    plan: &CsvPlan,
    force_text: &[usize],
    pool: &rayon::ThreadPool,
    chunk_bytes: usize,
    writer: ScolWriter,
) -> std::result::Result<(ScolWriter, PassStats), PassError> {
    let (specs, field_map, kept_src) = parse_setup(plan, force_text)?;
    let params = ParseParams {
        dialect: &plan.layout.dialect,
        ncols: plan.layout.ncols,
        field_map: &field_map,
        specs: &specs,
        nulls: &plan.nulls,
        decimal: plan.decimal,
        est_row_bytes: plan.avg_row_bytes,
    };
    let threads = pool.current_num_threads();
    let kept = specs.len();
    std::thread::scope(|s| {
        let (win_tx, win_rx) = sync_channel::<Result<Vec<u8>>>(1);
        let (pool_tx, pool_rx) = channel::<Vec<u8>>();
        let (out_tx, out_rx) = sync_channel::<Vec<Chunk>>(2);
        let reader = {
            let (p, start, quote) = (path.to_path_buf(), plan.layout.data_start, plan.layout.dialect.quote);
            s.spawn(move || reader_thread(p, start, chunk_bytes, quote, win_tx, pool_rx))
        };
        let writer_h = s.spawn(move || writer_thread(writer, out_rx, kept));

        let mut poisoned: Vec<usize> = Vec::new();
        let mut failure: Option<anyhow::Error> = None;
        for win in win_rx {
            let buf = match win {
                Ok(b) => b,
                Err(e) => {
                    failure = Some(e);
                    break;
                }
            };
            let results = pool.install(|| parse_window(&buf, &params, threads));
            let mut chunks = Vec::with_capacity(results.len());
            for r in results {
                poisoned.extend(r.poisoned.iter().map(|k| kept_src[*k]));
                chunks.push(r.chunk);
            }
            let _ = pool_tx.send(buf);
            if !poisoned.is_empty() {
                break;
            }
            if out_tx.send(chunks).is_err() {
                break;
            }
        }
        drop(out_tx);
        let _ = reader.join();
        let wres = writer_h.join().map_err(|_| anyhow!("writer thread panicked"))?;
        if !poisoned.is_empty() {
            poisoned.sort_unstable();
            poisoned.dedup();
            return Err(PassError::Restart(poisoned));
        }
        if let Some(e) = failure {
            return Err(PassError::Fail(e));
        }
        let (w, stats) = wres?;
        Ok((w, stats))
    })
}

/// Full CSV ingest into `tmp` (which must not exist yet). Returns the finished metadata.
pub fn ingest_csv(path: &Path, plan: &CsvPlan, threads: usize, chunk_bytes: usize, tmp: &Path) -> Result<Meta> {
    let kept: Vec<&crate::plan::ColPlan> = plan.resolved.cols.iter().filter(|c| c.keep).collect();
    let mut warnings = plan.warnings.clone();
    if plan.layout.empty {
        let w = ScolWriter::create(tmp, vec![])?;
        return w.finish(path, None, &plan.tz, warnings);
    }
    let threads = if threads == 0 { std::thread::available_parallelism().map(|n| n.get()).unwrap_or(4) } else { threads };
    let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().context("starting worker threads")?;
    let chunk_bytes = chunk_bytes.clamp(1 << 16, 1 << 30);
    let mut force_text: Vec<usize> = Vec::new();
    let mut restarts = 0;
    loop {
        let _ = std::fs::remove_dir_all(tmp);
        let sinks: Vec<SinkSpec> = kept
            .iter()
            .map(|c| SinkSpec {
                name: c.name.clone(),
                dtype: if force_text.contains(&c.index) { Dtype::Text } else { plan.init[c.index] },
                source: c.source.clone(),
                index: c.index,
            })
            .collect();
        let writer = ScolWriter::create(tmp, sinks)?;
        match run_pass(path, plan, &force_text, &pool, chunk_bytes, writer) {
            Ok((writer, stats)) => {
                let pairs = writer.columns();
                let (primary, pw) = crate::plan::choose_primary_time(plan.map_primary_time.as_deref(), &pairs);
                warnings.extend(pw);
                warnings.extend(post_warnings(plan, &kept, &pairs, &writer.null_counts(), &stats, &force_text));
                return writer.finish(path, primary, &plan.tz, warnings);
            }
            Err(PassError::Restart(cols)) => {
                restarts += 1;
                for c in cols {
                    if !force_text.contains(&c) {
                        let name = plan.resolved.cols[c].name.clone();
                        warnings.push(format!(
                            "column '{name}' looked {} in the first rows but a later value does not fit; read as text",
                            plan.init[c].user_type_name()
                        ));
                        force_text.push(c);
                    }
                }
                if restarts > plan.layout.ncols + 2 {
                    bail!("internal error: ingest kept restarting");
                }
            }
            Err(PassError::Fail(e)) => return Err(e),
        }
    }
}

fn post_warnings(
    plan: &CsvPlan,
    kept: &[&crate::plan::ColPlan],
    final_cols: &[(String, Dtype)],
    nulls: &[u64],
    st: &PassStats,
    force_text: &[usize],
) -> Vec<String> {
    let mut w = Vec::new();
    if st.short_rows > 0 {
        w.push(format!("{} row(s) had fewer fields than the header; missing values were filled with null", st.short_rows));
    }
    if st.long_rows > 0 {
        w.push(format!("{} row(s) had more fields than the header; the extra fields were ignored", st.long_rows));
    }
    if st.repaired > 0 {
        w.push(format!("{} text value(s) were not valid UTF-8 and were repaired", st.repaired));
    }
    for (k, c) in kept.iter().enumerate() {
        if let Some((n, row, text)) = &st.bad[k] {
            let ty = plan.init[c.index].user_type_name();
            w.push(format!("column '{}': {n} value(s) could not be read as {ty}; stored as null (first: '{text}' at data row {})", c.name, row + 1));
        }
    }
    let mut null_lines = Vec::new();
    for (k, (name, dtype)) in final_cols.iter().enumerate() {
        let n = nulls[k];
        if n == 0 {
            continue;
        }
        let c = kept[k];
        let init = if force_text.contains(&c.index) { Dtype::Text } else { plan.init[c.index] };
        let line = match dtype {
            Dtype::Text => continue,
            Dtype::Bool => format!("column '{name}': {n} null value(s) read as false"),
            Dtype::Time => format!("column '{name}': {n} null value(s) stored as NaT (minimum int64)"),
            Dtype::F64 if matches!(init, Dtype::I64 | Dtype::I32) => {
                format!("column '{name}': {n} null value(s); integer column promoted to float, nulls are NaN")
            }
            _ => format!("column '{name}': {n} null value(s) stored as NaN"),
        };
        null_lines.push(line);
    }
    let extra = null_lines.len().saturating_sub(10);
    w.extend(null_lines.into_iter().take(10));
    if extra > 0 {
        w.push(format!("... and {extra} more column(s) contain nulls"));
    }
    w
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn boundary_ignores_newlines_in_quotes() {
        let b = b"a,b\n\"x\ny\",2\n\"un";
        // last newline outside quotes is after `\"x\ny\",2`
        assert_eq!(last_row_boundary(b, Some(b'"')), Some(b"a,b\n\"x\ny\",2\n".len()));
        assert_eq!(last_row_boundary(b"1\n2\n3", Some(b'"')), Some(4));
        assert_eq!(last_row_boundary(b"no newline", Some(b'"')), None);
    }

    #[test]
    fn splits_are_record_aligned() {
        let mut data = Vec::new();
        for i in 0..5000 {
            if i % 7 == 0 {
                data.extend_from_slice(format!("\"multi\nline {i}\",{i}\n").as_bytes());
            } else {
                data.extend_from_slice(format!("plain {i},{i}\n").as_bytes());
            }
        }
        let cuts = split_points(&data, 4096, Some(b'"'));
        assert!(cuts.len() > 3);
        assert_eq!(*cuts.first().unwrap(), 0);
        assert_eq!(*cuts.last().unwrap(), data.len());
        for w in cuts.windows(2) {
            assert!(w[0] < w[1]);
            let part = &data[w[0]..w[1]];
            assert_eq!(part.last(), Some(&b'\n'));
            let quotes = part.iter().filter(|&&b| b == b'"').count();
            assert_eq!(quotes % 2, 0, "cut inside a quoted field");
        }
    }
}
