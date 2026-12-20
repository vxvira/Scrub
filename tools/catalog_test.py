#!/usr/bin/env python3
"""Compile and check every catalog example (`example` + `result`) and smoke-run every stream example.

Usage (always through the memory cap):
    python tools/serial.py --mem-gb 2.5 -- python tools/catalog_test.py [file-stem ...] [--streams] [--list-failures]

One Scrub program per catalog file keeps zig compiles few. Entries whose example does not compile are dropped (and
reported) and the program is rebuilt, up to 6 times. Numbers compare with relative tolerance 1e-9.
Exit code 1 if any entry fails.
"""
import json
import os
import re
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STDLIB = ROOT / "stdlib" / "math"
OUT = ROOT / "target" / "cattest"
SCRUB = Path(os.environ.get("SCRUB_BIN", ROOT / "target" / "dev" / "debug" / "scrub.exe"))
NUM = re.compile(r"-?(?:\d+\.?\d*(?:[eE][+-]?\d+)?|\.\d+(?:[eE][+-]?\d+)?|nan|inf)")


def to_num(tok: str) -> float:
    return {"nan": float("nan"), "-nan": float("nan"), "inf": float("inf"), "-inf": float("-inf")}.get(tok) if tok in ("nan", "-nan", "inf", "-inf") else float(tok)


def same(actual: str, expected: str) -> bool:
    a, e = actual.strip(), expected.strip()
    if a == e:
        return True
    an, en = NUM.findall(a), NUM.findall(e)
    if len(an) != len(en) or not an:
        return False
    if NUM.sub("#", a) != NUM.sub("#", e):
        return False
    for x, y in zip(an, en):
        fx, fy = to_num(x), to_num(y)
        if fx != fx and fy != fy:
            continue
        if fx == fy:
            continue
        if abs(fx - fy) > max(1e-12, 1e-9 * max(abs(fx), abs(fy))):
            return False
    return True


def run(script: Path, timeout=900):
    env = dict(os.environ)
    env["SCRUB_NO_CACHE"] = "1"
    env.setdefault("SCRUB_CATALOG_DIR", str(ROOT / "stdlib" / "math"))  # test the catalog on disk, no rebuild needed
    p = subprocess.run([str(SCRUB), "run", str(script)], capture_output=True, text=True, timeout=timeout, cwd=str(script.parent), env=env)
    return p.returncode, p.stdout, p.stderr


def error_lines(stderr: str, script: Path):
    """line numbers (1-based) of the script that the compiler or C++ diagnostics point at, with first message"""
    found = {}
    for m in re.finditer(rf"{re.escape(script.name)}:(\d+):\d+: error[^:]*: ?(.*)", stderr):
        found.setdefault(int(m.group(1)), m.group(2).strip())
    return found


def test_file(path: Path, streams: bool):
    data = tomllib.loads(path.read_text(encoding="utf-8"))
    fns = data.get("fn", [])
    entries = [f for f in fns if f.get("kind") in ("pure", "series") and f.get("example") and "result" in f]
    results = {"file": path.stem, "total": len(fns), "tested": 0, "ok": 0, "bad": [], "untested": len(fns) - len(entries)}
    OUT.mkdir(parents=True, exist_ok=True)
    live = list(range(len(entries)))
    dropped = {}
    for attempt in range(6):
        script = OUT / f"{path.stem}.scrub"
        lines, where = [], {}
        for k in live:
            e = entries[k]
            lines.append(f'r_{k} = {e["example"]};')
            where[len(lines)] = k
            lines.append(f'say "{k}|{{r_{k}}}";')
            where[len(lines)] = k
        script.write_text("\n".join(lines) + "\n", encoding="utf-8")
        rc, out, err = run(script)
        bad = error_lines(err, script)
        if rc != 0 and bad:
            drop = {where[l] for l in bad if l in where}
            if not drop:
                results["bad"].append(("*", f"compile failed with no mapped line: {err[-600:]}"))
                return results
            for k in drop:
                dropped[k] = next(m for l, m in bad.items() if where.get(l) == k)
            live = [k for k in live if k not in drop]
            continue
        if rc != 0:
            # a runtime failure stops the program; report it and fall back to per-entry batches
            m = re.search(r"runtime error[^\n]*", err)
            results["bad"].append(("*", f"program failed: {(m.group(0) if m else err[-400:])}"))
            return results
        got = {}
        for line in out.splitlines():
            if "|" in line:
                a, b = line.split("|", 1)
                if a.isdigit():
                    got[int(a)] = b
        for k in live:
            e = entries[k]
            results["tested"] += 1
            if k not in got:
                results["bad"].append((e["name"], "no output"))
            elif same(got[k], str(e["result"])):
                results["ok"] += 1
            else:
                results["bad"].append((e["name"], f'{e["example"]} -> {got[k]}   (expected {e["result"]})'))
        break
    for k, msg in dropped.items():
        results["bad"].append((entries[k]["name"], f'example does not compile: {entries[k]["example"]}  [{msg}]'))
        results["tested"] += 1
    if streams:
        results.update(test_streams(path, fns))
    return results


def make_stream_csv() -> Path:
    """300 rows of prices plus the extra columns that catalog examples refer to (`other`, `gappy`, `flag`)."""
    import csv
    src = ROOT / "examples" / "data" / "prices.csv"
    out = OUT / "stream.csv"
    OUT.mkdir(parents=True, exist_ok=True)
    rows = list(csv.DictReader(open(src, newline="")))
    with open(out, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["time", "open", "high", "low", "close", "volume", "other", "gappy", "flag"])
        for i, r in enumerate(rows):
            other = f"{float(r['close']) * 0.8 + (i % 7) * 0.1:.3f}"
            gappy = "" if i % 7 == 3 else r["close"]
            w.writerow([r["time"], r["open"], r["high"], r["low"], r["close"], r["volume"], other, gappy, "true" if i % 3 == 0 else "false"])
    return out


def test_streams(path: Path, fns):
    snippets = [f for f in fns if f.get("kind") == "stream" and f.get("example_text")]
    res = {"stream_total": len([f for f in fns if f.get("kind") == "stream"]), "stream_ok": 0, "stream_bad": []}
    if not snippets:
        return res
    data_csv = make_stream_csv()
    live = list(range(len(snippets)))
    for attempt in range(6):
        script = OUT / f"{path.stem}_streams.scrub"
        body, where, n = [f'load "{data_csv.as_posix()}" as nq;'], {}, 1
        for k in live:
            text = snippets[k]["example_text"].strip("\n")
            text = re.sub(r"\bsay\b[^\n]*", "total_rows += 1", text) if False else text
            for line in text.splitlines():
                n += 1
                where[n] = k
                body.append(line)
        script.write_text("\n".join(body) + "\n", encoding="utf-8")
        rc, out, err = run(script)
        bad = error_lines(err, script)
        if rc != 0 and bad:
            drop = {where[l] for l in bad if l in where}
            if not drop:
                res["stream_bad"].append(("*", err[-500:]))
                return res
            for k in drop:
                res["stream_bad"].append((snippets[k]["name"], next(m for l, m in bad.items() if where.get(l) == k)))
            live = [k for k in live if k not in drop]
            continue
        if rc != 0:
            m = re.search(r"runtime error[^\n]*", err)
            res["stream_bad"].append(("*", (m.group(0) if m else err[-400:])))
            return res
        res["stream_ok"] = len(live)
        break
    return res


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    streams = "--streams" in sys.argv
    files = sorted(STDLIB.glob("*.toml"))
    if args:
        files = [f for f in files if any(a in f.stem for a in args)]
    fail = 0
    for f in files:
        r = test_file(f, streams)
        line = f'{r["file"]:28s} fns {r["total"]:4d}  tested {r["tested"]:4d}  ok {r["ok"]:4d}  bad {len(r["bad"]):3d}  (no example: {r["untested"]})'
        if streams:
            line += f'  streams ok {r.get("stream_ok", 0)}/{r.get("stream_total", 0)}'
        print(line)
        for name, msg in r["bad"] + r.get("stream_bad", []):
            print(f"    - {name}: {msg}")
        fail += len(r["bad"]) + len(r.get("stream_bad", []))
    print(f"\n{fail} problem(s)")
    return 1 if fail else 0


if __name__ == "__main__":
    sys.exit(main())
