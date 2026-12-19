//! Process management: spawn into a kill-on-close tree (Windows job object / unix process group), memory caps,
//! output capture, kill-the-whole-tree.

use std::io::{self, Read};
use std::process::{Child, Command, ExitStatus, Stdio};
use std::sync::Arc;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant};

#[cfg(windows)]
pub use win::Job;

#[cfg(windows)]
mod win {
    use std::io;
    use std::mem::{size_of, zeroed};
    use windows_sys::Win32::Foundation::{CloseHandle, HANDLE};
    use windows_sys::Win32::System::JobObjects::*;
    use windows_sys::Win32::System::Threading::{OpenProcess, PROCESS_SET_QUOTA, PROCESS_TERMINATE};

    /// A job object configured with KILL_ON_JOB_CLOSE (members die when the last handle closes, including when the
    /// owning process is killed) and an optional per-process commit limit.
    pub struct Job(HANDLE);
    unsafe impl Send for Job {}
    unsafe impl Sync for Job {}

    impl Job {
        pub fn new(memory_limit: Option<u64>) -> io::Result<Job> {
            unsafe {
                let h = CreateJobObjectW(std::ptr::null(), std::ptr::null());
                if h.is_null() {
                    return Err(io::Error::last_os_error());
                }
                let mut info: JOBOBJECT_EXTENDED_LIMIT_INFORMATION = zeroed();
                info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                if let Some(m) = memory_limit {
                    info.BasicLimitInformation.LimitFlags |= JOB_OBJECT_LIMIT_PROCESS_MEMORY;
                    info.ProcessMemoryLimit = m as usize;
                }
                let ok = SetInformationJobObject(
                    h,
                    JobObjectExtendedLimitInformation,
                    &info as *const _ as *const std::ffi::c_void,
                    size_of::<JOBOBJECT_EXTENDED_LIMIT_INFORMATION>() as u32,
                );
                if ok == 0 {
                    let e = io::Error::last_os_error();
                    CloseHandle(h);
                    return Err(e);
                }
                Ok(Job(h))
            }
        }

        pub fn assign_handle(&self, process: HANDLE) -> io::Result<()> {
            let ok = unsafe { AssignProcessToJobObject(self.0, process) };
            if ok == 0 { Err(io::Error::last_os_error()) } else { Ok(()) }
        }

        pub fn assign_pid(&self, pid: u32) -> io::Result<()> {
            unsafe {
                let h = OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, 0, pid);
                if h.is_null() {
                    return Err(io::Error::last_os_error());
                }
                let r = self.assign_handle(h);
                CloseHandle(h);
                r
            }
        }

        pub fn terminate(&self) {
            unsafe {
                TerminateJobObject(self.0, 1);
            }
        }

        /// Peak commit of any single process that ran in the job (bytes).
        pub fn peak_process_memory(&self) -> Option<u64> {
            unsafe {
                let mut info: JOBOBJECT_EXTENDED_LIMIT_INFORMATION = zeroed();
                let ok = QueryInformationJobObject(
                    self.0,
                    JobObjectExtendedLimitInformation,
                    &mut info as *mut _ as *mut std::ffi::c_void,
                    size_of::<JOBOBJECT_EXTENDED_LIMIT_INFORMATION>() as u32,
                    std::ptr::null_mut(),
                );
                if ok == 0 { None } else { Some(info.PeakProcessMemoryUsed as u64) }
            }
        }
    }

    impl Drop for Job {
        fn drop(&mut self) {
            unsafe {
                CloseHandle(self.0);
            }
        }
    }
}

/// Handle to everything a spawned command started. Dropping it kills leftovers on Windows (KILL_ON_JOB_CLOSE).
pub struct Tree {
    #[cfg(windows)]
    job: Option<Job>,
    #[cfg(unix)]
    pgid: i32,
    pub memory_limit: Option<u64>,
    mem_killed: Arc<AtomicBool>,
}

impl Tree {
    pub fn kill(&self) {
        #[cfg(windows)]
        if let Some(j) = &self.job {
            j.terminate();
        }
        #[cfg(unix)]
        unsafe {
            libc::kill(-self.pgid, libc::SIGKILL);
        }
    }

    pub fn peak_memory(&self) -> Option<u64> {
        #[cfg(windows)]
        {
            self.job.as_ref().and_then(|j| j.peak_process_memory())
        }
        #[cfg(not(windows))]
        {
            None
        }
    }

    /// true when the macOS RSS monitor (or any other enforcement thread) killed the program for memory.
    pub fn killed_for_memory(&self) -> bool {
        self.mem_killed.load(Ordering::SeqCst)
    }
}

pub struct Spawned {
    pub child: Child,
    pub tree: Arc<Tree>,
}

#[cfg(windows)]
const CREATE_NO_WINDOW: u32 = 0x0800_0000;

/// Spawn `cmd` inside a fresh tree. `no_window` hides the console window of the child on Windows (always wanted when
/// stdio is piped: the sidecar itself has no console).
pub fn spawn(cmd: &mut Command, memory_limit: Option<u64>, no_window: bool) -> io::Result<Spawned> {
    #[cfg(windows)]
    {
        use std::os::windows::io::AsRawHandle;
        use std::os::windows::process::CommandExt;
        if no_window {
            cmd.creation_flags(CREATE_NO_WINDOW);
        }
        let child = cmd.spawn()?;
        let job = match Job::new(memory_limit) {
            Ok(j) => {
                if let Err(e) = j.assign_handle(child.as_raw_handle() as _) {
                    eprintln!("scrub: could not assign process to job object: {e}");
                    None
                } else {
                    Some(j)
                }
            }
            Err(e) => {
                eprintln!("scrub: could not create job object: {e}");
                None
            }
        };
        Ok(Spawned { child, tree: Arc::new(Tree { job, memory_limit, mem_killed: Arc::new(AtomicBool::new(false)) }) })
    }
    #[cfg(unix)]
    {
        use std::os::unix::process::CommandExt;
        let _ = no_window;
        cmd.process_group(0);
        #[cfg(target_os = "linux")]
        if let Some(limit) = memory_limit {
            unsafe {
                cmd.pre_exec(move || {
                    // RLIMIT_DATA covers heap and private anonymous mappings but not file-backed maps (the datasets)
                    let r = libc::rlimit { rlim_cur: limit as libc::rlim_t, rlim_max: limit as libc::rlim_t };
                    libc::setrlimit(libc::RLIMIT_DATA, &r);
                    Ok(())
                });
            }
        }
        let child = cmd.spawn()?;
        let pgid = child.id() as i32;
        let tree = Arc::new(Tree { pgid, memory_limit, mem_killed: Arc::new(AtomicBool::new(false)) });
        #[cfg(target_os = "macos")]
        if let Some(limit) = memory_limit {
            monitor_rss(child.id(), limit, tree.clone());
        }
        Ok(Spawned { child, tree })
    }
}

/// macOS does not enforce RLIMIT_DATA/AS: poll the resident size instead.
#[cfg(target_os = "macos")]
fn monitor_rss(pid: u32, limit: u64, tree: Arc<Tree>) {
    std::thread::spawn(move || {
        loop {
            std::thread::sleep(Duration::from_millis(200));
            let out = Command::new("ps").args(["-o", "rss=", "-p", &pid.to_string()]).output();
            let Ok(out) = out else { return };
            let s = String::from_utf8_lossy(&out.stdout);
            let Ok(kb) = s.trim().parse::<u64>() else { return }; // process gone
            if kb * 1024 > limit {
                tree.mem_killed.store(true, Ordering::SeqCst);
                tree.kill();
                return;
            }
        }
    });
}

/// Assign an already running process (pty shell, ...) to the process-wide helper job so it dies with the sidecar.
pub fn adopt_helper(pid: u32) {
    #[cfg(windows)]
    {
        use std::sync::OnceLock;
        static HELPERS: OnceLock<Option<Job>> = OnceLock::new();
        let j = HELPERS.get_or_init(|| Job::new(None).ok());
        if let Some(j) = j {
            let _ = j.assign_pid(pid);
        }
    }
    #[cfg(not(windows))]
    {
        let _ = pid;
    }
}

pub fn exit_code(st: &ExitStatus) -> i32 {
    if let Some(c) = st.code() {
        return c;
    }
    #[cfg(unix)]
    {
        use std::os::unix::process::ExitStatusExt;
        if let Some(sig) = st.signal() {
            return 128 + sig;
        }
    }
    -1
}

pub struct Captured {
    pub status: Option<ExitStatus>,
    pub stdout: String,
    pub stderr: String,
    pub killed: bool,
    pub timed_out: bool,
}

/// Run a command to completion capturing both streams, polling `cancel` (kills the tree) and `timeout`.
/// `on_tick` is called about every 100 ms with the elapsed time (progress reporting for slow compiles).
pub fn run_captured(
    mut cmd: Command,
    cancel: Option<&AtomicBool>,
    timeout: Option<Duration>,
    mut on_tick: impl FnMut(Duration),
) -> io::Result<Captured> {
    cmd.stdin(Stdio::null()).stdout(Stdio::piped()).stderr(Stdio::piped());
    let Spawned { mut child, tree } = spawn(&mut cmd, None, true)?;
    let mut so = child.stdout.take().unwrap();
    let mut se = child.stderr.take().unwrap();
    let t_out = std::thread::spawn(move || {
        let mut b = Vec::new();
        let _ = so.read_to_end(&mut b);
        b
    });
    let t_err = std::thread::spawn(move || {
        let mut b = Vec::new();
        let _ = se.read_to_end(&mut b);
        b
    });
    let start = Instant::now();
    let mut last_tick = Instant::now();
    let mut killed = false;
    let mut timed_out = false;
    let status = loop {
        match child.try_wait()? {
            Some(s) => break Some(s),
            None => {}
        }
        if cancel.is_some_and(|c| c.load(Ordering::SeqCst)) && !killed {
            tree.kill();
            let _ = child.kill();
            killed = true;
        }
        if let Some(t) = timeout {
            if start.elapsed() > t && !killed {
                tree.kill();
                let _ = child.kill();
                killed = true;
                timed_out = true;
            }
        }
        if last_tick.elapsed() >= Duration::from_millis(100) {
            last_tick = Instant::now();
            on_tick(start.elapsed());
        }
        let waited = start.elapsed();
        std::thread::sleep(if waited < Duration::from_millis(50) { Duration::from_millis(1) } else { Duration::from_millis(10) });
    };
    // the tree guard kills stragglers holding the pipes open before we join the readers
    drop(tree);
    let out = t_out.join().unwrap_or_default();
    let err = t_err.join().unwrap_or_default();
    Ok(Captured {
        status,
        stdout: String::from_utf8_lossy(&out).into_owned(),
        stderr: String::from_utf8_lossy(&err).into_owned(),
        killed,
        timed_out,
    })
}

/// Simple capture with a timeout, used for `--version` probes.
pub fn quick(cmd: Command, timeout: Duration) -> Option<Captured> {
    run_captured(cmd, None, Some(timeout), |_| {}).ok()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[cfg(windows)]
    fn shell(script: &str) -> Command {
        let mut c = Command::new("cmd");
        c.args(["/c", script]);
        c
    }
    #[cfg(unix)]
    fn shell(script: &str) -> Command {
        let mut c = Command::new("sh");
        c.args(["-c", script]);
        c
    }

    #[test]
    fn captures_output_and_status() {
        let r = run_captured(shell("echo hello"), None, None, |_| {}).unwrap();
        assert!(r.stdout.contains("hello"));
        assert_eq!(r.status.unwrap().code(), Some(0));
    }

    #[test]
    fn timeout_kills() {
        #[cfg(windows)]
        let cmd = shell("ping -n 20 127.0.0.1 >nul");
        #[cfg(unix)]
        let cmd = shell("sleep 20");
        let t = Instant::now();
        let r = run_captured(cmd, None, Some(Duration::from_millis(300)), |_| {}).unwrap();
        assert!(r.timed_out && r.killed);
        assert!(t.elapsed() < Duration::from_secs(10));
    }

    #[test]
    fn cancel_flag_kills_tree() {
        let cancel = AtomicBool::new(false);
        let t = Instant::now();
        std::thread::scope(|s| {
            s.spawn(|| {
                std::thread::sleep(Duration::from_millis(300));
                cancel.store(true, Ordering::SeqCst);
            });
            #[cfg(windows)]
            let cmd = shell("ping -n 20 127.0.0.1 >nul");
            #[cfg(unix)]
            let cmd = shell("sleep 20");
            let r = run_captured(cmd, Some(&cancel), None, |_| {}).unwrap();
            assert!(r.killed && !r.timed_out);
        });
        assert!(t.elapsed() < Duration::from_secs(10));
    }
}
