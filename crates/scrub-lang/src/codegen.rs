//! Expression code generation (identifiers, operators, calls, branches). Statements live in sema.rs,
//! table verbs in codegen_tbl.rs.

use crate::ast::*;
use crate::catalog::{FnEntry, Kind, PTy};
use crate::sema::*;
use std::fmt::Write as _;
use std::rc::Rc;

pub fn flit(v: f64) -> String {
    format!("{:?}", v)
}

pub fn ptype_ty(p: PTy) -> Ty {
    match p {
        PTy::Float => Ty::Float,
        PTy::Int => Ty::Int,
        PTy::Bool => Ty::Bool,
        PTy::Text => Ty::Text,
        PTy::Time => Ty::Time,
        PTy::Clock => Ty::Clock,
        PTy::Series => Ty::List(Box::new(Ty::Float)),
        PTy::Ints => Ty::List(Box::new(Ty::Int)),
        PTy::Texts => Ty::List(Box::new(Ty::Text)),
        PTy::Matrix => Ty::Matrix,
        PTy::Any => Ty::Any,
    }
}

fn ptype_cpp_scalar(p: PTy) -> &'static str {
    match p {
        PTy::Float => "double",
        PTy::Int | PTy::Time | PTy::Clock => "int64_t",
        PTy::Bool => "bool",
        PTy::Text => "std::string",
        _ => "double",
    }
}

pub fn unify_ty(a: &Ty, b: &Ty) -> Option<Ty> {
    if a == b {
        return Some(a.clone());
    }
    if a.is_num() && b.is_num() {
        return Some(if a.is_float() || b.is_float() { Ty::Float } else { Ty::Int });
    }
    match (a, b) {
        (Ty::List(x), Ty::List(y)) => unify_ty(x, y).map(|t| Ty::List(Box::new(t))),
        (Ty::Table(_), Ty::Table(_)) => Some(a.clone()),
        (Ty::Any, _) | (_, Ty::Any) => Some(Ty::Any),
        (Ty::Tuple(x), Ty::Tuple(y)) if x.len() == y.len() => {
            let mut out = Vec::new();
            for (p, q) in x.iter().zip(y.iter()) {
                out.push(unify_ty(p, q)?);
            }
            Some(Ty::Tuple(out))
        }
        _ => None,
    }
}

pub struct TRef {
    pub code: String,
    pub schema: Rc<Schema>,
    pub dataset: Option<String>,
}

fn schema_of_rec(r: &RecInfo) -> Rc<Schema> {
    Rc::new(Schema { cols: r.fields.iter().map(|(n, t, _)| (n.clone(), ty_dtype(t).to_string())).collect(), primary_time: None, tz: None })
}

fn list_ty_of_dtype(d: &str) -> (Ty, &'static str) {
    match d {
        "f64" | "f32" => (Ty::List(Box::new(Ty::Float)), "span_f64"),
        "i64" | "i32" => (Ty::List(Box::new(Ty::Int)), "span_i64"),
        "time" => (Ty::List(Box::new(Ty::Time)), "span_i64"),
        "bool" => (Ty::List(Box::new(Ty::Bool)), "span_bool"),
        _ => (Ty::List(Box::new(Ty::Text)), "span_text"),
    }
}

impl<'a> Gen<'a> {
    // ───────────── context helpers ─────────────

    pub fn owner(&self, ci: usize) -> usize {
        let mut c = ci;
        while let Some(s) = self.ctxs[c].share {
            c = s;
        }
        c
    }

    pub fn cur_idx(&self, ci: usize) -> (String, bool) {
        for o in self.overrides.iter().rev() {
            if o.ctx == ci {
                return (o.idx.clone(), o.checked);
            }
        }
        (self.ctxs[ci].idx.clone(), false)
    }

    fn col_ctx_for(&self, name: &str) -> Option<usize> {
        for ci in (0..self.ctxs.len()).rev() {
            if !self.ctxs[ci].hidden && self.ctxs[ci].schema.find(name).is_some() {
                return Some(ci);
            }
            if self.ctxs[ci].is_branch {
                break;
            }
        }
        None
    }

    fn time_ctx_for(&self) -> Option<(usize, String)> {
        for ci in (0..self.ctxs.len()).rev() {
            if !self.ctxs[ci].hidden {
                if let Some(pt) = &self.ctxs[ci].schema.primary_time {
                    if self.ctxs[ci].schema.find(pt).is_some() {
                        return Some((ci, pt.clone()));
                    }
                }
            }
            if self.ctxs[ci].is_branch {
                break;
            }
        }
        None
    }

    fn col_var(&mut self, ci: usize, col: &str) -> (String, String) {
        let oi = self.owner(ci);
        let dt = self.ctxs[oi].schema.find(col).unwrap_or("f64").to_string();
        if let Some(ds) = self.ctxs[oi].dataset.clone() {
            if let Some(d) = self.datasets.get_mut(&ds) {
                d.used.insert(col.to_string());
            }
        }
        if let Some((_, v)) = self.ctxs[oi].used.iter().find(|(c, _)| c == col) {
            return (v.clone(), dt);
        }
        let id = self.ctxs[oi].id;
        let k = self.ctxs[oi].used.len();
        let var = format!("c{id}_{k}");
        self.ctxs[oi].used.push((col.to_string(), var.clone()));
        (var, dt)
    }

    pub fn col_read(&mut self, ci: usize, col: &str) -> (String, Ty) {
        let (var, dt) = self.col_var(ci, col);
        let (idx, checked) = self.cur_idx(ci);
        let rows = self.ctxs[ci].rows.clone();
        match dt.as_str() {
            "f64" => (if checked { format!("scrub::rt::rd<double>({var}, {rows}, {idx})") } else { format!("{var}[{idx}]") }, Ty::Float),
            "f32" => (if checked { format!("scrub::rt::rd<double>({var}, {rows}, {idx})") } else { format!("static_cast<double>({var}[{idx}])") }, Ty::Float),
            "i64" => (if checked { format!("scrub::rt::rd<int64_t>({var}, {rows}, {idx})") } else { format!("{var}[{idx}]") }, Ty::Int),
            "i32" => (if checked { format!("scrub::rt::rd<int64_t>({var}, {rows}, {idx})") } else { format!("static_cast<int64_t>({var}[{idx}])") }, Ty::Int),
            "time" => (if checked { format!("scrub::rt::rd<int64_t>({var}, {rows}, {idx})") } else { format!("{var}[{idx}]") }, Ty::Time),
            "bool" => (if checked { format!("scrub::rt::rd_bool({var}, {rows}, {idx})") } else { format!("({var}[{idx}] != 0)") }, Ty::Bool),
            _ => (if checked { format!("{var}.at_or_empty({idx})") } else { format!("{var}.str({idx})") }, Ty::Text),
        }
    }

    pub(crate) fn mark_all(&mut self, dataset: &str) {
        if let Some(d) = self.datasets.get_mut(dataset) {
            d.used.insert("*".into());
        }
    }

    /// A table named directly (dataset, record table, table variable) without marking all columns as used.
    pub fn table_ref(&mut self, e: &Expr) -> Option<TRef> {
        if let ExprKind::Ident(n) = &e.kind {
            if let Some(v) = self.lookup(n) {
                if let Ty::Table(s) = &v.ty {
                    if !v.cpp.starts_with("rowref_") {
                        return Some(TRef { code: v.cpp.clone(), schema: s.clone(), dataset: None });
                    }
                }
                return None;
            }
            if self.col_ctx_for(n).is_some() {
                return None;
            }
            if let Some(d) = self.datasets.get(n) {
                return Some(TRef { code: d.cpp.clone(), schema: d.schema.clone(), dataset: Some(n.clone()) });
            }
            if let Some(r) = self.recs.get(n) {
                return Some(TRef { code: format!("{}.table()", r.cpp), schema: schema_of_rec(r), dataset: None });
            }
        }
        None
    }

    pub fn table_value(&mut self, e: &Expr, what: &str) -> Option<TRef> {
        if let Some(t) = self.table_ref(e) {
            return Some(t);
        }
        let (c, t) = self.expr(e);
        match t {
            Ty::Table(s) => Some(TRef { code: c, schema: s, dataset: None }),
            Ty::Any => Some(TRef { code: format!("scrub::rt::from_any<scrub::Table>({c})"), schema: Rc::new(Schema { cols: vec![], primary_time: None, tz: None }), dataset: None }),
            other => {
                self.error(e.span, "E_TYPE", format!("{what} needs a table, found {}", other.name()), None);
                None
            }
        }
    }

    /// Evaluate without side effects on diagnostics or hoisted declarations (used for overload typing).
    pub fn probe(&mut self, e: &Expr) -> (String, Ty) {
        let nd = self.diags.len();
        let marks: Vec<usize> = self.ctxs.iter().map(|c| c.decls.len()).collect();
        let uid = self.uid;
        let r = self.expr(e);
        self.diags.truncate(nd);
        for (c, m) in self.ctxs.iter_mut().zip(marks) {
            c.decls.truncate(m);
        }
        let _ = uid;
        r
    }

    // ───────────── expressions ─────────────

    pub fn expr_stmt(&mut self, e: &Expr) -> (String, Ty) {
        if let ExprKind::Branch { at, in_table, body, otherwise } = &e.kind {
            return self.branch(e.span, at, in_table, body, otherwise, false);
        }
        self.expr(e)
    }

    pub fn expr(&mut self, e: &Expr) -> (String, Ty) {
        match &e.kind {
            ExprKind::Int(v) => (format!("INT64_C({v})"), Ty::Int),
            ExprKind::Float(v) => (flit(*v), Ty::Float),
            ExprKind::Bool(b) => (b.to_string(), Ty::Bool),
            ExprKind::Text(parts) => self.text_lit(parts),
            ExprKind::Clock(ns) => (format!("INT64_C({ns})"), Ty::Clock),
            ExprKind::Date(ns) => (format!("INT64_C({ns})"), Ty::Time),
            ExprKind::List(items) => self.list_lit(e.span, items),
            ExprKind::Ident(n) => self.ident(e.span, n),
            ExprKind::Outer(n) => self.outer_ref(e.span, n),
            ExprKind::Field(b, f) => self.field(e.span, b, f),
            ExprKind::Call { path, args } => self.call(e.span, path, args),
            ExprKind::Unary(op, x) => self.unary(e.span, *op, x),
            ExprKind::Binary(op, a, b) => {
                let (ac, at) = self.expr(a);
                let (bc, bt) = self.expr(b);
                let rhs_lit = match &b.kind {
                    ExprKind::Int(v) => Some(*v),
                    _ => None,
                };
                self.binary_typed(e.span, *op, (&ac, &at), (&bc, &bt), rhs_lit).unwrap_or(("0".into(), Ty::Int))
            }
            ExprKind::Between { x, lo, hi, negated } => {
                let (xc, xt) = self.expr(x);
                let (lc, lt) = self.expr(lo);
                let (hc, ht) = self.expr(hi);
                let ok = (xt.is_num() && lt.is_num() && ht.is_num()) || (xt == lt && lt == ht && matches!(xt, Ty::Time | Ty::Clock | Ty::Text));
                if !ok {
                    self.error(e.span, "E_TYPE", format!("cannot test whether {} is between {} and {}", xt.name(), lt.name(), ht.name()), None);
                    return ("false".into(), Ty::Bool);
                }
                let c = format!("scrub::rt::between({xc}, {lc}, {hc})");
                (if *negated { format!("(!{c})") } else { c }, Ty::Bool)
            }
            ExprKind::Before { a, b } | ExprKind::After { a, b } => {
                let before = matches!(e.kind, ExprKind::Before { .. });
                let (ac, at) = self.expr(a);
                let (bc, bt) = self.expr(b);
                if at != bt || !matches!(at, Ty::Time | Ty::Clock) {
                    self.error(e.span, "E_TYPE", format!("`is {}` compares two times or two clock values, found {} and {}", if before { "before" } else { "after" }, at.name(), bt.name()), None);
                    return ("false".into(), Ty::Bool);
                }
                (format!("({ac} {} {bc})", if before { "<" } else { ">" }), Ty::Bool)
            }
            ExprKind::Crosses { a, b, above } => self.crosses(e.span, a, b, *above),
            ExprKind::In { x, list, negated } => {
                let (xc, xt) = self.expr(x);
                let (lc, lt) = self.expr(list);
                let ok = match &lt {
                    Ty::List(el) => **el == xt || (el.is_num() && xt.is_num()) || (**el == Ty::Any),
                    _ => false,
                };
                if !ok {
                    self.error(e.span, "E_TYPE", format!("cannot test whether {} is in {}", xt.name(), lt.name()), None);
                    return ("false".into(), Ty::Bool);
                }
                let c = format!("scrub::rt::in_list({xc}, {lc})");
                (if *negated { format!("(!{c})") } else { c }, Ty::Bool)
            }
            ExprKind::IsNan { x, negated } => {
                let (xc, xt) = self.expr(x);
                if !xt.is_float() && !xt.is_int() {
                    self.error(e.span, "E_TYPE", format!("`is nan` needs a number, found {}", xt.name()), None);
                    return ("false".into(), Ty::Bool);
                }
                let c = if xt.is_float() { format!("scrub::is_nan(static_cast<double>({xc}))") } else { format!("((void)({xc}), false)") };
                (if *negated { format!("(!{c})") } else { c }, Ty::Bool)
            }
            ExprKind::At { expr, index } => {
                let ic = self.int_expr(index, "at");
                self.at_expr(e.span, expr, ic)
            }
            ExprKind::Ago { expr, n } => {
                let nc = self.int_expr(n, "ago");
                let Some(ci) = self.ctxs.len().checked_sub(1) else {
                    self.error(e.span, "E_AGO", "`ago` needs a current row (use it inside `over`)", None);
                    return ("0".into(), Ty::Float);
                };
                let (idx, _) = self.cur_idx(ci);
                self.at_expr(e.span, expr, format!("({idx} - {nc})"))
            }
            ExprKind::As { expr, target } => self.as_expr(e.span, expr, target),
            ExprKind::Branch { at, in_table, body, otherwise } => self.branch(e.span, at, in_table, body, otherwise, true),
            ExprKind::MatrixOf(items) => {
                let mut parts = Vec::new();
                for it in items {
                    let (c, t) = self.expr(it);
                    match &t {
                        Ty::List(el) if el.is_num() || **el == Ty::Time => parts.push(format!("scrub::rt::to_vec_f({c})")),
                        _ => self.error(it.span, "E_TYPE", format!("`matrix of` needs lists of numbers, found {}", t.name()), None),
                    }
                }
                (format!("scrub::rt::matrix_of({{{}}})", parts.join(", ")), Ty::Matrix)
            }
            _ => self.table_verb(e),
        }
    }

    pub fn int_expr_checked(&mut self, e: &Expr, what: &str) -> String {
        self.int_expr(e, what)
    }

    // ───────────── literals ─────────────

    fn text_lit(&mut self, parts: &[StrPart]) -> (String, Ty) {
        if parts.is_empty() {
            return ("std::string()".into(), Ty::Text);
        }
        if parts.len() == 1 {
            if let StrPart::Lit(s) = &parts[0] {
                return (format!("std::string({})", cpp_str(s)), Ty::Text);
            }
        }
        let mut pieces = Vec::new();
        for p in parts {
            match p {
                StrPart::Lit(s) => pieces.push(cpp_str(s)),
                StrPart::Interp { expr, fmt } => {
                    let (c, t) = self.expr(expr);
                    pieces.push(self.format_piece(expr.span, c, t, fmt));
                }
            }
        }
        (format!("scrub::rt::cat({})", pieces.join(", ")), Ty::Text)
    }

    pub fn format_piece(&mut self, span: Span, c: String, t: Ty, fmt: &Option<FmtSpec>) -> String {
        let num = |s: &mut Self, what: &str| -> bool {
            if t.is_num() {
                true
            } else {
                s.error(span, "E_FORMAT", format!("`{what}` formatting needs a number, found {}", t.name()), None);
                false
            }
        };
        match fmt {
            None | Some(FmtSpec::Text) => format!("scrub::rt::to_s({c})"),
            Some(FmtSpec::Percent) => {
                num(self, "as percent");
                format!("scrub::rt::f_percent(static_cast<double>({c}))")
            }
            Some(FmtSpec::Money) => {
                num(self, "as money");
                format!("scrub::rt::f_money(static_cast<double>({c}))")
            }
            Some(FmtSpec::Sci) => {
                num(self, "as sci");
                format!("scrub::rt::f_sci(static_cast<double>({c}))")
            }
            Some(FmtSpec::Places(n)) => {
                num(self, "to N places");
                format!("scrub::rt::f_places(static_cast<double>({c}), {n})")
            }
            Some(FmtSpec::Int) => {
                if t.is_int() {
                    format!("scrub::format_int_grouped({c})")
                } else {
                    num(self, "as int");
                    format!("scrub::rt::f_int(static_cast<double>({c}))")
                }
            }
            Some(FmtSpec::Date) | Some(FmtSpec::Time) | Some(FmtSpec::Clock) => {
                let f = fmt.clone().unwrap();
                match (&t, f) {
                    (Ty::Time, FmtSpec::Date) => format!("scrub::rt::f_date({c})"),
                    (Ty::Time, FmtSpec::Time) => format!("scrub::rt::f_time({c})"),
                    (Ty::Time, FmtSpec::Clock) => format!("scrub::rt::f_clock_of_time({c})"),
                    (Ty::Clock, FmtSpec::Clock) | (Ty::Clock, FmtSpec::Time) => format!("scrub::rt::f_clock({c})"),
                    _ => {
                        self.error(span, "E_FORMAT", format!("`as date/time/clock` needs a time or clock value, found {}", t.name()), None);
                        "std::string()".into()
                    }
                }
            }
        }
    }

    fn list_lit(&mut self, span: Span, items: &[Expr]) -> (String, Ty) {
        if items.is_empty() {
            return ("scrub::rt::EmptyList{}".into(), Ty::List(Box::new(Ty::Any)));
        }
        let evald: Vec<(String, Ty)> = items.iter().map(|i| self.expr(i)).collect();
        let mut elem = evald[0].1.clone();
        for (_, t) in &evald[1..] {
            match unify_ty(&elem, t) {
                Some(u) => elem = u,
                None => {
                    self.error(span, "E_LIST", format!("a list needs values of one kind, found {} and {}", elem.name(), t.name()), None);
                    return ("scrub::rt::EmptyList{}".into(), Ty::List(Box::new(Ty::Any)));
                }
            }
        }
        let (cty, conv): (String, Box<dyn Fn(&str, &Ty) -> String>) = match &elem {
            Ty::Float | Ty::Float32 => ("scrub::Vec".into(), Box::new(|c: &str, _t: &Ty| format!("static_cast<double>({c})"))),
            Ty::Int | Ty::Int32 => ("std::vector<int64_t>".into(), Box::new(|c: &str, _t: &Ty| format!("static_cast<int64_t>({c})"))),
            Ty::Time | Ty::Clock => ("std::vector<int64_t>".into(), Box::new(|c: &str, _t: &Ty| c.to_string())),
            Ty::Bool => ("std::vector<uint8_t>".into(), Box::new(|c: &str, _t: &Ty| format!("static_cast<uint8_t>({c})"))),
            Ty::Text => ("std::vector<std::string>".into(), Box::new(|c: &str, _t: &Ty| c.to_string())),
            other => {
                self.error(span, "E_LIST", format!("lists of {} are not supported", other.name()), None);
                return ("scrub::rt::EmptyList{}".into(), Ty::List(Box::new(Ty::Any)));
            }
        };
        let parts: Vec<String> = evald.iter().map(|(c, t)| conv(c, t)).collect();
        let elem = match elem {
            Ty::Float32 => Ty::Float,
            Ty::Int32 => Ty::Int,
            other => other,
        };
        (format!("{cty}{{{}}}", parts.join(", ")), Ty::List(Box::new(elem)))
    }

    // ───────────── names ─────────────

    fn cursor_ctx(&self) -> Option<usize> {
        (0..self.ctxs.len()).rev().find(|&i| !self.ctxs[i].hidden)
    }

    fn ident(&mut self, span: Span, name: &str) -> (String, Ty) {
        match name {
            "idx" | "rows" | "first" | "last" | "steps" => {
                let Some(ci) = self.cursor_ctx() else {
                    self.error(span, "E_NAME", format!("`{name}` needs a current row (use it inside `over`)"), None);
                    return ("0".into(), Ty::Int);
                };
                let (idx, _) = self.cur_idx(ci);
                match name {
                    "idx" => return (idx, Ty::Int),
                    "rows" => return (self.ctxs[ci].rows.clone(), Ty::Int),
                    "first" => return (format!("({idx} == 0)"), Ty::Bool),
                    "last" => return (format!("({idx} == {} - 1)", self.ctxs[ci].rows), Ty::Bool),
                    _ => match self.ctxs[ci].steps.clone() {
                        Some(s) => return (s, Ty::Int),
                        None => {
                            self.error(span, "E_NAME", "`steps` can only be used inside a `walk`", None);
                            return ("0".into(), Ty::Int);
                        }
                    },
                }
            }
            _ => {}
        }
        // locals first; globals lose against columns
        if let Some(v) = self.lookup(name) {
            if !v.global || self.col_ctx_for(name).is_none() {
                if v.cpp.starts_with("rowref_") {
                    self.error(span, "E_ROWREF", format!("`{name}` is a table row: use `{name}.column`"), None);
                    return ("0".into(), Ty::Int);
                }
                if let Ty::Table(_) = &v.ty {
                    // whole-table use of a table variable
                }
                if let Some(r) = self.inline_row_local(span, name, &v) {
                    return r;
                }
                return (v.cpp.clone(), v.ty.clone());
            }
        }
        if let Some(ci) = self.col_ctx_for(name) {
            return self.col_read(ci, name);
        }
        if let Some(d) = self.datasets.get(name) {
            let (cpp, schema) = (d.cpp.clone(), d.schema.clone());
            self.mark_all(name);
            return (cpp, Ty::Table(schema));
        }
        if let Some(r) = self.recs.get(name) {
            return (format!("{}.table()", r.cpp), Ty::Table(schema_of_rec(r)));
        }
        if let Some((ci, pt)) = self.time_ctx_for() {
            let part = match name {
                "clock" => Some(("t_clock", Ty::Clock)),
                "day" => Some(("t_day", Ty::Int)),
                "hour" => Some(("t_hour", Ty::Int)),
                "minute" => Some(("t_minute", Ty::Int)),
                "second" => Some(("t_second", Ty::Int)),
                "weekday" => Some(("t_weekday", Ty::Int)),
                "month" => Some(("t_month", Ty::Int)),
                "year" => Some(("t_year", Ty::Int)),
                _ => None,
            };
            if let Some((f, ty)) = part {
                let (c, _) = self.col_read(ci, &pt);
                return (format!("scrub::rt::{f}({c})"), ty);
            }
        }
        if let Some(c) = self.cat.constant(name) {
            self.includes.insert(format!("scrub/{}", c.header));
            let ty = ptype_ty(c.ty);
            return (c.cpp.clone(), ty);
        }
        match name {
            "nan" => return ("scrub::NaN".into(), Ty::Float),
            "inf" => return ("scrub::Inf".into(), Ty::Float),
            _ => {}
        }
        if self.py.contains_key(name) {
            self.error(span, "E_PY_USE", format!("`{name}` is a python import: call one of its functions, e.g. {name}.function(...)"), None);
            return ("0".into(), Ty::Int);
        }
        let hint = self.suggest(name);
        self.error(span, "E_UNKNOWN_NAME", format!("unknown name `{name}`"), hint);
        ("0".into(), Ty::Int)
    }

    /// Inside `x at i`, `x n ago`, `a crosses above x` and stream inputs the cursor is another row. A local that was
    /// defined once per row (`ma = sma(close, 5)`) is re-evaluated on that row by substituting its definition; a local
    /// that was assigned several times has no per-row meaning there and is an error.
    fn inline_row_local(&mut self, span: Span, name: &str, v: &VarInfo) -> Option<(String, Ty)> {
        let ov_ctx = self.overrides.last()?.ctx;
        let ov_ctx_id = self.ctxs.get(ov_ctx)?.id;
        let def = self.var_defs.get(&v.cpp)?.clone();
        if def.ctx_id != ov_ctx_id {
            return None;
        }
        let Some(expr) = def.expr else {
            self.error(
                span,
                "E_ROW_VARIABLE",
                format!("`{name}` is assigned more than once, so its value on another row is unknown"),
                Some(format!("give `{name}` a single assignment per row, or write the calculation where it is used")),
            );
            return Some((v.cpp.clone(), v.ty.clone()));
        };
        if self.inlining >= 24 {
            return None;
        }
        self.inlining += 1;
        let (c, t) = self.expr(&expr);
        self.inlining -= 1;
        if t == v.ty {
            return Some((c, t));
        }
        match self.coerce(&c, &t, &v.ty, v.pinned) {
            Some(cc) => Some((cc, v.ty.clone())),
            None => Some((c, t)),
        }
    }

    fn outer_ref(&mut self, span: Span, name: &str) -> (String, Ty) {
        if self.scopes.iter().all(|s| !s.soft) || self.ctxs.is_empty() {
            self.error(span, "E_OUTER", "`outer.` can only be used inside a branch", None);
            return ("0".into(), Ty::Int);
        }
        if let Some(v) = self.lookup_outer(name) {
            return (v.cpp, v.ty);
        }
        // parent's row
        let bi = self.ctxs.len() - 1;
        let parent = (0..bi).rev().find(|&i| !self.ctxs[i].hidden);
        if let Some(pi) = parent {
            match name {
                "idx" => return (self.cur_idx(pi).0, Ty::Int),
                "rows" => return (self.ctxs[pi].rows.clone(), Ty::Int),
                _ => {}
            }
            if self.ctxs[pi].schema.find(name).is_some() {
                return self.col_read(pi, name);
            }
        }
        let hint = self.suggest(name);
        self.error(span, "E_OUTER", format!("`outer.{name}` does not exist in the code around the branch"), hint);
        ("0".into(), Ty::Int)
    }

    fn field(&mut self, span: Span, base: &Expr, f: &str) -> (String, Ty) {
        // r.col on a `for each r in table` row variable
        if let ExprKind::Ident(n) = &base.kind {
            if let Some(v) = self.lookup(n) {
                if let Some(id) = v.cpp.strip_prefix("rowref_").and_then(|x| x.parse::<u32>().ok()) {
                    if let Some(ci) = self.ctxs.iter().position(|c| c.id == id) {
                        if self.ctxs[ci].schema.find(f).is_some() {
                            return self.col_read(ci, f);
                        }
                        let cols: Vec<String> = self.ctxs[ci].schema.cols.iter().map(|c| c.0.clone()).collect();
                        self.error(span, "E_FIELD", format!("the row has no column `{f}` (columns: {})", cols.join(", ")), None);
                        return ("0".into(), Ty::Int);
                    }
                }
            }
        }
        // table.column
        if let Some(t) = self.table_ref(base) {
            return self.table_field(span, t, f);
        }
        let (bc, bt) = self.expr(base);
        match bt {
            Ty::Table(schema) => {
                let t = TRef { code: bc, schema, dataset: None };
                self.table_field(span, t, f)
            }
            Ty::Time => {
                let g = match f {
                    "clock" => Some(("t_clock", Ty::Clock)),
                    "day" => Some(("t_day", Ty::Int)),
                    "hour" => Some(("t_hour", Ty::Int)),
                    "minute" => Some(("t_minute", Ty::Int)),
                    "second" => Some(("t_second", Ty::Int)),
                    "weekday" => Some(("t_weekday", Ty::Int)),
                    "month" => Some(("t_month", Ty::Int)),
                    "year" => Some(("t_year", Ty::Int)),
                    _ => None,
                };
                match g {
                    Some((fun, ty)) => (format!("scrub::rt::{fun}({bc})"), ty),
                    None => {
                        self.error(span, "E_FIELD", format!("a time has no part `{f}` (use clock, day, hour, minute, second, weekday, month, year)"), None);
                        ("0".into(), Ty::Int)
                    }
                }
            }
            Ty::Clock => {
                let g = match f {
                    "hour" => Some("c_hour"),
                    "minute" => Some("c_minute"),
                    "second" => Some("c_second"),
                    _ => None,
                };
                match g {
                    Some(fun) => (format!("scrub::rt::{fun}({bc})"), Ty::Int),
                    None => {
                        self.error(span, "E_FIELD", format!("a clock value has no part `{f}` (use hour, minute, second)"), None);
                        ("0".into(), Ty::Int)
                    }
                }
            }
            Ty::Any => {
                self.includes.insert("scrub/rt_value.hpp".into());
                (format!("scrub::rt::any_field({bc}, {})", cpp_str(f)), Ty::Any)
            }
            other => {
                self.error(span, "E_FIELD", format!("{} has no field `{f}`", other.name()), None);
                ("0".into(), Ty::Int)
            }
        }
    }

    fn table_field(&mut self, span: Span, t: TRef, f: &str) -> (String, Ty) {
        if f == "rows" && t.schema.find("rows").is_none() {
            if let Some(ds) = &t.dataset {
                let _ = ds;
            }
            return (format!("static_cast<int64_t>({}.rows)", t.code), Ty::Int);
        }
        if t.schema.cols.is_empty() {
            self.includes.insert("scrub/rt_value.hpp".into());
            return (format!("scrub::rt::any_col({}, {})", t.code, cpp_str(f)), Ty::Any);
        }
        match t.schema.find(f) {
            Some(dt) => {
                if let Some(ds) = &t.dataset {
                    if let Some(d) = self.datasets.get_mut(ds) {
                        d.used.insert(f.to_string());
                    }
                }
                let (ty, func) = list_ty_of_dtype(dt);
                (format!("scrub::rt::{func}({}, {})", t.code, cpp_str(f)), ty)
            }
            None => {
                let cols: Vec<String> = t.schema.cols.iter().map(|c| c.0.clone()).collect();
                let mut hint = None;
                let mut best = (usize::MAX, String::new());
                for c in &cols {
                    let d = lev(f, c);
                    if d < best.0 {
                        best = (d, c.clone());
                    }
                }
                if best.0 <= 2 {
                    hint = Some(format!("did you mean `{}`?", best.1));
                }
                self.error(span, "E_FIELD", format!("the table has no column `{f}` (columns: {})", cols.join(", ")), hint);
                ("0".into(), Ty::Int)
            }
        }
    }

    // ───────────── at / ago / as / crosses ─────────────

    fn at_expr(&mut self, span: Span, expr: &Expr, index: String) -> (String, Ty) {
        // `table.col at i`: element of a whole column
        let is_col = match &expr.kind {
            ExprKind::Field(b, _) => self.table_ref(b).is_some() || matches!(b.kind, ExprKind::Ident(_)) && self.lookup_is_table(b),
            _ => false,
        };
        if is_col {
            let (c, t) = self.expr(expr);
            if let Ty::List(el) = &t {
                let ety = (**el).clone();
                return (format!("scrub::rt::get_at({c}, {index})"), if ety == Ty::Time { Ty::Time } else { ety });
            }
            return (c, t);
        }
        // `xs at i` on a list variable: element access
        if let ExprKind::Ident(n) = &expr.kind {
            if let Some(v) = self.lookup(n) {
                if let Ty::List(el) = &v.ty {
                    let ety = (**el).clone();
                    return (format!("scrub::rt::get_at({}, {index})", v.cpp), ety);
                }
            }
        }
        let Some(ci) = self.ctxs.len().checked_sub(1) else {
            self.error(span, "E_AT", "`at` / `ago` needs a current table (use it inside `over`) or a column like `trades.pnl at 3`", None);
            return ("0".into(), Ty::Float);
        };
        let id = self.next_id();
        let ix = format!("ix_{id}");
        self.overrides.push(CurOverride { ctx: ci, idx: ix.clone(), checked: true });
        let (c, t) = self.expr(expr);
        self.overrides.pop();
        (format!("[&]() {{ const int64_t {ix} = {index}; return {c}; }}()"), t)
    }

    fn lookup_is_table(&mut self, e: &Expr) -> bool {
        if let ExprKind::Ident(n) = &e.kind {
            if let Some(v) = self.lookup(n) {
                return matches!(v.ty, Ty::Table(_));
            }
        }
        false
    }

    fn crosses(&mut self, span: Span, a: &Expr, b: &Expr, above: bool) -> (String, Ty) {
        let Some(ci) = self.ctxs.len().checked_sub(1) else {
            self.error(span, "E_CROSSES", "`crosses` needs a current row (use it inside `over`)", None);
            return ("false".into(), Ty::Bool);
        };
        let (idx, _) = self.cur_idx(ci);
        let id = self.next_id();
        let px = format!("px_{id}");
        // previous row first so stream sites advance in order
        self.overrides.push(CurOverride { ctx: ci, idx: px.clone(), checked: true });
        let (apc, apt) = self.expr(a);
        let (bpc, bpt) = self.expr(b);
        self.overrides.pop();
        let (acc, act) = self.expr(a);
        let (bcc, bct) = self.expr(b);
        if !(apt.is_num() && bpt.is_num() && act.is_num() && bct.is_num()) {
            self.error(span, "E_TYPE", format!("`crosses` compares numbers, found {} and {}", act.name(), bct.name()), None);
            return ("false".into(), Ty::Bool);
        }
        let (now, before) = if above { (">", "<=") } else { ("<", ">=") };
        (
            format!("[&]() {{ const int64_t {px} = {idx} - 1; const double pa = static_cast<double>({apc}), pb = static_cast<double>({bpc}); const double ca = static_cast<double>({acc}), cb = static_cast<double>({bcc}); return ca {now} cb && pa {before} pb; }}()"),
            Ty::Bool,
        )
    }

    fn as_expr(&mut self, span: Span, expr: &Expr, target: &AsTarget) -> (String, Ty) {
        let (c, t) = self.expr(expr);
        match target {
            AsTarget::Fmt(f) => {
                let piece = self.format_piece(span, c, t, &Some(f.clone()));
                (piece, Ty::Text)
            }
            AsTarget::Type(tr) => {
                let to = ty_from_ref(tr);
                if t == to {
                    return (c, t);
                }
                let bad = |s: &mut Self| {
                    s.error(span, "E_CONVERT", format!("cannot convert {} to {}", t.name(), to.name()), None);
                    ("0".to_string(), to.clone())
                };
                match (&t, &to) {
                    (_, Ty::Text) => (format!("scrub::rt::to_s({c})"), Ty::Text),
                    (f, Ty::Int) | (f, Ty::Int32) if f.is_int() => (if to == Ty::Int32 { format!("static_cast<int32_t>({c})") } else { format!("static_cast<int64_t>({c})") }, to.clone()),
                    (f, Ty::Int) if f.is_float() => (format!("scrub::rt::trunc_int(static_cast<double>({c}))"), Ty::Int),
                    (Ty::Bool, Ty::Int) => (format!("static_cast<int64_t>({c})"), Ty::Int),
                    (Ty::Text, Ty::Int) => (format!("scrub::rt::to_i64s({c})"), Ty::Int),
                    (Ty::Time, Ty::Int) | (Ty::Clock, Ty::Int) => (c, Ty::Int),
                    (Ty::Int, Ty::Time) => (c, Ty::Time),
                    (Ty::Int, Ty::Clock) => (c, Ty::Clock),
                    (f, Ty::Float) | (f, Ty::Float32) if f.is_num() => (if to == Ty::Float32 { format!("static_cast<float>({c})") } else { format!("static_cast<double>({c})") }, to.clone()),
                    (Ty::Text, Ty::Float) => (format!("scrub::rt::to_f64s({c})"), Ty::Float),
                    (Ty::Bool, Ty::Float) => (format!("(({c}) ? 1.0 : 0.0)"), Ty::Float),
                    (f, Ty::Bool) if f.is_num() => (format!("(({c}) != 0)"), Ty::Bool),
                    (Ty::Text, Ty::Bool) => (format!("scrub::rt::to_bools({c})"), Ty::Bool),
                    (Ty::List(a), Ty::List(b)) if **a == Ty::Int && **b == Ty::Float => (format!("scrub::rt::to_vec_f({c})"), to.clone()),
                    (Ty::List(a), Ty::List(b)) if a == b => (c, t.clone()),
                    (_, Ty::Table(_)) if t == Ty::Any => {
                        self.includes.insert("scrub/rt_value.hpp".into());
                        (format!("scrub::rt::from_any<scrub::Table>({c})"), to.clone())
                    }
                    (Ty::Table(_), Ty::Table(_)) => (c, t.clone()),
                    (_, _) if to == Ty::Any => {
                        self.includes.insert("scrub/rt_value.hpp".into());
                        (self.to_value(&c, &t), Ty::Any)
                    }
                    (Ty::Any, _) => {
                        self.includes.insert("scrub/rt_value.hpp".into());
                        (format!("scrub::rt::from_any<{}>({c})", to.cpp()), to.clone())
                    }
                    _ => bad(self),
                }
            }
        }
    }

    /// Wrap a typed value into scrub::Value.
    pub fn to_value(&mut self, c: &str, t: &Ty) -> String {
        self.includes.insert("scrub/rt_value.hpp".into());
        match t {
            Ty::Any => c.to_string(),
            Ty::List(_) => format!("scrub::Value(scrub::rt::own({c}))"),
            Ty::Matrix => format!("scrub::Value::from_matrix({c})"),
            Ty::Tuple(_) => format!("scrub::rt::tuple_value({c})"),
            Ty::Float32 => format!("scrub::Value(static_cast<double>({c}))"),
            Ty::Int32 => format!("scrub::Value(static_cast<int64_t>({c}))"),
            _ => format!("scrub::Value({c})"),
        }
    }

    // ───────────── operators ─────────────

    fn unary(&mut self, span: Span, op: UnOp, x: &Expr) -> (String, Ty) {
        let (c, t) = self.expr(x);
        match op {
            UnOp::Neg => match &t {
                Ty::Int | Ty::Int32 => (format!("scrub::rt::ineg(static_cast<int64_t>({c}))"), Ty::Int),
                Ty::Float | Ty::Float32 => (format!("(-static_cast<double>({c}))"), Ty::Float),
                Ty::List(el) if el.is_num() => (format!("scrub::rt::vun({c}, [](auto x) {{ return -x; }})"), t.clone()),
                Ty::Any => {
                    self.includes.insert("scrub/rt_value.hpp".into());
                    (format!("scrub::rt::any_neg({c})"), Ty::Any)
                }
                _ => {
                    self.error(span, "E_TYPE", format!("cannot negate {}", t.name()), None);
                    ("0".into(), Ty::Int)
                }
            },
            UnOp::Not => match &t {
                Ty::Bool => (format!("(!{c})"), Ty::Bool),
                Ty::Any => {
                    self.includes.insert("scrub/rt_value.hpp".into());
                    (format!("(!scrub::rt::truthy({c}))"), Ty::Bool)
                }
                _ => {
                    self.error(span, "E_TYPE", format!("`not` needs a true/false value, found {}", t.name()), Some("compare with `==`, `>`, `is`, ... to get a true/false value".into()));
                    ("false".into(), Ty::Bool)
                }
            },
        }
    }

    pub fn binary_codes(&mut self, span: Span, op: BinOp, l: (&str, &Ty), r: (&str, &Ty)) -> Option<(String, Ty)> {
        self.binary_typed(span, op, l, r, None)
    }

    fn as_f(c: &str, t: &Ty) -> String {
        match t {
            Ty::Float => c.to_string(),
            _ => format!("static_cast<double>({c})"),
        }
    }
    fn as_i(c: &str, t: &Ty) -> String {
        match t {
            Ty::Int => c.to_string(),
            _ => format!("static_cast<int64_t>({c})"),
        }
    }

    pub fn binary_typed(&mut self, span: Span, op: BinOp, l: (&str, &Ty), r: (&str, &Ty), rhs_lit: Option<i64>) -> Option<(String, Ty)> {
        let (lc, lt) = l;
        let (rc, rt) = r;
        let (lc, rc) = (lc.to_string(), rc.to_string());
        let sym = |op: BinOp| match op {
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
        };
        // dynamic values: convert to the other side's type
        let mut lc = lc;
        let mut rc = rc;
        let mut lt = lt.clone();
        let mut rt = rt.clone();
        if lt == Ty::Any && rt != Ty::Any {
            self.includes.insert("scrub/rt_value.hpp".into());
            lc = format!("scrub::rt::from_any<{}>({lc})", rt.cpp());
            lt = rt.clone();
        } else if rt == Ty::Any && lt != Ty::Any {
            self.includes.insert("scrub/rt_value.hpp".into());
            rc = format!("scrub::rt::from_any<{}>({rc})", lt.cpp());
            rt = lt.clone();
        } else if lt == Ty::Any && rt == Ty::Any {
            self.includes.insert("scrub/rt_value.hpp".into());
            let f = match op {
                BinOp::Add => "any_add",
                BinOp::Sub => "any_sub",
                BinOp::Mul => "any_mul",
                BinOp::Div => "any_div",
                BinOp::Eq => "any_eq",
                BinOp::Ne => "any_ne",
                BinOp::Lt => "any_lt",
                BinOp::Le => "any_le",
                BinOp::Gt => "any_gt",
                BinOp::Ge => "any_ge",
                _ => {
                    self.error(span, "E_TYPE", format!("`{}` is not supported between two dynamic values; convert one with `as float` first", sym(op)), None);
                    return None;
                }
            };
            let ty = if matches!(op, BinOp::Eq | BinOp::Ne | BinOp::Lt | BinOp::Le | BinOp::Gt | BinOp::Ge) { Ty::Bool } else { Ty::Any };
            return Some((format!("scrub::rt::{f}({lc}, {rc})"), ty));
        }
        let (lt, rt) = (&lt, &rt);
        let mismatch = |s: &mut Self| -> Option<(String, Ty)> {
            let hint = if (*lt == Ty::Text || *rt == Ty::Text) && matches!(op, BinOp::Add) { Some("build text with interpolation: \"{a} {b}\"".to_string()) } else { None };
            s.error(span, "E_TYPE", format!("cannot use `{}` between {} and {}", sym(op), lt.name(), rt.name()), hint);
            None
        };
        match op {
            BinOp::And | BinOp::Or => {
                if *lt == Ty::Bool && *rt == Ty::Bool {
                    Some((format!("({lc} {} {rc})", if op == BinOp::And { "&&" } else { "||" }), Ty::Bool))
                } else {
                    self.error(span, "E_TYPE", format!("`{}` needs true/false values on both sides, found {} and {}", sym(op), lt.name(), rt.name()), Some("compare with `==`, `>`, `is`, ... to get a true/false value".into()));
                    None
                }
            }
            BinOp::Eq | BinOp::Ne | BinOp::Lt | BinOp::Le | BinOp::Gt | BinOp::Ge => {
                let cs = sym(op);
                if lt.is_num() && rt.is_num() {
                    return Some((format!("({lc} {cs} {rc})"), Ty::Bool));
                }
                if lt == rt && matches!(lt, Ty::Text | Ty::Time | Ty::Clock) {
                    return Some((format!("({lc} {cs} {rc})"), Ty::Bool));
                }
                if lt == rt && *lt == Ty::Bool && matches!(op, BinOp::Eq | BinOp::Ne) {
                    return Some((format!("({lc} {cs} {rc})"), Ty::Bool));
                }
                // lists: element-wise comparisons are not supported
                mismatch(self)
            }
            BinOp::Add | BinOp::Sub | BinOp::Mul => {
                let cs = sym(op);
                if lt.is_num() && rt.is_num() {
                    if lt.is_int() && rt.is_int() {
                        let f = match op {
                            BinOp::Add => "iadd",
                            BinOp::Sub => "isub",
                            _ => "imul",
                        };
                        return Some((format!("scrub::rt::{f}({}, {})", Self::as_i(&lc, lt), Self::as_i(&rc, rt)), Ty::Int));
                    }
                    return Some((format!("({} {cs} {})", Self::as_f(&lc, lt), Self::as_f(&rc, rt)), Ty::Float));
                }
                if *lt == Ty::Text && *rt == Ty::Text && op == BinOp::Add {
                    return Some((format!("({lc} + {rc})"), Ty::Text));
                }
                match (lt, rt, op) {
                    (Ty::Time, r, BinOp::Add | BinOp::Sub) if r.is_int() => {
                        let f = if op == BinOp::Add { "iadd" } else { "isub" };
                        return Some((format!("scrub::rt::{f}({lc}, {})", Self::as_i(&rc, r)), Ty::Time));
                    }
                    (l2, Ty::Time, BinOp::Add) if l2.is_int() => return Some((format!("scrub::rt::iadd({}, {rc})", Self::as_i(&lc, l2)), Ty::Time)),
                    (Ty::Clock, r, BinOp::Add | BinOp::Sub) if r.is_int() => {
                        let f = if op == BinOp::Add { "iadd" } else { "isub" };
                        return Some((format!("scrub::rt::{f}({lc}, {})", Self::as_i(&rc, r)), Ty::Clock));
                    }
                    (Ty::Time, Ty::Time, BinOp::Sub) | (Ty::Clock, Ty::Clock, BinOp::Sub) => return Some((format!("scrub::rt::isub({lc}, {rc})"), Ty::Int)),
                    _ => {}
                }
                // element-wise on lists
                let lel = match lt {
                    Ty::List(e) if e.is_num() => Some((**e).clone()),
                    _ => None,
                };
                let rel = match rt {
                    Ty::List(e) if e.is_num() => Some((**e).clone()),
                    _ => None,
                };
                let ok = match (&lel, &rel) {
                    (Some(_), Some(_)) => true,
                    (Some(_), None) => rt.is_num(),
                    (None, Some(_)) => lt.is_num(),
                    _ => false,
                };
                if ok {
                    let both_int = lel.as_ref().map(|t| t.is_int()).unwrap_or(true) && rel.as_ref().map(|t| t.is_int()).unwrap_or(true) && !(lel.is_none() && !lt.is_int()) && !(rel.is_none() && !rt.is_int());
                    let el = if both_int { Ty::Int } else { Ty::Float };
                    let conv = if both_int { "int64_t" } else { "double" };
                    return Some((format!("scrub::rt::vbin({lc}, {rc}, [](auto x, auto y) {{ return static_cast<{conv}>(x) {cs} static_cast<{conv}>(y); }})"), Ty::List(Box::new(el))));
                }
                mismatch(self)
            }
            BinOp::Div => {
                if lt.is_num() && rt.is_num() {
                    return Some((format!("({} / {})", Self::as_f(&lc, lt), Self::as_f(&rc, rt)), Ty::Float));
                }
                let lel = matches!(lt, Ty::List(e) if e.is_num());
                let rel = matches!(rt, Ty::List(e) if e.is_num());
                if (lel && (rel || rt.is_num())) || (rel && lt.is_num()) {
                    return Some((format!("scrub::rt::vbin({lc}, {rc}, [](auto x, auto y) {{ return static_cast<double>(x) / static_cast<double>(y); }})"), Ty::List(Box::new(Ty::Float))));
                }
                mismatch(self)
            }
            BinOp::IDiv | BinOp::Mod => {
                if lt.is_int() && rt.is_int() {
                    let f = if op == BinOp::IDiv { "idiv" } else { "imod" };
                    return Some((format!("scrub::rt::{f}({}, {})", Self::as_i(&lc, lt), Self::as_i(&rc, rt)), Ty::Int));
                }
                if lt.is_num() && rt.is_num() {
                    return Some(if op == BinOp::IDiv {
                        (format!("std::floor({} / {})", Self::as_f(&lc, lt), Self::as_f(&rc, rt)), Ty::Float)
                    } else {
                        (format!("scrub::rt::fmod_floor({}, {})", Self::as_f(&lc, lt), Self::as_f(&rc, rt)), Ty::Float)
                    });
                }
                mismatch(self)
            }
            BinOp::Pow => {
                if lt.is_int() && rt.is_int() && rhs_lit.map(|v| v >= 0).unwrap_or(false) {
                    return Some((format!("scrub::rt::ipow({}, {})", Self::as_i(&lc, lt), Self::as_i(&rc, rt)), Ty::Int));
                }
                if lt.is_num() && rt.is_num() {
                    return Some((format!("std::pow({}, {})", Self::as_f(&lc, lt), Self::as_f(&rc, rt)), Ty::Float));
                }
                let lel = matches!(lt, Ty::List(e) if e.is_num());
                let rel = matches!(rt, Ty::List(e) if e.is_num());
                if (lel && (rel || rt.is_num())) || (rel && lt.is_num()) {
                    return Some((format!("scrub::rt::vbin({lc}, {rc}, [](auto x, auto y) {{ return std::pow(static_cast<double>(x), static_cast<double>(y)); }})"), Ty::List(Box::new(Ty::Float))));
                }
                mismatch(self)
            }
        }
    }

    // ───────────── calls ─────────────

    fn call(&mut self, span: Span, path: &[String], args: &[Expr]) -> (String, Ty) {
        if path.len() == 2 {
            if self.py.contains_key(&path[0]) {
                return self.py_call(span, &path[0], &path[1], args);
            }
            self.error(span, "E_UNKNOWN_NAME", format!("unknown name `{}`", path[0]), self.suggest(&path[0]));
            return ("0".into(), Ty::Int);
        }
        if path.len() != 1 {
            self.error(span, "E_CALL", "unsupported call form", None);
            return ("0".into(), Ty::Int);
        }
        let name = path[0].as_str();
        if self.funcs.contains_key(name) {
            return self.user_call(span, name, args);
        }
        if let Some(r) = self.builtin_call(span, name, args) {
            return r;
        }
        self.catalog_call(span, name, args)
    }

    fn builtin_call(&mut self, span: Span, name: &str, args: &[Expr]) -> Option<(String, Ty)> {
        let one = |s: &mut Self, args: &[Expr]| -> Option<(String, Ty)> {
            if args.len() != 1 {
                s.error(span, "E_ARGS", format!("`{name}` takes one value"), None);
                return None;
            }
            Some(s.expr(&args[0]))
        };
        match name {
            "int" | "float" | "text" | "bool" => {
                let (c, t) = one(self, args)?;
                let target = match name {
                    "int" => TypeRef::Int,
                    "float" => TypeRef::Float,
                    "text" => TypeRef::Text,
                    _ => TypeRef::Bool,
                };
                let ex = Expr::new(span, ExprKind::Ident("__tmp".into()));
                let _ = ex;
                // reuse the `as` conversion by faking an already evaluated operand
                Some(self.convert_code(span, c, t, &ty_from_ref(&target)))
            }
            "round" if args.len() == 1 => {
                let (c, t) = self.expr(&args[0]);
                if t.is_int() {
                    return Some((c, Ty::Int));
                }
                if t.is_float() {
                    return Some((format!("scrub::rt::iround(static_cast<double>({c}))"), Ty::Int));
                }
                self.error(span, "E_TYPE", format!("`round` needs a number, found {}", t.name()), None);
                Some(("0".into(), Ty::Int))
            }
            "count" if args.len() == 1 => {
                if let Some(t) = self.table_ref(&args[0]) {
                    return Some((format!("static_cast<int64_t>({}.rows)", t.code), Ty::Int));
                }
                let (c, t) = self.expr(&args[0]);
                match t {
                    Ty::Table(_) => Some((format!("static_cast<int64_t>(({c}).rows)"), Ty::Int)),
                    Ty::List(_) => Some((format!("static_cast<int64_t>(scrub::rt::len_of({c}))"), Ty::Int)),
                    other => {
                        self.error(span, "E_TYPE", format!("`count` needs a table or a list, found {}", other.name()), None);
                        Some(("0".into(), Ty::Int))
                    }
                }
            }
            "len" if args.len() == 1 => {
                let (c, t) = self.expr(&args[0]);
                match t {
                    Ty::Text => Some((format!("scrub::rt::text_len({c})"), Ty::Int)),
                    Ty::Table(_) => Some((format!("static_cast<int64_t>(({c}).rows)"), Ty::Int)),
                    Ty::List(_) => Some((format!("static_cast<int64_t>(scrub::rt::len_of({c}))"), Ty::Int)),
                    other => {
                        self.error(span, "E_TYPE", format!("`len` needs text, a list or a table, found {}", other.name()), None);
                        Some(("0".into(), Ty::Int))
                    }
                }
            }
            "count" if args.is_empty() => {
                self.error(span, "E_COUNT", "`count()` with no argument only works inside `summarize`", Some("use `count(table)` to count rows".into()));
                Some(("0".into(), Ty::Int))
            }
            "unique" if args.len() == 1 => {
                let (c, t) = self.expr(&args[0]);
                match t {
                    Ty::List(el) => {
                        let el2 = if *el == Ty::Time { Ty::Time } else { (*el).clone() };
                        Some((format!("scrub::rt::unique_of({c})"), Ty::List(Box::new(el2))))
                    }
                    other => {
                        self.error(span, "E_TYPE", format!("`unique` needs a list or a column, found {}", other.name()), None);
                        Some(("0".into(), Ty::Int))
                    }
                }
            }
            _ => None,
        }
    }

    pub fn convert_code(&mut self, span: Span, c: String, t: Ty, to: &Ty) -> (String, Ty) {
        // build a throwaway expression carrying the already generated code
        let tr = match to {
            Ty::Int => TypeRef::Int,
            Ty::Float => TypeRef::Float,
            Ty::Text => TypeRef::Text,
            _ => TypeRef::Bool,
        };
        let name = format!("__conv{}", self.next_id());
        self.scopes.last_mut().unwrap().vars.insert(name.clone(), VarInfo { cpp: format!("({c})"), ty: t, global: false, pinned: false });
        let e = Expr::new(span, ExprKind::Ident(name.clone()));
        let r = self.as_expr(span, &e, &AsTarget::Type(tr));
        self.scopes.last_mut().unwrap().vars.remove(&name);
        r
    }

    // ───────────── catalog calls ─────────────

    fn arg_cost(a: &Ty, p: PTy) -> Option<u32> {
        match p {
            PTy::Float => match a {
                Ty::Float | Ty::Float32 => Some(0),
                Ty::Int | Ty::Int32 => Some(1),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Int => match a {
                Ty::Int | Ty::Int32 => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Bool => match a {
                Ty::Bool => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Text => match a {
                Ty::Text => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Time => match a {
                Ty::Time => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Clock => match a {
                Ty::Clock => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Series => match a {
                Ty::List(e) if matches!(**e, Ty::Float) => Some(0),
                Ty::List(e) if matches!(**e, Ty::Int | Ty::Time) => Some(1),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Ints => match a {
                Ty::List(e) if matches!(**e, Ty::Int | Ty::Time) => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Texts => match a {
                Ty::List(e) if matches!(**e, Ty::Text) => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Matrix => match a {
                Ty::Matrix => Some(0),
                Ty::Any => Some(3),
                _ => None,
            },
            PTy::Any => Some(4),
        }
    }

    fn sig_text(f: &FnEntry) -> String {
        f.sig.clone()
    }

    fn coerce_arg(&mut self, c: &str, t: &Ty, p: PTy) -> String {
        if *t == Ty::Any && p != PTy::Any {
            self.includes.insert("scrub/rt_value.hpp".into());
            return match p {
                PTy::Float => format!("scrub::rt::from_any<double>({c})"),
                PTy::Int | PTy::Time | PTy::Clock => format!("scrub::rt::from_any<int64_t>({c})"),
                PTy::Bool => format!("scrub::rt::from_any<bool>({c})"),
                PTy::Text => format!("scrub::rt::from_any<std::string>({c})"),
                PTy::Series => format!("scrub::rt::from_any<scrub::Vec>({c})"),
                PTy::Ints => format!("scrub::rt::from_any<std::vector<int64_t>>({c})"),
                PTy::Texts => format!("scrub::rt::from_any<std::vector<std::string>>({c})"),
                PTy::Matrix => format!("scrub::rt::from_any<scrub::Matrix>({c})"),
                PTy::Any => c.to_string(),
            };
        }
        match p {
            PTy::Float => Self::as_f(c, t),
            PTy::Int => Self::as_i(c, t),
            PTy::Series => match t {
                Ty::List(e) if matches!(**e, Ty::Int | Ty::Time) => format!("scrub::rt::to_vec_f({c})"),
                _ => c.to_string(),
            },
            PTy::Texts => format!("scrub::rt::own({c})"),
            PTy::Any => self.to_value(c, t),
            _ => c.to_string(),
        }
    }

    fn default_code(&mut self, p: PTy, d: &str) -> Option<String> {
        let d = d.trim();
        match p {
            PTy::Float => match d {
                "nan" => Some("scrub::NaN".into()),
                "inf" => Some("scrub::Inf".into()),
                "-inf" => Some("(-scrub::Inf)".into()),
                _ => d.parse::<f64>().ok().map(flit),
            },
            PTy::Int | PTy::Time | PTy::Clock => d.parse::<i64>().ok().map(|v| format!("INT64_C({v})")),
            PTy::Bool => match d {
                "true" | "false" => Some(d.to_string()),
                _ => None,
            },
            PTy::Text => Some(format!("std::string({})", cpp_str(d.trim_matches('"')))),
            _ => None,
        }
    }

    fn ret_ty(f: &FnEntry) -> Ty {
        if f.ret.len() == 1 {
            ptype_ty(f.ret[0].1)
        } else {
            Ty::Tuple(f.ret.iter().map(|(_, t)| ptype_ty(*t)).collect())
        }
    }

    fn catalog_call(&mut self, span: Span, name: &str, args: &[Expr]) -> (String, Ty) {
        let cat = self.cat;
        let cands: Vec<usize> = cat.lookup(name).to_vec();
        if cands.is_empty() {
            let hint = self.suggest(name);
            self.error(span, "E_UNKNOWN_FUNCTION", format!("unknown function `{name}`"), hint);
            for a in args {
                let _ = self.probe(a);
            }
            return ("0".into(), Ty::Float);
        }
        let probed: Vec<Ty> = args.iter().map(|a| self.probe(a).1).collect();
        // choose an overload
        let mut best: Option<(u32, usize, bool)> = None;
        for &ci in &cands {
            let f = &cat.fns[ci];
            let required = f.params.iter().filter(|p| p.default.is_none()).count();
            if args.len() < required || args.len() > f.params.len() {
                continue;
            }
            let mut cost = 0u32;
            let mut ok = true;
            let mut vectorized = false;
            if f.kind == Kind::Stream {
                // per-row inputs may be scalars (row mode) or whole series (vector mode)
                let n_in = f.inputs.min(args.len());
                let lists = probed[..n_in].iter().filter(|t| matches!(t, Ty::List(_))).count();
                if lists == n_in && n_in > 0 {
                    vectorized = true;
                } else if lists > 0 {
                    ok = false;
                }
            }
            for (k, (a, p)) in probed.iter().zip(f.params.iter()).enumerate() {
                let want = if vectorized && k < f.inputs { PTy::Series } else { p.ty };
                match Self::arg_cost(a, want) {
                    Some(c) => cost += c,
                    None => {
                        ok = false;
                        break;
                    }
                }
            }
            if ok && best.map(|(bc, _, _)| cost < bc).unwrap_or(true) {
                best = Some((cost, ci, vectorized));
            }
        }
        let Some((_, ci, vectorized)) = best else {
            let shown: Vec<String> = probed.iter().map(|t| t.name()).collect();
            let sigs: Vec<String> = cands.iter().take(3).map(|&c| format!("{name}{}", Self::sig_text(&cat.fns[c]))).collect();
            self.error(span, "E_CALL", format!("`{name}` cannot be called with ({})", shown.join(", ")), Some(format!("expected {}", sigs.join(" or "))));
            return ("0".into(), Ty::Float);
        };
        let f = &cat.fns[ci];
        self.includes.insert(format!("scrub/{}", f.header));
        match f.kind {
            Kind::Pure | Kind::Series => {
                let mut codes = Vec::new();
                for (k, p) in f.params.iter().enumerate() {
                    if k < args.len() {
                        let (c, t) = self.expr(&args[k]);
                        codes.push(self.coerce_arg(&c, &t, p.ty));
                    } else {
                        match p.default.as_ref().and_then(|d| self.default_code(p.ty, d)) {
                            Some(c) => codes.push(c),
                            None => {
                                self.error(span, "E_CALL", format!("`{name}` is missing the value for `{}`", p.name), None);
                                codes.push("0".into());
                            }
                        }
                    }
                }
                (format!("{}({})", f.cpp, codes.join(", ")), Self::ret_ty(f))
            }
            Kind::Stream => {
                if vectorized {
                    self.stream_vector(span, f, args)
                } else {
                    self.stream_row(span, f, args)
                }
            }
        }
    }

    fn const_args(&mut self, span: Span, f: &FnEntry, args: &[Expr]) -> (Vec<String>, Vec<&'static str>) {
        let mut codes = Vec::new();
        let mut tys = Vec::new();
        for (k, p) in f.params.iter().enumerate().skip(f.inputs) {
            tys.push(ptype_cpp_scalar(p.ty));
            if k < args.len() {
                let (c, t) = self.expr(&args[k]);
                codes.push(match p.ty {
                    PTy::Float => format!("static_cast<double>({})", self.coerce_arg(&c, &t, p.ty)),
                    PTy::Int | PTy::Time | PTy::Clock => format!("static_cast<int64_t>({})", self.coerce_arg(&c, &t, p.ty)),
                    _ => self.coerce_arg(&c, &t, p.ty),
                });
            } else {
                match p.default.as_ref().and_then(|d| self.default_code(p.ty, d)) {
                    Some(c) => codes.push(c),
                    None => {
                        self.error(span, "E_CALL", format!("`{}` is missing the value for `{}`", f.name, p.name), None);
                        codes.push("0".into());
                    }
                }
            }
        }
        (codes, tys)
    }

    fn stream_vector(&mut self, span: Span, f: &FnEntry, args: &[Expr]) -> (String, Ty) {
        if f.ret.len() != 1 || f.inputs > 4 {
            self.error(span, "E_CALL", format!("`{}` cannot be applied to a whole column yet", f.name), Some("call it inside `over` instead".into()));
            return ("0".into(), Ty::Float);
        }
        let mut ins = Vec::new();
        for a in &args[..f.inputs] {
            let (c, t) = self.expr(a);
            ins.push(match &t {
                Ty::List(e) if matches!(**e, Ty::Int | Ty::Time) => format!("scrub::rt::to_vec_f({c})"),
                _ => c,
            });
        }
        let (consts, _) = self.const_args(span, f, args);
        let mut all = ins;
        all.extend(consts);
        (format!("scrub::rt::stream_apply{}<{}>({})", f.inputs, f.cpp, all.join(", ")), Ty::List(Box::new(Ty::Float)))
    }

    fn stream_row(&mut self, span: Span, f: &FnEntry, args: &[Expr]) -> (String, Ty) {
        let Some(ci) = self.ctxs.len().checked_sub(1) else {
            self.error(span, "E_STREAM", format!("`{}` works row by row: use it inside `over`, or pass a whole column", f.name), None);
            return ("0".into(), Ty::Float);
        };
        let (idx, _) = self.cur_idx(ci);
        let id = self.next_id();
        let site = format!("st_{id}");
        let rvar = format!("r_{id}");
        let rty = if f.ret.len() == 1 { "double".to_string() } else { format!("std::tuple<{}>", vec!["double"; f.ret.len()].join(", ")) };
        // inputs evaluated at the replay row
        self.overrides.push(CurOverride { ctx: ci, idx: rvar.clone(), checked: true });
        let mut ins = Vec::new();
        for a in &args[..f.inputs] {
            let (c, t) = self.expr(a);
            ins.push(Self::as_f(&c, &t));
        }
        self.overrides.pop();
        let (consts, ktys) = self.const_args(span, f, args);
        let kty = format!("std::tuple<{}>", ktys.join(", "));
        let decl = format!("scrub::rt::StreamSite<{}, {rty}, {kty}> {site};", f.cpp);
        self.ctxs[ci].decls.push(decl);
        let key = format!("{kty}{{{}}}", consts.join(", "));
        let code = format!("{site}.at({key}, {idx}, [&](int64_t {rvar}) -> {rty} {{ return {site}.s->push({}); }})", ins.join(", "));
        (code, Self::ret_ty(f))
    }

    // ───────────── user functions ─────────────

    fn ty_key(t: &Ty) -> String {
        match t {
            Ty::Table(s) => format!("table[{}]", s.cols.iter().map(|(n, d)| format!("{n}:{d}")).collect::<Vec<_>>().join(",")),
            Ty::List(e) => format!("list<{}>", Self::ty_key(e)),
            Ty::Tuple(v) => format!("({})", v.iter().map(Self::ty_key).collect::<Vec<_>>().join(",")),
            other => other.name(),
        }
    }

    fn user_call(&mut self, span: Span, name: &str, args: &[Expr]) -> (String, Ty) {
        let (params, ret, body, fspan) = {
            let f = &self.funcs[name];
            (f.params.clone(), f.ret.clone(), f.body.clone(), f.span)
        };
        if args.len() != params.len() {
            self.error(span, "E_ARGS", format!("`{name}` takes {} value{} but {} {} given", params.len(), if params.len() == 1 { "" } else { "s" }, args.len(), if args.len() == 1 { "was" } else { "were" }), None);
            return ("0".into(), Ty::Int);
        }
        let mut codes = Vec::new();
        let mut tys = Vec::new();
        for (a, p) in args.iter().zip(params.iter()) {
            let (c, t) = self.expr(a);
            if t == Ty::Unit {
                self.error(a.span, "E_TYPE", "this expression has no value", None);
            }
            let (c, t) = match &p.ty {
                Some(tr) => {
                    let want = ty_from_ref(tr);
                    match self.coerce(&c, &t, &want, true) {
                        Some(cc) => (cc, if matches!(want, Ty::Table(_)) { t.clone() } else { want }),
                        None => {
                            self.error(a.span, "E_TYPE", format!("`{name}` expects {} for `{}` but got {}", want.name(), p.name, t.name()), None);
                            (c, t)
                        }
                    }
                }
                None => (c, t),
            };
            let c = if matches!(t, Ty::List(_)) { format!("scrub::rt::own({c})") } else { c };
            codes.push(c);
            tys.push(t);
        }
        let key = format!("{name}|{}", tys.iter().map(Self::ty_key).collect::<Vec<_>>().join("|"));
        if let Some((cpp, rty)) = self.func_insts.get(&key).cloned() {
            if self.inst_in_progress.contains(&key) {
                self.error(span, "E_RECURSION", format!("`{name}` calls itself; recursive `define`s are not supported yet"), None);
            }
            return (format!("{cpp}({})", codes.join(", ")), rty);
        }
        // instantiate
        let id = self.next_id();
        let cpp = format!("f_{name}_{id}");
        self.func_insts.insert(key.clone(), (cpp.clone(), Ty::Unit));
        self.inst_in_progress.insert(key.clone());
        let saved_scopes = std::mem::replace(&mut self.scopes, vec![Scope { hard: true, ..Default::default() }]);
        let saved_ctxs = std::mem::take(&mut self.ctxs);
        let saved_frames = std::mem::take(&mut self.frames);
        let saved_over = std::mem::take(&mut self.overrides);
        self.in_func += 1;
        self.branch_gives.push(Vec::new());
        let mut pdecl = Vec::new();
        for (p, t) in params.iter().zip(tys.iter()) {
            let info = self.declare_local(&p.name, t.clone());
            pdecl.push(format!("{} {}", t.cpp(), info.cpp));
        }
        let line = self.line_dir(fspan.line);
        let _ = line;
        let body_code = self.stmts(&body);
        let gives = self.branch_gives.pop().unwrap();
        self.in_func -= 1;
        self.scopes = saved_scopes;
        self.ctxs = saved_ctxs;
        self.frames = saved_frames;
        self.overrides = saved_over;
        self.inst_in_progress.remove(&key);
        let rty = match &ret {
            Some(tr) => ty_from_ref(tr),
            None => {
                let mut acc: Option<Ty> = None;
                for (gl, gt) in &gives {
                    let t = if gt.len() == 1 { gt[0].clone() } else if gt.is_empty() { Ty::Unit } else { Ty::Tuple(gt.clone()) };
                    acc = match acc {
                        None => Some(t),
                        Some(prev) => match unify_ty(&prev, &t) {
                            Some(u) => Some(u),
                            None => {
                                self.error(Span::new(*gl, 1, *gl, 1), "E_GIVE", format!("`give` in `{name}` must return {}, found {} at line {gl}", give_ty_name(&prev), give_ty_name(&t)), None);
                                Some(prev)
                            }
                        },
                    };
                }
                acc.unwrap_or(Ty::Unit)
            }
        };
        let tail = if rty == Ty::Unit { String::new() } else { format!("throw std::runtime_error(\"function `{name}` ended without giving a value\");\n") };
        let _ = write!(self.func_code, "static {} {cpp}({}) {{\n{body_code}{tail}}}\n", rty.cpp(), pdecl.join(", "));
        self.func_insts.insert(key, (cpp.clone(), rty.clone()));
        (format!("{cpp}({})", codes.join(", ")), rty)
    }

    // ───────────── python ─────────────

    fn py_call(&mut self, span: Span, alias: &str, fname: &str, args: &[Expr]) -> (String, Ty) {
        self.includes.insert("scrub/rt_value.hpp".into());
        self.includes.insert("scrub/rt_py.hpp".into());
        let f = self.py.get(alias).and_then(|p| p.funcs.get(fname)).cloned();
        let Some(f) = f else {
            let have: Vec<String> = self.py.get(alias).map(|p| p.funcs.keys().cloned().collect()).unwrap_or_default();
            let mut hint = None;
            for h in &have {
                if lev(fname, h) <= 2 {
                    hint = Some(format!("did you mean `{h}`?"));
                }
            }
            self.error(span, "E_PY_FUNC", format!("python import `{alias}` has no function `{fname}`"), hint);
            return ("scrub::Value()".into(), Ty::Any);
        };
        if args.len() > f.params.len() {
            self.error(span, "E_ARGS", format!("`{alias}.{fname}` takes at most {} values but {} were given", f.params.len(), args.len()), None);
        }
        let mut vals = Vec::new();
        for a in args {
            let (c, t) = self.expr(a);
            vals.push(self.to_value(&c, &t));
        }
        let rty = ty_from_text(&f.returns);
        let call = format!("scrub::rt::py_call({}, {}, std::vector<scrub::Value>{{{}}})", cpp_str(alias), cpp_str(fname), vals.join(", "));
        self.deterministic = false;
        match &rty {
            Ty::Any => (call, Ty::Any),
            t => (format!("scrub::rt::from_any<{}>({call})", t.cpp()), t.clone()),
        }
    }

    // ───────────── branch ─────────────

    fn always_gives(body: &[Stmt]) -> bool {
        match body.last().map(|s| &s.kind) {
            Some(StmtKind::Give(_)) => true,
            Some(StmtKind::When { arms, otherwise: Some(o) }) => arms.iter().all(|(_, b)| Self::always_gives(b)) && Self::always_gives(o),
            _ => false,
        }
    }

    pub fn branch(&mut self, span: Span, at: &Expr, in_table: &Option<Box<Expr>>, body: &[Stmt], otherwise: &Option<Vec<Stmt>>, want_value: bool) -> (String, Ty) {
        let at_code = self.int_expr(at, "at");
        let depth = self.ctxs.iter().filter(|c| c.is_branch).count();
        if depth >= 8 {
            self.error(span, "E_BRANCH_DEPTH", "branches are nested too deeply (limit 8)", None);
            return ("0".into(), Ty::Int);
        }
        let parent = (0..self.ctxs.len()).rev().find(|&i| !self.ctxs[i].hidden);
        let id = self.next_id();
        let (tbl_code, schema, dataset, share, rows_var, tbl_decl) = match in_table {
            Some(t) => {
                let Some(tr) = self.table_value(t, "`branch ... in`") else {
                    return ("0".into(), Ty::Int);
                };
                let tn = format!("btbl_{id}");
                (tn.clone(), tr.schema.clone(), tr.dataset.clone(), None, format!("brows_{id}"), format!("const scrub::Table& {tn} = {};\nconst int64_t brows_{id} = {tn}.rows;\n", tr.code))
            }
            None => {
                let Some(pi) = parent else {
                    self.error(span, "E_BRANCH", "a `branch` outside `over` needs `in <table>`", Some("write: branch at 10 in nq".into()));
                    return ("0".into(), Ty::Int);
                };
                let p = &self.ctxs[pi];
                (p.table_cpp.clone(), p.schema.clone(), p.dataset.clone(), Some(pi), p.rows.clone(), String::new())
            }
        };
        let idx = format!("bi_{id}");
        // frames: stop inside the branch body leaves the body
        let brk = format!("brk_{id}");
        self.ctxs.push(Ctx {
            id,
            table_cpp: tbl_code.clone(),
            schema,
            idx: idx.clone(),
            rows: rows_var.clone(),
            used: vec![],
            decls: vec![],
            name: self.ctxs.last().map(|c| c.name.clone()).unwrap_or_default(),
            is_branch: true,
            steps: None,
            from_var: "0".into(),
            share,
            dataset: if share.is_none() { dataset } else { None },
            hidden: false,
        });
        self.frames.push(Frame { kind: FrameKind::BranchOnce, cont: String::new(), brk: brk.clone(), next: String::new(), guard: String::new(), rows: rows_var.clone(), idx: idx.clone() });
        self.push_scope();
        self.scopes.last_mut().unwrap().soft = true;
        self.branch_gives.push(Vec::new());
        let body_code = self.stmts(body);
        let other_code = otherwise.as_ref().map(|o| {
            self.stmts(o)
        });
        let gives = self.branch_gives.pop().unwrap();
        self.pop_scope();
        self.frames.pop();
        let ctx = self.ctxs.pop().unwrap();
        let prologue = self.ctx_prologue(&ctx);

        // result type
        let mut rty: Option<Ty> = None;
        for (gl, gt) in &gives {
            let t = if gt.len() == 1 { gt[0].clone() } else if gt.is_empty() { Ty::Unit } else { Ty::Tuple(gt.clone()) };
            rty = match rty {
                None => Some(t),
                Some(prev) => match unify_ty(&prev, &t) {
                    Some(u) => Some(u),
                    None => {
                        self.error(Span::new(*gl, 1, *gl, 1), "E_GIVE", format!("`give` in a branch must return {}, found {} at line {gl}", give_ty_name(&prev), give_ty_name(&t)), None);
                        Some(prev)
                    }
                },
            };
        }
        let rty = rty.unwrap_or(Ty::Unit);
        if want_value && rty == Ty::Unit {
            self.error(span, "E_BRANCH", "this `branch` never gives a value", Some("end the branch with `give <value>`".into()));
        }
        if want_value && otherwise.is_none() && !Self::always_gives(body) {
            self.error(span, "E_BRANCH", "this `branch` can finish without giving a value", Some("add an `otherwise` part that gives a value, e.g. `otherwise` + `give nan`".into()));
        }
        let rcpp = rty.cpp();
        let mut out = String::new();
        let _ = write!(out, "[&]() -> {rcpp} {{\n{tbl_decl}int64_t {idx} = {at_code};\n{prologue}");
        let _ = write!(out, "if ({idx} >= 0 && {idx} < {rows_var}) {{\n{{\n{body_code}}}\n{brk}:;\n}}\n");
        match other_code {
            Some(oc) => {
                let _ = write!(out, "{oc}");
            }
            None => {}
        }
        if rty != Ty::Unit {
            let _ = writeln!(out, "throw std::runtime_error(\"branch at row \" + std::to_string({idx}) + \" ended without giving a value (outside the table or no `give` reached); add an `otherwise` part\");");
        }
        out.push_str("}()");
        (out, rty)
    }
}

/// `give` values print as a tuple even when there is one: `(text)`, `(text, int)`.
fn give_ty_name(t: &Ty) -> String {
    match t {
        Ty::Tuple(_) => t.name(),
        other => format!("({})", other.name()),
    }
}
