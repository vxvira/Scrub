//! Table verbs: where, sort, first/last n, with, select, drop, rename, summarize, join, stack, describe.
//! Generated code calls runtime/include/scrub/tableops.hpp.

use crate::ast::*;
use crate::codegen::TRef;
use crate::sema::*;
use std::rc::Rc;

struct VCtx {
    tbl: String,
    idx: String,
    rows: String,
}

fn schema_from(cols: Vec<(String, String)>, like: &Schema) -> Rc<Schema> {
    let pt = like.primary_time.clone().filter(|p| cols.iter().any(|(n, _)| n == p));
    Rc::new(Schema { cols, primary_time: pt, tz: like.tz.clone() })
}

fn cpp_names(names: &[String]) -> String {
    format!("std::vector<std::string>{{{}}}", names.iter().map(|n| cpp_str(n)).collect::<Vec<_>>().join(", "))
}

impl<'a> Gen<'a> {
    fn push_vctx(&mut self, schema: Rc<Schema>, name: &str) -> VCtx {
        let id = self.next_id();
        let v = VCtx { tbl: format!("vt_{id}"), idx: format!("vi_{id}"), rows: format!("vrows_{id}") };
        self.ctxs.push(Ctx {
            id,
            table_cpp: v.tbl.clone(),
            schema,
            idx: v.idx.clone(),
            rows: v.rows.clone(),
            used: vec![],
            decls: vec![],
            name: name.into(),
            is_branch: false,
            steps: None,
            from_var: "0".into(),
            share: None,
            dataset: None,
            hidden: false,
        });
        v
    }

    fn pop_vctx(&mut self) -> String {
        let ctx = self.ctxs.pop().unwrap();
        self.ctx_prologue(&ctx)
    }

    fn verb_table(&mut self, e: &Expr, what: &str) -> Option<TRef> {
        let t = self.table_value(e, what)?;
        if let Some(ds) = &t.dataset {
            self.mark_all(ds);
        }
        Some(t)
    }

    fn require_cols(&mut self, span: Span, schema: &Schema, cols: &[String], what: &str) -> bool {
        let mut ok = true;
        for c in cols {
            if schema.find(c).is_none() {
                let names: Vec<String> = schema.cols.iter().map(|c| c.0.clone()).collect();
                let mut hint = None;
                for n in &names {
                    if lev(c, n) <= 2 {
                        hint = Some(format!("did you mean `{n}`?"));
                    }
                }
                self.error(span, "E_COLUMN", format!("{what}: the table has no column `{c}` (columns: {})", names.join(", ")), hint);
                ok = false;
            }
        }
        ok
    }

    fn fail_tbl(&self) -> (String, Ty) {
        ("scrub::Table()".into(), Ty::Table(Rc::new(Schema { cols: vec![], primary_time: None, tz: None })))
    }

    /// column maker call for a computed value of type `t`
    fn maker(&mut self, span: Span, name: &str, t: &Ty, rows: &str, idx: &str, code: &str) -> Option<(String, &'static str)> {
        let (f, dt) = match t {
            Ty::Float | Ty::Float32 => ("make_f64_column", "f64"),
            Ty::Int | Ty::Int32 | Ty::Clock => ("make_i64_column", "i64"),
            Ty::Bool => ("make_bool_column", "bool"),
            Ty::Time => ("make_time_column", "time"),
            Ty::Text => ("make_text_column", "text"),
            other => {
                self.error(span, "E_TYPE", format!("column `{name}` cannot hold {}", other.name()), None);
                return None;
            }
        };
        Some((format!("scrub::{f}({}, {rows}, [&](int64_t {idx}) {{ return {code}; }})", cpp_str(name)), dt))
    }

    /// One `with` step: adds/replaces `name` computed from the columns of `cur`.
    fn with_step(&mut self, span: Span, cur: &str, schema: &Rc<Schema>, name: &str, value: &Expr) -> Option<(String, Rc<Schema>)> {
        let v = self.push_vctx(schema.clone(), "with");
        let (c, t) = self.expr(value);
        let made = self.maker(span, name, &t, &v.rows, &v.idx, &c);
        let pro = self.pop_vctx();
        let (mk, dt) = made?;
        let mut cols = schema.cols.clone();
        match cols.iter_mut().find(|(n, _)| n == name) {
            Some(slot) => slot.1 = dt.to_string(),
            None => cols.push((name.to_string(), dt.to_string())),
        }
        let code = format!("[&]() {{\nconst scrub::Table& {tbl} = {cur};\nconst int64_t {rows} = {tbl}.rows;\n{pro}return scrub::with_columns({tbl}, std::vector<scrub::Column>{{{mk}}});\n}}()", tbl = v.tbl, rows = v.rows);
        Some((code, schema_from(cols, schema)))
    }

    pub fn table_verb(&mut self, e: &Expr) -> (String, Ty) {
        self.includes.insert("scrub/tableops.hpp".into());
        match &e.kind {
            ExprKind::Where { table, cond } => {
                let Some(t) = self.verb_table(table, "`where`") else { return self.fail_tbl() };
                let v = self.push_vctx(t.schema.clone(), "where");
                let c = self.cond_code(cond);
                let pro = self.pop_vctx();
                (
                    format!("[&]() {{\nconst scrub::Table& {tbl} = {code};\nconst int64_t {rows} = {tbl}.rows;\n{pro}return scrub::filter_rows({tbl}, [&](int64_t {idx}) -> bool {{ return {c}; }});\n}}()", tbl = v.tbl, rows = v.rows, idx = v.idx, code = t.code),
                    Ty::Table(t.schema),
                )
            }
            ExprKind::Sort { table, keys } => {
                let Some(t) = self.verb_table(table, "`sort`") else { return self.fail_tbl() };
                let names: Vec<String> = keys.iter().map(|k| k.0.clone()).collect();
                if !self.require_cols(e.span, &t.schema, &names, "sort") {
                    return self.fail_tbl();
                }
                let ks: Vec<String> = keys.iter().map(|(n, d)| format!("scrub::SortKey{{{}, {}}}", cpp_str(n), d)).collect();
                (format!("scrub::sort_by({}, std::vector<scrub::SortKey>{{{}}})", t.code, ks.join(", ")), Ty::Table(t.schema))
            }
            ExprKind::FirstN { n, table, last } => {
                let Some(t) = self.verb_table(table, if *last { "`last n of`" } else { "`first n of`" }) else { return self.fail_tbl() };
                let nc = self.int_expr(n, "the row count");
                (format!("scrub::{}({}, {nc})", if *last { "tail" } else { "head" }, t.code), Ty::Table(t.schema))
            }
            ExprKind::With { table, cols } => {
                let Some(t) = self.verb_table(table, "`with`") else { return self.fail_tbl() };
                let mut cur = t.code.clone();
                let mut schema = t.schema.clone();
                for (name, value) in cols {
                    match self.with_step(e.span, &cur, &schema, name, value) {
                        Some((c, s)) => {
                            cur = c;
                            schema = s;
                        }
                        None => return self.fail_tbl(),
                    }
                }
                (cur, Ty::Table(schema))
            }
            ExprKind::Select { table, items } => {
                let Some(t) = self.verb_table(table, "`select`") else { return self.fail_tbl() };
                let mut cur = t.code.clone();
                let mut schema = t.schema.clone();
                let mut names = Vec::new();
                for (name, value) in items {
                    names.push(name.clone());
                    if let Some(v) = value {
                        match self.with_step(e.span, &cur, &schema, name, v) {
                            Some((c, s)) => {
                                cur = c;
                                schema = s;
                            }
                            None => return self.fail_tbl(),
                        }
                    }
                }
                if !self.require_cols(e.span, &schema, &names, "select") {
                    return self.fail_tbl();
                }
                let cols: Vec<(String, String)> = names.iter().map(|n| (n.clone(), schema.find(n).unwrap().to_string())).collect();
                (format!("scrub::select({cur}, {})", cpp_names(&names)), Ty::Table(schema_from(cols, &schema)))
            }
            ExprKind::Drop { table, cols } => {
                let Some(t) = self.verb_table(table, "`drop`") else { return self.fail_tbl() };
                if !self.require_cols(e.span, &t.schema, cols, "drop") {
                    return self.fail_tbl();
                }
                let rest: Vec<(String, String)> = t.schema.cols.iter().filter(|(n, _)| !cols.contains(n)).cloned().collect();
                (format!("scrub::drop({}, {})", t.code, cpp_names(cols)), Ty::Table(schema_from(rest, &t.schema)))
            }
            ExprKind::Rename { table, pairs } => {
                let Some(t) = self.verb_table(table, "`rename`") else { return self.fail_tbl() };
                let olds: Vec<String> = pairs.iter().map(|p| p.0.clone()).collect();
                if !self.require_cols(e.span, &t.schema, &olds, "rename") {
                    return self.fail_tbl();
                }
                let cols: Vec<(String, String)> = t
                    .schema
                    .cols
                    .iter()
                    .map(|(n, d)| (pairs.iter().find(|p| &p.0 == n).map(|p| p.1.clone()).unwrap_or(n.clone()), d.clone()))
                    .collect();
                let mut pt = t.schema.primary_time.clone();
                if let Some(p) = &pt {
                    if let Some(r) = pairs.iter().find(|x| &x.0 == p) {
                        pt = Some(r.1.clone());
                    }
                }
                let ps: Vec<String> = pairs.iter().map(|(a, b)| format!("{{{}, {}}}", cpp_str(a), cpp_str(b))).collect();
                (
                    format!("scrub::rename({}, std::vector<std::pair<std::string, std::string>>{{{}}})", t.code, ps.join(", ")),
                    Ty::Table(Rc::new(Schema { cols, primary_time: pt, tz: t.schema.tz.clone() })),
                )
            }
            ExprKind::Summarize { table, by, aggs } => self.summarize(e.span, table, by, aggs),
            ExprKind::Join { a, b, on, left } => {
                let Some(ta) = self.verb_table(a, "`join`") else { return self.fail_tbl() };
                let Some(tb) = self.verb_table(b, "`join`") else { return self.fail_tbl() };
                if !(self.require_cols(e.span, &ta.schema, on, "join (left table)") && self.require_cols(e.span, &tb.schema, on, "join (right table)")) {
                    return self.fail_tbl();
                }
                let mut cols = ta.schema.cols.clone();
                for (n, d) in &tb.schema.cols {
                    if on.contains(n) {
                        continue;
                    }
                    let mut name = n.clone();
                    if cols.iter().any(|(x, _)| *x == name) {
                        name.push_str("_right");
                    }
                    cols.push((name, d.clone()));
                }
                (
                    format!("scrub::join_tables({}, {}, {}, scrub::JoinKind::{})", ta.code, tb.code, cpp_names(on), if *left { "Left" } else { "Inner" }),
                    Ty::Table(schema_from(cols, &ta.schema)),
                )
            }
            ExprKind::Stack { a, b } => {
                let Some(ta) = self.verb_table(a, "`stack`") else { return self.fail_tbl() };
                let Some(tb) = self.verb_table(b, "`stack`") else { return self.fail_tbl() };
                let an: Vec<&String> = ta.schema.cols.iter().map(|c| &c.0).collect();
                let bn: Vec<&String> = tb.schema.cols.iter().map(|c| &c.0).collect();
                let mut sa = an.clone();
                let mut sb = bn.clone();
                sa.sort();
                sb.sort();
                if sa != sb {
                    self.error(e.span, "E_STACK", format!("`stack` needs the same columns in both tables (left: {}; right: {})", an.iter().map(|s| s.as_str()).collect::<Vec<_>>().join(", "), bn.iter().map(|s| s.as_str()).collect::<Vec<_>>().join(", ")), None);
                    return self.fail_tbl();
                }
                let cols: Vec<(String, String)> = ta
                    .schema
                    .cols
                    .iter()
                    .map(|(n, d)| {
                        let od = tb.schema.find(n).unwrap_or(d);
                        let nd = if d == od {
                            d.clone()
                        } else if matches!((d.as_str(), od), ("f64" | "f32" | "i64" | "i32" | "bool", "f64" | "f32" | "i64" | "i32" | "bool")) {
                            if d.starts_with('f') || od.starts_with('f') { "f64".into() } else { "i64".into() }
                        } else {
                            d.clone()
                        };
                        (n.clone(), nd)
                    })
                    .collect();
                (format!("scrub::stack_tables({}, {})", ta.code, tb.code), Ty::Table(schema_from(cols, &ta.schema)))
            }
            ExprKind::Describe(t) => {
                let Some(tr) = self.verb_table(t, "`describe`") else { return self.fail_tbl() };
                let mut cols = vec![("stat".to_string(), "text".to_string())];
                for (n, _) in &tr.schema.cols {
                    cols.push((n.clone(), "f64".to_string()));
                }
                (format!("scrub::describe({})", tr.code), Ty::Table(Rc::new(Schema { cols, primary_time: None, tz: None })))
            }
            _ => {
                self.error(e.span, "E_INTERNAL", "unsupported expression form", None);
                ("0".into(), Ty::Int)
            }
        }
    }

    fn summarize(&mut self, span: Span, table: &Expr, by: &[String], aggs: &[(String, Expr)]) -> (String, Ty) {
        let Some(t) = self.verb_table(table, "`summarize`") else { return self.fail_tbl() };
        if !self.require_cols(span, &t.schema, by, "summarize by") {
            return self.fail_tbl();
        }
        let mut specs = Vec::new();
        let mut cols: Vec<(String, String)> = by.iter().map(|k| (k.clone(), t.schema.find(k).unwrap().to_string())).collect();
        for (out, ex) in aggs {
            let ExprKind::Call { path, args } = &ex.kind else {
                self.error(ex.span, "E_AGG", format!("`{out}` must be an aggregate such as sum(col), mean(col) or count()"), Some("compute extra columns after summarizing with `with`".into()));
                return self.fail_tbl();
            };
            if path.len() != 1 {
                self.error(ex.span, "E_AGG", "aggregate functions are written like sum(col)", None);
                return self.fail_tbl();
            }
            let fname = path[0].as_str();
            let (canon, mut arg) = match fname {
                "count" => ("count", f64::NAN),
                "sum" => ("sum", f64::NAN),
                "mean" | "avg" => ("mean", f64::NAN),
                "min" => ("min", f64::NAN),
                "max" => ("max", f64::NAN),
                "first" => ("first", f64::NAN),
                "last" => ("last", f64::NAN),
                "median" => ("median", f64::NAN),
                "std" | "stdev" => ("std", f64::NAN),
                "var" | "variance" => ("var", f64::NAN),
                "nunique" => ("nunique", f64::NAN),
                "percentile" => ("percentile", f64::NAN),
                p if p.starts_with('p') && p[1..].parse::<f64>().is_ok() => ("percentile", p[1..].parse::<f64>().unwrap() / 100.0),
                other => {
                    self.error(ex.span, "E_AGG", format!("`{other}` is not an aggregate (use count, sum, mean, min, max, first, last, median, std, var, nunique, percentile)"), Some("compute extra columns after summarizing with `with`".into()));
                    return self.fail_tbl();
                }
            };
            let col = match args.first() {
                None if canon == "count" => String::new(),
                Some(Expr { kind: ExprKind::Ident(c), .. }) => c.clone(),
                _ => {
                    self.error(ex.span, "E_AGG", format!("`{fname}` needs a column name, e.g. {fname}(pnl)"), None);
                    return self.fail_tbl();
                }
            };
            if !col.is_empty() && !self.require_cols(ex.span, &t.schema, &[col.clone()], "summarize") {
                return self.fail_tbl();
            }
            if canon == "percentile" && fname == "percentile" {
                match args.get(1).map(|a| &a.kind) {
                    Some(ExprKind::Float(v)) => arg = *v,
                    Some(ExprKind::Int(v)) => arg = *v as f64,
                    _ => {
                        self.error(ex.span, "E_AGG", "percentile(col, p) needs a number p between 0 and 1", None);
                        return self.fail_tbl();
                    }
                }
            }
            let indt = if col.is_empty() { "i64".to_string() } else { t.schema.find(&col).unwrap().to_string() };
            let outdt = match canon {
                "count" | "nunique" => "i64".to_string(),
                "sum" => if matches!(indt.as_str(), "i64" | "i32" | "bool") { "i64".into() } else { "f64".into() },
                "min" | "max" | "first" | "last" => if indt == "f32" { "f64".into() } else if indt == "i32" { "i64".into() } else { indt.clone() },
                _ => "f64".to_string(),
            };
            cols.push((out.clone(), outdt));
            let argc = if arg.is_nan() { "scrub::NaN".to_string() } else { crate::codegen::flit(arg) };
            specs.push(format!("scrub::AggSpec{{{}, {}, {}, {argc}}}", cpp_str(out), cpp_str(canon), cpp_str(&col)));
        }
        (
            format!("scrub::summarize_builtin({}, {}, std::vector<scrub::AggSpec>{{{}}})", t.code, cpp_names(by), specs.join(", ")),
            Ty::Table(Rc::new(Schema { cols, primary_time: None, tz: t.schema.tz.clone() })),
        )
    }
}
