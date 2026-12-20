//! Public compile API consumed by scrub-driver. Implemented by sema.rs + codegen.rs (orchestrator).
//! The driver codes against these types; function bodies may be `todo!()`-free stubs until the compiler lands.

use serde::{Deserialize, Serialize};
use std::collections::BTreeMap;

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Severity {
    Error,
    Warning,
    Info,
}

/// Matches `Diag` in docs/PROTOCOL.md (1-based, UTF-16 columns).
#[derive(Clone, Debug, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Diagnostic {
    pub line: u32,
    pub col: u32,
    pub end_line: u32,
    pub end_col: u32,
    pub severity: Severity,
    pub code: String,
    pub message: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub hint: Option<String>,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mode {
    /// whole program, runs top to bottom
    Script,
    /// one notebook cell; globals come from / go to the session
    Cell,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct ColumnSchema {
    pub name: String,
    /// "f64" "f32" "i64" "i32" "bool" "time" "text"
    pub dtype: String,
}

#[derive(Clone, Debug, Default, Serialize, Deserialize)]
pub struct DatasetSchema {
    pub columns: Vec<ColumnSchema>,
    pub primary_time: Option<String>,
    pub rows: Option<u64>,
}

/// One parameter of a Python function as described by `scrub_worker.py --describe`.
#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct PyParam {
    pub name: String,
    /// Scrub type text: "int", "float", "bool", "text", "list of float", "table", "any", ...
    #[serde(rename = "type")]
    pub ty: String,
    pub default: Option<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct PyFunc {
    pub name: String,
    pub params: Vec<PyParam>,
    /// Scrub type text or "(float,int)" for tuples
    pub returns: String,
}

/// Supplied by the driver: everything the compiler needs from the outside world.
pub trait Resolver {
    /// Schema of the dataset at `path` (already resolved by the driver relative to the file/project) with the mapping applied.
    /// `roll` names a rule set of rollover.toml: `path` is then a folder or a pattern like `data/NQ*.parquet` of contract files.
    fn dataset_schema(&self, path: &str, using: Option<&str>, tz: Option<&str>, roll: Option<&str>, book: Option<&str>) -> Result<DatasetSchema, String>;
    /// Describe python callables of a file (`is_module == false`) or installed module.
    fn python_describe(&self, target: &str, is_module: bool) -> Result<Vec<PyFunc>, String>;
    /// Columns a chart type requires (from its `takes` line); `None` if the type does not exist.
    fn chart_takes(&self, chart_type: &str) -> Option<Vec<String>>;
    /// Roles the chart type draws when a column fills them (`optional` lines of its `.chart` file).
    fn chart_optional(&self, _chart_type: &str) -> Vec<String> {
        Vec::new()
    }
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct DatasetUse {
    pub alias: String,
    /// path as written in the source (the driver resolves it)
    pub path: String,
    pub using: Option<String>,
    pub tz: Option<String>,
    /// rollover rule set (`load ... roll "nq"`)
    #[serde(default)]
    pub roll: Option<String>,
    /// order-book loader rule set (`load ... book "mbo"`): tick prices built from market-by-order data
    #[serde(default)]
    pub book: Option<String>,
    /// columns the program touches (for projection pushdown); empty = all
    pub columns: Vec<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct PythonUse {
    pub alias: String,
    pub target: String,
    pub is_module: bool,
}

/// Globals that survive between notebook cells. Persisted by the driver as `symbols.json`.
#[derive(Clone, Debug, Default, Serialize, Deserialize)]
pub struct SessionSymbols {
    /// variable name -> Scrub type text ("int", "float", "list of float", "table", "any", ...)
    pub vars: BTreeMap<String, String>,
    /// table name -> columns (name, dtype text)
    pub tables: BTreeMap<String, Vec<ColumnSchema>>,
    /// dataset alias -> usage (path/using/tz) and schema
    pub datasets: BTreeMap<String, (DatasetUse, DatasetSchema)>,
    /// python alias -> target
    pub python: BTreeMap<String, PythonUse>,
    /// accumulated `define` source, replayed at the top of every later cell
    pub defs: String,
}

pub struct CompileRequest<'a> {
    pub source: &'a str,
    /// name shown in `#line` directives and diagnostics (e.g. the .scrub path)
    pub file_name: &'a str,
    pub mode: Mode,
    pub session: Option<&'a SessionSymbols>,
    pub resolver: &'a dyn Resolver,
    pub debug: bool,
}

#[derive(Clone, Debug, Default)]
pub struct CompileOutput {
    /// complete C++ translation unit (empty when `ok == false`)
    pub cpp: String,
    pub ok: bool,
    pub diagnostics: Vec<Diagnostic>,
    pub datasets: Vec<DatasetUse>,
    pub python: Vec<PythonUse>,
    /// extra linker flags the program needs on Windows (e.g. "-lws2_32" when python is used)
    pub link_flags: Vec<String>,
    /// symbols after this compile (cells: persist these)
    pub symbols: SessionSymbols,
    pub uses_python: bool,
    /// false when the program's output may differ between identical runs (python, `save`, unseeded random, wall clock);
    /// the driver only uses the result cache for deterministic programs
    pub deterministic: bool,
}
