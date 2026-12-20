//! File operations for remote devices (`fs.*` RPCs) and the sandbox that confines them.
//!
//! The Electron app does its own file access with Node. A device connected to a host has no access to the host's
//! disk except through these calls, and they only reach the folders the host chose to share (read/write) and the
//! cache folder (read only, where run results and charts land). The result shapes mirror `app/src/main/fs-api.ts` so
//! the app can swap one for the other.

use crate::util::absolute;
use scrub_sync::b64;
use serde_json::{Value as Json, json};
use std::io::ErrorKind;
use std::path::{Path, PathBuf};
use std::time::{SystemTime, UNIX_EPOCH};

pub struct FsErr {
    pub code: &'static str,
    pub message: String,
}

fn fe(code: &'static str, message: impl Into<String>) -> FsErr {
    FsErr { code, message: message.into() }
}

/// Maps an I/O error to the code Node would have used, so the app's existing error handling keeps working.
pub fn io_err(e: &std::io::Error, path: &Path) -> FsErr {
    let code = match e.kind() {
        ErrorKind::NotFound => "ENOENT",
        ErrorKind::PermissionDenied => "EACCES",
        ErrorKind::AlreadyExists => "EEXIST",
        ErrorKind::NotADirectory => "ENOTDIR",
        ErrorKind::IsADirectory => "EISDIR",
        ErrorKind::DirectoryNotEmpty => "ENOTEMPTY",
        ErrorKind::ResourceBusy => "EBUSY",
        _ => match e.raw_os_error() {
            // Windows: path not found, invalid directory name, directory not empty
            Some(3) => "ENOENT",
            Some(267) => "ENOTDIR",
            Some(145) => "ENOTEMPTY",
            Some(183) => "EEXIST",
            _ => "E_IO",
        },
    };
    fe(code, format!("{e}: {}", path.display()))
}

/// Lexical form used to compare paths: absolute, `..` collapsed, case folded on Windows.
fn key(p: &Path) -> PathBuf {
    let a = absolute(p);
    if cfg!(windows) { PathBuf::from(a.to_string_lossy().to_lowercase()) } else { a }
}

/// Whether `p` is `base` or lies below it (lexically; case-insensitive on Windows).
pub fn lexically_inside(base: &Path, p: &Path) -> bool {
    key(p).starts_with(key(base))
}

/// Resolves symlinks in the part of `p` that exists, then appends the rest.
fn real(p: &Path) -> PathBuf {
    let a = absolute(p);
    let mut tail: Vec<std::ffi::OsString> = vec![];
    let mut cur = a.clone();
    loop {
        if let Ok(c) = std::fs::canonicalize(&cur) {
            let mut out = c;
            for t in tail.iter().rev() {
                out.push(t);
            }
            return key(&out);
        }
        match (cur.file_name().map(|n| n.to_os_string()), cur.parent().map(|p| p.to_path_buf())) {
            (Some(n), Some(par)) => {
                tail.push(n);
                cur = par;
            }
            _ => return key(&a),
        }
    }
}

#[derive(Clone, Default)]
pub struct Sandbox {
    /// Shared folders: read and write.
    pub roots: Vec<PathBuf>,
    /// Extra folders that may be read but not changed.
    pub read_only: Vec<PathBuf>,
}

impl Sandbox {
    pub fn new(roots: Vec<PathBuf>, read_only: Vec<PathBuf>) -> Sandbox {
        Sandbox { roots, read_only }
    }

    fn inside(base: &[PathBuf], p: &Path) -> bool {
        let lex = key(p);
        let real_p = real(p);
        base.iter().any(|b| {
            let (bl, br) = (key(b), real(b));
            lex.starts_with(&bl) && real_p.starts_with(&br)
        })
    }

    /// The absolute form of `p` if it may be accessed (`write` = it will be changed).
    pub fn check(&self, p: &Path, write: bool) -> Result<PathBuf, FsErr> {
        if !p.is_absolute() {
            return Err(fe("E_PATH", format!("expected an absolute path, got {}", p.display())));
        }
        if Self::inside(&self.roots, p) || (!write && Self::inside(&self.read_only, p)) {
            return Ok(absolute(p));
        }
        Err(fe(
            "E_FORBIDDEN",
            format!("{} is outside the folders this host shares{}", p.display(), if write && Self::inside(&self.read_only, p) { " (read only)" } else { "" }),
        ))
    }

    pub fn is_root(&self, p: &Path) -> bool {
        self.roots.iter().any(|r| key(r) == key(p))
    }
}

fn req_path(p: &Json, k: &str) -> Result<PathBuf, FsErr> {
    p.get(k).and_then(|v| v.as_str()).filter(|s| !s.is_empty()).map(PathBuf::from).ok_or_else(|| fe("E_PARAMS", format!("missing string parameter '{k}'")))
}

fn ms(t: std::io::Result<SystemTime>) -> f64 {
    t.ok().and_then(|t| t.duration_since(UNIX_EPOCH).ok()).map(|d| d.as_secs_f64() * 1000.0).unwrap_or(0.0)
}

pub const DEFAULT_TEXT_MAX: u64 = 64 * 1024 * 1024;

fn read_file(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let path = sb.check(&req_path(p, "path")?, false)?;
    let utf8 = p.get("encoding").and_then(|v| v.as_str()) == Some("utf8");
    let max = p.get("maxBytes").and_then(|v| v.as_u64()).unwrap_or(if utf8 { DEFAULT_TEXT_MAX } else { 256 * 1024 * 1024 });
    let limit = p.get("limit").and_then(|v| v.as_u64());
    let offset = p.get("offset").and_then(|v| v.as_u64()).unwrap_or(0);
    let md = std::fs::metadata(&path).map_err(|e| io_err(&e, &path))?;
    if !md.is_file() {
        return Err(fe("EISDIR", format!("Not a file: {}", path.display())));
    }
    if limit.is_none() && md.len() > max {
        return Err(fe("E_TOOBIG", format!("File is too large to open ({:.1} MB, limit {:.0} MB): {}", md.len() as f64 / 1048576.0, max as f64 / 1048576.0, path.display())));
    }
    let bytes = match limit {
        Some(n) => {
            use std::io::{Read, Seek, SeekFrom};
            let mut buf = Vec::new();
            std::fs::File::open(&path)
                .and_then(|mut f| {
                    if offset > 0 {
                        f.seek(SeekFrom::Start(offset))?;
                    }
                    f.take(n).read_to_end(&mut buf)
                })
                .map_err(|e| io_err(&e, &path))?;
            buf
        }
        None => std::fs::read(&path).map_err(|e| io_err(&e, &path))?,
    };
    Ok(if utf8 { json!({"encoding": "utf8", "data": String::from_utf8_lossy(&bytes)}) } else { json!({"encoding": "base64", "data": b64::encode(&bytes)}) })
}

fn write_file(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let path = sb.check(&req_path(p, "path")?, true)?;
    let bytes = match (p.get("text").and_then(|v| v.as_str()), p.get("base64").and_then(|v| v.as_str())) {
        (Some(t), _) => t.as_bytes().to_vec(),
        (None, Some(b)) => b64::decode(b).map_err(|e| fe("E_ARG", e))?,
        _ => return Err(fe("E_ARG", "writeFile needs 'text' or 'base64'")),
    };
    std::fs::write(&path, bytes).map_err(|e| io_err(&e, &path))?;
    Ok(json!({}))
}

fn entry_json(name: &str, full: &Path) -> Json {
    let l = std::fs::symlink_metadata(full);
    let is_symlink = l.as_ref().map(|m| m.file_type().is_symlink()).unwrap_or(false);
    let st = std::fs::metadata(full).ok().or_else(|| l.ok());
    match st {
        Some(m) => json!({"name": name, "path": full.to_string_lossy(), "isDirectory": m.is_dir(), "isFile": m.is_file(), "isSymlink": is_symlink, "size": m.len(), "mtimeMs": ms(m.modified())}),
        None => json!({"name": name, "path": full.to_string_lossy(), "isDirectory": false, "isFile": false, "isSymlink": is_symlink, "size": 0, "mtimeMs": 0}),
    }
}

fn read_dir(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let dir = sb.check(&req_path(p, "path")?, false)?;
    let rd = std::fs::read_dir(&dir).map_err(|e| io_err(&e, &dir))?;
    let mut out = vec![];
    for e in rd.flatten() {
        out.push(entry_json(&e.file_name().to_string_lossy(), &e.path()));
    }
    Ok(Json::Array(out))
}

fn stat(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let path = sb.check(&req_path(p, "path")?, false)?;
    let l = std::fs::symlink_metadata(&path).map_err(|e| io_err(&e, &path))?;
    let st = if l.file_type().is_symlink() { std::fs::metadata(&path).unwrap_or_else(|_| l.clone()) } else { l.clone() };
    Ok(json!({"size": st.len(), "mtimeMs": ms(st.modified()), "isDirectory": st.is_dir(), "isFile": st.is_file(), "isSymlink": l.file_type().is_symlink()}))
}

fn mkdir(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let path = sb.check(&req_path(p, "path")?, true)?;
    let r = if p.get("recursive").and_then(|v| v.as_bool()).unwrap_or(false) { std::fs::create_dir_all(&path) } else { std::fs::create_dir(&path) };
    r.map_err(|e| io_err(&e, &path))?;
    Ok(json!({}))
}

fn rename(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let a = sb.check(&req_path(p, "from")?, true)?;
    let b = sb.check(&req_path(p, "to")?, true)?;
    if sb.is_root(&a) {
        return Err(fe("E_FORBIDDEN", "a shared folder cannot be renamed from a device"));
    }
    if a != b && b.exists() && a.to_string_lossy().to_lowercase() != b.to_string_lossy().to_lowercase() {
        return Err(fe("EEXIST", format!("Already exists: {}", b.display())));
    }
    std::fs::rename(&a, &b).map_err(|e| io_err(&e, &a))?;
    Ok(json!({}))
}

fn copy_tree(from: &Path, to: &Path) -> Result<(), FsErr> {
    let md = std::fs::metadata(from).map_err(|e| io_err(&e, from))?;
    if md.is_dir() {
        std::fs::create_dir(to).map_err(|e| io_err(&e, to))?;
        for e in std::fs::read_dir(from).map_err(|e| io_err(&e, from))?.flatten() {
            copy_tree(&e.path(), &to.join(e.file_name()))?;
        }
    } else {
        std::fs::copy(from, to).map_err(|e| io_err(&e, from))?;
    }
    Ok(())
}

fn copy(sb: &Sandbox, p: &Json) -> Result<Json, FsErr> {
    let a = sb.check(&req_path(p, "from")?, false)?;
    let b = sb.check(&req_path(p, "to")?, true)?;
    if b.exists() {
        return Err(fe("EEXIST", format!("Already exists: {}", b.display())));
    }
    if key(&b).starts_with(key(&a)) {
        return Err(fe("E_PATH", "cannot copy a folder into itself"));
    }
    copy_tree(&a, &b)?;
    Ok(json!({}))
}

/// `trash_dir` is where deletions "with trash" go: a folder on the host the host's owner can empty or restore from.
fn remove(sb: &Sandbox, p: &Json, trash_dir: &Path) -> Result<Json, FsErr> {
    let path = sb.check(&req_path(p, "path")?, true)?;
    if sb.is_root(&path) || path.parent().is_none() {
        return Err(fe("E_FORBIDDEN", "a shared folder cannot be deleted from a device"));
    }
    let md = std::fs::symlink_metadata(&path).map_err(|e| io_err(&e, &path))?;
    if p.get("trash").and_then(|v| v.as_bool()) != Some(false) {
        std::fs::create_dir_all(trash_dir).map_err(|e| io_err(&e, trash_dir))?;
        let stamp = SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis()).unwrap_or(0);
        let name = path.file_name().map(|n| n.to_string_lossy().into_owned()).unwrap_or_else(|| "item".into());
        let dest = trash_dir.join(format!("{stamp}-{name}"));
        if std::fs::rename(&path, &dest).is_err() {
            // another volume: copy then delete
            copy_tree(&path, &dest)?;
            if md.is_dir() { std::fs::remove_dir_all(&path) } else { std::fs::remove_file(&path) }.map_err(|e| io_err(&e, &path))?;
        }
        return Ok(json!({"trashed": dest.to_string_lossy()}));
    }
    let recursive = p.get("recursive").and_then(|v| v.as_bool()).unwrap_or(false);
    let r = if md.is_dir() { if recursive { std::fs::remove_dir_all(&path) } else { std::fs::remove_dir(&path) } } else { std::fs::remove_file(&path) };
    r.map_err(|e| io_err(&e, &path))?;
    Ok(json!({}))
}

/// Checks the path-like parameters of any request (`path`, `cwd`, `projectDir`, `mapPath`, `paths[]`) against the
/// sandbox: whatever a request names must be inside what is shared (`write`: it may be changed).
pub fn check_params(sb: &Sandbox, p: &Json, write: bool) -> Result<(), FsErr> {
    let mut one = |v: &Json| -> Result<(), FsErr> {
        match v.as_str().filter(|s| !s.is_empty()) {
            Some(s) => sb.check(Path::new(s), write).map(|_| ()),
            None => Ok(()),
        }
    };
    for k in ["path", "cwd", "projectDir", "mapPath"] {
        if let Some(v) = p.get(k) {
            one(v)?;
        }
    }
    for v in p.get("paths").and_then(|v| v.as_array()).into_iter().flatten() {
        one(v)?;
    }
    Ok(())
}

/// Methods that change files (a `view` device may not call them).
pub fn is_write(method: &str) -> bool {
    matches!(method, "fs.writeFile" | "fs.mkdir" | "fs.rename" | "fs.remove" | "fs.copy")
}

pub fn handle(method: &str, p: &Json, sb: &Sandbox, trash_dir: &Path) -> Result<Json, FsErr> {
    match method {
        "fs.readFile" => read_file(sb, p),
        "fs.writeFile" => write_file(sb, p),
        "fs.readDir" => read_dir(sb, p),
        "fs.stat" => stat(sb, p),
        "fs.mkdir" => mkdir(sb, p),
        "fs.rename" => rename(sb, p),
        "fs.copy" => copy(sb, p),
        "fs.remove" => remove(sb, p, trash_dir),
        _ => Err(fe("E_METHOD", format!("unknown fs operation '{method}'"))),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn rpc(sb: &Sandbox, trash: &Path, m: &str, p: Json) -> Result<Json, FsErr> {
        handle(m, &p, sb, trash)
    }

    #[test]
    fn sandbox_and_round_trips() {
        let work = tempfile::tempdir().unwrap();
        let (root, outside, cache, trash) = (work.path().join("share"), work.path().join("secret"), work.path().join("cache"), work.path().join("trash"));
        for d in [&root, &outside, &cache] {
            std::fs::create_dir_all(d).unwrap();
        }
        std::fs::write(outside.join("pw.txt"), "hunter2").unwrap();
        std::fs::write(cache.join("chart.svg"), "<svg/>").unwrap();
        let sb = Sandbox::new(vec![root.clone()], vec![cache.clone()]);
        let s = |p: &Path| p.to_string_lossy().into_owned();
        let code = |r: Result<Json, FsErr>| r.err().map(|e| e.code).unwrap_or("ok");

        // write, read as text and as bytes, stat, list
        let f = root.join("a.scrub");
        rpc(&sb, &trash, "fs.writeFile", json!({"path": s(&f), "text": "x = 1\n"})).ok().unwrap();
        assert_eq!(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&f), "encoding": "utf8"})).ok().unwrap()["data"], "x = 1\n");
        let bin = rpc(&sb, &trash, "fs.readFile", json!({"path": s(&f)})).ok().unwrap();
        assert_eq!((bin["encoding"].as_str(), b64::decode(bin["data"].as_str().unwrap()).unwrap()), (Some("base64"), b"x = 1\n".to_vec()));
        rpc(&sb, &trash, "fs.writeFile", json!({"path": s(&root.join("b.bin")), "base64": b64::encode(&[0, 255, 7])})).ok().unwrap();
        assert_eq!(std::fs::read(root.join("b.bin")).unwrap(), vec![0, 255, 7]);
        let st = rpc(&sb, &trash, "fs.stat", json!({"path": s(&f)})).ok().unwrap();
        assert_eq!((st["isFile"].as_bool(), st["size"].as_u64()), (Some(true), Some(6)));
        let list = rpc(&sb, &trash, "fs.readDir", json!({"path": s(&root)})).ok().unwrap();
        assert_eq!(list.as_array().unwrap().len(), 2);
        // limit reads a prefix
        assert_eq!(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&f), "encoding": "utf8", "limit": 3})).ok().unwrap()["data"], "x =");

        // errors use Node's codes
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&root.join("none"))}))), "ENOENT");
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&root)}))), "EISDIR");
        assert_eq!(code(rpc(&sb, &trash, "fs.mkdir", json!({"path": s(&root)}))), "EEXIST");
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": "relative.txt"}))), "E_PATH");

        // the sandbox: outside, `..` tricks, read-only cache
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&outside.join("pw.txt"))}))), "E_FORBIDDEN");
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&root.join("..").join("secret").join("pw.txt"))}))), "E_FORBIDDEN");
        assert_eq!(code(rpc(&sb, &trash, "fs.readFile", json!({"path": s(&cache.join("chart.svg"))}))), "ok");
        assert_eq!(code(rpc(&sb, &trash, "fs.writeFile", json!({"path": s(&cache.join("chart.svg")), "text": "x"}))), "E_FORBIDDEN");
        assert_eq!(code(rpc(&sb, &trash, "fs.remove", json!({"path": s(&root), "trash": false, "recursive": true}))), "E_FORBIDDEN");

        // rename refuses to overwrite, copy copies folders, remove goes to the host's trash
        rpc(&sb, &trash, "fs.mkdir", json!({"path": s(&root.join("d").join("e")), "recursive": true})).ok().unwrap();
        std::fs::write(root.join("d").join("e").join("f.txt"), "1").unwrap();
        assert_eq!(code(rpc(&sb, &trash, "fs.rename", json!({"from": s(&f), "to": s(&root.join("b.bin"))}))), "EEXIST");
        rpc(&sb, &trash, "fs.copy", json!({"from": s(&root.join("d")), "to": s(&root.join("d2"))})).ok().unwrap();
        assert_eq!(std::fs::read_to_string(root.join("d2").join("e").join("f.txt")).unwrap(), "1");
        assert_eq!(code(rpc(&sb, &trash, "fs.copy", json!({"from": s(&root.join("d")), "to": s(&root.join("d").join("inner"))}))), "E_PATH");
        rpc(&sb, &trash, "fs.rename", json!({"from": s(&root.join("d2")), "to": s(&root.join("d3"))})).ok().unwrap();
        let r = rpc(&sb, &trash, "fs.remove", json!({"path": s(&root.join("d3"))})).ok().unwrap();
        assert!(!root.join("d3").exists() && Path::new(r["trashed"].as_str().unwrap()).join("e").join("f.txt").exists());
        rpc(&sb, &trash, "fs.remove", json!({"path": s(&f), "trash": false})).ok().unwrap();
        assert!(!f.exists());
        assert_eq!(code(rpc(&sb, &trash, "fs.remove", json!({"path": s(&root.join("d")), "trash": false}))), "ENOTEMPTY");
    }

    #[cfg(unix)]
    #[test]
    fn symlinks_cannot_leave_the_share() {
        let work = tempfile::tempdir().unwrap();
        let (root, outside) = (work.path().join("share"), work.path().join("secret"));
        std::fs::create_dir_all(&root).unwrap();
        std::fs::create_dir_all(&outside).unwrap();
        std::fs::write(outside.join("pw.txt"), "x").unwrap();
        std::os::unix::fs::symlink(&outside, root.join("link")).unwrap();
        let sb = Sandbox::new(vec![root.clone()], vec![]);
        assert!(sb.check(&root.join("link").join("pw.txt"), false).is_err());
    }
}
