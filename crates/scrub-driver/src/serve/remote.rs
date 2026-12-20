//! The sidecar as a host: paired devices as extra connections, the `doc.*`, `fs.*` and `host.*` calls, watch routing
//! and the permission rules that keep a remote device inside what the host shared (docs/SYNC.md).

use super::*;
use std::path::Path;
use crate::fsops::{self, Sandbox};
use scrub_sync::host::{ConnHandler, Host, HostApp, HostOptions};
use scrub_sync::ot::TextOp;

pub const DEFAULT_PORT: u16 = 47615;

/// Sends a connection's events through a `Peer` (documents broadcast through peers).
pub(super) struct SinkPeer(pub Arc<dyn Sink>);
impl Peer for SinkPeer {
    fn event(&self, name: &str, params: Json) {
        self.0.emit(name, params);
    }
}

pub(super) struct RemoteSink(Arc<RemoteConn>);
impl Sink for RemoteSink {
    fn emit(&self, event: &str, params: Json) {
        self.0.event(event, params);
    }
}

/// The sink of the file watcher: changes are routed to the connections that watch the path, and open documents
/// are told that their file changed on disk.
pub(super) struct HubSink(pub Weak<Server>);
impl Sink for HubSink {
    fn emit(&self, event: &str, params: Json) {
        if let Some(s) = self.0.upgrade() {
            s.route_event(event, params);
        }
    }
}

pub(super) struct Hosting {
    host: Host,
    roots: Vec<PathBuf>,
    bind: String,
    sandbox: Sandbox,
    trash: PathBuf,
}

pub(super) fn start_sweeper(server: &Arc<Server>) {
    let weak = Arc::downgrade(server);
    let _ = std::thread::Builder::new().name("doc-sweep".into()).spawn(move || {
        loop {
            std::thread::sleep(Duration::from_secs(30));
            match weak.upgrade() {
                Some(s) => s.docs.sweep(),
                None => return,
            }
        }
    });
}

fn forbidden(message: impl Into<String>) -> RpcError {
    err("E_FORBIDDEN", message)
}

fn from_fs(e: fsops::FsErr) -> RpcError {
    RpcError { code: e.code, message: e.message }
}

fn hostname() -> String {
    std::env::var("COMPUTERNAME").or_else(|_| std::env::var("HOSTNAME")).ok().filter(|s| !s.trim().is_empty()).unwrap_or_else(|| "Scrub host".into())
}

struct ServerApp(Weak<Server>);

impl HostApp for ServerApp {
    fn host_info(&self) -> Json {
        self.0.upgrade().map(|s| s.host_info()).unwrap_or_else(|| json!({}))
    }

    fn open(&self, rc: Arc<RemoteConn>) -> Arc<dyn ConnHandler> {
        let server = self.0.upgrade();
        let conn = server.as_ref().map(|s| s.open_remote(rc.clone()));
        if conn.is_none() {
            rc.close();
        }
        Arc::new(Handle { server: self.0.clone(), conn })
    }
}

struct Handle {
    server: Weak<Server>,
    conn: Option<Arc<Conn>>,
}

impl ConnHandler for Handle {
    fn line(&self, line: String) {
        if let (Some(s), Some(c)) = (self.server.upgrade(), &self.conn) {
            s.handle_line_for(c, &line);
        }
    }

    fn closed(&self) {
        if let (Some(s), Some(c)) = (self.server.upgrade(), &self.conn) {
            s.drop_conn(c);
        }
    }
}

impl Server {
    fn host_info(&self) -> Json {
        let h = self.hosting.lock().unwrap();
        let env = Env::new(None, None, None);
        json!({
            "name": h.as_ref().map(|h| h.host.name().to_string()).unwrap_or_default(),
            "platform": paths::platform_name(),
            "version": env!("CARGO_PKG_VERSION"),
            "roots": h.as_ref().map(|h| h.roots.iter().map(|r| path_str(r)).collect::<Vec<_>>()).unwrap_or_default(),
            "cacheDir": path_str(&env.cache_dir),
        })
    }

    fn sandbox(&self) -> Sandbox {
        self.hosting.lock().unwrap().as_ref().map(|h| h.sandbox.clone()).unwrap_or_default()
    }

    fn open_remote(self: &Arc<Self>, rc: Arc<RemoteConn>) -> Arc<Conn> {
        let sink: Arc<dyn Sink> = Arc::new(RemoteSink(rc.clone()));
        let out = rc.clone();
        let default_dir = self.hosting.lock().unwrap().as_ref().and_then(|h| h.roots.first().cloned());
        let conn = Arc::new(Conn {
            id: rc.id,
            role: rc.role,
            peer: rc.clone(),
            pty: PtyManager::new(sink.clone()),
            sink,
            out: Arc::new(move |v: &Json| out.send(v.to_string())),
            runs: Mutex::new(HashMap::new()),
            watch_roots: Mutex::new(vec![]),
            session_prefix: format!("@{}:", rc.device),
            default_dir,
            remote: Some(rc),
        });
        self.conns.lock().unwrap().insert(conn.id, conn.clone());
        self.local.sink.emit("host.changed", json!({}));
        conn
    }

    pub(super) fn drop_conn(&self, conn: &Arc<Conn>) {
        conn.stop_everything();
        self.docs.drop_conn(conn.id);
        self.conns.lock().unwrap().remove(&conn.id);
        let _ = self.recompute_watch();
        self.local.sink.emit("host.changed", json!({}));
    }

    pub(super) fn stop_hosting(&self) {
        let h = self.hosting.lock().unwrap().take();
        if let Some(h) = h {
            h.host.stop();
        }
    }

    // -----------------------------------------------------------------------------------------------------------
    // permissions

    /// Remote devices may only call what their role allows and only touch what the host shares.
    pub(super) fn authorize(&self, conn: &Conn, method: &str, p: &Json) -> Result<(), RpcError> {
        if conn.remote.is_none() {
            return Ok(());
        }
        // (needs the control role, changes files)
        let (control, write) = match method {
            "hello" | "format" | "chart.types" | "catalog.search" | "catalog.describe" | "docs.pages" | "docs.page" | "toolchain.status" | "catalog.export" | "diagnose" | "session.vars" | "data.excerpt" | "data.schema" | "data.mapDraft" | "file.watch"
            | "fs.readFile" | "fs.readDir" | "fs.stat" | "doc.open" | "doc.close" | "doc.cursor" | "doc.snapshot" => (false, false),
            "run" | "pty.open" => (true, true),
            "run.stop" | "pty.write" | "pty.resize" | "pty.close" | "session.reset" | "session.close" | "toolchain.install" => (true, false),
            "fs.writeFile" | "fs.mkdir" | "fs.rename" | "fs.copy" | "fs.remove" | "doc.op" | "doc.save" | "doc.reload" | "doc.eol" => (true, true),
            _ => return Err(forbidden(format!("'{method}' is not available to a remote device"))),
        };
        if control && conn.role != Role::Control {
            return Err(forbidden("this device was paired as view-only"));
        }
        if method.starts_with("fs.") {
            return Ok(()); // checked precisely by the fs layer (it knows which side of a rename is written)
        }
        fsops::check_params(&self.sandbox(), p, write).map_err(from_fs)?;
        Ok(())
    }

    // -----------------------------------------------------------------------------------------------------------
    // files and watching

    pub(super) fn fs_rpc(&self, method: &str, p: &Json) -> RpcResult {
        let (sb, trash) = {
            let h = self.hosting.lock().unwrap();
            match h.as_ref() {
                Some(h) => (h.sandbox.clone(), h.trash.clone()),
                None => return Err(err("E_NOT_HOSTING", "this machine is not hosting; fs.* is for paired devices")),
            }
        };
        fsops::handle(method, p, &sb, &trash).map_err(from_fs)
    }

    pub(super) fn file_watch(&self, conn: &Conn, p: &Json) -> RpcResult {
        let paths: Vec<PathBuf> = p.get("paths").and_then(|v| v.as_array()).map(|a| a.iter().filter_map(|x| x.as_str()).map(|s| absolute(Path::new(s))).collect()).unwrap_or_default();
        let replace = p.get("replace").and_then(|v| v.as_bool()).unwrap_or(false);
        {
            let mut roots = conn.watch_roots.lock().unwrap();
            if replace {
                roots.clear();
            }
            for path in paths {
                if !roots.contains(&path) {
                    roots.push(path);
                }
            }
        }
        self.recompute_watch().map(|_| json!({})).map_err(|e| err("E_WATCH", e))
    }

    /// One watcher serves everybody: it watches what any connection asked for plus every open document.
    pub(super) fn recompute_watch(&self) -> Result<(), String> {
        let mut all: Vec<PathBuf> = vec![];
        for c in self.conns.lock().unwrap().values() {
            all.extend(c.watch_roots.lock().unwrap().iter().cloned());
        }
        all.extend(self.docs.open_paths());
        all.sort();
        all.dedup();
        self.watcher.set(&all)
    }

    pub(super) fn route_event(&self, event: &str, params: Json) {
        if event != "file.changed" {
            return;
        }
        let Some(path) = params.get("path").and_then(|v| v.as_str()).map(PathBuf::from) else { return };
        self.docs.disk_changed(&path);
        let conns: Vec<Arc<Conn>> = self.conns.lock().unwrap().values().cloned().collect();
        for c in conns {
            if c.watch_roots.lock().unwrap().iter().any(|r| fsops::lexically_inside(r, &path)) {
                c.sink.emit(event, params.clone());
            }
        }
    }

    // -----------------------------------------------------------------------------------------------------------
    // live documents

    pub(super) fn doc_rpc(&self, conn: &Arc<Conn>, method: &str, p: &Json) -> RpcResult {
        let path = path_param(p, "path").ok_or_else(|| err("E_PARAMS", "missing 'path'"))?;
        let de = |e: scrub_sync::docs::DocError| RpcError { code: e.code, message: e.message };
        match method {
            "doc.open" => {
                let info = self.docs.open_with(&path, conn.id, conn.peer.clone(), p.get("since").and_then(|v| v.as_u64()), p.get("epoch").and_then(|v| v.as_str()), p.get("opid").and_then(|v| v.as_str())).map_err(de)?;
                let _ = self.recompute_watch();
                Ok(info.to_json(&path))
            }
            "doc.op" => {
                let rev = p.get("rev").and_then(|v| v.as_u64()).ok_or_else(|| err("E_PARAMS", "missing 'rev'"))?;
                let op = TextOp::from_json(p.get("ops").unwrap_or(&Json::Null)).map_err(|e| err("E_OP", e.to_string()))?;
                let rev = self.docs.apply(&path, conn.id, rev, op, p.get("opid").and_then(|v| v.as_str())).map_err(de)?;
                Ok(json!({"rev": rev}))
            }
            "doc.save" => {
                let (rev, mtime) = self.docs.save(&path, conn.id).map_err(de)?;
                Ok(json!({"rev": rev, "mtime": mtime}))
            }
            "doc.reload" => {
                let (rev, changed) = self.docs.reload(&path).map_err(de)?;
                Ok(json!({"rev": rev, "changed": changed}))
            }
            "doc.eol" => {
                let crlf = match p.get("eol").and_then(|v| v.as_str()) {
                    Some("crlf") => true,
                    Some("lf") => false,
                    _ => return Err(err("E_PARAMS", "'eol' is \"lf\" or \"crlf\"")),
                };
                self.docs.set_eol(&path, conn.id, crlf).map_err(de)?;
                Ok(json!({}))
            }
            "doc.close" => {
                self.docs.close(&path, conn.id);
                let _ = self.recompute_watch();
                Ok(json!({}))
            }
            "doc.cursor" => {
                self.docs.cursor(&path, conn.id, p.clone());
                Ok(json!({}))
            }
            "doc.snapshot" => match self.docs.snapshot(&path) {
                Some((rev, text)) => Ok(json!({"rev": rev, "text": text, "open": true})),
                None => {
                    let text = std::fs::read_to_string(&path).map_err(|e| err("E_IO", format!("{e}: {}", path.display())))?;
                    Ok(json!({"rev": 0, "text": text.strip_prefix('\u{feff}').unwrap_or(&text).replace("\r\n", "\n"), "open": false}))
                }
            },
            other => Err(err("E_METHOD", format!("unknown method '{other}'"))),
        }
    }

    // -----------------------------------------------------------------------------------------------------------
    // hosting (local connection only)

    pub(super) fn host_rpc(&self, method: &str, p: &Json) -> RpcResult {
        match method {
            "host.start" => self.host_start(p),
            "host.stop" => {
                self.stop_hosting();
                self.local.sink.emit("host.changed", json!({}));
                Ok(self.host_status())
            }
            "host.status" => Ok(self.host_status()),
            "host.newPairing" => {
                let role = match p.get("role").and_then(|v| v.as_str()).unwrap_or("control") {
                    "control" => Role::Control,
                    "view" => Role::View,
                    other => return Err(err("E_PARAMS", format!("role must be 'control' or 'view', got '{other}'"))),
                };
                let h = self.hosting.lock().unwrap();
                let h = h.as_ref().ok_or_else(|| err("E_NOT_HOSTING", "start hosting first (host.start)"))?;
                let link = h.host.pairing_link(role);
                Ok(json!({"link": link.to_string(), "role": role.as_str(), "expiresInSec": scrub_sync::pair::TOKEN_TTL.as_secs(), "hosts": link.hosts, "port": link.port, "fingerprint": link.fp}))
            }
            "host.revoke" => {
                let id = req_str(p, "device")?;
                let h = self.hosting.lock().unwrap();
                let h = h.as_ref().ok_or_else(|| err("E_NOT_HOSTING", "this machine is not hosting"))?;
                Ok(json!({"revoked": h.host.revoke(&id)}))
            }
            other => Err(err("E_METHOD", format!("unknown method '{other}'"))),
        }
    }

    fn host_status(&self) -> Json {
        let h = self.hosting.lock().unwrap();
        let Some(h) = h.as_ref() else { return json!({"running": false}) };
        let devices: Vec<Json> = h.host.devices().iter().map(|(d, on)| d.public_json(*on)).collect();
        let connections: Vec<Json> = h
            .host
            .connections()
            .iter()
            .map(|c| json!({"conn": c.id, "device": c.device, "name": c.device_name, "role": c.role.as_str(), "addr": c.addr}))
            .collect();
        json!({
            "running": true, "name": h.host.name(), "port": h.host.port(), "fingerprint": h.host.fingerprint(), "bind": h.bind,
            "addresses": h.host.addresses(), "roots": h.roots.iter().map(|r| path_str(r)).collect::<Vec<_>>(),
            "devices": devices, "connections": connections,
        })
    }

    fn host_start(&self, p: &Json) -> RpcResult {
        let roots: Vec<PathBuf> = p.get("roots").and_then(|v| v.as_array()).map(|a| a.iter().filter_map(|x| x.as_str()).map(|s| absolute(Path::new(s))).collect()).unwrap_or_default();
        if roots.is_empty() {
            return Err(err("E_PARAMS", "host.start needs 'roots': the folders to share"));
        }
        for r in &roots {
            if !r.is_dir() {
                return Err(err("E_PARAMS", format!("{} is not a folder", r.display())));
            }
        }
        let env = Env::new(None, None, None);
        let sandbox = Sandbox::new(roots.clone(), vec![env.cache_dir.clone()]);
        // `syncDir` is for tests; normally the certificate and the device list live in the config folder
        let dir = s_param(p, "syncDir").map(PathBuf::from).unwrap_or_else(|| paths::config_dir().join("sync"));
        // already hosting: only the shared folders change, so devices stay connected
        let already = {
            let mut guard = self.hosting.lock().unwrap();
            match guard.as_mut() {
                Some(h) => {
                    h.roots = roots.clone();
                    h.sandbox = sandbox.clone();
                    true
                }
                None => false,
            }
        };
        if already {
            return Ok(self.host_status());
        }
        let bind = match p.get("bind").and_then(|v| v.as_str()).unwrap_or("lan") {
            "lan" => "0.0.0.0",
            "local" => "127.0.0.1",
            other => return Err(err("E_PARAMS", format!("bind must be 'lan' or 'local', got '{other}'"))),
        };
        let wanted_port = p.get("port").and_then(|v| v.as_u64()).map(|v| v.min(u16::MAX as u64) as u16);
        let name = s_param(p, "name").filter(|n| !n.trim().is_empty()).unwrap_or_else(hostname);
        let app: Arc<dyn HostApp> = Arc::new(ServerApp(self.me.clone()));
        let try_start = |port: u16| Host::start(HostOptions { dir: &dir, bind, port, name: &name, advertise: vec![], first_conn_id: FIRST_REMOTE_CONN }, app.clone());
        let mut warning = None;
        let host = match try_start(wanted_port.unwrap_or(DEFAULT_PORT)) {
            Ok(h) => h,
            // the usual port is taken: use a free one (devices paired before must pair again)
            Err(e) if wanted_port.is_none() => {
                warning = Some(format!("port {DEFAULT_PORT} is in use ({e}); using another port, devices paired before need a new pairing link"));
                try_start(0).map_err(|e| err("E_HOST", e))?
            }
            Err(e) => return Err(err("E_HOST", e)),
        };
        *self.hosting.lock().unwrap() = Some(Hosting { host, roots, bind: bind.to_string(), sandbox, trash: dir.join("trash") });
        self.local.sink.emit("host.changed", json!({}));
        let mut st = self.host_status();
        if let Some(w) = warning {
            st["warning"] = Json::String(w);
        }
        Ok(st)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::events::NullSink;
    use scrub_sync::client::{Client, ConnectOpts};
    use scrub_sync::pair::PairLink;

    fn connect(srv: &Arc<Server>, role: &str, name: &str) -> (Client, scrub_sync::client::Welcome) {
        let r = srv.host_rpc("host.newPairing", &json!({"role": role})).ok().expect("pairing link");
        let l = PairLink::parse(r["link"].as_str().unwrap()).unwrap();
        Client::connect(&ConnectOpts { hosts: l.hosts, port: l.port, fp: l.fp, name: name.into(), creds: None, pair_token: Some(l.token) }).unwrap()
    }

    fn call(c: &Client, m: &str, p: Json) -> Result<Json, String> {
        c.request(m, p, Duration::from_secs(10)).map_err(|e| e.code)
    }

    fn next_event(c: &Client, name: &str) -> Json {
        let t = Instant::now();
        loop {
            let left = Duration::from_secs(8).saturating_sub(t.elapsed());
            let (n, p) = c.events.recv_timeout(left).unwrap_or_else(|_| panic!("no '{name}' event"));
            if n == name {
                return p;
            }
        }
    }

    #[test]
    fn a_paired_device_edits_runs_and_stays_inside_the_share() {
        let work = tempfile::tempdir().unwrap();
        let (share, secret, sync) = (work.path().join("share"), work.path().join("secret"), work.path().join("sync"));
        for d in [&share, &secret] {
            std::fs::create_dir_all(d).unwrap();
        }
        std::fs::write(secret.join("pw.txt"), "hunter2").unwrap();
        let file = share.join("a.scrub");
        std::fs::write(&file, "x = 1\r\ny = 2\r\n").unwrap();
        let (f, s) = (file.to_string_lossy().into_owned(), |p: &Path| p.to_string_lossy().into_owned());

        let srv = Server::new(Arc::new(NullSink));
        // nothing is reachable before hosting starts
        assert_eq!(srv.host_rpc("host.status", &json!({})).ok().unwrap()["running"], false);
        assert!(srv.host_rpc("host.newPairing", &json!({})).is_err());
        let st = srv.host_rpc("host.start", &json!({"roots": [s(&share)], "bind": "local", "port": 0, "syncDir": s(&sync), "name": "test box"})).ok().expect("start");
        assert_eq!(st["running"], true);

        let (a, wa) = connect(&srv, "control", "Laptop");
        let (b, _) = connect(&srv, "control", "Phone");
        let (v, wv) = connect(&srv, "view", "Wall display");
        assert_eq!(wa.host["roots"][0], s(&share).as_str());
        assert_eq!(wv.role, scrub_sync::pair::Role::View);
        // the host registers a connection a moment after it told the device it is ready
        let t = Instant::now();
        while srv.host_rpc("host.status", &json!({})).ok().unwrap()["connections"].as_array().unwrap().len() < 3 && t.elapsed() < Duration::from_secs(3) {
            std::thread::sleep(Duration::from_millis(20));
        }
        assert_eq!(srv.host_rpc("host.status", &json!({})).ok().unwrap()["connections"].as_array().unwrap().len(), 3);

        // hello works for a device; files come back through the sandbox
        assert_eq!(call(&a, "hello", json!({})).unwrap()["protocol"], 1);
        assert_eq!(call(&a, "fs.readFile", json!({"path": f, "encoding": "utf8"})).unwrap()["data"], "x = 1\r\ny = 2\r\n");
        assert_eq!(call(&a, "fs.readFile", json!({"path": s(&secret.join("pw.txt"))})), Err("E_FORBIDDEN".into()));
        assert_eq!(call(&a, "fs.readFile", json!({"path": s(&share.join("..").join("secret").join("pw.txt"))})), Err("E_FORBIDDEN".into()));
        // a device cannot touch the host's own configuration or hosting
        for m in ["config.load", "config.save", "host.stop", "host.start", "host.newPairing", "no.such.method"] {
            assert_eq!(call(&a, m, json!({})), Err("E_FORBIDDEN".into()), "{m}");
        }
        // runs and terminals outside the share are refused before anything starts
        assert_eq!(call(&a, "run", json!({"runId": "r", "text": "", "cwd": s(&secret)})), Err("E_FORBIDDEN".into()));
        assert_eq!(call(&a, "pty.open", json!({"id": "t", "cwd": s(&secret)})), Err("E_FORBIDDEN".into()));

        // live editing: A and B edit the same CRLF document at the same time
        let oa = call(&a, "doc.open", json!({"path": f})).unwrap();
        let ob = call(&b, "doc.open", json!({"path": f})).unwrap();
        let ov = call(&v, "doc.open", json!({"path": f})).unwrap();
        assert_eq!((oa["text"].as_str(), oa["eol"].as_str(), ov["rev"].as_u64()), (Some("x = 1\ny = 2\n"), Some("crlf"), Some(0)));
        assert_eq!(ob["rev"], 0);
        let ra = call(&a, "doc.op", json!({"path": f, "rev": 0, "ops": [], "opid": "x"}));
        assert_eq!(ra, Err("E_OP".into()), "an operation that does not span the document is rejected");
        let len = 12; // "x = 1\ny = 2\n"
        let ra = call(&a, "doc.op", json!({"path": f, "rev": 0, "ops": ["A", len], "opid": "a1"})).unwrap();
        let rb = call(&b, "doc.op", json!({"path": f, "rev": 0, "ops": [len, "B"], "opid": "b1"})).unwrap();
        assert_eq!((ra["rev"].as_u64(), rb["rev"].as_u64()), (Some(1), Some(2)));
        // everyone ends with the same text; B's op arrived transformed
        let ev_b = next_event(&b, "doc.op");
        assert_eq!(ev_b["rev"], 1);
        let ev_a = next_event(&a, "doc.op");
        assert_eq!(ev_a["rev"], 2);
        let snap = call(&v, "doc.snapshot", json!({"path": f})).unwrap();
        assert_eq!(snap["text"], "Ax = 1\ny = 2\nB");
        // a view device may read but not write
        assert_eq!(call(&v, "doc.op", json!({"path": f, "rev": 2, "ops": [snap["text"].as_str().unwrap().len(), "!"], "opid": "v1"})), Err("E_FORBIDDEN".into()));
        assert_eq!(call(&v, "doc.save", json!({"path": f})), Err("E_FORBIDDEN".into()));
        assert_eq!(call(&v, "fs.writeFile", json!({"path": f, "text": "no"})), Err("E_FORBIDDEN".into()));
        // saving keeps the file's CRLF line endings
        call(&a, "doc.save", json!({"path": f})).unwrap();
        assert_eq!(std::fs::read_to_string(&file).unwrap(), "Ax = 1\r\ny = 2\r\nB");
        let saved = next_event(&b, "doc.saved");
        assert_eq!(saved["rev"], 2);

        // a change made on the host's disk reaches a device that watches the folder, and the open (clean) document follows
        call(&b, "file.watch", json!({"paths": [s(&share)]})).unwrap();
        std::thread::sleep(Duration::from_millis(300));
        std::fs::write(&file, "from disk\r\n").unwrap();
        let changed = next_event(&b, "file.changed");
        assert!(changed["path"].as_str().unwrap().ends_with("a.scrub"));
        let t = Instant::now();
        while call(&v, "doc.snapshot", json!({"path": f})).unwrap()["text"] != "from disk\n" {
            assert!(t.elapsed() < Duration::from_secs(8), "the open document did not follow the disk");
            std::thread::sleep(Duration::from_millis(50));
        }

        // revoking a device cuts it off; closing the server drops the rest
        let devs = srv.host_rpc("host.status", &json!({})).ok().unwrap();
        let wall = devs["devices"].as_array().unwrap().iter().find(|d| d["name"] == "Wall display").unwrap()["id"].as_str().unwrap().to_string();
        assert_eq!(srv.host_rpc("host.revoke", &json!({"device": wall})).ok().unwrap()["revoked"], true);
        let t = Instant::now();
        while call(&v, "hello", json!({})).is_ok() {
            assert!(t.elapsed() < Duration::from_secs(5), "revoked device still connected");
            std::thread::sleep(Duration::from_millis(50));
        }
        srv.shutdown();
    }
}
