//! Column-name normalization and reserved words (docs/FORMATS.md section 3, docs/SPEC.md section 1).

use std::collections::HashSet;

/// Reserved words of the Scrub language: a column may not use one as its final name.
pub const RESERVED: &[&str] = &[
    "load", "use", "python", "module", "as", "over", "from", "to", "step", "when", "then", "otherwise", "end", "walk",
    "limit", "branch", "at", "in", "give", "jmp", "skip", "stop", "repeat", "times", "while", "for", "each", "record",
    "define", "gives", "show", "say", "debug", "plot", "chart", "using", "with", "save", "where", "sort", "by", "desc",
    "asc", "summarize", "join", "on", "left", "first", "last", "of", "select", "drop", "rename", "stack", "describe",
    "add", "and", "or", "not", "is", "between", "before", "after", "crosses", "above", "below", "ago", "true", "false",
    "none", "outer", "idx", "int", "float", "bool", "text", "time", "clock", "list", "table", "any", "matrix", "tz",
];

pub fn is_reserved(s: &str) -> bool {
    RESERVED.contains(&s)
}

/// `[A-Za-z_][A-Za-z0-9_]*`
pub fn is_identifier(s: &str) -> bool {
    let mut it = s.bytes();
    match it.next() {
        Some(b) if b.is_ascii_alphabetic() || b == b'_' => {}
        _ => return false,
    }
    it.all(|b| b.is_ascii_alphanumeric() || b == b'_')
}

/// Normalization steps that do not depend on other columns:
/// trim, lowercase, runs of non-`[a-z0-9]` become `_`, strip `_` at the ends, prefix `c_` if empty or digit-led.
pub fn normalize_stem(s: &str) -> String {
    let lower = s.trim().to_lowercase();
    let mut out = String::with_capacity(lower.len());
    let mut pending_sep = false;
    for ch in lower.chars() {
        if ch.is_ascii_lowercase() || ch.is_ascii_digit() {
            if pending_sep && !out.is_empty() {
                out.push('_');
            }
            pending_sep = false;
            out.push(ch);
        } else {
            pending_sep = true;
        }
    }
    if out.is_empty() || out.as_bytes()[0].is_ascii_digit() {
        out.insert_str(0, "c_");
    }
    out
}

/// Full normalization of one header: [`normalize_stem`] plus a trailing `_` if the result is a reserved word.
/// Collision suffixes (`_2`, `_3`) need the other columns, see [`unique_name`].
pub fn normalize_name(s: &str) -> String {
    let mut n = normalize_stem(s);
    if is_reserved(&n) {
        n.push('_');
    }
    n
}

/// Picks `stem`, else `stem_2`, `stem_3`, ... such that the result (with `_` appended when reserved) is not in
/// `taken`. The chosen name is inserted into `taken`.
pub fn unique_name(stem: &str, taken: &mut HashSet<String>) -> String {
    let mut n = 1usize;
    loop {
        let cand = if n == 1 { stem.to_string() } else { format!("{stem}_{n}") };
        let fin = if is_reserved(&cand) { format!("{cand}_") } else { cand };
        if !taken.contains(&fin) {
            taken.insert(fin.clone());
            return fin;
        }
        n += 1;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn normalize_rules() {
        assert_eq!(normalize_name("Last Px"), "last_px");
        assert_eq!(normalize_name("  Trade Date  "), "trade_date");
        assert_eq!(normalize_name("Vol.(M)"), "vol_m");
        assert_eq!(normalize_name("__x__"), "x");
        assert_eq!(normalize_name("1m close"), "c_1m_close");
        assert_eq!(normalize_name(""), "c_");
        assert_eq!(normalize_name("***"), "c_");
        assert_eq!(normalize_name("End"), "end_");
        assert_eq!(normalize_name("Time"), "time_");
        assert_eq!(normalize_name("close"), "close");
    }

    #[test]
    fn collisions_and_reserved() {
        let mut taken = HashSet::new();
        assert_eq!(unique_name(&normalize_stem("a"), &mut taken), "a");
        assert_eq!(unique_name(&normalize_stem("A"), &mut taken), "a_2");
        assert_eq!(unique_name(&normalize_stem("a "), &mut taken), "a_3");
        assert_eq!(unique_name(&normalize_stem("end"), &mut taken), "end_");
        assert_eq!(unique_name(&normalize_stem("End"), &mut taken), "end_2");
    }

    #[test]
    fn identifiers() {
        assert!(is_identifier("close"));
        assert!(is_identifier("_x1"));
        assert!(!is_identifier("1x"));
        assert!(!is_identifier("a b"));
        assert!(!is_identifier(""));
    }
}
