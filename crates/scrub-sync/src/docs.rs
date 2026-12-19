//! The host's authoritative store of open text documents.
//!
//! Every editor of every device (the host's own window included) edits a document through this store: it keeps the
//! canonical text (UTF-16 units, `\n` line ends), the revision counter and a bounded history of operations, and it
//! fans every accepted operation out to the other subscribers. Saving writes the canonical text to disk; changes made
//! on disk by other programs are merged in as ordinary operations while the document has no unsaved edits.

use crate::ot::{self, TextOp, from_u16, to_u16};
use serde_json::{Value as Json, json};
use std::collections::{HashMap, HashSet, VecDeque};
use std::path::{Path, PathBuf};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

pub type ConnId = u64;

/// Where events for one connection go. Implemented by the transport (or by the local stdio connection).
pub trait Peer: Send + Sync {
    fn event(&self, name: &str, params: Json);
}

pub const MAX_DOC_UNITS: usize = 32 * 1024 * 1024;
const HISTORY_CAP: usize = 4096;
const OPID_CAP: usize = 512;
/// A document with unsaved edits and nobody connected is kept this long (a device that dropped can come back).
const IDLE_KEEP: Duration = Duration::from_secs(15 * 60);

#[derive(Debug, Clone)]
pub struct DocError {
    pub code: &'static str,
    pub message: String,
}

fn derr<T>(code: &'static str, m: impl Into<String>) -> Result<T, DocError> {
    Err(DocError { code, message: m.into() })
}

/// Key under which a path is stored: equal for spellings of the same file on case-insensitive systems.
pub fn path_key(p: &Path) -> String {
    let s = p.to_string_lossy().replace('\\', "/");
    let s = s.trim_end_matches('/').to_string();
    if cfg!(windows) { s.to_lowercase() } else { s }
}

struct HistOp {
    rev: u64,
    op: TextOp,
    by: ConnId,
}

struct Doc {
    path: PathBuf,
    text: Vec<u16>,
    rev: u64,
    hist: VecDeque<HistOp>,
    /// Revision before the first entry of `hist`.
    hist_base: u64,
    saved_text: Vec<u16>,
    /// The line ending on disk: changing it is an unsaved change too.
    saved_crlf: bool,
    saved_rev: u64,
    crlf: bool,
    bom: bool,
    mtime_ms: f64,
    subs: HashMap<ConnId, Arc<dyn Peer>>,
    opids: HashMap<String, u64>,
    opid_order: VecDeque<String>,
    idle_since: Option<Instant>,
    /// A disk change was announced while the document had unsaved edits.
    disk_conflict: bool,
    /// Identifies this in-memory copy of the document: revisions only mean something within one epoch (a restarted
    /// host starts over at revision 0 with whatever is on disk by then).
    epoch: String,
}

impl Doc {
    fn dirty(&self) -> bool {
        self.text != self.saved_text || self.crlf != self.saved_crlf
    }

    fn broadcast(&self, name: &str, params: Json, except: Option<ConnId>) {
        for (id, p) in &self.subs {
            if Some(*id) != except {
                p.event(name, params.clone());
            }
        }
    }

    fn push_history(&mut self, op: TextOp, by: ConnId) {
        self.rev += 1;
        self.hist.push_back(HistOp { rev: self.rev, op, by });
        while self.hist.len() > HISTORY_CAP {
            let h = self.hist.pop_front().unwrap();
            self.hist_base = h.rev;
        }
    }

    fn remember_opid(&mut self, id: &str, rev: u64) {
        if self.opids.insert(id.to_string(), rev).is_none() {
            self.opid_order.push_back(id.to_string());
            while self.opid_order.len() > OPID_CAP {
                if let Some(old) = self.opid_order.pop_front() {
                    self.opids.remove(&old);
                }
            }
        }
    }
}

pub struct OpenInfo {
    pub rev: u64,
    pub text: String,
    pub crlf: bool,
    pub bom: bool,
    pub mtime_ms: f64,
    pub dirty: bool,
    pub epoch: String,
    /// Only for a re-open with `since`: the operations after that revision, `(rev, ops, by)`. The operation the
    /// client names with `opid` is not among them, see `acked`.
    pub ops_since: Option<Vec<(u64, TextOp, ConnId)>>,
    /// The revision the host gave the operation `opid` of the re-opening client, when the host got it before the
    /// connection dropped: the client counts it as acknowledged instead of sending it again.
    pub acked: Option<u64>,
}

impl OpenInfo {
    pub fn to_json(&self, path: &Path) -> Json {
        let mut v = json!({
            "path": path.to_string_lossy(), "rev": self.rev, "eol": if self.crlf { "crlf" } else { "lf" },
            "bom": self.bom, "mtime": self.mtime_ms, "dirty": self.dirty, "epoch": self.epoch,
        });
        match &self.ops_since {
            Some(ops) => {
                v["ops"] = Json::Array(ops.iter().map(|(r, o, by)| json!({"rev": r, "ops": o.to_json(), "by": by})).collect());
                if let Some(a) = self.acked {
                    v["ack"] = Json::from(a);
                }
            }
            None => v["text"] = Json::String(self.text.clone()),
        }
        v
    }
}

#[derive(Default)]
pub struct DocStore {
    docs: Mutex<HashMap<String, Arc<Mutex<Doc>>>>,
}

fn new_epoch() -> String {
    static N: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);
    let t = std::time::SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_nanos()).unwrap_or(0);
    format!("{t:x}-{:x}", N.fetch_add(1, std::sync::atomic::Ordering::Relaxed))
}

fn mtime_of(p: &Path) -> f64 {
    std::fs::metadata(p)
        .and_then(|m| m.modified())
        .ok()
        .and_then(|t| t.duration_since(UNIX_EPOCH).ok())
        .map(|d| d.as_secs_f64() * 1000.0)
        .unwrap_or(0.0)
}

struct Loaded {
    text: Vec<u16>,
    crlf: bool,
    bom: bool,
}

fn load_file(p: &Path) -> Result<Loaded, DocError> {
    let md = std::fs::metadata(p).map_err(|e| DocError { code: io_code(&e), message: format!("{}: {e}", p.display()) })?;
    if !md.is_file() {
        return derr("EISDIR", format!("not a file: {}", p.display()));
    }
    if md.len() as usize > MAX_DOC_UNITS {
        return derr("E_TOOBIG", format!("{} is too large to edit ({} MB)", p.display(), md.len() / 1048576));
    }
    let bytes = std::fs::read(p).map_err(|e| DocError { code: io_code(&e), message: format!("{}: {e}", p.display()) })?;
    if bytes[..bytes.len().min(8192)].contains(&0) {
        return derr("E_BINARY", format!("{} looks like a binary file", p.display()));
    }
    let (bom, body) = if bytes.starts_with(&[0xEF, 0xBB, 0xBF]) { (true, &bytes[3..]) } else { (false, &bytes[..]) };
    let s = String::from_utf8_lossy(body);
    let crlf = s.chars().take(65536).collect::<String>().contains("\r\n");
    let s = if s.contains("\r\n") { s.replace("\r\n", "\n") } else { s.into_owned() };
    Ok(Loaded { text: to_u16(&s), crlf, bom })
}

fn io_code(e: &std::io::Error) -> &'static str {
    match e.kind() {
        std::io::ErrorKind::NotFound => "ENOENT",
        std::io::ErrorKind::PermissionDenied => "EACCES",
        _ => "E_IO",
    }
}

impl DocStore {
    pub fn new() -> DocStore {
        DocStore::default()
    }

    fn get(&self, path: &Path) -> Option<Arc<Mutex<Doc>>> {
        self.docs.lock().unwrap().get(&path_key(path)).cloned()
    }

    fn need(&self, path: &Path) -> Result<Arc<Mutex<Doc>>, DocError> {
        self.get(path).map_or_else(|| derr("E_DOC", format!("{} is not open for sync", path.display())), Ok)
    }

    /// Paths of the documents currently held (for the disk watcher).
    pub fn open_paths(&self) -> Vec<PathBuf> {
        self.docs.lock().unwrap().values().map(|d| d.lock().unwrap().path.clone()).collect()
    }

    /// Opens (or joins) the document of `path` for a connection. With `since`, a returning client gets only the
    /// operations it missed when the history still reaches back that far; otherwise the full text.
    pub fn open(&self, path: &Path, conn: ConnId, peer: Arc<dyn Peer>, since: Option<u64>) -> Result<OpenInfo, DocError> {
        self.open_with(path, conn, peer, since, None, None)
    }

    /// Like [`DocStore::open`]; `since` is only honoured when `epoch` (what the client saw last) names this very copy
    /// of the document, so a client never mixes revisions of two different lives of it. `opid` is the client's
    /// unacknowledged operation, if any: when the host already applied it, the reply says so (`acked`).
    pub fn open_with(&self, path: &Path, conn: ConnId, peer: Arc<dyn Peer>, since: Option<u64>, epoch: Option<&str>, opid: Option<&str>) -> Result<OpenInfo, DocError> {
        let key = path_key(path);
        let existing = self.docs.lock().unwrap().get(&key).cloned();
        let doc = match existing {
            Some(d) => d,
            None => {
                let l = load_file(path)?;
                let mut map = self.docs.lock().unwrap();
                // another connection may have opened it while we read the file
                map.entry(key)
                    .or_insert_with(|| {
                        Arc::new(Mutex::new(Doc {
                            path: path.to_path_buf(),
                            saved_text: l.text.clone(),
                            saved_crlf: l.crlf,
                            text: l.text,
                            rev: 0,
                            hist: VecDeque::new(),
                            hist_base: 0,
                            saved_rev: 0,
                            crlf: l.crlf,
                            bom: l.bom,
                            mtime_ms: mtime_of(path),
                            subs: HashMap::new(),
                            opids: HashMap::new(),
                            opid_order: VecDeque::new(),
                            idle_since: None,
                            disk_conflict: false,
                            epoch: new_epoch(),
                        }))
                    })
                    .clone()
            }
        };
        let mut d = doc.lock().unwrap();
        d.subs.insert(conn, peer);
        d.idle_since = None;
        let rejoin = matches!(since, Some(r) if epoch.is_none_or(|e| e == d.epoch) && r >= d.hist_base && r <= d.rev);
        let acked = if rejoin { opid.and_then(|id| d.opids.get(id).copied()) } else { None };
        let ops_since = match since {
            Some(r) if rejoin => Some(d.hist.iter().filter(|h| h.rev > r && Some(h.rev) != acked).map(|h| (h.rev, h.op.clone(), h.by)).collect()),
            _ => None,
        };
        Ok(OpenInfo { rev: d.rev, text: from_u16(&d.text), crlf: d.crlf, bom: d.bom, mtime_ms: d.mtime_ms, dirty: d.dirty(), epoch: d.epoch.clone(), ops_since, acked })
    }

    /// Accepts an operation made by `conn` against revision `base_rev`. Returns the revision it got.
    pub fn apply(&self, path: &Path, conn: ConnId, base_rev: u64, mut op: TextOp, opid: Option<&str>) -> Result<u64, DocError> {
        let doc = self.need(path)?;
        let mut d = doc.lock().unwrap();
        if !d.subs.contains_key(&conn) {
            return derr("E_DOC", "this connection has not opened the document");
        }
        if let Some(id) = opid {
            if let Some(rev) = d.opids.get(id) {
                return Ok(*rev); // a retransmission after a reconnect: already applied
            }
        }
        if base_rev > d.rev {
            return derr("E_RESYNC", format!("revision {base_rev} is in the future (document is at {})", d.rev));
        }
        if base_rev < d.hist_base {
            return derr("E_RESYNC", format!("revision {base_rev} is older than the kept history ({})", d.hist_base));
        }
        for h in d.hist.iter().filter(|h| h.rev > base_rev) {
            // the incoming (client) operation goes first on ties
            op = ot::transform(&op, &h.op).map_err(|e| DocError { code: "E_OP", message: e.0 })?.0;
        }
        if op.base_len() != d.text.len() {
            return derr("E_OP", format!("operation covers {} units but the document has {}", op.base_len(), d.text.len()));
        }
        if op.target_len() > MAX_DOC_UNITS {
            return derr("E_TOOBIG", "the document would become too large");
        }
        // An operation that became a no-op while it was transformed (someone else made the same change first) still
        // takes a revision: clients count revisions without gaps and the acknowledgement names this one.
        d.text = op.apply(&d.text).map_err(|e| DocError { code: "E_OP", message: e.0 })?;
        d.push_history(op.clone(), conn);
        let rev = d.rev;
        if let Some(id) = opid {
            d.remember_opid(id, rev);
        }
        let params = json!({"path": d.path.to_string_lossy(), "rev": rev, "ops": op.to_json(), "by": conn});
        d.broadcast("doc.op", params, Some(conn));
        Ok(rev)
    }

    /// Replaces the whole text as an edit made by the host itself (`by` 0): used for disk reloads.
    fn replace_text(d: &mut Doc, new_text: Vec<u16>) -> bool {
        if new_text == d.text {
            return false;
        }
        let op = TextOp::diff(&d.text, &new_text);
        d.text = new_text;
        d.push_history(op.clone(), 0);
        let params = json!({"path": d.path.to_string_lossy(), "rev": d.rev, "ops": op.to_json(), "by": 0});
        d.broadcast("doc.op", params, None);
        true
    }

    /// Writes the canonical text to disk and tells every subscriber.
    pub fn save(&self, path: &Path, conn: ConnId) -> Result<(u64, f64), DocError> {
        let doc = self.need(path)?;
        let mut d = doc.lock().unwrap();
        if !d.subs.contains_key(&conn) {
            return derr("E_DOC", "this connection has not opened the document");
        }
        let mut s = from_u16(&d.text);
        if d.crlf {
            s = s.replace('\n', "\r\n");
        }
        let mut bytes = Vec::with_capacity(s.len() + 3);
        if d.bom {
            bytes.extend_from_slice(&[0xEF, 0xBB, 0xBF]);
        }
        bytes.extend_from_slice(s.as_bytes());
        std::fs::write(&d.path, &bytes).map_err(|e| DocError { code: io_code(&e), message: format!("{}: {e}", d.path.display()) })?;
        d.saved_text = d.text.clone();
        d.saved_crlf = d.crlf;
        d.saved_rev = d.rev;
        d.mtime_ms = mtime_of(&d.path);
        d.disk_conflict = false;
        let (rev, mtime) = (d.rev, d.mtime_ms);
        let params = json!({"path": d.path.to_string_lossy(), "rev": rev, "mtime": mtime, "by": conn});
        d.broadcast("doc.saved", params, None);
        Ok((rev, mtime))
    }

    /// Changes the line ending the file is written with. Like an edit it needs saving and reaches every device.
    pub fn set_eol(&self, path: &Path, conn: ConnId, crlf: bool) -> Result<(), DocError> {
        let doc = self.need(path)?;
        let mut d = doc.lock().unwrap();
        if !d.subs.contains_key(&conn) {
            return derr("E_DOC", "this connection has not opened the document");
        }
        if d.crlf != crlf {
            d.crlf = crlf;
            let params = json!({"path": d.path.to_string_lossy(), "eol": if crlf { "crlf" } else { "lf" }, "by": conn});
            d.broadcast("doc.eol", params, Some(conn));
        }
        Ok(())
    }

    /// Takes the disk content as the new text (the user chose "load from disk"). Returns whether the text changed.
    pub fn reload(&self, path: &Path) -> Result<(u64, bool), DocError> {
        let doc = self.need(path)?;
        let mut d = doc.lock().unwrap();
        let l = load_file(&d.path)?;
        d.crlf = l.crlf;
        d.bom = l.bom;
        d.mtime_ms = mtime_of(&d.path);
        let changed = Self::replace_text(&mut d, l.text.clone());
        d.saved_text = l.text;
        d.saved_crlf = d.crlf;
        d.saved_rev = d.rev;
        d.disk_conflict = false;
        let params = json!({"path": d.path.to_string_lossy(), "rev": d.rev, "mtime": d.mtime_ms, "by": 0});
        d.broadcast("doc.saved", params, None);
        Ok((d.rev, changed))
    }

    /// The file changed on disk (watcher). Clean documents follow it; documents with unsaved edits are flagged.
    pub fn disk_changed(&self, path: &Path) {
        let Some(doc) = self.get(path) else { return };
        let mut d = doc.lock().unwrap();
        let Ok(l) = load_file(&d.path) else { return };
        if l.text == d.saved_text && l.crlf == d.crlf && l.bom == d.bom {
            return; // our own save, or a touch
        }
        if !d.dirty() {
            d.crlf = l.crlf;
            d.bom = l.bom;
            d.mtime_ms = mtime_of(&d.path);
            Self::replace_text(&mut d, l.text.clone());
            d.saved_text = l.text;
            d.saved_crlf = d.crlf;
            d.saved_rev = d.rev;
            let params = json!({"path": d.path.to_string_lossy(), "rev": d.rev, "mtime": d.mtime_ms, "by": 0});
            d.broadcast("doc.saved", params, None);
        } else if !d.disk_conflict {
            d.disk_conflict = true;
            let params = json!({"path": d.path.to_string_lossy(), "mtime": mtime_of(&d.path)});
            d.broadcast("doc.disk", params, None);
        }
    }

    pub fn close(&self, path: &Path, conn: ConnId) {
        if let Some(doc) = self.get(path) {
            let mut d = doc.lock().unwrap();
            d.subs.remove(&conn);
            Self::settle(&mut d);
            let drop_now = d.subs.is_empty() && d.idle_since.is_none();
            drop(d);
            if drop_now {
                self.docs.lock().unwrap().remove(&path_key(path));
            }
        }
    }

    /// A connection went away: leave every document it had open.
    pub fn drop_conn(&self, conn: ConnId) {
        let all: Vec<(String, Arc<Mutex<Doc>>)> = self.docs.lock().unwrap().iter().map(|(k, v)| (k.clone(), v.clone())).collect();
        let mut gone = vec![];
        for (k, doc) in all {
            let mut d = doc.lock().unwrap();
            if d.subs.remove(&conn).is_some() {
                Self::settle(&mut d);
                if d.subs.is_empty() && d.idle_since.is_none() {
                    gone.push(k);
                }
            }
        }
        if !gone.is_empty() {
            let mut map = self.docs.lock().unwrap();
            for k in gone {
                map.remove(&k);
            }
        }
    }

    /// With nobody left: a clean document can go, one with unsaved edits waits for its devices to return.
    fn settle(d: &mut Doc) {
        if d.subs.is_empty() && d.dirty() {
            d.idle_since = Some(Instant::now());
        }
    }

    /// Drops idle documents whose grace period is over.
    pub fn sweep(&self) {
        let mut map = self.docs.lock().unwrap();
        map.retain(|_, doc| {
            let d = doc.lock().unwrap();
            !(d.subs.is_empty() && d.idle_since.is_some_and(|t| t.elapsed() > IDLE_KEEP))
        });
    }

    /// Relays a cursor / selection update to the other subscribers (presence is not stored).
    pub fn cursor(&self, path: &Path, conn: ConnId, payload: Json) {
        if let Some(doc) = self.get(path) {
            let d = doc.lock().unwrap();
            if d.subs.contains_key(&conn) {
                let mut p = payload;
                p["path"] = Json::String(d.path.to_string_lossy().into_owned());
                p["by"] = Json::from(conn);
                d.broadcast("doc.cursor", p, Some(conn));
            }
        }
    }

    /// Plain text and revision of an open document (`None` when it is not held).
    pub fn snapshot(&self, path: &Path) -> Option<(u64, String)> {
        let doc = self.get(path)?;
        let d = doc.lock().unwrap();
        Some((d.rev, from_u16(&d.text)))
    }

    /// Paths that have unsaved edits, for status displays.
    pub fn dirty_paths(&self) -> HashSet<PathBuf> {
        self.docs.lock().unwrap().values().filter_map(|d| {
            let d = d.lock().unwrap();
            d.dirty().then(|| d.path.clone())
        }).collect()
    }

    /// Total revision count helper for tests.
    pub fn now_ms() -> f64 {
        SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_secs_f64() * 1000.0).unwrap_or(0.0)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[derive(Default)]
    struct Inbox(Mutex<Vec<(String, Json)>>);
    impl Peer for Inbox {
        fn event(&self, name: &str, params: Json) {
            self.0.lock().unwrap().push((name.to_string(), params));
        }
    }
    fn peer() -> Arc<Inbox> {
        Arc::new(Inbox::default())
    }
    fn op(v: Json) -> TextOp {
        TextOp::from_json(&v).unwrap()
    }

    fn file(dir: &Path, text: &str) -> PathBuf {
        let p = dir.join("a.scrub");
        std::fs::write(&p, text).unwrap();
        p
    }

    #[test]
    fn open_edit_broadcast_save() {
        let dir = tempfile::tempdir().unwrap();
        let p = file(dir.path(), "hello");
        let store = DocStore::new();
        let (a, b) = (peer(), peer());
        let oa = store.open(&p, 1, a.clone(), None).unwrap();
        assert_eq!((oa.rev, oa.text.as_str()), (0, "hello"));
        store.open(&p, 2, b.clone(), None).unwrap();
        let rev = store.apply(&p, 1, 0, op(json!([5, " world"])), Some("a1")).unwrap();
        assert_eq!(rev, 1);
        let got = b.0.lock().unwrap();
        assert_eq!(got.len(), 1);
        assert_eq!(got[0].0, "doc.op");
        assert_eq!(got[0].1["rev"], 1);
        assert!(a.0.lock().unwrap().is_empty(), "the sender gets an ack, not an event");
        drop(got);
        // a retransmission with the same opid is not applied twice
        assert_eq!(store.apply(&p, 1, 0, op(json!([5, " world"])), Some("a1")).unwrap(), 1);
        assert_eq!(store.snapshot(&p).unwrap().1, "hello world");
        store.save(&p, 2).unwrap();
        assert_eq!(std::fs::read_to_string(&p).unwrap(), "hello world");
        assert!(a.0.lock().unwrap().iter().any(|(n, _)| n == "doc.saved"));
    }

    #[test]
    fn concurrent_ops_are_transformed() {
        let dir = tempfile::tempdir().unwrap();
        let p = file(dir.path(), "abc");
        let store = DocStore::new();
        let (a, b) = (peer(), peer());
        store.open(&p, 1, a.clone(), None).unwrap();
        store.open(&p, 2, b.clone(), None).unwrap();
        store.apply(&p, 1, 0, op(json!(["X", 3])), None).unwrap(); // X at the start
        let rev = store.apply(&p, 2, 0, op(json!([3, "Y"])), None).unwrap(); // Y at the end, made before X arrived
        assert_eq!(rev, 2);
        assert_eq!(store.snapshot(&p).unwrap().1, "XabcY");
        let evs = a.0.lock().unwrap();
        assert_eq!(evs.len(), 1);
        assert_eq!(evs[0].1["ops"], json!([4, "Y"])); // transformed past X
    }

    #[test]
    fn crlf_bom_round_trip_and_disk_reload() {
        let dir = tempfile::tempdir().unwrap();
        let p = dir.path().join("w.scrub");
        std::fs::write(&p, b"\xEF\xBB\xBFa\r\nb\r\n").unwrap();
        let store = DocStore::new();
        let a = peer();
        let o = store.open(&p, 1, a.clone(), None).unwrap();
        assert_eq!((o.text.as_str(), o.crlf, o.bom), ("a\nb\n", true, true));
        store.apply(&p, 1, 0, op(json!([4, "c\n"])), None).unwrap();
        store.save(&p, 1).unwrap();
        assert_eq!(std::fs::read(&p).unwrap(), b"\xEF\xBB\xBFa\r\nb\r\nc\r\n");
        // a clean document follows the disk
        std::fs::write(&p, b"\xEF\xBB\xBFA\r\nb\r\nc\r\n").unwrap();
        store.disk_changed(&p);
        assert_eq!(store.snapshot(&p).unwrap().1, "A\nb\nc\n");
        // a dirty one is flagged instead
        store.apply(&p, 1, store.snapshot(&p).unwrap().0, op(json!(["Z", 6])), None).unwrap();
        std::fs::write(&p, b"\xEF\xBB\xBFother\r\n").unwrap();
        store.disk_changed(&p);
        assert!(a.0.lock().unwrap().iter().any(|(n, _)| n == "doc.disk"));
        assert!(store.snapshot(&p).unwrap().1.starts_with('Z'));
        let (_, changed) = store.reload(&p).unwrap();
        assert!(changed);
        assert_eq!(store.snapshot(&p).unwrap().1, "other\n");
    }

    #[test]
    fn rejoin_since_returns_missed_ops_and_errors_are_typed() {
        let dir = tempfile::tempdir().unwrap();
        let p = file(dir.path(), "x");
        let store = DocStore::new();
        let (a, b) = (peer(), peer());
        store.open(&p, 1, a, None).unwrap();
        store.apply(&p, 1, 0, op(json!([1, "1"])), None).unwrap();
        store.apply(&p, 1, 1, op(json!([2, "2"])), None).unwrap();
        let o = store.open(&p, 2, b.clone(), Some(1)).unwrap();
        let epoch = o.epoch.clone();
        let ops = o.ops_since.unwrap();
        assert_eq!(ops.len(), 1);
        assert_eq!(ops[0].0, 2);
        // the same copy of the document: revisions are comparable
        assert!(store.open_with(&p, 2, b.clone(), Some(1), Some(&epoch), None).unwrap().ops_since.is_some());
        // another life of it (the host restarted): the client must take the text, whatever revision it remembers
        let o = store.open_with(&p, 2, b.clone(), Some(1), Some("a-different-epoch"), None).unwrap();
        assert!(o.ops_since.is_none());
        assert_eq!(o.text, "x12");
        // an operation the host applied before the connection dropped is reported as acknowledged, not repeated
        store.apply(&p, 2, 2, op(json!([3, "3"])), Some("late")).unwrap();
        let o = store.open_with(&p, 2, b, Some(2), Some(&epoch), Some("late")).unwrap();
        assert_eq!((o.acked, o.ops_since.unwrap().len()), (Some(3), 0));
        assert_eq!(store.apply(&p, 1, 99, op(json!([3])), None).unwrap_err().code, "E_RESYNC");
        assert_eq!(store.apply(&p, 1, 2, op(json!([5])), None).unwrap_err().code, "E_OP");
        assert_eq!(store.apply(Path::new("/nope"), 1, 0, op(json!([0])), None).unwrap_err().code, "E_DOC");
        assert_eq!(store.open(&dir.path().join("missing.scrub"), 3, peer(), None).err().unwrap().code, "ENOENT");
    }

    #[test]
    fn a_line_ending_change_is_an_unsaved_change_for_everyone() {
        let dir = tempfile::tempdir().unwrap();
        let p = file(dir.path(), "a\nb\n");
        let store = DocStore::new();
        let (a, b) = (peer(), peer());
        assert!(!store.open(&p, 1, a, None).unwrap().crlf);
        store.open(&p, 2, b.clone(), None).unwrap();
        store.set_eol(&p, 1, true).unwrap();
        assert!(store.open(&p, 2, b.clone(), None).unwrap().dirty, "a changed line ending counts as unsaved");
        assert!(b.0.lock().unwrap().iter().any(|(n, v)| n == "doc.eol" && v["eol"] == "crlf"));
        store.save(&p, 1).unwrap();
        assert_eq!(std::fs::read(&p).unwrap(), b"a\r\nb\r\n");
        assert!(!store.open(&p, 2, b, None).unwrap().dirty);
        assert_eq!(store.set_eol(&p, 9, false).unwrap_err().code, "E_DOC");
    }

    #[test]
    fn closing_the_last_editor_drops_clean_docs_and_keeps_dirty_ones() {
        let dir = tempfile::tempdir().unwrap();
        let p = file(dir.path(), "x");
        let store = DocStore::new();
        store.open(&p, 1, peer(), None).unwrap();
        store.close(&p, 1);
        assert!(store.snapshot(&p).is_none());
        store.open(&p, 1, peer(), None).unwrap();
        store.apply(&p, 1, 0, op(json!([1, "!"])), None).unwrap();
        store.drop_conn(1);
        assert_eq!(store.snapshot(&p).unwrap().1, "x!", "unsaved edits wait for the device to come back");
        let o = store.open(&p, 1, peer(), Some(0)).unwrap();
        assert_eq!(o.ops_since.unwrap().len(), 1);
    }
}
