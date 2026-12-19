//! `scrub host`: share folders from this machine without the desktop app (a headless host). Prints a pairing link;
//! stdin accepts `pair [control|view]`, `devices`, `revoke <id>` and `quit`.

use crate::events::Sink;
use crate::serve::Server;
use serde_json::{Value as Json, json};
use std::io::BufRead;
use std::path::PathBuf;
use std::sync::Arc;

struct Printer;
impl Sink for Printer {
    fn emit(&self, event: &str, _params: Json) {
        if event == "host.changed" {
            println!("[host] devices changed (type 'devices' to list)");
        }
    }
}

pub struct HostArgs {
    pub roots: Vec<PathBuf>,
    pub bind: String,
    pub port: Option<u16>,
    pub name: Option<String>,
    pub role: String,
    pub no_pair: bool,
}

fn show_devices(st: &Json) {
    let devs = st["devices"].as_array().cloned().unwrap_or_default();
    if devs.is_empty() {
        println!("no paired devices yet");
    }
    for d in devs {
        println!("  {}  {}  [{}]  {}", d["id"].as_str().unwrap_or(""), d["name"].as_str().unwrap_or(""), d["role"].as_str().unwrap_or(""), if d["connected"].as_bool() == Some(true) { "connected" } else { "offline" });
    }
}

pub fn run_host(a: HostArgs) -> i32 {
    let server = Server::new(Arc::new(Printer));
    let mut p = json!({"roots": a.roots.iter().map(|r| crate::util::path_str(&crate::util::absolute(r))).collect::<Vec<_>>(), "bind": a.bind});
    if let Some(port) = a.port {
        p["port"] = json!(port);
    }
    if let Some(n) = &a.name {
        p["name"] = json!(n);
    }
    let st = match server.call_local("host.start", &p) {
        Ok(v) => v,
        Err((_, m)) => {
            eprintln!("scrub host: {m}");
            return 1;
        }
    };
    println!("Hosting '{}' on port {} ({}).", st["name"].as_str().unwrap_or(""), st["port"], if a.bind == "local" { "this machine only" } else { "every network interface" });
    println!("Shared folders: {}", st["roots"].as_array().map(|r| r.iter().filter_map(|x| x.as_str()).collect::<Vec<_>>().join(", ")).unwrap_or_default());
    println!("Certificate fingerprint: {}", st["fingerprint"].as_str().unwrap_or(""));
    if let Some(w) = st["warning"].as_str() {
        println!("warning: {w}");
    }
    let pair = |role: &str| match server.call_local("host.newPairing", &json!({"role": role})) {
        Ok(v) => println!("Pairing link ({role}, valid 10 minutes, works once):\n{}", v["link"].as_str().unwrap_or("")),
        Err((_, m)) => eprintln!("cannot make a pairing link: {m}"),
    };
    if !a.no_pair {
        pair(&a.role);
    }
    println!("Commands: pair [control|view], devices, revoke <id>, quit");
    let stdin = std::io::stdin();
    for line in stdin.lock().lines() {
        let Ok(line) = line else { break };
        let mut it = line.split_whitespace();
        match it.next() {
            Some("pair") => pair(it.next().unwrap_or("control")),
            Some("devices") => show_devices(&server.call_local("host.status", &json!({})).unwrap_or(json!({}))),
            Some("revoke") => match it.next() {
                Some(id) => println!("{}", if server.call_local("host.revoke", &json!({"device": id})).map(|v| v["revoked"] == true).unwrap_or(false) { "revoked" } else { "no such device" }),
                None => println!("usage: revoke <device id>"),
            },
            Some("quit") | Some("exit") => {
                server.shutdown();
                return 0;
            }
            Some(other) => println!("unknown command '{other}'"),
            None => {}
        }
    }
    // stdin closed (started without a terminal): keep serving until the process is stopped
    loop {
        std::thread::sleep(std::time::Duration::from_secs(3600));
    }
}
