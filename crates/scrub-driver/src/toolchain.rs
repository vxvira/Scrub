//! C++ toolchain detection, per-compiler flag builders and the managed Zig install (FORMATS 12, task section 2).

use crate::config::{Config, Optimize};
use crate::proc;
use crate::util::{find_in_path, nonce, path_str};
use serde_json::{Value as Json, json};
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::sync::Mutex;
use std::time::Duration;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Zig,
    Clang,
    Gcc,
    Msvc,
}

impl Kind {
    pub fn as_str(&self) -> &'static str {
        match self {
            Kind::Zig => "zig",
            Kind::Clang => "clang",
            Kind::Gcc => "gcc",
            Kind::Msvc => "msvc",
        }
    }
}

#[derive(Clone, Debug)]
pub struct Toolchain {
    pub kind: Kind,
    pub path: PathBuf,
    pub version: String,
    /// where it came from: config | env | managed | path | vswhere
    pub source: String,
    /// MSVC only: vcvars64.bat used to set up the environment
    pub vcvars: Option<PathBuf>,
}

impl Toolchain {
    /// Identity used in compile-cache keys: same compiler family + version => same object code.
    pub fn id(&self) -> String {
        format!("{}-{}", self.kind.as_str(), self.version)
    }

    pub fn to_json(&self) -> Json {
        json!({"kind": self.kind.as_str(), "path": path_str(&self.path), "version": self.version, "source": self.source})
    }
}

pub fn managed_dir(cache: &Path, zig_version: &str) -> PathBuf {
    cache.join("toolchain").join(format!("zig-{zig_version}"))
}

pub fn zig_exe_name() -> &'static str {
    if cfg!(windows) { "zig.exe" } else { "zig" }
}

fn probe_version(kind: Kind, path: &Path) -> Option<String> {
    let mut c = Command::new(path);
    match kind {
        Kind::Zig => {
            c.arg("version");
        }
        Kind::Clang | Kind::Gcc => {
            c.arg("--version");
        }
        Kind::Msvc => return None,
    }
    let r = proc::quick(c, Duration::from_secs(20))?;
    if r.status.is_none_or(|s| !s.success()) {
        return None;
    }
    let first = r.stdout.lines().next()?.trim().to_string();
    if first.is_empty() {
        return None;
    }
    Some(match kind {
        Kind::Zig => first,
        _ => {
            // "clang version 18.1.8 (...)", "g++ (GCC) 13.2.0" -> take the first token that starts like a version
            first
                .split_whitespace()
                .find(|t| t.chars().next().is_some_and(|c| c.is_ascii_digit()) && t.contains('.'))
                .unwrap_or(&first)
                .to_string()
        }
    })
}

fn kind_of_path(p: &Path) -> Kind {
    let stem = p.file_stem().map(|s| s.to_string_lossy().to_ascii_lowercase()).unwrap_or_default();
    if stem.contains("zig") {
        Kind::Zig
    } else if stem.contains("clang") {
        Kind::Clang
    } else if stem == "cl" {
        Kind::Msvc
    } else {
        Kind::Gcc
    }
}

fn make(kind: Kind, path: PathBuf, source: &str) -> Option<Toolchain> {
    let version = probe_version(kind, &path)?;
    Some(Toolchain { kind, path, version, source: source.into(), vcvars: None })
}

/// Visual Studio via vswhere (best effort; Windows only).
fn detect_msvc() -> Option<Toolchain> {
    if !cfg!(windows) {
        return None;
    }
    let pf = std::env::var_os("ProgramFiles(x86)").or_else(|| std::env::var_os("ProgramFiles"))?;
    let vswhere = PathBuf::from(pf).join("Microsoft Visual Studio").join("Installer").join("vswhere.exe");
    if !vswhere.is_file() {
        return None;
    }
    let mut c = Command::new(&vswhere);
    c.args(["-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath"]);
    let r = proc::quick(c, Duration::from_secs(20))?;
    let inst = r.stdout.lines().next()?.trim().to_string();
    if inst.is_empty() {
        return None;
    }
    let vcvars = PathBuf::from(&inst).join("VC").join("Auxiliary").join("Build").join("vcvars64.bat");
    if !vcvars.is_file() {
        return None;
    }
    let mut c = Command::new(&vswhere);
    c.args(["-latest", "-products", "*", "-property", "installationVersion"]);
    let version = proc::quick(c, Duration::from_secs(20)).and_then(|r| r.stdout.lines().next().map(|s| s.trim().to_string())).unwrap_or_default();
    Some(Toolchain { kind: Kind::Msvc, path: PathBuf::from("cl.exe"), version, source: "vswhere".into(), vcvars: Some(vcvars) })
}

fn resolve_named(name: &str, cache: &Path, cfg: &Config, source: &str) -> Option<Toolchain> {
    match name.to_ascii_lowercase().as_str() {
        "auto" | "" => None,
        "zig" => managed(cache, cfg).or_else(|| find_in_path("zig").and_then(|p| make(Kind::Zig, p, "path"))),
        "clang" => find_in_path("clang++").and_then(|p| make(Kind::Clang, p, source)),
        "gcc" | "g++" => find_in_path("g++").and_then(|p| make(Kind::Gcc, p, source)),
        "msvc" | "cl" => detect_msvc(),
        _ => {
            let p = PathBuf::from(name);
            let p = if p.components().count() > 1 { p } else { find_in_path(name)? };
            if !p.is_file() {
                return None;
            }
            let kind = kind_of_path(&p);
            if kind == Kind::Msvc {
                return detect_msvc();
            }
            make(kind, p, source)
        }
    }
}

fn managed(cache: &Path, cfg: &Config) -> Option<Toolchain> {
    let exe = managed_dir(cache, &cfg.toolchain.zig_version).join(zig_exe_name());
    if exe.is_file() { make(Kind::Zig, exe, "managed") } else { None }
}

static DETECT_CACHE: Mutex<Option<(String, Option<Toolchain>)>> = Mutex::new(None);

/// Detection order: config `[toolchain] cxx`, env SCRUB_CXX, managed zig, zig on PATH, clang++, g++, MSVC.
/// Results are memoized per (config, env, managed-dir) so `serve` does not re-probe on every request; the memo is
/// dropped by `forget()` after an install.
pub fn detect(cfg: &Config) -> Option<Toolchain> {
    let cache = cfg.cache_dir();
    let key = format!("{}|{}|{}|{}", cfg.toolchain.cxx, std::env::var("SCRUB_CXX").unwrap_or_default(), cfg.toolchain.zig_version, cache.display());
    if let Some((k, t)) = DETECT_CACHE.lock().unwrap().as_ref() {
        if *k == key {
            return t.clone();
        }
    }
    let t = detect_uncached(cfg, &cache);
    // only memoize positive results: a miss may be fixed by an install or PATH change
    if t.is_some() {
        *DETECT_CACHE.lock().unwrap() = Some((key, t.clone()));
    }
    t
}

pub fn forget() {
    *DETECT_CACHE.lock().unwrap() = None;
}

fn detect_uncached(cfg: &Config, cache: &Path) -> Option<Toolchain> {
    if let Some(t) = resolve_named(&cfg.toolchain.cxx, cache, cfg, "config") {
        return Some(t);
    }
    if let Ok(env) = std::env::var("SCRUB_CXX") {
        if !env.trim().is_empty() {
            if let Some(t) = resolve_named(env.trim(), cache, cfg, "env") {
                return Some(t);
            }
        }
    }
    managed(cache, cfg)
        .or_else(|| find_in_path("zig").and_then(|p| make(Kind::Zig, p, "path")))
        .or_else(|| find_in_path("clang++").and_then(|p| make(Kind::Clang, p, "path")))
        .or_else(|| find_in_path("g++").and_then(|p| make(Kind::Gcc, p, "path")))
        .or_else(detect_msvc)
}

/// Every compiler found, in preference order (for `toolchain.status`).
pub fn candidates(cfg: &Config) -> Vec<Toolchain> {
    let cache = cfg.cache_dir();
    let mut v: Vec<Toolchain> = vec![];
    let mut push = |t: Option<Toolchain>| {
        if let Some(t) = t {
            if !v.iter().any(|x| x.path == t.path) {
                v.push(t);
            }
        }
    };
    push(resolve_named(&cfg.toolchain.cxx, &cache, cfg, "config"));
    if let Ok(env) = std::env::var("SCRUB_CXX") {
        push(resolve_named(env.trim(), &cache, cfg, "env"));
    }
    push(managed(&cache, cfg));
    push(find_in_path("zig").and_then(|p| make(Kind::Zig, p, "path")));
    push(find_in_path("clang++").and_then(|p| make(Kind::Clang, p, "path")));
    push(find_in_path("g++").and_then(|p| make(Kind::Gcc, p, "path")));
    push(detect_msvc());
    v
}

// ---------------------------------------------------------------------------------------------------------------
// flags

pub struct BuildOpts {
    pub optimize: Optimize,
    pub debug: bool,
}

/// Flags independent of file paths: this list goes into the compile-cache key.
pub fn stable_flags(tc: &Toolchain, o: &BuildOpts, link_flags: &[String]) -> Vec<String> {
    let mut f: Vec<String> = vec![];
    let dbg = format!("SCRUB_DEBUG_BUILD={}", o.debug as i32);
    if tc.kind == Kind::Msvc {
        f.extend(["/nologo", "/std:c++20", "/EHsc", "/W0", "/permissive-", "/utf-8"].map(String::from));
        f.push(match o.optimize {
            Optimize::Fast => "/O1".into(),
            Optimize::Max => "/O2".into(),
        });
        f.push(format!("/D{dbg}"));
        for l in link_flags {
            f.push(l.clone());
        }
        return f;
    }
    f.push("-std=c++20".into());
    match o.optimize {
        Optimize::Fast => f.push("-O1".into()),
        Optimize::Max => {
            f.push("-O3".into());
            f.push("-march=native".into());
        }
    }
    // warnings in generated code only ever point at user lines through #line: never useful
    f.push("-w".into());
    f.push("-fno-color-diagnostics".into());
    f.push(format!("-D{dbg}"));
    for l in link_flags {
        f.push(l.clone());
    }
    f
}

/// Full command line: `compiler [c++] <stable flags> -I<include> <cpp> -o <exe>`.
pub fn compile_command(tc: &Toolchain, cpp: &Path, exe: &Path, include: &Path, o: &BuildOpts, link_flags: &[String]) -> Command {
    let flags = stable_flags(tc, o, link_flags);
    match tc.kind {
        Kind::Msvc => {
            let obj = exe.with_extension("obj");
            let flag_str: Vec<String> = flags
                .iter()
                .map(|f| {
                    // -lws2_32 style flags from the compiler become import libraries
                    if let Some(lib) = f.strip_prefix("-l") { format!("{lib}.lib") } else { f.clone() }
                })
                .collect();
            let line = format!(
                "\"{}\" >nul && cl {} /I\"{}\" /Fo\"{}\" /Fe\"{}\" \"{}\"",
                tc.vcvars.as_ref().map(|p| path_str(p)).unwrap_or_default(),
                flag_str.join(" "),
                include.display(),
                obj.display(),
                exe.display(),
                cpp.display()
            );
            let mut c = Command::new("cmd");
            c.arg("/d").arg("/s").arg("/c").arg(format!("\"{line}\""));
            c
        }
        _ => {
            let mut c = Command::new(&tc.path);
            if tc.kind == Kind::Zig {
                c.arg("c++");
            }
            // compile + link in one go; link flags come last for static-library ordering
            let (link, rest): (Vec<_>, Vec<_>) = flags.into_iter().partition(|f| f.starts_with("-l") || f.starts_with("-Wl,"));
            c.args(&rest);
            c.arg(format!("-I{}", include.display()));
            c.arg(cpp);
            c.arg("-o").arg(exe);
            c.args(&link);
            c
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// managed zig install

#[derive(Clone, Debug)]
pub struct ZigArtifact {
    pub url: String,
    pub sha256: String,
    pub size: u64,
}

pub fn host_target() -> Option<&'static str> {
    Some(match (std::env::consts::ARCH, std::env::consts::OS) {
        ("x86_64", "windows") => "x86_64-windows",
        ("aarch64", "windows") => "aarch64-windows",
        ("x86_64", "macos") => "x86_64-macos",
        ("aarch64", "macos") => "aarch64-macos",
        ("x86_64", "linux") => "x86_64-linux",
        ("aarch64", "linux") => "aarch64-linux",
        _ => return None,
    })
}

/// Pick the artifact for `target` out of ziglang.org/download/index.json (pure: unit tested with a fixture).
pub fn artifact_from_index(index: &Json, version: &str, target: &str) -> Result<ZigArtifact, String> {
    let e = index
        .get(version)
        .ok_or_else(|| format!("zig {version} is not listed in the download index"))?
        .get(target)
        .ok_or_else(|| format!("zig {version} has no build for {target}"))?;
    let url = e.get("tarball").and_then(|v| v.as_str()).ok_or("index entry without tarball")?.to_string();
    let sha256 = e.get("shasum").and_then(|v| v.as_str()).ok_or("index entry without shasum")?.to_ascii_lowercase();
    let size = e.get("size").and_then(|v| v.as_str().and_then(|s| s.parse().ok()).or_else(|| v.as_u64())).unwrap_or(0);
    Ok(ZigArtifact { url, sha256, size })
}

const INDEX_URL: &str = "https://ziglang.org/download/index.json";

fn agent() -> ureq::Agent {
    // rustls with the ring provider (no aws-lc / cmake); installing twice is harmless
    let _ = rustls::crypto::ring::default_provider().install_default();
    ureq::Agent::config_builder()
        .timeout_connect(Some(Duration::from_secs(20)))
        .timeout_recv_body(Some(Duration::from_secs(120)))
        .build()
        .into()
}

pub type Progress<'a> = &'a mut dyn FnMut(&str, u64, Option<u64>);

static INSTALL_LOCK: Mutex<()> = Mutex::new(());

/// Download, verify and unpack the pinned zig into `<cache>/toolchain/zig-<version>/`. Idempotent and atomic: the final
/// directory appears by rename only once the build is complete and answered `zig version`.
pub fn install_zig(cache: &Path, version: &str, progress: Progress) -> Result<PathBuf, String> {
    let _g = INSTALL_LOCK.lock().unwrap();
    let final_dir = managed_dir(cache, version);
    let exe = final_dir.join(zig_exe_name());
    if exe.is_file() {
        return Ok(exe);
    }
    let target = host_target().ok_or("no managed zig build for this platform")?;
    let tc_dir = cache.join("toolchain");
    std::fs::create_dir_all(&tc_dir).map_err(|e| e.to_string())?;
    let ag = agent();
    let index: Json = ag
        .get(INDEX_URL)
        .call()
        .map_err(|e| format!("cannot fetch {INDEX_URL}: {e}"))?
        .body_mut()
        .read_json()
        .map_err(|e| format!("bad zig download index: {e}"))?;
    let art = artifact_from_index(&index, version, target)?;
    let ext = if art.url.ends_with(".zip") { "zip" } else { "tar.xz" };
    let part = tc_dir.join(format!(".download-{version}-{}.{ext}", nonce()));
    let result = (|| -> Result<PathBuf, String> {
        // ---- download (streams to disk, hashing as it goes)
        let mut resp = ag.get(&art.url).call().map_err(|e| format!("download failed: {e}"))?;
        let total = resp.body().content_length().or(if art.size > 0 { Some(art.size) } else { None });
        let mut reader = resp.body_mut().as_reader();
        let mut file = std::fs::File::create(&part).map_err(|e| e.to_string())?;
        let mut hasher = <sha2::Sha256 as sha2::Digest>::new();
        let mut buf = vec![0u8; 256 * 1024];
        let mut done = 0u64;
        let mut last = std::time::Instant::now();
        progress("download", 0, total);
        loop {
            let n = reader.read(&mut buf).map_err(|e| format!("download interrupted: {e}"))?;
            if n == 0 {
                break;
            }
            sha2::Digest::update(&mut hasher, &buf[..n]);
            file.write_all(&buf[..n]).map_err(|e| e.to_string())?;
            done += n as u64;
            if last.elapsed() >= Duration::from_millis(250) {
                last = std::time::Instant::now();
                progress("download", done, total);
            }
        }
        file.flush().map_err(|e| e.to_string())?;
        drop(file);
        progress("download", done, total.or(Some(done)));
        // ---- verify
        progress("verify", 0, Some(done));
        let digest = sha2::Digest::finalize(hasher);
        let hex: String = digest.iter().map(|b| format!("{b:02x}")).collect();
        if hex != art.sha256 {
            return Err(format!("sha256 mismatch for {}: expected {}, got {hex}", art.url, art.sha256));
        }
        progress("verify", done, Some(done));
        // ---- extract into a temp dir next to the final one, then rename
        let tmp = tc_dir.join(format!(".extract-{version}-{}", nonce()));
        std::fs::create_dir_all(&tmp).map_err(|e| e.to_string())?;
        let ex = extract(&part, ext == "zip", &tmp, progress);
        let inner = ex.and_then(|_| {
            // archives hold one top-level directory zig-<target>-<version>/
            let mut dirs = std::fs::read_dir(&tmp).map_err(|e| e.to_string())?.flatten().filter(|e| e.path().is_dir());
            dirs.next().map(|e| e.path()).ok_or_else(|| "archive was empty".to_string())
        });
        let inner = match inner {
            Ok(i) => i,
            Err(e) => {
                let _ = std::fs::remove_dir_all(&tmp);
                return Err(e);
            }
        };
        if !inner.join(zig_exe_name()).is_file() {
            let _ = std::fs::remove_dir_all(&tmp);
            return Err("archive does not contain the zig executable".into());
        }
        if final_dir.exists() {
            let _ = std::fs::remove_dir_all(&final_dir); // a broken earlier attempt
        }
        std::fs::rename(&inner, &final_dir).map_err(|e| format!("cannot publish toolchain: {e}"))?;
        let _ = std::fs::remove_dir_all(&tmp);
        // sanity: it must run
        let got = probe_version(Kind::Zig, &exe).ok_or("installed zig does not run")?;
        if got != version {
            return Err(format!("installed zig reports version {got}, expected {version}"));
        }
        Ok(exe.clone())
    })();
    let _ = std::fs::remove_file(&part);
    forget();
    result
}

fn extract(archive: &Path, is_zip: bool, dest: &Path, progress: Progress) -> Result<(), String> {
    if is_zip {
        let f = std::fs::File::open(archive).map_err(|e| e.to_string())?;
        let mut z = zip::ZipArchive::new(std::io::BufReader::new(f)).map_err(|e| format!("bad zip: {e}"))?;
        let total = z.len() as u64;
        let mut last = std::time::Instant::now();
        progress("extract", 0, Some(total));
        for i in 0..z.len() {
            let mut e = z.by_index(i).map_err(|e| e.to_string())?;
            let Some(rel) = e.enclosed_name() else { continue };
            let out = dest.join(rel);
            if e.is_dir() {
                std::fs::create_dir_all(&out).map_err(|e| e.to_string())?;
            } else {
                if let Some(p) = out.parent() {
                    std::fs::create_dir_all(p).map_err(|e| e.to_string())?;
                }
                let mut o = std::fs::File::create(&out).map_err(|e| format!("{}: {e}", out.display()))?;
                std::io::copy(&mut e, &mut o).map_err(|e| e.to_string())?;
            }
            if last.elapsed() >= Duration::from_millis(250) {
                last = std::time::Instant::now();
                progress("extract", i as u64, Some(total));
            }
        }
        progress("extract", total, Some(total));
        Ok(())
    } else {
        extract_tar_xz(archive, dest, progress)
    }
}

/// xz -> tar without ever holding the decompressed archive: the decoder thread feeds a bounded channel that the tar
/// reader drains.
pub fn extract_tar_xz(archive: &Path, dest: &Path, progress: Progress) -> Result<(), String> {
    struct ChanWriter(crossbeam_channel::Sender<Vec<u8>>);
    impl Write for ChanWriter {
        fn write(&mut self, b: &[u8]) -> std::io::Result<usize> {
            self.0.send(b.to_vec()).map_err(|_| std::io::Error::new(std::io::ErrorKind::BrokenPipe, "reader gone"))?;
            Ok(b.len())
        }
        fn flush(&mut self) -> std::io::Result<()> {
            Ok(())
        }
    }
    struct ChanReader {
        rx: crossbeam_channel::Receiver<Vec<u8>>,
        cur: Vec<u8>,
        pos: usize,
    }
    impl Read for ChanReader {
        fn read(&mut self, out: &mut [u8]) -> std::io::Result<usize> {
            while self.pos >= self.cur.len() {
                match self.rx.recv() {
                    Ok(v) => {
                        self.cur = v;
                        self.pos = 0;
                    }
                    Err(_) => return Ok(0),
                }
            }
            let n = (self.cur.len() - self.pos).min(out.len());
            out[..n].copy_from_slice(&self.cur[self.pos..self.pos + n]);
            self.pos += n;
            Ok(n)
        }
    }
    let (tx, rx) = crossbeam_channel::bounded::<Vec<u8>>(16);
    let src = archive.to_path_buf();
    let dec = std::thread::spawn(move || -> Result<(), String> {
        let f = std::fs::File::open(&src).map_err(|e| e.to_string())?;
        let mut br = std::io::BufReader::new(f);
        lzma_rs::xz_decompress(&mut br, &mut ChanWriter(tx)).map_err(|e| format!("xz decode failed: {e:?}"))
    });
    let mut ar = tar::Archive::new(ChanReader { rx, cur: vec![], pos: 0 });
    ar.set_preserve_permissions(true);
    let mut n = 0u64;
    let mut last = std::time::Instant::now();
    progress("extract", 0, None);
    let entries = ar.entries().map_err(|e| e.to_string())?;
    for e in entries {
        let mut e = e.map_err(|e| e.to_string())?;
        e.unpack_in(dest).map_err(|e| format!("extract: {e}"))?;
        n += 1;
        if last.elapsed() >= Duration::from_millis(250) {
            last = std::time::Instant::now();
            progress("extract", n, None);
        }
    }
    drop(ar);
    dec.join().map_err(|_| "decoder thread panicked".to_string())??;
    progress("extract", n, Some(n));
    Ok(())
}

pub fn status_json(cfg: &Config) -> Json {
    let cands = candidates(cfg);
    let sel = detect(cfg);
    let cache = cfg.cache_dir();
    let managed_installed = managed_dir(&cache, &cfg.toolchain.zig_version).join(zig_exe_name()).is_file();
    json!({
        "kind": sel.as_ref().map(|t| t.kind.as_str()),
        "path": sel.as_ref().map(|t| path_str(&t.path)),
        "version": sel.as_ref().map(|t| t.version.clone()),
        "installed": sel.is_some(),
        "managedInstalled": managed_installed,
        "managedDir": path_str(&managed_dir(&cache, &cfg.toolchain.zig_version)),
        "zigVersion": cfg.toolchain.zig_version,
        "candidates": cands.iter().map(|t| t.to_json()).collect::<Vec<_>>(),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tc(kind: Kind) -> Toolchain {
        Toolchain { kind, path: PathBuf::from("compiler"), version: "1.0".into(), source: "test".into(), vcvars: Some(PathBuf::from("vcvars64.bat")) }
    }

    #[test]
    fn flags_per_compiler() {
        let fast = BuildOpts { optimize: Optimize::Fast, debug: false };
        let max = BuildOpts { optimize: Optimize::Max, debug: true };
        let z = stable_flags(&tc(Kind::Zig), &fast, &["-lws2_32".into()]);
        assert!(z.contains(&"-O1".to_string()) && !z.iter().any(|f| f.contains("march")));
        assert!(z.contains(&"-DSCRUB_DEBUG_BUILD=0".to_string()) && z.contains(&"-std=c++20".to_string()));
        let m = stable_flags(&tc(Kind::Gcc), &max, &[]);
        assert!(m.contains(&"-O3".to_string()) && m.contains(&"-march=native".to_string()));
        assert!(m.contains(&"-DSCRUB_DEBUG_BUILD=1".to_string()));
        let c = stable_flags(&tc(Kind::Msvc), &max, &[]);
        assert!(c.contains(&"/O2".to_string()) && c.contains(&"/std:c++20".to_string()));
    }

    #[test]
    fn command_lines() {
        let o = BuildOpts { optimize: Optimize::Fast, debug: false };
        let cmd = compile_command(&tc(Kind::Zig), Path::new("a.cpp"), Path::new("a.exe"), Path::new("inc"), &o, &["-lws2_32".into()]);
        let args: Vec<String> = cmd.get_args().map(|a| a.to_string_lossy().into_owned()).collect();
        assert_eq!(args[0], "c++");
        assert_eq!(args.last().unwrap(), "-lws2_32");
        let pos_o = args.iter().position(|a| a == "-o").unwrap();
        assert_eq!(args[pos_o + 1], "a.exe");
        assert!(args.contains(&"-Iinc".to_string()));
        let cmd = compile_command(&tc(Kind::Msvc), Path::new("a.cpp"), Path::new("a.exe"), Path::new("inc"), &o, &["-lws2_32".into()]);
        let line = cmd.get_args().last().unwrap().to_string_lossy().into_owned();
        assert!(line.contains("ws2_32.lib") && line.contains("vcvars64.bat") && line.contains("/Fe\"a.exe\""), "{line}");
    }

    #[test]
    fn index_selection() {
        let idx = json!({"0.17.1": {"x86_64-windows": {"tarball": "https://ziglang.org/download/0.17.1/zig-x86_64-windows-0.17.1.zip", "shasum": "ABCD", "size": "100343666"}}});
        let a = artifact_from_index(&idx, "0.17.1", "x86_64-windows").unwrap();
        assert!(a.url.ends_with(".zip") && a.sha256 == "abcd" && a.size == 100343666);
        assert!(artifact_from_index(&idx, "0.9.9", "x86_64-windows").is_err());
        assert!(artifact_from_index(&idx, "0.17.1", "riscv-linux").is_err());
    }

    #[test]
    fn kinds_from_paths() {
        assert_eq!(kind_of_path(Path::new("C:/x/zig.exe")), Kind::Zig);
        assert_eq!(kind_of_path(Path::new("/usr/bin/clang++-18")), Kind::Clang);
        assert_eq!(kind_of_path(Path::new("/usr/bin/g++")), Kind::Gcc);
        assert_eq!(kind_of_path(Path::new("cl.exe")), Kind::Msvc);
    }

    #[test]
    fn detection_honours_config_env_and_managed() {
        let dir = tempfile::tempdir().unwrap();
        let mut cfg = Config::default();
        cfg.cache.dir = Some(dir.path().to_path_buf());
        // explicit path to a real compiler wins and reports source=config
        if let Some(zig) = find_in_path("zig") {
            cfg.toolchain.cxx = path_str(&zig);
            let t = detect_uncached(&cfg, dir.path()).expect("zig");
            assert_eq!(t.kind, Kind::Zig);
            assert_eq!(t.source, "config");
            // auto: no managed install, so PATH zig is used
            cfg.toolchain.cxx = "auto".into();
            let t = detect_uncached(&cfg, dir.path()).expect("zig on path");
            assert_eq!(t.kind, Kind::Zig);
            assert_eq!(t.source, "path");
            // a managed copy takes priority over PATH
            let m = managed_dir(dir.path(), &cfg.toolchain.zig_version);
            std::fs::create_dir_all(&m).unwrap();
            std::fs::copy(&zig, m.join(zig_exe_name())).unwrap();
            let t = detect_uncached(&cfg, dir.path()).expect("managed");
            assert_eq!(t.source, "managed", "{t:?}");
        }
        // a bogus explicit compiler does not match, detection continues down the list
        cfg.toolchain.cxx = "no-such-compiler-xyz".into();
        let t = detect_uncached(&cfg, dir.path());
        assert!(t.is_none() || t.unwrap().source != "config");
    }
}
