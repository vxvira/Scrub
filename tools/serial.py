"""Run one heavy command at a time, machine-wide, under a hard memory cap.

    python tools/serial.py [--mem-gb 2.5] -- <command> [args...]

* A global lock (one file in the temp dir) makes concurrent callers queue up, so only one cargo / zig c++ / node
  build runs at any moment no matter how many agents are working.
* The command and everything it spawns run inside a Windows Job Object with a hard memory limit
  (allocations beyond it fail instead of eating the machine).
* Exit code of the command is passed through.
"""
import argparse
import ctypes
import os
import subprocess
import sys
import tempfile
import time
from ctypes import wintypes

LOCK_PATH = os.path.join(tempfile.gettempdir(), "scrub-serial.lock")


class _IO(ctypes.Structure):
    _fields_ = [(n, ctypes.c_ulonglong) for n in ("ReadOp", "WriteOp", "OtherOp", "ReadTx", "WriteTx", "OtherTx")]


class _Basic(ctypes.Structure):
    _fields_ = [("PerProcessUserTimeLimit", ctypes.c_int64), ("PerJobUserTimeLimit", ctypes.c_int64),
                ("LimitFlags", wintypes.DWORD), ("MinimumWorkingSetSize", ctypes.c_size_t),
                ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", wintypes.DWORD),
                ("Affinity", ctypes.c_size_t), ("PriorityClass", wintypes.DWORD),
                ("SchedulingClass", wintypes.DWORD)]


class _Ext(ctypes.Structure):
    _fields_ = [("Basic", _Basic), ("Io", _IO), ("ProcessMemoryLimit", ctypes.c_size_t),
                ("JobMemoryLimit", ctypes.c_size_t), ("PeakProcessMemoryUsed", ctypes.c_size_t),
                ("PeakJobMemoryUsed", ctypes.c_size_t)]


def cap_memory(cap_bytes: int) -> None:
    if os.name != "nt":
        import resource
        resource.setrlimit(resource.RLIMIT_AS, (cap_bytes, cap_bytes))
        return
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.CreateJobObjectW.restype = wintypes.HANDLE
    k32.GetCurrentProcess.restype = wintypes.HANDLE
    job = k32.CreateJobObjectW(None, None)
    info = _Ext()
    info.Basic.LimitFlags = 0x100 | 0x200 | 0x2000  # PROCESS_MEMORY | JOB_MEMORY | KILL_ON_JOB_CLOSE
    info.ProcessMemoryLimit = info.JobMemoryLimit = cap_bytes
    if not k32.SetInformationJobObject(wintypes.HANDLE(job), 9, ctypes.byref(info), ctypes.sizeof(info)):
        raise OSError(ctypes.get_last_error(), "SetInformationJobObject failed")
    if not k32.AssignProcessToJobObject(wintypes.HANDLE(job), wintypes.HANDLE(k32.GetCurrentProcess())):
        raise OSError(ctypes.get_last_error(), "AssignProcessToJobObject failed")


def acquire_lock():
    f = open(LOCK_PATH, "a+b")
    waited = 0.0
    while True:
        try:
            if os.name == "nt":
                import msvcrt
                f.seek(0)
                msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return f
        except OSError:
            if waited == 0.0 or int(waited) % 60 == 0:
                print(f"[serial] another heavy command is running; waiting ({int(waited)}s)...", file=sys.stderr, flush=True)
            time.sleep(1.0)
            waited += 1.0


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--mem-gb", type=float, default=2.5)
    ap.add_argument("cmd", nargs=argparse.REMAINDER)
    a = ap.parse_args()
    cmd = a.cmd[1:] if a.cmd and a.cmd[0] == "--" else a.cmd
    if not cmd:
        print("usage: serial.py [--mem-gb N] -- command ...", file=sys.stderr)
        return 2
    held = os.environ.get("SCRUB_SERIAL_HELD") == "1"
    lock = None if held else acquire_lock()
    env = dict(os.environ)
    env["SCRUB_SERIAL_HELD"] = "1"
    env.setdefault("CARGO_BUILD_JOBS", "2")
    env.setdefault("RUSTFLAGS_JOBS", "2")
    if not held:
        try:
            cap_memory(int(a.mem_gb * 1024 ** 3))
        except OSError as e:
            print(f"[serial] warning: could not apply memory cap: {e}", file=sys.stderr, flush=True)
    try:
        return subprocess.call(cmd, env=env)
    finally:
        if lock is not None:
            lock.close()


if __name__ == "__main__":
    sys.exit(main())
