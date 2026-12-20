// Shared helpers for the parser and formatter tests: S-expression printers for the AST, parse helpers,
// span stripping and repository paths.
#![allow(dead_code)]

use scrub_lang::api::Diagnostic;
use scrub_lang::ast::*;
use scrub_lang::parser::{parse_with, ParseResult};

/// These tests are about the shape of the syntax tree, so they use the legacy mode where `;` is optional.
/// The `;` rule itself is tested in semicolons.rs.
fn parse(src: &str) -> ParseResult {
    parse_with(src, true)
}
use std::path::PathBuf;

// ---- repository paths ---------------------------------------------------------------------------------

pub fn repo_root() -> PathBuf {
    let mut p = PathBuf::from(env!("CARGO_MANIFEST_DIR"));
    loop {
        if p.join("docs").join("SPEC.md").exists() && p.join("crates").join("scrub-lang").exists() {
            return p;
        }
        if !p.pop() {
            panic!("repository root not found from {}", env!("CARGO_MANIFEST_DIR"));
        }
    }
}

// ---- type / format printers -------------------------------------------------------------------------

pub fn ty(t: &TypeRef) -> String {
    match t {
        TypeRef::Int => "int".into(),
        TypeRef::Float => "float".into(),
        TypeRef::Bool => "bool".into(),
        TypeRef::Text => "text".into(),
        TypeRef::Time => "time".into(),
        TypeRef::Clock => "clock".into(),
        TypeRef::Table => "table".into(),
        TypeRef::Any => "any".into(),
        TypeRef::Matrix => "matrix".into(),
        TypeRef::List(i) => format!("list<{}>", ty(i)),
        TypeRef::PinnedInt32 => "!int".into(),
        TypeRef::PinnedInt64 => "!long".into(),
        TypeRef::PinnedFloat32 => "!float".into(),
        TypeRef::PinnedFloat64 => "!double".into(),
    }
}

pub fn fmt_spec(f: &FmtSpec) -> String {
    match f {
        FmtSpec::Percent => "percent".into(),
        FmtSpec::Money => "money".into(),
        FmtSpec::Sci => "sci".into(),
        FmtSpec::Int => "int".into(),
        FmtSpec::Text => "text".into(),
        FmtSpec::Date => "date".into(),
        FmtSpec::Time => "time".into(),
        FmtSpec::Clock => "clock".into(),
        FmtSpec::Places(n) => format!("places:{}", n),
    }
}

// ---- expressions ------------------------------------------------------------------------------------

fn bin_name(op: BinOp) -> &'static str {
    match op {
        BinOp::Add => "+",
        BinOp::Sub => "-",
        BinOp::Mul => "*",
        BinOp::Div => "/",
        BinOp::IDiv => "div",
        BinOp::Mod => "mod",
        BinOp::Pow => "^",
        BinOp::And => "and",
        BinOp::Or => "or",
        BinOp::Eq => "==",
        BinOp::Ne => "!=",
        BinOp::Lt => "<",
        BinOp::Le => "<=",
        BinOp::Gt => ">",
        BinOp::Ge => ">=",
    }
}

fn join(items: impl Iterator<Item = String>) -> String {
    items.collect::<Vec<_>>().join(" ")
}

fn blk(b: &[Stmt]) -> String {
    format!("[{}]", join(b.iter().map(sxs)))
}

pub fn sx(e: &Expr) -> String {
    use ExprKind::*;
    match &e.kind {
        Int(v) => v.to_string(),
        Float(v) => format!("{:?}", v),
        Bool(b) => b.to_string(),
        Text(parts) => {
            if parts.is_empty() {
                "\"\"".into()
            } else if parts.len() == 1 && matches!(parts[0], StrPart::Lit(_)) {
                match &parts[0] {
                    StrPart::Lit(s) => format!("{:?}", s),
                    _ => unreachable!(),
                }
            } else {
                let items = parts.iter().map(|p| match p {
                    StrPart::Lit(s) => format!("{:?}", s),
                    StrPart::Interp { expr, fmt } => match fmt {
                        Some(f) => format!("{{{}|{}}}", sx(expr), fmt_spec(f)),
                        None => format!("{{{}}}", sx(expr)),
                    },
                });
                format!("(text {})", join(items))
            }
        }
        Clock(n) => format!("clock({})", n),
        Date(n) => format!("date({})", n),
        List(items) => format!("(list{}{})", if items.is_empty() { "" } else { " " }, join(items.iter().map(sx))),
        Ident(n) => n.clone(),
        Outer(n) => format!("(outer {})", n),
        Field(b, n) => format!("(. {} {})", sx(b), n),
        Call { path, args } => format!("(call {}{}{})", path.join("."), if args.is_empty() { "" } else { " " }, join(args.iter().map(sx))),
        Unary(UnOp::Neg, x) => format!("(neg {})", sx(x)),
        Unary(UnOp::Not, x) => format!("(not {})", sx(x)),
        Binary(op, a, b) => format!("({} {} {})", bin_name(*op), sx(a), sx(b)),
        Between { x, lo, hi, negated } => {
            format!("({} {} {} {})", if *negated { "not-between" } else { "between" }, sx(x), sx(lo), sx(hi))
        }
        Before { a, b } => format!("(before {} {})", sx(a), sx(b)),
        After { a, b } => format!("(after {} {})", sx(a), sx(b)),
        Crosses { a, b, above } => format!("(crosses-{} {} {})", if *above { "above" } else { "below" }, sx(a), sx(b)),
        In { x, list, negated } => format!("({} {} {})", if *negated { "not-in" } else { "in" }, sx(x), sx(list)),
        IsNan { x, negated } => format!("({} {})", if *negated { "is-not-nan" } else { "is-nan" }, sx(x)),
        At { expr, index } => format!("(at {} {})", sx(expr), sx(index)),
        Ago { expr, n } => format!("(ago {} {})", sx(expr), sx(n)),
        As { expr, target } => match target {
            AsTarget::Type(t) => format!("(as {} {})", sx(expr), ty(t)),
            AsTarget::Fmt(f) => format!("(as {} fmt:{})", sx(expr), fmt_spec(f)),
        },
        Branch { at, in_table, body, otherwise } => {
            let mut s = format!("(branch {}", sx(at));
            if let Some(t) = in_table {
                s += &format!(" in {}", sx(t));
            }
            s += &format!(" {}", blk(body));
            if let Some(o) = otherwise {
                s += &format!(" otherwise {}", blk(o));
            }
            s + ")"
        }
        Where { table, cond } => format!("(where {} {})", sx(table), sx(cond)),
        Sort { table, keys } => format!(
            "(sort {} {})",
            sx(table),
            join(keys.iter().map(|(k, d)| if *d { format!("{}:desc", k) } else { k.clone() }))
        ),
        FirstN { n, table, last } => format!("({} {} {})", if *last { "last" } else { "first" }, sx(n), sx(table)),
        With { table, cols } => {
            format!("(with {} {})", sx(table), join(cols.iter().map(|(n, v)| format!("({} {})", n, sx(v)))))
        }
        Select { table, items } => format!(
            "(select {} {})",
            sx(table),
            join(items.iter().map(|(n, v)| match v {
                Some(v) => format!("({} {})", n, sx(v)),
                None => n.clone(),
            }))
        ),
        Drop { table, cols } => format!("(drop {} {})", sx(table), cols.join(" ")),
        Rename { table, pairs } => {
            format!("(rename {} {})", sx(table), join(pairs.iter().map(|(a, b)| format!("({} {})", a, b))))
        }
        Summarize { table, by, aggs } => {
            let mut s = format!("(summarize {}", sx(table));
            if !by.is_empty() {
                s += &format!(" by:{}", by.join(","));
            }
            for (n, v) in aggs {
                s += &format!(" ({} {})", n, sx(v));
            }
            s + ")"
        }
        Join { a, b, on, left } => {
            format!("(join {} {} on:{}{})", sx(a), sx(b), on.join(","), if *left { " left" } else { "" })
        }
        Stack { a, b } => format!("(stack {} {})", sx(a), sx(b)),
        Describe(t) => format!("(describe {})", sx(t)),
        MatrixOf(cols) => format!("(matrix {})", join(cols.iter().map(sx))),
    }
}

fn plot_sx(p: &PlotStmt) -> String {
    let mut s = format!("(plot {} {}", p.chart_type, sx(&p.table));
    if !p.using.is_empty() {
        s += &format!(" using:{}", p.using.join(","));
    }
    if let Some(f) = &p.from {
        s += &format!(" from:{}", sx(f));
    }
    if let Some(t) = &p.to {
        s += &format!(" to:{}", sx(t));
    }
    if !p.options.is_empty() {
        s += &format!(" with:{}", p.options.iter().map(|(k, v)| format!("{}={}", k, sx(v))).collect::<Vec<_>>().join(","));
    }
    s + ")"
}

pub fn sxs(s: &Stmt) -> String {
    use StmtKind::*;
    match &s.kind {
        Load { path, alias, tz, using, roll, book } => {
            let mut o = format!("(load {} as:{}", sx(path), alias);
            if let Some(t) = tz {
                o += &format!(" tz:{:?}", t);
            }
            if let Some(u) = using {
                o += &format!(" using:{}", sx(u));
            }
            if let Some(r) = roll {
                o += &format!(" roll:{:?}", r);
            }
            if let Some(r) = book {
                o += &format!(" book:{:?}", r);
            }
            o + ")"
        }
        UsePython { target, is_module, alias } => {
            format!("(use-python{} {:?} as:{})", if *is_module { "-module" } else { "" }, target, alias)
        }
        Assign { targets, decl, op, value } => {
            let opn = match op {
                AssignOp::Set => "=",
                AssignOp::Add => "+=",
                AssignOp::Sub => "-=",
                AssignOp::Mul => "*=",
                AssignOp::Div => "/=",
            };
            let t = targets
                .iter()
                .map(|t| match t {
                    Target::Var(n) => n.clone(),
                    Target::Outer(n) => format!("outer.{}", n),
                })
                .collect::<Vec<_>>()
                .join(",");
            match decl {
                Some(d) => format!("({} {} {} {})", opn, ty(d), t, sx(value)),
                None => format!("({} {} {})", opn, t, sx(value)),
            }
        }
        Over { table, from, to, step, body } => {
            let mut o = format!("(over {}", sx(table));
            if let Some(f) = from {
                o += &format!(" from:{}", sx(f));
            }
            if let Some(t) = to {
                o += &format!(" to:{}", sx(t));
            }
            if let Some(st) = step {
                o += &format!(" step:{}", sx(st));
            }
            o + &format!(" {})", blk(body))
        }
        Walk { limit, step, body } => {
            let mut o = "(walk".to_string();
            if let Some(l) = limit {
                o += &format!(" limit:{}", sx(l));
            }
            if let Some(st) = step {
                o += &format!(" step:{}", sx(st));
            }
            o + &format!(" {})", blk(body))
        }
        When { arms, otherwise } => {
            let mut o = "(when".to_string();
            for (c, b) in arms {
                o += &format!(" ({} {})", sx(c), blk(b));
            }
            if let Some(b) = otherwise {
                o += &format!(" (otherwise {})", blk(b));
            }
            o + ")"
        }
        Repeat { count, body } => format!("(repeat {} {})", sx(count), blk(body)),
        While { cond, body } => format!("(while {} {})", sx(cond), blk(body)),
        ForEach { var, iter, body } => format!("(for {} {} {})", var, sx(iter), blk(body)),
        Jmp(f) => match f {
            JmpForm::Abs(e) => format!("(jmp {})", sx(e)),
            JmpForm::Plus(e) => format!("(jmp+ {})", sx(e)),
            JmpForm::Minus(e) => format!("(jmp- {})", sx(e)),
            JmpForm::ToNext(e) => format!("(jmp-next {})", sx(e)),
            JmpForm::ToPrev(e) => format!("(jmp-prev {})", sx(e)),
        },
        Skip => "(skip)".into(),
        Stop => "(stop)".into(),
        Give(v) => format!("(give{}{})", if v.is_empty() { "" } else { " " }, join(v.iter().map(sx))),
        Record { table, fields } => format!(
            "(record {} {})",
            table,
            join(fields.iter().map(|f| match &f.value {
                Some(v) => format!("({} {})", f.name, sx(v)),
                None => f.name.clone(),
            }))
        ),
        RecordRow { table } => format!("(record-row {})", table),
        Define { name, params, ret, body } => {
            let ps = params
                .iter()
                .map(|p| match &p.ty {
                    Some(t) => format!("{}:{}", ty(t), p.name),
                    None => p.name.clone(),
                })
                .collect::<Vec<_>>()
                .join(",");
            let r = match ret {
                Some(t) => format!(" gives:{}", ty(t)),
                None => String::new(),
            };
            format!("(define {} ({}){} {})", name, ps, r, blk(body))
        }
        Say(e) => format!("(say {})", sx(e)),
        Show(e) => format!("(show {})", sx(e)),
        Debug(e) => format!("(debug {})", sx(e)),
        Save { table, path } => format!("(save {} {})", sx(table), sx(path)),
        Plot(p) => plot_sx(p),
        Chart { title, plots } => format!("(chart {} {})", sx(title), join(plots.iter().map(plot_sx))),
        ExprStmt(e) => format!("(expr {})", sx(e)),
    }
}

pub fn sx_program(p: &Program) -> String {
    join(p.stmts.iter().map(sxs))
}

// ---- parse helpers ------------------------------------------------------------------------------------

pub fn pr(src: &str) -> ParseResult {
    parse(src)
}

pub fn render_diags(ds: &[Diagnostic]) -> String {
    ds.iter()
        .map(|d| format!("{}:{} [{}] {}{}", d.line, d.col, d.code, d.message, d.hint.as_ref().map(|h| format!(" (hint: {})", h)).unwrap_or_default()))
        .collect::<Vec<_>>()
        .join("\n")
}

/// Parse and require zero diagnostics.
pub fn ok(src: &str) -> Program {
    let r = parse(src);
    assert!(r.diagnostics.is_empty(), "unexpected diagnostics for {:?}:\n{}", src, render_diags(&r.diagnostics));
    r.program
}

/// S-expression of a whole program.
pub fn prog(src: &str) -> String {
    sx_program(&ok(src))
}

/// S-expression of one expression (parsed as the right-hand side of an assignment).
pub fn ex(src: &str) -> String {
    let p = ok(&format!("v = {}", src));
    assert_eq!(p.stmts.len(), 1, "expected one statement for {:?}", src);
    match &p.stmts[0].kind {
        StmtKind::Assign { value, .. } => sx(value),
        other => panic!("not an assignment: {:?}", other),
    }
}

pub fn diags(src: &str) -> Vec<Diagnostic> {
    parse(src).diagnostics
}

/// Diagnostics as "line:col message" lines (hints excluded).
pub fn errs(src: &str) -> Vec<String> {
    diags(src).iter().map(|d| format!("{}:{} {}", d.line, d.col, d.message)).collect()
}

/// First diagnostic, panicking if there is none.
pub fn first_err(src: &str) -> Diagnostic {
    let mut d = diags(src);
    assert!(!d.is_empty(), "expected a diagnostic for {:?}", src);
    d.remove(0)
}

/// Debug text of a program with all `span: Span { ... }` parts removed (for AST equality ignoring positions).
pub fn strip_spans(program: &Program) -> String {
    let s = format!("{:?}", program);
    let mut out = String::with_capacity(s.len());
    let mut rest = s.as_str();
    while let Some(i) = rest.find("span: Span {") {
        out.push_str(&rest[..i]);
        let after = &rest[i..];
        let close = after.find('}').expect("unterminated span");
        rest = &after[close + 1..];
        if let Some(r) = rest.strip_prefix(", ") {
            rest = r;
        }
    }
    out.push_str(rest);
    out
}

// ---- table-driven test macros -------------------------------------------------------------------------

/// `expr_tests! { name: "source" => "(sexp)", ... }` creates one #[test] per row.
macro_rules! expr_tests {
    ($($name:ident: $src:expr => $want:expr),* $(,)?) => {
        $( #[test] fn $name() { assert_eq!(common::ex($src), $want); } )*
    };
}

/// `prog_tests! { name: "source" => "(sexp) (sexp)", ... }`
macro_rules! prog_tests {
    ($($name:ident: $src:expr => $want:expr),* $(,)?) => {
        $( #[test] fn $name() { assert_eq!(common::prog($src), $want); } )*
    };
}

/// `err_tests! { name: "source" => "line:col message", ... }` checks the first diagnostic.
macro_rules! err_tests {
    ($($name:ident: $src:expr => $want:expr),* $(,)?) => {
        $( #[test] fn $name() {
            let e = common::errs($src);
            assert!(!e.is_empty(), "no diagnostics for {:?}", $src);
            assert_eq!(e[0], $want, "all diagnostics: {:?}", e);
        } )*
    };
}
