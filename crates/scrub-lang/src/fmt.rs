//! Source formatter. Token-based and conservative:
//! - re-indents by block depth (4 spaces; `otherwise` and `end` outdent, continuation lines get one more level)
//! - strips trailing whitespace, normalizes `\r\n`, keeps at most one blank line in a row, ends with a newline
//! - inside a line only collapses runs of blanks between tokens to one space and removes blanks before `,`
//!   and just inside `(` `)`; never touches comments or text
//! - source with syntax errors is returned as `Err(diagnostics)` and left alone by the caller.
//!
//! Idempotent: formatting the output again gives the same text.

use crate::api::{Diagnostic, Severity};
use crate::lexer::{self, Comment, Tok, Token};
use crate::parser;

const INDENT: &str = "    ";

pub fn format_source(source: &str) -> Result<String, Vec<Diagnostic>> {
    let src = source.replace("\r\n", "\n");
    let parsed = parser::parse(&src);
    let errors: Vec<Diagnostic> = parsed.diagnostics.into_iter().filter(|d| d.severity == Severity::Error).collect();
    if !errors.is_empty() {
        return Err(errors);
    }
    let lx = lexer::lex(&src);
    Ok(render(&src, &lx.tokens, &lx.comments))
}

struct StmtInfo {
    closes: bool,
    opens: bool,
}

fn word<'a>(t: &'a Token) -> Option<&'a str> {
    match &t.tok {
        Tok::Word(w) => Some(w.as_str()),
        _ => None,
    }
}

fn analyze(tokens: &[Token], from: usize, to: usize) -> StmtInfo {
    let first = word(&tokens[from]).unwrap_or("");
    let has_then = tokens[from..to].iter().any(|t| word(t) == Some("then"));
    let has_branch = tokens[from..to]
        .iter()
        .enumerate()
        .any(|(k, t)| word(t) == Some("branch") && (k == 0 || !matches!(tokens[from + k - 1].tok, Tok::Dot)));
    match first {
        "end" => StmtInfo { closes: true, opens: false },
        "otherwise" => StmtInfo { closes: true, opens: true },
        "over" | "walk" | "repeat" | "while" | "for" | "define" | "chart" => StmtInfo { closes: false, opens: true },
        "when" => StmtInfo { closes: false, opens: !has_then || has_branch },
        _ => StmtInfo { closes: false, opens: has_branch },
    }
}

fn render(src: &str, tokens: &[Token], comments: &[Comment]) -> String {
    let nlines = src.matches('\n').count() + 1;

    // statement structure
    let mut stmt_start = vec![false; tokens.len()];
    let mut info: Vec<Option<StmtInfo>> = (0..tokens.len()).map(|_| None).collect();
    let mut at_start = true;
    let mut i = 0;
    while i < tokens.len() {
        match tokens[i].tok {
            Tok::Newline => {
                at_start = true;
                i += 1;
            }
            Tok::Eof => break,
            _ => {
                if at_start {
                    stmt_start[i] = true;
                    let mut j = i;
                    while j < tokens.len() && !matches!(tokens[j].tok, Tok::Newline | Tok::Eof) {
                        j += 1;
                    }
                    info[i] = Some(analyze(tokens, i, j));
                    at_start = false;
                    i = j;
                } else {
                    i += 1;
                }
            }
        }
    }

    // tokens and comments per physical line
    let mut by_line: Vec<Vec<usize>> = vec![Vec::new(); nlines + 1];
    for (k, t) in tokens.iter().enumerate() {
        if matches!(t.tok, Tok::Newline | Tok::Eof) {
            continue;
        }
        let l = (t.span.line as usize).saturating_sub(1);
        if l < by_line.len() {
            by_line[l].push(k);
        }
    }
    let mut comment_of: Vec<Option<usize>> = vec![None; nlines + 1];
    for (k, c) in comments.iter().enumerate() {
        let l = (c.line as usize).saturating_sub(1);
        if l < comment_of.len() {
            comment_of[l] = Some(k);
        }
    }
    // first token on any later line, for comment-only lines
    let mut next_tok: Vec<Option<usize>> = vec![None; nlines + 1];
    let mut nxt: Option<usize> = None;
    for l in (0..nlines).rev() {
        next_tok[l] = nxt;
        if let Some(&first) = by_line[l].first() {
            nxt = Some(first);
        }
    }

    let mut out: Vec<String> = Vec::new();
    let mut pending_blank = false;
    let mut depth: usize = 0;
    let mut stmt_depth: usize = 0;

    for l in 0..nlines {
        let toks = &by_line[l];
        let comment = comment_of[l].map(|k| &comments[k]);
        if toks.is_empty() && comment.is_none() {
            if !out.is_empty() {
                pending_blank = true;
            }
            continue;
        }
        let mut line = String::new();
        if toks.is_empty() {
            // comment-only line: sits at the depth of the code around it
            let in_continuation = next_tok[l].map_or(false, |n| !stmt_start[n]);
            let level = if in_continuation { stmt_depth + 1 } else { depth };
            push_indent(&mut line, level);
        } else {
            let first = toks[0];
            let level = if stmt_start[first] {
                let (closes, opens) = info[first].as_ref().map_or((false, false), |s| (s.closes, s.opens));
                let line_depth = if closes { depth.saturating_sub(1) } else { depth };
                depth = line_depth + usize::from(opens);
                stmt_depth = line_depth;
                line_depth
            } else if matches!(tokens[first].tok, Tok::RParen | Tok::RBracket) {
                stmt_depth
            } else {
                stmt_depth + 1
            };
            push_indent(&mut line, level);
            for (k, &ti) in toks.iter().enumerate() {
                let t = &tokens[ti];
                if k > 0 {
                    let prev = &tokens[toks[k - 1]];
                    let gap = &src[prev.end..t.start];
                    if !gap.is_empty() {
                        let tight = matches!(t.tok, Tok::Comma | Tok::RParen | Tok::Semi) || matches!(prev.tok, Tok::LParen);
                        if !tight {
                            line.push(' ');
                        }
                    }
                }
                line.push_str(&src[t.start..t.end]);
            }
        }
        if let Some(c) = comment {
            if let Some(&last) = toks.last() {
                let gap = &src[tokens[last].end..c.start];
                if !gap.is_empty() && gap.chars().all(|ch| ch == ' ') {
                    line.push_str(gap);
                } else {
                    line.push(' ');
                }
            }
            line.push_str(src[c.start..c.end].trim_end());
        }
        let trimmed_len = line.trim_end().len();
        line.truncate(trimmed_len);
        if pending_blank {
            out.push(String::new());
            pending_blank = false;
        }
        out.push(line);
    }

    if out.is_empty() {
        return String::new();
    }
    let mut text = out.join("\n");
    text.push('\n');
    text
}

fn push_indent(s: &mut String, level: usize) {
    for _ in 0..level {
        s.push_str(INDENT);
    }
}
