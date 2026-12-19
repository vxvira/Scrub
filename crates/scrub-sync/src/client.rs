//! The connecting side, for Rust programs (the MCP server, the `scrub` command line and tests). The Electron app has
//! its own implementation of the same protocol in `app/src/main/remote.ts`.

use crate::host::{MAC_CONTEXT, PROTOCOL_V};
use crate::net::Link;
use crate::pair::{Role, hex, unhex};
use crate::tls;
use ring::hmac;
use rustls::ClientConnection;
use rustls::pki_types::ServerName;
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::net::{TcpStream, ToSocketAddrs};
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;

#[derive(Debug, Clone)]
pub struct Credentials {
    pub device: String,
    pub secret: Vec<u8>,
}

#[derive(Debug, Clone)]
pub struct ConnectOpts {
    /// Addresses to try, in order.
    pub hosts: Vec<String>,
    pub port: u16,
    /// Fingerprint of the host's certificate (hex), from the pairing link.
    pub fp: String,
    /// This device's name, shown on the host.
    pub name: String,
    pub creds: Option<Credentials>,
    pub pair_token: Option<String>,
}

#[derive(Debug, Clone)]
pub struct Welcome {
    pub role: Role,
    pub host: Json,
    pub conn: u64,
    /// Present after a first contact with a pairing token: store these to reconnect later.
    pub paired: Option<Credentials>,
}

#[derive(Debug, Clone)]
pub struct RpcErr {
    pub code: String,
    pub message: String,
}

impl std::fmt::Display for RpcErr {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "{}: {}", self.code, self.message)
    }
}

type Pending = Arc<Mutex<HashMap<u64, crossbeam_channel::Sender<Result<Json, RpcErr>>>>>;

pub struct Client {
    link: Arc<Link>,
    pending: Pending,
    next: AtomicU64,
    closed: Arc<AtomicBool>,
    /// Events of the host `(name, params)`. Disconnects when the connection ends.
    pub events: crossbeam_channel::Receiver<(String, Json)>,
}

fn dial(opts: &ConnectOpts) -> Result<TcpStream, String> {
    let mut last = String::from("no address to try");
    for h in &opts.hosts {
        let addrs = match (h.as_str(), opts.port).to_socket_addrs() {
            Ok(a) => a.collect::<Vec<_>>(),
            Err(e) => {
                last = format!("{h}: {e}");
                continue;
            }
        };
        for a in addrs {
            match TcpStream::connect_timeout(&a, Duration::from_secs(3)) {
                Ok(s) => return Ok(s),
                Err(e) => last = format!("{a}: {e}"),
            }
        }
    }
    Err(format!("cannot reach the host ({last})"))
}

fn str_of(v: &Json, k: &str) -> String {
    v[k].as_str().unwrap_or_default().to_string()
}

impl Client {
    pub fn connect(opts: &ConnectOpts) -> Result<(Client, Welcome), String> {
        let cfg = tls::client_config(&opts.fp)?;
        let sock = dial(opts)?;
        let name = ServerName::try_from("scrub-host").map_err(|e| e.to_string())?;
        let cc = ClientConnection::new(cfg, name).map_err(|e| e.to_string())?;
        let (link, mut reader) = Link::new(sock, cc.into()).map_err(|e| format!("connection failed: {e}"))?;
        reader.set_timeout(Some(Duration::from_secs(10)));
        let mut hello = json!({"t": "hello", "v": PROTOCOL_V, "name": opts.name});
        if let Some(t) = &opts.pair_token {
            hello["pair"] = Json::String(t.clone());
        } else if let Some(c) = &opts.creds {
            hello["device"] = Json::String(c.device.clone());
        } else {
            return Err("neither a pairing token nor device credentials were given".into());
        }
        link.send_line(&hello.to_string()).map_err(|e| format!("connection failed: {e}"))?;
        let read = |r: &mut crate::net::LinkReader| -> Result<Json, String> {
            let l = r.read_line().map_err(|e| format!("the host did not answer ({e}); is the certificate the one from the link?"))?.ok_or("the host closed the connection")?;
            serde_json::from_str::<Json>(&l).map_err(|e| format!("bad answer from the host: {e}"))
        };
        let mut m = read(&mut reader)?;
        let mut paired = None;
        match m["t"].as_str() {
            Some("paired") => {
                paired = Some(Credentials { device: str_of(&m, "device"), secret: unhex(m["secret"].as_str().unwrap_or("")).ok_or("bad secret from the host")? });
                m = read(&mut reader)?;
            }
            Some("challenge") => {
                let c = opts.creds.as_ref().ok_or("the host asked for credentials")?;
                let nonce = unhex(m["nonce"].as_str().unwrap_or("")).ok_or("bad challenge")?;
                let mut msg = nonce;
                msg.extend_from_slice(&unhex(&opts.fp).ok_or("bad fingerprint")?);
                msg.extend_from_slice(MAC_CONTEXT);
                let tag = hmac::sign(&hmac::Key::new(hmac::HMAC_SHA256, &c.secret), &msg);
                link.send_line(&json!({"t": "auth", "mac": hex(tag.as_ref())}).to_string()).map_err(|e| e.to_string())?;
                m = read(&mut reader)?;
            }
            _ => {}
        }
        if m["t"] == "denied" {
            return Err(str_of(&m, "reason"));
        }
        if m["t"] != "ready" {
            return Err("unexpected answer from the host".into());
        }
        let welcome = Welcome { role: Role::parse(m["role"].as_str().unwrap_or("view")).unwrap_or(Role::View), host: m["host"].clone(), conn: m["conn"].as_u64().unwrap_or(0), paired };
        reader.set_timeout(Some(Duration::from_secs(45)));

        let pending: Pending = Arc::new(Mutex::new(HashMap::new()));
        let closed = Arc::new(AtomicBool::new(false));
        let (etx, erx) = crossbeam_channel::unbounded();
        {
            let (pending, closed, link) = (pending.clone(), closed.clone(), link.clone());
            std::thread::Builder::new()
                .name("sync-client-read".into())
                .spawn(move || {
                    loop {
                        match reader.read_line() {
                            Ok(Some(line)) => {
                                let Ok(v) = serde_json::from_str::<Json>(&line) else { continue };
                                if let Some(ev) = v["event"].as_str() {
                                    let _ = etx.send((ev.to_string(), v["params"].clone()));
                                } else if let Some(id) = v["id"].as_u64() {
                                    let tx = pending.lock().unwrap().remove(&id);
                                    if let Some(tx) = tx {
                                        let r = match v.get("error") {
                                            Some(e) if !e.is_null() => Err(RpcErr { code: str_of(e, "code"), message: str_of(e, "message") }),
                                            _ => Ok(v["result"].clone()),
                                        };
                                        let _ = tx.send(r);
                                    }
                                }
                            }
                            _ => break,
                        }
                    }
                    closed.store(true, Ordering::SeqCst);
                    link.close();
                    for (_, tx) in pending.lock().unwrap().drain() {
                        let _ = tx.send(Err(RpcErr { code: "E_DISCONNECTED".into(), message: "the connection to the host ended".into() }));
                    }
                })
                .map_err(|e| e.to_string())?;
        }
        {
            let (link, closed) = (link.clone(), closed.clone());
            std::thread::Builder::new()
                .name("sync-client-ping".into())
                .spawn(move || {
                    while !closed.load(Ordering::SeqCst) {
                        for _ in 0..30 {
                            if closed.load(Ordering::SeqCst) {
                                return;
                            }
                            std::thread::sleep(Duration::from_millis(500));
                        }
                        if link.send_line("{\"t\":\"ping\"}").is_err() {
                            return;
                        }
                    }
                })
                .map_err(|e| e.to_string())?;
        }
        Ok((Client { link, pending, next: AtomicU64::new(1), closed, events: erx }, welcome))
    }

    pub fn request(&self, method: &str, params: Json, timeout: Duration) -> Result<Json, RpcErr> {
        if self.closed.load(Ordering::SeqCst) {
            return Err(RpcErr { code: "E_DISCONNECTED".into(), message: "the connection to the host ended".into() });
        }
        let id = self.next.fetch_add(1, Ordering::SeqCst);
        let (tx, rx) = crossbeam_channel::bounded(1);
        self.pending.lock().unwrap().insert(id, tx);
        if let Err(e) = self.link.send_line(&json!({"id": id, "method": method, "params": params}).to_string()) {
            self.pending.lock().unwrap().remove(&id);
            return Err(RpcErr { code: "E_DISCONNECTED".into(), message: e.to_string() });
        }
        match rx.recv_timeout(timeout) {
            Ok(r) => r,
            Err(_) => {
                self.pending.lock().unwrap().remove(&id);
                Err(RpcErr { code: "E_TIMEOUT".into(), message: format!("{method} did not answer within {} s", timeout.as_secs()) })
            }
        }
    }

    pub fn is_closed(&self) -> bool {
        self.closed.load(Ordering::SeqCst)
    }

    pub fn close(&self) {
        self.link.close();
    }
}

impl Drop for Client {
    fn drop(&mut self) {
        self.link.close();
    }
}
