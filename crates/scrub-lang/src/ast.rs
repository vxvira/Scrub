//! Scrub AST. The parser (lexer.rs/parser.rs) produces it; sema.rs and codegen.rs consume it.
//! Contract: docs/SPEC.md. Changes must be additive (new variants/fields with documented defaults).

use serde::{Deserialize, Serialize};

/// 1-based line/column range. `end_*` is exclusive (one past the last character). Columns count UTF-16 code units.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, Deserialize)]
pub struct Span {
    pub line: u32,
    pub col: u32,
    pub end_line: u32,
    pub end_col: u32,
}

impl Span {
    pub fn new(line: u32, col: u32, end_line: u32, end_col: u32) -> Self {
        Span { line, col, end_line, end_col }
    }
    /// Smallest span covering both.
    pub fn to(self, other: Span) -> Span {
        Span { line: self.line, col: self.col, end_line: other.end_line, end_col: other.end_col }
    }
}

#[derive(Clone, Debug, Default)]
pub struct Program {
    pub stmts: Vec<Stmt>,
}

#[derive(Clone, Debug)]
pub struct Stmt {
    pub span: Span,
    pub kind: StmtKind,
}

/// Type annotation written by the user.
#[derive(Clone, Debug, PartialEq)]
pub enum TypeRef {
    Int,
    Float,
    Bool,
    Text,
    Time,
    Clock,
    Table,
    Any,
    Matrix,
    List(Box<TypeRef>),
    /// `!int` int32, `!long` int64, `!float` float32, `!double` float64
    PinnedInt32,
    PinnedInt64,
    PinnedFloat32,
    PinnedFloat64,
}

#[derive(Clone, Debug)]
pub enum Target {
    /// `x`
    Var(String),
    /// `outer.x` (only valid inside a branch)
    Outer(String),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum AssignOp {
    Set,
    Add,
    Sub,
    Mul,
    Div,
}

#[derive(Clone, Debug)]
pub struct Param {
    pub name: String,
    pub ty: Option<TypeRef>,
    pub span: Span,
}

#[derive(Clone, Debug)]
pub struct RecordField {
    pub name: String,
    /// `None` means "the variable/column with this name".
    pub value: Option<Expr>,
    pub span: Span,
}

#[derive(Clone, Debug)]
pub enum JmpForm {
    /// `jmp expr`
    Abs(Expr),
    /// `jmp +expr`
    Plus(Expr),
    /// `jmp -expr`
    Minus(Expr),
    /// `jmp to next <cond>`
    ToNext(Expr),
    /// `jmp to prev <cond>`
    ToPrev(Expr),
}

#[derive(Clone, Debug)]
pub struct PlotStmt {
    pub chart_type: String,
    pub table: Expr,
    pub using: Vec<String>,
    pub from: Option<Expr>,
    pub to: Option<Expr>,
    pub options: Vec<(String, Expr)>,
    pub span: Span,
}

#[derive(Clone, Debug)]
pub enum StmtKind {
    /// `load "path" as name [tz "Zone"] [using "map.scrubmap"]`; `alias` defaults to the file stem
    Load { path: Expr, alias: String, tz: Option<String>, using: Option<Expr>, roll: Option<String>, book: Option<String> },
    /// `use python "file.py" as alias` (is_module = false) / `use python module "scipy.stats" as st`
    UsePython { target: String, is_module: bool, alias: String },
    /// `[type|!type] a[, b] = expr`, `x += e`. `targets.len() > 1` is a destructuring assignment (op must be Set).
    Assign { targets: Vec<Target>, decl: Option<TypeRef>, op: AssignOp, value: Expr },
    /// `over t [from e] [to e] [step e] ... end`
    Over { table: Expr, from: Option<Expr>, to: Option<Expr>, step: Option<Expr>, body: Vec<Stmt> },
    /// `walk [limit n] [step e] ... end` (only inside a branch)
    Walk { limit: Option<Expr>, step: Option<Expr>, body: Vec<Stmt> },
    /// `when c ... [otherwise when c ...] [otherwise ...] end`; the one-liner `when c then stmt` yields one arm.
    When { arms: Vec<(Expr, Vec<Stmt>)>, otherwise: Option<Vec<Stmt>> },
    Repeat { count: Expr, body: Vec<Stmt> },
    While { cond: Expr, body: Vec<Stmt> },
    ForEach { var: String, iter: Expr, body: Vec<Stmt> },
    Jmp(JmpForm),
    Skip,
    Stop,
    /// `give [a[, b...]]`
    Give(Vec<Expr>),
    /// `record name: f1, f2 = expr, ...` or `record row` (RecordRow)
    Record { table: String, fields: Vec<RecordField> },
    /// `record <table> : row` shorthand is not a thing; `record row` appends the whole current row to table `row_target`.
    RecordRow { table: String },
    Define { name: String, params: Vec<Param>, ret: Option<TypeRef>, body: Vec<Stmt> },
    Say(Expr),
    Show(Expr),
    Debug(Expr),
    Save { table: Expr, path: Expr },
    Plot(PlotStmt),
    /// `chart "title" ... end` (body contains only Plot statements)
    Chart { title: Expr, plots: Vec<PlotStmt> },
    /// A bare expression (function call, branch used as a statement, `describe t`, ...)
    ExprStmt(Expr),
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum UnOp {
    Neg,
    Not,
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BinOp {
    Add,
    Sub,
    Mul,
    Div,
    /// `div`
    IDiv,
    Mod,
    Pow,
    And,
    Or,
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
}

#[derive(Clone, Debug)]
pub struct Expr {
    pub span: Span,
    pub kind: ExprKind,
}

#[derive(Clone, Debug)]
pub enum StrPart {
    Lit(String),
    /// `{expr}` or `{expr as percent}`; `fmt` is the lower-case word(s) after `as`/`to`, e.g. "percent", "money", "places:2"
    Interp { expr: Box<Expr>, fmt: Option<FmtSpec> },
}

#[derive(Clone, Debug, PartialEq)]
pub enum FmtSpec {
    Percent,
    Money,
    Sci,
    Int,
    Text,
    Date,
    Time,
    Clock,
    /// `{x to 2 places}`
    Places(u32),
}

/// Target of an `as` conversion.
#[derive(Clone, Debug, PartialEq)]
pub enum AsTarget {
    Type(TypeRef),
    Fmt(FmtSpec),
}

#[derive(Clone, Debug)]
pub enum ExprKind {
    Int(i64),
    Float(f64),
    Bool(bool),
    /// string literal with optional interpolation
    Text(Vec<StrPart>),
    /// `09:30[:15]` -> ns since midnight
    Clock(i64),
    /// `2024-03-15` or `2024-03-15 09:30[:15]` -> ns since epoch (UTC)
    Date(i64),
    List(Vec<Expr>),
    Ident(String),
    /// `outer.name`
    Outer(String),
    /// `expr.field`
    Field(Box<Expr>, String),
    /// `name(args)` or `alias.fn(args)`. `callee` is a plain dotted path: ["avg"] or ["helpers", "score"]
    Call { path: Vec<String>, args: Vec<Expr> },
    Unary(UnOp, Box<Expr>),
    Binary(BinOp, Box<Expr>, Box<Expr>),
    /// `x is between lo and hi` / `x is not between ...`
    Between { x: Box<Expr>, lo: Box<Expr>, hi: Box<Expr>, negated: bool },
    /// `a is before b` / `a is after b`
    Before { a: Box<Expr>, b: Box<Expr> },
    After { a: Box<Expr>, b: Box<Expr> },
    /// `a crosses above b` / `a crosses below b`
    Crosses { a: Box<Expr>, b: Box<Expr>, above: bool },
    /// `x in [a, b]` / `x not in ...`
    In { x: Box<Expr>, list: Box<Expr>, negated: bool },
    /// `x is nan`, `x is not nan`
    IsNan { x: Box<Expr>, negated: bool },
    /// `expr at index`
    At { expr: Box<Expr>, index: Box<Expr> },
    /// `expr n ago`
    Ago { expr: Box<Expr>, n: Box<Expr> },
    /// `expr as <type|format>`
    As { expr: Box<Expr>, target: AsTarget },
    /// `[a, b = ] branch at idx [in table] ... [otherwise ...] end`
    Branch { at: Box<Expr>, in_table: Option<Box<Expr>>, body: Vec<Stmt>, otherwise: Option<Vec<Stmt>> },
    /// `t where cond`
    Where { table: Box<Expr>, cond: Box<Expr> },
    /// `sort t by a [desc], b`
    Sort { table: Box<Expr>, keys: Vec<(String, bool)> },
    /// `first n of t` / `last n of t`
    FirstN { n: Box<Expr>, table: Box<Expr>, last: bool },
    /// `t with a = e1, b = e2`
    With { table: Box<Expr>, cols: Vec<(String, Expr)> },
    /// `select t: a, b = expr`  (value None = existing column)
    Select { table: Box<Expr>, items: Vec<(String, Option<Expr>)> },
    /// `drop t: a, b`
    Drop { table: Box<Expr>, cols: Vec<String> },
    /// `rename t: old to new, ...`
    Rename { table: Box<Expr>, pairs: Vec<(String, String)> },
    /// `summarize t [by k1, k2]: n = count(), total = sum(x)`
    Summarize { table: Box<Expr>, by: Vec<String>, aggs: Vec<(String, Expr)> },
    /// `join a with b on k1, k2 [left]`
    Join { a: Box<Expr>, b: Box<Expr>, on: Vec<String>, left: bool },
    /// `stack a and b`
    Stack { a: Box<Expr>, b: Box<Expr> },
    /// `describe t`
    Describe(Box<Expr>),
    /// `matrix of a, b, c` (columns)
    MatrixOf(Vec<Expr>),
}

impl Expr {
    pub fn new(span: Span, kind: ExprKind) -> Expr {
        Expr { span, kind }
    }
}
