//! Math catalog: parses stdlib/math/*.toml (embedded at build time, or loaded from a directory),
//! resolves overloads, and exports `catalog.json` for the app.

use serde_json::{json, Value as Json};
use std::collections::HashMap;
use std::path::Path;
use std::sync::OnceLock;

include!(concat!(env!("OUT_DIR"), "/catalog_embed.rs"));

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum PTy {
    Float,
    Int,
    Bool,
    Text,
    Time,
    Clock,
    Series,
    Ints,
    Texts,
    Matrix,
    Any,
}

impl PTy {
    pub fn parse(s: &str) -> Option<PTy> {
        Some(match s.trim() {
            "float" => PTy::Float,
            "int" => PTy::Int,
            "bool" => PTy::Bool,
            "text" => PTy::Text,
            "time" => PTy::Time,
            "clock" => PTy::Clock,
            "series" => PTy::Series,
            "ints" => PTy::Ints,
            "texts" => PTy::Texts,
            "matrix" => PTy::Matrix,
            "any" => PTy::Any,
            _ => return None,
        })
    }
    pub fn name(self) -> &'static str {
        match self {
            PTy::Float => "float",
            PTy::Int => "int",
            PTy::Bool => "bool",
            PTy::Text => "text",
            PTy::Time => "time",
            PTy::Clock => "clock",
            PTy::Series => "series",
            PTy::Ints => "ints",
            PTy::Texts => "texts",
            PTy::Matrix => "matrix",
            PTy::Any => "any",
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Pure,
    Series,
    Stream,
}

#[derive(Clone, Debug)]
pub struct Param {
    pub name: String,
    pub ty: PTy,
    pub default: Option<String>,
}

#[derive(Clone, Debug)]
pub struct FnEntry {
    pub name: String,
    pub aliases: Vec<String>,
    pub category: String,
    pub kind: Kind,
    pub sig: String,
    pub params: Vec<Param>,
    /// one element for plain returns, several for tuples
    pub ret: Vec<(Option<String>, PTy)>,
    pub cpp: String,
    pub header: String,
    pub inputs: usize,
    pub summary: String,
    pub formula: String,
    pub description: String,
    pub keywords: Vec<String>,
    pub example: String,
    pub result: String,
    pub see_also: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct ConstEntry {
    pub name: String,
    pub aliases: Vec<String>,
    pub category: String,
    pub ty: PTy,
    pub value: String,
    pub cpp: String,
    pub header: String,
    pub unit: String,
    pub summary: String,
    pub keywords: Vec<String>,
}

#[derive(Default)]
pub struct Catalog {
    pub fns: Vec<FnEntry>,
    pub consts: Vec<ConstEntry>,
    pub errors: Vec<String>,
    by_name: HashMap<String, Vec<usize>>,
    const_by_name: HashMap<String, usize>,
}

fn s(t: &toml::value::Table, k: &str) -> String {
    t.get(k).and_then(|v| v.as_str()).unwrap_or("").to_string()
}
fn sl(t: &toml::value::Table, k: &str) -> Vec<String> {
    t.get(k)
        .and_then(|v| v.as_array())
        .map(|a| a.iter().filter_map(|x| x.as_str().map(|y| y.to_string())).collect())
        .unwrap_or_default()
}

/// Parse `(a: float, n: int = 2) -> (x: float, y: int)`.
pub fn parse_sig(sig: &str) -> Result<(Vec<Param>, Vec<(Option<String>, PTy)>), String> {
    let sig = sig.trim();
    let open = sig.find('(').ok_or("sig must start with '('")?;
    if open != 0 {
        return Err("sig must start with '('".into());
    }
    // find matching close paren of the parameter list
    let mut depth = 0i32;
    let mut close = None;
    for (i, ch) in sig.char_indices() {
        match ch {
            '(' => depth += 1,
            ')' => {
                depth -= 1;
                if depth == 0 {
                    close = Some(i);
                    break;
                }
            }
            _ => {}
        }
    }
    let close = close.ok_or("unbalanced parentheses in sig")?;
    let params_s = &sig[1..close];
    let rest = sig[close + 1..].trim();
    let rest = rest.strip_prefix("->").ok_or("sig needs '->'")?.trim();
    let mut params = Vec::new();
    if !params_s.trim().is_empty() {
        for part in params_s.split(',') {
            let part = part.trim();
            let (nt, def) = match part.split_once('=') {
                Some((a, b)) => (a.trim(), Some(b.trim().to_string())),
                None => (part, None),
            };
            let (n, t) = nt.split_once(':').ok_or_else(|| format!("bad parameter '{part}'"))?;
            let ty = PTy::parse(t).ok_or_else(|| format!("unknown type '{}'", t.trim()))?;
            params.push(Param { name: n.trim().to_string(), ty, default: def });
        }
    }
    let mut ret = Vec::new();
    if let Some(inner) = rest.strip_prefix('(').and_then(|r| r.strip_suffix(')')) {
        for part in inner.split(',') {
            let part = part.trim();
            match part.split_once(':') {
                Some((n, t)) => ret.push((Some(n.trim().to_string()), PTy::parse(t).ok_or_else(|| format!("unknown return type '{}'", t.trim()))?)),
                None => ret.push((None, PTy::parse(part).ok_or_else(|| format!("unknown return type '{part}'"))?)),
            }
        }
    } else {
        ret.push((None, PTy::parse(rest).ok_or_else(|| format!("unknown return type '{rest}'"))?));
    }
    Ok((params, ret))
}

impl Catalog {
    pub fn embedded() -> &'static Catalog {
        static C: OnceLock<Catalog> = OnceLock::new();
        C.get_or_init(|| {
            // development override: read the catalog from a directory, so catalog entries can be tested without
            // rebuilding the compiler (tools/catalog_test.py sets this)
            if let Some(dir) = std::env::var_os("SCRUB_CATALOG_DIR") {
                if let Ok(c) = Catalog::load_dir(Path::new(&dir)) {
                    return c;
                }
            }
            let mut c = Catalog::default();
            for (name, text) in CATALOG_FILES {
                c.add_toml(name, text);
            }
            c.index();
            c
        })
    }

    pub fn load_dir(dir: &Path) -> Result<Catalog, String> {
        let mut files: Vec<_> = std::fs::read_dir(dir)
            .map_err(|e| format!("cannot read {}: {e}", dir.display()))?
            .flatten()
            .map(|e| e.path())
            .filter(|p| p.extension().map(|x| x == "toml").unwrap_or(false))
            .collect();
        files.sort();
        let mut c = Catalog::default();
        for p in files {
            let text = std::fs::read_to_string(&p).map_err(|e| format!("{}: {e}", p.display()))?;
            c.add_toml(&p.file_name().unwrap().to_string_lossy(), &text);
        }
        c.index();
        Ok(c)
    }

    fn add_toml(&mut self, file: &str, text: &str) {
        let doc: toml::value::Table = match text.parse::<toml::Table>() {
            Ok(t) => t,
            Err(e) => {
                self.errors.push(format!("{file}: {e}"));
                return;
            }
        };
        if let Some(arr) = doc.get("fn").and_then(|v| v.as_array()) {
            for t in arr.iter().filter_map(|v| v.as_table()) {
                let name = s(t, "name");
                let sig = s(t, "sig");
                let (params, ret) = match parse_sig(&sig) {
                    Ok(x) => x,
                    Err(e) => {
                        self.errors.push(format!("{file}: {name}: {e}"));
                        continue;
                    }
                };
                let kind = match s(t, "kind").as_str() {
                    "pure" => Kind::Pure,
                    "series" => Kind::Series,
                    "stream" => Kind::Stream,
                    k => {
                        self.errors.push(format!("{file}: {name}: bad kind '{k}'"));
                        continue;
                    }
                };
                let inputs = t.get("inputs").and_then(|v| v.as_integer()).unwrap_or(1).max(0) as usize;
                self.fns.push(FnEntry {
                    name,
                    aliases: sl(t, "aliases"),
                    category: s(t, "category"),
                    kind,
                    sig,
                    params,
                    ret,
                    cpp: s(t, "cpp"),
                    header: s(t, "header"),
                    inputs,
                    summary: s(t, "summary"),
                    formula: s(t, "formula"),
                    description: s(t, "description"),
                    keywords: sl(t, "keywords"),
                    example: s(t, "example"),
                    result: s(t, "result"),
                    see_also: sl(t, "see_also"),
                });
            }
        }
        if let Some(arr) = doc.get("const").and_then(|v| v.as_array()) {
            for t in arr.iter().filter_map(|v| v.as_table()) {
                let ty = PTy::parse(&s(t, "type")).unwrap_or(PTy::Float);
                self.consts.push(ConstEntry {
                    name: s(t, "name"),
                    aliases: sl(t, "aliases"),
                    category: s(t, "category"),
                    ty,
                    value: match t.get("value") {
                        Some(toml::Value::String(x)) => x.clone(),
                        Some(v) => v.to_string(),
                        None => String::new(),
                    },
                    cpp: s(t, "cpp"),
                    header: s(t, "header"),
                    unit: s(t, "unit"),
                    summary: s(t, "summary"),
                    keywords: sl(t, "keywords"),
                });
            }
        }
    }

    fn index(&mut self) {
        self.by_name.clear();
        self.const_by_name.clear();
        for (i, f) in self.fns.iter().enumerate() {
            self.by_name.entry(f.name.clone()).or_default().push(i);
            for a in &f.aliases {
                self.by_name.entry(a.clone()).or_default().push(i);
            }
        }
        for (i, c) in self.consts.iter().enumerate() {
            self.const_by_name.insert(c.name.clone(), i);
            for a in &c.aliases {
                self.const_by_name.insert(a.clone(), i);
            }
        }
    }

    /// Candidate overloads for a name (including aliases).
    pub fn lookup(&self, name: &str) -> &[usize] {
        self.by_name.get(name).map(|v| v.as_slice()).unwrap_or(&[])
    }
    pub fn constant(&self, name: &str) -> Option<&ConstEntry> {
        self.const_by_name.get(name).map(|&i| &self.consts[i])
    }
    pub fn names(&self) -> impl Iterator<Item = &String> {
        self.by_name.keys().chain(self.const_by_name.keys())
    }

    pub fn to_json(&self, pages: Vec<Json>) -> Json {
        let functions: Vec<Json> = self
            .fns
            .iter()
            .map(|f| {
                let ret_s = if f.ret.len() == 1 && f.ret[0].0.is_none() {
                    f.ret[0].1.name().to_string()
                } else {
                    format!("({})", f.ret.iter().map(|(n, t)| match n { Some(n) => format!("{n}: {}", t.name()), None => t.name().to_string() }).collect::<Vec<_>>().join(", "))
                };
                json!({
                    "name": f.name, "aliases": f.aliases, "category": f.category,
                    "kind": match f.kind { Kind::Pure => "pure", Kind::Series => "series", Kind::Stream => "stream" },
                    "sig": f.sig, "summary": f.summary, "formula": f.formula, "description": f.description,
                    "keywords": f.keywords, "example": f.example, "result": f.result, "see_also": f.see_also,
                    "params": f.params.iter().map(|p| json!({"name": p.name, "type": p.ty.name(), "default": p.default})).collect::<Vec<_>>(),
                    "returns": ret_s,
                })
            })
            .collect();
        let constants: Vec<Json> = self
            .consts
            .iter()
            .map(|c| json!({"name": c.name, "aliases": c.aliases, "category": c.category, "type": c.ty.name(), "value": c.value, "unit": c.unit, "summary": c.summary, "keywords": c.keywords}))
            .collect();
        let keywords: Vec<Json> = LANG_KEYWORDS
            .iter()
            .map(|(n, sum, syn, ex)| json!({"name": n, "summary": sum, "syntax": syn, "example": ex}))
            .collect();
        json!({"version": 1, "functions": functions, "constants": constants, "keywords": keywords, "pages": pages})
    }
}

/// Parse `docs/user/*.md` into `{id,title,path,headings}`.
pub fn pages_from_dir(dir: &Path) -> Vec<Json> {
    let mut out = Vec::new();
    let Ok(rd) = std::fs::read_dir(dir) else { return out };
    let mut files: Vec<_> = rd.flatten().map(|e| e.path()).filter(|p| p.extension().map(|x| x == "md").unwrap_or(false)).collect();
    files.sort();
    for p in files {
        let Ok(text) = std::fs::read_to_string(&p) else { continue };
        let mut title = String::new();
        let mut headings = Vec::new();
        let mut in_code = false;
        for line in text.lines() {
            if line.trim_start().starts_with("```") {
                in_code = !in_code;
                continue;
            }
            if in_code {
                continue;
            }
            if let Some(h) = line.strip_prefix("# ") {
                if title.is_empty() {
                    title = h.trim().to_string();
                }
            } else if let Some(h) = line.strip_prefix("## ").or_else(|| line.strip_prefix("### ")) {
                headings.push(h.trim().to_string());
            }
        }
        let stem = p.file_stem().unwrap().to_string_lossy().to_string();
        if title.is_empty() {
            title = stem.clone();
        }
        out.push(json!({"id": stem, "title": title, "path": p.display().to_string(), "headings": headings}));
    }
    out
}

/// `stdlib_dir` is the directory containing `math/*.toml` (and a sibling `../docs/user`). Falls back to the embedded catalog.
pub fn export_json(stdlib_dir: &Path) -> String {
    let math = stdlib_dir.join("math");
    let loaded;
    let cat: &Catalog = if math.is_dir() {
        match Catalog::load_dir(&math) {
            Ok(c) => {
                loaded = c;
                &loaded
            }
            Err(_) => Catalog::embedded(),
        }
    } else {
        Catalog::embedded()
    };
    let docs = stdlib_dir.parent().map(|p| p.join("docs").join("user")).unwrap_or_default();
    let v = cat.to_json(pages_from_dir(&docs));
    serde_json::to_string(&v).unwrap_or_else(|_| "{}".into())
}

/// Counts for the `catalog.export` response.
pub fn counts(stdlib_dir: &Path) -> (usize, usize) {
    let math = stdlib_dir.join("math");
    if math.is_dir() {
        if let Ok(c) = Catalog::load_dir(&math) {
            return (c.fns.len(), c.consts.len());
        }
    }
    let c = Catalog::embedded();
    (c.fns.len(), c.consts.len())
}

/// (name, summary, syntax, example) for hover/search of language keywords.
pub static LANG_KEYWORDS: &[(&str, &str, &str, &str)] = &[
    ("load", "Load a CSV or Parquet file as a table. With `roll \"rules\"` the path is a folder or pattern of futures contract files, stitched into one continuous series by the rules in rollover.toml.", "load \"file.csv\" as name [tz \"Zone\"] [using \"map.scrubmap\"] [roll \"rules\"] [book \"mbo\"];", "load \"nq_1m.parquet\" as nq;"),
    ("over", "The logic block: runs its body once per row of a table.", "over table [from e] [to e] [step e] ... end", "over nq from 50\n    say close;\nend"),
    ("jmp", "Move the cursor: the next iteration runs at the target row.", "jmp 500 | jmp +20 | jmp -5 | jmp to next <cond> | jmp to prev <cond>;", "jmp to next clock >= 13:00;"),
    ("skip", "End this iteration and go to the next row.", "skip;", "when volume == 0 then skip;"),
    ("stop", "Leave the innermost block or loop.", "stop;", "when close > 5000 then stop;"),
    ("branch", "Run logic at another row with its own cursor and return values; the main cursor does not move.", "[a, b =] branch at <index> [in table] ... [otherwise ...] end", "future = branch at idx + 60\n    give close;\notherwise\n    give nan;\nend"),
    ("walk", "Inside a branch: loop the branch cursor forward.", "walk [limit n] [step e] ... end", "walk limit 300\n    when high >= target then give \"win\", steps;\nend"),
    ("give", "Finish a branch and return values to the caller.", "give a[, b];", "give \"win\", steps;"),
    ("outer", "Reach the parent's row or variables from inside a branch.", "outer.name", "outer.wins += 1;"),
    ("when", "Conditional. `otherwise when` chains, `otherwise` is the else part.", "when cond ... [otherwise when cond ...] [otherwise ...] end", "when close > open\n    say \"up\";\notherwise\n    say \"down\";\nend"),
    ("otherwise", "The else part of `when`, or the fallback of a `branch`.", "otherwise", ""),
    ("repeat", "Run a block a fixed number of times.", "repeat n times ... end", "repeat 3 times\n    say \"hi\";\nend"),
    ("while", "Run a block while a condition holds.", "while cond ... end", "while x < 10\n    x += 1;\nend"),
    ("for", "Iterate over a list, a column or the rows of a table.", "for each x in list ... end", "for each p in trades.pnl\n    total += p;\nend"),
    ("record", "Append a row to a results table (created on first use).", "record table: field, field = expr;", "record trades: time, entry = close, held;"),
    ("define", "Define a function. Parameter types are inferred per call.", "define name(params) [gives type] ... give expr ... end", "define rr(entry, cutoff, target) gives float\n    give (target - entry) / (entry - cutoff);\nend"),
    ("say", "Print a line of text; {expr} interpolates.", "say \"text {expr}\";", "say \"close is {close}\";"),
    ("show", "Print a value with its name; tables become a grid.", "show expr;", "show trades;"),
    ("debug", "Print only when debug is on.", "debug \"text\";", "debug \"idx={idx}\";"),
    ("plot", "Draw a chart of a table with a chart type (any .chart file).", "plot type table [using a, b] [from i to j] [with option: value];", "plot candles nq from 1000 to 1400;"),
    ("chart", "Group several plots as layers of one chart.", "chart \"title\" ... end", "chart \"Breakouts\"\n    plot candles nq;\n    plot dots trades using time, entry;\nend"),
    ("save", "Write a table to .csv or .parquet.", "save table \"file\";", "save trades \"trades.parquet\";"),
    ("use", "Import a Python file or module.", "use python \"file.py\" as alias;", "use python \"helpers.py\" as helpers;"),
    ("where", "Filter the rows of a table.", "table where condition", "wins = trades where pnl > 0;"),
    ("sort", "Sort a table.", "sort table by col [desc], col2", "sort trades by pnl desc;"),
    ("summarize", "Group and aggregate a table.", "summarize table [by k]: name = agg(), ...", "summarize trades by outcome: n = count(), avg = mean(pnl);"),
    ("join", "Join two tables on key columns.", "join a with b on key [left]", "join trades with days on day;"),
    ("select", "Choose or compute columns.", "select table: a, b = expr", "select trades: time, pnl;"),
    ("describe", "Summary statistics of every column.", "describe table", "show describe(trades);"),
    ("at", "Read a value at another row.", "expr at index", "close at idx + 5"),
    ("ago", "Read a value from earlier rows.", "expr n ago", "close 1 ago"),
    ("crosses", "True on the row where a crosses above or below b.", "a crosses above|below b", "close crosses above avg(close, 50)"),
    ("between", "Inclusive range test.", "x is between a and b", "clock is between 12:00 and 13:00"),
    ("as", "Convert a type or format an interpolated value.", "x as int | {x as percent}", "{win_rate as percent}"),
];
