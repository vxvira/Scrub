//! `.scrubmap` files (docs/FORMATS.md section 3): parsing, canonical text, lookup rules.

use std::path::{Path, PathBuf};

use anyhow::{Context, Result, anyhow, bail};
use toml::Value;

use crate::names::{is_identifier, is_reserved};
use crate::time::TimeUnit;
use crate::types::Dtype;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HeaderMode {
    Auto,
    Yes,
    No,
}

/// Dataset-level options (`[file]`).
#[derive(Clone, Debug, PartialEq)]
pub struct FileOpts {
    pub header: HeaderMode,
    /// `None` means auto-detect.
    pub delimiter: Option<u8>,
    /// `None` disables quote handling.
    pub quote: Option<u8>,
    pub skip_rows: usize,
    pub comment: Option<String>,
    pub null_values: Vec<String>,
    pub decimal: u8,
    /// Zone for timestamps without an offset; `None` falls back to the caller's default, then UTC.
    pub tz: Option<String>,
}

impl Default for FileOpts {
    fn default() -> Self {
        FileOpts {
            header: HeaderMode::Auto,
            delimiter: None,
            quote: Some(b'"'),
            skip_rows: 0,
            comment: None,
            null_values: DEFAULT_NULLS.iter().map(|s| s.to_string()).collect(),
            decimal: b'.',
            tz: None,
        }
    }
}

pub const DEFAULT_NULLS: &[&str] = &["", "NA", "N/A", "null", "NaN", "-"];

#[derive(Clone, Debug, PartialEq)]
pub enum ColKey {
    /// Header text (or, when the file has no header, a decimal index written as a string key).
    Name(String),
    /// Explicit 0-based column index.
    Index(usize),
}

/// One entry of `[columns]`.
#[derive(Clone, Debug, PartialEq)]
pub struct ColMap {
    pub key: ColKey,
    /// Custom name the column gets.
    pub name: String,
    /// Forced type (`type = "..."`); `None` means infer.
    pub ty: Option<Dtype>,
    /// strptime-style format for time columns.
    pub format: Option<String>,
    /// Epoch unit for numeric time columns.
    pub unit: Option<TimeUnit>,
    /// Per-column zone override for naive timestamps.
    pub tz: Option<String>,
}

impl ColMap {
    fn is_simple(&self) -> bool {
        self.ty.is_none() && self.format.is_none() && self.unit.is_none() && self.tz.is_none() && matches!(self.key, ColKey::Name(_))
    }
}

#[derive(Clone, Debug, PartialEq)]
pub struct Mapping {
    pub version: u32,
    pub file: FileOpts,
    pub columns: Vec<ColMap>,
    pub keep_unmapped: bool,
    pub primary_time: Option<String>,
}

const FILE_KEYS: &[&str] = &["header", "delimiter", "quote", "skip_rows", "comment", "null_values", "decimal", "tz"];
const COL_KEYS: &[&str] = &["source", "index", "type", "format", "unit", "tz"];
const OPT_KEYS: &[&str] = &["keep_unmapped", "primary_time"];

impl Mapping {
    pub fn empty() -> Mapping {
        Mapping { version: 1, file: FileOpts::default(), columns: Vec::new(), keep_unmapped: true, primary_time: None }
    }

    pub fn parse(text: &str) -> Result<Mapping> {
        let doc: toml::Table = toml::from_str(text).map_err(|e| anyhow!("invalid .scrubmap: {e}"))?;
        let mut m = Mapping::empty();
        for (k, v) in &doc {
            match k.as_str() {
                "version" => match v {
                    Value::Integer(1) => {}
                    Value::Integer(n) => bail!("unsupported .scrubmap version {n} (this build reads version 1)"),
                    _ => bail!("`version` must be an integer"),
                },
                "file" => parse_file(v, &mut m.file)?,
                "columns" => parse_columns(v, &mut m.columns)?,
                "options" => {
                    let t = v.as_table().ok_or_else(|| anyhow!("[options] must be a table"))?;
                    for (ok, ov) in t {
                        match ok.as_str() {
                            "keep_unmapped" => m.keep_unmapped = ov.as_bool().ok_or_else(|| anyhow!("options.keep_unmapped must be true or false"))?,
                            "primary_time" => {
                                let s = ov.as_str().ok_or_else(|| anyhow!("options.primary_time must be a string"))?;
                                m.primary_time = if s.is_empty() { None } else { Some(s.to_string()) };
                            }
                            other => bail!("unknown key '{other}' in [options] (known: {})", OPT_KEYS.join(", ")),
                        }
                    }
                }
                other => bail!("unknown section '{other}' (known: version, file, columns, options)"),
            }
        }
        // custom names unique
        for (i, a) in m.columns.iter().enumerate() {
            if m.columns[..i].iter().any(|b| b.name == a.name) {
                bail!("column name '{}' is used twice in [columns]", a.name);
            }
        }
        Ok(m)
    }

    /// Canonical TOML. `Mapping::parse(m.to_text())` reproduces `m`.
    pub fn to_text(&self) -> String {
        let mut o = String::new();
        o.push_str("version = 1\n\n[file]\n");
        let f = &self.file;
        match f.header {
            HeaderMode::Auto => o.push_str("header = \"auto\"\n"),
            HeaderMode::Yes => o.push_str("header = true\n"),
            HeaderMode::No => o.push_str("header = false\n"),
        }
        match f.delimiter {
            None => o.push_str("delimiter = \"auto\"\n"),
            Some(d) => o.push_str(&format!("delimiter = {}\n", tstr(&(d as char).to_string()))),
        }
        match f.quote {
            Some(q) => o.push_str(&format!("quote = {}\n", tstr(&(q as char).to_string()))),
            None => o.push_str("quote = \"\"\n"),
        }
        o.push_str(&format!("skip_rows = {}\n", f.skip_rows));
        o.push_str(&format!("comment = {}\n", tstr(f.comment.as_deref().unwrap_or(""))));
        let nulls: Vec<String> = f.null_values.iter().map(|s| tstr(s)).collect();
        o.push_str(&format!("null_values = [{}]\n", nulls.join(", ")));
        o.push_str(&format!("decimal = {}\n", tstr(&(f.decimal as char).to_string())));
        if let Some(tz) = &f.tz {
            o.push_str(&format!("tz = {}\n", tstr(tz)));
        }
        o.push_str("\n[columns]\n");
        for c in self.columns.iter().filter(|c| c.is_simple()) {
            if let ColKey::Name(k) = &c.key {
                o.push_str(&format!("{} = {}\n", tstr(k), tstr(&c.name)));
            }
        }
        for c in self.columns.iter().filter(|c| !c.is_simple()) {
            o.push_str(&format!("\n[columns.{}]\n", c.name));
            match &c.key {
                ColKey::Name(k) => o.push_str(&format!("source = {}\n", tstr(k))),
                ColKey::Index(i) => o.push_str(&format!("source = {i}\n")),
            }
            if let Some(t) = c.ty {
                o.push_str(&format!("type = {}\n", tstr(t.user_type_name())));
            }
            if let Some(fm) = &c.format {
                o.push_str(&format!("format = {}\n", tstr(fm)));
            }
            if let Some(u) = c.unit {
                o.push_str(&format!("unit = {}\n", tstr(u.as_str())));
            }
            if let Some(tz) = &c.tz {
                o.push_str(&format!("tz = {}\n", tstr(tz)));
            }
        }
        o.push_str("\n[options]\n");
        o.push_str(&format!("keep_unmapped = {}\n", self.keep_unmapped));
        if let Some(p) = &self.primary_time {
            o.push_str(&format!("primary_time = {}\n", tstr(p)));
        }
        o
    }
}

/// A TOML basic string literal.
fn tstr(s: &str) -> String {
    Value::String(s.to_string()).to_string()
}

fn one_char(what: &str, s: &str) -> Result<u8> {
    let b = s.as_bytes();
    if b.len() == 1 && b[0].is_ascii() {
        return Ok(b[0]);
    }
    Ok(match s.to_ascii_lowercase().as_str() {
        "tab" | "\\t" => b'\t',
        "comma" => b',',
        "semicolon" => b';',
        "pipe" => b'|',
        "space" => b' ',
        _ => bail!("file.{what} must be a single ASCII character, got '{s}'"),
    })
}

fn parse_file(v: &Value, f: &mut FileOpts) -> Result<()> {
    let t = v.as_table().ok_or_else(|| anyhow!("[file] must be a table"))?;
    for (k, v) in t {
        match k.as_str() {
            "header" => {
                f.header = match v {
                    Value::Boolean(true) => HeaderMode::Yes,
                    Value::Boolean(false) => HeaderMode::No,
                    Value::String(s) => match s.to_ascii_lowercase().as_str() {
                        "auto" => HeaderMode::Auto,
                        "true" | "yes" => HeaderMode::Yes,
                        "false" | "no" => HeaderMode::No,
                        _ => bail!("file.header must be true, false or \"auto\""),
                    },
                    _ => bail!("file.header must be true, false or \"auto\""),
                }
            }
            "delimiter" => {
                let s = v.as_str().ok_or_else(|| anyhow!("file.delimiter must be a string"))?;
                f.delimiter = if s.eq_ignore_ascii_case("auto") || s.is_empty() { None } else { Some(one_char("delimiter", s)?) };
            }
            "quote" => {
                let s = v.as_str().ok_or_else(|| anyhow!("file.quote must be a string"))?;
                f.quote = if s.is_empty() || s.eq_ignore_ascii_case("none") { None } else { Some(one_char("quote", s)?) };
            }
            "skip_rows" => {
                let n = v.as_integer().ok_or_else(|| anyhow!("file.skip_rows must be an integer"))?;
                if n < 0 {
                    bail!("file.skip_rows must not be negative");
                }
                f.skip_rows = n as usize;
            }
            "comment" => {
                let s = v.as_str().ok_or_else(|| anyhow!("file.comment must be a string"))?;
                f.comment = if s.is_empty() { None } else { Some(s.to_string()) };
            }
            "null_values" => {
                let a = v.as_array().ok_or_else(|| anyhow!("file.null_values must be an array of strings"))?;
                f.null_values = a
                    .iter()
                    .map(|x| x.as_str().map(str::to_string).ok_or_else(|| anyhow!("file.null_values must contain only strings")))
                    .collect::<Result<_>>()?;
            }
            "decimal" => {
                let s = v.as_str().ok_or_else(|| anyhow!("file.decimal must be a string"))?;
                f.decimal = one_char("decimal", s)?;
                if f.decimal != b'.' && f.decimal != b',' {
                    bail!("file.decimal must be \".\" or \",\"");
                }
            }
            "tz" => f.tz = Some(v.as_str().ok_or_else(|| anyhow!("file.tz must be a string"))?.to_string()),
            other => bail!("unknown key '{other}' in [file] (known: {})", FILE_KEYS.join(", ")),
        }
    }
    Ok(())
}

/// The name a column is registered under. A reserved word (`clock`, `time`, `end` ...) is accepted and gets a trailing
/// `_`, exactly as a CSV header with that name does, so `"ts_event" = "clock"` is used as `clock_` in code.
fn custom_name(name: &str) -> Result<String> {
    if !is_identifier(name) {
        bail!("column name '{name}' is not a valid identifier (letters, digits and _, not starting with a digit)");
    }
    Ok(if is_reserved(name) { format!("{name}_") } else { name.to_string() })
}

fn parse_columns(v: &Value, out: &mut Vec<ColMap>) -> Result<()> {
    let t = v.as_table().ok_or_else(|| anyhow!("[columns] must be a table"))?;
    for (k, v) in t {
        match v {
            Value::String(name) => {
                let name = custom_name(name).with_context(|| format!("in [columns] entry {k:?}"))?;
                out.push(ColMap { key: ColKey::Name(k.clone()), name, ty: None, format: None, unit: None, tz: None });
            }
            Value::Table(ct) => {
                let name = custom_name(k).with_context(|| format!("in [columns.{k}]"))?;
                let mut key: Option<ColKey> = None;
                let (mut ty, mut format, mut unit, mut tz) = (None, None, None, None);
                for (ck, cv) in ct {
                    match ck.as_str() {
                        "source" => {
                            key = Some(match cv {
                                Value::String(s) => ColKey::Name(s.clone()),
                                Value::Integer(i) if *i >= 0 => ColKey::Index(*i as usize),
                                _ => bail!("columns.{k}.source must be a header text or a non-negative index"),
                            })
                        }
                        "index" => match cv {
                            Value::Integer(i) if *i >= 0 => key = Some(ColKey::Index(*i as usize)),
                            _ => bail!("columns.{k}.index must be a non-negative integer"),
                        },
                        "type" => {
                            let s = cv.as_str().ok_or_else(|| anyhow!("columns.{k}.type must be a string"))?;
                            ty = Some(Dtype::from_user_name(s).ok_or_else(|| {
                                anyhow!("columns.{k}.type '{s}' is not one of int, float, bool, text, time, int32, float32")
                            })?);
                        }
                        "format" => format = Some(cv.as_str().ok_or_else(|| anyhow!("columns.{k}.format must be a string"))?.to_string()),
                        "unit" => {
                            let s = cv.as_str().ok_or_else(|| anyhow!("columns.{k}.unit must be a string"))?;
                            unit = Some(TimeUnit::parse(s).ok_or_else(|| anyhow!("columns.{k}.unit '{s}' is not one of s, ms, us, ns"))?);
                        }
                        "tz" => tz = Some(cv.as_str().ok_or_else(|| anyhow!("columns.{k}.tz must be a string"))?.to_string()),
                        other => bail!("unknown key '{other}' in [columns.{k}] (known: {})", COL_KEYS.join(", ")),
                    }
                }
                let key = key.ok_or_else(|| anyhow!("[columns.{k}] needs `source = \"header\"` or `source = <index>`"))?;
                if (format.is_some() || unit.is_some()) && ty.is_none() {
                    ty = Some(Dtype::Time);
                }
                if (format.is_some() || unit.is_some() || tz.is_some()) && ty != Some(Dtype::Time) {
                    bail!("columns.{k}: `format`, `unit` and `tz` only apply to time columns");
                }
                out.push(ColMap { key, name, ty, format, unit, tz });
            }
            _ => bail!("[columns] entry {k:?} must be a custom name (string) or a table with `source`"),
        }
    }
    Ok(())
}

/// Lookup rules (docs/FORMATS.md section 3): the explicit path if given (must exist), else `<datafile>.scrubmap`
/// next to the data, else `<project_dir>/mappings/<datafile name>.scrubmap`, else an empty mapping.
pub fn load_mapping_for(data_path: &Path, explicit: Option<&Path>, project_dir: Option<&Path>) -> Result<(Mapping, Option<PathBuf>)> {
    let file_name = data_path.file_name().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
    let mut candidates: Vec<PathBuf> = Vec::new();
    if let Some(e) = explicit {
        if !e.is_file() {
            bail!("mapping file '{}' does not exist", e.display());
        }
        candidates.push(e.to_path_buf());
    } else {
        let mut sidecar = data_path.as_os_str().to_owned();
        sidecar.push(".scrubmap");
        candidates.push(PathBuf::from(sidecar));
        if let Some(p) = project_dir {
            candidates.push(p.join("mappings").join(format!("{file_name}.scrubmap")));
        }
    }
    for c in candidates {
        if c.is_file() {
            let text = std::fs::read_to_string(&c).with_context(|| format!("reading {}", c.display()))?;
            let text = text.strip_prefix('\u{feff}').unwrap_or(&text);
            let m = Mapping::parse(text).with_context(|| format!("in {}", c.display()))?;
            return Ok((m, Some(c)));
        }
    }
    Ok((Mapping::empty(), None))
}

#[cfg(test)]
mod tests {
    use super::*;

    const SAMPLE: &str = r##"
version = 1
[file]
header = true
delimiter = ";"
skip_rows = 2
comment = "#"
null_values = ["", "NA", "?"]
decimal = ","
tz = "America/New_York"

[columns]
"Last Px" = "close"
"ts_event" = "tick_time"
5 = "volume"

[columns.when_]
source = "Trade Date"
type = "time"
format = "%m/%d/%Y %H:%M"

[columns.epoch]
source = 7
unit = "ms"

[options]
keep_unmapped = false
primary_time = "when_"
"##;

    #[test]
    fn parse_and_round_trip() {
        let m = Mapping::parse(SAMPLE).unwrap();
        assert_eq!(m.file.header, HeaderMode::Yes);
        assert_eq!(m.file.delimiter, Some(b';'));
        assert_eq!(m.file.skip_rows, 2);
        assert_eq!(m.file.decimal, b',');
        assert_eq!(m.file.tz.as_deref(), Some("America/New_York"));
        assert_eq!(m.columns.len(), 5);
        assert_eq!(m.columns[3].ty, Some(Dtype::Time));
        assert_eq!(m.columns[4].key, ColKey::Index(7));
        assert_eq!(m.columns[4].unit, Some(TimeUnit::Ms));
        assert!(!m.keep_unmapped);
        let t1 = m.to_text();
        let m2 = Mapping::parse(&t1).unwrap();
        assert_eq!(m2.to_text(), t1);
        assert_eq!(m2.file, m.file);
        assert_eq!(m2.columns.len(), m.columns.len());
        for c in &m.columns {
            assert!(m2.columns.contains(c), "{c:?}");
        }
        assert_eq!(m2.primary_time, m.primary_time);
    }

    #[test]
    fn empty_round_trip() {
        let m = Mapping::empty();
        let t = m.to_text();
        assert_eq!(Mapping::parse(&t).unwrap(), m);
        assert_eq!(Mapping::parse("").unwrap(), m);
    }

    #[test]
    fn errors_are_clear() {
        let e = |t: &str| format!("{:#}", Mapping::parse(t).unwrap_err());
        // a reserved word is accepted and registered with a trailing underscore
        let m = Mapping::parse("[columns]\na = \"end\"\n\"ts_event\" = \"clock\"\n[columns.time]\nsource = \"T\"\n").unwrap();
        let names: Vec<&str> = m.columns.iter().map(|c| c.name.as_str()).collect();
        assert_eq!(names, vec!["end_", "clock_", "time_"]);
        assert!(e("[columns]\na = \"clock\"\nb = \"clock_\"").contains("used twice"));
        assert!(e("[columns]\na = \"bad name\"").contains("valid identifier"));
        assert!(e("[columns]\na = \"x\"\nb = \"x\"").contains("used twice"));
        assert!(e("[file]\nheadr = true").contains("unknown key 'headr'"));
        assert!(e("[options]\nkeep = true").contains("unknown key 'keep'"));
        assert!(e("[bogus]\nx = 1").contains("unknown section"));
        assert!(e("[columns.x]\ntype = \"time\"").contains("needs `source"));
        assert!(e("[columns.x]\nsource = \"a\"\ntype = \"int\"\nformat = \"%Y\"").contains("only apply to time"));
        assert!(e("version = 2").contains("unsupported"));
        assert!(e("[columns.x]\nsource = \"a\"\ntype = \"blob\"").contains("not one of"));
        assert!(e("this is not toml").contains("invalid .scrubmap"));
    }

    #[test]
    fn format_implies_time() {
        let m = Mapping::parse("[columns.t]\nsource = \"d\"\nformat = \"%Y\"").unwrap();
        assert_eq!(m.columns[0].ty, Some(Dtype::Time));
    }
}
