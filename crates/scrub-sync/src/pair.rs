//! Pairing: one-time tokens, the pairing link, and the host's list of paired devices.
//!
//! A pairing link carries everything a new device needs and nothing that outlives it: the host's addresses and port,
//! the SHA-256 fingerprint of the host's TLS certificate (the device pins it, so nobody can sit in the middle) and a
//! one-time token. Showing the link to the person at the other device is the out-of-band step. The first connection
//! trades the token for a device id and a long secret; later connections prove they hold the secret with an HMAC over
//! a fresh nonce, so the secret itself never crosses the wire again.

use ring::rand::{SecureRandom, SystemRandom};
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::path::{Path, PathBuf};
use std::sync::Mutex;
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

pub const TOKEN_TTL: Duration = Duration::from_secs(10 * 60);

pub fn random_bytes(n: usize) -> Vec<u8> {
    let mut v = vec![0u8; n];
    SystemRandom::new().fill(&mut v).expect("the system random generator failed");
    v
}

pub fn hex(b: &[u8]) -> String {
    let mut s = String::with_capacity(b.len() * 2);
    for x in b {
        s.push_str(&format!("{x:02x}"));
    }
    s
}

pub fn unhex(s: &str) -> Option<Vec<u8>> {
    if s.len() % 2 != 0 || !s.is_ascii() {
        return None;
    }
    (0..s.len()).step_by(2).map(|i| u8::from_str_radix(&s[i..i + 2], 16).ok()).collect()
}

pub fn now_ms() -> u64 {
    SystemTime::now().duration_since(UNIX_EPOCH).map(|d| d.as_millis() as u64).unwrap_or(0)
}

/// Equality that does not stop at the first differing byte.
pub fn ct_eq(a: &[u8], b: &[u8]) -> bool {
    if a.len() != b.len() {
        return false;
    }
    a.iter().zip(b).fold(0u8, |acc, (x, y)| acc | (x ^ y)) == 0
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Role {
    /// Edit, run, terminal: everything the host can do.
    Control,
    /// Read only: open documents and see results.
    View,
}

impl Role {
    pub fn as_str(self) -> &'static str {
        match self {
            Role::Control => "control",
            Role::View => "view",
        }
    }
    pub fn parse(s: &str) -> Option<Role> {
        match s {
            "control" => Some(Role::Control),
            "view" => Some(Role::View),
            _ => None,
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// the link

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct PairLink {
    pub hosts: Vec<String>,
    pub port: u16,
    pub fp: String,
    pub token: String,
    pub name: String,
}

fn enc(s: &str) -> String {
    let mut o = String::new();
    for b in s.bytes() {
        if b.is_ascii_alphanumeric() || b"-_.~".contains(&b) {
            o.push(b as char);
        } else {
            o.push_str(&format!("%{b:02X}"));
        }
    }
    o
}

fn dec(s: &str) -> String {
    let b = s.as_bytes();
    let mut o = Vec::with_capacity(b.len());
    let mut i = 0;
    while i < b.len() {
        if b[i] == b'%' && i + 2 < b.len() {
            if let Some(v) = std::str::from_utf8(&b[i + 1..i + 3]).ok().and_then(|h| u8::from_str_radix(h, 16).ok()) {
                o.push(v);
                i += 3;
                continue;
            }
        }
        o.push(b[i]);
        i += 1;
    }
    String::from_utf8_lossy(&o).into_owned()
}

impl PairLink {
    pub fn to_string(&self) -> String {
        format!("scrub://pair?h={}&p={}&fp={}&t={}&n={}", self.hosts.iter().map(|h| enc(h)).collect::<Vec<_>>().join(","), self.port, self.fp, self.token, enc(&self.name))
    }

    pub fn parse(s: &str) -> Result<PairLink, String> {
        let s = s.trim();
        let q = s.strip_prefix("scrub://pair?").ok_or("a pairing link starts with scrub://pair?")?;
        let mut m: HashMap<&str, String> = HashMap::new();
        for kv in q.split('&') {
            if let Some((k, v)) = kv.split_once('=') {
                m.insert(k, v.to_string());
            }
        }
        let hosts: Vec<String> = m.get("h").ok_or("the link has no host address")?.split(',').filter(|x| !x.is_empty()).map(dec).collect();
        if hosts.is_empty() {
            return Err("the link has no host address".into());
        }
        let port: u16 = m.get("p").and_then(|p| p.parse().ok()).ok_or("the link has no valid port")?;
        let fp = m.get("fp").cloned().ok_or("the link has no certificate fingerprint")?.to_lowercase();
        if fp.len() != 64 || unhex(&fp).is_none() {
            return Err("the certificate fingerprint in the link is not valid".into());
        }
        let token = m.get("t").cloned().unwrap_or_default();
        Ok(PairLink { hosts, port, fp, token, name: m.get("n").map(|n| dec(n)).unwrap_or_default() })
    }
}

// ---------------------------------------------------------------------------------------------------------------
// tokens and devices (host side)

#[derive(Debug, Clone)]
pub struct Device {
    pub id: String,
    pub name: String,
    pub role: Role,
    pub secret: Vec<u8>,
    pub created_ms: u64,
    pub last_seen_ms: u64,
}

impl Device {
    pub fn public_json(&self, connected: bool) -> Json {
        json!({"id": self.id, "name": self.name, "role": self.role.as_str(), "created": self.created_ms, "lastSeen": self.last_seen_ms, "connected": connected})
    }
}

pub struct DeviceDb {
    file: PathBuf,
    devices: Mutex<Vec<Device>>,
    tokens: Mutex<HashMap<String, (Role, Instant)>>,
}

impl DeviceDb {
    pub fn open(dir: &Path) -> DeviceDb {
        let file = dir.join("devices.json");
        let devices = std::fs::read_to_string(&file)
            .ok()
            .and_then(|s| serde_json::from_str::<Json>(&s).ok())
            .and_then(|v| v.as_array().cloned())
            .map(|a| {
                a.iter()
                    .filter_map(|d| {
                        Some(Device {
                            id: d["id"].as_str()?.to_string(),
                            name: d["name"].as_str().unwrap_or("device").to_string(),
                            role: Role::parse(d["role"].as_str()?)?,
                            secret: unhex(d["secret"].as_str()?)?,
                            created_ms: d["created"].as_u64().unwrap_or(0),
                            last_seen_ms: d["lastSeen"].as_u64().unwrap_or(0),
                        })
                    })
                    .collect()
            })
            .unwrap_or_default();
        DeviceDb { file, devices: Mutex::new(devices), tokens: Mutex::new(HashMap::new()) }
    }

    fn save(&self, devices: &[Device]) {
        let arr: Vec<Json> = devices
            .iter()
            .map(|d| json!({"id": d.id, "name": d.name, "role": d.role.as_str(), "secret": hex(&d.secret), "created": d.created_ms, "lastSeen": d.last_seen_ms}))
            .collect();
        if let Some(dir) = self.file.parent() {
            let _ = std::fs::create_dir_all(dir);
        }
        let tmp = self.file.with_extension("json.tmp");
        if std::fs::write(&tmp, serde_json::to_vec_pretty(&arr).unwrap_or_default()).is_ok() {
            let _ = std::fs::rename(&tmp, &self.file);
        }
    }

    /// A fresh one-time token (128 bits) for a device that will get `role`.
    pub fn new_token(&self, role: Role) -> String {
        let t = hex(&random_bytes(16));
        let mut tokens = self.tokens.lock().unwrap();
        tokens.retain(|_, (_, at)| at.elapsed() < TOKEN_TTL);
        tokens.insert(t.clone(), (role, Instant::now()));
        t
    }

    /// Trades a token for a new device. The token is consumed whether or not the rest works out.
    pub fn redeem(&self, token: &str, name: &str) -> Option<Device> {
        let role = {
            let mut tokens = self.tokens.lock().unwrap();
            tokens.retain(|_, (_, at)| at.elapsed() < TOKEN_TTL);
            // compare every stored token in constant time, then remove the match
            let found = tokens.keys().find(|k| ct_eq(k.as_bytes(), token.as_bytes())).cloned();
            found.and_then(|k| tokens.remove(&k)).map(|(r, _)| r)?
        };
        let now = now_ms();
        let name: String = name.chars().filter(|c| !c.is_control()).take(60).collect();
        let d = Device { id: hex(&random_bytes(8)), name: if name.trim().is_empty() { "device".into() } else { name }, role, secret: random_bytes(32), created_ms: now, last_seen_ms: now };
        let mut all = self.devices.lock().unwrap();
        all.push(d.clone());
        self.save(&all);
        Some(d)
    }

    pub fn find(&self, id: &str) -> Option<Device> {
        self.devices.lock().unwrap().iter().find(|d| d.id == id).cloned()
    }

    pub fn touch(&self, id: &str) {
        let mut all = self.devices.lock().unwrap();
        if let Some(d) = all.iter_mut().find(|d| d.id == id) {
            d.last_seen_ms = now_ms();
        }
        self.save(&all);
    }

    pub fn revoke(&self, id: &str) -> bool {
        let mut all = self.devices.lock().unwrap();
        let n = all.len();
        all.retain(|d| d.id != id);
        let changed = all.len() != n;
        if changed {
            self.save(&all);
        }
        changed
    }

    pub fn list(&self) -> Vec<Device> {
        self.devices.lock().unwrap().clone()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn link_round_trip() {
        let l = PairLink { hosts: vec!["192.168.2.5".into(), "my pc.local".into()], port: 47615, fp: "ab".repeat(32), token: "t0ken".into(), name: "Desk & Co".into() };
        let s = l.to_string();
        assert!(s.starts_with("scrub://pair?h="));
        assert!(!s.contains(' '));
        assert_eq!(PairLink::parse(&s).unwrap(), l);
        assert!(PairLink::parse("https://x").is_err());
        assert!(PairLink::parse("scrub://pair?h=a&p=1&fp=zz&t=x").is_err());
        assert!(PairLink::parse(&format!("scrub://pair?p=1&fp={}&t=x", "ab".repeat(32))).is_err());
    }

    #[test]
    fn tokens_are_single_use_and_devices_persist() {
        let dir = tempfile::tempdir().unwrap();
        let db = DeviceDb::open(dir.path());
        let t = db.new_token(Role::View);
        assert!(db.redeem("wrong", "x").is_none());
        let d = db.redeem(&t, "Laptop").unwrap();
        assert_eq!((d.role, d.name.as_str()), (Role::View, "Laptop"));
        assert!(db.redeem(&t, "again").is_none(), "a token works once");
        let again = DeviceDb::open(dir.path());
        assert_eq!(again.find(&d.id).unwrap().secret, d.secret);
        assert!(again.revoke(&d.id));
        assert!(DeviceDb::open(dir.path()).list().is_empty());
    }

    #[test]
    fn hex_and_ct_eq() {
        assert_eq!(unhex(&hex(&[0, 255, 16])).unwrap(), vec![0, 255, 16]);
        assert!(unhex("abc").is_none());
        assert!(ct_eq(b"abc", b"abc") && !ct_eq(b"abc", b"abd") && !ct_eq(b"ab", b"abc"));
    }
}
