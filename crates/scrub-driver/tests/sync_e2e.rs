//! End to end with real processes: a headless host (`scrub host`), an AI assistant connected to it through
//! `scrub mcp --connect`, and a second device that watches the assistant edit live.

use scrub_sync::client::{Client, ConnectOpts};
use scrub_sync::ot::{TextOp, from_u16, to_u16};
use scrub_sync::pair::PairLink;
use serde_json::{Value as Json, json};
use std::io::{BufRead, BufReader, Write};
use std::path::{Path, PathBuf};
use std::process::{Child, ChildStdin, Command, Stdio};
use std::time::{Duration, Instant};

fn scrub() -> PathBuf {
    PathBuf::from(env!("CARGO_BIN_EXE_scrub"))
}

fn home() -> PathBuf {
    Path::new(env!("CARGO_MANIFEST_DIR")).join("..").join("..")
}

struct Proc {
    child: Child,
    stdin: ChildStdin,
    lines: crossbeam_channel::Receiver<String>,
}

impl Proc {
    fn spawn(args: &[&str], config: &Path) -> Proc {
        let mut child = Command::new(scrub())
            .args(args)
            .env("SCRUB_CONFIG_DIR", config)
            .env("SCRUB_HOME", home())
            .stdin(Stdio::piped())
            .stdout(Stdio::piped())
            .stderr(Stdio::null())
            .spawn()
            .expect("start scrub");
        let stdin = child.stdin.take().unwrap();
        let out = child.stdout.take().unwrap();
        let (tx, rx) = crossbeam_channel::unbounded();
        std::thread::spawn(move || {
            for l in BufReader::new(out).lines().map_while(Result::ok) {
                if tx.send(l).is_err() {
                    break;
                }
            }
        });
        Proc { child, stdin, lines: rx }
    }

    fn send(&mut self, line: &str) {
        writeln!(self.stdin, "{line}").unwrap();
        self.stdin.flush().unwrap();
    }

    fn next_line(&self, secs: u64) -> String {
        self.lines.recv_timeout(Duration::from_secs(secs)).expect("the process printed nothing in time")
    }

    fn line_starting(&self, prefix: &str, secs: u64) -> String {
        let t = Instant::now();
        loop {
            let l = self.next_line(secs.saturating_sub(t.elapsed().as_secs()).max(1));
            if l.starts_with(prefix) {
                return l;
            }
        }
    }
}

impl Drop for Proc {
    fn drop(&mut self) {
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}

/// The pairing link printed after "Pairing link".
fn read_link(p: &Proc) -> String {
    p.line_starting("Pairing link", 20);
    p.next_line(5)
}

struct Mcp {
    p: Proc,
    next: u64,
}

impl Mcp {
    fn rpc(&mut self, method: &str, params: Json) -> Json {
        self.next += 1;
        let id = self.next;
        self.p.send(&json!({"jsonrpc": "2.0", "id": id, "method": method, "params": params}).to_string());
        loop {
            let l = self.p.next_line(240);
            let v: Json = serde_json::from_str(&l).unwrap_or_else(|_| panic!("not JSON on the MCP stdout: {l}"));
            if v["id"] == id {
                assert!(v.get("error").is_none(), "{method}: {}", v["error"]);
                return v["result"].clone();
            }
        }
    }

    fn tool(&mut self, name: &str, args: Json) -> (String, bool) {
        let r = self.rpc("tools/call", json!({"name": name, "arguments": args}));
        (r["content"][0]["text"].as_str().unwrap_or("").to_string(), r["isError"].as_bool().unwrap_or(false))
    }
}

fn next_event(c: &Client, name: &str, secs: u64) -> Json {
    let t = Instant::now();
    loop {
        let left = Duration::from_secs(secs).saturating_sub(t.elapsed());
        let (n, p) = c.events.recv_timeout(left).unwrap_or_else(|_| panic!("no '{name}' event"));
        if n == name {
            return p;
        }
    }
}

#[test]
fn assistant_edits_and_runs_on_the_host_while_a_second_device_watches() {
    let work = tempfile::tempdir().unwrap();
    let (share, cfg_host, cfg_mcp) = (work.path().join("share"), work.path().join("cfg-host"), work.path().join("cfg-mcp"));
    for d in [&share, &cfg_host, &cfg_mcp] {
        std::fs::create_dir_all(d).unwrap();
    }
    let file = share.join("calc.scrub");
    std::fs::write(&file, "say \"one\";\n").unwrap();
    let f = file.to_string_lossy().into_owned();

    // the host
    let mut host = Proc::spawn(&["host", "--root", &share.to_string_lossy(), "--bind", "local", "--port", "0", "--name", "e2e-host"], &cfg_host);
    let link_mcp = read_link(&host);
    assert!(link_mcp.starts_with("scrub://pair?"), "{link_mcp}");

    // a second device (this test) pairs with a second link and opens the file
    host.send("pair control");
    let l = PairLink::parse(&read_link(&host)).unwrap();
    let (watcher, _) = Client::connect(&ConnectOpts { hosts: l.hosts, port: l.port, fp: l.fp, name: "Watcher".into(), creds: None, pair_token: Some(l.token) }).unwrap();
    let open = watcher.request("doc.open", json!({"path": f}), Duration::from_secs(10)).unwrap();
    assert_eq!(open["text"], "say \"one\";\n");
    let mut mirror = to_u16(open["text"].as_str().unwrap());

    // the assistant connects as a device through MCP
    let mut mcp = Mcp { p: Proc::spawn(&["mcp", "--connect", &link_mcp], &cfg_mcp), next: 0 };
    let init = mcp.rpc("initialize", json!({"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "e2e", "version": "1"}}));
    assert_eq!(init["serverInfo"]["name"], "scrub");
    assert!(init["instructions"].as_str().unwrap().contains("connected to e2e-host"), "{}", init["instructions"]);
    mcp.p.send(&json!({"jsonrpc": "2.0", "method": "notifications/initialized"}).to_string());
    let tools = mcp.rpc("tools/list", json!({}));
    assert!(tools["tools"].as_array().unwrap().iter().any(|t| t["name"] == "scrub_run"));
    assert_eq!(mcp.rpc("ping", json!({})), json!({}));
    assert!(mcp.rpc("resources/list", json!({}))["resources"].as_array().unwrap().iter().any(|r| r["uri"] == "scrub://docs/language-tour"));

    // the assistant edits; the second device sees the operation arrive and ends up with the same text
    let (t, err) = mcp.tool("scrub_edit_file", json!({"path": "calc.scrub", "old_text": "say \"one\";", "new_text": "say \"one\";\nsay \"two\";"}));
    assert!(!err, "{t}");
    let ev = next_event(&watcher, "doc.op", 10);
    mirror = TextOp::from_json(&ev["ops"]).unwrap().apply(&mirror).unwrap();
    assert_eq!(from_u16(&mirror), "say \"one\";\nsay \"two\";\n");
    assert_eq!(std::fs::read_to_string(&file).unwrap(), "say \"one\";\nsay \"two\";\n");
    let saved = next_event(&watcher, "doc.saved", 10);
    assert_eq!(saved["rev"], ev["rev"]);

    // the assistant checks and runs the code on the host
    let (t, err) = mcp.tool("scrub_check", json!({"path": "calc.scrub"}));
    assert!(!err && t == "no problems", "{t}");
    let (t, err) = mcp.tool("scrub_run", json!({"path": "calc.scrub"}));
    assert!(!err, "{t}");
    assert!(t.contains("ok (exit code 0") && t.contains("one") && t.contains("two"), "{t}");

    // outside the share is off limits, and a broken program is reported with its position
    let (t, err) = mcp.tool("scrub_read_file", json!({"path": share.join("..").join("cfg-host").join("sync").join("host-key.pem").to_string_lossy()}));
    assert!(err && t.contains("E_FORBIDDEN"), "{t}");
    let (t, _) = mcp.tool("scrub_run", json!({"code": "say nope;\n"}));
    assert!(t.contains("FAILED") && t.contains("error["), "{t}");

    // reconnecting by the saved name works without a new link
    drop(mcp);
    let mut again = Mcp { p: Proc::spawn(&["mcp", "--connect", "e2e-host"], &cfg_mcp), next: 0 };
    again.rpc("initialize", json!({"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "e2e", "version": "1"}}));
    let (t, err) = again.tool("scrub_read_file", json!({"path": "calc.scrub"}));
    assert!(!err && t == "say \"one\";\nsay \"two\";\n", "{t}");
    let (t, _) = again.tool("scrub_status", json!({}));
    assert!(t.contains("connected to e2e-host as control"), "{t}");

    host.send("quit");
}
