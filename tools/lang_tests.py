#!/usr/bin/env python3
"""Run the language test corpus: tests/lang/cases/*.scrub.

For each case NAME.scrub (or NAME.scrubnb):
  NAME.out   expected stdout (exact, after trimming trailing spaces per line)   -> `scrub run`
  NAME.err   expected substrings of the diagnostics, one per line               -> `scrub check` must fail and mention each
  NAME.rt    expected substring(s) of stderr for a run that must fail           -> `scrub run` must fail and mention each
Usage: python tools/serial.py --mem-gb 2.5 -- python tools/lang_tests.py [substring ...] [--bless]
--bless writes NAME.out from the current output (review the diff before committing!).
"""
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CASES = ROOT / "tests" / "lang" / "cases"
SCRUB = Path(os.environ.get("SCRUB_BIN", ROOT / "target" / "dev" / "debug" / "scrub.exe"))


def clean(s: str) -> str:
    return "\n".join(l.rstrip() for l in s.replace("\r\n", "\n").strip("\n").split("\n"))


def run(args, cwd):
    env = dict(os.environ)
    return subprocess.run([str(SCRUB), *args], capture_output=True, text=True, cwd=str(cwd), timeout=600, env=env, encoding="utf-8", errors="replace")


def main():
    bless = "--bless" in sys.argv
    wanted = [a for a in sys.argv[1:] if not a.startswith("--")]
    cases = sorted(list(CASES.glob("*.scrub")) + list(CASES.glob("*.scrubnb")))
    if wanted:
        cases = [c for c in cases if any(w in c.stem for w in wanted)]
    bad = 0
    for c in cases:
        t0 = time.time()
        out_f, err_f, rt_f = c.with_suffix(".out"), c.with_suffix(".err"), c.with_suffix(".rt")
        problems = []
        if err_f.exists():
            p = run(["check", c.name], CASES)
            text = p.stdout + p.stderr
            if p.returncode == 0:
                problems.append("expected a compile error but it compiled")
            for want in [l for l in err_f.read_text(encoding="utf-8").splitlines() if l.strip()]:
                if want not in text:
                    problems.append(f"missing in diagnostics: {want!r}\n      got: {text.strip()[:500]}")
        elif rt_f.exists():
            p = run(["run", c.name], CASES)
            text = p.stdout + p.stderr
            if p.returncode == 0:
                problems.append("expected a runtime error but it succeeded")
            for want in [l for l in rt_f.read_text(encoding="utf-8").splitlines() if l.strip()]:
                if want not in text:
                    problems.append(f"missing in output: {want!r}\n      got: {text.strip()[-500:]}")
        else:
            p = run(["run", c.name], CASES)
            if p.returncode != 0:
                problems.append(f"failed (exit {p.returncode}):\n{(p.stderr or p.stdout).strip()[-1200:]}")
            else:
                got = clean(p.stdout)
                if bless:
                    out_f.write_text(got + "\n", encoding="utf-8", newline="\n")
                elif not out_f.exists():
                    problems.append("no .out file (run with --bless after reviewing the output)")
                else:
                    want = clean(out_f.read_text(encoding="utf-8"))
                    if got != want:
                        gl, wl = got.split("\n"), want.split("\n")
                        for i in range(max(len(gl), len(wl))):
                            a = gl[i] if i < len(gl) else "<missing>"
                            b = wl[i] if i < len(wl) else "<missing>"
                            if a != b:
                                problems.append(f"line {i + 1}: got {a!r}\n      want {b!r}")
                                break
        status = "ok  " if not problems else "FAIL"
        print(f"{status} {c.name:34s} {time.time() - t0:5.1f}s")
        for pr in problems:
            print("    " + pr)
        bad += bool(problems)
    print(f"\n{len(cases) - bad}/{len(cases)} passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
