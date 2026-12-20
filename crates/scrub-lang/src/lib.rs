//! Scrub language front end: lexer, parser, type checker, C++ code generation.
//! Public entry points: `compile`, `diagnose`, `format_source`, `catalog`.

pub mod api;
pub mod ast;
pub mod catalog;
pub mod codegen;
pub mod codegen_tbl;
pub mod fmt;
pub mod lexer;
pub mod parser;
pub mod sema;

pub use api::*;

/// Compile one Scrub program (script or notebook cell) to a C++ translation unit.
pub fn compile(req: &CompileRequest) -> CompileOutput {
    sema::compile(req)
}

/// Parse + type check only (no C++). Fast; used for editor squiggles.
pub fn diagnose(req: &CompileRequest) -> Vec<Diagnostic> {
    sema::diagnose(req)
}

/// Migration aid: take source written before `;` was required and add the missing semicolons.
/// `Err` carries the syntax errors that stop it from being understood.
pub fn add_semicolons(source: &str) -> Result<String, Vec<Diagnostic>> {
    let parsed = parser::parse_with(source, true);
    let errors: Vec<Diagnostic> = parsed.diagnostics.into_iter().filter(|d| d.severity == api::Severity::Error).collect();
    if !errors.is_empty() {
        return Err(errors);
    }
    let mut at = parsed.missing_semis;
    at.sort_unstable();
    at.dedup();
    let mut out = String::with_capacity(source.len() + at.len());
    let mut last = 0;
    for p in at {
        out.push_str(&source[last..p]);
        out.push(';');
        last = p;
    }
    out.push_str(&source[last..]);
    Ok(out)
}

/// Re-indent and normalize source text. `Err` carries syntax diagnostics (source is then left alone).
pub fn format_source(source: &str) -> Result<String, Vec<Diagnostic>> {
    fmt::format_source(source)
}
