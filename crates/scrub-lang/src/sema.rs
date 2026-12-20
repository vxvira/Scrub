//! Semantic analysis + C++ generation in one typed pass (`Gen`).
//! Expressions live in codegen.rs; statements, scopes and the program wrapper live here.

use crate::api::*;
use crate::ast::*;
use crate::catalog::Catalog;
use crate::parser;
use std::collections::{BTreeMap, BTreeSet, HashMap};
use std::fmt::Write as _;
use std::rc::Rc;

// ───────────────────────────── types ─────────────────────────────

#[derive(Debug, PartialEq)]
pub struct Schema {
    /// (name, dtype) with dtype in "f64","f32","i64","i32","bool","time","text"
    pub cols: Vec<(String, String)>,
    pub primary_time: Option<String>,
    pub tz: Option<String>,
}

impl Schema {
    pub fn find(&self, name: &str) -> Option<&str> {
        self.cols.iter().find(|(n, _)| n == name).map(|(_, d)| d.as_str())
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum Ty {
    Int,
    Int32,
    Float,
    Float32,
    Bool,
    Text,
    Time,
    Clock,
    /// element type is one of Int, Float, Bool, Text, Time
    List(Box<Ty>),
    Table(Rc<Schema>),
    Matrix,
    Any,
    Unit,
    Tuple(Vec<Ty>),
    PyMod,
}

impl Ty {
    pub fn is_int(&self) -> bool {
        matches!(self, Ty::Int | Ty::Int32)
    }
    pub fn is_float(&self) -> bool {
        matches!(self, Ty::Float | Ty::Float32)
    }
    pub fn is_num(&self) -> bool {
        self.is_int() || self.is_float()
    }
    pub fn name(&self) -> String {
        match self {
            Ty::Int => "int".into(),
            Ty::Int32 => "!int".into(),
            Ty::Float => "float".into(),
            Ty::Float32 => "!float".into(),
            Ty::Bool => "bool".into(),
            Ty::Text => "text".into(),
            Ty::Time => "time".into(),
            Ty::Clock => "clock".into(),
            Ty::List(e) => format!("list of {}", e.name()),
            Ty::Table(_) => "table".into(),
            Ty::Matrix => "matrix".into(),
            Ty::Any => "any".into(),
            Ty::Unit => "nothing".into(),
            Ty::Tuple(v) => format!("({})", v.iter().map(|t| t.name()).collect::<Vec<_>>().join(", ")),
            Ty::PyMod => "python module".into(),
        }
    }
    pub fn cpp(&self) -> String {
        match self {
            Ty::Int | Ty::Time | Ty::Clock => "int64_t".into(),
            Ty::Int32 => "int32_t".into(),
            Ty::Float => "double".into(),
            Ty::Float32 => "float".into(),
            Ty::Bool => "bool".into(),
            Ty::Text => "std::string".into(),
            Ty::List(e) => match **e {
                Ty::Float | Ty::Float32 => "scrub::Vec".into(),
                Ty::Text => "std::vector<std::string>".into(),
                Ty::Bool => "std::vector<uint8_t>".into(),
                _ => "std::vector<int64_t>".into(),
            },
            Ty::Table(_) => "scrub::Table".into(),
            Ty::Matrix => "scrub::Matrix".into(),
            Ty::Any => "scrub::Value".into(),
            Ty::Unit => "void".into(),
            Ty::Tuple(v) => format!("std::tuple<{}>", v.iter().map(|t| t.cpp()).collect::<Vec<_>>().join(", ")),
            Ty::PyMod => "int".into(),
        }
    }
    /// type text used in session symbols / python describe ("list of float", "table", ...)
    pub fn symbol_text(&self) -> String {
        self.name()
    }
}

pub fn ty_from_ref(t: &TypeRef) -> Ty {
    match t {
        TypeRef::Int => Ty::Int,
        TypeRef::Float => Ty::Float,
        TypeRef::Bool => Ty::Bool,
        TypeRef::Text => Ty::Text,
        TypeRef::Time => Ty::Time,
        TypeRef::Clock => Ty::Clock,
        TypeRef::Table => Ty::Table(Rc::new(Schema { cols: vec![], primary_time: None, tz: None })),
        TypeRef::Any => Ty::Any,
        TypeRef::Matrix => Ty::Matrix,
        TypeRef::List(e) => Ty::List(Box::new(ty_from_ref(e))),
        TypeRef::PinnedInt32 => Ty::Int32,
        TypeRef::PinnedInt64 => Ty::Int,
        TypeRef::PinnedFloat32 => Ty::Float32,
        TypeRef::PinnedFloat64 => Ty::Float,
    }
}

/// Parse a type text produced by `Ty::name` / python describe ("float", "list of float", "(float,int)", "table", ...)
pub fn ty_from_text(s: &str) -> Ty {
    let s = s.trim();
    if let Some(inner) = s.strip_prefix('(').and_then(|r| r.strip_suffix(')')) {
        return Ty::Tuple(inner.split(',').map(ty_from_text).collect());
    }
    if let Some(e) = s.strip_prefix("list of ") {
        return Ty::List(Box::new(ty_from_text(e)));
    }
    match s {
        "int" => Ty::Int,
        "!int" | "int32" => Ty::Int32,
        "float" => Ty::Float,
        "!float" | "float32" => Ty::Float32,
        "bool" => Ty::Bool,
        "text" => Ty::Text,
        "time" => Ty::Time,
        "clock" => Ty::Clock,
        "table" => Ty::Table(Rc::new(Schema { cols: vec![], primary_time: None, tz: None })),
        "matrix" => Ty::Matrix,
        _ => Ty::Any,
    }
}

pub fn dtype_ty(d: &str) -> Ty {
    match d {
        "f64" => Ty::Float,
        "f32" => Ty::Float,
        "i64" => Ty::Int,
        "i32" => Ty::Int,
        "bool" => Ty::Bool,
        "time" => Ty::Time,
        _ => Ty::Text,
    }
}

pub fn ty_dtype(t: &Ty) -> &'static str {
    match t {
        Ty::Int | Ty::Int32 | Ty::Clock => "i64",
        Ty::Float | Ty::Float32 => "f64",
        Ty::Bool => "bool",
        Ty::Time => "time",
        _ => "text",
    }
}

pub fn dtype_enum(d: &str) -> &'static str {
    match d {
        "f64" => "scrub::Dtype::F64",
        "f32" => "scrub::Dtype::F32",
        "i64" => "scrub::Dtype::I64",
        "i32" => "scrub::Dtype::I32",
        "bool" => "scrub::Dtype::Bool",
        "time" => "scrub::Dtype::Time",
        _ => "scrub::Dtype::Text",
    }
}

// ───────────────────────────── generator state ─────────────────────────────

#[derive(Clone, Debug)]
pub struct VarInfo {
    pub cpp: String,
    pub ty: Ty,
    pub global: bool,
    /// declared with a `!type` pin: implicit narrowing on assignment is allowed
    pub pinned: bool,
}

#[derive(Default)]
pub struct Scope {
    pub vars: HashMap<String, VarInfo>,
    /// function boundary: lookups stop here (globals still visible)
    pub hard: bool,
    /// branch boundary: `outer.x` looks beyond this
    pub soft: bool,
}

pub struct Ctx {
    pub id: u32,
    pub table_cpp: String,
    pub schema: Rc<Schema>,
    pub idx: String,
    pub rows: String,
    /// column -> pointer variable, in first-use order
    pub used: Vec<(String, String)>,
    /// hoisted stream-state declarations
    pub decls: Vec<String>,
    pub name: String,
    pub is_branch: bool,
    /// name of the `steps` variable when inside a walk
    pub steps: Option<String>,
    pub from_var: String,
    /// branch on the same table: column pointers live in the owner ctx
    pub share: Option<usize>,
    /// dataset alias whose column usage is recorded when this ctx reads a column
    pub dataset: Option<String>,
    /// `for each r in T` rows: columns are reached as `r.col` only
    pub hidden: bool,
}

pub struct Frame {
    pub kind: FrameKind,
    pub cont: String,
    pub brk: String,
    pub next: String,
    pub guard: String,
    pub rows: String,
    pub idx: String,
}

#[derive(PartialEq, Clone, Copy)]
pub enum FrameKind {
    Over,
    Walk,
    Loop,
    BranchOnce,
}

pub struct RecInfo {
    pub cpp: String,
    pub fields: Vec<(String, Ty, u32)>,
}

pub struct DatasetInfo {
    pub cpp: String,
    pub schema: Rc<Schema>,
    pub used: BTreeSet<String>,
}

pub struct FuncInfo {
    pub params: Vec<Param>,
    pub ret: Option<TypeRef>,
    pub body: Vec<Stmt>,
    pub span: Span,
}

pub struct PyInfo {
    pub funcs: HashMap<String, PyFunc>,
    pub target: String,
}

/// How a per-row local was defined: `expr` is None once the variable is assigned more than once.
#[derive(Clone)]
pub struct VarDef {
    pub expr: Option<Expr>,
    pub ctx_id: u32,
}

pub struct CurOverride {
    pub ctx: usize,
    pub idx: String,
    /// reads at this index must be bounds-checked (NaN / 0 / "" outside the table)
    pub checked: bool,
}

pub struct Gen<'a> {
    pub req: &'a CompileRequest<'a>,
    pub cat: &'static Catalog,
    pub diags: Vec<Diagnostic>,
    pub uid: u32,
    pub scopes: Vec<Scope>,
    pub ctxs: Vec<Ctx>,
    pub frames: Vec<Frame>,
    pub overrides: Vec<CurOverride>,
    pub globals: Vec<(String, Ty)>,
    pub global_map: HashMap<String, VarInfo>,
    pub datasets: BTreeMap<String, DatasetInfo>,
    pub dataset_uses: Vec<DatasetUse>,
    pub recs: BTreeMap<String, RecInfo>,
    pub funcs: HashMap<String, FuncInfo>,
    pub func_insts: HashMap<String, (String, Ty)>,
    pub func_code: String,
    pub py: BTreeMap<String, PyInfo>,
    pub python_uses: Vec<PythonUse>,
    pub includes: BTreeSet<String>,
    pub in_func: u32,
    /// per branch/function: (line, types) of every `give`
    pub branch_gives: Vec<Vec<(u32, Vec<Ty>)>>,
    pub inst_in_progress: std::collections::HashSet<String>,
    /// per-row locals by generated name; lets `x at ...`, `x 3 ago`, `a crosses above x` re-evaluate `x` on another row
    pub var_defs: std::collections::HashMap<String, VarDef>,
    pub inlining: u32,
    pub assigned_globals: BTreeSet<String>,
    pub referenced_globals: BTreeSet<String>,
    pub line_directives: bool,
    pub deterministic: bool,
    pub uses_session_vars: bool,
    pub cur_line: u32,
}

impl<'a> Gen<'a> {
    pub fn new(req: &'a CompileRequest<'a>) -> Self {
        Gen {
            req,
            cat: Catalog::embedded(),
            diags: Vec::new(),
            uid: 0,
            scopes: vec![Scope::default()],
            ctxs: Vec::new(),
            frames: Vec::new(),
            overrides: Vec::new(),
            globals: Vec::new(),
            global_map: HashMap::new(),
            datasets: BTreeMap::new(),
            dataset_uses: Vec::new(),
            recs: BTreeMap::new(),
            funcs: HashMap::new(),
            func_insts: HashMap::new(),
            func_code: String::new(),
            py: BTreeMap::new(),
            python_uses: Vec::new(),
            includes: BTreeSet::new(),
            in_func: 0,
            branch_gives: Vec::new(),
            inst_in_progress: std::collections::HashSet::new(),
            var_defs: std::collections::HashMap::new(),
            inlining: 0,
            assigned_globals: BTreeSet::new(),
            referenced_globals: BTreeSet::new(),
            line_directives: true,
            deterministic: true,
            uses_session_vars: false,
            cur_line: 1,
        }
    }

    pub fn next_id(&mut self) -> u32 {
        self.uid += 1;
        self.uid
    }

    pub fn error(&mut self, span: Span, code: &str, msg: impl Into<String>, hint: Option<String>) {
        self.diags.push(Diagnostic {
            line: span.line,
            col: span.col,
            end_line: span.end_line,
            end_col: span.end_col,
            severity: Severity::Error,
            code: code.into(),
            message: msg.into(),
            hint,
        });
    }

    pub fn warn(&mut self, span: Span, code: &str, msg: impl Into<String>) {
        self.diags.push(Diagnostic {
            line: span.line,
            col: span.col,
            end_line: span.end_line,
            end_col: span.end_col,
            severity: Severity::Warning,
            code: code.into(),
            message: msg.into(),
            hint: None,
        });
    }

    // ───────── scopes ─────────

    pub fn push_scope(&mut self) {
        self.scopes.push(Scope::default());
    }
    pub fn pop_scope(&mut self) {
        self.scopes.pop();
    }

    pub fn declare(&mut self, name: &str, ty: Ty, pinned: bool) -> VarInfo {
        let top_level = self.scopes.len() == 1 && self.ctxs.is_empty() && self.in_func == 0;
        let id = self.next_id();
        let info = if top_level {
            let cpp = format!("g_{name}");
            VarInfo { cpp, ty: ty.clone(), global: true, pinned }
        } else {
            VarInfo { cpp: format!("v_{name}_{id}"), ty: ty.clone(), global: false, pinned }
        };
        if top_level {
            self.globals.push((info.cpp.clone(), ty));
            self.global_map.insert(name.to_string(), info.clone());
        }
        self.scopes.last_mut().unwrap().vars.insert(name.to_string(), info.clone());
        info
    }

    /// Variable visible for reading.
    pub fn lookup(&mut self, name: &str) -> Option<VarInfo> {
        for sc in self.scopes.iter().rev() {
            if let Some(v) = sc.vars.get(name) {
                return Some(v.clone());
            }
            if sc.hard {
                break;
            }
        }
        if let Some(v) = self.global_map.get(name) {
            self.referenced_globals.insert(name.to_string());
            return Some(v.clone());
        }
        // session globals not yet loaded in this cell
        if let Some(sess) = self.req.session {
            if let Some(tt) = sess.vars.get(name) {
                let ty = ty_from_text(tt);
                let cpp = format!("g_{name}");
                let info = VarInfo { cpp: cpp.clone(), ty: ty.clone(), global: true, pinned: false };
                self.globals.push((cpp, ty));
                self.global_map.insert(name.to_string(), info.clone());
                self.referenced_globals.insert(name.to_string());
                self.uses_session_vars = true;
                return Some(info);
            }
        }
        None
    }

    /// Variable that a plain assignment inside the current branch/function refers to (does not cross a branch barrier).
    pub fn lookup_local_for_assign(&mut self, name: &str) -> Option<VarInfo> {
        for sc in self.scopes.iter().rev() {
            if let Some(v) = sc.vars.get(name) {
                return Some(v.clone());
            }
            if sc.hard || sc.soft {
                // a soft boundary stops plain assignment from reaching the parent; globals stay reachable only at top level
                return if sc.hard { self.global_lookup(name) } else { None };
            }
        }
        self.global_lookup(name)
    }

    fn global_lookup(&mut self, name: &str) -> Option<VarInfo> {
        if let Some(v) = self.global_map.get(name) {
            return Some(v.clone());
        }
        self.lookup(name).filter(|v| v.global)
    }

    /// Variable for `outer.name`: skips the innermost branch barrier.
    pub fn lookup_outer(&mut self, name: &str) -> Option<VarInfo> {
        let mut passed = false;
        for sc in self.scopes.iter().rev() {
            if passed {
                if let Some(v) = sc.vars.get(name) {
                    return Some(v.clone());
                }
                if sc.hard {
                    break;
                }
            }
            if sc.soft {
                passed = true;
                if let Some(v) = sc.vars.get(name) {
                    // the barrier scope itself holds branch locals; skip them
                    let _ = v;
                }
            }
        }
        if let Some(v) = self.global_map.get(name) {
            self.referenced_globals.insert(name.to_string());
            return Some(v.clone());
        }
        self.lookup(name).filter(|v| v.global)
    }

    pub fn visible_names(&self) -> Vec<String> {
        let mut v: Vec<String> = Vec::new();
        for sc in &self.scopes {
            v.extend(sc.vars.keys().cloned());
        }
        v.extend(self.global_map.keys().cloned());
        if let Some(c) = self.ctxs.last() {
            v.extend(c.schema.cols.iter().map(|(n, _)| n.clone()));
        }
        v.extend(self.datasets.keys().cloned());
        v.extend(self.recs.keys().cloned());
        v.extend(self.funcs.keys().cloned());
        v.extend(self.cat.names().cloned());
        v
    }

    pub fn suggest(&self, name: &str) -> Option<String> {
        let mut best: Option<(usize, String)> = None;
        for cand in self.visible_names() {
            let d = lev(name, &cand);
            let limit = if name.len() <= 4 { 1 } else if name.len() <= 8 { 2 } else { 3 };
            if d <= limit && d < name.len() {
                if best.as_ref().map(|(bd, _)| d < *bd).unwrap_or(true) {
                    best = Some((d, cand));
                }
            }
        }
        best.map(|(_, c)| format!("did you mean `{c}`?"))
    }
}

pub fn lev(a: &str, b: &str) -> usize {
    let a: Vec<char> = a.chars().collect();
    let b: Vec<char> = b.chars().collect();
    let mut prev: Vec<usize> = (0..=b.len()).collect();
    for i in 1..=a.len() {
        let mut cur = vec![i; b.len() + 1];
        for j in 1..=b.len() {
            let cost = if a[i - 1] == b[j - 1] { 0 } else { 1 };
            cur[j] = (prev[j] + 1).min(cur[j - 1] + 1).min(prev[j - 1] + cost);
            if i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] {
                cur[j] = cur[j].min(prev[j - 1].max(1) - 1 + 1);
            }
        }
        prev = cur;
    }
    prev[b.len()]
}

pub fn cpp_str(s: &str) -> String {
    let mut o = String::from("\"");
    for ch in s.chars() {
        match ch {
            '"' => o.push_str("\\\""),
            '\\' => o.push_str("\\\\"),
            '\n' => o.push_str("\\n"),
            '\r' => o.push_str("\\r"),
            '\t' => o.push_str("\\t"),
            c if (c as u32) < 0x20 => {
                let _ = write!(o, "\\{:03o}", c as u32);
            }
            c => o.push(c),
        }
    }
    o.push('"');
    o
}

// ───────────────────────────── entry points ─────────────────────────────

pub fn compile(req: &CompileRequest) -> CompileOutput {
    let parsed = parser::parse(req.source);
    let mut g = Gen::new(req);
    g.diags.extend(parsed.diagnostics.iter().cloned());
    let had_parse_errors = parsed.diagnostics.iter().any(|d| d.severity == Severity::Error);
    if had_parse_errors {
        return CompileOutput { ok: false, diagnostics: g.diags, ..Default::default() };
    }
    let body = g.program(&parsed.program);
    let ok = !g.diags.iter().any(|d| d.severity == Severity::Error);
    if !ok {
        return CompileOutput { ok: false, diagnostics: g.diags, ..Default::default() };
    }
    g.finish(body)
}

pub fn diagnose(req: &CompileRequest) -> Vec<Diagnostic> {
    compile(req).diagnostics
}

impl<'a> Gen<'a> {
    pub fn line_dir(&self, line: u32) -> String {
        if self.line_directives {
            format!("#line {} {}\n", line, cpp_str(self.req.file_name))
        } else {
            String::new()
        }
    }

    /// Top level: first collect `define`s, then generate statements.
    fn program(&mut self, p: &Program) -> String {
        // restore session state
        if let Some(sess) = self.req.session {
            // replay accumulated defines
            if !sess.defs.trim().is_empty() {
                let parsed = parser::parse(&sess.defs);
                for st in &parsed.program.stmts {
                    if let StmtKind::Define { name, params, ret, body } = &st.kind {
                        self.funcs.insert(name.clone(), FuncInfo { params: params.clone(), ret: ret.clone(), body: body.clone(), span: st.span });
                    }
                }
            }
            for (alias, (du, schema)) in &sess.datasets {
                let sch = Rc::new(Schema {
                    cols: schema.columns.iter().map(|c| (c.name.clone(), c.dtype.clone())).collect(),
                    primary_time: schema.primary_time.clone(),
                    tz: du.tz.clone(),
                });
                self.globals.push((format!("d_{alias}"), Ty::Table(sch.clone())));
                self.datasets.insert(alias.clone(), DatasetInfo { cpp: format!("d_{alias}"), schema: sch, used: BTreeSet::new() });
                self.dataset_uses.push(du.clone());
            }
            for (name, cols) in &sess.tables {
                let fields: Vec<(String, Ty, u32)> = cols.iter().map(|c| (c.name.clone(), dtype_ty(&c.dtype), 0)).collect();
                self.recs.insert(name.clone(), RecInfo { cpp: format!("r_{name}"), fields });
            }
            for (alias, pu) in &sess.python {
                self.register_python(alias, &pu.target, pu.is_module, Span::default());
            }
        }
        for st in &p.stmts {
            if let StmtKind::Define { name, params, ret, body } = &st.kind {
                if self.funcs.contains_key(name) && self.req.mode == Mode::Script {
                    self.error(st.span, "E_DUP_DEFINE", format!("`{name}` is already defined"), None);
                }
                self.funcs.insert(name.clone(), FuncInfo { params: params.clone(), ret: ret.clone(), body: body.clone(), span: st.span });
            }
        }
        self.stmts(&p.stmts)
    }

    pub fn stmts(&mut self, list: &[Stmt]) -> String {
        let mut out = String::new();
        for s in list {
            let code = self.stmt(s);
            out.push_str(&code);
        }
        out
    }

    pub fn block(&mut self, list: &[Stmt]) -> String {
        self.push_scope();
        let c = self.stmts(list);
        self.pop_scope();
        c
    }

    fn stmt(&mut self, s: &Stmt) -> String {
        self.cur_line = s.span.line;
        let mut out = self.line_dir(s.span.line);
        let in_block = !self.ctxs.is_empty();
        if in_block {
            let _ = writeln!(out, "SCRUB_LINE({});", s.span.line);
        }
        let code = match &s.kind {
            StmtKind::Define { .. } => String::new(),
            StmtKind::Load { path, alias, tz, using, roll, book } => self.st_load(s.span, path, alias, tz, using, roll, book),
            StmtKind::UsePython { target, is_module, alias } => self.st_use_python(s.span, target, *is_module, alias),
            StmtKind::Assign { targets, decl, op, value } => self.st_assign(s.span, targets, decl, *op, value),
            StmtKind::Over { table, from, to, step, body } => self.st_over(s.span, table, from, to, step, body),
            StmtKind::Walk { limit, step, body } => self.st_walk(s.span, limit, step, body),
            StmtKind::When { arms, otherwise } => self.st_when(arms, otherwise),
            StmtKind::Repeat { count, body } => self.st_repeat(count, body),
            StmtKind::While { cond, body } => self.st_while(cond, body),
            StmtKind::ForEach { var, iter, body } => self.st_foreach(s.span, var, iter, body),
            StmtKind::Jmp(form) => self.st_jmp(s.span, form),
            StmtKind::Skip => self.st_skip(s.span),
            StmtKind::Stop => self.st_stop(s.span),
            StmtKind::Give(vals) => self.st_give(s.span, vals),
            StmtKind::Record { table, fields } => self.st_record(s.span, table, fields),
            StmtKind::RecordRow { table } => self.st_record_row(s.span, table),
            StmtKind::Say(e) => {
                let (c, t) = self.text_of(e);
                let _ = t;
                format!("scrub::rt::say({c});\n")
            }
            StmtKind::Debug(e) => {
                let (c, _) = self.text_of(e);
                format!("if (scrub::rt::debug_on()) scrub::rt::debug({c});\n")
            }
            StmtKind::Show(e) => self.st_show(e),
            StmtKind::Save { table, path } => self.st_save(s.span, table, path),
            StmtKind::Plot(p) => self.st_plot(p, None),
            StmtKind::Chart { title, plots } => self.st_chart(title, plots),
            StmtKind::ExprStmt(e) => {
                let (c, t) = self.expr_stmt(e);
                let _ = t;
                format!("{c};\n")
            }
        };
        out.push_str(&code);
        out
    }

    /// Text conversion of an expression for say/debug.
    fn text_of(&mut self, e: &Expr) -> (String, Ty) {
        let (c, t) = self.expr(e);
        if t == Ty::Text {
            (c, t)
        } else {
            (format!("scrub::rt::to_s({c})"), Ty::Text)
        }
    }

    fn st_show(&mut self, e: &Expr) -> String {
        let name = match &e.kind {
            ExprKind::Ident(n) => n.clone(),
            ExprKind::Field(_, f) => f.clone(),
            _ => "value".to_string(),
        };
        let (c, t) = self.expr(e);
        match t {
            Ty::Table(_) => format!("scrub::rt::show_table({}, {});\n", cpp_str(&name), c),
            Ty::Unit => String::new(),
            _ => format!("scrub::rt::show_value({}, {});\n", cpp_str(&name), c),
        }
    }

    // ───────── load / python ─────────

    fn st_load(&mut self, span: Span, path: &Expr, alias: &str, tz: &Option<String>, using: &Option<Expr>, roll: &Option<String>, book: &Option<String>) -> String {
        let p = match &path.kind {
            ExprKind::Text(parts) if parts.iter().all(|x| matches!(x, StrPart::Lit(_))) => {
                parts.iter().map(|x| if let StrPart::Lit(s) = x { s.as_str() } else { "" }).collect::<String>()
            }
            _ => {
                self.error(path.span, "E_LOAD_PATH", "`load` needs a plain text path so Scrub can read the columns before running", Some("write the file name directly, e.g. load \"data.csv\" as t".into()));
                return String::new();
            }
        };
        let using_s = using.as_ref().and_then(|u| match &u.kind {
            ExprKind::Text(parts) if parts.iter().all(|x| matches!(x, StrPart::Lit(_))) => Some(parts.iter().map(|x| if let StrPart::Lit(s) = x { s.as_str() } else { "" }).collect::<String>()),
            _ => None,
        });
        if self.scopes.len() > 1 || !self.ctxs.is_empty() || self.in_func > 0 {
            self.error(span, "E_LOAD_SCOPE", "`load` must be at the top level of the program", None);
            return String::new();
        }
        if self.datasets.contains_key(alias) && self.req.mode == Mode::Script {
            self.error(span, "E_DUP_NAME", format!("`{alias}` is already a dataset"), None);
        }
        let schema = match self.req.resolver.dataset_schema(&p, using_s.as_deref(), tz.as_deref(), roll.as_deref(), book.as_deref()) {
            Ok(s) => s,
            Err(e) => {
                self.error(path.span, "E_LOAD_FAILED", format!("cannot read `{p}`: {e}"), None);
                return String::new();
            }
        };
        let sch = Rc::new(Schema {
            cols: schema.columns.iter().map(|c| (c.name.clone(), c.dtype.clone())).collect(),
            primary_time: schema.primary_time.clone(),
            tz: tz.clone(),
        });
        let cpp = format!("d_{alias}");
        self.globals.push((cpp.clone(), Ty::Table(sch.clone())));
        self.datasets.insert(alias.to_string(), DatasetInfo { cpp: cpp.clone(), schema: sch, used: BTreeSet::new() });
        self.dataset_uses.retain(|d| d.alias != alias);
        self.dataset_uses.push(DatasetUse { alias: alias.to_string(), path: p, using: using_s, tz: tz.clone(), roll: roll.clone(), book: book.clone(), columns: vec![] });
        format!("{cpp} = scrub::rt::load_dataset({});\n", cpp_str(alias))
    }

    pub fn register_python(&mut self, alias: &str, target: &str, is_module: bool, span: Span) {
        match self.req.resolver.python_describe(target, is_module) {
            Ok(fs) => {
                let funcs = fs.into_iter().map(|f| (f.name.clone(), f)).collect();
                self.py.insert(alias.to_string(), PyInfo { funcs, target: target.to_string() });
            }
            Err(e) => {
                self.error(span, "E_PY_IMPORT", format!("cannot read python {} `{target}`: {e}", if is_module { "module" } else { "file" }), None);
                self.py.insert(alias.to_string(), PyInfo { funcs: HashMap::new(), target: target.to_string() });
            }
        }
        if !self.python_uses.iter().any(|p| p.alias == alias) {
            self.python_uses.push(PythonUse { alias: alias.to_string(), target: target.to_string(), is_module });
        }
        self.deterministic = false;
    }

    fn st_use_python(&mut self, span: Span, target: &str, is_module: bool, alias: &str) -> String {
        self.register_python(alias, target, is_module, span);
        self.includes.insert("scrub/rt_py.hpp".into());
        if is_module {
            format!("scrub::rt::py_import_module({}, {});\n", cpp_str(alias), cpp_str(target))
        } else {
            format!("scrub::rt::py_import_file({}, {});\n", cpp_str(alias), cpp_str(target))
        }
    }

    // ───────── assignment ─────────

    /// Convert `code` of type `from` into `to`; None when the conversion is not allowed implicitly.
    pub fn coerce(&self, code: &str, from: &Ty, to: &Ty, pinned: bool) -> Option<String> {
        if from == to {
            return Some(code.to_string());
        }
        match (from, to) {
            (_, Ty::Any) => Some(format!("scrub::Value({code})")),
            (Ty::Any, t) => Some(format!("scrub::rt::from_any<{}>({code})", t.cpp())),
            (f, Ty::Float) if f.is_num() || *f == Ty::Float32 => Some(format!("static_cast<double>({code})")),
            (f, Ty::Float32) if f.is_num() && pinned => Some(format!("static_cast<float>({code})")),
            (f, Ty::Int32) if f.is_num() && pinned => Some(format!("static_cast<int32_t>({code})")),
            (Ty::Int32, Ty::Int) => Some(format!("static_cast<int64_t>({code})")),
            (Ty::Float32, Ty::Float) => Some(format!("static_cast<double>({code})")),
            (Ty::Int, Ty::Time) | (Ty::Time, Ty::Int) | (Ty::Int, Ty::Clock) | (Ty::Clock, Ty::Int) => None,
            (Ty::List(a), Ty::List(b)) if **a == Ty::Int && **b == Ty::Float => Some(format!("scrub::rt::to_vec_f({code})")),
            (Ty::List(_), Ty::List(b)) if **b == Ty::Any => None,
            (Ty::List(a), Ty::List(_)) if **a == Ty::Any && code == "scrub::rt::EmptyList{}" => Some(format!("{}{{}}", to.cpp())),
            (Ty::Table(_), Ty::Table(_)) => Some(code.to_string()),
            (Ty::Tuple(a), Ty::Tuple(b)) if a.len() == b.len() => Some(code.to_string()),
            _ => None,
        }
    }

    pub fn type_mismatch(&mut self, span: Span, name: &str, have: &Ty, want: &Ty) {
        let hint = if want.is_int() && have.is_float() {
            Some("use `round(x)` or `x as int`, or declare the variable as `float`".to_string())
        } else {
            None
        };
        self.error(span, "E_TYPE", format!("cannot assign {} to `{}` ({})", have.name(), name, want.name()), hint);
    }

    fn st_assign(&mut self, span: Span, targets: &[Target], decl: &Option<TypeRef>, op: AssignOp, value: &Expr) -> String {
        if targets.len() > 1 {
            return self.st_destructure(span, targets, decl, value);
        }
        let target = &targets[0];
        let (name, is_outer) = match target {
            Target::Var(n) => (n.clone(), false),
            Target::Outer(n) => (n.clone(), true),
        };
        if is_outer && self.scopes.iter().all(|s| !s.soft) {
            self.error(span, "E_OUTER", "`outer.` can only be used inside a branch", None);
        }
        let (vcode, vty) = self.expr(value);
        if vty == Ty::Unit {
            self.error(value.span, "E_TYPE", "this expression has no value to assign", None);
            return String::new();
        }
        let pinned_decl = matches!(decl, Some(TypeRef::PinnedInt32 | TypeRef::PinnedInt64 | TypeRef::PinnedFloat32 | TypeRef::PinnedFloat64));
        let existing = if is_outer { self.lookup_outer(&name) } else { self.lookup_local_for_assign(&name) };
        if is_outer && existing.is_none() {
            self.error(span, "E_OUTER", format!("`outer.{name}` does not exist in the enclosing code"), self.suggest(&name));
            return String::new();
        }
        // columns cannot be shadowed
        if existing.is_none() && !is_outer {
            if let Some(c) = self.ctxs.last() {
                if c.schema.find(&name).is_some() {
                    self.error(span, "E_SHADOW_COLUMN", format!("`{name}` is a column of the current table; pick another variable name"), None);
                    return String::new();
                }
            }
            if self.datasets.contains_key(&name) || self.recs.contains_key(&name) {
                self.error(span, "E_DUP_NAME", format!("`{name}` is already a table"), None);
                return String::new();
            }
        }
        match existing {
            Some(v) => {
                if let Some(d) = self.var_defs.get_mut(&v.cpp) {
                    d.expr = None;
                }
                if decl.is_some() && !is_outer {
                    let want = ty_from_ref(decl.as_ref().unwrap());
                    if want != v.ty && !(want.is_num() && v.ty.is_num()) {
                        self.error(span, "E_REDECLARE", format!("`{name}` is already declared as {}", v.ty.name()), None);
                    }
                }
                if self.scopes.last().map(|s| !s.vars.contains_key(&name)).unwrap_or(false) && !is_outer && !v.global {
                    // visible via an enclosing non-barrier scope: plain assignment updates it
                }
                if v.global {
                    self.assigned_globals.insert(name.clone());
                }
                let new_code = match op {
                    AssignOp::Set => vcode,
                    _ => {
                        let bop = match op {
                            AssignOp::Add => BinOp::Add,
                            AssignOp::Sub => BinOp::Sub,
                            AssignOp::Mul => BinOp::Mul,
                            _ => BinOp::Div,
                        };
                        match self.binary_codes(span, bop, (&v.cpp, &v.ty), (&vcode, &vty)) {
                            Some((c, t)) => {
                                vty_override(&mut None, &t);
                                match self.coerce(&c, &t, &v.ty, v.pinned) {
                                    Some(x) => return format!("{} = {};\n", v.cpp, x),
                                    None => {
                                        self.type_mismatch(span, &name, &t, &v.ty);
                                        return String::new();
                                    }
                                }
                            }
                            None => return String::new(),
                        }
                    }
                };
                match self.coerce(&new_code, &vty, &v.ty, v.pinned) {
                    Some(c) => {
                        let c = if matches!(v.ty, Ty::List(_)) { format!("scrub::rt::own({c})") } else { c };
                        format!("{} = {};\n", v.cpp, c)
                    }
                    None => {
                        self.type_mismatch(span, &name, &vty, &v.ty);
                        String::new()
                    }
                }
            }
            None => {
                if op != AssignOp::Set {
                    if !is_outer && self.lookup_outer(&name).is_some() {
                        self.error(span, "E_OUTER", format!("`{name}` belongs to the enclosing code; write `outer.{name}` to change it from inside a branch"), Some(format!("outer.{name} += ...")));
                    } else {
                        self.error(span, "E_UNKNOWN_NAME", format!("unknown name `{name}`"), self.suggest(&name));
                    }
                    return String::new();
                }
                let (dty, pinned) = match decl {
                    Some(t) => (ty_from_ref(t), pinned_decl),
                    None => (match vty.clone() { Ty::Unit => Ty::Any, t => t }, false),
                };
                let coerced = match self.coerce(&vcode, &vty, &dty, pinned) {
                    Some(c) => {
                        if matches!(dty, Ty::List(_)) { format!("scrub::rt::own({c})") } else { c }
                    }
                    None => {
                        self.type_mismatch(span, &name, &vty, &dty);
                        return String::new();
                    }
                };
                let info = self.declare(&name, dty.clone(), pinned);
                if !info.global && !is_outer && !self.ctxs.is_empty() && matches!(dty, Ty::Int | Ty::Int32 | Ty::Float | Ty::Float32 | Ty::Bool | Ty::Time | Ty::Clock | Ty::Text) {
                    let ctx_id = self.ctxs.last().map(|c| c.id).unwrap_or(0);
                    self.var_defs.insert(info.cpp.clone(), VarDef { expr: Some(value.clone()), ctx_id });
                }
                if info.global {
                    self.assigned_globals.insert(name.clone());
                    format!("{} = {};\n", info.cpp, coerced)
                } else {
                    format!("{} {} = {};\n", dty.cpp(), info.cpp, coerced)
                }
            }
        }
    }

    fn st_destructure(&mut self, span: Span, targets: &[Target], decl: &Option<TypeRef>, value: &Expr) -> String {
        let _ = decl;
        let (vcode, vty) = self.expr(value);
        let tys = match &vty {
            Ty::Tuple(t) if t.len() == targets.len() => t.clone(),
            Ty::Tuple(t) => {
                self.error(span, "E_TUPLE", format!("this gives {} values but {} names were given", t.len(), targets.len()), None);
                return String::new();
            }
            Ty::Any => vec![Ty::Any; targets.len()],
            other => {
                self.error(span, "E_TUPLE", format!("this gives one value ({}), but {} names were given", other.name(), targets.len()), None);
                return String::new();
            }
        };
        let id = self.next_id();
        let mut out = String::new();
        let tmp = format!("tup_{id}");
        if vty == Ty::Any {
            let _ = writeln!(out, "auto {tmp} = {vcode};");
        } else {
            let _ = writeln!(out, "{} {tmp} = {vcode};", vty.cpp());
        }
        for (k, (t, ty)) in targets.iter().zip(tys.iter()).enumerate() {
            let (name, is_outer) = match t {
                Target::Var(n) => (n.clone(), false),
                Target::Outer(n) => (n.clone(), true),
            };
            let get = if vty == Ty::Any { format!("{tmp}.at({k})") } else { format!("std::get<{k}>({tmp})") };
            let existing = if is_outer { self.lookup_outer(&name) } else { self.lookup_local_for_assign(&name) };
            match existing {
                Some(v) => {
                    if let Some(d) = self.var_defs.get_mut(&v.cpp) {
                        d.expr = None;
                    }
                    if v.global {
                        self.assigned_globals.insert(name.clone());
                    }
                    match self.coerce(&get, ty, &v.ty, v.pinned) {
                        Some(c) => {
                            let _ = writeln!(out, "{} = {};", v.cpp, c);
                        }
                        None => self.type_mismatch(span, &name, ty, &v.ty),
                    }
                }
                None => {
                    if is_outer {
                        self.error(span, "E_OUTER", format!("`outer.{name}` does not exist in the enclosing code"), None);
                        continue;
                    }
                    let info = self.declare(&name, ty.clone(), false);
                    let c = self.coerce(&get, ty, ty, false).unwrap_or(get.clone());
                    if info.global {
                        self.assigned_globals.insert(name.clone());
                        let _ = writeln!(out, "{} = {};", info.cpp, c);
                    } else {
                        let _ = writeln!(out, "{} {} = {};", ty.cpp(), info.cpp, c);
                    }
                }
            }
        }
        out
    }

    // ───────── control flow ─────────

    pub fn cond_code(&mut self, e: &Expr) -> String {
        let (c, t) = self.expr(e);
        match t {
            Ty::Bool => c,
            Ty::Any => format!("scrub::rt::truthy({c})"),
            other => {
                self.error(e.span, "E_TYPE", format!("a condition must be true/false, found {}", other.name()), Some("compare with `==`, `>`, `is`, ... to get a true/false value".into()));
                "false".into()
            }
        }
    }

    fn st_when(&mut self, arms: &[(Expr, Vec<Stmt>)], otherwise: &Option<Vec<Stmt>>) -> String {
        let mut out = String::new();
        for (i, (cond, body)) in arms.iter().enumerate() {
            let c = self.cond_code(cond);
            let b = self.block(body);
            if i == 0 {
                let _ = write!(out, "if ({c}) {{\n{b}}}");
            } else {
                let _ = write!(out, " else if ({c}) {{\n{b}}}");
            }
        }
        if let Some(o) = otherwise {
            let b = self.block(o);
            let _ = write!(out, " else {{\n{b}}}");
        }
        out.push('\n');
        out
    }

    fn loop_frame(&mut self, kind: FrameKind) -> (u32, Frame) {
        let id = self.next_id();
        (
            id,
            Frame { kind, cont: format!("cont_{id}"), brk: format!("brk_{id}"), next: format!("next_{id}"), guard: format!("jg_{id}"), rows: String::new(), idx: String::new() },
        )
    }

    fn st_repeat(&mut self, count: &Expr, body: &[Stmt]) -> String {
        let (c, t) = self.expr(count);
        if !t.is_int() {
            self.error(count.span, "E_TYPE", format!("`repeat` needs a whole number, found {}", t.name()), None);
        }
        let (id, fr) = self.loop_frame(FrameKind::Loop);
        let brk = fr.brk.clone();
        self.frames.push(fr);
        let b = self.block(body);
        self.frames.pop();
        format!("for (int64_t rep_{id} = 0, repn_{id} = {c}; rep_{id} < repn_{id}; ++rep_{id}) {{\n{b}}}\n{brk}:;\n")
    }

    fn st_while(&mut self, cond: &Expr, body: &[Stmt]) -> String {
        let c = self.cond_code(cond);
        let (_, fr) = self.loop_frame(FrameKind::Loop);
        let brk = fr.brk.clone();
        self.frames.push(fr);
        let b = self.block(body);
        self.frames.pop();
        format!("while ({c}) {{\n{b}}}\n{brk}:;\n")
    }

    fn st_foreach(&mut self, span: Span, var: &str, iter: &Expr, body: &[Stmt]) -> String {
        let (c, t) = self.expr(iter);
        let id = self.next_id();
        let (fr_id, fr) = self.loop_frame(FrameKind::Loop);
        let _ = fr_id;
        let brk = fr.brk.clone();
        match t {
            Ty::List(elem) => {
                self.push_scope();
                let info = self.declare_local(var, (*elem).clone());
                self.frames.push(fr);
                let b = self.stmts(body);
                self.frames.pop();
                self.pop_scope();
                let ecpp = elem.cpp();
                let conv = if *elem == Ty::Float { "static_cast<double>(e_)".to_string() } else { "e_".to_string() };
                let _ = conv;
                let src = if *elem == Ty::Bool { format!("[&]{{ std::vector<bool> r; for (auto x: {c}) r.push_back(x); return r; }}()") } else { format!("scrub::rt::own({c})") };
                format!("{{\nconst auto lst_{id} = {src};\nfor (size_t k_{id} = 0; k_{id} < lst_{id}.size(); ++k_{id}) {{\n{ecpp} {} = lst_{id}[k_{id}];\n{b}}}\n}}\n{brk}:;\n", info.cpp)
            }
            Ty::Table(schema) => {
                // `for each r in T`: fields accessible as r.col
                self.push_scope();
                let ctx_id = self.next_id();
                let idx = format!("i_{ctx_id}");
                let rows = format!("rows_{ctx_id}");
                let tname = format!("tbl_{ctx_id}");
                self.ctxs.push(Ctx { id: ctx_id, table_cpp: tname.clone(), schema: schema.clone(), idx: idx.clone(), rows: rows.clone(), used: vec![], decls: vec![], name: var.to_string(), is_branch: false, steps: None, from_var: "0".into(), share: None, dataset: None, hidden: true });
                // row variable: name bound to the row ctx via a pseudo-variable
                self.scopes.last_mut().unwrap().vars.insert(var.to_string(), VarInfo { cpp: format!("rowref_{ctx_id}"), ty: Ty::Table(schema.clone()), global: false, pinned: false });
                self.frames.push(Frame { kind: FrameKind::Loop, cont: fr.cont.clone(), brk: fr.brk.clone(), next: fr.next.clone(), guard: fr.guard.clone(), rows: rows.clone(), idx: idx.clone() });
                let b = self.stmts(body);
                self.frames.pop();
                let ctx = self.ctxs.pop().unwrap();
                self.pop_scope();
                let pro = self.ctx_prologue(&ctx);
                format!("{{\nconst scrub::Table {tname} = {c};\nconst int64_t {rows} = {tname}.rows;\n{pro}for (int64_t {idx} = 0; {idx} < {rows}; ++{idx}) {{\n{b}}}\n}}\n{brk}:;\n")
            }
            other => {
                self.error(span, "E_TYPE", format!("`for each` needs a list, a column or a table, found {}", other.name()), None);
                String::new()
            }
        }
    }

    pub fn declare_local(&mut self, name: &str, ty: Ty) -> VarInfo {
        let id = self.next_id();
        let info = VarInfo { cpp: format!("v_{name}_{id}"), ty, global: false, pinned: false };
        self.scopes.last_mut().unwrap().vars.insert(name.to_string(), info.clone());
        info
    }

    /// Declarations of column pointers and hoisted stream states for a context.
    pub fn ctx_prologue(&self, ctx: &Ctx) -> String {
        let mut s = String::new();
        for (col, var) in &ctx.used {
            let dt = ctx.schema.find(col).unwrap_or("f64");
            let (tp, f) = match dt {
                "f64" => ("const double*", "f64"),
                "f32" => ("const float*", "f32"),
                "i64" => ("const int64_t*", "i64"),
                "i32" => ("const int32_t*", "i32"),
                "bool" => ("const uint8_t*", "bool"),
                "time" => ("const int64_t*", "time"),
                _ => ("scrub::rt::TextCol", "text"),
            };
            let _ = writeln!(s, "{tp} {var} = scrub::rt::col_{f}({}, {});", ctx.table_cpp, cpp_str(col));
        }
        for d in &ctx.decls {
            s.push_str(d);
            s.push('\n');
        }
        s
    }

    // ───────── over / walk / jmp ─────────

    fn st_over(&mut self, span: Span, table: &Expr, from: &Option<Expr>, to: &Option<Expr>, step: &Option<Expr>, body: &[Stmt]) -> String {
        let (tc, schema, dataset) = if let Some(tr) = self.table_ref(table) {
            (tr.code, tr.schema, tr.dataset)
        } else {
            let (tc, tt) = self.expr(table);
            match tt {
                Ty::Table(s) => (tc, s, None),
                other => {
                    self.error(table.span, "E_TYPE", format!("`over` needs a table, found {}", other.name()), Some("load a file first: load \"data.csv\" as t".into()));
                    return String::new();
                }
            }
        };
        let name = match &table.kind {
            ExprKind::Ident(n) => n.clone(),
            _ => "table".to_string(),
        };
        let f = from.as_ref().map(|e| self.int_expr(e, "from")).unwrap_or_else(|| "0".into());
        let t = to.as_ref().map(|e| self.int_expr(e, "to"));
        let s = step.as_ref().map(|e| self.int_expr(e, "step")).unwrap_or_else(|| "1".into());
        let id = self.next_id();
        let idx = format!("i_{id}");
        let rows = format!("rows_{id}");
        let tname = format!("tbl_{id}");
        let (_, mut fr) = self.loop_frame(FrameKind::Over);
        fr.rows = rows.clone();
        fr.idx = idx.clone();
        fr.next = format!("next_{id}");
        fr.guard = format!("jg_{id}");
        let (cont, brk, next, guard) = (fr.cont.clone(), fr.brk.clone(), fr.next.clone(), fr.guard.clone());
        self.ctxs.push(Ctx { id, table_cpp: tname.clone(), schema, idx: idx.clone(), rows: rows.clone(), used: vec![], decls: vec![], name: name.clone(), is_branch: false, steps: None, from_var: format!("from_{id}"), share: None, dataset, hidden: false });
        self.frames.push(fr);
        self.push_scope();
        let b = self.stmts(body);
        self.pop_scope();
        self.frames.pop();
        let ctx = self.ctxs.pop().unwrap();
        let pro = self.ctx_prologue(&ctx);
        let end = match t {
            Some(t) => format!("std::min<int64_t>({rows}, {t})"),
            None => rows.clone(),
        };
        let _ = span;
        format!(
            "{{\nconst scrub::Table& {tname} = {tc};\nconst int64_t {rows} = {tname}.rows;\nconst int64_t from_{id} = {f};\nconst int64_t end_{id} = {end};\nconst int64_t step_{id} = {s};\nscrub::rt::JmpGuard {guard}({});\n{pro}for (int64_t {idx} = from_{id}; step_{id} > 0 ? {idx} < end_{id} : {idx} >= 0; ) {{\nint64_t {next} = {idx} + step_{id};\nscrub::rt::g_row = {idx}; scrub::rt::g_block = {};\n{{\n{b}}}\n{cont}:;\n{idx} = {next};\n}}\n}}\n{brk}:;\n",
            cpp_str(&name),
            cpp_str(&name)
        )
    }

    pub fn int_expr(&mut self, e: &Expr, what: &str) -> String {
        let (c, t) = self.expr(e);
        if t.is_int() {
            c
        } else if t == Ty::Any {
            format!("scrub::rt::from_any<int64_t>({c})")
        } else {
            self.error(e.span, "E_TYPE", format!("`{what}` needs a whole number, found {}", t.name()), Some("use `round(x)` to convert".into()));
            "0".into()
        }
    }

    fn st_walk(&mut self, span: Span, limit: &Option<Expr>, step: &Option<Expr>, body: &[Stmt]) -> String {
        if !self.ctxs.last().map(|c| c.is_branch).unwrap_or(false) {
            self.error(span, "E_WALK", "`walk` can only be used inside a `branch`", None);
            return String::new();
        }
        let lim = limit.as_ref().map(|e| self.int_expr(e, "limit")).unwrap_or_else(|| "-1".into());
        let st = step.as_ref().map(|e| self.int_expr(e, "step")).unwrap_or_else(|| "1".into());
        let (idx, rows) = {
            let c = self.ctxs.last().unwrap();
            (c.idx.clone(), c.rows.clone())
        };
        let id = self.next_id();
        let steps = format!("steps_{id}");
        let prev_steps = self.ctxs.last_mut().unwrap().steps.replace(steps.clone());
        let (_, mut fr) = self.loop_frame(FrameKind::Walk);
        fr.rows = rows.clone();
        fr.idx = idx.clone();
        fr.next = format!("next_{id}");
        fr.guard = format!("jg_{id}");
        let (cont, brk, next, guard) = (fr.cont.clone(), fr.brk.clone(), fr.next.clone(), fr.guard.clone());
        self.frames.push(fr);
        self.push_scope();
        let b = self.stmts(body);
        self.pop_scope();
        self.frames.pop();
        self.ctxs.last_mut().unwrap().steps = prev_steps;
        format!(
            "{{\nconst int64_t wlimit_{id} = {lim}; const int64_t wstep_{id} = {st};\nscrub::rt::JmpGuard {guard}(\"walk\");\nint64_t {steps} = 1;\nfor (; {idx} >= 0 && {idx} < {rows} && (wlimit_{id} < 0 || {steps} <= wlimit_{id}); ) {{\nint64_t {next} = {idx} + wstep_{id};\n{{\n{b}}}\n{cont}:;\n{idx} = {next}; ++{steps};\n}}\n}}\n{brk}:;\n"
        )
    }

    fn nearest_cursor_frame(&self) -> Option<usize> {
        // a branch without `walk` has no cursor of its own to move; do not fall through to the parent's
        for (i, f) in self.frames.iter().enumerate().rev() {
            match f.kind {
                FrameKind::Over | FrameKind::Walk => return Some(i),
                FrameKind::BranchOnce => return None,
                _ => {}
            }
        }
        None
    }

    fn st_skip(&mut self, span: Span) -> String {
        match self.nearest_cursor_frame() {
            Some(i) => format!("goto {};\n", self.frames[i].cont),
            None => {
                self.error(span, "E_SKIP", "`skip` can only be used inside an `over` block or a `walk`", None);
                String::new()
            }
        }
    }

    fn st_stop(&mut self, span: Span) -> String {
        match self.frames.last() {
            Some(f) => format!("goto {};\n", f.brk),
            None => {
                self.error(span, "E_STOP", "`stop` can only be used inside a block or loop", None);
                String::new()
            }
        }
    }

    fn st_jmp(&mut self, span: Span, form: &JmpForm) -> String {
        let Some(fi) = self.nearest_cursor_frame() else {
            self.error(span, "E_JMP", "`jmp` can only be used inside an `over` block or a `branch` walk", None);
            return String::new();
        };
        let (cont, next, guard, rows, idx) = {
            let f = &self.frames[fi];
            (f.cont.clone(), f.next.clone(), f.guard.clone(), f.rows.clone(), f.idx.clone())
        };
        match form {
            JmpForm::Abs(e) => {
                let t = self.int_expr(e, "jmp");
                format!("{next} = {guard}.jump({idx}, {t});\ngoto {cont};\n")
            }
            JmpForm::Plus(e) => {
                let t = self.int_expr(e, "jmp");
                format!("{next} = {guard}.jump({idx}, scrub::rt::iadd({idx}, {t}));\ngoto {cont};\n")
            }
            JmpForm::Minus(e) => {
                let t = self.int_expr(e, "jmp");
                format!("{next} = {guard}.jump({idx}, scrub::rt::isub({idx}, {t}));\ngoto {cont};\n")
            }
            JmpForm::ToNext(cond) | JmpForm::ToPrev(cond) => {
                let forward = matches!(form, JmpForm::ToNext(_));
                let id = self.next_id();
                let j = format!("j_{id}");
                let ctx_i = self.ctxs.len().saturating_sub(1);
                self.overrides.push(CurOverride { ctx: ctx_i, idx: j.clone(), checked: false });
                let c = self.cond_code(cond);
                self.overrides.pop();
                if forward {
                    format!("{{ int64_t {j} = {idx} + 1; for (; {j} < {rows}; ++{j}) {{ if ({c}) break; }} {next} = {guard}.jump({idx}, {j}); }}\ngoto {cont};\n")
                } else {
                    format!("{{ int64_t {j} = {idx} - 1; for (; {j} >= 0; --{j}) {{ if ({c}) break; }} if ({j} < 0) throw std::runtime_error(\"jmp to prev: no earlier row matches\"); {next} = {guard}.jump({idx}, {j}); }}\ngoto {cont};\n")
                }
            }
        }
    }

    // ───────── branch give ─────────

    fn st_give(&mut self, span: Span, vals: &[Expr]) -> String {
        if self.branch_gives.is_empty() {
            self.error(span, "E_GIVE", "`give` can only be used inside a `branch` or a `define`d function", None);
            return String::new();
        }
        let mut codes = Vec::new();
        let mut tys = Vec::new();
        for v in vals {
            let (c, t) = self.expr(v);
            codes.push(c);
            tys.push(t);
        }
        self.branch_gives.last_mut().unwrap().push((span.line, tys.clone()));
        match codes.len() {
            0 => "return;\n".into(),
            1 => format!("return {};\n", codes[0]),
            _ => format!("return std::make_tuple({});\n", codes.join(", ")),
        }
    }

    // ───────── record ─────────

    fn st_record(&mut self, span: Span, table: &str, fields: &[RecordField]) -> String {
        let mut vals = Vec::new();
        for f in fields {
            let e = match &f.value {
                Some(e) => e.clone(),
                None => Expr::new(f.span, ExprKind::Ident(f.name.clone())),
            };
            let (c, t) = self.expr(&e);
            vals.push((f.name.clone(), c, t, f.span));
        }
        match self.recs.get(table) {
            None => {
                if self.datasets.contains_key(table) || self.lookup(table).is_some() {
                    self.error(span, "E_DUP_NAME", format!("`{table}` is already used for something else"), None);
                    return String::new();
                }
                let id = self.next_id();
                let cpp = format!("r_{table}");
                let flds: Vec<(String, Ty, u32)> = vals.iter().map(|(n, _, t, _)| (n.clone(), t.clone(), span.line)).collect();
                self.recs.insert(table.to_string(), RecInfo { cpp: cpp.clone(), fields: flds });
                let _ = id;
                self.assigned_globals.insert(format!("table:{table}"));
            }
            Some(info) => {
                if info.fields.len() != vals.len() || info.fields.iter().zip(vals.iter()).any(|(a, b)| a.0 != b.0) {
                    let first_line = info.fields.first().map(|f| f.2).unwrap_or(0);
                    let want: Vec<&str> = info.fields.iter().map(|f| f.0.as_str()).collect();
                    self.error(span, "E_RECORD", format!("`record {table}` must use the same fields as before ({}), as set on line {first_line}", want.join(", ")), None);
                    return String::new();
                }
                let mut bad = Vec::new();
                for (a, b) in info.fields.iter().zip(vals.iter()) {
                    let ok = a.1 == b.2 || (a.1.is_float() && b.2.is_num()) || (a.1.is_int() && b.2.is_int()) || (a.1 == Ty::Text && b.2 == Ty::Text);
                    if !ok {
                        bad.push((a.0.clone(), a.1.name(), b.2.name(), a.2));
                    }
                }
                for (n, was, now, line) in bad {
                    self.error(span, "E_RECORD", format!("field `{n}` of `{table}` was {was} (line {line}) but is {now} here"), None);
                }
            }
        }
        let cpp = self.recs[table].cpp.clone();
        let args: Vec<String> = vals.iter().map(|(_, c, t, _)| if *t == Ty::Text { format!("std::string({c})") } else { c.clone() }).collect();
        format!("{cpp}.row({});\n", args.join(", "))
    }

    fn st_record_row(&mut self, span: Span, table: &str) -> String {
        let Some(ctx) = self.ctxs.last() else {
            self.error(span, "E_RECORD", "`record row` needs a current row (use it inside `over`)", None);
            return String::new();
        };
        let cols: Vec<(String, String)> = ctx.schema.cols.clone();
        let fields: Vec<RecordField> = cols.iter().map(|(n, _)| RecordField { name: n.clone(), value: None, span }).collect();
        self.st_record(span, table, &fields)
    }

    // ───────── save / plot / chart ─────────

    fn st_save(&mut self, span: Span, table: &Expr, path: &Expr) -> String {
        let (tc, tt) = self.expr(table);
        let Ty::Table(schema) = &tt else {
            self.error(span, "E_TYPE", format!("`save` needs a table, found {}", tt.name()), None);
            return String::new();
        };
        let (pc, pt) = self.text_expr(path);
        let _ = pt;
        self.deterministic = false;
        // A reserved word used as a column name carries a trailing `_` inside Scrub (a CSV's `time` is `time_`); the file
        // gets the plain header back, so a saved file loads again with the same column names.
        let renames: Vec<String> = schema
            .cols
            .iter()
            .filter_map(|(n, _)| n.strip_suffix('_').filter(|stem| crate::lexer::is_reserved(stem)).map(|stem| format!("{{{}, {}}}", cpp_str(n), cpp_str(stem))))
            .collect();
        if renames.is_empty() {
            format!("scrub::rt::save_table({tc}, {pc});\n")
        } else {
            format!("scrub::rt::save_table({tc}, {pc}, {{{}}});\n", renames.join(", "))
        }
    }

    pub fn text_expr(&mut self, e: &Expr) -> (String, Ty) {
        let (c, t) = self.expr(e);
        if t == Ty::Text {
            (c, t)
        } else {
            self.error(e.span, "E_TYPE", format!("expected text, found {}", t.name()), None);
            ("\"\"".into(), Ty::Text)
        }
    }

    fn plot_layer(&mut self, p: &PlotStmt, id: u32) -> String {
        let (tc, tt) = self.expr(&p.table);
        let Ty::Table(schema) = tt else {
            self.error(p.table.span, "E_TYPE", format!("`plot` needs a table, found {}", tt.name()), None);
            return String::new();
        };
        // A chart type names the columns it draws by role (`time`, `open`, `x`, `y`, ...): the roles of its `takes` line
        // are required, those of its `optional` lines are drawn when a column fills them. Without `using` each role is
        // looked up as a column of that name (optional roles only when such a column exists); with `using` the listed
        // columns fill the roles in order, required ones first.
        let Some(required) = self.req.resolver.chart_takes(&p.chart_type) else {
            self.error(p.span, "E_CHART_TYPE", format!("unknown chart type `{}`", p.chart_type), Some("chart types are the names of `.chart` files (line, bar, candles, ...)".into()));
            return String::new();
        };
        let optional = self.req.resolver.chart_optional(&p.chart_type);
        let all_roles: Vec<String> = required.iter().chain(optional.iter()).cloned().collect();
        if !p.using.is_empty() && p.using.len() < required.len() {
            self.error(
                p.span,
                "E_PLOT_COLUMN",
                format!("chart `{}` takes {} columns ({}) but `using` lists {}", p.chart_type, required.len(), required.join(", "), p.using.len()),
                Some("add the missing columns to `using`, or drop `using` to pick columns by those names".into()),
            );
            return String::new();
        }
        if p.using.len() > all_roles.len() {
            self.error(
                p.span,
                "E_PLOT_COLUMN",
                format!("chart `{}` takes at most {} columns ({}) but `using` lists {}", p.chart_type, all_roles.len(), all_roles.join(", "), p.using.len()),
                Some("remove the extra columns from `using`".into()),
            );
            return String::new();
        }
        // A reserved column name carries a trailing `_` in the table (a CSV's `time` is `time_`), so a role or name
        // resolves to that column when the plain name is absent.
        let resolve = |c: &str| -> String {
            if schema.find(c).is_none() && schema.find(&format!("{c}_")).is_some() { format!("{c}_") } else { c.to_string() }
        };
        // (role, column) pairs
        let pairs: Vec<(String, String)> = if p.using.is_empty() {
            let mut v: Vec<(String, String)> = required.iter().map(|r| (r.clone(), resolve(r))).collect();
            for r in &optional {
                let c = resolve(r);
                if schema.find(&c).is_some() {
                    v.push((r.clone(), c));
                }
            }
            v
        } else {
            p.using.iter().enumerate().map(|(k, c)| (all_roles[k].clone(), resolve(c))).collect()
        };
        for (_, c) in &pairs {
            if schema.find(c).is_none() {
                let needs = required.join(", ");
                self.error(p.span, "E_PLOT_COLUMN", format!("the table has no column `{c}` (chart `{}` needs: {needs})", p.chart_type), Some("use `using a, b, c` to choose columns".into()));
            }
        }
        let from = p.from.as_ref().map(|e| self.int_expr(e, "from")).unwrap_or_else(|| "0".into());
        let to = p.to.as_ref().map(|e| self.int_expr(e, "to")).unwrap_or_else(|| "-1".into());
        let mut out = String::new();
        let _ = writeln!(out, "scrub::rt::PlotLayer pl_{id}({});", cpp_str(&p.chart_type));
        let cl: Vec<String> = pairs.iter().map(|(r, c)| format!("{{{}, {}}}", cpp_str(r), cpp_str(c))).collect();
        let _ = writeln!(out, "pl_{id}.from_table({tc}, {{{}}}, {from}, {to});", cl.join(", "));
        for (k, v) in &p.options {
            let (c, t) = self.expr(v);
            let m = match t {
                Ty::Text => "opt_str",
                Ty::Bool => "opt_bool",
                t if t.is_num() => "opt_num",
                _ => {
                    self.error(v.span, "E_TYPE", format!("chart option `{k}` must be text, a number or true/false"), None);
                    continue;
                }
            };
            let _ = writeln!(out, "pl_{id}.{m}({}, {c});", cpp_str(k));
        }
        out
    }

    fn st_plot(&mut self, p: &PlotStmt, _chart: Option<u32>) -> String {
        let id = self.next_id();
        let layer = self.plot_layer(p, id);
        format!("{{\n{layer}scrub::rt::plot_emit(pl_{id});\n}}\n")
    }

    fn st_chart(&mut self, title: &Expr, plots: &[PlotStmt]) -> String {
        let (tc, _) = self.text_expr(title);
        let cid = self.next_id();
        let mut out = format!("{{\nscrub::rt::Chart ch_{cid}({tc});\n");
        for p in plots {
            let id = self.next_id();
            let layer = self.plot_layer(p, id);
            let _ = write!(out, "{{\n{layer}ch_{cid}.add(pl_{id});\n}}\n");
        }
        let _ = writeln!(out, "ch_{cid}.emit();\n}}");
        out
    }

    // ───────── program assembly ─────────

    fn finish(self, body: String) -> CompileOutput {
        let mut inc = String::from("#include <scrub/rt.hpp>\n");
        for h in &self.includes {
            let _ = writeln!(inc, "#include <{h}>");
        }
        let mut globals = String::new();
        for (cpp, ty) in &self.globals {
            if matches!(ty, Ty::Int | Ty::Int32 | Ty::Time | Ty::Clock | Ty::Bool | Ty::Float | Ty::Float32) {
                let _ = writeln!(globals, "static {} {cpp} = {};", ty.cpp(), if *ty == Ty::Bool { "false" } else { "0" });
            } else {
                let _ = writeln!(globals, "static {} {cpp};", ty.cpp());
            }
        }
        for (name, r) in &self.recs {
            if r.fields.iter().all(|f| f.2 == 0) && self.req.session.map(|s| s.tables.contains_key(name)).unwrap_or(false) {
                // table restored from the session: schema known
            }
            let fields: Vec<String> = r.fields.iter().map(|(n, t, _)| format!("{{{}, {}}}", cpp_str(n), dtype_enum(ty_dtype(t)))).collect();
            let _ = writeln!(globals, "static scrub::rt::Rec {}({}, {{{}}});", r.cpp, cpp_str(name), fields.join(", "));
        }
        // session load / save
        let mut pre = String::new();
        let mut post = String::new();
        if self.req.mode == Mode::Cell {
            for name in &self.referenced_globals {
                if self.req.session.map(|s| s.vars.contains_key(name)).unwrap_or(false) {
                    let _ = writeln!(pre, "scrub::rt::sess_load({}, g_{name});", cpp_str(name));
                }
            }
            for (name, r) in &self.recs {
                if self.req.session.map(|s| s.tables.contains_key(name)).unwrap_or(false) {
                    let _ = writeln!(pre, "scrub::rt::sess_load_table({}, {});", cpp_str(name), r.cpp);
                }
                if self.assigned_globals.contains(&format!("table:{name}")) || self.req.session.map(|s| s.tables.contains_key(name)).unwrap_or(false) {
                    let _ = writeln!(post, "scrub::rt::sess_save_table({}, {});", cpp_str(name), r.cpp);
                }
            }
            for name in &self.assigned_globals {
                if name.starts_with("table:") {
                    continue;
                }
                let _ = writeln!(post, "scrub::rt::sess_save({}, g_{name});", cpp_str(name));
            }
            // datasets restored from the session are loaded lazily by alias
            if let Some(sess) = self.req.session {
                for alias in sess.datasets.keys() {
                    if self.datasets.get(alias).map(|d| !d.used.is_empty()).unwrap_or(false) {
                        let _ = writeln!(pre, "d_{alias} = scrub::rt::load_dataset({});", cpp_str(alias));
                    }
                }
            }
        }
        let needs_value = [&body, &globals, &self.func_code, &pre, &post].iter().any(|s| s.contains("scrub::Value") || s.contains("from_any") || s.contains("scrub::rt::sess_") || s.contains("scrub::rt::any_") || s.contains("scrub::rt::py_") || s.contains("scrub::rt::truthy"));
        if needs_value {
            inc.insert_str("#include <scrub/rt.hpp>\n".len(), "#include <scrub/rt_value.hpp>\n");
        }
        let mut cpp = String::new();
        cpp.push_str(&inc);
        cpp.push_str("namespace {\n");
        cpp.push_str(&globals);
        cpp.push_str(&self.func_code);
        cpp.push_str("}  // namespace\n");
        let _ = write!(cpp, "int main() {{\n  return scrub::rt::run([&]() {{\n{pre}{body}{post}  }});\n}}\n");

        // symbols after compile
        let mut symbols = self.req.session.cloned().unwrap_or_default();
        for (name, info) in &self.global_map {
            symbols.vars.insert(name.clone(), info.ty.symbol_text());
        }
        for (name, r) in &self.recs {
            symbols.tables.insert(name.clone(), r.fields.iter().map(|(n, t, _)| ColumnSchema { name: n.clone(), dtype: ty_dtype(t).into() }).collect());
        }
        for du in &self.dataset_uses {
            if let Some(d) = self.datasets.get(&du.alias) {
                let schema = DatasetSchema {
                    columns: d.schema.cols.iter().map(|(n, t)| ColumnSchema { name: n.clone(), dtype: t.clone() }).collect(),
                    primary_time: d.schema.primary_time.clone(),
                    rows: None,
                };
                symbols.datasets.insert(du.alias.clone(), (du.clone(), schema));
            }
        }
        for p in &self.python_uses {
            symbols.python.insert(p.alias.clone(), p.clone());
        }
        // accumulate defines for later cells
        let mut defs = symbols.defs.clone();
        if self.req.mode == Mode::Cell {
            if let Some(extra) = extract_defines(self.req.source) {
                defs.push_str(&extra);
            }
        }
        symbols.defs = defs;

        let mut datasets = self.dataset_uses.clone();
        for d in &mut datasets {
            if let Some(info) = self.datasets.get(&d.alias) {
                d.columns = if info.used.contains("*") {
                    info.schema.cols.iter().map(|(n, _)| n.clone()).collect()
                } else {
                    info.used.iter().cloned().collect()
                };
            }
        }
        let uses_python = !self.python_uses.is_empty();
        let mut link_flags = Vec::new();
        if uses_python {
            link_flags.push("-lws2_32".to_string());
        }
        CompileOutput { cpp, ok: true, diagnostics: self.diags, datasets, python: self.python_uses, link_flags, symbols, uses_python, deterministic: self.deterministic }
    }
}

fn vty_override(_slot: &mut Option<Ty>, _t: &Ty) {}

/// Source text of all `define ... end` blocks at the top level (for replay in later cells).
fn extract_defines(src: &str) -> Option<String> {
    let parsed = parser::parse(src);
    let lines: Vec<&str> = src.lines().collect();
    let mut out = String::new();
    for st in &parsed.program.stmts {
        if let StmtKind::Define { .. } = st.kind {
            let a = st.span.line.saturating_sub(1) as usize;
            let b = (st.span.end_line as usize).min(lines.len());
            if a < b {
                out.push_str(&lines[a..b].join("\n"));
                out.push('\n');
            }
        }
    }
    if out.is_empty() { None } else { Some(out) }
}
