# Benchmarks

Measured with `tools/bench.py` on the development machine (AMD Ryzen 7 7700, 8 cores / 16 threads, 31 GB RAM, Windows 11,
release build of `scrub`, zig 0.17 `c++`). The script walks a synthetic price file once with two moving averages, a
crossover counter and a running sum; the program is the one in `tools/bench.py`. Re-run it with

```powershell
python tools/serial.py --mem-gb 2.5 -- python tools/bench.py --rows 5000000
```

The numbers below are wall-clock times of the whole `scrub run` process, so they include process start-up.

| Rows | File | Cold | Edited script | Warm | numpy, compute only |
|---|---|---|---|---|---|
| 2,000,000 | 111 MB | 3.05 s | 2.99 s | 0.18 s | 0.05 s |
| 5,000,000 | 297 MB | 3.22 s | 3.06 s | 0.26 s | 0.19 s |

- **Cold**: first run of a script on a file nobody has loaded: the CSV is converted to the column cache while the C++ is
  compiled, then the program runs.
- **Edited script**: the data cache is warm and the script changed, so it compiles again. This is the cost of editing a
  cell and re-running it: about three seconds, almost all of it the C++ compiler.
- **Warm**: nothing changed, so the cached binary runs on the cached, memory-mapped columns. This is what re-running an
  unchanged cell or script costs.
- **numpy**: the same arithmetic with the data already in RAM, for scale. It excludes reading and parsing the file, which
  Scrub's numbers include (that part was not timed).

The results are cross-checked: the benchmark compares Scrub's crossover count and turnover with numpy's and stops if
they differ. (Exact `fast == slow` ties show up in real data; numpy's `cumsum` trick rounds them differently from a
windowed mean, so the check uses the windowed mean, which Scrub matches exactly.)

## What this does and does not show

- A warm run costs about what numpy's in-RAM compute costs (0.26 s against 0.19 s at 5M rows), while also opening the
  file, and scales with the row count at roughly 19 million rows per second end to end, process start included. No
  hand-written C++ baseline was measured.
- The fixed cost of an edit is the C++ compiler, about three seconds with the bundled zig. The cold run is barely slower
  than an edit, so converting the CSV is not the bottleneck at these sizes. Reducing the compile time (toolchain
  settings, precompiled headers) is the lever for that number, not the language.
- Not measured yet: Parquet input, `branch` heavy programs, tables with many columns, and macOS.
