//! Integrated terminals: pseudo consoles (ConPTY on Windows) streamed to the app as `pty.data` events.

use crate::config::TerminalCfg;
use crate::events::Sink;
use crate::proc;
use crate::util::{Utf8Chunker, find_in_path, path_str};
use portable_pty::{ChildKiller, CommandBuilder, MasterPty, PtySize, native_pty_system};
use serde_json::{Value as Json, json};
use std::collections::HashMap;
use std::io::{Read, Write};
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Duration;

pub struct ShellSpec {
    pub path: PathBuf,
    pub args: Vec<String>,
}

fn git_bash() -> Option<PathBuf> {
    if !cfg!(windows) {
        return None;
    }
    let mut cands = vec![];
    for var in ["ProgramFiles", "ProgramFiles(x86)", "ProgramW6432"] {
        if let Some(pf) = std::env::var_os(var) {
            cands.push(PathBuf::from(pf).join("Git").join("bin").join("bash.exe"));
        }
    }
    if let Some(l) = std::env::var_os("LOCALAPPDATA") {
        cands.push(PathBuf::from(l).join("Programs").join("Git").join("bin").join("bash.exe"));
    }
    // `git` on PATH -> <root>\cmd\git.exe -> <root>\bin\bash.exe (never PATH's bash.exe: that may be the WSL launcher)
    if let Some(g) = find_in_path("git") {
        if let Some(root) = g.parent().and_then(|p| p.parent()) {
            cands.push(root.join("bin").join("bash.exe"));
        }
    }
    cands.into_iter().find(|p| p.is_file())
}

fn windows_system_shell() -> PathBuf {
    find_in_path("powershell.exe").or_else(|| find_in_path("cmd.exe")).unwrap_or_else(|| PathBuf::from("cmd.exe"))
}

fn is_bash(p: &Path) -> bool {
    p.file_stem().is_some_and(|s| s.to_string_lossy().eq_ignore_ascii_case("bash"))
}

/// `requested`: the `shell` param of `pty.open` (None = use `[terminal]`). "auto" = Git Bash if installed on Windows,
/// else PowerShell/cmd (macOS: $SHELL or zsh).
pub fn resolve_shell(requested: Option<&str>, cfg: &TerminalCfg) -> Result<ShellSpec, String> {
    let spec = requested.filter(|s| !s.trim().is_empty()).unwrap_or(&cfg.shell).trim().to_string();
    let user_args = if requested.is_none() || requested == Some(cfg.shell.as_str()) { cfg.args.clone() } else { vec![] };
    let lower = spec.to_ascii_lowercase();
    let path: PathBuf = match lower.as_str() {
        "auto" | "" => {
            if cfg!(windows) {
                git_bash().unwrap_or_else(windows_system_shell)
            } else {
                std::env::var("SHELL")
                    .ok()
                    .filter(|s| Path::new(s).is_file())
                    .map(PathBuf::from)
                    .unwrap_or_else(|| PathBuf::from(if cfg!(target_os = "macos") { "/bin/zsh" } else { "/bin/bash" }))
            }
        }
        "git-bash" | "gitbash" | "git" => git_bash().ok_or("Git Bash is not installed")?,
        "powershell" | "pwsh" | "cmd" | "bash" | "zsh" | "sh" | "fish" => {
            let name = if cfg!(windows) && lower != "bash" { format!("{lower}.exe") } else { lower.clone() };
            if lower == "bash" && cfg!(windows) {
                git_bash().ok_or("Git Bash is not installed")?
            } else {
                find_in_path(&name).ok_or_else(|| format!("shell '{spec}' not found on PATH"))?
            }
        }
        _ => {
            let p = PathBuf::from(&spec);
            if p.is_file() { p } else { find_in_path(&spec).ok_or_else(|| format!("shell '{spec}' not found"))? }
        }
    };
    let args = if !user_args.is_empty() {
        user_args
    } else if is_bash(&path) && cfg!(windows) {
        vec!["--login".into(), "-i".into()]
    } else if cfg!(target_os = "macos") && path.file_stem().is_some_and(|s| s == "zsh" || s == "bash") {
        vec!["-l".into()]
    } else {
        vec![]
    };
    Ok(ShellSpec { path, args })
}

enum WriterMsg {
    Data(Vec<u8>),
    Stop,
}

struct PtySession {
    pid: u32,
    tx: crossbeam_channel::Sender<WriterMsg>,
    master: Arc<Mutex<Option<Box<dyn MasterPty + Send>>>>,
    killer: Mutex<Box<dyn ChildKiller + Send + Sync>>,
}

pub struct PtyManager {
    sessions: Arc<Mutex<HashMap<String, Arc<PtySession>>>>,
    sink: Arc<dyn Sink>,
}

impl PtyManager {
    pub fn new(sink: Arc<dyn Sink>) -> PtyManager {
        PtyManager { sessions: Arc::new(Mutex::new(HashMap::new())), sink }
    }

    pub fn open(&self, id: &str, shell: Option<&str>, cwd: Option<&Path>, cols: u16, rows: u16, cfg: &TerminalCfg, home: Option<&Path>) -> Result<Json, String> {
        if self.sessions.lock().unwrap().contains_key(id) {
            return Err(format!("terminal '{id}' is already open"));
        }
        let sh = resolve_shell(shell, cfg)?;
        let system = native_pty_system();
        let pair = system
            .openpty(PtySize { rows: rows.max(1), cols: cols.max(1), pixel_width: 0, pixel_height: 0 })
            .map_err(|e| format!("cannot open a pseudo terminal: {e}"))?;
        let mut cmd = CommandBuilder::new(&sh.path);
        cmd.args(&sh.args);
        let start = cwd.filter(|p| p.is_dir()).map(Path::to_path_buf).or_else(dirs::home_dir).or_else(|| std::env::current_dir().ok());
        if let Some(d) = &start {
            cmd.cwd(d);
        }
        cmd.env("TERM", "xterm-256color");
        cmd.env("COLORTERM", "truecolor");
        if let Some(h) = home {
            cmd.env("SCRUB_HOME", h);
        }
        // `scrub` itself is usable from the integrated terminal
        if let Some(dir) = std::env::current_exe().ok().and_then(|e| e.parent().map(Path::to_path_buf)) {
            let sep = if cfg!(windows) { ";" } else { ":" };
            let cur = std::env::var("PATH").unwrap_or_default();
            cmd.env("PATH", format!("{}{sep}{cur}", dir.display()));
        }
        let mut child = pair.slave.spawn_command(cmd).map_err(|e| format!("cannot start {}: {e}", sh.path.display()))?;
        drop(pair.slave);
        let pid = child.process_id().unwrap_or(0);
        if pid != 0 {
            proc::adopt_helper(pid);
        }
        let mut reader = pair.master.try_clone_reader().map_err(|e| e.to_string())?;
        let mut writer = pair.master.take_writer().map_err(|e| e.to_string())?;
        let killer = child.clone_killer();
        let master: Arc<Mutex<Option<Box<dyn MasterPty + Send>>>> = Arc::new(Mutex::new(Some(pair.master)));
        let (tx, rx) = crossbeam_channel::unbounded::<WriterMsg>();
        std::thread::spawn(move || {
            while let Ok(m) = rx.recv() {
                match m {
                    WriterMsg::Data(d) => {
                        if writer.write_all(&d).is_err() || writer.flush().is_err() {
                            break;
                        }
                    }
                    WriterMsg::Stop => break,
                }
            }
        });
        let reader_done = Arc::new(AtomicBool::new(false));
        let (sink, sid, rd) = (self.sink.clone(), id.to_string(), reader_done.clone());
        let reader_thread = std::thread::spawn(move || {
            let mut buf = vec![0u8; 16 * 1024];
            let mut dec = Utf8Chunker::default();
            while let Ok(n) = reader.read(&mut buf) {
                if n == 0 {
                    break;
                }
                let text = dec.push(&buf[..n]);
                if !text.is_empty() {
                    sink.emit("pty.data", json!({"id": sid, "data": text}));
                }
            }
            let rest = dec.finish();
            if !rest.is_empty() {
                sink.emit("pty.data", json!({"id": sid, "data": rest}));
            }
            rd.store(true, Ordering::SeqCst);
        });
        let session = Arc::new(PtySession { pid, tx, master: master.clone(), killer: Mutex::new(killer) });
        self.sessions.lock().unwrap().insert(id.to_string(), session.clone());
        // waiter: the child's exit closes the pseudo console, flushes the reader and reports pty.exit
        let (sink, sid, sessions) = (self.sink.clone(), id.to_string(), self.sessions.clone());
        std::thread::spawn(move || {
            let code = child.wait().map(|s| s.exit_code() as i64).unwrap_or(-1);
            // give the reader a moment to drain what the shell printed last, then close the console to end it
            for _ in 0..30 {
                if reader_done.load(Ordering::SeqCst) {
                    break;
                }
                std::thread::sleep(Duration::from_millis(10));
            }
            let _ = session.tx.send(WriterMsg::Stop);
            *master.lock().unwrap() = None;
            let _ = reader_thread.join();
            sessions.lock().unwrap().remove(&sid);
            sink.emit("pty.exit", json!({"id": sid, "code": code}));
        });
        Ok(json!({"pid": pid, "shell": path_str(&sh.path)}))
    }

    fn get(&self, id: &str) -> Result<Arc<PtySession>, String> {
        self.sessions.lock().unwrap().get(id).cloned().ok_or_else(|| format!("no terminal '{id}'"))
    }

    pub fn write(&self, id: &str, data: &str) -> Result<(), String> {
        self.get(id)?.tx.send(WriterMsg::Data(data.as_bytes().to_vec())).map_err(|_| "terminal closed".to_string())
    }

    pub fn resize(&self, id: &str, cols: u16, rows: u16) -> Result<(), String> {
        let s = self.get(id)?;
        let m = s.master.lock().unwrap();
        match m.as_ref() {
            Some(m) => m.resize(PtySize { rows: rows.max(1), cols: cols.max(1), pixel_width: 0, pixel_height: 0 }).map_err(|e| e.to_string()),
            None => Err("terminal closed".into()),
        }
    }

    pub fn close(&self, id: &str) -> Result<(), String> {
        let s = self.get(id)?;
        let _ = s.killer.lock().unwrap().kill();
        Ok(())
    }

    pub fn pid(&self, id: &str) -> Option<u32> {
        self.sessions.lock().unwrap().get(id).map(|s| s.pid)
    }

    /// Kill every terminal and wait briefly for the exit events (sidecar shutdown).
    pub fn close_all(&self) {
        let all: Vec<Arc<PtySession>> = self.sessions.lock().unwrap().values().cloned().collect();
        for s in &all {
            let _ = s.killer.lock().unwrap().kill();
        }
        for _ in 0..50 {
            if self.sessions.lock().unwrap().is_empty() {
                break;
            }
            std::thread::sleep(Duration::from_millis(20));
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn cfg(shell: &str) -> TerminalCfg {
        TerminalCfg { shell: shell.into(), args: vec![] }
    }

    #[test]
    fn auto_shell_prefers_git_bash_on_windows() {
        let s = resolve_shell(None, &cfg("auto")).unwrap();
        assert!(s.path.is_file(), "{:?}", s.path);
        if cfg!(windows) {
            if git_bash().is_some() {
                assert!(is_bash(&s.path));
                assert_eq!(s.args, vec!["--login", "-i"]);
            } else {
                let n = s.path.file_stem().unwrap().to_string_lossy().to_ascii_lowercase();
                assert!(n == "powershell" || n == "cmd");
            }
        }
    }

    #[test]
    fn explicit_shells_and_args() {
        if cfg!(windows) {
            let s = resolve_shell(Some("cmd"), &cfg("auto")).unwrap();
            assert!(s.path.to_string_lossy().to_ascii_lowercase().ends_with("cmd.exe"));
            assert!(s.args.is_empty());
            let c = TerminalCfg { shell: "cmd".into(), args: vec!["/k".into()] };
            assert_eq!(resolve_shell(None, &c).unwrap().args, vec!["/k"]);
            // an explicit per-open shell does not inherit the configured args of a different shell
            assert!(resolve_shell(Some("powershell"), &c).unwrap().args.is_empty());
        }
        assert!(resolve_shell(Some("definitely-not-a-shell"), &cfg("auto")).is_err());
    }
}
