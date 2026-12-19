//! `scrub.toml` loading/merging/saving, themes, keybindings, snippets (FORMATS sections 1, 2, 6).

use crate::paths;
use crate::util::{absolute, parse_duration_secs, parse_size, path_str, table_to_json, write_atomic};
use serde_json::{Value as Json, json};
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Optimize {
    Fast,
    Max,
}

impl Optimize {
    pub fn parse(s: &str) -> Option<Self> {
        match s.trim().to_ascii_lowercase().as_str() {
            "fast" | "o1" => Some(Optimize::Fast),
            "max" | "o3" => Some(Optimize::Max),
            _ => None,
        }
    }
    pub fn as_str(&self) -> &'static str {
        match self {
            Optimize::Fast => "fast",
            Optimize::Max => "max",
        }
    }
}

#[derive(Clone, Debug)]
pub struct RunCfg {
    pub optimize: Optimize,
    pub debug: bool,
    pub max_branch_depth: u64,
    pub max_jumps: u64,
    /// "file": relative paths resolve against the script's directory; "project": against the project dir
    pub cwd_project: bool,
    /// bytes; 0 = unlimited
    pub memory_limit: u64,
    pub timeout_secs: Option<f64>,
}

#[derive(Clone, Debug)]
pub struct CacheCfg {
    pub enabled: bool,
    pub dir: Option<PathBuf>,
    pub max_size: u64,
    pub compile: bool,
    pub data: bool,
    pub results: bool,
}

#[derive(Clone, Debug)]
pub struct TerminalCfg {
    pub shell: String,
    pub args: Vec<String>,
}

#[derive(Clone, Debug)]
pub struct PythonCfg {
    pub exe: String,
    pub paths: Vec<String>,
    pub tables_as: String,
}

#[derive(Clone, Debug)]
pub struct ToolchainCfg {
    pub cxx: String,
    pub zig_version: String,
}

#[derive(Clone, Debug)]
pub struct Config {
    pub run: RunCfg,
    pub cache: CacheCfg,
    pub terminal: TerminalCfg,
    pub python: PythonCfg,
    pub toolchain: ToolchainCfg,
}

pub const DEFAULT_ZIG_VERSION: &str = "0.17.1";

impl Default for Config {
    fn default() -> Self {
        Config {
            run: RunCfg {
                optimize: Optimize::Fast,
                debug: false,
                max_branch_depth: 8,
                max_jumps: 100_000_000,
                cwd_project: false,
                memory_limit: 4 << 30,
                timeout_secs: None,
            },
            cache: CacheCfg { enabled: true, dir: None, max_size: 10 << 30, compile: true, data: true, results: true },
            terminal: TerminalCfg { shell: "auto".into(), args: vec![] },
            python: PythonCfg { exe: "auto".into(), paths: vec![], tables_as: "dict".into() },
            toolchain: ToolchainCfg { cxx: "auto".into(), zig_version: DEFAULT_ZIG_VERSION.into() },
        }
    }
}

#[derive(Clone, Debug)]
pub struct CfgError {
    pub file: String,
    pub message: String,
}

pub struct Loaded {
    /// merged global + project table (what `config.load` returns)
    pub table: toml::Table,
    pub cfg: Config,
    pub errors: Vec<CfgError>,
    pub project_dir: Option<PathBuf>,
}

/// project values win; tables merge recursively, everything else is replaced
pub fn merge_tables(base: &mut toml::Table, over: toml::Table) {
    for (k, v) in over {
        match (base.get_mut(&k), v) {
            (Some(toml::Value::Table(b)), toml::Value::Table(o)) => merge_tables(b, o),
            (_, v) => {
                base.insert(k, v);
            }
        }
    }
}

fn read_toml(path: &Path, errors: &mut Vec<CfgError>) -> Option<toml::Table> {
    let text = match std::fs::read_to_string(path) {
        Ok(t) => t,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return None,
        Err(e) => {
            errors.push(CfgError { file: path_str(path), message: e.to_string() });
            return None;
        }
    };
    match text.trim_start_matches('\u{feff}').parse::<toml::Table>() {
        Ok(t) => Some(t),
        Err(e) => {
            errors.push(CfgError { file: path_str(path), message: e.to_string() });
            None
        }
    }
}

pub fn global_toml() -> PathBuf {
    paths::config_dir().join("scrub.toml")
}

pub fn load(project_dir: Option<&Path>) -> Loaded {
    let mut errors = Vec::new();
    let mut table = read_toml(&global_toml(), &mut errors).unwrap_or_default();
    let project_dir = project_dir.map(absolute);
    if let Some(pd) = &project_dir {
        let ptoml = pd.join("scrub.toml");
        if absolute(&ptoml) != absolute(&global_toml()) {
            if let Some(p) = read_toml(&ptoml, &mut errors) {
                merge_tables(&mut table, p);
            }
        }
    }
    let cfg = build_config(&table, &mut errors);
    Loaded { table, cfg, errors, project_dir }
}

fn get<'a>(t: &'a toml::Table, path: &str) -> Option<&'a toml::Value> {
    let mut cur: Option<&toml::Value> = None;
    let mut tab = Some(t);
    for part in path.split('.') {
        let v = tab?.get(part)?;
        cur = Some(v);
        tab = v.as_table();
    }
    cur
}

fn get_str(t: &toml::Table, path: &str) -> Option<String> {
    get(t, path).and_then(|v| v.as_str()).map(|s| s.to_string())
}

fn get_bool(t: &toml::Table, path: &str) -> Option<bool> {
    get(t, path).and_then(|v| v.as_bool())
}

fn get_u64(t: &toml::Table, path: &str) -> Option<u64> {
    get(t, path).and_then(|v| v.as_integer()).and_then(|i| u64::try_from(i).ok())
}

fn get_size(t: &toml::Table, path: &str, errors: &mut Vec<CfgError>) -> Option<u64> {
    match get(t, path)? {
        toml::Value::Integer(i) => u64::try_from(*i).ok(),
        toml::Value::String(s) => {
            let l = s.trim().to_ascii_lowercase();
            if l == "unlimited" || l == "none" || l == "off" {
                return Some(0);
            }
            let r = parse_size(s);
            if r.is_none() {
                errors.push(CfgError { file: "scrub.toml".into(), message: format!("{path}: cannot parse size '{s}'") });
            }
            r
        }
        _ => None,
    }
}

fn get_strs(t: &toml::Table, path: &str) -> Option<Vec<String>> {
    get(t, path).and_then(|v| v.as_array()).map(|a| a.iter().filter_map(|x| x.as_str().map(String::from)).collect())
}

pub fn build_config(t: &toml::Table, errors: &mut Vec<CfgError>) -> Config {
    let mut c = Config::default();
    if let Some(s) = get_str(t, "run.optimize") {
        match Optimize::parse(&s) {
            Some(o) => c.run.optimize = o,
            None => errors.push(CfgError { file: "scrub.toml".into(), message: format!("run.optimize: expected fast|max, got '{s}'") }),
        }
    }
    if let Some(v) = get_bool(t, "run.debug") {
        c.run.debug = v;
    }
    if let Some(v) = get_u64(t, "run.max_branch_depth") {
        c.run.max_branch_depth = v;
    }
    if let Some(v) = get_u64(t, "run.max_jumps") {
        c.run.max_jumps = v;
    }
    if let Some(s) = get_str(t, "run.cwd") {
        c.run.cwd_project = s.eq_ignore_ascii_case("project");
    }
    if let Some(v) = get_size(t, "run.memory_limit", errors) {
        c.run.memory_limit = v;
    }
    match get(t, "run.timeout") {
        Some(toml::Value::Integer(i)) if *i > 0 => c.run.timeout_secs = Some(*i as f64),
        Some(toml::Value::Float(f)) if *f > 0.0 => c.run.timeout_secs = Some(*f),
        Some(toml::Value::String(s)) => c.run.timeout_secs = parse_duration_secs(s).filter(|x| *x > 0.0),
        _ => {}
    }
    if let Some(v) = get_bool(t, "cache.enabled") {
        c.cache.enabled = v;
    }
    if let Some(s) = get_str(t, "cache.dir") {
        if !s.is_empty() && !s.eq_ignore_ascii_case("auto") {
            c.cache.dir = Some(absolute(Path::new(&s)));
        }
    }
    if let Some(v) = get_size(t, "cache.max_size", errors) {
        c.cache.max_size = v;
    }
    for (key, slot) in [("cache.compile", &mut c.cache.compile), ("cache.data", &mut c.cache.data), ("cache.results", &mut c.cache.results)] {
        if let Some(v) = get_bool(t, key) {
            *slot = v;
        }
    }
    if let Some(s) = get_str(t, "terminal.shell") {
        c.terminal.shell = s;
    }
    if let Some(a) = get_strs(t, "terminal.args") {
        c.terminal.args = a;
    }
    if let Some(s) = get_str(t, "python.exe") {
        c.python.exe = s;
    }
    if let Some(a) = get_strs(t, "python.paths") {
        c.python.paths = a;
    }
    if let Some(s) = get_str(t, "python.tables_as") {
        c.python.tables_as = s;
    }
    if let Some(s) = get_str(t, "toolchain.cxx") {
        c.toolchain.cxx = s;
    }
    if let Some(s) = get_str(t, "toolchain.zig_version") {
        c.toolchain.zig_version = s;
    }
    apply_env(&mut c);
    c
}

/// Environment overrides (win over files): SCRUB_OPTIMIZE, SCRUB_MEMORY_LIMIT, SCRUB_CACHE_DIR, SCRUB_CXX is handled
/// by the toolchain detector (it has its own place in the detection order), SCRUB_PYTHON by the python resolver.
fn apply_env(c: &mut Config) {
    if let Ok(v) = std::env::var("SCRUB_OPTIMIZE") {
        if let Some(o) = Optimize::parse(&v) {
            c.run.optimize = o;
        }
    }
    if let Ok(v) = std::env::var("SCRUB_MEMORY_LIMIT") {
        if let Some(b) = parse_size(&v) {
            c.run.memory_limit = b;
        }
    }
    if let Some(d) = std::env::var_os("SCRUB_CACHE_DIR") {
        if !d.is_empty() {
            c.cache.dir = Some(absolute(Path::new(&d)));
        }
    }
}

impl Config {
    pub fn cache_dir(&self) -> PathBuf {
        self.cache.dir.clone().unwrap_or_else(paths::default_cache_dir)
    }
}

// ---------------------------------------------------------------------------------------------------------------
// themes / keybindings / snippets

/// Normalizes the one-line `a = 1  b = 2` style FORMATS.md uses in its theme sample into valid TOML. Only used as a
/// fallback when strict parsing fails.
fn lenient_toml(text: &str) -> String {
    let re = regex::Regex::new(r#"(?P<v>"[^"\n]*"|'[^'\n]*'|-?[0-9][0-9._]*|true|false|\[[^\]\n]*\])[ \t]{1,}(?P<k>[A-Za-z_][A-Za-z0-9_\-]*[ \t]*=)"#).unwrap();
    let mut out = String::new();
    for line in text.lines() {
        let t = line.trim_start();
        if t.starts_with('#') || t.starts_with('[') {
            out.push_str(line);
        } else {
            // two passes cover chains of 3+ pairs on one line
            let mut cur = line.to_string();
            for _ in 0..4 {
                let next = re.replace_all(&cur, "$v\n$k").into_owned();
                if next == cur {
                    break;
                }
                cur = next;
            }
            out.push_str(&cur);
        }
        out.push('\n');
    }
    out
}

fn parse_toml_lenient(text: &str) -> Result<toml::Table, String> {
    let text = text.trim_start_matches('\u{feff}');
    match text.parse::<toml::Table>() {
        Ok(t) => Ok(t),
        Err(e) => lenient_toml(text).parse::<toml::Table>().map_err(|_| e.to_string()),
    }
}

/// `multi`: themes.toml (every top-level table is a theme). Otherwise a `*.theme` file: one theme.
pub fn parse_themes(text: &str, stem: &str, multi: bool) -> Result<Vec<(String, toml::Table)>, String> {
    let root = parse_toml_lenient(text)?;
    if multi {
        return Ok(root.into_iter().filter_map(|(k, v)| v.as_table().cloned().map(|t| (k, t))).collect());
    }
    // `[stem] ...` form
    if let Some(toml::Value::Table(t)) = root.get(stem) {
        return Ok(vec![(stem.to_string(), t.clone())]);
    }
    let flat = ["base", "ui", "syntax", "chart"].iter().any(|k| root.contains_key(*k));
    if flat {
        let name = root.get("name").and_then(|v| v.as_str()).unwrap_or(stem).to_string();
        let mut t = root.clone();
        t.remove("name");
        return Ok(vec![(name, t)]);
    }
    let tables: Vec<_> = root.iter().filter_map(|(k, v)| v.as_table().map(|t| (k.clone(), t.clone()))).collect();
    if tables.len() == 1 {
        let (k, t) = tables.into_iter().next().unwrap();
        let name = t.get("name").and_then(|v| v.as_str()).map(String::from).unwrap_or(k);
        return Ok(vec![(name, t)]);
    }
    Err("theme file has no base/ui/syntax/chart tables".into())
}

fn theme_json(t: &toml::Table, source: &Path) -> Json {
    let mut m = match table_to_json(t) {
        Json::Object(m) => m,
        _ => serde_json::Map::new(),
    };
    m.entry("base").or_insert(json!("dark"));
    for k in ["ui", "syntax", "chart"] {
        m.entry(k).or_insert(json!({}));
    }
    m.insert("source".into(), json!(path_str(source)));
    Json::Object(m)
}

pub fn load_themes(home: Option<&Path>, project_dir: Option<&Path>, errors: &mut Vec<CfgError>) -> serde_json::Map<String, Json> {
    let mut out = serde_json::Map::new();
    // (themes dir, themes.toml next to it), lowest precedence first: built-in, global, project
    let mut sources: Vec<(PathBuf, Option<PathBuf>)> = vec![];
    if let Some(h) = home {
        sources.push((h.join("stdlib").join("themes"), None));
    }
    sources.push((paths::config_dir().join("themes"), Some(paths::config_dir().join("themes.toml"))));
    if let Some(p) = project_dir {
        sources.push((p.join("themes"), Some(p.join("themes.toml"))));
    }
    for (dir, toml_path) in sources {
        if let Some(tp) = toml_path {
            if let Ok(text) = std::fs::read_to_string(&tp) {
                match parse_themes(&text, "", true) {
                    Ok(list) => {
                        for (name, t) in list {
                            out.insert(name, theme_json(&t, &tp));
                        }
                    }
                    Err(e) => errors.push(CfgError { file: path_str(&tp), message: e }),
                }
            }
        }
        let Ok(rd) = std::fs::read_dir(&dir) else { continue };
        let mut files: Vec<PathBuf> =
            rd.flatten().map(|e| e.path()).filter(|p| p.extension().is_some_and(|e| e.eq_ignore_ascii_case("theme"))).collect();
        files.sort();
        for f in files {
            let stem = f.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
            match std::fs::read_to_string(&f) {
                Ok(text) => match parse_themes(&text, &stem, false) {
                    Ok(list) => {
                        for (name, t) in list {
                            out.insert(name, theme_json(&t, &f));
                        }
                    }
                    Err(e) => errors.push(CfgError { file: path_str(&f), message: e }),
                },
                Err(e) => errors.push(CfgError { file: path_str(&f), message: e.to_string() }),
            }
        }
    }
    out
}

/// keybindings.toml: `[[keybinding]]`-style arrays of `{key, command, when?}` (any of the array names below), and/or a
/// `[keys]`/`[keybindings]` table mapping `"ctrl+k" = "command"` (value a string or `{command, when}`).
pub fn parse_keybindings(text: &str) -> Result<Vec<Json>, String> {
    let root = parse_toml_lenient(text)?;
    let mut out = Vec::new();
    let mut push_entry = |key: Option<&str>, v: &toml::Value| match v {
        toml::Value::String(cmd) => {
            if let Some(k) = key {
                out.push(json!({"key": k, "command": cmd}));
            }
        }
        toml::Value::Table(t) => {
            let mut m = match table_to_json(t) {
                Json::Object(m) => m,
                _ => return,
            };
            if let Some(k) = key {
                m.entry("key").or_insert(json!(k));
            }
            if m.contains_key("key") && m.contains_key("command") {
                out.push(Json::Object(m));
            }
        }
        _ => {}
    };
    for (name, v) in &root {
        match (name.as_str(), v) {
            ("keybinding" | "keybindings" | "bind" | "bindings" | "key" | "keys", toml::Value::Array(a)) => {
                for e in a {
                    push_entry(None, e);
                }
            }
            ("keybinding" | "keybindings" | "bind" | "bindings" | "key" | "keys", toml::Value::Table(t)) => {
                for (k, e) in t {
                    push_entry(Some(k), e);
                }
            }
            _ => {}
        }
    }
    Ok(out)
}

pub struct ConfigFiles {
    pub global_toml: PathBuf,
    pub themes_toml: PathBuf,
    pub keybindings: PathBuf,
    pub snippets: PathBuf,
    pub charts_dirs: Vec<PathBuf>,
    pub themes_dirs: Vec<PathBuf>,
}

pub fn config_files(project_dir: Option<&Path>) -> ConfigFiles {
    let cd = paths::config_dir();
    let mut charts = vec![cd.join("charts")];
    let mut themes = vec![cd.join("themes")];
    if let Some(p) = project_dir {
        charts.push(p.join("charts"));
        themes.push(p.join("themes"));
    }
    ConfigFiles {
        global_toml: cd.join("scrub.toml"),
        themes_toml: cd.join("themes.toml"),
        keybindings: cd.join("keybindings.toml"),
        snippets: cd.join("snippets.toml"),
        charts_dirs: charts,
        themes_dirs: themes,
    }
}

/// Everything `config.load` returns.
pub fn load_all(project_dir: Option<&Path>) -> Json {
    let home = paths::find_home();
    let mut l = load(project_dir);
    let files = config_files(l.project_dir.as_deref());
    let themes = load_themes(home.as_deref(), l.project_dir.as_deref(), &mut l.errors);
    let mut keybindings = Vec::new();
    let mut kb_paths = vec![files.keybindings.clone()];
    if let Some(p) = &l.project_dir {
        kb_paths.push(p.join("keybindings.toml"));
    }
    // built-in defaults are the app's job; files here only add/override (later entries win on the app side)
    for kp in kb_paths {
        if let Ok(text) = std::fs::read_to_string(&kp) {
            match parse_keybindings(&text) {
                Ok(mut v) => keybindings.append(&mut v),
                Err(e) => l.errors.push(CfgError { file: path_str(&kp), message: e }),
            }
        }
    }
    let mut snippets = serde_json::Map::new();
    let mut sp = vec![files.snippets.clone()];
    if let Some(p) = &l.project_dir {
        sp.push(p.join("snippets.toml"));
    }
    for s in sp {
        if let Ok(text) = std::fs::read_to_string(&s) {
            match parse_toml_lenient(&text) {
                Ok(t) => {
                    if let Json::Object(m) = table_to_json(&t) {
                        for (k, v) in m {
                            snippets.insert(k, v);
                        }
                    }
                }
                Err(e) => l.errors.push(CfgError { file: path_str(&s), message: e }),
            }
        }
    }
    let mut themes_dirs: Vec<String> = files.themes_dirs.iter().map(|p| path_str(p)).collect();
    if let Some(h) = &home {
        themes_dirs.insert(0, path_str(&h.join("stdlib").join("themes")));
    }
    let mut charts_dirs: Vec<String> = files.charts_dirs.iter().map(|p| path_str(p)).collect();
    if let Some(h) = &home {
        charts_dirs.insert(0, path_str(&h.join("stdlib").join("charts")));
    }
    json!({
        "config": table_to_json(&l.table),
        "themes": themes,
        "keybindings": keybindings,
        "snippets": snippets,
        "files": {
            "globalToml": path_str(&files.global_toml),
            "themesToml": path_str(&files.themes_toml),
            "keybindings": path_str(&files.keybindings),
            "snippets": path_str(&files.snippets),
            "chartsDirs": charts_dirs,
            "themesDirs": themes_dirs,
        },
        "errors": l.errors.iter().map(|e| json!({"file": e.file, "message": e.message})).collect::<Vec<_>>(),
    })
}

// ---------------------------------------------------------------------------------------------------------------
// config.save: deep merge a JSON patch into a TOML file, preserving comments and layout

fn json_scalar(v: &Json) -> Option<toml_edit::Value> {
    use toml_edit::Value;
    Some(match v {
        Json::Null => return None,
        Json::Bool(b) => Value::from(*b),
        Json::Number(n) => {
            if let Some(i) = n.as_i64() {
                Value::from(i)
            } else {
                Value::from(n.as_f64()?)
            }
        }
        Json::String(s) => Value::from(s.as_str()),
        Json::Array(a) => {
            let mut arr = toml_edit::Array::new();
            for e in a {
                if let Some(x) = json_scalar(e) {
                    arr.push(x);
                }
            }
            Value::Array(arr)
        }
        Json::Object(m) => {
            let mut t = toml_edit::InlineTable::new();
            for (k, e) in m {
                if let Some(x) = json_scalar(e) {
                    t.insert(k, x);
                }
            }
            Value::InlineTable(t)
        }
    })
}

fn new_table_from(m: &serde_json::Map<String, Json>) -> toml_edit::Table {
    let mut t = toml_edit::Table::new();
    merge_json_into(&mut t, m);
    if t.iter().all(|(_, v)| v.is_table()) {
        t.set_implicit(true);
    }
    t
}

pub fn merge_json_into(tbl: &mut toml_edit::Table, patch: &serde_json::Map<String, Json>) {
    use toml_edit::Item;
    for (k, v) in patch {
        match v {
            Json::Null => {
                tbl.remove(k);
            }
            Json::Object(m) => match tbl.get_mut(k) {
                Some(Item::Table(t)) => merge_json_into(t, m),
                Some(Item::Value(toml_edit::Value::InlineTable(it))) => {
                    let mut t = it.clone().into_table();
                    merge_json_into(&mut t, m);
                    tbl.insert(k, Item::Table(t));
                }
                _ => {
                    tbl.insert(k, Item::Table(new_table_from(m)));
                }
            },
            other => {
                let Some(newv) = json_scalar(other) else { continue };
                if let Some(Item::Value(old)) = tbl.get_mut(k) {
                    let decor = old.decor().clone(); // keep the trailing `# comment`
                    *old = newv;
                    *old.decor_mut() = decor;
                } else {
                    tbl.insert(k, Item::Value(newv));
                }
            }
        }
    }
}

pub fn save_patch(path: &Path, patch: &Json) -> Result<(), String> {
    let Json::Object(pm) = patch else { return Err("patch must be an object".into()) };
    let text = match std::fs::read_to_string(path) {
        Ok(t) => t,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => String::new(),
        Err(e) => return Err(format!("{}: {e}", path.display())),
    };
    let mut doc: toml_edit::DocumentMut = text.parse().map_err(|e| format!("{}: {e}", path.display()))?;
    merge_json_into(doc.as_table_mut(), pm);
    write_atomic(path, doc.to_string().as_bytes()).map_err(|e| format!("{}: {e}", path.display()))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tbl(s: &str) -> toml::Table {
        s.parse().unwrap()
    }

    #[test]
    fn merge_is_deep_and_project_wins() {
        let mut g = tbl("[run]\noptimize='fast'\ndebug=false\n[ui]\ntheme='a'");
        merge_tables(&mut g, tbl("[run]\noptimize='max'\n[cache]\nenabled=false"));
        assert_eq!(get_str(&g, "run.optimize").unwrap(), "max");
        assert_eq!(get_bool(&g, "run.debug"), Some(false));
        assert_eq!(get_str(&g, "ui.theme").unwrap(), "a");
        assert_eq!(get_bool(&g, "cache.enabled"), Some(false));
    }

    #[test]
    fn typed_config_defaults_and_values() {
        let mut errs = vec![];
        let c = build_config(&tbl(""), &mut errs);
        assert_eq!(c.run.memory_limit, 4 << 30);
        assert_eq!(c.cache.max_size, 10 << 30);
        assert!(c.cache.results && c.cache.compile && c.cache.data);
        assert_eq!(c.toolchain.zig_version, "0.17.1");
        let t = tbl("[run]\noptimize='max'\nmax_jumps=1_000\nmemory_limit='1 GB'\ntimeout='2 min'\ncwd='project'\n[cache]\nmax_size='500 MB'\nresults=false\n[python]\npaths=['a','b']\n[toolchain]\ncxx='clang'");
        let c = build_config(&t, &mut errs);
        assert_eq!(c.run.optimize, Optimize::Max);
        assert_eq!(c.run.max_jumps, 1000);
        assert_eq!(c.run.memory_limit, 1 << 30);
        assert_eq!(c.run.timeout_secs, Some(120.0));
        assert!(c.run.cwd_project);
        assert_eq!(c.cache.max_size, 500 << 20);
        assert!(!c.cache.results);
        assert_eq!(c.python.paths, vec!["a", "b"]);
        assert_eq!(c.toolchain.cxx, "clang");
        assert!(errs.is_empty(), "{errs:?}");
        let t = tbl("[run]\noptimize='turbo'");
        let _ = build_config(&t, &mut errs);
        assert_eq!(errs.len(), 1);
    }

    #[test]
    fn theme_tables_flat_and_lenient() {
        // FORMATS.md style, several keys on one line: not strict TOML, accepted through the lenient fallback
        let text = "[midnight]\nbase = \"dark\"\n[midnight.ui]\nbackground = \"#0b0e14\"  foreground = \"#c8d3e6\"  sidebar = \"#0f131a\"\n[midnight.syntax]\nkeyword = \"#c792ea\"  number = \"#f78c6c\"\n[midnight.chart]\nup = \"#26a69a\"  series = [\"#7aa2f7\", \"#f78c6c\"]\n";
        let l = parse_themes(text, "", true).unwrap();
        assert_eq!(l.len(), 1);
        assert_eq!(l[0].0, "midnight");
        let j = theme_json(&l[0].1, Path::new("x.toml"));
        assert_eq!(j["ui"]["foreground"], "#c8d3e6");
        assert_eq!(j["ui"]["sidebar"], "#0f131a");
        assert_eq!(j["syntax"]["number"], "#f78c6c");
        assert_eq!(j["chart"]["series"][1], "#f78c6c");
        assert_eq!(j["base"], "dark");
    }

    #[test]
    fn theme_file_forms() {
        let stem_form = parse_themes("[neon]\nbase='dark'\n[neon.ui]\naccent='#f0f'", "neon", false).unwrap();
        assert_eq!(stem_form[0].0, "neon");
        let flat = parse_themes("name='Paper'\nbase='light'\n[ui]\nbackground='#fff'", "paper", false).unwrap();
        assert_eq!(flat[0].0, "Paper");
        assert_eq!(flat[0].1.get("base").unwrap().as_str(), Some("light"));
        let single = parse_themes("[solar]\nbase='light'", "other", false).unwrap();
        assert_eq!(single[0].0, "solar");
        assert!(parse_themes("x = 1", "x", false).is_err());
        let j = theme_json(&flat[0].1, Path::new("p.theme"));
        assert_eq!(j["syntax"], json!({}));
        assert_eq!(j["source"], "p.theme");
    }

    #[test]
    fn keybinding_forms() {
        let a = parse_keybindings("[[keybinding]]\nkey='ctrl+k'\ncommand='run'\nwhen='editor'\n[[keybinding]]\nkey='f5'\ncommand='go'").unwrap();
        assert_eq!(a.len(), 2);
        assert_eq!(a[0]["when"], "editor");
        let b = parse_keybindings("[keys]\n\"ctrl+r\" = \"run\"\n\"ctrl+s\" = { command = \"save\", when = \"dirty\" }").unwrap();
        assert_eq!(b.len(), 2);
        assert!(b.iter().any(|x| x["key"] == "ctrl+s" && x["command"] == "save" && x["when"] == "dirty"));
    }

    #[test]
    fn save_patch_preserves_comments_and_round_trips() {
        let dir = tempfile::tempdir().unwrap();
        let p = dir.path().join("scrub.toml");
        std::fs::write(&p, "# my settings\n[ui]\ntheme = \"a\"   # current theme\nfont_size = 14\n\n[run]\noptimize = \"fast\"\n").unwrap();
        save_patch(&p, &json!({"ui": {"theme": "midnight"}, "cache": {"max_size": "5 GB"}, "run": {"debug": true}, "x": {"y": {"z": 1}}})).unwrap();
        let t = std::fs::read_to_string(&p).unwrap();
        assert!(t.contains("# my settings"), "{t}");
        assert!(t.contains("# current theme"), "{t}");
        assert!(t.contains("font_size = 14"), "{t}");
        let parsed: toml::Table = t.parse().unwrap();
        assert_eq!(get_str(&parsed, "ui.theme").unwrap(), "midnight");
        assert_eq!(get_str(&parsed, "cache.max_size").unwrap(), "5 GB");
        assert_eq!(get_bool(&parsed, "run.debug"), Some(true));
        assert_eq!(get_str(&parsed, "run.optimize").unwrap(), "fast");
        assert_eq!(get(&parsed, "x.y.z").unwrap().as_integer(), Some(1));
        // null removes a key
        save_patch(&p, &json!({"ui": {"font_size": null}})).unwrap();
        let t2 = std::fs::read_to_string(&p).unwrap();
        assert!(!t2.contains("font_size"), "{t2}");
        // creates the file
        let q = dir.path().join("sub").join("new.toml");
        save_patch(&q, &json!({"terminal": {"shell": "auto", "args": ["-l"]}})).unwrap();
        let parsed: toml::Table = std::fs::read_to_string(&q).unwrap().parse().unwrap();
        assert_eq!(get_strs(&parsed, "terminal.args").unwrap(), vec!["-l"]);
        assert!(save_patch(&q, &json!([1])).is_err());
    }
}
