//! Embeds stdlib/math/*.toml so the compiler works without files next to the executable.
use std::{env, fs, path::PathBuf};

fn main() {
    let manifest = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let dir = manifest.join("..").join("..").join("stdlib").join("math");
    println!("cargo:rerun-if-changed={}", dir.display());
    let mut files: Vec<PathBuf> = Vec::new();
    if let Ok(rd) = fs::read_dir(&dir) {
        for e in rd.flatten() {
            let p = e.path();
            if p.extension().map(|x| x == "toml").unwrap_or(false) {
                println!("cargo:rerun-if-changed={}", p.display());
                files.push(p);
            }
        }
    }
    files.sort();
    let mut out = String::from("pub static CATALOG_FILES: &[(&str, &str)] = &[\n");
    for p in files {
        let canon = fs::canonicalize(&p).unwrap_or(p.clone());
        let mut s = canon.display().to_string();
        if let Some(rest) = s.strip_prefix(r"\\?\") { s = rest.to_string(); }
        out.push_str(&format!("    ({:?}, include_str!({:?})),\n", p.file_name().unwrap().to_string_lossy(), s));
    }
    out.push_str("];\n");
    fs::write(PathBuf::from(env::var("OUT_DIR").unwrap()).join("catalog_embed.rs"), out).unwrap();
}
