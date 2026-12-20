//! Scrub parser: tokens (lexer.rs) -> AST (ast.rs). Grammar contract: docs/SPEC.md sections 4 and 5.
//!
//! Design notes
//! - Recursive descent with one token of context plus a few pure lookaheads (no backtracking, so parse time
//!   is linear in the number of tokens).
//! - Never panics, always terminates, always returns a (possibly partial) `Program` together with diagnostics.
//!   Errors abort the current statement; the parser then skips to the end of that line and carries on.
//!   Block statements recover inside their header so their body and `end` still match up.
//! - Keywords are contextual. Reserved words are only rejected at declaration sites (variables, aliases,
//!   function names and parameters), so `time`, `clock` and friends still work as column names.
//! - A placeholder `Ident("<error>")` stands in for expressions that failed to parse.

use crate::api::{Diagnostic, Severity};
use crate::ast::*;
use crate::lexer::{self, StrTok, Tok, Token};

pub struct ParseResult {
    pub program: Program,
    pub diagnostics: Vec<Diagnostic>,
    /// legacy mode only: byte offsets where a `;` is missing (right after the last token of the statement)
    pub missing_semis: Vec<usize>,
}

/// Parse a whole source text. Recovers from errors and reports as many as it reasonably can.
/// Every statement that is not a block must end with `;`.
pub fn parse(source: &str) -> ParseResult {
    parse_with(source, false)
}

/// `legacy`: accept the old syntax where a statement simply ends at the end of its line, and record where a `;`
/// would go (`ParseResult::missing_semis`). Only used to migrate old sources.
pub fn parse_with(source: &str, legacy: bool) -> ParseResult {
    let lx = lexer::lex(source);
    let mut p = Parser::new(source, lx.tokens);
    p.legacy = legacy;
    let program = p.parse_program();
    let mut diagnostics = lx.diagnostics;
    diagnostics.extend(p.diags);
    diagnostics.sort_by_key(|d| (d.line, d.col));
    diagnostics.truncate(500);
    ParseResult { program, diagnostics, missing_semis: p.missing_semis }
}

const MAX_DEPTH: u32 = 100;
const MAX_CHAIN: u32 = 2000;
const MAX_LIST_OF: usize = 8;
const NO_MATCH: u32 = u32::MAX;

/// Reserved words that never start a value (so they cannot be read as a name in an expression).
const NON_VALUE: &[&str] = &[
    "load", "use", "python", "module", "as", "over", "from", "to", "step", "when", "then", "otherwise", "end",
    "walk", "limit", "at", "in", "give", "jmp", "skip", "stop", "repeat", "times", "while", "for", "each",
    "record", "define", "gives", "show", "say", "debug", "plot", "chart", "using", "with", "save", "where", "by",
    "desc", "asc", "on", "left", "of", "add", "and", "or", "not", "is", "between", "before", "after", "crosses",
    "above", "below", "ago", "div", "mod",
];

/// Words that continue or end an expression; used to decide whether `first`/`last` is a verb.
const OPERATOR_WORDS: &[&str] = &[
    "and", "or", "not", "is", "in", "at", "as", "then", "to", "from", "step", "limit", "by", "on", "with", "using",
    "where", "div", "mod", "otherwise", "end", "of", "between", "before", "after", "crosses", "above", "below",
    "ago", "times",
];

const STMT_KEYWORDS: &[&str] = &[
    "load", "use", "over", "walk", "when", "otherwise", "repeat", "while", "for", "jmp", "skip", "stop", "give",
    "record", "define", "say", "show", "debug", "save", "plot", "chart", "branch", "end",
];

const BLOCK_OPENERS: &[&str] = &["over", "walk", "when", "repeat", "while", "for", "define", "chart"];

#[derive(Debug)]
struct Abort;
type PResult<T> = Result<T, Abort>;

struct Opener {
    name: &'static str,
    span: Span,
}

struct Parser<'a> {
    src: &'a str,
    toks: Vec<Token>,
    pos: usize,
    /// for each `(` / `[` token: index of its closing token
    matching: Vec<u32>,
    diags: Vec<Diagnostic>,
    prev_span: Span,
    depth: u32,
    /// inside `load`'s path: `as` belongs to the statement, not to the expression
    no_as: bool,
    /// top level of a `{...}` interpolation: `as percent` etc. belong to the interpolation
    no_fmt_as: bool,
    /// inside the condition of `where`: a further `where` / `with` belongs to the enclosing table expression
    in_where: bool,
    /// accept statements without `;` (migration only)
    legacy: bool,
    /// byte offset just after the last real token consumed
    prev_end: usize,
    /// the token just consumed closed a `branch ... end` block
    after_block_end: bool,
    missing_semis: Vec<usize>,
}

fn fmt_word(w: &str) -> Option<FmtSpec> {
    Some(match w {
        "percent" => FmtSpec::Percent,
        "money" => FmtSpec::Money,
        "sci" => FmtSpec::Sci,
        "int" => FmtSpec::Int,
        "text" => FmtSpec::Text,
        "date" => FmtSpec::Date,
        "time" => FmtSpec::Time,
        "clock" => FmtSpec::Clock,
        _ => return None,
    })
}

fn simple_type(w: &str) -> Option<TypeRef> {
    Some(match w {
        "int" => TypeRef::Int,
        "float" => TypeRef::Float,
        "bool" => TypeRef::Bool,
        "text" => TypeRef::Text,
        "time" => TypeRef::Time,
        "clock" => TypeRef::Clock,
        "table" => TypeRef::Table,
        "any" => TypeRef::Any,
        "matrix" => TypeRef::Matrix,
        _ => return None,
    })
}

fn is_assign_op(t: &Tok) -> bool {
    matches!(t, Tok::Assign | Tok::PlusEq | Tok::MinusEq | Tok::StarEq | Tok::SlashEq)
}

fn assign_op_of(t: &Tok) -> AssignOp {
    match t {
        Tok::PlusEq => AssignOp::Add,
        Tok::MinusEq => AssignOp::Sub,
        Tok::StarEq => AssignOp::Mul,
        Tok::SlashEq => AssignOp::Div,
        _ => AssignOp::Set,
    }
}

fn err_expr(span: Span) -> Expr {
    Expr::new(span, ExprKind::Ident("<error>".to_string()))
}

fn mk_bin(op: BinOp, l: Expr, r: Expr) -> Expr {
    let span = l.span.to(r.span);
    Expr::new(span, ExprKind::Binary(op, Box::new(l), Box::new(r)))
}

fn plain_text(e: &Expr) -> Option<String> {
    match &e.kind {
        ExprKind::Text(parts) => {
            let mut s = String::new();
            for p in parts {
                match p {
                    StrPart::Lit(l) => s.push_str(l),
                    StrPart::Interp { .. } => return None,
                }
            }
            Some(s)
        }
        _ => None,
    }
}

/// Optimal-string-alignment edit distance (insert, delete, substitute, adjacent swap).
fn edit_distance(a: &str, b: &str) -> usize {
    let a: Vec<char> = a.chars().collect();
    let b: Vec<char> = b.chars().collect();
    let (n, m) = (a.len(), b.len());
    let mut d = vec![vec![0usize; m + 1]; n + 1];
    for i in 0..=n {
        d[i][0] = i;
    }
    for j in 0..=m {
        d[0][j] = j;
    }
    for i in 1..=n {
        for j in 1..=m {
            let cost = if a[i - 1] == b[j - 1] { 0 } else { 1 };
            d[i][j] = (d[i - 1][j] + 1).min(d[i][j - 1] + 1).min(d[i - 1][j - 1] + cost);
            if i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1] {
                d[i][j] = d[i][j].min(d[i - 2][j - 2] + 1);
            }
        }
    }
    d[n][m]
}

fn typo_of(word: &str) -> Option<&'static str> {
    if word.chars().count() < 3 {
        return None;
    }
    let limit = if word.chars().count() <= 5 { 1 } else { 2 };
    let mut best: Option<(&'static str, usize)> = None;
    for kw in STMT_KEYWORDS {
        let d = edit_distance(word, kw);
        if d <= limit && d > 0 && best.map_or(true, |(_, bd)| d < bd) {
            best = Some((kw, d));
        }
    }
    best.map(|(k, _)| k)
}

/// File stem of a path, made into an identifier (used as the default `load` alias).
fn alias_from_path(path: &str) -> String {
    let last = path.rsplit(|c| c == '/' || c == '\\').next().unwrap_or(path);
    let stem = match last.rfind('.') {
        Some(i) if i > 0 => &last[..i],
        _ => last,
    };
    let mut s: String = stem.chars().map(|c| if c.is_ascii_alphanumeric() || c == '_' { c } else { '_' }).collect();
    if s.is_empty() {
        s.push_str("data");
    }
    if s.chars().next().map_or(false, |c| c.is_ascii_digit()) {
        s.insert(0, '_');
    }
    s
}

impl<'a> Parser<'a> {
    fn new(src: &'a str, mut toks: Vec<Token>) -> Parser<'a> {
        if toks.last().map_or(true, |t| !matches!(t.tok, Tok::Eof)) {
            let sp = toks.last().map(|t| Span::new(t.span.end_line, t.span.end_col, t.span.end_line, t.span.end_col));
            let sp = sp.unwrap_or(Span::new(1, 1, 1, 1));
            let at = toks.last().map_or(0, |t| t.end);
            toks.push(Token { tok: Tok::Eof, span: sp, start: at, end: at });
        }
        let mut matching = vec![NO_MATCH; toks.len()];
        let mut stack: Vec<(usize, bool)> = Vec::new();
        for (i, t) in toks.iter().enumerate() {
            match t.tok {
                Tok::LParen => stack.push((i, true)),
                Tok::LBracket => stack.push((i, false)),
                Tok::RParen => {
                    if let Some(&(o, true)) = stack.last() {
                        matching[o] = i as u32;
                        stack.pop();
                    }
                }
                Tok::RBracket => {
                    if let Some(&(o, false)) = stack.last() {
                        matching[o] = i as u32;
                        stack.pop();
                    }
                }
                _ => {}
            }
        }
        let first = toks[0].span;
        Parser {
            src,
            toks,
            pos: 0,
            matching,
            diags: Vec::new(),
            prev_span: Span::new(first.line, first.col, first.line, first.col),
            depth: 0,
            no_as: false,
            no_fmt_as: false,
            in_where: false,
            legacy: false,
            prev_end: 0,
            after_block_end: false,
            missing_semis: Vec::new(),
        }
    }

    // ---- token access --------------------------------------------------------------------------------

    fn tok(&self) -> &Tok {
        &self.toks[self.pos].tok
    }

    fn tok_at(&self, i: usize) -> &Tok {
        &self.toks[i.min(self.toks.len() - 1)].tok
    }

    fn peek_n(&self, n: usize) -> &Tok {
        self.tok_at(self.pos + n)
    }

    fn span(&self) -> Span {
        self.toks[self.pos].span
    }

    /// The statement (or the part of it being parsed) is over: end of line, end of file or `;`.
    fn at_eol(&self) -> bool {
        matches!(self.tok(), Tok::Newline | Tok::Eof | Tok::Semi)
    }

    /// The line is over (a `;` does not count).
    fn at_line_end(&self) -> bool {
        matches!(self.tok(), Tok::Newline | Tok::Eof)
    }

    fn at_eof(&self) -> bool {
        matches!(self.tok(), Tok::Eof)
    }

    fn word(&self) -> Option<&str> {
        match self.tok() {
            Tok::Word(w) => Some(w.as_str()),
            _ => None,
        }
    }

    fn at_word(&self, w: &str) -> bool {
        matches!(self.tok(), Tok::Word(x) if x == w)
    }

    fn word_at(&self, i: usize) -> Option<&str> {
        match self.tok_at(i) {
            Tok::Word(w) => Some(w.as_str()),
            _ => None,
        }
    }

    fn peek_word(&self, n: usize, w: &str) -> bool {
        self.word_at(self.pos + n) == Some(w)
    }

    fn advance(&mut self) {
        let t = &self.toks[self.pos];
        if !matches!(t.tok, Tok::Newline | Tok::Eof) {
            self.prev_span = t.span;
            self.prev_end = t.end;
        }
        self.after_block_end = false;
        if self.pos + 1 < self.toks.len() {
            self.pos += 1;
        }
    }

    fn skip_newlines(&mut self) {
        while matches!(self.tok(), Tok::Newline) {
            self.advance();
        }
    }

    /// Skip to the end of the current line (does not consume the newline).
    fn sync_line(&mut self) {
        while !self.at_line_end() {
            self.advance();
        }
    }

    fn eat_word(&mut self, w: &str) -> bool {
        if self.at_word(w) {
            self.advance();
            true
        } else {
            false
        }
    }

    fn desc_at(&self, i: usize) -> String {
        let t = &self.toks[i.min(self.toks.len() - 1)];
        match &t.tok {
            Tok::Newline => "the end of the line".to_string(),
            Tok::Eof => "the end of the file".to_string(),
            _ => {
                let s = self.src.get(t.start..t.end).unwrap_or("");
                let mut s = s.to_string();
                if s.chars().count() > 24 {
                    s = s.chars().take(21).collect::<String>() + "...";
                }
                format!("`{}`", s)
            }
        }
    }

    fn desc_here(&self) -> String {
        self.desc_at(self.pos)
    }

    // ---- diagnostics ---------------------------------------------------------------------------------

    fn report(&mut self, code: &str, message: String, hint: Option<String>, span: Span) {
        if let Some(last) = self.diags.last() {
            if last.line == span.line && last.col == span.col && last.code == code {
                return;
            }
        }
        self.diags.push(Diagnostic {
            line: span.line,
            col: span.col,
            end_line: span.end_line,
            end_col: span.end_col,
            severity: Severity::Error,
            code: code.to_string(),
            message,
            hint,
        });
    }

    fn fail<T>(&mut self, code: &str, message: String, hint: Option<&str>, span: Span) -> PResult<T> {
        self.report(code, message, hint.map(|h| h.to_string()), span);
        Err(Abort)
    }

    /// "unexpected X" at the current token.
    fn unexpected<T>(&mut self, hint: Option<&str>) -> PResult<T> {
        let span = self.span();
        let msg = match self.tok() {
            Tok::Newline => "unexpected end of line".to_string(),
            Tok::Eof => "unexpected end of file".to_string(),
            _ => format!("unexpected {}", self.desc_here()),
        };
        let default_hint = match self.tok() {
            Tok::RParen => Some("there is no `(` for this `)` to close"),
            Tok::RBracket => Some("there is no `[` for this `]` to close"),
            _ => None,
        };
        self.fail("E_PARSE_UNEXPECTED", msg, hint.or(default_hint), span)
    }

    /// "expected WHAT, found X" at the current token.
    fn expected<T>(&mut self, what: &str, hint: Option<&str>) -> PResult<T> {
        let span = self.span();
        let found = match self.tok() {
            Tok::Newline => "the line ended".to_string(),
            Tok::Eof => "the file ended".to_string(),
            _ => format!("found {}", self.desc_here()),
        };
        let msg = format!("expected {}, but {}", what, found);
        self.fail("E_PARSE_EXPECTED", msg, hint, span)
    }

    fn enter(&mut self) -> PResult<()> {
        if self.depth >= MAX_DEPTH {
            let span = self.span();
            return self.fail(
                "E_PARSE_DEPTH",
                "this is nested too deeply to read".to_string(),
                Some("split it into several statements or use a helper `define`"),
                span,
            );
        }
        self.depth += 1;
        Ok(())
    }

    fn leave(&mut self) {
        self.depth = self.depth.saturating_sub(1);
    }

    fn chain(&mut self, n: &mut u32) -> PResult<()> {
        *n += 1;
        if *n > MAX_CHAIN {
            let span = self.span();
            return self.fail(
                "E_PARSE_DEPTH",
                "this expression has too many parts in a row".to_string(),
                Some("split it into several statements"),
                span,
            );
        }
        Ok(())
    }

    fn with_flags<T>(&mut self, no_as: bool, no_fmt_as: bool, f: impl FnOnce(&mut Self) -> PResult<T>) -> PResult<T> {
        let saved = (self.no_as, self.no_fmt_as, self.in_where);
        self.no_as = no_as;
        self.no_fmt_as = no_fmt_as;
        self.in_where = false;
        let r = f(self);
        self.no_as = saved.0;
        self.no_fmt_as = saved.1;
        self.in_where = saved.2;
        r
    }

    /// Report (without aborting) when `name` is a reserved word used as a declared name.
    fn check_name(&mut self, name: &str, span: Span) {
        if lexer::is_reserved(name) {
            self.report(
                "E_PARSE_RESERVED",
                format!("`{}` is a reserved word and cannot be used as a name", name),
                Some(format!("pick another name, for example `my_{}`", name)),
                span,
            );
        }
    }

    fn expect_name(&mut self, what: &str) -> PResult<(String, Span)> {
        if let Tok::Word(w) = self.tok() {
            let w = w.clone();
            let sp = self.span();
            self.advance();
            return Ok((w, sp));
        }
        self.expected(what, None)
    }

    /// A simple statement (anything that is not a block) must end with `;`.
    fn end_stmt(&mut self) -> PResult<()> {
        if matches!(self.tok(), Tok::Semi) {
            self.advance();
            return Ok(());
        }
        if self.after_block_end {
            return Ok(()); // `x = branch at ... end` already ended with its block
        }
        if self.at_line_end() {
            if self.legacy {
                self.missing_semis.push(self.prev_end);
                return Ok(());
            }
            let p = self.prev_span;
            let at = Span::new(p.end_line, p.end_col, p.end_line, p.end_col + 1);
            self.report(
                "E_PARSE_SEMI",
                "missing `;` at the end of this statement".to_string(),
                Some("every statement that is not a block (`over`, `when`, `end` ...) ends with `;`".to_string()),
                at,
            );
            return Ok(());
        }
        if matches!(self.tok(), Tok::Assign) {
            return self.unexpected(Some(
                "to compare two values write `==` or `is`; a single `=` assigns to a name",
            ));
        }
        self.unexpected(Some("a statement ends with `;`"))
    }

    /// A line that opens or closes a block must end here (blocks take no `;`).
    fn expect_eol(&mut self) -> PResult<()> {
        if self.at_line_end() {
            return Ok(());
        }
        if matches!(self.tok(), Tok::Semi) {
            let span = self.span();
            self.report(
                "E_PARSE_SEMI_BLOCK",
                "a line that opens or closes a block does not end with `;`".to_string(),
                Some("only statements that are not blocks take `;`".to_string()),
                span,
            );
            self.advance();
            return Ok(());
        }
        if matches!(self.tok(), Tok::Assign) {
            return self.unexpected(Some(
                "to compare two values write `==` or `is`; a single `=` assigns to a name",
            ));
        }
        self.unexpected(Some("put the next statement after a `;`, or on its own line"))
    }

    /// After a block header: record trailing junk and skip it, never abort.
    fn finish_header<T>(&mut self, r: PResult<T>, fallback: T) -> T {
        match r {
            Ok(v) => {
                if !self.at_line_end() {
                    let _ = self.expect_eol();
                    self.sync_line();
                }
                v
            }
            Err(_) => {
                self.sync_line();
                fallback
            }
        }
    }

    fn stmt(&self, start: Span, kind: StmtKind) -> Stmt {
        Stmt { span: start.to(self.prev_span), kind }
    }

    // ---- program and blocks ----------------------------------------------------------------------------

    fn parse_program(&mut self) -> Program {
        let mut stmts = Vec::new();
        loop {
            let before = self.pos;
            self.skip_newlines();
            if self.at_eof() {
                break;
            }
            match self.parse_statement() {
                Ok(s) => stmts.push(s),
                Err(_) => self.sync_line(),
            }
            if self.pos == before {
                self.advance();
            }
        }
        Program { stmts }
    }

    /// Statements until `end`, end of file or (when allowed) `otherwise`. Does not consume the terminator.
    fn parse_block(&mut self, allow_otherwise: bool) -> Vec<Stmt> {
        let mut v = Vec::new();
        loop {
            let before = self.pos;
            self.skip_newlines();
            match self.tok() {
                Tok::Eof => break,
                Tok::Word(w) if w == "end" => break,
                Tok::Word(w) if allow_otherwise && w == "otherwise" => break,
                _ => {}
            }
            match self.parse_statement() {
                Ok(s) => v.push(s),
                Err(_) => self.sync_line(),
            }
            if self.pos == before {
                self.advance();
            }
        }
        v
    }

    fn expect_end(&mut self, op: &Opener) {
        if self.at_word("end") {
            self.advance();
            let was_branch = op.name == "branch";
            self.after_block_end = was_branch;
            if !was_branch && matches!(self.tok(), Tok::Semi) {
                let _ = self.expect_eol();
            } else if !(self.at_line_end() || (was_branch && matches!(self.tok(), Tok::Semi))) {
                let span = self.span();
                let d = self.desc_here();
                self.report(
                    "E_PARSE_UNEXPECTED",
                    format!("unexpected {} after `end`", d),
                    Some("`end` has to be alone on its line".to_string()),
                    span,
                );
                self.sync_line();
            }
        } else {
            self.report(
                "E_PARSE_MISSING_END",
                format!(
                    "expected `end` to close the `{}` block that starts on line {} (reached end of file)",
                    op.name, op.span.line
                ),
                Some("every over, when, walk, repeat, while, for each, define, branch and chart block needs its own `end`".to_string()),
                op.span,
            );
        }
    }

    // ---- statements ------------------------------------------------------------------------------------

    fn parse_statement(&mut self) -> PResult<Stmt> {
        self.enter()?;
        let saved = (self.no_as, self.no_fmt_as, self.in_where);
        self.no_as = false;
        self.no_fmt_as = false;
        self.in_where = false;
        let r = self.parse_statement_inner();
        self.no_as = saved.0;
        self.no_fmt_as = saved.1;
        self.in_where = saved.2;
        self.leave();
        r
    }

    fn parse_simple_statement(&mut self) -> PResult<Stmt> {
        if let Some(w) = self.word() {
            if BLOCK_OPENERS.contains(&w) {
                let w = w.to_string();
                let span = self.span();
                return self.fail(
                    "E_PARSE_THEN",
                    format!("a one-line `when ... then` can only hold one simple statement, not `{}`", w),
                    Some("put the statement on its own lines inside a `when ... end` block"),
                    span,
                );
            }
        }
        self.parse_statement()
    }

    fn parse_statement_inner(&mut self) -> PResult<Stmt> {
        let start = self.span();
        if matches!(self.tok(), Tok::Semi) {
            return self.fail(
                "E_PARSE_SEMI",
                "this `;` ends nothing".to_string(),
                Some("remove it, or check that the statement before it is complete"),
                start,
            );
        }
        if matches!(self.tok(), Tok::Pinned(_)) {
            return self.parse_assign(start);
        }
        let w = match self.tok() {
            Tok::Word(w) => w.clone(),
            _ => return self.parse_expr_stmt(start),
        };
        if self.assign_ahead() {
            return self.parse_assign(start);
        }
        match w.as_str() {
            "load" => self.parse_load(start),
            "use" => self.parse_use(start),
            "over" => self.parse_over(start),
            "walk" => self.parse_walk(start),
            "when" => self.parse_when(start),
            "repeat" => self.parse_repeat(start),
            "while" => self.parse_while(start),
            "for" => self.parse_for(start),
            "jmp" => self.parse_jmp(start),
            "skip" => {
                self.advance();
                self.end_stmt()?;
                Ok(self.stmt(start, StmtKind::Skip))
            }
            "stop" => {
                self.advance();
                self.end_stmt()?;
                Ok(self.stmt(start, StmtKind::Stop))
            }
            "give" => self.parse_give(start),
            "record" => self.parse_record(start),
            "define" => self.parse_define(start),
            "say" => self.parse_output(start, "say"),
            "show" => self.parse_output(start, "show"),
            "debug" => self.parse_output(start, "debug"),
            "save" => self.parse_save(start),
            "plot" => {
                let p = self.parse_plot()?;
                self.end_stmt()?;
                Ok(self.stmt(start, StmtKind::Plot(p)))
            }
            "chart" => self.parse_chart(start),
            "end" => self.fail(
                "E_PARSE_STRAY_END",
                "`end` has no block to close".to_string(),
                Some("remove it, or check that the `over`, `when`, `walk`, `repeat`, `while`, `for each`, `define`, `branch` or `chart` above it is still open"),
                start,
            ),
            "otherwise" => self.fail(
                "E_PARSE_STRAY_OTHERWISE",
                "`otherwise` has no `when` (or `branch`) to go with".to_string(),
                Some("`otherwise` follows the body of a `when` block, before its `end`; a one-line `when ... then` cannot have one, and a `when` can only have one final `otherwise`"),
                start,
            ),
            _ => self.parse_expr_stmt(start),
        }
    }

    fn parse_expr_stmt(&mut self, start: Span) -> PResult<Stmt> {
        // `ovr nq from 50`: a word that is nearly a keyword, followed by something header-like
        if let Tok::Word(w) = self.tok() {
            if !lexer::is_reserved(w) {
                let header_like = match self.peek_n(1) {
                    Tok::Word(n) => !OPERATOR_WORDS.contains(&n.as_str()),
                    Tok::Int(_) | Tok::Float(_) | Tok::Str(_) | Tok::Clock(_) | Tok::Date(_) => true,
                    _ => false,
                };
                if header_like {
                    if let Some(kw) = typo_of(w) {
                        let name = w.clone();
                        self.report(
                            "E_PARSE_TYPO",
                            format!("unknown word `{}`", name),
                            Some(format!("did you mean `{}`?", kw)),
                            start,
                        );
                        self.toks[self.pos].tok = Tok::Word(kw.to_string());
                        return self.parse_statement_inner();
                    }
                }
            }
        }
        let e = self.parse_expr()?;
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::ExprStmt(e)))
    }

    // -- assignment --

    fn scan_type(&self, mut p: usize) -> Option<(TypeRef, usize)> {
        let mut lists = 0usize;
        while self.word_at(p) == Some("list") && self.word_at(p + 1) == Some("of") {
            lists += 1;
            p += 2;
            if lists > MAX_LIST_OF {
                return None;
            }
        }
        let base = match self.tok_at(p) {
            Tok::Pinned(t) => t.clone(),
            Tok::Word(w) => simple_type(w)?,
            _ => return None,
        };
        let mut ty = base;
        for _ in 0..lists {
            ty = TypeRef::List(Box::new(ty));
        }
        Some((ty, p + 1))
    }

    /// Targets `a`, `outer.a`, `a, b` starting at `p`; returns the index of the assignment operator.
    fn scan_targets(&self, mut p: usize) -> Option<usize> {
        loop {
            match self.tok_at(p) {
                Tok::Word(w) => {
                    if w == "outer" && matches!(self.tok_at(p + 1), Tok::Dot) && matches!(self.tok_at(p + 2), Tok::Word(_)) {
                        p += 3;
                    } else {
                        p += 1;
                    }
                }
                _ => return None,
            }
            match self.tok_at(p) {
                Tok::Comma => p += 1,
                t if is_assign_op(t) => return Some(p),
                _ => return None,
            }
        }
    }

    fn assign_ahead(&self) -> bool {
        if let Some((_, np)) = self.scan_type(self.pos) {
            if self.scan_targets(np).is_some() {
                return true;
            }
        }
        self.scan_targets(self.pos).is_some()
    }

    fn parse_assign(&mut self, start: Span) -> PResult<Stmt> {
        let mut decl = None;
        if let Some((ty, np)) = self.scan_type(self.pos) {
            if self.scan_targets(np).is_some() {
                decl = Some(ty);
                self.pos = np;
                self.prev_span = self.toks[np - 1].span;
            }
        }
        if decl.is_none() && matches!(self.tok(), Tok::Pinned(_)) {
            return self.expected("a variable name after the pinned type", Some("write it like `!float tick = 0.25`"));
        }
        let mut targets = Vec::new();
        loop {
            let (name, nspan) = self.expect_name("a variable name")?;
            if name == "outer" && matches!(self.tok(), Tok::Dot) && matches!(self.peek_n(1), Tok::Word(_)) {
                self.advance();
                let (n, _) = self.expect_name("a variable name")?;
                targets.push(Target::Outer(n));
            } else {
                self.check_name(&name, nspan);
                targets.push(Target::Var(name));
            }
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        let op_span = self.span();
        let op = assign_op_of(self.tok());
        if !is_assign_op(self.tok()) {
            return self.expected("`=`", None);
        }
        self.advance();
        if targets.len() > 1 && op != AssignOp::Set {
            return self.fail(
                "E_PARSE_ASSIGN",
                "several names on the left can only be used with plain `=`".to_string(),
                Some("write `a, b = ...`; compound operators like `+=` work on one name"),
                op_span,
            );
        }
        if decl.is_some() && op != AssignOp::Set {
            return self.fail(
                "E_PARSE_ASSIGN",
                "a type can only be given when a variable is first created with `=`".to_string(),
                Some("declare it first (`float x = 0`), then use `+=` on later lines"),
                op_span,
            );
        }
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "this assignment has nothing on its right".to_string(),
                Some("give it a value, as in `x = 5`"),
                op_span,
            );
        }
        let value = self.parse_expr()?;
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::Assign { targets, decl, op, value }))
    }

    // -- load / use --

    fn parse_load(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`load` needs a file name".to_string(),
                Some("write it like `load \"data.csv\" as nq`"),
                start,
            );
        }
        let path = self.with_flags(true, false, |p| p.parse_expr())?;
        let mut alias: Option<String> = None;
        let mut tz: Option<String> = None;
        let mut using: Option<Expr> = None;
        let mut roll: Option<String> = None;
        let mut book: Option<String> = None;
        loop {
            let sp = self.span();
            match self.word() {
                Some("book") => {
                    self.advance();
                    if self.at_eol() {
                        return self.fail(
                            "E_PARSE_EXPECTED",
                            "`book` needs the name of a rule set in quotes".to_string(),
                            Some("write it like `book \"mbo\"`, with a [mbo] section in mbo.toml"),
                            sp,
                        );
                    }
                    let e = self.with_flags(true, false, |p| p.parse_postfix())?;
                    match plain_text(&e) {
                        Some(s) => book = Some(s),
                        None => {
                            return self.fail(
                                "E_PARSE_EXPECTED",
                                "`book` needs a plain rule set name in quotes".to_string(),
                                Some("write it like `book \"mbo\"`"),
                                e.span,
                            )
                        }
                    }
                }
                Some("roll") => {
                    self.advance();
                    if self.at_eol() {
                        return self.fail(
                            "E_PARSE_EXPECTED",
                            "`roll` needs the name of a rollover rule set in quotes".to_string(),
                            Some("write it like `roll \"nq\"`, with a [nq] section in rollover.toml"),
                            sp,
                        );
                    }
                    let e = self.with_flags(true, false, |p| p.parse_postfix())?;
                    match plain_text(&e) {
                        Some(s) => roll = Some(s),
                        None => {
                            return self.fail(
                                "E_PARSE_EXPECTED",
                                "`roll` needs a plain rule set name in quotes".to_string(),
                                Some("write it like `roll \"nq\"`"),
                                e.span,
                            )
                        }
                    }
                }
                Some("as") => {
                    self.advance();
                    let (n, nspan) = self.expect_name("a name after `as`")?;
                    self.check_name(&n, nspan);
                    if alias.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`as` is given twice".to_string(), None, sp);
                    }
                    alias = Some(n);
                }
                Some("tz") => {
                    self.advance();
                    if self.at_eol() {
                        return self.fail(
                            "E_PARSE_EXPECTED",
                            "`tz` needs a time zone name in quotes".to_string(),
                            Some("write it like `tz \"America/New_York\"`"),
                            sp,
                        );
                    }
                    let e = self.with_flags(true, false, |p| p.parse_postfix())?;
                    match plain_text(&e) {
                        Some(s) => tz = Some(s),
                        None => {
                            return self.fail(
                                "E_PARSE_EXPECTED",
                                "`tz` needs a plain time zone name in quotes".to_string(),
                                Some("write it like `tz \"America/New_York\"`"),
                                e.span,
                            )
                        }
                    }
                }
                Some("using") => {
                    self.advance();
                    if self.at_eol() {
                        return self.fail(
                            "E_PARSE_EXPECTED",
                            "`using` needs the path of a mapping file".to_string(),
                            Some("write it like `using \"nq.scrubmap\"`"),
                            sp,
                        );
                    }
                    using = Some(self.with_flags(true, false, |p| p.parse_postfix())?);
                }
                _ => break,
            }
        }
        self.end_stmt()?;
        let alias = match alias {
            Some(a) => a,
            None => match plain_text(&path) {
                Some(p) => alias_from_path(&p),
                None => {
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        "`load` with a computed file name needs `as` and a name".to_string(),
                        Some("write it like `load \"data/\" + name as nq`"),
                        path.span,
                    )
                }
            },
        };
        Ok(self.stmt(start, StmtKind::Load { path, alias, tz, using, roll, book }))
    }

    fn parse_use(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        if !self.at_word("python") {
            return self.expected("`python` after `use`", Some("write it like `use python \"helpers.py\" as helpers`"));
        }
        self.advance();
        let is_module = self.eat_word("module");
        let tspan = self.span();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`use python` needs a file name or module in quotes".to_string(),
                Some("write it like `use python \"helpers.py\" as helpers`"),
                tspan,
            );
        }
        let target_expr = self.with_flags(true, false, |p| p.parse_postfix())?;
        let target = match plain_text(&target_expr) {
            Some(t) => t,
            None => {
                return self.fail(
                    "E_PARSE_EXPECTED",
                    "`use python` needs a plain file name or module name in quotes".to_string(),
                    Some("write it like `use python \"helpers.py\" as helpers`"),
                    target_expr.span,
                )
            }
        };
        let alias = if self.eat_word("as") {
            let (n, nspan) = self.expect_name("a name after `as`")?;
            self.check_name(&n, nspan);
            n
        } else if is_module {
            alias_from_path(target.rsplit('.').next().unwrap_or(&target))
        } else {
            alias_from_path(&target)
        };
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::UsePython { target, is_module, alias }))
    }

    // -- blocks --

    fn parse_over(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "over", span: start };
        self.advance();
        let header = self.parse_over_header(start);
        let fallback = (err_expr(start), None, None, None);
        let (table, from, to, step) = self.finish_header(header, fallback);
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::Over { table, from, to, step, body }))
    }

    #[allow(clippy::type_complexity)]
    fn parse_over_header(&mut self, start: Span) -> PResult<(Expr, Option<Expr>, Option<Expr>, Option<Expr>)> {
        if self.at_eol() || matches!(self.word(), Some("from") | Some("to") | Some("step")) {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`over` needs a table to loop over".to_string(),
                Some("write it like `over nq` or `over nq from 50`"),
                start,
            );
        }
        let table = self.parse_expr()?;
        let (mut from, mut to, mut step) = (None, None, None);
        loop {
            let sp = self.span();
            match self.word() {
                Some("from") => {
                    self.advance();
                    if from.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`from` is given twice".to_string(), None, sp);
                    }
                    from = Some(self.parse_clause_value("from", "a starting row, as in `over nq from 50`")?);
                }
                Some("to") => {
                    self.advance();
                    if to.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`to` is given twice".to_string(), None, sp);
                    }
                    to = Some(self.parse_clause_value("to", "an end row, as in `over nq to 1000`")?);
                }
                Some("step") => {
                    self.advance();
                    if step.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`step` is given twice".to_string(), None, sp);
                    }
                    step = Some(self.parse_clause_value("step", "a step size, as in `over nq step 5`")?);
                }
                _ => break,
            }
        }
        Ok((table, from, to, step))
    }

    fn parse_clause_value(&mut self, kw: &str, what: &str) -> PResult<Expr> {
        if self.at_eol() {
            let sp = self.prev_span;
            return self.fail("E_PARSE_EXPECTED", format!("`{}` needs {}", kw, what), None, sp);
        }
        self.parse_expr()
    }

    fn parse_walk(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "walk", span: start };
        self.advance();
        let header = self.parse_walk_header();
        let (limit, step) = self.finish_header(header, (None, None));
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::Walk { limit, step, body }))
    }

    fn parse_walk_header(&mut self) -> PResult<(Option<Expr>, Option<Expr>)> {
        let (mut limit, mut step) = (None, None);
        loop {
            let sp = self.span();
            match self.word() {
                Some("limit") => {
                    self.advance();
                    if limit.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`limit` is given twice".to_string(), None, sp);
                    }
                    limit = Some(self.parse_clause_value("limit", "a number of rows, as in `walk limit 300`")?);
                }
                Some("step") => {
                    self.advance();
                    if step.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`step` is given twice".to_string(), None, sp);
                    }
                    step = Some(self.parse_clause_value("step", "a step size, as in `walk step 2`")?);
                }
                _ => break,
            }
        }
        Ok((limit, step))
    }

    fn parse_condition(&mut self, kw: &str, start: Span) -> PResult<Expr> {
        if self.at_eol() || self.at_word("then") {
            return self.fail(
                "E_PARSE_NEEDS_COND",
                format!("`{}` needs a condition", kw),
                Some(match kw {
                    "while" => "write the condition after `while`, for example `while x < 10`",
                    _ => "write the condition after it, for example `when close > open`",
                }),
                start,
            );
        }
        self.parse_expr()
    }

    fn parse_when(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "when", span: start };
        self.advance();
        let mut arms: Vec<(Expr, Vec<Stmt>)> = Vec::new();
        let mut otherwise = None;
        let cond = self.parse_condition("when", start);
        let cond = match cond {
            Ok(c) => c,
            Err(_) => {
                self.sync_line();
                err_expr(start)
            }
        };
        if self.at_word("then") {
            // one-line form
            let then_span = self.span();
            self.advance();
            if self.at_eol() {
                return self.fail(
                    "E_PARSE_THEN",
                    "`then` needs a statement after it on the same line".to_string(),
                    Some("write `when cond then say \"hi\"`, or drop `then` and use a block with `end`"),
                    then_span,
                );
            }
            let s = self.parse_simple_statement()?;
            return Ok(self.stmt(start, StmtKind::When { arms: vec![(cond, vec![s])], otherwise: None }));
        }
        if !self.at_line_end() {
            let _ = self.expect_eol();
            self.sync_line();
        }
        let mut cur_cond = cond;
        loop {
            let body = self.parse_block(true);
            arms.push((cur_cond, body));
            if self.at_word("otherwise") {
                let osp = self.span();
                self.advance();
                if self.at_word("when") {
                    self.advance();
                    let c = match self.parse_condition("otherwise when", osp) {
                        Ok(c) => c,
                        Err(_) => {
                            self.sync_line();
                            err_expr(osp)
                        }
                    };
                    if self.at_word("then") {
                        let tsp = self.span();
                        self.report(
                            "E_PARSE_THEN",
                            "`otherwise when ... then` on one line is not supported".to_string(),
                            Some("put the statement on the next line and close the chain with `end`".to_string()),
                            tsp,
                        );
                        self.sync_line();
                    } else if !self.at_line_end() {
                        let _ = self.expect_eol();
                        self.sync_line();
                    }
                    cur_cond = c;
                    continue;
                }
                if !self.at_line_end() {
                    let sp = self.span();
                    self.report(
                        "E_PARSE_UNEXPECTED",
                        format!("unexpected {} after `otherwise`", self.desc_here()),
                        Some("`otherwise` stands alone on its line; use `otherwise when cond` for another condition".to_string()),
                        sp,
                    );
                    self.sync_line();
                }
                otherwise = Some(self.parse_block(false));
            }
            break;
        }
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::When { arms, otherwise }))
    }

    fn parse_repeat(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "repeat", span: start };
        self.advance();
        let h = self.parse_repeat_header(start);
        let count = self.finish_header(h, err_expr(start));
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::Repeat { count, body }))
    }

    fn parse_repeat_header(&mut self, start: Span) -> PResult<Expr> {
        if self.at_eol() || self.at_word("times") {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`repeat` needs a count".to_string(),
                Some("write it like `repeat 3 times`"),
                start,
            );
        }
        let count = self.parse_expr()?;
        if !self.at_word("times") {
            return self.expected("`times` after the count", Some("write it like `repeat 3 times`"));
        }
        self.advance();
        Ok(count)
    }

    fn parse_while(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "while", span: start };
        self.advance();
        let h = self.parse_condition("while", start);
        let cond = self.finish_header(h, err_expr(start));
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::While { cond, body }))
    }

    fn parse_for(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "for each", span: start };
        self.advance();
        let h = self.parse_for_header();
        let (var, iter) = self.finish_header(h, ("<error>".to_string(), err_expr(start)));
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::ForEach { var, iter, body }))
    }

    fn parse_for_header(&mut self) -> PResult<(String, Expr)> {
        if !self.at_word("each") {
            return self.expected("`each` after `for`", Some("write it like `for each x in xs`"));
        }
        self.advance();
        let (name, nspan) = self.expect_name("a name for the loop variable")?;
        self.check_name(&name, nspan);
        if !self.at_word("in") {
            return self.expected("`in` after the loop variable", Some("write it like `for each x in xs`"));
        }
        self.advance();
        if self.at_eol() {
            let sp = self.prev_span;
            return self.fail(
                "E_PARSE_EXPECTED",
                "`for each` needs a list, column or table to go through".to_string(),
                Some("write it like `for each x in xs`"),
                sp,
            );
        }
        let iter = self.parse_expr()?;
        Ok((name, iter))
    }

    fn parse_define(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "define", span: start };
        self.advance();
        let h = self.parse_define_header();
        let (name, params, ret) = self.finish_header(h, ("<error>".to_string(), Vec::new(), None));
        let body = self.parse_block(false);
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::Define { name, params, ret, body }))
    }

    fn parse_define_header(&mut self) -> PResult<(String, Vec<Param>, Option<TypeRef>)> {
        let (name, nspan) = self.expect_name("a function name after `define`")?;
        self.check_name(&name, nspan);
        if !matches!(self.tok(), Tok::LParen) {
            return self.expected(
                "`(` and the parameters after the function name",
                Some("write it like `define rr(entry, target) gives float`"),
            );
        }
        let open = self.span();
        self.advance();
        let mut params = Vec::new();
        loop {
            if matches!(self.tok(), Tok::RParen) {
                self.advance();
                break;
            }
            let psp = self.span();
            let mut ty = None;
            if let Some((t, np)) = self.scan_type(self.pos) {
                if matches!(self.tok_at(np), Tok::Word(_)) {
                    ty = Some(t);
                    self.pos = np;
                    self.prev_span = self.toks[np - 1].span;
                }
            }
            let (pname, pnspan) = self.expect_name("a parameter name")?;
            self.check_name(&pname, pnspan);
            params.push(Param { name: pname, ty, span: psp.to(pnspan) });
            match self.tok() {
                Tok::Comma => self.advance(),
                Tok::RParen => {}
                _ => {
                    return self.expected(
                        &format!("`,` or `)` in the parameter list that opens on line {}", open.line),
                        None,
                    )
                }
            }
        }
        let ret = if self.at_word("gives") {
            self.advance();
            Some(self.parse_type()?)
        } else {
            None
        };
        Ok((name, params, ret))
    }

    fn parse_type(&mut self) -> PResult<TypeRef> {
        let mut lists = 0usize;
        while self.at_word("list") && self.peek_word(1, "of") {
            self.advance();
            self.advance();
            lists += 1;
            if lists > MAX_LIST_OF {
                let sp = self.span();
                return self.fail("E_PARSE_DEPTH", "this type is nested too deeply".to_string(), None, sp);
            }
        }
        let base = match self.tok() {
            Tok::Pinned(t) => t.clone(),
            Tok::Word(w) => match simple_type(w) {
                Some(t) => t,
                None => {
                    return self.expected(
                        "a type (int, float, bool, text, time, clock, table, any, matrix or `list of ...`)",
                        None,
                    )
                }
            },
            _ => {
                return self.expected(
                    "a type (int, float, bool, text, time, clock, table, any, matrix or `list of ...`)",
                    None,
                )
            }
        };
        self.advance();
        let mut ty = base;
        for _ in 0..lists {
            ty = TypeRef::List(Box::new(ty));
        }
        Ok(ty)
    }

    // -- simple statements --

    fn parse_jmp(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_JMP",
                "`jmp` needs a target".to_string(),
                Some("use `jmp 500`, `jmp +20`, `jmp -5`, `jmp to next <condition>` or `jmp to prev <condition>`"),
                start,
            );
        }
        let form = if self.at_word("to") {
            let to_span = self.span();
            self.advance();
            let next = match self.word() {
                Some("next") => true,
                Some("prev") => false,
                _ => {
                    return self.expected(
                        "`next` or `prev` after `jmp to`",
                        Some("write it like `jmp to next clock >= 13:00`"),
                    )
                }
            };
            self.advance();
            if self.at_eol() {
                return self.fail(
                    "E_PARSE_NEEDS_COND",
                    format!("`jmp to {}` needs a condition", if next { "next" } else { "prev" }),
                    Some("write it like `jmp to next clock >= 13:00`"),
                    to_span,
                );
            }
            let c = self.parse_expr()?;
            if next {
                JmpForm::ToNext(c)
            } else {
                JmpForm::ToPrev(c)
            }
        } else if matches!(self.tok(), Tok::Plus) {
            self.advance();
            JmpForm::Plus(self.parse_clause_value("jmp +", "a number of rows, as in `jmp +20`")?)
        } else if matches!(self.tok(), Tok::Minus) {
            self.advance();
            JmpForm::Minus(self.parse_clause_value("jmp -", "a number of rows, as in `jmp -5`")?)
        } else {
            JmpForm::Abs(self.parse_expr()?)
        };
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::Jmp(form)))
    }

    fn parse_give(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        let mut vals = Vec::new();
        if !self.at_eol() {
            loop {
                vals.push(self.parse_expr()?);
                if matches!(self.tok(), Tok::Comma) {
                    self.advance();
                } else {
                    break;
                }
            }
        }
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::Give(vals)))
    }

    fn parse_record(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`record` needs a table name and fields".to_string(),
                Some("write it like `record trades: time, entry`"),
                start,
            );
        }
        let (name, nspan) = self.expect_name("a table name after `record`")?;
        if name == "row" && self.at_eol() {
            self.end_stmt()?;
            return Ok(self.stmt(start, StmtKind::RecordRow { table: "records".to_string() }));
        }
        self.check_name(&name, nspan);
        if !matches!(self.tok(), Tok::Colon) {
            return self.expected(
                "`:` after the table name",
                Some("write it like `record trades: time, entry, pnl = exit - entry`"),
            );
        }
        self.advance();
        if self.at_word("row") && matches!(self.peek_n(1), Tok::Newline | Tok::Eof | Tok::Semi) {
            self.advance();
            self.end_stmt()?;
            return Ok(self.stmt(start, StmtKind::RecordRow { table: name }));
        }
        if self.at_eol() {
            let sp = self.prev_span;
            return self.fail(
                "E_PARSE_EXPECTED",
                "`record` needs at least one field after the `:`".to_string(),
                Some("write it like `record trades: time, entry`"),
                sp,
            );
        }
        let mut fields = Vec::new();
        loop {
            let (fname, fspan) = self.expect_name("a field name")?;
            if matches!(self.tok(), Tok::Assign) {
                self.advance();
                if self.at_eol() {
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        format!("the field `{}` has nothing on the right of `=`", fname),
                        None,
                        fspan,
                    );
                }
                let v = self.parse_expr()?;
                let sp = fspan.to(v.span);
                fields.push(RecordField { name: fname, value: Some(v), span: sp });
            } else {
                fields.push(RecordField { name: fname, value: None, span: fspan });
            }
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::Record { table: name, fields }))
    }

    fn parse_output(&mut self, start: Span, kw: &str) -> PResult<Stmt> {
        self.advance();
        if self.at_eol() {
            let hint = match kw {
                "say" => "write it like `say \"total: {x}\"`",
                "show" => "write it like `show trades`",
                _ => "write it like `debug \"idx={idx}\"`",
            };
            return self.fail("E_PARSE_EXPECTED", format!("`{}` needs something to print", kw), Some(hint), start);
        }
        let e = self.parse_expr()?;
        self.end_stmt()?;
        let kind = match kw {
            "say" => StmtKind::Say(e),
            "show" => StmtKind::Show(e),
            _ => StmtKind::Debug(e),
        };
        Ok(self.stmt(start, kind))
    }

    fn parse_save(&mut self, start: Span) -> PResult<Stmt> {
        self.advance();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`save` needs a table and a file name".to_string(),
                Some("write it like `save trades \"trades.parquet\"`"),
                start,
            );
        }
        let table = self.parse_postfix()?;
        if self.at_eol() {
            let sp = self.prev_span;
            return self.fail(
                "E_PARSE_EXPECTED",
                "`save` needs a file name after the table".to_string(),
                Some("write it like `save trades \"trades.parquet\"` (.csv or .parquet)"),
                sp,
            );
        }
        let path = self.parse_expr()?;
        self.end_stmt()?;
        Ok(self.stmt(start, StmtKind::Save { table, path }))
    }

    // -- plot / chart --

    fn parse_plot(&mut self) -> PResult<PlotStmt> {
        let start = self.span();
        self.advance();
        let hint = "write it like `plot candles nq from 1000 to 1400`";
        if self.at_eol() {
            return self.fail("E_PARSE_EXPECTED", "`plot` needs a chart type and a table".to_string(), Some(hint), start);
        }
        let (chart_type, _) = self.expect_name("a chart type after `plot`")?;
        if self.at_eol() || matches!(self.word(), Some("using") | Some("from") | Some("to") | Some("with")) {
            let sp = self.prev_span;
            return self.fail(
                "E_PARSE_EXPECTED",
                format!("`plot {}` needs a table to draw", chart_type),
                Some(hint),
                sp,
            );
        }
        let table = self.parse_postfix()?;
        let mut using: Vec<String> = Vec::new();
        let (mut from, mut to) = (None, None);
        let mut options: Vec<(String, Expr)> = Vec::new();
        let (mut seen_using, mut seen_with) = (false, false);
        loop {
            let sp = self.span();
            match self.word() {
                Some("using") => {
                    self.advance();
                    if seen_using {
                        return self.fail("E_PARSE_DUPLICATE", "`using` is given twice".to_string(), None, sp);
                    }
                    seen_using = true;
                    loop {
                        let (c, _) = self.expect_name("a column name after `using`")?;
                        using.push(c);
                        if matches!(self.tok(), Tok::Comma) {
                            self.advance();
                        } else {
                            break;
                        }
                    }
                }
                Some("from") => {
                    self.advance();
                    if from.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`from` is given twice".to_string(), None, sp);
                    }
                    from = Some(self.parse_clause_value("from", "a starting row, as in `from 1000 to 1400`")?);
                }
                Some("to") => {
                    self.advance();
                    if to.is_some() {
                        return self.fail("E_PARSE_DUPLICATE", "`to` is given twice".to_string(), None, sp);
                    }
                    to = Some(self.parse_clause_value("to", "an end row, as in `from 1000 to 1400`")?);
                }
                Some("with") => {
                    self.advance();
                    if seen_with {
                        return self.fail("E_PARSE_DUPLICATE", "`with` is given twice".to_string(), None, sp);
                    }
                    seen_with = true;
                    loop {
                        let (oname, ospan) = self.expect_name("an option name after `with`")?;
                        if !matches!(self.tok(), Tok::Colon) {
                            return self.fail(
                                "E_PARSE_EXPECTED",
                                format!("expected `:` after the option name `{}`", oname),
                                Some("write options like `with width: 2, color: \"#0f0\"`"),
                                self.span(),
                            );
                        }
                        self.advance();
                        if self.at_eol() {
                            return self.fail(
                                "E_PARSE_EXPECTED",
                                format!("the option `{}` needs a value", oname),
                                None,
                                ospan,
                            );
                        }
                        let v = self.parse_expr()?;
                        options.push((oname, v));
                        if matches!(self.tok(), Tok::Comma) {
                            self.advance();
                        } else {
                            break;
                        }
                    }
                }
                _ => break,
            }
        }
        Ok(PlotStmt { chart_type, table, using, from, to, options, span: start.to(self.prev_span) })
    }

    fn parse_chart(&mut self, start: Span) -> PResult<Stmt> {
        let op = Opener { name: "chart", span: start };
        self.advance();
        let h = if self.at_eol() {
            self.fail(
                "E_PARSE_EXPECTED",
                "`chart` needs a title in quotes".to_string(),
                Some("write it like `chart \"Breakouts\"`"),
                start,
            )
        } else {
            self.parse_expr()
        };
        let title = self.finish_header(h, err_expr(start));
        let body = self.parse_block(false);
        let mut plots = Vec::new();
        for s in body {
            match s.kind {
                StmtKind::Plot(p) => plots.push(p),
                _ => self.report(
                    "E_PARSE_CHART_BODY",
                    "only `plot` lines can go inside a `chart` block".to_string(),
                    Some("move this statement outside the `chart ... end` block".to_string()),
                    s.span,
                ),
            }
        }
        self.expect_end(&op);
        Ok(self.stmt(start, StmtKind::Chart { title, plots }))
    }

    // ---- expressions -----------------------------------------------------------------------------------

    fn parse_expr(&mut self) -> PResult<Expr> {
        self.enter()?;
        let r = self.parse_or();
        self.leave();
        r
    }

    fn parse_or(&mut self) -> PResult<Expr> {
        let mut l = self.parse_and()?;
        let mut n = 0;
        while self.at_word("or") {
            self.chain(&mut n)?;
            self.advance();
            let r = self.parse_and()?;
            l = mk_bin(BinOp::Or, l, r);
        }
        Ok(l)
    }

    fn parse_and(&mut self) -> PResult<Expr> {
        let mut l = self.parse_not()?;
        let mut n = 0;
        while self.at_word("and") {
            self.chain(&mut n)?;
            self.advance();
            let r = self.parse_not()?;
            l = mk_bin(BinOp::And, l, r);
        }
        Ok(l)
    }

    fn parse_not(&mut self) -> PResult<Expr> {
        if self.at_word("not") {
            self.enter()?;
            let s = self.span();
            self.advance();
            let r = self.parse_not();
            self.leave();
            let e = r?;
            return Ok(Expr::new(s.to(e.span), ExprKind::Unary(UnOp::Not, Box::new(e))));
        }
        self.parse_cmp()
    }

    fn parse_cmp(&mut self) -> PResult<Expr> {
        let mut l = self.parse_add()?;
        let mut n = 0;
        loop {
            let op = match self.tok() {
                Tok::Lt => Some(BinOp::Lt),
                Tok::Le => Some(BinOp::Le),
                Tok::Gt => Some(BinOp::Gt),
                Tok::Ge => Some(BinOp::Ge),
                Tok::EqEq => Some(BinOp::Eq),
                Tok::NotEq => Some(BinOp::Ne),
                _ => None,
            };
            if let Some(op) = op {
                self.chain(&mut n)?;
                self.advance();
                let r = self.parse_add()?;
                l = mk_bin(op, l, r);
                continue;
            }
            let w = match self.word() {
                Some(w) => w.to_string(),
                None => break,
            };
            match w.as_str() {
                "is" => {
                    self.chain(&mut n)?;
                    self.advance();
                    let negated = self.eat_word("not");
                    let next = self.word().map(|s| s.to_string());
                    match next.as_deref() {
                        Some("between") => {
                            self.advance();
                            let lo = self.parse_add()?;
                            if !self.at_word("and") {
                                return self.expected(
                                    "`and` between the two bounds",
                                    Some("write it like `x is between 1 and 5`"),
                                );
                            }
                            self.advance();
                            let hi = self.parse_add()?;
                            let span = l.span.to(hi.span);
                            l = Expr::new(
                                span,
                                ExprKind::Between { x: Box::new(l), lo: Box::new(lo), hi: Box::new(hi), negated },
                            );
                        }
                        Some(k @ ("before" | "after")) => {
                            let is_before = k == "before";
                            self.advance();
                            let r = self.parse_add()?;
                            let span = l.span.to(r.span);
                            let inner = if is_before {
                                ExprKind::Before { a: Box::new(l), b: Box::new(r) }
                            } else {
                                ExprKind::After { a: Box::new(l), b: Box::new(r) }
                            };
                            let e = Expr::new(span, inner);
                            l = if negated { Expr::new(span, ExprKind::Unary(UnOp::Not, Box::new(e))) } else { e };
                        }
                        Some("nan") => {
                            self.advance();
                            let span = l.span.to(self.prev_span);
                            l = Expr::new(span, ExprKind::IsNan { x: Box::new(l), negated });
                        }
                        _ => {
                            if self.at_eol() {
                                let sp = self.prev_span;
                                return self.fail(
                                    "E_PARSE_EXPECTED",
                                    "`is` needs a value to compare with".to_string(),
                                    Some("write it like `x is 5`, `x is between 1 and 5` or `x is nan`"),
                                    sp,
                                );
                            }
                            let r = self.parse_add()?;
                            l = mk_bin(if negated { BinOp::Ne } else { BinOp::Eq }, l, r);
                        }
                    }
                }
                "crosses" => {
                    self.chain(&mut n)?;
                    self.advance();
                    let above = match self.word() {
                        Some("above") => true,
                        Some("below") => false,
                        _ => {
                            return self.expected(
                                "`above` or `below` after `crosses`",
                                Some("write it like `close crosses above avg(close, 20)`"),
                            )
                        }
                    };
                    self.advance();
                    let r = self.parse_add()?;
                    let span = l.span.to(r.span);
                    l = Expr::new(span, ExprKind::Crosses { a: Box::new(l), b: Box::new(r), above });
                }
                "in" => {
                    self.chain(&mut n)?;
                    self.advance();
                    let r = self.parse_add()?;
                    let span = l.span.to(r.span);
                    l = Expr::new(span, ExprKind::In { x: Box::new(l), list: Box::new(r), negated: false });
                }
                "not" if self.peek_word(1, "in") => {
                    self.chain(&mut n)?;
                    self.advance();
                    self.advance();
                    let r = self.parse_add()?;
                    let span = l.span.to(r.span);
                    l = Expr::new(span, ExprKind::In { x: Box::new(l), list: Box::new(r), negated: true });
                }
                "between" => {
                    let sp = self.span();
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        "`between` needs `is` in front of it".to_string(),
                        Some("write it like `x is between 1 and 5`"),
                        sp,
                    );
                }
                _ => break,
            }
        }
        Ok(l)
    }

    fn parse_add(&mut self) -> PResult<Expr> {
        let mut l = self.parse_mul()?;
        let mut n = 0;
        loop {
            let op = match self.tok() {
                Tok::Plus => BinOp::Add,
                Tok::Minus => BinOp::Sub,
                _ => break,
            };
            self.chain(&mut n)?;
            self.advance();
            let r = self.parse_mul()?;
            l = mk_bin(op, l, r);
        }
        Ok(l)
    }

    fn parse_mul(&mut self) -> PResult<Expr> {
        let mut l = self.parse_unary()?;
        let mut n = 0;
        loop {
            let op = match self.tok() {
                Tok::Star => BinOp::Mul,
                Tok::Slash => BinOp::Div,
                Tok::Word(w) if w == "div" => BinOp::IDiv,
                Tok::Word(w) if w == "mod" => BinOp::Mod,
                _ => break,
            };
            self.chain(&mut n)?;
            self.advance();
            let r = self.parse_unary()?;
            l = mk_bin(op, l, r);
        }
        Ok(l)
    }

    fn parse_unary(&mut self) -> PResult<Expr> {
        if matches!(self.tok(), Tok::Minus | Tok::Plus) {
            self.enter()?;
            let neg = matches!(self.tok(), Tok::Minus);
            let s = self.span();
            self.advance();
            let r = self.parse_unary();
            self.leave();
            let e = r?;
            if !neg {
                return Ok(e);
            }
            return Ok(Expr::new(s.to(e.span), ExprKind::Unary(UnOp::Neg, Box::new(e))));
        }
        self.parse_pow()
    }

    fn parse_pow(&mut self) -> PResult<Expr> {
        let base = self.parse_postfix()?;
        if matches!(self.tok(), Tok::Caret) {
            self.advance();
            let exp = self.parse_unary()?;
            return Ok(mk_bin(BinOp::Pow, base, exp));
        }
        Ok(base)
    }

    fn postfix_kw(&self) -> Option<&'static str> {
        match self.tok() {
            Tok::Word(w) => match w.as_str() {
                "at" => Some("at"),
                "as" => Some("as"),
                "where" => Some("where"),
                "with" => Some("with"),
                _ => None,
            },
            _ => None,
        }
    }

    /// Is the tokens at the cursor `N ago` for a simple N (number, name chain, parenthesised expression)?
    fn ago_ahead(&self) -> bool {
        let p = self.pos;
        let last = match self.tok_at(p) {
            Tok::Int(_) | Tok::Float(_) => p,
            Tok::LParen => {
                let m = self.matching.get(p).copied().unwrap_or(NO_MATCH);
                if m == NO_MATCH {
                    return false;
                }
                m as usize
            }
            Tok::Word(w) if !NON_VALUE.contains(&w.as_str()) => {
                let mut q = p;
                while matches!(self.tok_at(q + 1), Tok::Dot) && matches!(self.tok_at(q + 2), Tok::Word(_)) {
                    q += 2;
                }
                q
            }
            _ => return false,
        };
        self.word_at(last + 1) == Some("ago")
    }

    fn parse_postfix(&mut self) -> PResult<Expr> {
        let mut e = self.parse_primary()?;
        let mut n = 0;
        loop {
            match self.tok() {
                Tok::Dot => {
                    self.chain(&mut n)?;
                    self.advance();
                    match self.tok() {
                        Tok::Word(w) => {
                            let name = w.clone();
                            self.advance();
                            let span = e.span.to(self.prev_span);
                            e = Expr::new(span, ExprKind::Field(Box::new(e), name));
                        }
                        _ => return self.expected("a field name after `.`", Some("write it like `trades.pnl`")),
                    }
                    continue;
                }
                Tok::Word(_) => {}
                Tok::Int(_) | Tok::Float(_) | Tok::LParen => {
                    if self.ago_ahead() {
                        self.chain(&mut n)?;
                        e = self.parse_ago(e)?;
                        continue;
                    }
                    break;
                }
                _ => break,
            }
            match self.postfix_kw() {
                Some("at") => {
                    self.chain(&mut n)?;
                    self.advance();
                    if self.at_eol() {
                        let sp = self.prev_span;
                        return self.fail(
                            "E_PARSE_EXPECTED",
                            "`at` needs a row to read from".to_string(),
                            Some("write it like `close at 500` or `close at idx + 3`"),
                            sp,
                        );
                    }
                    let idx = self.parse_add()?;
                    let span = e.span.to(idx.span);
                    e = Expr::new(span, ExprKind::At { expr: Box::new(e), index: Box::new(idx) });
                }
                Some("as") => {
                    if self.no_as {
                        break;
                    }
                    if self.no_fmt_as {
                        if let Some(Tok::Word(nw)) = Some(self.peek_n(1)) {
                            if fmt_word(nw).is_some() {
                                break;
                            }
                        }
                    }
                    self.chain(&mut n)?;
                    self.advance();
                    let target = self.parse_as_target()?;
                    let span = e.span.to(self.prev_span);
                    e = Expr::new(span, ExprKind::As { expr: Box::new(e), target });
                }
                Some("where") => {
                    if self.in_where {
                        break;
                    }
                    self.chain(&mut n)?;
                    let wsp = self.span();
                    self.advance();
                    if self.at_eol() {
                        return self.fail(
                            "E_PARSE_NEEDS_COND",
                            "`where` needs a condition".to_string(),
                            Some("write it like `trades where pnl > 0`"),
                            wsp,
                        );
                    }
                    let saved_where = std::mem::replace(&mut self.in_where, true);
                    let cond = self.parse_or();
                    self.in_where = saved_where;
                    let cond = cond?;
                    let span = e.span.to(cond.span);
                    e = Expr::new(span, ExprKind::Where { table: Box::new(e), cond: Box::new(cond) });
                }
                Some("with") => {
                    if self.in_where || !(matches!(self.peek_n(1), Tok::Word(_)) && matches!(self.peek_n(2), Tok::Assign)) {
                        break;
                    }
                    self.chain(&mut n)?;
                    self.advance();
                    let mut cols = Vec::new();
                    loop {
                        let (cname, _) = self.expect_name("a column name")?;
                        if !matches!(self.tok(), Tok::Assign) {
                            return self.expected("`=` after the column name", Some("write it like `t with total = a + b`"));
                        }
                        self.advance();
                        let v = self.parse_expr()?;
                        cols.push((cname, v));
                        if matches!(self.tok(), Tok::Comma)
                            && matches!(self.peek_n(1), Tok::Word(_))
                            && matches!(self.peek_n(2), Tok::Assign)
                        {
                            self.advance();
                        } else {
                            break;
                        }
                    }
                    let span = e.span.to(self.prev_span);
                    e = Expr::new(span, ExprKind::With { table: Box::new(e), cols });
                }
                _ => {
                    // `expr name ago` where the name is a plain variable
                    if self.ago_ahead() {
                        self.chain(&mut n)?;
                        e = self.parse_ago(e)?;
                        continue;
                    }
                    break;
                }
            }
        }
        Ok(e)
    }

    fn parse_ago(&mut self, e: Expr) -> PResult<Expr> {
        let amount = match self.tok() {
            Tok::Int(v) => {
                let v = *v;
                let sp = self.span();
                self.advance();
                Expr::new(sp, ExprKind::Int(v))
            }
            Tok::Float(v) => {
                let v = *v;
                let sp = self.span();
                self.advance();
                Expr::new(sp, ExprKind::Float(v))
            }
            Tok::LParen => self.parse_primary()?,
            Tok::Word(w) => {
                let w = w.clone();
                let sp = self.span();
                self.advance();
                let mut x = Expr::new(sp, ExprKind::Ident(w));
                while matches!(self.tok(), Tok::Dot) && matches!(self.peek_n(1), Tok::Word(_)) {
                    self.advance();
                    let f = match self.tok() {
                        Tok::Word(f) => f.clone(),
                        _ => String::new(),
                    };
                    self.advance();
                    let s = x.span.to(self.prev_span);
                    x = Expr::new(s, ExprKind::Field(Box::new(x), f));
                }
                x
            }
            _ => return self.unexpected(None),
        };
        // consume `ago`
        self.advance();
        let span = e.span.to(self.prev_span);
        Ok(Expr::new(span, ExprKind::Ago { expr: Box::new(e), n: Box::new(amount) }))
    }

    fn parse_as_target(&mut self) -> PResult<AsTarget> {
        if let Tok::Word(w) = self.tok() {
            match w.as_str() {
                "percent" => {
                    self.advance();
                    return Ok(AsTarget::Fmt(FmtSpec::Percent));
                }
                "money" => {
                    self.advance();
                    return Ok(AsTarget::Fmt(FmtSpec::Money));
                }
                "sci" => {
                    self.advance();
                    return Ok(AsTarget::Fmt(FmtSpec::Sci));
                }
                "date" => {
                    self.advance();
                    return Ok(AsTarget::Fmt(FmtSpec::Date));
                }
                _ => {}
            }
        }
        match self.parse_type() {
            Ok(t) => Ok(AsTarget::Type(t)),
            Err(a) => Err(a),
        }
    }

    // ---- primary expressions ---------------------------------------------------------------------------

    fn parse_primary(&mut self) -> PResult<Expr> {
        let span = self.span();
        enum K {
            Int(i64),
            Float(f64),
            Clock(i64),
            Date(i64),
            Str,
            LParen,
            LBracket,
            Word(String),
            Other,
        }
        let k = match self.tok() {
            Tok::Int(v) => K::Int(*v),
            Tok::Float(v) => K::Float(*v),
            Tok::Clock(v) => K::Clock(*v),
            Tok::Date(v) => K::Date(*v),
            Tok::Str(_) => K::Str,
            Tok::LParen => K::LParen,
            Tok::LBracket => K::LBracket,
            Tok::Word(w) => K::Word(w.clone()),
            _ => K::Other,
        };
        match k {
            K::Int(v) => {
                self.advance();
                Ok(Expr::new(span, ExprKind::Int(v)))
            }
            K::Float(v) => {
                self.advance();
                Ok(Expr::new(span, ExprKind::Float(v)))
            }
            K::Clock(v) => {
                self.advance();
                Ok(Expr::new(span, ExprKind::Clock(v)))
            }
            K::Date(v) => {
                self.advance();
                Ok(Expr::new(span, ExprKind::Date(v)))
            }
            K::Str => {
                let parts = match std::mem::replace(&mut self.toks[self.pos].tok, Tok::Str(Vec::new())) {
                    Tok::Str(p) => p,
                    _ => Vec::new(),
                };
                self.advance();
                Ok(self.build_text(parts, span))
            }
            K::LParen => {
                let open = span;
                self.advance();
                if matches!(self.tok(), Tok::RParen) {
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        "empty parentheses `()` have no value".to_string(),
                        Some("put an expression inside, or remove them"),
                        open.to(self.span()),
                    );
                }
                let e = self.with_flags(false, false, |p| p.parse_expr())?;
                if !matches!(self.tok(), Tok::RParen) {
                    return self.expected(&format!("`)` to close the `(` on line {}", open.line), None);
                }
                self.advance();
                Ok(Expr { span: open.to(self.prev_span), kind: e.kind })
            }
            K::LBracket => {
                let open = span;
                self.advance();
                let items = self.with_flags(false, false, |p| {
                    let mut items = Vec::new();
                    loop {
                        if matches!(p.tok(), Tok::RBracket) {
                            break;
                        }
                        items.push(p.parse_expr()?);
                        match p.tok() {
                            Tok::Comma => p.advance(),
                            Tok::RBracket => {}
                            _ => {
                                return p.expected(
                                    &format!("`,` or `]` in the list that opens on line {}", open.line),
                                    None,
                                )
                            }
                        }
                    }
                    Ok(items)
                })?;
                self.advance(); // `]`
                Ok(Expr::new(open.to(self.prev_span), ExprKind::List(items)))
            }
            K::Word(w) => self.parse_word_primary(w, span),
            K::Other => {
                if self.at_eol() {
                    let sp = self.prev_span;
                    let sp = if sp.line == 0 { span } else { sp };
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        "expected a value, but the line ended".to_string(),
                        Some("finish the expression, or remove the dangling operator"),
                        sp,
                    );
                }
                self.unexpected(Some("a value is a name, number, text, list or something in parentheses"))
            }
        }
    }

    fn build_text(&mut self, parts: Vec<StrTok>, span: Span) -> Expr {
        let mut out = Vec::new();
        for p in parts {
            match p {
                StrTok::Lit(s) => out.push(StrPart::Lit(s)),
                StrTok::Interp { tokens, span: isp } => {
                    if let Some((e, f)) = self.parse_interp(tokens, isp) {
                        out.push(StrPart::Interp { expr: Box::new(e), fmt: f });
                    }
                }
            }
        }
        Expr::new(span, ExprKind::Text(out))
    }

    fn parse_interp(&mut self, tokens: Vec<Token>, span: Span) -> Option<(Expr, Option<FmtSpec>)> {
        let mut sub = Parser::new(self.src, tokens);
        sub.depth = self.depth + 6;
        sub.no_fmt_as = true;
        let r = sub.parse_interp_inner(span);
        let diags = std::mem::take(&mut sub.diags);
        self.diags.extend(diags);
        match r {
            Ok(v) => Some(v),
            Err(_) => Some((err_expr(span), None)),
        }
    }

    fn parse_interp_inner(&mut self, span: Span) -> PResult<(Expr, Option<FmtSpec>)> {
        if self.at_eof() {
            return self.fail(
                "E_PARSE_INTERP",
                "there is nothing between `{` and `}` in this text".to_string(),
                Some("put a value inside, like `{x}`, or write `{{` and `}}` for literal braces"),
                span,
            );
        }
        let e = self.parse_expr()?;
        let mut fmt = None;
        if self.at_word("as") {
            self.advance();
            let w = self.word().map(|s| s.to_string());
            match w.as_deref().and_then(fmt_word) {
                Some(f) => {
                    self.advance();
                    fmt = Some(f);
                }
                None => {
                    return self.expected(
                        "a format after `as` (percent, money, sci, int, text, date, time or clock)",
                        Some("for example `{x as percent}` or `{price as money}`"),
                    )
                }
            }
        } else if self.at_word("to") {
            self.advance();
            let n = match self.tok() {
                Tok::Int(v) if *v >= 0 && *v <= 30 => *v as u32,
                _ => {
                    return self.expected(
                        "a number of places (0 to 30) after `to`",
                        Some("write it like `{x to 2 places}`"),
                    )
                }
            };
            self.advance();
            if !(self.at_word("places") || self.at_word("place")) {
                return self.expected("`places` after the number", Some("write it like `{x to 2 places}`"));
            }
            self.advance();
            fmt = Some(FmtSpec::Places(n));
        }
        if !self.at_eof() {
            return self.unexpected(Some("inside `{}` put one value, optionally followed by `as percent`, `to 2 places` etc."));
        }
        Ok((e, fmt))
    }

    fn parse_word_primary(&mut self, w: String, span: Span) -> PResult<Expr> {
        match w.as_str() {
            "true" => {
                self.advance();
                return Ok(Expr::new(span, ExprKind::Bool(true)));
            }
            "false" => {
                self.advance();
                return Ok(Expr::new(span, ExprKind::Bool(false)));
            }
            "outer" => {
                self.advance();
                if matches!(self.tok(), Tok::Dot) && matches!(self.peek_n(1), Tok::Word(_)) {
                    self.advance();
                    let name = match self.tok() {
                        Tok::Word(n) => n.clone(),
                        _ => String::new(),
                    };
                    self.advance();
                    return Ok(Expr::new(span.to(self.prev_span), ExprKind::Outer(name)));
                }
                return self.fail(
                    "E_PARSE_EXPECTED",
                    "`outer` needs `.` and a name".to_string(),
                    Some("write it like `outer.close` or `outer.idx`"),
                    span,
                );
            }
            "branch" => return self.parse_branch(),
            "sort" => return self.parse_sort(),
            "select" => return self.parse_select(),
            "drop" => return self.parse_drop(),
            "rename" => return self.parse_rename(),
            "summarize" => return self.parse_summarize(),
            "join" => return self.parse_join(),
            "stack" => return self.parse_stack(),
            "describe" => {
                self.advance();
                if self.at_eol() {
                    return self.fail(
                        "E_PARSE_EXPECTED",
                        "`describe` needs a table".to_string(),
                        Some("write it like `describe trades`"),
                        span,
                    );
                }
                let t = self.parse_postfix()?;
                return Ok(Expr::new(span.to(self.prev_span), ExprKind::Describe(Box::new(t))));
            }
            "matrix" if self.peek_word(1, "of") => {
                self.advance();
                self.advance();
                let mut cols = Vec::new();
                loop {
                    cols.push(self.parse_expr()?);
                    if matches!(self.tok(), Tok::Comma) {
                        self.advance();
                    } else {
                        break;
                    }
                }
                return Ok(Expr::new(span.to(self.prev_span), ExprKind::MatrixOf(cols)));
            }
            "first" | "last" if self.first_is_verb() => {
                let last = w == "last";
                self.advance();
                let n = self.parse_add()?;
                if !self.at_word("of") {
                    return self.expected(
                        "`of` after the count",
                        Some("write it like `first 5 of trades` or `last 10 of trades`"),
                    );
                }
                self.advance();
                let t = self.parse_postfix()?;
                return Ok(Expr::new(
                    span.to(self.prev_span),
                    ExprKind::FirstN { n: Box::new(n), table: Box::new(t), last },
                ));
            }
            _ => {}
        }
        if NON_VALUE.contains(&w.as_str()) {
            return self.unexpected(Some(&format!("`{}` cannot be used as a value here", w)));
        }
        // name, dotted call path, or call
        let mut q = self.pos;
        while matches!(self.tok_at(q + 1), Tok::Dot) && matches!(self.tok_at(q + 2), Tok::Word(_)) {
            q += 2;
        }
        let mut is_call = matches!(self.tok_at(q + 1), Tok::LParen);
        if is_call && self.toks[q].end != self.toks[q + 1].start {
            // `close (n + 1) ago` is a read, not a call: a spaced `(...)` followed by `ago`
            let m = self.matching.get(q + 1).copied().unwrap_or(NO_MATCH);
            if m != NO_MATCH && self.word_at(m as usize + 1) == Some("ago") {
                is_call = false;
            }
        }
        if is_call {
            let mut path = Vec::new();
            let mut i = self.pos;
            while i <= q {
                if let Tok::Word(s) = self.tok_at(i) {
                    path.push(s.clone());
                }
                i += 2;
            }
            self.pos = q;
            self.prev_span = self.toks[q].span;
            self.advance(); // last path word
            let args = self.parse_call_args(&path)?;
            return Ok(Expr::new(span.to(self.prev_span), ExprKind::Call { path, args }));
        }
        self.advance();
        Ok(Expr::new(span, ExprKind::Ident(w)))
    }

    fn first_is_verb(&self) -> bool {
        match self.peek_n(1) {
            Tok::Int(_) | Tok::Float(_) => true,
            Tok::LParen => {
                let m = self.matching.get(self.pos + 1).copied().unwrap_or(NO_MATCH);
                m != NO_MATCH && self.word_at(m as usize + 1) == Some("of")
            }
            Tok::Word(w) => !OPERATOR_WORDS.contains(&w.as_str()),
            _ => false,
        }
    }

    fn parse_call_args(&mut self, path: &[String]) -> PResult<Vec<Expr>> {
        let open = self.span();
        self.advance(); // `(`
        let name = path.join(".");
        self.with_flags(false, false, |p| {
            let mut args = Vec::new();
            loop {
                if matches!(p.tok(), Tok::RParen) {
                    p.advance();
                    break;
                }
                args.push(p.parse_expr()?);
                match p.tok() {
                    Tok::Comma => p.advance(),
                    Tok::RParen => {}
                    _ => {
                        return p.expected(
                            &format!("`,` or `)` in the call to `{}` that opens on line {}", name, open.line),
                            None,
                        )
                    }
                }
            }
            Ok(args)
        })
    }

    // ---- branch and table verbs ------------------------------------------------------------------------

    fn parse_branch(&mut self) -> PResult<Expr> {
        let start = self.span();
        let op = Opener { name: "branch", span: start };
        self.advance();
        let h = self.parse_branch_header(start);
        let (at, in_table) = self.finish_header(h, (err_expr(start), None));
        let body = self.parse_block(true);
        let mut otherwise = None;
        if self.at_word("otherwise") {
            self.advance();
            if !self.at_line_end() {
                let sp = self.span();
                let d = self.desc_here();
                self.report(
                    "E_PARSE_UNEXPECTED",
                    format!("unexpected {} after `otherwise`", d),
                    Some("`otherwise` stands alone on its line".to_string()),
                    sp,
                );
                self.sync_line();
            }
            otherwise = Some(self.parse_block(false));
        }
        self.expect_end(&op);
        Ok(Expr::new(
            start.to(self.prev_span),
            ExprKind::Branch { at: Box::new(at), in_table, body, otherwise },
        ))
    }

    #[allow(clippy::type_complexity)]
    fn parse_branch_header(&mut self, start: Span) -> PResult<(Expr, Option<Box<Expr>>)> {
        if !self.at_word("at") {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`branch` needs `at` and a row".to_string(),
                Some("write it like `branch at idx + 10`"),
                start,
            );
        }
        let at_sp = self.span();
        self.advance();
        if self.at_eol() {
            return self.fail(
                "E_PARSE_EXPECTED",
                "`branch at` needs a row to branch to".to_string(),
                Some("write it like `branch at idx + 10`"),
                at_sp,
            );
        }
        let at = self.parse_add()?;
        let in_table = if self.at_word("in") {
            self.advance();
            if self.at_eol() {
                let sp = self.prev_span;
                return self.fail(
                    "E_PARSE_EXPECTED",
                    "`in` needs a table name".to_string(),
                    Some("write it like `branch at 12 in other`"),
                    sp,
                );
            }
            Some(Box::new(self.parse_postfix()?))
        } else {
            None
        };
        Ok((at, in_table))
    }

    fn table_operand(&mut self, verb: &str, hint: &str) -> PResult<Expr> {
        if self.at_eol() {
            let sp = self.prev_span;
            return self.fail("E_PARSE_EXPECTED", format!("`{}` needs a table", verb), Some(hint), sp);
        }
        self.parse_postfix()
    }

    fn parse_sort(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `sort trades by pnl desc, time`";
        let table = self.table_operand("sort", hint)?;
        if !self.at_word("by") {
            return self.expected("`by` and a column name after the table", Some(hint));
        }
        self.advance();
        let mut keys = Vec::new();
        loop {
            let (name, _) = self.expect_name("a column name to sort by")?;
            let desc = if self.at_word("desc") {
                self.advance();
                true
            } else {
                self.eat_word("asc");
                false
            };
            keys.push((name, desc));
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Sort { table: Box::new(table), keys }))
    }

    fn parse_select(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `select trades: time, pnl, r = pnl / risk`";
        let table = self.table_operand("select", hint)?;
        if !matches!(self.tok(), Tok::Colon) {
            return self.expected("`:` and the columns to keep after the table", Some(hint));
        }
        self.advance();
        let mut items = Vec::new();
        loop {
            let (name, _) = self.expect_name("a column name")?;
            if matches!(self.tok(), Tok::Assign) {
                self.advance();
                let v = self.parse_expr()?;
                items.push((name, Some(v)));
            } else {
                items.push((name, None));
            }
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Select { table: Box::new(table), items }))
    }

    fn parse_drop(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `drop trades: held, note`";
        let table = self.table_operand("drop", hint)?;
        if !matches!(self.tok(), Tok::Colon) {
            return self.expected("`:` and the columns to remove after the table", Some(hint));
        }
        self.advance();
        let mut cols = Vec::new();
        loop {
            let (name, _) = self.expect_name("a column name")?;
            cols.push(name);
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Drop { table: Box::new(table), cols }))
    }

    fn parse_rename(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `rename trades: pnl to profit, held to bars`";
        let table = self.table_operand("rename", hint)?;
        if !matches!(self.tok(), Tok::Colon) {
            return self.expected("`:` and the renames after the table", Some(hint));
        }
        self.advance();
        let mut pairs = Vec::new();
        loop {
            let (old, _) = self.expect_name("the old column name")?;
            if !self.at_word("to") {
                return self.expected("`to` and the new name", Some(hint));
            }
            self.advance();
            let (new, _) = self.expect_name("the new column name")?;
            pairs.push((old, new));
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Rename { table: Box::new(table), pairs }))
    }

    fn parse_summarize(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `summarize trades by outcome: n = count(), total = sum(pnl)`";
        let table = self.table_operand("summarize", hint)?;
        let mut by = Vec::new();
        if self.at_word("by") {
            self.advance();
            loop {
                let (k, _) = self.expect_name("a column name to group by")?;
                by.push(k);
                if matches!(self.tok(), Tok::Comma) {
                    self.advance();
                } else {
                    break;
                }
            }
        }
        if !matches!(self.tok(), Tok::Colon) {
            return self.expected("`:` and the summaries after the table", Some(hint));
        }
        self.advance();
        let mut aggs = Vec::new();
        loop {
            let (name, nsp) = self.expect_name("a name for the summary column")?;
            if !matches!(self.tok(), Tok::Assign) {
                return self.fail(
                    "E_PARSE_EXPECTED",
                    format!("expected `=` after `{}`, as in `{} = count()`", name, name),
                    Some(hint),
                    if self.at_eol() { nsp } else { self.span() },
                );
            }
            self.advance();
            let v = self.parse_expr()?;
            aggs.push((name, v));
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Summarize { table: Box::new(table), by, aggs }))
    }

    fn parse_join(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `join trades with prices on time` (add `left` to keep unmatched rows)";
        let a = self.table_operand("join", hint)?;
        if !self.at_word("with") {
            return self.expected("`with` and the second table", Some(hint));
        }
        self.advance();
        let b = self.table_operand("join ... with", hint)?;
        if !self.at_word("on") {
            return self.expected("`on` and the key column", Some(hint));
        }
        self.advance();
        let mut on = Vec::new();
        loop {
            if self.at_word("left") && !on.is_empty() {
                break;
            }
            let (k, _) = self.expect_name("a key column name")?;
            on.push(k);
            if matches!(self.tok(), Tok::Comma) {
                self.advance();
            } else {
                break;
            }
        }
        let left = self.eat_word("left");
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Join { a: Box::new(a), b: Box::new(b), on, left }))
    }

    fn parse_stack(&mut self) -> PResult<Expr> {
        let start = self.span();
        self.advance();
        let hint = "write it like `stack morning and afternoon`";
        let a = self.table_operand("stack", hint)?;
        if !self.at_word("and") {
            return self.expected("`and` and the second table", Some(hint));
        }
        self.advance();
        let b = self.table_operand("stack ... and", hint)?;
        Ok(Expr::new(start.to(self.prev_span), ExprKind::Stack { a: Box::new(a), b: Box::new(b) }))
    }
}
