//! Parsing of C++ compiler output (clang/gcc `file:L:C: error: msg` and MSVC `file(L,C): error Cxxxx: msg`) and mapping
//! onto Scrub diagnostics through the `#line` directives of the generated code.

use regex::Regex;
use scrub_lang::{Diagnostic, Severity};
use std::sync::OnceLock;

#[derive(Clone, Debug, PartialEq)]
pub struct RawDiag {
    pub file: String,
    pub line: u32,
    pub col: u32,
    /// "error" | "warning" | "note"
    pub kind: String,
    pub message: String,
    /// width of the caret/tilde marker on the following lines (clang), if present
    pub span: u32,
}

fn re_gnu() -> &'static Regex {
    static R: OnceLock<Regex> = OnceLock::new();
    R.get_or_init(|| {
        Regex::new(r"^(?P<file>(?:[A-Za-z]:)?[^:\r\n]+?):(?P<line>\d+):(?P<col>\d+): (?P<kind>fatal error|error|warning|note): (?P<msg>.*?)\s*$").unwrap()
    })
}

fn re_msvc() -> &'static Regex {
    static R: OnceLock<Regex> = OnceLock::new();
    R.get_or_init(|| Regex::new(r"^(?P<file>(?:[A-Za-z]:)?[^\(\r\n]+?)\((?P<line>\d+)(?:,(?P<col>\d+))?\)\s*:\s*(?P<kind>fatal error|error|warning|note)\s+(?P<msg>.*?)\s*$").unwrap())
}

pub fn parse_compiler_output(out: &str) -> Vec<RawDiag> {
    let lines: Vec<&str> = out.lines().collect();
    let mut v = vec![];
    for (i, l) in lines.iter().enumerate() {
        let (caps, msvc) = match re_gnu().captures(l) {
            Some(c) => (c, false),
            None => match re_msvc().captures(l) {
                Some(c) => (c, true),
                None => continue,
            },
        };
        let kind = match &caps["kind"] {
            "fatal error" | "error" => "error",
            k => k,
        }
        .to_string();
        let col: u32 = caps.name("col").and_then(|c| c.as_str().parse().ok()).unwrap_or(1);
        // clang: <message>\n<source line>\n<caret line>
        let mut span = 1;
        if !msvc {
            if let Some(caret) = lines.get(i + 2) {
                let t = caret.trim_end();
                // newer clang prefixes a `   | ` gutter
                let t = t.find('|').map(|p| &t[p + 1..]).unwrap_or(t);
                if t.trim_start().starts_with('^') {
                    span = t.chars().filter(|c| *c == '^' || *c == '~').count().max(1) as u32;
                }
            }
        }
        v.push(RawDiag {
            file: caps["file"].trim().to_string(),
            line: caps["line"].parse().unwrap_or(1),
            col,
            kind,
            message: caps["msg"].to_string(),
            span,
        });
    }
    v
}

fn base(p: &str) -> String {
    p.rsplit(['/', '\\']).next().unwrap_or(p).to_ascii_lowercase()
}

/// 1-based byte column -> 1-based UTF-16 column on `line_text`.
pub fn byte_col_to_utf16(line_text: &str, byte_col: u32) -> u32 {
    let target = (byte_col.max(1) - 1) as usize;
    let mut units = 0u32;
    let mut bytes = 0usize;
    for ch in line_text.chars() {
        if bytes >= target {
            break;
        }
        bytes += ch.len_utf8();
        units += ch.len_utf16() as u32;
    }
    units + 1
}

pub struct Mapped {
    pub diagnostics: Vec<Diagnostic>,
    /// true when the compiler reported errors none of which point into the user's file
    pub internal: bool,
}

/// `scrub_name` is the file name that appears in the `#line` directives; `source` the Scrub text (for column math).
pub fn map_diagnostics(raw: &[RawDiag], scrub_name: &str, source: &str) -> Mapped {
    let want = base(scrub_name);
    let src_lines: Vec<&str> = source.lines().collect();
    let mut out: Vec<Diagnostic> = vec![];
    let mut first_unmapped: Option<&RawDiag> = None;
    let mut any_error_unmapped = false;
    for d in raw {
        let mine = base(&d.file) == want;
        if !mine {
            if d.kind == "error" {
                any_error_unmapped = true;
                first_unmapped.get_or_insert(d);
            }
            continue;
        }
        let text = src_lines.get(d.line.saturating_sub(1) as usize).copied().unwrap_or("");
        let col = byte_col_to_utf16(text, d.col);
        let end_col = byte_col_to_utf16(text, d.col + d.span).max(col + 1);
        if d.kind == "note" {
            if let Some(last) = out.last_mut() {
                let h = last.hint.take().map(|h| format!("{h}; {}", d.message)).unwrap_or_else(|| d.message.clone());
                last.hint = Some(h);
            }
            continue;
        }
        let sev = if d.kind == "error" { Severity::Error } else { Severity::Warning };
        out.push(Diagnostic {
            line: d.line,
            col,
            end_line: d.line,
            end_col,
            severity: sev,
            code: if sev == Severity::Error { "E_CPP".into() } else { "W_CPP".into() },
            message: d.message.clone(),
            hint: None,
        });
    }
    let has_error = out.iter().any(|d| d.severity == Severity::Error);
    let internal = !has_error && any_error_unmapped;
    if internal {
        let m = first_unmapped.map(|d| d.message.clone()).unwrap_or_default();
        out.push(Diagnostic {
            line: 1,
            col: 1,
            end_line: 1,
            end_col: 2,
            severity: Severity::Error,
            code: "E_CPP_INTERNAL".into(),
            message: format!("the generated C++ did not compile: {m} (full compiler output is in the Output panel)"),
            hint: Some("this is a Scrub compiler bug, please report it with the program".into()),
        });
    }
    Mapped { diagnostics: out, internal }
}

/// A failed compile with nothing parseable (linker error, compiler crash, missing include dir...).
pub fn generic_failure(output: &str, exit_code: Option<i32>) -> Diagnostic {
    let first = output.lines().map(|l| l.trim()).find(|l| !l.is_empty()).unwrap_or("compiler produced no output");
    Diagnostic {
        line: 1,
        col: 1,
        end_line: 1,
        end_col: 2,
        severity: Severity::Error,
        code: "E_CPP_INTERNAL".into(),
        message: format!("the C++ build failed (exit {}): {}", exit_code.map(|c| c.to_string()).unwrap_or_else(|| "?".into()), first.chars().take(300).collect::<String>()),
        hint: Some("full compiler output is in the Output panel".into()),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const CLANG: &str = "\
C:\\proj\\demo.scrub:12:9: error: use of undeclared identifier 'clsoe'
   12 |     x = clsoe + 1;
      |         ^~~~~
C:\\proj\\demo.scrub:3:1: note: did you mean 'close'?
In file included from <built-in>:1:
C:/rt/include/scrub/core.hpp:55:3: error: unknown type name 'Foo'
";

    #[test]
    fn parses_clang_output() {
        let r = parse_compiler_output(CLANG);
        assert_eq!(r.len(), 3);
        assert_eq!(r[0].file, "C:\\proj\\demo.scrub");
        assert_eq!((r[0].line, r[0].col, r[0].span), (12, 9, 5));
        assert_eq!(r[1].kind, "note");
        assert_eq!(r[2].file, "C:/rt/include/scrub/core.hpp");
    }

    #[test]
    fn maps_to_scrub_file_and_attaches_notes() {
        let r = parse_compiler_output(CLANG);
        let src = "a\nb\nc\nd\ne\nf\ng\nh\ni\nj\nk\n    x = clsoe + 1;\n";
        let m = map_diagnostics(&r, "demo.scrub", src);
        assert!(!m.internal);
        assert_eq!(m.diagnostics.len(), 1);
        let d = &m.diagnostics[0];
        assert_eq!((d.line, d.col, d.end_col), (12, 9, 14));
        assert_eq!(d.severity, Severity::Error);
        assert_eq!(d.hint.as_deref(), Some("did you mean 'close'?"));
    }

    #[test]
    fn unmapped_errors_become_one_generic_error() {
        let out = "C:/rt/include/scrub/core.hpp:55:3: error: unknown type name 'Foo'\nC:/rt/include/scrub/core.hpp:60:3: error: other\n";
        let r = parse_compiler_output(out);
        let m = map_diagnostics(&r, "demo.scrub", "x\n");
        assert!(m.internal);
        assert_eq!(m.diagnostics.len(), 1);
        assert_eq!(m.diagnostics[0].code, "E_CPP_INTERNAL");
        assert!(m.diagnostics[0].message.contains("unknown type name"));
        let g = generic_failure("lld: error: undefined symbol: foo\n", Some(1));
        assert!(g.message.contains("undefined symbol"));
    }

    #[test]
    fn parses_msvc_output() {
        let r = parse_compiler_output("demo.scrub(7,3): error C2065: 'x': undeclared identifier\nother.cpp(2): warning C4100: unused\n");
        assert_eq!(r.len(), 2);
        assert_eq!((r[0].line, r[0].col, r[0].kind.as_str()), (7, 3, "error"));
        assert_eq!(r[1].col, 1);
        let m = map_diagnostics(&r, "demo.scrub", "1\n2\n3\n4\n5\n6\n  x\n");
        assert_eq!(m.diagnostics.len(), 1);
    }

    #[test]
    fn utf16_columns() {
        // "é" is 2 bytes in UTF-8, 1 unit in UTF-16; emoji is 4 bytes / 2 units
        assert_eq!(byte_col_to_utf16("é = x", 6), 5);
        assert_eq!(byte_col_to_utf16("\u{1F600}x", 5), 3);
        assert_eq!(byte_col_to_utf16("abc", 2), 2);
    }
}
