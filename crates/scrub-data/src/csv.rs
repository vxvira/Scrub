//! CSV reading: record scanner (RFC 4180), dialect / header / type sniffing, and the per-chunk typed parser.

use std::fs::File;
use std::io::Read;
use std::path::Path;

use anyhow::{Context, Result, bail};

use crate::coldata::{BadValue, Chunk, ColData, TextData};
use crate::fields::{NullSet, parse_bool, parse_f64, parse_i64, trim_ascii};
use crate::mapping::{HeaderMode, Mapping};
use crate::plan::{ColPlan, Resolved, resolve};
use crate::time::{NAT, TimeParser, TzCtx, parse_iso};
use crate::types::{ColInfo, Dtype, Schema};

pub const SAMPLE_ROWS: usize = 20_000;
const HEAD_BYTES: usize = 8 << 20;

#[derive(Clone, Debug)]
pub struct Dialect {
    pub delim: u8,
    pub quote: Option<u8>,
    pub comment: Option<Vec<u8>>,
}

#[derive(Clone, Copy, Debug)]
pub struct Span {
    pub start: usize,
    pub end: usize,
    pub quoted: bool,
    /// The quoted text contains doubled quotes that need collapsing.
    pub esc: bool,
}

/// Scans one record starting at `pos`; fills `spans` (cleared first) and returns the position after the terminator.
/// Handles quotes with doubled-quote escapes, embedded delimiters/newlines, CRLF and LF, a missing final newline.
pub fn parse_row(buf: &[u8], mut pos: usize, d: &Dialect, spans: &mut Vec<Span>) -> usize {
    spans.clear();
    let len = buf.len();
    loop {
        if let (Some(q), Some(&c)) = (d.quote, buf.get(pos)) {
            if c == q {
                let start = pos + 1;
                let mut p = start;
                let mut esc = false;
                let end;
                loop {
                    match memchr::memchr(q, &buf[p..]) {
                        None => {
                            end = len;
                            p = len;
                            break;
                        }
                        Some(i) => {
                            let at = p + i;
                            if at + 1 < len && buf[at + 1] == q {
                                esc = true;
                                p = at + 2;
                                continue;
                            }
                            end = at;
                            p = at + 1;
                            break;
                        }
                    }
                }
                spans.push(Span { start, end, quoted: true, esc });
                pos = p;
                // tolerate junk between the closing quote and the delimiter
                match memchr::memchr2(d.delim, b'\n', &buf[pos.min(len)..]) {
                    None => return len,
                    Some(i) => {
                        let at = pos + i;
                        if buf[at] == d.delim {
                            pos = at + 1;
                            continue;
                        }
                        return at + 1;
                    }
                }
            }
        }
        let rest = &buf[pos.min(len)..];
        match memchr::memchr2(d.delim, b'\n', rest) {
            None => {
                spans.push(Span { start: pos, end: len, quoted: false, esc: false });
                return len;
            }
            Some(i) => {
                let at = pos + i;
                let mut e = at;
                if buf[at] == b'\n' && e > pos && buf[e - 1] == b'\r' {
                    e -= 1;
                }
                spans.push(Span { start: pos, end: e, quoted: false, esc: false });
                if buf[at] == d.delim {
                    pos = at + 1;
                    continue;
                }
                return at + 1;
            }
        }
    }
}

/// Field text with quotes removed and doubled quotes collapsed.
pub fn field_text<'a>(buf: &'a [u8], s: &Span, quote: u8, scratch: &'a mut Vec<u8>) -> &'a [u8] {
    let raw = &buf[s.start..s.end];
    if !s.esc {
        return raw;
    }
    scratch.clear();
    let mut i = 0;
    while i < raw.len() {
        scratch.push(raw[i]);
        if raw[i] == quote && raw.get(i + 1) == Some(&quote) {
            i += 1;
        }
        i += 1;
    }
    scratch
}

pub fn lossy(b: &[u8]) -> String {
    String::from_utf8_lossy(b).into_owned()
}

// ---- sniffing ---------------------------------------------------------------------------------------------

const C_INT: u8 = 1;
const C_FLOAT: u8 = 2;
const C_BOOL: u8 = 4;
const C_TIME: u8 = 8;

/// Strict class mask of a non-null field; `None` for a null.
fn classify(f: &[u8], quoted: bool, nulls: &NullSet, dec: u8, utc: &mut TzCtx) -> Option<u8> {
    if f.is_empty() || nulls.is_null(f) {
        return None;
    }
    if !quoted {
        if parse_i64(f).is_some() {
            return Some(C_INT | C_FLOAT);
        }
        if parse_f64(f, dec).is_some() {
            return Some(C_FLOAT);
        }
    }
    if parse_bool(f, false).is_some() {
        return Some(C_BOOL);
    }
    if f.len() >= 10 && f[0].is_ascii_digit() && parse_iso(f, utc).is_some() {
        return Some(C_TIME);
    }
    Some(0)
}

#[derive(Clone, Debug)]
struct ColInference {
    mask: u8,
    nonnull: u64,
    nulls: u64,
    lenient_numeric: u64,
}

impl ColInference {
    fn new() -> Self {
        ColInference { mask: C_INT | C_FLOAT | C_BOOL | C_TIME, nonnull: 0, nulls: 0, lenient_numeric: 0 }
    }
    fn dtype(&self) -> Dtype {
        if self.nonnull == 0 {
            Dtype::F64
        } else if self.mask & C_INT != 0 {
            if self.nulls > 0 { Dtype::F64 } else { Dtype::I64 }
        } else if self.mask & C_FLOAT != 0 {
            Dtype::F64
        } else if self.mask & C_BOOL != 0 {
            Dtype::Bool
        } else if self.mask & C_TIME != 0 {
            Dtype::Time
        } else {
            Dtype::Text
        }
    }
}

fn detect_delimiter(buf: &[u8], quote: Option<u8>, comment: &Option<Vec<u8>>) -> u8 {
    let mut best = (b',', -1.0f64);
    let mut spans = Vec::new();
    for &cand in &[b',', b'\t', b';', b'|'] {
        let d = Dialect { delim: cand, quote, comment: comment.clone() };
        let mut counts: Vec<usize> = Vec::new();
        let mut pos = 0;
        while pos < buf.len() && counts.len() < 100 {
            if let Some(c) = comment {
                if buf[pos..].starts_with(c) {
                    pos = memchr::memchr(b'\n', &buf[pos..]).map(|i| pos + i + 1).unwrap_or(buf.len());
                    continue;
                }
            }
            pos = parse_row(buf, pos, &d, &mut spans);
            if spans.len() == 1 && spans[0].start == spans[0].end {
                continue;
            }
            counts.push(spans.len());
        }
        if counts.len() > 1 && pos >= buf.len() {
            // the last row may be cut by the sample boundary; it does not count against consistency
        }
        if counts.is_empty() {
            continue;
        }
        let mut freq = std::collections::HashMap::new();
        for c in &counts {
            *freq.entry(*c).or_insert(0usize) += 1;
        }
        let (&modal, &f) = freq.iter().max_by_key(|(c, f)| (**f, **c)).unwrap();
        if modal < 2 {
            continue;
        }
        let frac = f as f64 / counts.len() as f64;
        if frac < 0.7 {
            continue;
        }
        let score = frac * 1000.0 + (modal.min(100)) as f64;
        if score > best.1 {
            best = (cand, score);
        }
    }
    best.0
}

/// Everything learned from the head of the file.
#[derive(Clone, Debug)]
pub struct Layout {
    pub dialect: Dialect,
    pub header: bool,
    pub labels: Vec<String>,
    pub ncols: usize,
    /// Byte offset in the file of the first data row.
    pub data_start: u64,
    pub empty: bool,
}

#[derive(Clone, Debug)]
pub struct CsvPlan {
    pub layout: Layout,
    pub resolved: Resolved,
    /// Initial dtype per source column (forced or inferred; non-kept columns are Text and unused).
    pub init: Vec<Dtype>,
    pub forced: Vec<bool>,
    pub nulls: NullSet,
    pub decimal: u8,
    pub tz: String,
    pub warnings: Vec<String>,
    pub avg_row_bytes: f64,
    pub file_len: u64,
    /// Head of the file (up to 8 MiB) with the byte range of the first data rows, for excerpts.
    pub head: Vec<u8>,
    pub head_data_start: usize,
    pub head_row_ends: Vec<usize>,
    pub head_eof: bool,
    pub quote_hint_cols: Vec<usize>,
    pub map_primary_time: Option<String>,
}

pub struct SniffOpts<'a> {
    pub tz_default: Option<&'a str>,
    pub projection: Option<&'a [String]>,
}

pub fn read_head(path: &Path, max: usize) -> Result<(Vec<u8>, bool, u64)> {
    let f = File::open(path).with_context(|| format!("cannot open '{}'", path.display()))?;
    let len = f.metadata()?.len();
    let mut buf = Vec::with_capacity((len as usize).min(max));
    f.take(max as u64).read_to_end(&mut buf)?;
    let eof = buf.len() as u64 >= len;
    Ok((buf, eof, len))
}

fn make_time_parser(c: &ColPlan, file_tz: &str, forced_time: bool) -> Result<TimeParser> {
    let tzname = c.time.tz.as_deref().unwrap_or(file_tz);
    let tz = TzCtx::new(Some(tzname)).with_context(|| format!("column '{}'", c.name))?;
    if !forced_time {
        return Ok(TimeParser::iso(tz));
    }
    if let Some(fmt) = &c.time.format {
        return TimeParser::with_format(fmt, tz).with_context(|| format!("column '{}': format \"{fmt}\"", c.name));
    }
    Ok(TimeParser::epoch(c.time.unit, tz))
}

pub fn build_plan(path: &Path, map: &Mapping, so: &SniffOpts) -> Result<CsvPlan> {
    check_dialect(map)?;
    let (head, head_eof, file_len) = read_head(path, HEAD_BYTES)?;
    let tz = map.file.tz.clone().or_else(|| so.tz_default.map(str::to_string)).unwrap_or_else(|| "UTC".into());
    TzCtx::new(Some(&tz)).context("time zone")?;
    let nulls = NullSet::new(&map.file.null_values);
    let decimal = map.file.decimal;
    let comment = map.file.comment.as_ref().map(|c| c.as_bytes().to_vec());

    let mut off = if head.starts_with(&[0xEF, 0xBB, 0xBF]) { 3 } else { 0 };
    for _ in 0..map.file.skip_rows {
        match memchr::memchr(b'\n', &head[off..]) {
            Some(i) => off += i + 1,
            None => {
                off = head.len();
                break;
            }
        }
    }
    let delim = map.file.delimiter.unwrap_or_else(|| detect_delimiter(&head[off..], map.file.quote, &comment));
    let dialect = Dialect { delim, quote: map.file.quote, comment };

    // Parse the sample rows.
    let mut rows: Vec<Vec<Span>> = Vec::new();
    let mut row_ends: Vec<usize> = Vec::new();
    let mut pos = off;
    let mut spans = Vec::new();
    let mut first_row_start = None;
    while pos < head.len() && rows.len() < SAMPLE_ROWS + 1 {
        if let Some(c) = &dialect.comment {
            if head[pos..].starts_with(c) {
                pos = memchr::memchr(b'\n', &head[pos..]).map(|i| pos + i + 1).unwrap_or(head.len());
                continue;
            }
        }
        let start = pos;
        let next = parse_row(&head, pos, &dialect, &mut spans);
        if !head_eof && (next >= head.len() && head.last() != Some(&b'\n')) {
            break; // incomplete trailing row of a truncated head
        }
        pos = next;
        if spans.len() == 1 && spans[0].start == spans[0].end && !spans[0].quoted {
            continue;
        }
        first_row_start.get_or_insert(start);
        rows.push(spans.clone());
        row_ends.push(next);
    }
    let mut warnings = Vec::new();

    if rows.is_empty() {
        warnings.push("file contains no data rows".to_string());
        let resolved = resolve(map, &[], true, so.projection)?;
        return Ok(CsvPlan {
            layout: Layout { dialect, header: false, labels: vec![], ncols: 0, data_start: off as u64, empty: true },
            resolved,
            init: vec![],
            forced: vec![],
            nulls,
            decimal,
            tz,
            warnings,
            avg_row_bytes: 64.0,
            file_len,
            head_data_start: off,
            head,
            head_row_ends: vec![],
            head_eof,
            quote_hint_cols: vec![],
            map_primary_time: map.primary_time.clone(),
        });
    }

    let q = dialect.quote.unwrap_or(0);
    let mut scratch = Vec::new();
    let mut utc = TzCtx::utc();

    // Header decision.
    let header = match map.file.header {
        HeaderMode::Yes => true,
        HeaderMode::No => false,
        HeaderMode::Auto => detect_header(&head, &rows, q, &nulls, decimal, &mut utc),
    };

    // Column count.
    let ncols = if header {
        rows[0].len()
    } else {
        let mut freq = std::collections::HashMap::new();
        for r in rows.iter().take(200) {
            *freq.entry(r.len()).or_insert(0usize) += 1;
        }
        *freq.iter().max_by_key(|(c, f)| (**f, **c)).map(|(c, _)| c).unwrap()
    };
    let labels: Vec<String> = if header {
        rows[0].iter().map(|s| lossy(field_text(&head, s, q, &mut scratch)).trim().to_string()).collect()
    } else {
        vec![String::new(); ncols]
    };
    let data_start_in_head = if header { row_ends[0] } else { first_row_start.unwrap_or(off) };
    let data_rows = if header { &rows[1..] } else { &rows[..] };
    let head_row_ends: Vec<usize> = if header { row_ends[1..].to_vec() } else { row_ends.clone() };

    let resolved = resolve(map, &labels, header, so.projection)?;
    warnings.extend(resolved.warnings.iter().cloned());

    // Infer types of kept, non-forced columns over the sample.
    let mut inf: Vec<ColInference> = vec![ColInference::new(); ncols];
    let wanted: Vec<bool> = resolved.cols.iter().map(|c| c.keep && c.forced.is_none()).collect();
    if wanted.iter().any(|w| *w) {
        for r in data_rows {
            for (i, sp) in r.iter().enumerate().take(ncols) {
                if !wanted[i] {
                    continue;
                }
                let f = field_text(&head, sp, q, &mut scratch);
                match classify(f, sp.quoted, &nulls, decimal, &mut utc) {
                    None => inf[i].nulls += 1,
                    Some(m) => {
                        inf[i].nonnull += 1;
                        inf[i].mask &= m;
                        if m == 0 && (sp.quoted || f.first() == Some(&b' ') || f.last() == Some(&b' ')) && parse_f64(trim_ascii(f), decimal).is_some() {
                            inf[i].lenient_numeric += 1;
                        }
                    }
                }
            }
            for i in r.len()..ncols {
                if wanted[i] {
                    inf[i].nulls += 1;
                }
            }
        }
    }
    let mut init = Vec::with_capacity(ncols);
    let mut forced = Vec::with_capacity(ncols);
    let mut quote_hint_cols = Vec::new();
    for (i, c) in resolved.cols.iter().enumerate() {
        match c.forced {
            Some(t) => {
                init.push(t);
                forced.push(true);
            }
            None => {
                let t = inf[i].dtype();
                if c.keep && t == Dtype::Text && inf[i].lenient_numeric > 0 && inf[i].lenient_numeric * 10 >= inf[i].nonnull * 9 {
                    quote_hint_cols.push(i);
                    warnings.push(format!(
                        "column '{}' holds numbers in quotes or with surrounding spaces, so it is read as text; set type = \"float\" for it in the .scrubmap to parse them as numbers",
                        c.name
                    ));
                }
                init.push(t);
                forced.push(false);
            }
        }
    }

    // Validate per-column time specs early (bad formats are mapping errors, not ingest surprises).
    for (i, c) in resolved.cols.iter().enumerate() {
        if c.keep && init[i] == Dtype::Time {
            make_time_parser(c, &tz, forced[i])?;
        }
    }

    let sample_bytes: usize = row_ends.last().copied().unwrap_or(0).saturating_sub(data_start_in_head);
    let avg_row_bytes = if data_rows.is_empty() { 64.0 } else { (sample_bytes as f64 / data_rows.len() as f64).max(1.0) };
    let data_start = if header { row_ends[0] as u64 } else { data_start_in_head as u64 };

    Ok(CsvPlan {
        layout: Layout { dialect, header, labels, ncols, data_start, empty: false },
        resolved,
        init,
        forced,
        nulls,
        decimal,
        tz,
        warnings,
        avg_row_bytes,
        file_len,
        head,
        head_data_start: data_start_in_head,
        head_row_ends,
        head_eof,
        quote_hint_cols,
        map_primary_time: map.primary_time.clone(),
    })
}

fn detect_header(buf: &[u8], rows: &[Vec<Span>], q: u8, nulls: &NullSet, dec: u8, utc: &mut TzCtx) -> bool {
    let mut scratch = Vec::new();
    let row0 = &rows[0];
    let data = &rows[1..];
    let n = row0.len();
    let mut inf = vec![ColInference::new(); n];
    for r in data.iter().take(2000) {
        for (i, sp) in r.iter().enumerate().take(n) {
            let f = field_text(buf, sp, q, &mut scratch);
            match classify(f, sp.quoted, nulls, dec, utc) {
                None => inf[i].nulls += 1,
                Some(m) => {
                    inf[i].nonnull += 1;
                    inf[i].mask &= m;
                }
            }
        }
    }
    let mut any_typed = false;
    for i in 0..n {
        let t = inf[i].dtype();
        if inf[i].nonnull == 0 || t == Dtype::Text {
            continue;
        }
        any_typed = true;
        let f = field_text(buf, &row0[i], q, &mut scratch);
        let compat = match t {
            Dtype::I64 => C_INT,
            Dtype::F64 => C_FLOAT,
            Dtype::Bool => C_BOOL,
            Dtype::Time => C_TIME,
            _ => 0,
        };
        let ok = classify(f, row0[i].quoted, nulls, dec, utc).map(|m| m & compat != 0).unwrap_or(false);
        if !ok {
            return true; // a column that is numeric below has text on top: that is a header
        }
    }
    if any_typed {
        return false;
    }
    // All text: a header if every cell is non-empty and distinct.
    let mut seen = std::collections::HashSet::new();
    for sp in row0 {
        let f = field_text(buf, sp, q, &mut scratch);
        if f.is_empty() || !seen.insert(f.to_ascii_lowercase()) {
            return false;
        }
    }
    true
}

impl CsvPlan {
    /// Schema from the sampled types (before any widening discovered during ingest).
    pub fn schema(&self, map: &Mapping) -> Schema {
        let mut columns = Vec::new();
        for c in self.resolved.cols.iter().filter(|c| c.keep) {
            columns.push(ColInfo { name: c.name.clone(), dtype: self.init[c.index], source: c.source.clone(), index: c.index });
        }
        let pairs: Vec<(String, Dtype)> = columns.iter().map(|c| (c.name.clone(), c.dtype)).collect();
        let (primary_time, pw) = crate::plan::choose_primary_time(map.primary_time.as_deref(), &pairs);
        let mut warnings = self.warnings.clone();
        warnings.extend(pw);
        Schema { rows: if self.head_eof { Some(self.head_row_ends.len() as u64) } else { None }, columns, primary_time, warnings }
    }
}

// ---- typed chunk parser -----------------------------------------------------------------------------------

/// How one kept column is parsed.
#[derive(Clone)]
pub struct ColSpec {
    pub src: usize,
    pub init: Dtype,
    pub forced: bool,
    pub time: Option<TimeParser>,
}

pub struct ParseParams<'a> {
    pub dialect: &'a Dialect,
    pub ncols: usize,
    /// field index -> kept-column index or -1
    pub field_map: &'a [i32],
    pub specs: &'a [ColSpec],
    pub nulls: &'a NullSet,
    pub decimal: u8,
    pub est_row_bytes: f64,
}

struct ColState {
    data: ColData,
    forced: bool,
    dec: u8,
    quote: u8,
    tp: Option<TimeParser>,
    nulls: u64,
    bad: Option<BadValue>,
    poisoned: bool,
    repaired: u64,
}

enum Slow {
    PromoteNull,
    PromoteVal(f64),
    PromoteBad,
    Poison,
    Bad,
}

impl ColState {
    fn note_bad(&mut self, raw: &[u8], row: usize) {
        match &mut self.bad {
            Some(b) => b.count += 1,
            None => {
                let mut s = lossy(raw);
                if s.len() > 40 {
                    s = s.chars().take(40).collect::<String>() + "...";
                }
                self.bad = Some(BadValue { count: 1, first_row: row, first_text: s });
            }
        }
    }

    fn promote_to_f64(&mut self) {
        let old = std::mem::replace(&mut self.data, ColData::F64(Vec::new()));
        self.data = ColData::F64(match old {
            ColData::I64(v) => v.into_iter().map(|x| x as f64).collect(),
            ColData::I32(v) => v.into_iter().map(|x| x as f64).collect(),
            other => unreachable!("promote_to_f64 on {:?}", other.dtype()),
        });
    }

    #[inline]
    fn push(&mut self, raw: &[u8], quoted: bool, esc: bool, nulls: &NullSet, row: usize) {
        if self.poisoned {
            return;
        }
        let forced = self.forced;
        let f = if forced { trim_ascii(raw) } else { raw };
        // Quoted numbers are text unless the user forced a numeric type.
        let strict_quoted = quoted && !forced;
        let slow = match &mut self.data {
            ColData::Text(t) => {
                if raw.is_empty() {
                    self.nulls += 1;
                }
                if esc {
                    let mut tmp = Vec::with_capacity(raw.len());
                    let mut i = 0;
                    while i < raw.len() {
                        tmp.push(raw[i]);
                        if raw[i] == self.quote && raw.get(i + 1) == Some(&self.quote) {
                            i += 1;
                        }
                        i += 1;
                    }
                    push_text(t, &tmp, &mut self.repaired);
                } else {
                    push_text(t, raw, &mut self.repaired);
                }
                return;
            }
            ColData::F64(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    v.push(f64::NAN);
                    self.nulls += 1;
                    return;
                }
                if !strict_quoted {
                    if let Some(x) = parse_f64(f, self.dec) {
                        v.push(x);
                        return;
                    }
                }
                if forced {
                    v.push(f64::NAN);
                    self.nulls += 1;
                    Slow::Bad
                } else {
                    Slow::Poison
                }
            }
            ColData::I64(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    Slow::PromoteNull
                } else if strict_quoted {
                    Slow::Poison
                } else if let Some(x) = parse_i64(f) {
                    v.push(x);
                    return;
                } else if forced {
                    Slow::PromoteBad
                } else if let Some(x) = parse_f64(f, self.dec) {
                    Slow::PromoteVal(x)
                } else {
                    Slow::Poison
                }
            }
            ColData::I32(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    Slow::PromoteNull
                } else if let Some(x) = parse_i64(f).and_then(|x| i32::try_from(x).ok()) {
                    v.push(x);
                    return;
                } else {
                    Slow::PromoteBad
                }
            }
            ColData::F32(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    v.push(f32::NAN);
                    self.nulls += 1;
                    return;
                }
                if let Some(x) = parse_f64(f, self.dec) {
                    v.push(x as f32);
                    return;
                }
                v.push(f32::NAN);
                self.nulls += 1;
                Slow::Bad
            }
            ColData::Bool(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    v.push(0);
                    self.nulls += 1;
                    return;
                }
                if let Some(b) = parse_bool(f, forced) {
                    v.push(b as u8);
                    return;
                }
                if forced {
                    v.push(0);
                    self.nulls += 1;
                    Slow::Bad
                } else {
                    Slow::Poison
                }
            }
            ColData::Time(v) => {
                if f.is_empty() || nulls.is_null(f) {
                    v.push(NAT);
                    self.nulls += 1;
                    return;
                }
                if let Some(x) = self.tp.as_mut().and_then(|p| p.parse(f)) {
                    v.push(x);
                    return;
                }
                if forced {
                    v.push(NAT);
                    self.nulls += 1;
                    Slow::Bad
                } else {
                    Slow::Poison
                }
            }
        };
        match slow {
            Slow::PromoteNull => {
                self.promote_to_f64();
                if let ColData::F64(v) = &mut self.data {
                    v.push(f64::NAN);
                }
                self.nulls += 1;
            }
            Slow::PromoteVal(x) => {
                self.promote_to_f64();
                if let ColData::F64(v) = &mut self.data {
                    v.push(x);
                }
            }
            Slow::PromoteBad => {
                self.promote_to_f64();
                if let ColData::F64(v) = &mut self.data {
                    v.push(f64::NAN);
                }
                self.nulls += 1;
                self.note_bad(raw, row);
            }
            Slow::Poison => self.poisoned = true,
            Slow::Bad => self.note_bad(raw, row),
        }
    }
}

#[inline]
fn push_text(t: &mut TextData, f: &[u8], repaired: &mut u64) {
    if std::str::from_utf8(f).is_ok() {
        t.push(f);
    } else {
        *repaired += 1;
        let s = String::from_utf8_lossy(f);
        t.push(s.as_bytes());
    }
}

pub struct ChunkResult {
    pub chunk: Chunk,
    /// Kept-column indices whose values do not fit their current type and must be read as text (restart needed).
    pub poisoned: Vec<usize>,
}

pub fn parse_chunk(buf: &[u8], p: &ParseParams) -> ChunkResult {
    let est_rows = ((buf.len() as f64 / p.est_row_bytes) * 1.15) as usize + 16;
    let q = p.dialect.quote.unwrap_or(0);
    let mut cols: Vec<ColState> = p
        .specs
        .iter()
        .map(|s| {
            let mut data = ColData::empty(s.init);
            match &mut data {
                ColData::I64(v) | ColData::Time(v) => v.reserve(est_rows),
                ColData::F64(v) => v.reserve(est_rows),
                ColData::Bool(v) => v.reserve(est_rows),
                ColData::I32(v) => v.reserve(est_rows),
                ColData::F32(v) => v.reserve(est_rows),
                ColData::Text(t) => {
                    t.off.reserve(est_rows);
                    t.bytes.reserve(buf.len() / p.specs.len().max(1) + 16);
                }
            }
            ColState { data, forced: s.forced, dec: p.decimal, quote: q, tp: s.time.clone(), nulls: 0, bad: None, poisoned: false, repaired: 0 }
        })
        .collect();

    let mut spans: Vec<Span> = Vec::with_capacity(p.ncols + 4);
    let mut pos = 0usize;
    let len = buf.len();
    let (mut short, mut long, mut rows) = (0u64, 0u64, 0usize);
    while pos < len {
        if let Some(c) = &p.dialect.comment {
            if buf[pos..].starts_with(c) {
                pos = memchr::memchr(b'\n', &buf[pos..]).map(|i| pos + i + 1).unwrap_or(len);
                continue;
            }
        }
        pos = parse_row(buf, pos, p.dialect, &mut spans);
        let n = spans.len();
        if n == 1 && spans[0].start == spans[0].end && !spans[0].quoted {
            continue;
        }
        if n < p.ncols {
            short += 1;
        } else if n > p.ncols {
            long += 1;
        }
        for (i, sp) in spans.iter().enumerate() {
            if i >= p.ncols {
                break;
            }
            let k = p.field_map[i];
            if k >= 0 {
                cols[k as usize].push(&buf[sp.start..sp.end], sp.quoted, sp.esc, p.nulls, rows);
            }
        }
        for i in n..p.ncols {
            let k = p.field_map[i];
            if k >= 0 {
                cols[k as usize].push(&[], false, false, p.nulls, rows);
            }
        }
        rows += 1;
    }

    let poisoned: Vec<usize> = cols.iter().enumerate().filter(|(_, c)| c.poisoned).map(|(i, _)| i).collect();
    let mut repaired = 0;
    let mut nulls = Vec::with_capacity(cols.len());
    let mut bad = Vec::with_capacity(cols.len());
    let mut data = Vec::with_capacity(cols.len());
    for c in cols {
        repaired += c.repaired;
        nulls.push(c.nulls);
        bad.push(c.bad);
        data.push(c.data);
    }
    ChunkResult { chunk: Chunk { rows, cols: data, nulls, bad, short_rows: short, long_rows: long, repaired_utf8: repaired, notes: Vec::new() }, poisoned }
}

/// Builds the parse description for every kept column of a plan.
pub fn parse_setup(plan: &CsvPlan, force_text: &[usize]) -> Result<(Vec<ColSpec>, Vec<i32>, Vec<usize>)> {
    let mut specs = Vec::new();
    let mut field_map = vec![-1i32; plan.layout.ncols];
    let mut kept_src = Vec::new();
    for c in plan.resolved.cols.iter().filter(|c| c.keep) {
        let forced = plan.forced[c.index];
        let init = if force_text.contains(&c.index) { Dtype::Text } else { plan.init[c.index] };
        let time = if init == Dtype::Time { Some(make_time_parser(c, &plan.tz, forced)?) } else { None };
        field_map[c.index] = specs.len() as i32;
        kept_src.push(c.index);
        specs.push(ColSpec { src: c.index, init, forced: forced && init != Dtype::Text, time });
    }
    Ok((specs, field_map, kept_src))
}

pub fn check_dialect(map: &Mapping) -> Result<()> {
    if let Some(d) = map.file.delimiter {
        if d == b'\n' || d == b'\r' {
            bail!("file.delimiter cannot be a line break");
        }
        if Some(d) == map.file.quote {
            bail!("file.delimiter and file.quote must differ");
        }
    }
    Ok(())
}
