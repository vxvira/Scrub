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

/// Re-indent and normalize source text. `Err` carries syntax diagnostics (source is then left alone).
pub fn format_source(source: &str) -> Result<String, Vec<Diagnostic>> {
    fmt::format_source(source)
}
