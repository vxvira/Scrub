//! The listening side: accepts TLS connections, authenticates devices and hands their lines to the application.
//!
//! Handshake (one JSON line each way, before any request):
//!   device -> host   {"t":"hello","v":1,"name":"Laptop","pair":"<token>"}          first contact
//!                    {"t":"hello","v":1,"name":"Laptop","device":"<id>"}           known device
//!   host -> device   {"t":"paired","device":"<id>","secret":"<hex>",...}           token accepted, then `ready`
//!                    {"t":"challenge","nonce":"<hex>"}                              known device
//!   device -> host   {"t":"auth","mac":"<hex>"}   HMAC-SHA256(secret, nonce || fingerprint || "scrub-sync-v1")
//!   host -> device   {"t":"ready","role":"control","conn":N,"host":{...}}   or   {"t":"denied","reason":"..."}
//! After `ready`/`paired` the connection carries the sidecar protocol (requests, responses, events) unchanged,
//! plus `{"t":"ping"}` / `{"t":"pong"}` keep-alives.

use crate::docs::{ConnId, Peer};
use crate::net::{Link, LinkReader};
use crate::pair::{Device, DeviceDb, PairLink, Role, hex, unhex};
use crate::tls::{self, Identity};
use ring::hmac;
use rustls::ServerConnection;
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::net::{IpAddr, TcpListener, TcpStream};
use std::path::Path;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

pub const PROTOCOL_V: u64 = 1;
pub const MAC_CONTEXT: &[u8] = b"scrub-sync-v1";
const HANDSHAKE_TIMEOUT: Duration = Duration::from_secs(10);
const IDLE_TIMEOUT: Duration = Duration::from_secs(60);
const MAX_QUEUE: usize = 100_000;

/// The application behind the connections (the sidecar).
pub trait HostApp: Send + Sync + 'static {
    /// Facts about this host sent to a device when it is ready: name, platform, version, roots.
    fn host_info(&self) -> Json;
    /// A device authenticated. Returns what receives its lines.
    fn open(&self, conn: Arc<RemoteConn>) -> Arc<dyn ConnHandler>;
}

pub trait ConnHandler: Send + Sync {
    /// One line from the device (a request). Must not block for long.
    fn line(&self, line: String);
    /// The connection ended.
    fn closed(&self);
}

/// One connected device, as seen by the application.
pub struct RemoteConn {
    pub id: ConnId,
    pub device: String,
    pub device_name: String,
    pub role: Role,
    pub addr: String,
    link: Arc<Link>,
    tx: crossbeam_channel::Sender<String>,
}

impl RemoteConn {
    /// Queues one line for the device. Never blocks; a device that cannot keep up is disconnected.
    pub fn send(&self, line: String) {
        if self.tx.len() > MAX_QUEUE {
            self.link.close();
            return;
        }
        let _ = self.tx.send(line);
    }

    pub fn close(&self) {
        self.link.close();
    }
}

impl Peer for RemoteConn {
    fn event(&self, name: &str, params: Json) {
        self.send(json!({"event": name, "params": params}).to_string());
    }
}

struct Inner {
    identity_fp: String,
    cfg: Arc<rustls::ServerConfig>,
    db: DeviceDb,
    app: Arc<dyn HostApp>,
    name: String,
    port: u16,
    advertise: Vec<String>,
    stop: AtomicBool,
    next_id: AtomicU64,
    conns: Mutex<HashMap<ConnId, Arc<RemoteConn>>>,
    fails: Mutex<HashMap<IpAddr, (u32, Instant)>>,
}

pub struct Host {
    inner: Arc<Inner>,
}

pub struct HostOptions<'a> {
    /// Folder for the certificate and the device list.
    pub dir: &'a Path,
    /// Interface to listen on ("0.0.0.0" for every network, "127.0.0.1" for this machine only).
    pub bind: &'a str,
    /// 0 picks a free port.
    pub port: u16,
    /// Shown to devices and in pairing links.
    pub name: &'a str,
    /// Addresses written into pairing links. Empty: found automatically.
    pub advertise: Vec<String>,
    /// First connection id handed out (ids below it belong to local connections).
    pub first_conn_id: ConnId,
}

/// The address other machines on the network most likely reach this one at (the interface of the default route).
pub fn primary_ip() -> Option<String> {
    let s = std::net::UdpSocket::bind("0.0.0.0:0").ok()?;
    s.connect("192.0.2.1:9").ok()?; // a documentation address: nothing is sent
    let ip = s.local_addr().ok()?.ip();
    (!ip.is_unspecified() && !ip.is_loopback()).then(|| ip.to_string())
}

impl Host {
    pub fn start(opts: HostOptions, app: Arc<dyn HostApp>) -> Result<Host, String> {
        let id: Identity = tls::load_or_create(opts.dir)?;
        let cfg = tls::server_config(&id)?;
        let listener = TcpListener::bind((opts.bind, opts.port)).map_err(|e| format!("cannot listen on {}:{}: {e}", opts.bind, opts.port))?;
        let port = listener.local_addr().map_err(|e| e.to_string())?.port();
        let mut advertise = opts.advertise;
        if advertise.is_empty() {
            if opts.bind == "127.0.0.1" || opts.bind == "::1" {
                advertise.push("127.0.0.1".into());
            } else {
                advertise.extend(primary_ip());
                advertise.push("127.0.0.1".into());
            }
        }
        let inner = Arc::new(Inner {
            identity_fp: id.fp.clone(),
            cfg,
            db: DeviceDb::open(opts.dir),
            app,
            name: opts.name.to_string(),
            port,
            advertise,
            stop: AtomicBool::new(false),
            next_id: AtomicU64::new(opts.first_conn_id),
            conns: Mutex::new(HashMap::new()),
            fails: Mutex::new(HashMap::new()),
        });
        let acc = inner.clone();
        std::thread::Builder::new()
            .name("sync-accept".into())
            .spawn(move || {
                for s in listener.incoming() {
                    if acc.stop.load(Ordering::SeqCst) {
                        break;
                    }
                    let Ok(sock) = s else { continue };
                    let inner = acc.clone();
                    let _ = std::thread::Builder::new().name("sync-conn".into()).spawn(move || serve_conn(inner, sock));
                }
            })
            .map_err(|e| format!("cannot start the listener thread: {e}"))?;
        Ok(Host { inner })
    }

    pub fn port(&self) -> u16 {
        self.inner.port
    }

    pub fn fingerprint(&self) -> &str {
        &self.inner.identity_fp
    }

    pub fn name(&self) -> &str {
        &self.inner.name
    }

    /// Addresses written into pairing links.
    pub fn addresses(&self) -> &[String] {
        &self.inner.advertise
    }

    /// A new pairing link for a device that will get `role`. Valid for ten minutes, once.
    pub fn pairing_link(&self, role: Role) -> PairLink {
        PairLink { hosts: self.inner.advertise.clone(), port: self.inner.port, fp: self.inner.identity_fp.clone(), token: self.inner.db.new_token(role), name: self.inner.name.clone() }
    }

    /// Paired devices and whether each is connected right now.
    pub fn devices(&self) -> Vec<(Device, bool)> {
        let conns = self.inner.conns.lock().unwrap();
        self.inner.db.list().into_iter().map(|d| {
            let on = conns.values().any(|c| c.device == d.id);
            (d, on)
        }).collect()
    }

    pub fn connections(&self) -> Vec<Arc<RemoteConn>> {
        self.inner.conns.lock().unwrap().values().cloned().collect()
    }

    /// Forgets a device and drops its connections.
    pub fn revoke(&self, device: &str) -> bool {
        let ok = self.inner.db.revoke(device);
        let victims: Vec<Arc<RemoteConn>> = self.inner.conns.lock().unwrap().values().filter(|c| c.device == device).cloned().collect();
        for v in victims {
            v.close();
        }
        ok
    }

    pub fn stop(&self) {
        if self.inner.stop.swap(true, Ordering::SeqCst) {
            return;
        }
        let _ = TcpStream::connect(("127.0.0.1", self.inner.port)); // wakes the accept loop
        for c in self.connections() {
            c.close();
        }
    }
}

impl Drop for Host {
    fn drop(&mut self) {
        self.stop();
    }
}

fn deny(link: &Link, why: &str) {
    let _ = link.send_line(&json!({"t": "denied", "reason": why}).to_string());
    link.close();
}

fn too_many_failures(inner: &Inner, ip: Option<IpAddr>) -> bool {
    let Some(ip) = ip else { return false };
    let mut f = inner.fails.lock().unwrap();
    f.retain(|_, (_, at)| at.elapsed() < Duration::from_secs(60));
    f.get(&ip).is_some_and(|(n, _)| *n >= 5)
}

fn note_failure(inner: &Inner, ip: Option<IpAddr>) {
    if let Some(ip) = ip {
        let mut f = inner.fails.lock().unwrap();
        let e = f.entry(ip).or_insert((0, Instant::now()));
        e.0 += 1;
        e.1 = Instant::now();
    }
}

fn serve_conn(inner: Arc<Inner>, sock: TcpStream) {
    let Ok(sc) = ServerConnection::new(inner.cfg.clone()) else { return };
    let Ok((link, mut reader)) = Link::new(sock, sc.into()) else { return };
    reader.set_timeout(Some(HANDSHAKE_TIMEOUT));
    let ip = link.peer_ip();
    if too_many_failures(&inner, ip) {
        // no explanation beyond the refusal: do not help a guesser
        link.close();
        return;
    }
    let Some((device, name)) = handshake(&inner, &link, &mut reader, ip) else {
        link.close();
        return;
    };
    let id = inner.next_id.fetch_add(1, Ordering::SeqCst);
    let (tx, rx) = crossbeam_channel::unbounded::<String>();
    let conn = Arc::new(RemoteConn { id, device: device.id.clone(), device_name: name, role: device.role, addr: link.peer(), link: link.clone(), tx });
    let ready = json!({"t": "ready", "role": device.role.as_str(), "conn": id, "host": inner.app.host_info()});
    if link.send_line(&ready.to_string()).is_err() {
        return;
    }
    inner.db.touch(&device.id);
    inner.conns.lock().unwrap().insert(id, conn.clone());
    let handler = inner.app.open(conn.clone());
    let wl = link.clone();
    let writer = std::thread::Builder::new().name("sync-write".into()).spawn(move || {
        while let Ok(line) = rx.recv() {
            if wl.send_line(&line).is_err() {
                wl.close();
                break;
            }
        }
    });
    reader.set_timeout(Some(IDLE_TIMEOUT));
    loop {
        match reader.read_line() {
            Ok(Some(line)) => {
                if line.starts_with("{\"t\":\"ping\"") {
                    conn.send("{\"t\":\"pong\"}".to_string());
                } else if !line.trim().is_empty() {
                    handler.line(line);
                }
            }
            _ => break,
        }
    }
    link.close();
    inner.conns.lock().unwrap().remove(&id);
    handler.closed();
    drop(conn); // the writer thread ends when the last sender goes
    if let Ok(w) = writer {
        let _ = w.join();
    }
}

fn handshake(inner: &Inner, link: &Link, reader: &mut LinkReader, ip: Option<IpAddr>) -> Option<(Device, String)> {
    let first = reader.read_line().ok()??;
    let hello: Json = serde_json::from_str(&first).ok()?;
    if hello["t"] != "hello" || hello["v"].as_u64() != Some(PROTOCOL_V) {
        deny(link, "unsupported protocol");
        return None;
    }
    let name = hello["name"].as_str().unwrap_or("device").to_string();
    if let Some(token) = hello["pair"].as_str() {
        let Some(dev) = inner.db.redeem(token, &name) else {
            note_failure(inner, ip);
            deny(link, "the pairing code is wrong, already used or expired");
            return None;
        };
        let msg = json!({"t": "paired", "device": dev.id, "secret": hex(&dev.secret), "role": dev.role.as_str(), "host": inner.app.host_info()});
        link.send_line(&msg.to_string()).ok()?;
        return Some((dev, name));
    }
    let dev_id = hello["device"].as_str()?;
    let Some(dev) = inner.db.find(dev_id) else {
        note_failure(inner, ip);
        deny(link, "this device is not paired (it may have been removed)");
        return None;
    };
    let nonce = crate::pair::random_bytes(16);
    link.send_line(&json!({"t": "challenge", "nonce": hex(&nonce)}).to_string()).ok()?;
    let reply = reader.read_line().ok()??;
    let auth: Json = serde_json::from_str(&reply).ok()?;
    let mac = unhex(auth["mac"].as_str()?)?;
    let mut msg = nonce.clone();
    msg.extend_from_slice(&unhex(&inner.identity_fp)?);
    msg.extend_from_slice(MAC_CONTEXT);
    let key = hmac::Key::new(hmac::HMAC_SHA256, &dev.secret);
    if hmac::verify(&key, &msg, &mac).is_err() {
        note_failure(inner, ip);
        deny(link, "authentication failed");
        return None;
    }
    Some((dev, name))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::client::{Client, ConnectOpts, Credentials};

    struct Echo;
    struct EchoHandler(Arc<RemoteConn>);
    impl HostApp for Echo {
        fn host_info(&self) -> Json {
            json!({"name": "test-host"})
        }
        fn open(&self, conn: Arc<RemoteConn>) -> Arc<dyn ConnHandler> {
            conn.event("hello.event", json!({"n": 1}));
            Arc::new(EchoHandler(conn))
        }
    }
    impl ConnHandler for EchoHandler {
        fn line(&self, line: String) {
            let v: Json = serde_json::from_str(&line).unwrap();
            self.0.send(json!({"id": v["id"], "result": {"echo": v["params"], "role": self.0.role.as_str()}}).to_string());
        }
        fn closed(&self) {}
    }

    fn start(dir: &Path) -> Host {
        Host::start(HostOptions { dir, bind: "127.0.0.1", port: 0, name: "test", advertise: vec![], first_conn_id: 100 }, Arc::new(Echo)).unwrap()
    }

    fn opts(link: &PairLink, name: &str) -> ConnectOpts {
        ConnectOpts { hosts: link.hosts.clone(), port: link.port, fp: link.fp.clone(), name: name.into(), creds: None, pair_token: Some(link.token.clone()) }
    }

    #[test]
    fn pair_then_reconnect_with_the_secret() {
        let dir = tempfile::tempdir().unwrap();
        let host = start(dir.path());
        let link = host.pairing_link(Role::Control);
        let (c, w) = Client::connect(&opts(&link, "Laptop")).unwrap();
        let creds = w.paired.clone().expect("first contact returns credentials");
        assert_eq!(w.role, Role::Control);
        assert_eq!(w.host["name"], "test-host");
        let r = c.request("anything", json!({"x": 1}), Duration::from_secs(5)).unwrap();
        assert_eq!(r["echo"]["x"], 1);
        let (_, ev) = c.events.recv_timeout(Duration::from_secs(2)).unwrap();
        assert_eq!(ev["n"], 1);
        c.close();
        // the token is spent
        assert!(Client::connect(&opts(&link, "Again")).is_err());
        // the secret works
        let mut o = opts(&link, "Laptop");
        o.pair_token = None;
        o.creds = Some(creds.clone());
        let (c2, w2) = Client::connect(&o).unwrap();
        assert!(w2.paired.is_none());
        assert_eq!(c2.request("p", json!(7), Duration::from_secs(5)).unwrap()["echo"], 7);
        assert_eq!(host.devices().len(), 1);
        assert!(host.devices()[0].1, "shown as connected");
        // a wrong secret is refused
        o.creds = Some(Credentials { device: creds.device.clone(), secret: vec![1; 32] });
        assert!(Client::connect(&o).is_err());
        // revoking drops the live connection and the device
        assert!(host.revoke(&creds.device));
        assert!(c2.request("p", json!(1), Duration::from_secs(2)).is_err());
        o.creds = Some(creds);
        assert!(Client::connect(&o).is_err());
        host.stop();
    }

    #[test]
    fn a_different_certificate_is_refused() {
        let dir = tempfile::tempdir().unwrap();
        let host = start(dir.path());
        let link = host.pairing_link(Role::View);
        let mut o = opts(&link, "Eve");
        o.fp = "00".repeat(32);
        let e = Client::connect(&o).err().unwrap();
        assert!(!e.is_empty());
        // the right fingerprint still works afterwards, and the view role is passed on
        let (c, w) = Client::connect(&opts(&link, "Ok")).unwrap();
        assert_eq!(w.role, Role::View);
        assert_eq!(c.request("r", json!(null), Duration::from_secs(5)).unwrap()["role"], "view");
        host.stop();
    }

    #[test]
    fn repeated_failures_lock_the_address_out() {
        let dir = tempfile::tempdir().unwrap();
        let host = start(dir.path());
        let link = host.pairing_link(Role::Control);
        let mut o = opts(&link, "Guess");
        o.pair_token = Some("not-the-token".into());
        for _ in 0..5 {
            assert!(Client::connect(&o).is_err());
        }
        // even the right token is refused for a minute from this address
        let good = opts(&link, "Late");
        assert!(Client::connect(&good).is_err());
        host.stop();
    }
}
