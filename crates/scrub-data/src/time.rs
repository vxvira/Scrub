//! Timestamp parsing and formatting. All results are i64 nanoseconds since the Unix epoch, UTC.
//!
//! Naive timestamps (no offset in the text) are interpreted as wall-clock time in a zone:
//! * ambiguous local times (clocks set back, the hour occurs twice) resolve to the earlier instant (first occurrence);
//! * nonexistent local times (clocks set forward, a gap) resolve by shifting forward by the length of the gap,
//!   i.e. the pre-transition offset is applied, so 02:30 on a spring-forward day becomes 03:30 local.

use anyhow::{Result, anyhow, bail};
use chrono::{LocalResult, Offset, TimeZone};
use chrono_tz::Tz;

pub const NS: i64 = 1_000_000_000;
const DAY_S: i64 = 86_400;

/// Sentinel stored for a missing time value ("not a time"). `i64::MIN` is outside every valid timestamp.
pub const NAT: i64 = i64::MIN;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum TimeUnit {
    S,
    Ms,
    Us,
    Ns,
}

impl TimeUnit {
    pub fn parse(s: &str) -> Option<TimeUnit> {
        Some(match s.trim().to_ascii_lowercase().as_str() {
            "s" | "sec" | "second" | "seconds" => TimeUnit::S,
            "ms" | "milli" | "millis" | "millisecond" | "milliseconds" => TimeUnit::Ms,
            "us" | "micro" | "micros" | "microsecond" | "microseconds" => TimeUnit::Us,
            "ns" | "nano" | "nanos" | "nanosecond" | "nanoseconds" => TimeUnit::Ns,
            _ => return None,
        })
    }
    pub fn as_str(self) -> &'static str {
        match self {
            TimeUnit::S => "s",
            TimeUnit::Ms => "ms",
            TimeUnit::Us => "us",
            TimeUnit::Ns => "ns",
        }
    }
    pub fn ns(self) -> i64 {
        match self {
            TimeUnit::S => NS,
            TimeUnit::Ms => 1_000_000,
            TimeUnit::Us => 1_000,
            TimeUnit::Ns => 1,
        }
    }
}

// ---- civil calendar (Howard Hinnant's algorithms) ---------------------------------------------------------

pub fn days_from_civil(y: i64, m: u32, d: u32) -> i64 {
    let y = if m <= 2 { y - 1 } else { y };
    let era = y.div_euclid(400);
    let yoe = y - era * 400;
    let mp = (m as i64 + 9) % 12;
    let doy = (153 * mp + 2) / 5 + d as i64 - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    era * 146_097 + doe - 719_468
}

pub fn civil_from_days(z: i64) -> (i64, u32, u32) {
    let z = z + 719_468;
    let era = z.div_euclid(146_097);
    let doe = z - era * 146_097;
    let yoe = (doe - doe / 1460 + doe / 36_524 - doe / 146_096) / 365;
    let y = yoe + era * 400;
    let doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    let mp = (5 * doy + 2) / 153;
    let d = (doy - (153 * mp + 2) / 5 + 1) as u32;
    let m = if mp < 10 { mp + 3 } else { mp - 9 } as u32;
    (if m <= 2 { y + 1 } else { y }, m, d)
}

pub fn is_leap(y: i64) -> bool {
    (y % 4 == 0 && y % 100 != 0) || y % 400 == 0
}

pub fn days_in_month(y: i64, m: u32) -> u32 {
    match m {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        2 => {
            if is_leap(y) {
                29
            } else {
                28
            }
        }
        _ => 0,
    }
}

// ---- time zones -------------------------------------------------------------------------------------------

/// Zone used to place naive timestamps on the UTC axis. Caches the UTC offset per local day so the common path
/// is one division and one subtraction.
#[derive(Clone, Debug)]
pub struct TzCtx {
    kind: TzKind,
    name: String,
    cache_day: i64,
    cache_off_s: i64,
}

#[derive(Clone, Debug)]
enum TzKind {
    Utc,
    Fixed(i64),
    Zone(Tz),
}

impl TzCtx {
    pub fn utc() -> TzCtx {
        TzCtx { kind: TzKind::Utc, name: "UTC".into(), cache_day: i64::MIN, cache_off_s: 0 }
    }

    /// `None`, `""`, `"UTC"`, `"Z"`, `"GMT"` mean UTC. Also accepts `+HH:MM` / `-HHMM` fixed offsets and IANA names.
    pub fn new(name: Option<&str>) -> Result<TzCtx> {
        let Some(raw) = name else { return Ok(TzCtx::utc()) };
        let n = raw.trim();
        if n.is_empty() || n.eq_ignore_ascii_case("utc") || n.eq_ignore_ascii_case("z") || n.eq_ignore_ascii_case("gmt") {
            return Ok(TzCtx::utc());
        }
        if n.starts_with('+') || n.starts_with('-') {
            let off = parse_offset(n.as_bytes()).ok_or_else(|| anyhow!("invalid UTC offset '{n}' (expected +HH:MM)"))?;
            return Ok(TzCtx { kind: TzKind::Fixed(off), name: n.to_string(), cache_day: i64::MIN, cache_off_s: 0 });
        }
        let tz: Tz = n
            .parse()
            .map_err(|_| anyhow!("unknown time zone '{n}' (use an IANA name such as America/New_York, or UTC)"))?;
        Ok(TzCtx { kind: TzKind::Zone(tz), name: n.to_string(), cache_day: i64::MIN, cache_off_s: 0 })
    }

    pub fn name(&self) -> &str {
        &self.name
    }

    pub fn is_utc(&self) -> bool {
        matches!(self.kind, TzKind::Utc)
    }

    /// Converts a wall-clock time (expressed as ns "as if UTC") to the real UTC instant.
    #[inline]
    pub fn to_utc(&mut self, local_ns: i64) -> Option<i64> {
        match &self.kind {
            TzKind::Utc => Some(local_ns),
            TzKind::Fixed(off) => local_ns.checked_sub(off * NS),
            TzKind::Zone(tz) => {
                let tz = *tz;
                let secs = local_ns.div_euclid(NS);
                let day = secs.div_euclid(DAY_S);
                if day == self.cache_day {
                    return local_ns.checked_sub(self.cache_off_s * NS);
                }
                // Cache the offset when the whole local day has a single, unambiguous offset.
                let first = unambiguous_offset(tz, day * DAY_S);
                let last = unambiguous_offset(tz, day * DAY_S + DAY_S - 1);
                if let (Some(a), Some(b)) = (first, last) {
                    if a == b {
                        self.cache_day = day;
                        self.cache_off_s = a;
                        return local_ns.checked_sub(a * NS);
                    }
                }
                let utc_secs = resolve_local(tz, secs)?;
                let sub = local_ns.rem_euclid(NS);
                utc_secs.checked_mul(NS)?.checked_add(sub)
            }
        }
    }
}

fn naive(secs: i64) -> Option<chrono::NaiveDateTime> {
    chrono::DateTime::from_timestamp(secs, 0).map(|d| d.naive_utc())
}

fn unambiguous_offset(tz: Tz, local_secs: i64) -> Option<i64> {
    match tz.from_local_datetime(&naive(local_secs)?) {
        LocalResult::Single(dt) => Some(dt.offset().fix().local_minus_utc() as i64),
        _ => None,
    }
}

fn resolve_local(tz: Tz, local_secs: i64) -> Option<i64> {
    let ndt = naive(local_secs)?;
    match tz.from_local_datetime(&ndt) {
        LocalResult::Single(dt) => Some(dt.timestamp()),
        LocalResult::Ambiguous(a, b) => Some(a.timestamp().min(b.timestamp())),
        LocalResult::None => {
            // Inside a gap: apply the offset that was in force before the transition.
            let before = naive(local_secs - DAY_S)?;
            let off = match tz.from_local_datetime(&before) {
                LocalResult::Single(d) => d.offset().fix().local_minus_utc(),
                LocalResult::Ambiguous(a, b) => a.offset().fix().local_minus_utc().max(b.offset().fix().local_minus_utc()),
                LocalResult::None => 0,
            };
            Some(local_secs - off as i64)
        }
    }
}

/// `+HH`, `+HHMM`, `+HH:MM`, `-...`, `Z`; returns seconds east of UTC.
fn parse_offset(s: &[u8]) -> Option<i64> {
    match s {
        [b'Z' | b'z'] => Some(0),
        [sign @ (b'+' | b'-'), rest @ ..] => {
            let digits: Vec<u8> = rest.iter().copied().filter(|b| *b != b':').collect();
            if rest.contains(&b':') && rest.len() != 5 {
                return None;
            }
            if !digits.iter().all(u8::is_ascii_digit) {
                return None;
            }
            let (h, m) = match digits.len() {
                2 => (num(&digits[0..2]), 0),
                4 => (num(&digits[0..2]), num(&digits[2..4])),
                _ => return None,
            };
            if h > 23 || m > 59 {
                return None;
            }
            let v = h * 3600 + m * 60;
            Some(if *sign == b'-' { -v } else { v })
        }
        _ => None,
    }
}

#[inline]
fn num(d: &[u8]) -> i64 {
    d.iter().fold(0i64, |a, b| a * 10 + (b - b'0') as i64)
}

// ---- ISO-8601 ---------------------------------------------------------------------------------------------

#[inline]
fn dig(b: u8) -> Option<u32> {
    let d = b.wrapping_sub(b'0');
    if d < 10 { Some(d as u32) } else { None }
}

#[inline]
fn two(s: &[u8], i: usize) -> Option<u32> {
    Some(dig(*s.get(i)?)? * 10 + dig(*s.get(i + 1)?)?)
}

fn local_ns_from(y: i64, mo: u32, d: u32, h: u32, mi: u32, sec: u32, nanos: u32) -> Option<i64> {
    if mo < 1 || mo > 12 || d < 1 || d > days_in_month(y, mo) || h > 23 || mi > 59 || sec > 59 {
        return None;
    }
    let days = days_from_civil(y, mo, d);
    let secs = days.checked_mul(DAY_S)?.checked_add((h * 3600 + mi * 60 + sec) as i64)?;
    secs.checked_mul(NS)?.checked_add(nanos as i64)
}

/// ISO-8601 / RFC-3339 style: `YYYY-MM-DD`, `YYYY-MM-DD[T ]HH:MM[:SS[.f{1,9+}]]` with optional `Z`, `UTC`, `+HH[:MM]`.
pub fn parse_iso(s: &[u8], tz: &mut TzCtx) -> Option<i64> {
    if s.len() < 10 || s[4] != b'-' || s[7] != b'-' {
        return None;
    }
    let y = (dig(s[0])? * 1000 + dig(s[1])? * 100 + dig(s[2])? * 10 + dig(s[3])?) as i64;
    let mo = two(s, 5)?;
    let d = two(s, 8)?;
    if s.len() == 10 {
        let local = local_ns_from(y, mo, d, 0, 0, 0, 0)?;
        return tz.to_utc(local);
    }
    if !matches!(s[10], b'T' | b't' | b' ') || s.len() < 16 || s[13] != b':' {
        return None;
    }
    let h = two(s, 11)?;
    let mi = two(s, 14)?;
    let mut i = 16;
    let mut sec = 0;
    let mut nanos = 0u32;
    if i < s.len() && s[i] == b':' {
        sec = two(s, i + 1)?;
        i += 3;
        if i < s.len() && (s[i] == b'.' || s[i] == b',') {
            i += 1;
            let st = i;
            let mut scale = 100_000_000u32;
            while i < s.len() {
                let Some(dv) = dig(s[i]) else { break };
                nanos += dv * scale;
                scale /= 10;
                i += 1;
                if scale == 0 {
                    // Digits beyond nanoseconds are ignored.
                    while i < s.len() && s[i].is_ascii_digit() {
                        i += 1;
                    }
                    break;
                }
            }
            if i == st {
                return None;
            }
        }
    }
    let local = local_ns_from(y, mo, d, h, mi, sec, nanos)?;
    // Optional zone designator.
    let mut rest = &s[i..];
    while let [b' ', tail @ ..] = rest {
        rest = tail;
    }
    if rest.is_empty() {
        return tz.to_utc(local);
    }
    if rest.eq_ignore_ascii_case(b"utc") || rest.eq_ignore_ascii_case(b"gmt") {
        return Some(local);
    }
    let off = parse_offset(rest)?;
    local.checked_sub(off * NS)
}

// ---- epoch numbers ----------------------------------------------------------------------------------------

/// Unit guessed from the magnitude of an epoch number.
pub fn auto_unit(v: i64) -> TimeUnit {
    let a = v.unsigned_abs();
    if a < 100_000_000_000 {
        TimeUnit::S
    } else if a < 100_000_000_000_000 {
        TimeUnit::Ms
    } else if a < 100_000_000_000_000_000 {
        TimeUnit::Us
    } else {
        TimeUnit::Ns
    }
}

/// Epoch value (optionally with a fractional part) in `unit`; with `unit == None` the unit is chosen by magnitude
/// (< 1e11 seconds, < 1e14 milliseconds, < 1e17 microseconds, else nanoseconds).
pub fn parse_epoch(s: &[u8], unit: Option<TimeUnit>) -> Option<i64> {
    let (neg, body) = match s.first()? {
        b'-' => (true, &s[1..]),
        b'+' => (false, &s[1..]),
        _ => (false, s),
    };
    let (int_part, frac_part) = match memchr::memchr(b'.', body) {
        Some(p) => (&body[..p], &body[p + 1..]),
        None => (body, &body[0..0]),
    };
    if int_part.is_empty() && frac_part.is_empty() {
        return None;
    }
    if !int_part.iter().all(u8::is_ascii_digit) || !frac_part.iter().all(u8::is_ascii_digit) {
        return None;
    }
    if int_part.len() > 19 {
        return None;
    }
    let mut iv: i64 = 0;
    for &b in int_part {
        iv = iv.checked_mul(10)?.checked_add((b - b'0') as i64)?;
    }
    let unit = unit.unwrap_or_else(|| auto_unit(iv));
    let per = unit.ns();
    let mut total = iv.checked_mul(per)?;
    if !frac_part.is_empty() && per > 1 {
        // fractional units: digits scaled to the unit's nanosecond width
        let mut scale = per / 10;
        let mut add = 0i64;
        for &b in frac_part {
            if scale == 0 {
                break;
            }
            add += (b - b'0') as i64 * scale;
            scale /= 10;
        }
        total = total.checked_add(add)?;
    }
    Some(if neg { -total } else { total })
}

// ---- strptime-style formats -------------------------------------------------------------------------------

#[derive(Clone, Debug, PartialEq)]
enum Item {
    Lit(u8),
    Space,
    Year4,
    Year2,
    Month,
    Day,
    H24,
    H12,
    Min,
    Sec,
    Frac,
    Offset,
    MonthName,
    Ampm,
    Doy,
    SkipAlpha,
    EpochS,
    EpochMs,
}

fn compile_format(fmt: &str) -> Result<Vec<Item>> {
    let b = fmt.as_bytes();
    let mut out = Vec::new();
    let mut i = 0;
    while i < b.len() {
        let c = b[i];
        if c == b'%' {
            i += 1;
            let Some(&d) = b.get(i) else { bail!("format ends with a lone '%'") };
            match d {
                b'Y' => out.push(Item::Year4),
                b'y' => out.push(Item::Year2),
                b'm' => out.push(Item::Month),
                b'd' | b'e' => out.push(Item::Day),
                b'H' => out.push(Item::H24),
                b'I' => out.push(Item::H12),
                b'M' => out.push(Item::Min),
                b'S' => out.push(Item::Sec),
                b'f' => out.push(Item::Frac),
                b'z' => out.push(Item::Offset),
                b'b' | b'B' | b'h' => out.push(Item::MonthName),
                b'p' => out.push(Item::Ampm),
                b'j' => out.push(Item::Doy),
                b'a' | b'A' | b'Z' => out.push(Item::SkipAlpha),
                b's' => out.push(Item::EpochS),
                b'Q' => out.push(Item::EpochMs),
                b'T' => out.extend([Item::H24, Item::Lit(b':'), Item::Min, Item::Lit(b':'), Item::Sec]),
                b'R' => out.extend([Item::H24, Item::Lit(b':'), Item::Min]),
                b'F' => out.extend([Item::Year4, Item::Lit(b'-'), Item::Month, Item::Lit(b'-'), Item::Day]),
                b'D' => out.extend([Item::Month, Item::Lit(b'/'), Item::Day, Item::Lit(b'/'), Item::Year2]),
                b'%' => out.push(Item::Lit(b'%')),
                other => bail!(
                    "unsupported format directive '%{}' (supported: %Y %y %m %d %e %H %I %M %S %f %z %Z %b %B %p %j %a %A %s %Q %T %R %F %D)",
                    other as char
                ),
            }
            i += 1;
        } else if c.is_ascii_whitespace() {
            out.push(Item::Space);
            i += 1;
        } else {
            out.push(Item::Lit(c));
            i += 1;
        }
    }
    if out.is_empty() {
        bail!("empty time format");
    }
    Ok(out)
}

const MONTHS: [&str; 12] =
    ["january", "february", "march", "april", "may", "june", "july", "august", "september", "october", "november", "december"];

fn read_digits(s: &[u8], i: &mut usize, min: usize, max: usize) -> Option<i64> {
    let st = *i;
    let mut v = 0i64;
    while *i < s.len() && *i - st < max && s[*i].is_ascii_digit() {
        v = v * 10 + (s[*i] - b'0') as i64;
        *i += 1;
    }
    if *i - st < min { None } else { Some(v) }
}

fn parse_with(items: &[Item], s: &[u8], tz: &mut TzCtx) -> Option<i64> {
    let mut i = 0usize;
    let (mut y, mut mo, mut d) = (1970i64, 1u32, 1u32);
    let (mut h, mut mi, mut sec, mut nanos) = (0i64, 0i64, 0i64, 0u32);
    let mut pm: Option<bool> = None;
    let mut off: Option<i64> = None;
    let mut doy: Option<i64> = None;
    for it in items {
        match it {
            Item::Lit(c) => {
                if s.get(i) != Some(c) {
                    return None;
                }
                i += 1;
            }
            Item::Space => {
                while i < s.len() && s[i].is_ascii_whitespace() {
                    i += 1;
                }
            }
            Item::Year4 => y = read_digits(s, &mut i, 1, 4)?,
            Item::Year2 => {
                let v = read_digits(s, &mut i, 2, 2)?;
                y = if v < 69 { 2000 + v } else { 1900 + v };
            }
            Item::Month => mo = read_digits(s, &mut i, 1, 2)? as u32,
            Item::Day => {
                if s.get(i) == Some(&b' ') {
                    i += 1; // %e pads with a space
                }
                d = read_digits(s, &mut i, 1, 2)? as u32;
            }
            Item::H24 => h = read_digits(s, &mut i, 1, 2)?,
            Item::H12 => {
                h = read_digits(s, &mut i, 1, 2)?;
                if !(1..=12).contains(&h) {
                    return None;
                }
            }
            Item::Min => mi = read_digits(s, &mut i, 1, 2)?,
            Item::Sec => sec = read_digits(s, &mut i, 1, 2)?,
            Item::Frac => {
                let st = i;
                let mut scale = 100_000_000u32;
                let mut n = 0u32;
                while i < s.len() && s[i].is_ascii_digit() {
                    if scale > 0 {
                        n += (s[i] - b'0') as u32 * scale;
                        scale /= 10;
                    }
                    i += 1;
                }
                if i == st {
                    return None;
                }
                nanos = n;
            }
            Item::Offset => {
                let st = i;
                if matches!(s.get(i), Some(b'Z' | b'z')) {
                    i += 1;
                } else {
                    if !matches!(s.get(i), Some(b'+' | b'-')) {
                        return None;
                    }
                    i += 1;
                    while i < s.len() && (s[i].is_ascii_digit() || s[i] == b':') {
                        i += 1;
                    }
                }
                off = Some(parse_offset(&s[st..i])?);
            }
            Item::MonthName => {
                let rest = &s[i..];
                let mut found = None;
                for (k, name) in MONTHS.iter().enumerate() {
                    let nb = name.as_bytes();
                    if rest.len() >= nb.len() && rest[..nb.len()].eq_ignore_ascii_case(nb) {
                        found = Some((k as u32 + 1, nb.len()));
                        break;
                    }
                }
                if found.is_none() {
                    for (k, name) in MONTHS.iter().enumerate() {
                        let nb = &name.as_bytes()[..3];
                        if rest.len() >= 3 && rest[..3].eq_ignore_ascii_case(nb) {
                            found = Some((k as u32 + 1, 3));
                            break;
                        }
                    }
                }
                let (m, n) = found?;
                mo = m;
                i += n;
            }
            Item::Ampm => {
                let r = s.get(i..i + 2)?;
                if r.eq_ignore_ascii_case(b"am") {
                    pm = Some(false);
                } else if r.eq_ignore_ascii_case(b"pm") {
                    pm = Some(true);
                } else {
                    return None;
                }
                i += 2;
            }
            Item::Doy => doy = Some(read_digits(s, &mut i, 1, 3)?),
            Item::SkipAlpha => {
                let st = i;
                while i < s.len() && s[i].is_ascii_alphabetic() {
                    i += 1;
                }
                if i == st {
                    return None;
                }
            }
            Item::EpochS | Item::EpochMs => {
                let st = i;
                if matches!(s.get(i), Some(b'-' | b'+')) {
                    i += 1;
                }
                while i < s.len() && (s[i].is_ascii_digit() || s[i] == b'.') {
                    i += 1;
                }
                let unit = if *it == Item::EpochS { TimeUnit::S } else { TimeUnit::Ms };
                // Epoch directives stand alone: the rest of the format must match, the result is absolute.
                let v = parse_epoch(&s[st..i], Some(unit))?;
                if items.len() == 1 {
                    return if i == s.len() { Some(v) } else { None };
                }
                return None;
            }
        }
    }
    if i != s.len() {
        return None;
    }
    if let Some(p) = pm {
        if p && h < 12 {
            h += 12;
        } else if !p && h == 12 {
            h = 0;
        }
    }
    let local = if let Some(dy) = doy {
        let max = if is_leap(y) { 366 } else { 365 };
        if dy < 1 || dy > max || h > 23 || mi > 59 || sec > 59 {
            return None;
        }
        let secs = (days_from_civil(y, 1, 1) + dy - 1).checked_mul(DAY_S)?.checked_add(h * 3600 + mi * 60 + sec)?;
        secs.checked_mul(NS)?.checked_add(nanos as i64)?
    } else {
        local_ns_from(y, mo, d, h as u32, mi as u32, sec as u32, nanos)?
    };
    match off {
        Some(o) => local.checked_sub(o * NS),
        None => tz.to_utc(local),
    }
}

// ---- the parser handed to the ingest loops ----------------------------------------------------------------

#[derive(Clone, Debug)]
enum TimeKind {
    /// ISO-8601 text.
    Iso,
    /// strptime-style format.
    Format(Vec<Item>),
    /// Epoch numbers in a fixed unit, or by magnitude when `None`; text that is not numeric falls back to ISO.
    Epoch(Option<TimeUnit>),
}

#[derive(Clone, Debug)]
pub struct TimeParser {
    kind: TimeKind,
    tz: TzCtx,
}

impl TimeParser {
    pub fn iso(tz: TzCtx) -> TimeParser {
        TimeParser { kind: TimeKind::Iso, tz }
    }
    pub fn epoch(unit: Option<TimeUnit>, tz: TzCtx) -> TimeParser {
        TimeParser { kind: TimeKind::Epoch(unit), tz }
    }
    pub fn with_format(fmt: &str, tz: TzCtx) -> Result<TimeParser> {
        Ok(TimeParser { kind: TimeKind::Format(compile_format(fmt)?), tz })
    }

    #[inline]
    pub fn parse(&mut self, s: &[u8]) -> Option<i64> {
        match &self.kind {
            TimeKind::Iso => parse_iso(s, &mut self.tz),
            TimeKind::Format(items) => parse_with(items, s, &mut self.tz),
            TimeKind::Epoch(unit) => {
                let unit = *unit;
                if s.iter().all(|b| b.is_ascii_digit() || *b == b'.' || *b == b'-' || *b == b'+') {
                    if let Some(v) = parse_epoch(s, unit) {
                        return Some(v);
                    }
                }
                parse_iso(s, &mut self.tz)
            }
        }
    }
}

// ---- formatting -------------------------------------------------------------------------------------------

/// `2024-03-15T09:30:00.123Z`; the fraction has 3, 6 or 9 digits, or is omitted when zero.
pub fn format_iso(ns: i64) -> String {
    let secs = ns.div_euclid(NS);
    let sub = ns.rem_euclid(NS);
    let days = secs.div_euclid(DAY_S);
    let tod = secs.rem_euclid(DAY_S);
    let (y, m, d) = civil_from_days(days);
    let (h, mi, s) = (tod / 3600, (tod % 3600) / 60, tod % 60);
    let mut out = format!("{y:04}-{m:02}-{d:02}T{h:02}:{mi:02}:{s:02}");
    if sub != 0 {
        if sub % 1_000_000 == 0 {
            out.push_str(&format!(".{:03}", sub / 1_000_000));
        } else if sub % 1_000 == 0 {
            out.push_str(&format!(".{:06}", sub / 1_000));
        } else {
            out.push_str(&format!(".{sub:09}"));
        }
    }
    out.push('Z');
    out
}

#[cfg(test)]
mod tests {
    use super::*;

    fn utc(s: &str) -> Option<i64> {
        parse_iso(s.as_bytes(), &mut TzCtx::utc())
    }

    #[test]
    fn civil_round_trip() {
        for d in [-1_000_000i64, -1, 0, 1, 19_000, 2_000_000] {
            let (y, m, dd) = civil_from_days(d);
            assert_eq!(days_from_civil(y, m, dd), d);
        }
        assert_eq!(days_from_civil(1970, 1, 1), 0);
        assert_eq!(days_from_civil(2000, 3, 1), 11_017);
    }

    #[test]
    fn iso_variants() {
        assert_eq!(utc("1970-01-01"), Some(0));
        assert_eq!(utc("1970-01-02"), Some(86_400 * NS));
        assert_eq!(utc("2024-03-15 09:30:00"), Some(1_710_495_000 * NS));
        assert_eq!(utc("2024-03-15T09:30:00Z"), Some(1_710_495_000 * NS));
        assert_eq!(utc("2024-03-15T09:30"), Some(1_710_495_000 * NS));
        assert_eq!(utc("2024-03-15T09:30:00.123456789Z"), Some(1_710_495_000 * NS + 123_456_789));
        assert_eq!(utc("2024-03-15T09:30:00.5"), Some(1_710_495_000 * NS + 500_000_000));
        assert_eq!(utc("2024-03-15T09:30:00.123456789123Z"), Some(1_710_495_000 * NS + 123_456_789));
        assert_eq!(utc("2024-03-15T09:30:00+02:00"), Some((1_710_495_000 - 7200) * NS));
        assert_eq!(utc("2024-03-15T09:30:00-0500"), Some((1_710_495_000 + 18_000) * NS));
        assert_eq!(utc("2024-03-15 09:30:00 +05"), Some((1_710_495_000 - 18_000) * NS));
        assert_eq!(utc("2024-03-15 09:30:00 UTC"), Some(1_710_495_000 * NS));
        assert_eq!(utc("2024-02-30"), None);
        assert_eq!(utc("2024-13-01"), None);
        assert_eq!(utc("2024-03-15T25:00:00"), None);
        assert_eq!(utc("2024-03-15T09:30:00."), None);
        assert_eq!(utc("2024-03-15x"), None);
        assert_eq!(utc("hello"), None);
        assert_eq!(utc("2023-02-29"), None);
        assert!(utc("2024-02-29").is_some());
    }

    #[test]
    fn zone_rules() {
        let mut ny = TzCtx::new(Some("America/New_York")).unwrap();
        let mut utc_ctx = TzCtx::utc();
        // Winter: EST (-5)
        assert_eq!(parse_iso(b"2024-01-15 09:30:00", &mut ny), parse_iso(b"2024-01-15 09:30:00-05:00", &mut utc_ctx));
        // Summer: EDT (-4)
        assert_eq!(parse_iso(b"2024-07-15 09:30:00", &mut ny), parse_iso(b"2024-07-15 09:30:00-04:00", &mut utc_ctx));
        // Spring forward 2024-03-10: 02:30 does not exist -> shifted forward to 03:30 EDT.
        assert_eq!(parse_iso(b"2024-03-10 02:30:00", &mut ny), parse_iso(b"2024-03-10 03:30:00-04:00", &mut utc_ctx));
        // Fall back 2024-11-03: 01:30 occurs twice -> first occurrence (EDT).
        assert_eq!(parse_iso(b"2024-11-03 01:30:00", &mut ny), parse_iso(b"2024-11-03 01:30:00-04:00", &mut utc_ctx));
        // Explicit offset wins over the zone.
        assert_eq!(parse_iso(b"2024-07-15T09:30:00Z", &mut ny), Some(1_721_035_800 * NS));
        // Day cache must not leak across a transition day.
        assert_eq!(parse_iso(b"2024-03-09 12:00:00", &mut ny), parse_iso(b"2024-03-09 12:00:00-05:00", &mut utc_ctx));
        assert_eq!(parse_iso(b"2024-03-10 12:00:00", &mut ny), parse_iso(b"2024-03-10 12:00:00-04:00", &mut utc_ctx));
        assert_eq!(parse_iso(b"2024-03-10 01:59:59", &mut ny), parse_iso(b"2024-03-10 01:59:59-05:00", &mut utc_ctx));
        assert!(TzCtx::new(Some("Not/AZone")).is_err());
        let mut fixed = TzCtx::new(Some("+05:30")).unwrap();
        assert_eq!(parse_iso(b"2024-01-01 00:00:00", &mut fixed), parse_iso(b"2024-01-01 00:00:00+05:30", &mut utc_ctx));
    }

    #[test]
    fn epoch_parsing() {
        assert_eq!(parse_epoch(b"1710495000", Some(TimeUnit::S)), Some(1_710_495_000 * NS));
        assert_eq!(parse_epoch(b"1710495000123", Some(TimeUnit::Ms)), Some(1_710_495_000_123_000_000));
        assert_eq!(parse_epoch(b"1710495000123456", Some(TimeUnit::Us)), Some(1_710_495_000_123_456_000));
        assert_eq!(parse_epoch(b"1710495000123456789", Some(TimeUnit::Ns)), Some(1_710_495_000_123_456_789));
        assert_eq!(parse_epoch(b"1710495000.25", Some(TimeUnit::S)), Some(1_710_495_000_250_000_000));
        assert_eq!(parse_epoch(b"1710495000", None), Some(1_710_495_000 * NS));
        assert_eq!(parse_epoch(b"1710495000123", None), Some(1_710_495_000_123_000_000));
        assert_eq!(parse_epoch(b"1710495000123456", None), Some(1_710_495_000_123_456_000));
        assert_eq!(parse_epoch(b"1710495000123456789", None), Some(1_710_495_000_123_456_789));
        assert_eq!(parse_epoch(b"abc", None), None);
        assert_eq!(parse_epoch(b"", None), None);
    }

    #[test]
    fn strptime_formats() {
        let mut tz = TzCtx::utc();
        let mut p = TimeParser::with_format("%m/%d/%Y %H:%M", tz.clone()).unwrap();
        assert_eq!(p.parse(b"03/15/2024 09:30"), Some(1_710_495_000 * NS));
        assert_eq!(p.parse(b"3/5/2024 9:30"), parse_iso(b"2024-03-05 09:30:00", &mut tz));
        assert_eq!(p.parse(b"13/15/2024 09:30"), None);
        let mut p = TimeParser::with_format("%d %b %Y %I:%M:%S %p", tz.clone()).unwrap();
        assert_eq!(p.parse(b"15 Mar 2024 09:30:00 AM"), Some(1_710_495_000 * NS));
        assert_eq!(p.parse(b"15 March 2024 09:30:00 pm"), Some((1_710_495_000 + 12 * 3600) * NS));
        assert_eq!(p.parse(b"15 Mar 2024 12:00:00 AM"), parse_iso(b"2024-03-15", &mut tz));
        let mut p = TimeParser::with_format("%Y%m%d %H%M%S%f", tz.clone()).unwrap();
        assert_eq!(p.parse(b"20240315 093000123"), Some(1_710_495_000 * NS + 123_000_000));
        let mut p = TimeParser::with_format("%Y-%m-%dT%H:%M:%S%z", tz.clone()).unwrap();
        assert_eq!(p.parse(b"2024-03-15T09:30:00+0200"), Some((1_710_495_000 - 7200) * NS));
        let mut p = TimeParser::with_format("%s", tz.clone()).unwrap();
        assert_eq!(p.parse(b"1710495000"), Some(1_710_495_000 * NS));
        let mut p = TimeParser::with_format("%Q", tz.clone()).unwrap();
        assert_eq!(p.parse(b"1710495000123"), Some(1_710_495_000_123_000_000));
        let mut p = TimeParser::with_format("%y-%m-%d", tz.clone()).unwrap();
        assert_eq!(p.parse(b"24-03-15"), parse_iso(b"2024-03-15", &mut tz));
        assert_eq!(p.parse(b"99-03-15"), parse_iso(b"1999-03-15", &mut tz));
        let mut p = TimeParser::with_format("%Y-%j", tz.clone()).unwrap();
        assert_eq!(p.parse(b"2024-075"), parse_iso(b"2024-03-15", &mut tz));
        assert!(TimeParser::with_format("%q", tz.clone()).is_err());
        assert!(TimeParser::with_format("", tz.clone()).is_err());
        let mut p = TimeParser::with_format("%Y-%m-%d", tz.clone()).unwrap();
        assert_eq!(p.parse(b"2024-03-15 extra"), None);
    }

    #[test]
    fn iso_format_output() {
        assert_eq!(format_iso(0), "1970-01-01T00:00:00Z");
        assert_eq!(format_iso(1_710_495_000 * NS + 123_000_000), "2024-03-15T09:30:00.123Z");
        assert_eq!(format_iso(1_710_495_000 * NS + 123_456_000), "2024-03-15T09:30:00.123456Z");
        assert_eq!(format_iso(1_710_495_000 * NS + 123_456_789), "2024-03-15T09:30:00.123456789Z");
        assert_eq!(format_iso(-NS), "1969-12-31T23:59:59Z");
    }
}
