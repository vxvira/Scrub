//! Scrub lexer (docs/SPEC.md section 1).
//!
//! Produces a flat token vector. Lines that open or close a block end at `Tok::Newline` tokens; every other
//! statement ends with `;` (`Tok::Semi`). Newline handling: the lexer applies the
//! continuation rules (a line that ends with an operator, `,`, `(`, `[` or `:` continues, and so does a line
//! whose next line starts with `and`, `or`, `where`, `by`, `on` or a closing bracket), so the parser never has
//! to think about physical lines. Strings carry their interpolations as nested token vectors that the parser
//! parses with the real expression parser. All columns are 1-based UTF-16 code units.
//!
//! The lexer never panics and never fails: problems become diagnostics and the lexer still emits a usable token.

use crate::api::{Diagnostic, Severity};
use crate::ast::{Span, TypeRef};

/// Words that cannot be used as variable names (SPEC section 1).
pub const RESERVED: &[&str] = &[
    "load", "use", "python", "module", "as", "over", "from", "to", "step", "when", "then", "otherwise", "end",
    "walk", "limit", "branch", "at", "in", "give", "jmp", "skip", "stop", "repeat", "times", "while", "for",
    "each", "record", "define", "gives", "show", "say", "debug", "plot", "chart", "using", "with", "save",
    "where", "sort", "by", "desc", "asc", "summarize", "join", "on", "left", "first", "last", "of", "select",
    "drop", "rename", "stack", "describe", "add", "and", "or", "not", "is", "between", "before", "after",
    "crosses", "above", "below", "ago", "true", "false", "none", "outer", "idx", "int", "float", "bool", "text",
    "time", "clock", "list", "table", "any", "matrix", "tz",
];

pub fn is_reserved(word: &str) -> bool {
    RESERVED.contains(&word)
}

#[derive(Clone, Debug, PartialEq)]
pub enum Tok {
    /// identifier or keyword; the parser decides which (keywords are contextual)
    Word(String),
    Int(i64),
    Float(f64),
    Str(Vec<StrTok>),
    /// ns since midnight
    Clock(i64),
    /// ns since Unix epoch (UTC)
    Date(i64),
    /// `!int` `!long` `!float` `!double`
    Pinned(TypeRef),
    Plus,
    Minus,
    Star,
    Slash,
    Caret,
    /// `=`
    Assign,
    EqEq,
    NotEq,
    Lt,
    Le,
    Gt,
    Ge,
    PlusEq,
    MinusEq,
    StarEq,
    SlashEq,
    LParen,
    RParen,
    LBracket,
    RBracket,
    Comma,
    Colon,
    Dot,
    /// ends a statement that is not a block
    Semi,
    /// end of a (possibly multi-line) statement
    Newline,
    Eof,
}

#[derive(Clone, Debug, PartialEq)]
pub enum StrTok {
    Lit(String),
    /// `{ ... }`: tokens of the inside (terminated by an `Eof` token placed at the closing brace) and the
    /// span of the whole `{...}`
    Interp { tokens: Vec<Token>, span: Span },
}

#[derive(Clone, Debug, PartialEq)]
pub struct Token {
    pub tok: Tok,
    pub span: Span,
    /// byte offsets into the source (`end` exclusive)
    pub start: usize,
    pub end: usize,
}

#[derive(Clone, Debug, PartialEq)]
pub struct Comment {
    pub line: u32,
    pub col: u32,
    /// byte range of the whole comment including the `#`
    pub start: usize,
    pub end: usize,
}

#[derive(Debug, Default)]
pub struct LexOutput {
    /// always ends with `Newline`(unless empty source) then `Eof`
    pub tokens: Vec<Token>,
    pub comments: Vec<Comment>,
    pub diagnostics: Vec<Diagnostic>,
}

const MAX_INTERP_DEPTH: u32 = 16;

/// Tokenize a whole source text.
pub fn lex(src: &str) -> LexOutput {
    let mut lx = Lx {
        src,
        cs: src.char_indices().collect(),
        i: 0,
        line: 1,
        col: 1,
        diags: Vec::new(),
        comments: Vec::new(),
        skip_nl_until: 0,
        depth: 0,
    };
    let mut tokens = Vec::new();
    lx.tokens(false, &mut tokens);
    let (line, col, byte) = (lx.line, lx.col, lx.byte());
    if let Some(last) = tokens.last() {
        if !matches!(last.tok, Tok::Newline) {
            tokens.push(Token { tok: Tok::Newline, span: Span::new(line, col, line, col), start: byte, end: byte });
        }
    }
    tokens.push(Token { tok: Tok::Eof, span: Span::new(line, col, line, col), start: byte, end: byte });
    LexOutput { tokens, comments: lx.comments, diagnostics: lx.diags }
}

struct Lx<'a> {
    src: &'a str,
    cs: Vec<(usize, char)>,
    i: usize,
    line: u32,
    col: u32,
    diags: Vec<Diagnostic>,
    comments: Vec<Comment>,
    /// newline characters before this char index were already decided to be skipped
    skip_nl_until: usize,
    depth: u32,
}

fn is_ident_start(c: char) -> bool {
    c.is_ascii_alphabetic() || c == '_'
}

fn is_ident_continue(c: char) -> bool {
    c.is_ascii_alphanumeric() || c == '_'
}

fn is_space(c: char) -> bool {
    matches!(c, ' ' | '\t' | '\r' | '\u{a0}' | '\u{feff}')
}

/// Does a line that ends with this token continue onto the next one?
fn continues(t: &Tok) -> bool {
    match t {
        Tok::Plus | Tok::Minus | Tok::Star | Tok::Slash | Tok::Caret | Tok::Assign | Tok::EqEq | Tok::NotEq
        | Tok::Lt | Tok::Le | Tok::Gt | Tok::Ge | Tok::PlusEq | Tok::MinusEq | Tok::StarEq | Tok::SlashEq
        | Tok::Comma | Tok::LParen | Tok::LBracket | Tok::Colon => true,
        Tok::Word(w) => matches!(
            w.as_str(),
            "and" | "or" | "not" | "div" | "mod" | "is" | "between" | "crosses" | "above" | "below" | "before"
                | "after" | "in" | "at" | "as"
        ),
        _ => false,
    }
}

/// Words that, when they start the next line, glue it onto the current statement.
fn continuation_start(w: &str) -> bool {
    matches!(w, "and" | "or" | "where" | "by" | "on")
}

impl<'a> Lx<'a> {
    fn byte(&self) -> usize {
        self.cs.get(self.i).map(|c| c.0).unwrap_or(self.src.len())
    }

    fn peek(&self) -> Option<char> {
        self.cs.get(self.i).map(|c| c.1)
    }

    fn peek_at(&self, k: usize) -> Option<char> {
        self.cs.get(self.i + k).map(|c| c.1)
    }

    fn bump(&mut self) -> Option<char> {
        let c = self.cs.get(self.i)?.1;
        self.i += 1;
        if c == '\n' {
            self.line += 1;
            self.col = 1;
        } else if c != '\u{feff}' {
            self.col += c.len_utf16() as u32;
        }
        Some(c)
    }

    fn err(&mut self, code: &str, msg: String, hint: Option<String>, span: Span) {
        self.diags.push(Diagnostic {
            line: span.line,
            col: span.col,
            end_line: span.end_line,
            end_col: span.end_col,
            severity: Severity::Error,
            code: code.to_string(),
            message: msg,
            hint,
        });
    }

    fn here(&self) -> (u32, u32, usize) {
        (self.line, self.col, self.byte())
    }

    fn token(&self, tok: Tok, start: (u32, u32, usize)) -> Token {
        Token { tok, span: Span::new(start.0, start.1, self.line, self.col), start: start.2, end: self.byte() }
    }

    /// Index of the next char that is not whitespace, a newline or part of a comment.
    fn next_significant(&self, from: usize) -> usize {
        let mut k = from;
        while k < self.cs.len() {
            let c = self.cs[k].1;
            if is_space(c) || c == '\n' {
                k += 1;
            } else if c == '#' {
                while k < self.cs.len() && self.cs[k].1 != '\n' {
                    k += 1;
                }
            } else {
                break;
            }
        }
        k
    }

    /// The identifier starting at char index `k`, if any.
    fn word_at(&self, k: usize) -> Option<String> {
        let c = self.cs.get(k)?.1;
        if !is_ident_start(c) {
            return None;
        }
        let mut s = String::new();
        let mut j = k;
        while j < self.cs.len() && is_ident_continue(self.cs[j].1) {
            s.push(self.cs[j].1);
            j += 1;
        }
        Some(s)
    }

    fn handle_newline(&mut self, out: &mut Vec<Token>) {
        let nl_idx = self.i;
        let start = self.here();
        self.bump();
        match out.last() {
            None => return,
            Some(t) if matches!(t.tok, Tok::Newline) => return,
            _ => {}
        }
        if nl_idx < self.skip_nl_until {
            return;
        }
        let j = self.next_significant(self.i);
        let next_word = self.word_at(j);
        let next_is_block_word = matches!(next_word.as_deref(), Some("end") | Some("otherwise"));
        let mut skip = false;
        if !next_is_block_word {
            if let Some(last) = out.last() {
                if continues(&last.tok) {
                    skip = true;
                }
            }
            if let Some(w) = &next_word {
                if continuation_start(w) {
                    skip = true;
                }
            }
            if let Some((_, c)) = self.cs.get(j) {
                if *c == ')' || *c == ']' {
                    skip = true;
                }
            }
        }
        if skip {
            self.skip_nl_until = j;
            return;
        }
        let t = Token {
            tok: Tok::Newline,
            span: Span::new(start.0, start.1, start.0, start.1 + 1),
            start: start.2,
            end: start.2 + 1,
        };
        out.push(t);
    }

    /// Lex tokens into `out`. At top level runs to the end of the source. When `nested` (inside a string
    /// interpolation) stops before the closing `}` and returns true; returns false if the line or the
    /// source ended first.
    fn tokens(&mut self, nested: bool, out: &mut Vec<Token>) -> bool {
        loop {
            let c = match self.peek() {
                None => return false,
                Some(c) => c,
            };
            if is_space(c) {
                self.bump();
                continue;
            }
            match c {
                '\n' => {
                    if nested {
                        return false;
                    }
                    self.handle_newline(out);
                }
                '#' if !nested => {
                    let start = self.here();
                    while let Some(ch) = self.peek() {
                        if ch == '\n' {
                            break;
                        }
                        self.bump();
                    }
                    self.comments.push(Comment { line: start.0, col: start.1, start: start.2, end: self.byte() });
                }
                '}' if nested => return true,
                '"' => {
                    let t = self.lex_string();
                    out.push(t);
                }
                '0'..='9' => {
                    let t = self.lex_number_like();
                    out.push(t);
                }
                '.' => {
                    let prev_is_operand = self.i > 0 && {
                        let p = self.cs[self.i - 1].1;
                        is_ident_continue(p) || p == ')' || p == ']'
                    };
                    if !prev_is_operand && self.peek_at(1).map_or(false, |d| d.is_ascii_digit()) {
                        let t = self.lex_number_like();
                        out.push(t);
                    } else {
                        let st = self.here();
                        self.bump();
                        out.push(self.token(Tok::Dot, st));
                    }
                }
                c if is_ident_start(c) => {
                    let st = self.here();
                    let mut s = String::new();
                    while let Some(ch) = self.peek() {
                        if is_ident_continue(ch) {
                            s.push(ch);
                            self.bump();
                        } else {
                            break;
                        }
                    }
                    out.push(self.token(Tok::Word(s), st));
                }
                _ => {
                    if let Some(t) = self.lex_punct() {
                        out.push(t);
                    }
                }
            }
        }
    }

    fn lex_punct(&mut self) -> Option<Token> {
        let st = self.here();
        let c = self.bump()?;
        let next = self.peek();
        let tok = match c {
            '+' => {
                if next == Some('=') {
                    self.bump();
                    Tok::PlusEq
                } else {
                    Tok::Plus
                }
            }
            '-' => {
                if next == Some('=') {
                    self.bump();
                    Tok::MinusEq
                } else {
                    Tok::Minus
                }
            }
            '*' => {
                if next == Some('=') {
                    self.bump();
                    Tok::StarEq
                } else {
                    Tok::Star
                }
            }
            '/' => {
                if next == Some('=') {
                    self.bump();
                    Tok::SlashEq
                } else {
                    Tok::Slash
                }
            }
            '^' => Tok::Caret,
            '=' => {
                if next == Some('=') {
                    self.bump();
                    Tok::EqEq
                } else {
                    Tok::Assign
                }
            }
            '<' => {
                if next == Some('=') {
                    self.bump();
                    Tok::Le
                } else {
                    Tok::Lt
                }
            }
            '>' => {
                if next == Some('=') {
                    self.bump();
                    Tok::Ge
                } else {
                    Tok::Gt
                }
            }
            '!' => {
                if next == Some('=') {
                    self.bump();
                    Tok::NotEq
                } else if let Some(w) = self.word_at(self.i) {
                    let ty = match w.as_str() {
                        "int" => Some(TypeRef::PinnedInt32),
                        "long" => Some(TypeRef::PinnedInt64),
                        "float" => Some(TypeRef::PinnedFloat32),
                        "double" => Some(TypeRef::PinnedFloat64),
                        _ => None,
                    };
                    match ty {
                        Some(t) => {
                            for _ in 0..w.chars().count() {
                                self.bump();
                            }
                            Tok::Pinned(t)
                        }
                        None => {
                            let span = Span::new(st.0, st.1, self.line, self.col);
                            self.err(
                                "E_PARSE_CHAR",
                                format!("unexpected `!{}`", w),
                                Some("pinned types are `!int`, `!long`, `!float` and `!double`; use `not` for logical negation".into()),
                                span,
                            );
                            return None;
                        }
                    }
                } else {
                    let span = Span::new(st.0, st.1, self.line, self.col);
                    self.err(
                        "E_PARSE_CHAR",
                        "unexpected `!`".into(),
                        Some("use `not` for logical negation and `!=` for not-equal".into()),
                        span,
                    );
                    return None;
                }
            }
            '(' => Tok::LParen,
            ')' => Tok::RParen,
            '[' => Tok::LBracket,
            ']' => Tok::RBracket,
            ',' => Tok::Comma,
            ':' => Tok::Colon,
            ';' => Tok::Semi,
            other => {
                let span = Span::new(st.0, st.1, self.line, self.col);
                let hint = match other {
                    '\'' => Some("text uses double quotes: \"like this\"".to_string()),
                    '{' | '}' => Some("braces only appear inside text, as in \"value: {x}\"".to_string()),
                    '&' => Some("use `and`".to_string()),
                    '|' => Some("use `or`".to_string()),
                    '%' => Some("the remainder operator is `mod`".to_string()),
                    _ => None,
                };
                self.err("E_PARSE_CHAR", format!("unexpected character `{}`", other), hint, span);
                return None;
            }
        };
        Some(self.token(tok, st))
    }

    // ---- numbers, clocks, dates -------------------------------------------------------------------------

    fn digit_at(&self, k: usize) -> bool {
        self.peek_at(k).map_or(false, |c| c.is_ascii_digit())
    }

    /// Pure lookahead for `H:MM[:SS[.f]]` at offset `k0`. Returns (length in chars, hours, minutes, seconds, nanos).
    fn scan_clock(&self, k0: usize) -> Option<(usize, u32, u32, u32, u32)> {
        let mut k = k0;
        let mut h = 0u32;
        let mut nd = 0;
        while nd < 2 && self.digit_at(k) {
            h = h * 10 + self.peek_at(k)?.to_digit(10)?;
            k += 1;
            nd += 1;
        }
        if nd == 0 || self.peek_at(k) != Some(':') {
            return None;
        }
        k += 1;
        if !(self.digit_at(k) && self.digit_at(k + 1)) || self.digit_at(k + 2) {
            return None;
        }
        let m = self.peek_at(k)?.to_digit(10)? * 10 + self.peek_at(k + 1)?.to_digit(10)?;
        k += 2;
        let mut s = 0;
        let mut nanos = 0u32;
        if self.peek_at(k) == Some(':') && self.digit_at(k + 1) && self.digit_at(k + 2) && !self.digit_at(k + 3) {
            s = self.peek_at(k + 1)?.to_digit(10)? * 10 + self.peek_at(k + 2)?.to_digit(10)?;
            k += 3;
            if self.peek_at(k) == Some('.') && self.digit_at(k + 1) {
                let mut j = k + 1;
                let mut scale = 100_000_000u32;
                let mut cnt = 0;
                while self.digit_at(j) {
                    if cnt < 9 {
                        nanos += self.peek_at(j)?.to_digit(10)? * scale;
                        scale /= 10;
                    }
                    cnt += 1;
                    j += 1;
                }
                k = j;
            }
        }
        // a clock literal must not be glued to more name or number characters
        match self.peek_at(k) {
            Some(c) if is_ident_continue(c) => return None,
            Some(':') if self.digit_at(k + 1) => return None,
            _ => {}
        }
        Some((k - k0, h, m, s, nanos))
    }

    /// Pure lookahead for `YYYY-MM-DD`; returns (year, month, day).
    fn scan_date(&self) -> Option<(i64, u32, u32)> {
        for k in [0, 1, 2, 3, 5, 6, 8, 9] {
            if !self.digit_at(k) {
                return None;
            }
        }
        if self.peek_at(4) != Some('-') || self.peek_at(7) != Some('-') || self.digit_at(10) {
            return None;
        }
        match self.peek_at(10) {
            Some(c) if is_ident_continue(c) => return None,
            _ => {}
        }
        let d = |k: usize| self.peek_at(k).and_then(|c| c.to_digit(10)).unwrap_or(0);
        let y = (d(0) * 1000 + d(1) * 100 + d(2) * 10 + d(3)) as i64;
        let m = d(5) * 10 + d(6);
        let day = d(8) * 10 + d(9);
        Some((y, m, day))
    }

    fn lex_number_like(&mut self) -> Token {
        let st = self.here();
        if self.peek().map_or(false, |c| c.is_ascii_digit()) {
            if let Some((y, mo, d)) = self.scan_date() {
                return self.lex_date(st, y, mo, d);
            }
            if let Some((len, h, m, s, ns)) = self.scan_clock(0) {
                for _ in 0..len {
                    self.bump();
                }
                let tok = self.token(Tok::Clock(0), st);
                let mut tok = tok;
                match clock_ns(h, m, s, ns) {
                    Some(v) => tok.tok = Tok::Clock(v),
                    None => {
                        let text = self.src[st.2..self.byte()].to_string();
                        self.err(
                            "E_PARSE_CLOCK",
                            format!("`{}` is not a valid time of day", text),
                            Some("hours are 0-23, minutes and seconds 0-59".into()),
                            tok.span,
                        );
                    }
                }
                return tok;
            }
        }
        self.lex_number(st)
    }

    fn lex_date(&mut self, st: (u32, u32, usize), y: i64, mo: u32, d: u32) -> Token {
        for _ in 0..10 {
            self.bump();
        }
        // optional ` HH:MM[:SS]` part
        let mut clock = Some(0i64);
        let mut has_clock = false;
        if self.peek() == Some(' ') {
            if let Some((len, h, m, s, ns)) = self.scan_clock(1) {
                self.bump();
                for _ in 0..len {
                    self.bump();
                }
                has_clock = true;
                clock = clock_ns(h, m, s, ns);
            }
        }
        let span = Span::new(st.0, st.1, self.line, self.col);
        let text = self.src[st.2..self.byte()].to_string();
        let mut value = 0i64;
        match (days_from_civil(y, mo, d), clock) {
            (Some(days), Some(c)) => {
                match days.checked_mul(86_400_000_000_000).and_then(|v| v.checked_add(c)) {
                    Some(v) => value = v,
                    None => self.err(
                        "E_PARSE_DATE",
                        format!("the date `{}` is outside the supported range", text),
                        Some("dates run from 1677-09-22 to 2262-04-11".into()),
                        span,
                    ),
                }
            }
            (None, _) => self.err(
                "E_PARSE_DATE",
                format!("`{}` is not a real calendar date", text.split(' ').next().unwrap_or(&text)),
                Some("dates are written year-month-day, like 2024-03-15".into()),
                span,
            ),
            (_, None) => self.err(
                "E_PARSE_DATE",
                format!("the time of day in `{}` is not valid", text),
                Some("hours are 0-23, minutes and seconds 0-59".into()),
                span,
            ),
        }
        let _ = has_clock;
        Token { tok: Tok::Date(value), span, start: st.2, end: self.byte() }
    }

    fn lex_number(&mut self, st: (u32, u32, usize)) -> Token {
        let mut text = String::new();
        let mut is_float = false;
        let mut radix_hex = false;
        if self.peek() == Some('0')
            && matches!(self.peek_at(1), Some('x') | Some('X'))
            && self.peek_at(2).map_or(false, |c| c.is_ascii_hexdigit())
        {
            self.bump();
            self.bump();
            radix_hex = true;
            while let Some(c) = self.peek() {
                if c.is_ascii_hexdigit() || c == '_' {
                    if c != '_' {
                        text.push(c);
                    }
                    self.bump();
                } else {
                    break;
                }
            }
        } else {
            let mut trailing_underscore = false;
            while let Some(c) = self.peek() {
                if c.is_ascii_digit() || c == '_' {
                    trailing_underscore = c == '_';
                    if c != '_' {
                        text.push(c);
                    }
                    self.bump();
                } else {
                    break;
                }
            }
            if trailing_underscore {
                return self.bad_number(st);
            }
            if self.peek() == Some('.') && self.digit_at(1) {
                is_float = true;
                text.push('.');
                self.bump();
                while let Some(c) = self.peek() {
                    if c.is_ascii_digit() || c == '_' {
                        if c != '_' {
                            text.push(c);
                        }
                        self.bump();
                    } else {
                        break;
                    }
                }
            }
            if matches!(self.peek(), Some('e') | Some('E')) {
                let signed = matches!(self.peek_at(1), Some('+') | Some('-'));
                let digit_pos = if signed { 2 } else { 1 };
                if self.digit_at(digit_pos) {
                    is_float = true;
                    text.push('e');
                    self.bump();
                    if signed {
                        text.push(self.bump().unwrap_or('+'));
                    }
                    while let Some(c) = self.peek() {
                        if c.is_ascii_digit() {
                            text.push(c);
                            self.bump();
                        } else {
                            break;
                        }
                    }
                }
            }
        }
        if self.peek().map_or(false, is_ident_continue) {
            return self.bad_number(st);
        }
        if text.is_empty() || text == "." {
            return self.bad_number(st);
        }
        let span_now = Span::new(st.0, st.1, self.line, self.col);
        let tok = if radix_hex {
            match u64::from_str_radix(&text, 16) {
                Ok(v) if v <= i64::MAX as u64 => Tok::Int(v as i64),
                _ => {
                    self.err(
                        "E_PARSE_NUMBER",
                        "this hexadecimal number is too big for `int`".into(),
                        Some("whole numbers go up to 9223372036854775807 (0x7FFFFFFFFFFFFFFF)".into()),
                        span_now,
                    );
                    Tok::Int(0)
                }
            }
        } else if is_float {
            match text.parse::<f64>() {
                Ok(v) if v.is_finite() => Tok::Float(v),
                _ => {
                    self.err(
                        "E_PARSE_NUMBER",
                        "this number is too large for `float`".into(),
                        Some("use `inf` if you mean infinity".into()),
                        span_now,
                    );
                    Tok::Float(0.0)
                }
            }
        } else {
            match text.parse::<i64>() {
                Ok(v) => Tok::Int(v),
                Err(_) => {
                    self.err(
                        "E_PARSE_NUMBER",
                        "this whole number is too big for `int`".into(),
                        Some("whole numbers go up to 9223372036854775807; write it with a decimal point (like 1e19) to get a float".into()),
                        span_now,
                    );
                    Tok::Float(text.parse::<f64>().unwrap_or(0.0))
                }
            }
        };
        self.token(tok, st)
    }

    fn bad_number(&mut self, st: (u32, u32, usize)) -> Token {
        while let Some(c) = self.peek() {
            if is_ident_continue(c) || c == '.' && self.digit_at(1) {
                self.bump();
            } else {
                break;
            }
        }
        let text = self.src[st.2..self.byte()].to_string();
        let span = Span::new(st.0, st.1, self.line, self.col);
        self.err(
            "E_PARSE_NUMBER",
            format!("`{}` is not a valid number", text),
            Some("names cannot start with a digit; numbers look like 12, 1_000, 3.14, .5, 1e-5 or 0xFF".into()),
            span,
        );
        Token { tok: Tok::Int(0), span, start: st.2, end: self.byte() }
    }

    // ---- strings -----------------------------------------------------------------------------------------

    fn lex_string(&mut self) -> Token {
        let st = self.here();
        let open_span = Span::new(st.0, st.1, st.0, st.1 + 1);
        self.bump(); // opening quote
        let mut parts: Vec<StrTok> = Vec::new();
        let mut cur = String::new();
        loop {
            let c = match self.peek() {
                None | Some('\n') => {
                    // inside `{...}` the enclosing interpolation reports "never closed" instead
                    if self.depth == 0 {
                        self.err(
                        "E_PARSE_STRING",
                        "this text is never closed: the closing `\"` is missing".into(),
                        Some("text must start and end with a double quote on the same line".into()),
                        open_span,
                        );
                    }
                    break;
                }
                Some(c) => c,
            };
            match c {
                '"' => {
                    self.bump();
                    break;
                }
                '\\' => {
                    let esc_st = self.here();
                    self.bump();
                    match self.peek() {
                        Some('n') => {
                            self.bump();
                            cur.push('\n');
                        }
                        Some('t') => {
                            self.bump();
                            cur.push('\t');
                        }
                        Some('r') => {
                            self.bump();
                            cur.push('\r');
                        }
                        Some('"') => {
                            self.bump();
                            cur.push('"');
                        }
                        Some('\\') => {
                            self.bump();
                            cur.push('\\');
                        }
                        Some('{') => {
                            self.bump();
                            cur.push('{');
                        }
                        Some('}') => {
                            self.bump();
                            cur.push('}');
                        }
                        Some(ch) if ch != '\n' => {
                            self.bump();
                            let span = Span::new(esc_st.0, esc_st.1, self.line, self.col);
                            self.err(
                                "E_PARSE_ESCAPE",
                                format!("unknown escape `\\{}` in text", ch),
                                Some("the escapes are \\n \\t \\r \\\" \\\\ \\{ and \\}".into()),
                                span,
                            );
                            cur.push(ch);
                        }
                        _ => {
                            // backslash at the end of the line: the unterminated-string branch reports it
                            cur.push('\\');
                        }
                    }
                }
                '{' => {
                    if self.peek_at(1) == Some('{') {
                        self.bump();
                        self.bump();
                        cur.push('{');
                        continue;
                    }
                    if !cur.is_empty() {
                        parts.push(StrTok::Lit(std::mem::take(&mut cur)));
                    }
                    let open = self.here();
                    self.bump();
                    if self.depth >= MAX_INTERP_DEPTH {
                        let span = Span::new(open.0, open.1, self.line, self.col);
                        self.err(
                            "E_PARSE_INTERP",
                            "text is nested too deeply inside `{}`".into(),
                            None,
                            span,
                        );
                        // consume the rest of the line quietly
                        while let Some(ch) = self.peek() {
                            if ch == '\n' {
                                break;
                            }
                            self.bump();
                        }
                        break;
                    }
                    let diag_mark = self.diags.len();
                    let mut inner = Vec::new();
                    self.depth += 1;
                    let closed = self.tokens(true, &mut inner);
                    self.depth -= 1;
                    if closed {
                        let close = self.here();
                        self.bump(); // `}`
                        inner.push(Token {
                            tok: Tok::Eof,
                            span: Span::new(close.0, close.1, close.0, close.1),
                            start: close.2,
                            end: close.2,
                        });
                        parts.push(StrTok::Interp {
                            tokens: inner,
                            span: Span::new(open.0, open.1, self.line, self.col),
                        });
                    } else {
                        if self.diags.len() == diag_mark {
                            let span = Span::new(open.0, open.1, open.0, open.1 + 1);
                            self.err(
                                "E_PARSE_INTERP",
                                "this `{` in the text is never closed".into(),
                                Some("close it with `}`, or write `{{` for a literal brace".into()),
                                span,
                            );
                        }
                        break;
                    }
                }
                '}' => {
                    if self.peek_at(1) == Some('}') {
                        self.bump();
                        self.bump();
                        cur.push('}');
                    } else {
                        let b = self.here();
                        self.bump();
                        let span = Span::new(b.0, b.1, self.line, self.col);
                        self.err(
                            "E_PARSE_INTERP",
                            "unmatched `}` in text".into(),
                            Some("write `}}` for a literal `}`".into()),
                            span,
                        );
                        cur.push('}');
                    }
                }
                other => {
                    self.bump();
                    cur.push(other);
                }
            }
        }
        if !cur.is_empty() {
            parts.push(StrTok::Lit(cur));
        }
        self.token(Tok::Str(parts), st)
    }
}

fn clock_ns(h: u32, m: u32, s: u32, nanos: u32) -> Option<i64> {
    if h > 23 || m > 59 || s > 59 {
        return None;
    }
    Some(((h as i64 * 60 + m as i64) * 60 + s as i64) * 1_000_000_000 + nanos as i64)
}

fn is_leap(y: i64) -> bool {
    (y % 4 == 0 && y % 100 != 0) || y % 400 == 0
}

fn days_in_month(y: i64, m: u32) -> u32 {
    match m {
        1 | 3 | 5 | 7 | 8 | 10 | 12 => 31,
        4 | 6 | 9 | 11 => 30,
        _ => {
            if is_leap(y) {
                29
            } else {
                28
            }
        }
    }
}

/// Days since 1970-01-01 for a proleptic Gregorian date; `None` when the date does not exist.
pub fn days_from_civil(y: i64, m: u32, d: u32) -> Option<i64> {
    if !(1..=12).contains(&m) || d < 1 || d > days_in_month(y, m) {
        return None;
    }
    let y = if m <= 2 { y - 1 } else { y };
    let era = if y >= 0 { y } else { y - 399 } / 400;
    let yoe = y - era * 400;
    let mp = (m as i64 + 9) % 12;
    let doy = (153 * mp + 2) / 5 + d as i64 - 1;
    let doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    Some(era * 146_097 + doe - 719_468)
}
