//! Field-level parsers: integers, floats, booleans, null tokens.

/// Strict base-10 integer: optional sign, 1..19 digits, no spaces, no separators, no overflow.
#[inline]
pub fn parse_i64(f: &[u8]) -> Option<i64> {
    let (neg, d) = match f.first()? {
        b'-' => (true, &f[1..]),
        b'+' => (false, &f[1..]),
        _ => (false, f),
    };
    if d.is_empty() || d.len() > 19 {
        return None;
    }
    let mut acc: u64 = 0;
    if d.len() <= 18 {
        for &b in d {
            let x = b.wrapping_sub(b'0');
            if x > 9 {
                return None;
            }
            acc = acc * 10 + x as u64;
        }
    } else {
        for &b in d {
            let x = b.wrapping_sub(b'0');
            if x > 9 {
                return None;
            }
            acc = acc.checked_mul(10)?.checked_add(x as u64)?;
        }
    }
    if neg {
        if acc > (i64::MAX as u64) + 1 { None } else { Some((acc as i64).wrapping_neg()) }
    } else if acc > i64::MAX as u64 {
        None
    } else {
        Some(acc as i64)
    }
}

const POW10: [f64; 23] = [
    1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
];

/// Strict float: `[+-]digits[.digits][e[+-]digits]`, `.5`, `5.`, plus `inf`, `infinity`, `nan` (any case).
/// `decimal` is the decimal mark (`.` or `,`); the other character is not accepted. Thousands separators and
/// surrounding spaces are not part of the grammar.
#[inline]
pub fn parse_f64(f: &[u8], decimal: u8) -> Option<f64> {
    if f.is_empty() {
        return None;
    }
    let mut i = 0;
    let neg = match f[0] {
        b'-' => {
            i = 1;
            true
        }
        b'+' => {
            i = 1;
            false
        }
        _ => false,
    };
    let mut mant: u64 = 0;
    let mut nd = 0u32;
    let mut exp10: i32 = 0;
    let mut any = false;
    let mut seen_dot = false;
    let mut dropped = false;
    while i < f.len() {
        let c = f[i];
        let d = c.wrapping_sub(b'0');
        if d < 10 {
            any = true;
            if mant == 0 && d == 0 {
                if seen_dot {
                    exp10 -= 1;
                }
            } else if nd < 19 {
                mant = mant * 10 + d as u64;
                nd += 1;
                if seen_dot {
                    exp10 -= 1;
                }
            } else {
                dropped = true;
                if !seen_dot {
                    exp10 += 1;
                }
            }
        } else if c == decimal && !seen_dot {
            seen_dot = true;
        } else {
            break;
        }
        i += 1;
    }
    if !any {
        return special_float(&f[if f[0] == b'-' || f[0] == b'+' { 1 } else { 0 }..], neg);
    }
    if i < f.len() {
        if f[i] != b'e' && f[i] != b'E' {
            return None;
        }
        i += 1;
        let mut eneg = false;
        if i < f.len() && (f[i] == b'-' || f[i] == b'+') {
            eneg = f[i] == b'-';
            i += 1;
        }
        let st = i;
        let mut e: i32 = 0;
        while i < f.len() && f[i].is_ascii_digit() {
            if e < 100_000 {
                e = e * 10 + (f[i] - b'0') as i32;
            }
            i += 1;
        }
        if i == st || i != f.len() {
            return None;
        }
        exp10 += if eneg { -e } else { e };
    }
    if mant == 0 {
        return Some(if neg { -0.0 } else { 0.0 });
    }
    if !dropped && mant <= (1u64 << 53) && (-22..=22).contains(&exp10) {
        let m = mant as f64;
        let v = if exp10 < 0 { m / POW10[(-exp10) as usize] } else { m * POW10[exp10 as usize] };
        return Some(if neg { -v } else { v });
    }
    // Slow path: the grammar is already validated, std handles correct rounding.
    let mut tmp = [0u8; 64];
    let s: &[u8] = if decimal != b'.' {
        if f.len() > 64 {
            return std_parse_replace(f, decimal);
        }
        for (k, b) in f.iter().enumerate() {
            tmp[k] = if *b == decimal { b'.' } else { *b };
        }
        &tmp[..f.len()]
    } else {
        f
    };
    std::str::from_utf8(s).ok()?.parse::<f64>().ok()
}

fn std_parse_replace(f: &[u8], decimal: u8) -> Option<f64> {
    let v: Vec<u8> = f.iter().map(|b| if *b == decimal { b'.' } else { *b }).collect();
    std::str::from_utf8(&v).ok()?.parse::<f64>().ok()
}

fn special_float(rest: &[u8], neg: bool) -> Option<f64> {
    if rest.eq_ignore_ascii_case(b"inf") || rest.eq_ignore_ascii_case(b"infinity") {
        Some(if neg { f64::NEG_INFINITY } else { f64::INFINITY })
    } else if rest.eq_ignore_ascii_case(b"nan") {
        Some(f64::NAN)
    } else {
        None
    }
}

/// Strict booleans: `true` / `false` in any case. Lenient adds `t f yes no y n 1 0`.
#[inline]
pub fn parse_bool(f: &[u8], lenient: bool) -> Option<bool> {
    if f.eq_ignore_ascii_case(b"true") {
        return Some(true);
    }
    if f.eq_ignore_ascii_case(b"false") {
        return Some(false);
    }
    if lenient {
        for t in [&b"t"[..], b"yes", b"y", b"1"] {
            if f.eq_ignore_ascii_case(t) {
                return Some(true);
            }
        }
        for t in [&b"f"[..], b"no", b"n", b"0"] {
            if f.eq_ignore_ascii_case(t) {
                return Some(false);
            }
        }
    }
    None
}

pub fn trim_ascii(f: &[u8]) -> &[u8] {
    let mut a = 0;
    let mut b = f.len();
    while a < b && f[a].is_ascii_whitespace() {
        a += 1;
    }
    while b > a && f[b - 1].is_ascii_whitespace() {
        b -= 1;
    }
    &f[a..b]
}

/// The set of text tokens treated as null (case-insensitive). An empty field is always null.
#[derive(Clone, Debug)]
pub struct NullSet {
    tokens: Vec<Vec<u8>>,
    first: [bool; 256],
    max_len: usize,
}

impl NullSet {
    pub fn new(values: &[String]) -> NullSet {
        let tokens: Vec<Vec<u8>> = values.iter().filter(|s| !s.is_empty()).map(|s| s.to_ascii_lowercase().into_bytes()).collect();
        let mut first = [false; 256];
        for t in &tokens {
            first[t[0] as usize] = true;
            first[t[0].to_ascii_uppercase() as usize] = true;
        }
        let max_len = tokens.iter().map(Vec::len).max().unwrap_or(0);
        NullSet { tokens, first, max_len }
    }

    #[inline]
    pub fn is_null(&self, f: &[u8]) -> bool {
        if f.is_empty() {
            return true;
        }
        if f.len() > self.max_len || !self.first[f[0] as usize] {
            return false;
        }
        self.tokens.iter().any(|t| t.len() == f.len() && t.eq_ignore_ascii_case(f))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn ints() {
        assert_eq!(parse_i64(b"0"), Some(0));
        assert_eq!(parse_i64(b"-0"), Some(0));
        assert_eq!(parse_i64(b"+42"), Some(42));
        assert_eq!(parse_i64(b"007"), Some(7));
        assert_eq!(parse_i64(b"9223372036854775807"), Some(i64::MAX));
        assert_eq!(parse_i64(b"-9223372036854775808"), Some(i64::MIN));
        assert_eq!(parse_i64(b"9223372036854775808"), None);
        assert_eq!(parse_i64(b"-9223372036854775809"), None);
        assert_eq!(parse_i64(b"12345678901234567890"), None);
        assert_eq!(parse_i64(b""), None);
        assert_eq!(parse_i64(b"-"), None);
        assert_eq!(parse_i64(b"1 "), None);
        assert_eq!(parse_i64(b" 1"), None);
        assert_eq!(parse_i64(b"1,000"), None);
        assert_eq!(parse_i64(b"1.0"), None);
        assert_eq!(parse_i64(b"0x10"), None);
    }

    #[test]
    fn floats() {
        let p = |s: &str| parse_f64(s.as_bytes(), b'.');
        assert_eq!(p("0"), Some(0.0));
        assert_eq!(p("-0.0").map(|x| x.is_sign_negative()), Some(true));
        assert_eq!(p("4500.25"), Some(4500.25));
        assert_eq!(p(".5"), Some(0.5));
        assert_eq!(p("5."), Some(5.0));
        assert_eq!(p("-1.5e3"), Some(-1500.0));
        assert_eq!(p("1E-5"), Some(1e-5));
        assert_eq!(p("0.001"), Some(0.001));
        assert_eq!(p("123456789.123456789"), Some(123456789.123456789));
        assert_eq!(p("1e400"), Some(f64::INFINITY));
        assert_eq!(p("1e-400"), Some(0.0));
        assert_eq!(p("3.141592653589793238462643383279"), Some(std::f64::consts::PI));
        assert_eq!(p("0.1"), Some(0.1));
        assert_eq!(p("2.2250738585072014e-308"), Some(2.2250738585072014e-308));
        assert_eq!(p("inf"), Some(f64::INFINITY));
        assert_eq!(p("-Infinity"), Some(f64::NEG_INFINITY));
        assert!(p("nan").unwrap().is_nan());
        assert_eq!(p("1,000.5"), None);
        assert_eq!(p("1 000"), None);
        assert_eq!(p(" 1"), None);
        assert_eq!(p("1e"), None);
        assert_eq!(p("."), None);
        assert_eq!(p("-"), None);
        assert_eq!(p(""), None);
        assert_eq!(p("1.2.3"), None);
        assert_eq!(p("abc"), None);
        assert_eq!(p("1e5x"), None);
        // decimal comma
        assert_eq!(parse_f64(b"1,5", b','), Some(1.5));
        assert_eq!(parse_f64(b"1.5", b','), None);
        assert_eq!(parse_f64(b"12345678901234567890,5", b','), Some(12345678901234567890.5));
    }

    #[test]
    fn floats_match_std_on_random_decimals() {
        let mut x: u64 = 0x9E3779B97F4A7C15;
        for _ in 0..20_000 {
            x ^= x << 13;
            x ^= x >> 7;
            x ^= x << 17;
            let int = (x >> 40) % 100_000;
            let frac = (x >> 8) % 1_000_000;
            let s = format!("{int}.{frac:06}");
            assert_eq!(parse_f64(s.as_bytes(), b'.'), s.parse::<f64>().ok(), "{s}");
            let s = format!("{int}.{frac}e{}", (x % 40) as i32 - 20);
            assert_eq!(parse_f64(s.as_bytes(), b'.'), s.parse::<f64>().ok(), "{s}");
        }
    }

    #[test]
    fn bools_and_nulls() {
        assert_eq!(parse_bool(b"True", false), Some(true));
        assert_eq!(parse_bool(b"FALSE", false), Some(false));
        assert_eq!(parse_bool(b"yes", false), None);
        assert_eq!(parse_bool(b"yes", true), Some(true));
        assert_eq!(parse_bool(b"0", true), Some(false));
        let n = NullSet::new(&["".into(), "NA".into(), "N/A".into(), "null".into(), "NaN".into(), "-".into()]);
        for t in ["", "NA", "na", "N/A", "NULL", "nan", "-"] {
            assert!(n.is_null(t.as_bytes()), "{t}");
        }
        for t in ["0", "-5", "abc", "nulls", "NAN1", "--"] {
            assert!(!n.is_null(t.as_bytes()), "{t}");
        }
    }
}
