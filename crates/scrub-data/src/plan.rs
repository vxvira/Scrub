//! Resolves a mapping against the columns of a concrete file: which source column gets which name, forced types,
//! which columns are kept. Shared by the CSV and Parquet readers.

use std::collections::HashSet;

use anyhow::{Result, bail};

use crate::mapping::{ColKey, ColMap, Mapping};
use crate::names::{normalize_stem, unique_name};
use crate::time::TimeUnit;
use crate::types::Dtype;

#[derive(Clone, Debug, Default)]
pub struct TimeSpec {
    pub format: Option<String>,
    pub unit: Option<TimeUnit>,
    pub tz: Option<String>,
}

#[derive(Clone, Debug)]
pub struct ColPlan {
    /// Position in the source file.
    pub index: usize,
    /// Header text, or the index as a decimal string when the file has no header.
    pub source: String,
    /// Raw header text; empty when the file has no header or the cell is blank.
    pub label: String,
    pub name: String,
    /// True when an explicit mapping entry named this column.
    pub mapped: bool,
    pub forced: Option<Dtype>,
    pub time: TimeSpec,
    /// False for columns dropped by `keep_unmapped = false` or by a projection.
    pub keep: bool,
}

#[derive(Clone, Debug)]
pub struct Resolved {
    pub cols: Vec<ColPlan>,
    /// Informational lines for the excerpt ("column 3 'Volume' unmapped, auto-named 'volume'").
    pub notes: Vec<String>,
    /// Problems the user should look at (mapping entries that match nothing).
    pub warnings: Vec<String>,
}

fn all_digits(s: &str) -> Option<usize> {
    if !s.is_empty() && s.bytes().all(|b| b.is_ascii_digit()) { s.parse().ok() } else { None }
}

/// Finds the source column an entry refers to.
fn find_target(entry: &ColMap, labels: &[String], has_header: bool) -> Option<usize> {
    let n = labels.len();
    match &entry.key {
        ColKey::Index(i) => (*i < n).then_some(*i),
        ColKey::Name(k) => {
            if has_header {
                if let Some(i) = labels.iter().position(|l| l == k) {
                    return Some(i);
                }
                let kt = k.trim();
                if let Some(i) = labels.iter().position(|l| l.trim().eq_ignore_ascii_case(kt)) {
                    return Some(i);
                }
                let ks = normalize_stem(k);
                if let Some(i) = labels.iter().position(|l| !l.trim().is_empty() && normalize_stem(l) == ks) {
                    return Some(i);
                }
            }
            all_digits(k).filter(|i| *i < n)
        }
    }
}

pub fn resolve(map: &Mapping, labels: &[String], has_header: bool, projection: Option<&[String]>) -> Result<Resolved> {
    let n = labels.len();
    let mut target: Vec<Option<&ColMap>> = vec![None; n];
    let mut warnings = Vec::new();
    for e in &map.columns {
        match find_target(e, labels, has_header) {
            Some(i) => {
                if let Some(prev) = target[i] {
                    bail!(
                        "mapping entries '{}' and '{}' both refer to source column {} ('{}')",
                        prev.name,
                        e.name,
                        i,
                        labels[i]
                    );
                }
                target[i] = Some(e);
            }
            None => {
                let what = match &e.key {
                    ColKey::Name(k) => format!("'{k}'"),
                    ColKey::Index(i) => format!("index {i}"),
                };
                let hint = if !has_header && matches!(e.key, ColKey::Name(_)) { " (the file has no header; map columns by index)" } else { "" };
                warnings.push(format!("mapping entry for source column {what} (name '{}') matches no column in the file{hint}", e.name));
            }
        }
    }
    let mut taken: HashSet<String> = target.iter().flatten().map(|e| e.name.clone()).collect();
    let mut cols = Vec::with_capacity(n);
    let mut notes = Vec::new();
    for i in 0..n {
        let label = labels[i].clone();
        let source = if has_header && !label.is_empty() { label.clone() } else { i.to_string() };
        match target[i] {
            Some(e) => cols.push(ColPlan {
                index: i,
                source,
                label,
                name: e.name.clone(),
                mapped: true,
                forced: e.ty,
                time: TimeSpec { format: e.format.clone(), unit: e.unit, tz: e.tz.clone() },
                keep: true,
            }),
            None => {
                let stem = if !has_header || label.trim().is_empty() { format!("c{i}") } else { normalize_stem(&label) };
                let name = unique_name(&stem, &mut taken);
                if !map.columns.is_empty() && map.keep_unmapped {
                    notes.push(format!("column {i} '{source}' unmapped, auto-named '{name}'"));
                }
                cols.push(ColPlan {
                    index: i,
                    source,
                    label,
                    name,
                    mapped: false,
                    forced: None,
                    time: TimeSpec::default(),
                    keep: map.keep_unmapped,
                });
            }
        }
    }
    if !map.keep_unmapped {
        let dropped: Vec<&str> = cols.iter().filter(|c| !c.keep).map(|c| c.source.as_str()).collect();
        if !dropped.is_empty() && dropped.len() <= 12 {
            notes.push(format!("{} unmapped column(s) dropped (keep_unmapped = false): {}", dropped.len(), dropped.join(", ")));
        } else if !dropped.is_empty() {
            notes.push(format!("{} unmapped columns dropped (keep_unmapped = false)", dropped.len()));
        }
    }
    if let Some(p) = projection {
        let avail: Vec<&str> = cols.iter().filter(|c| c.keep).map(|c| c.name.as_str()).collect();
        for want in p {
            if !avail.contains(&want.as_str()) {
                bail!("requested column '{want}' does not exist; available columns: {}", avail.join(", "));
            }
        }
        for c in cols.iter_mut() {
            if c.keep && !p.iter().any(|w| *w == c.name) {
                c.keep = false;
            }
        }
    }
    Ok(Resolved { cols, notes, warnings })
}

/// The column programs derive `clock/day/hour` from: the requested one when it is a time column, else the first time
/// column. The second value holds warnings about an unusable request.
pub fn choose_primary_time(requested: Option<&str>, cols: &[(String, Dtype)]) -> (Option<String>, Vec<String>) {
    let mut warnings = Vec::new();
    if let Some(p) = requested {
        match cols.iter().find(|(n, _)| n == p) {
            Some((n, Dtype::Time)) => return (Some(n.clone()), warnings),
            Some((_, t)) => warnings.push(format!("primary_time '{p}' is a {} column, not a time column; using the first time column", t.user_type_name())),
            None => warnings.push(format!("primary_time '{p}' matches no column; using the first time column")),
        }
    }
    (cols.iter().find(|(_, t)| *t == Dtype::Time).map(|(n, _)| n.clone()), warnings)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn labels(v: &[&str]) -> Vec<String> {
        v.iter().map(|s| s.to_string()).collect()
    }

    #[test]
    fn auto_names_and_collisions() {
        let m = Mapping::empty();
        let r = resolve(&m, &labels(&["Open", "open", "End", "", "1m"]), true, None).unwrap();
        let names: Vec<&str> = r.cols.iter().map(|c| c.name.as_str()).collect();
        assert_eq!(names, ["open", "open_2", "end_", "c3", "c_1m"]);
    }

    #[test]
    fn headerless_uses_indexes() {
        let m = Mapping::parse("[columns]\n2 = \"volume\"").unwrap();
        let r = resolve(&m, &labels(&["", "", "", ""]), false, None).unwrap();
        let names: Vec<&str> = r.cols.iter().map(|c| c.name.as_str()).collect();
        assert_eq!(names, ["c0", "c1", "volume", "c3"]);
        assert_eq!(r.cols[2].source, "2");
        assert!(r.cols[2].mapped);
    }

    #[test]
    fn matching_is_lenient_and_custom_names_win() {
        let m = Mapping::parse("[columns]\n\"last px\" = \"close\"\n\"TS_EVENT\" = \"stamp\"\n\"close\" = \"close_old\"").unwrap();
        let r = resolve(&m, &labels(&["Last Px", "ts_event", "close"]), true, None).unwrap();
        let names: Vec<&str> = r.cols.iter().map(|c| c.name.as_str()).collect();
        assert_eq!(names, ["close", "stamp", "close_old"]);
        assert!(r.warnings.is_empty());
    }

    #[test]
    fn unmatched_entries_warn_and_dups_error() {
        let m = Mapping::parse("[columns]\nnope = \"x\"").unwrap();
        let r = resolve(&m, &labels(&["a"]), true, None).unwrap();
        assert_eq!(r.warnings.len(), 1);
        let m = Mapping::parse("[columns]\n\"a\" = \"x\"\n0 = \"y\"").unwrap();
        assert!(resolve(&m, &labels(&["a"]), true, None).is_err());
    }

    #[test]
    fn drop_unmapped_and_projection() {
        let m = Mapping::parse("[columns]\na = \"x\"\n[options]\nkeep_unmapped = false").unwrap();
        let r = resolve(&m, &labels(&["a", "b"]), true, None).unwrap();
        assert!(r.cols[0].keep && !r.cols[1].keep);
        let m = Mapping::empty();
        let r = resolve(&m, &labels(&["a", "b", "c"]), true, Some(&["c".to_string(), "a".to_string()])).unwrap();
        assert!(r.cols[0].keep && !r.cols[1].keep && r.cols[2].keep);
        assert!(resolve(&m, &labels(&["a"]), true, Some(&["zz".to_string()])).is_err());
    }
}
