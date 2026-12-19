#!/usr/bin/env python3
"""Compile and run the C++ runtime/math tests one at a time (low memory).

Usage:  python tools/serial.py --mem-gb 2 -- python tools/cpp_tests.py [name-substring ...]

Tests live in tests/cpp and tests/math. Each test is one .cpp with its own main (via check.hpp).
Compiled objects go to target/cpptests/. A test is skipped when its source and every header it can include are older
than the existing executable.
"""
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "target" / "cpptests"
INC = ROOT / "runtime" / "include"


def zig() -> str:
    for cand in (os.environ.get("SCRUB_ZIG"), "zig"):
        if cand:
            return cand
    return "zig"


def newest_header() -> float:
    return max((p.stat().st_mtime for p in INC.rglob("*.hpp")), default=0.0)


def main() -> int:
    wanted = sys.argv[1:]
    OUT.mkdir(parents=True, exist_ok=True)
    tests = sorted(list((ROOT / "tests" / "cpp").glob("*_test.cpp")) + list((ROOT / "tests" / "math").glob("*_test.cpp")))
    if wanted:
        tests = [t for t in tests if any(w in t.name for w in wanted)]
    hdr = newest_header()
    failed = []
    for t in tests:
        exe = OUT / (t.stem + ".exe")
        build = not exe.exists() or exe.stat().st_mtime < max(hdr, t.stat().st_mtime)
        t0 = time.time()
        if build:
            cmd = [zig(), "c++", "-std=c++20", "-O1", "-w", f"-I{INC}", f"-I{t.parent}", f"-I{ROOT / 'tests' / 'cpp'}", str(t), "-o", str(exe)]
            if t.stem in ("py_test",):
                cmd.append("-lws2_32" if os.name == "nt" else "-lpthread")
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode != 0:
                print(f"BUILD FAIL {t.name}\n{r.stderr[-1800:]}")
                failed.append(t.name)
                continue
        r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=300)
        tail = (r.stdout.strip().splitlines() or [""])[-1]
        status = "ok  " if r.returncode == 0 else "FAIL"
        print(f"{status} {t.name:28s} {time.time() - t0:6.1f}s  {tail}")
        if r.returncode != 0:
            failed.append(t.name)
            print("\n".join(r.stdout.splitlines()[:12]))
    print(f"\n{len(tests) - len(failed)}/{len(tests)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
