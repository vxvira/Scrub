#!/usr/bin/env python3
"""Speed benchmark: a synthetic price file, one `over` script, three kinds of run.

    python tools/serial.py --mem-gb 2.5 -- python tools/bench.py [--rows 2000000] [--runs 3]

Measures (wall clock of the whole `scrub run` process):
  cold    no compile cache, no data cache (first time anyone runs this script on this file)
  edited  data cache warm, script changed (a recompile, the cost of editing a cell)
  warm    both caches warm (re-running an unchanged cell)
and the same arithmetic in numpy for scale. Memory stays small on purpose: the CSV is written in chunks, and the
program streams the cached columns, so this respects the 4 GB project cap.
"""

import argparse
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
SCRUB = Path(os.environ.get("SCRUB_BIN", ROOT / "target" / "release" / "scrub.exe"))

SCRIPT = """load "ticks.csv" as px;

total = 0.0;
signals = 0;
over px from 20
    fast = sma(close, 5);
    slow = sma(close, 20);
    when fast crosses above slow
        signals += 1;
    end
    total += close * volume;
end
say "rows {count(px)}  signals {signals}  turnover {total}";
"""


def write_csv(path: Path, rows: int, seed: int = 7) -> None:
    rng = np.random.default_rng(seed)
    price = 100.0
    t0 = np.datetime64("2024-01-02T09:30:00")
    chunk = 200_000
    with open(path, "w", newline="\n") as f:
        f.write("time,open,high,low,close,volume\n")
        done = 0
        while done < rows:
            n = min(chunk, rows - done)
            steps = rng.normal(0, 0.05, n)
            close = price + np.cumsum(steps)
            price = float(close[-1])
            open_ = np.concatenate(([close[0] - steps[0]], close[:-1]))
            high = np.maximum(open_, close) + rng.random(n) * 0.03
            low = np.minimum(open_, close) - rng.random(n) * 0.03
            vol = rng.integers(1, 500, n)
            times = t0 + (np.arange(done, done + n)).astype("timedelta64[s]")
            lines = [
                f"{t},{o:.4f},{h:.4f},{l:.4f},{c:.4f},{v}"
                for t, o, h, l, c, v in zip(np.datetime_as_string(times, unit="s"), open_, high, low, close, vol)
            ]
            f.write("\n".join(lines) + "\n")
            done += n


def numpy_baseline(path: Path) -> tuple[float, int, float]:
    """The same arithmetic with numpy (data already in RAM): (seconds, signals, turnover)."""
    import csv

    close, vol = [], []
    with open(path, newline="") as f:
        r = csv.reader(f)
        next(r)
        for row in r:
            close.append(float(row[4]))
            vol.append(float(row[5]))
    c = np.array(close)
    v = np.array(vol)
    n = len(c)
    t = time.perf_counter()
    # Windowed means, not cumsum differences: cumsum rounds differently and flips exact fast == slow ties.
    from numpy.lib.stride_tricks import sliding_window_view as windows

    fast = np.full(n, np.nan)
    slow = np.full(n, np.nan)
    fast[4:] = windows(c, 5).mean(axis=1)
    slow[19:] = windows(c, 20).mean(axis=1)
    i = np.arange(20, n)
    signals = int(np.sum((fast[i] > slow[i]) & (fast[i - 1] <= slow[i - 1])))
    turnover = float(np.sum(c[20:] * v[20:]))
    return time.perf_counter() - t, signals, turnover


def run(work: Path, env: dict) -> tuple[float, str]:
    t = time.perf_counter()
    p = subprocess.run([str(SCRUB), "run", "bench.scrub"], cwd=work, env=env, capture_output=True, text=True, timeout=900)
    dt = time.perf_counter() - t
    if p.returncode != 0:
        sys.exit(f"run failed ({p.returncode}):\n{p.stdout}\n{p.stderr}")
    out = [l for l in p.stdout.splitlines() if l.startswith("rows")]
    return dt, out[0] if out else p.stdout.strip()[-200:]


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--rows", type=int, default=2_000_000)
    ap.add_argument("--runs", type=int, default=3)
    a = ap.parse_args()
    if not SCRUB.exists():
        sys.exit(f"{SCRUB} not found (cargo build --release -p scrub-driver --features data, or set SCRUB_BIN)")

    work = Path(tempfile.mkdtemp(prefix="scrub-bench-"))
    cache = work / "cache"
    env = {**os.environ, "SCRUB_CACHE_DIR": str(cache), "SCRUB_CONFIG_DIR": str(work / "config")}
    try:
        t = time.perf_counter()
        write_csv(work / "ticks.csv", a.rows)
        size_mb = (work / "ticks.csv").stat().st_size / 1e6
        print(f"file: {a.rows:,} rows, {size_mb:.0f} MB (written in {time.perf_counter() - t:.1f}s)")

        (work / "bench.scrub").write_text(SCRIPT, encoding="utf-8")
        cold, line = run(work, env)
        print(f"result: {line}")

        warm = []
        for _ in range(a.runs):
            dt, again = run(work, env)
            assert again == line, f"warm run differs: {again!r}"
            warm.append(dt)

        edited = []
        for k in range(a.runs):
            (work / "bench.scrub").write_text(SCRIPT.replace("total = 0.0", f"total = {k + 1}.0 - {k + 1}.0"), encoding="utf-8")
            dt, again = run(work, env)
            assert again == line, f"edited run differs: {again!r}"
            edited.append(dt)

        base, np_signals, np_turnover = numpy_baseline(work / "ticks.csv")
        print(f"numpy cross-check: signals {np_signals}  turnover {np_turnover:.6g}  (scrub: {line})")
        got = line.split()
        assert int(got[3]) == np_signals, "crossover counts differ between scrub and numpy"
        assert abs(float(got[5]) - np_turnover) <= 1e-9 * abs(np_turnover), "turnover differs between scrub and numpy"
        wm = statistics.median(warm)
        print()
        print("| run | wall time | what it includes |")
        print("|---|---|---|")
        print(f"| cold | {cold:.2f} s | CSV conversion to the column cache + C++ compile + run |")
        print(f"| edited script | {statistics.median(edited):.2f} s | C++ compile + run (data cache warm), median of {a.runs} |")
        print(f"| warm | {wm:.2f} s | cached binary + cached data, median of {a.runs} |")
        print(f"| numpy (compute only) | {base:.2f} s | same arithmetic, data already in RAM |")
        print(f"\nwarm throughput: {a.rows / max(wm, 1e-9) / 1e6:.1f} M rows/s end to end (process start included)")
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
