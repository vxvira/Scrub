# Math catalog and C++ library conventions

The math library is one C++ header set (`runtime/include/scrub/math/*.hpp`) plus a **catalog**
(`stdlib/math/*.toml`). The compiler reads the catalog to type-check calls and emit C++. The app reads the
same catalog to power in-app docs, hover help, completions and formula search. **A function that is not
in the catalog does not exist for the user**; a catalog entry without a working C++ function is a bug.

Target: 1000+ functions. Breadth matters, but every function must be correct and tested.

## 1. C++ rules

- Namespace `scrub::math` (sub-namespaces allowed). Header-only, `#pragma once`, self-contained,
  `inline`/templates, C++20. Include only what is needed: `<cmath> <vector> <span> <array> <algorithm>
  <numeric> <string> <string_view> <tuple> <limits> <functional> <cstdint>`. **Do not include**
  `<iostream> <regex> <random> <sstream> <locale> <iomanip> <filesystem> <thread> <chrono>` (compile time).
- Include `"../core.hpp"` (types below). A header may include another `math/` header it depends on.
- **No exceptions, no aborts, no I/O, no global mutable state.** Invalid input (domain error, size
  mismatch, empty input where a value is required) returns `scrub::NaN` (or an empty vector /
  all-NaN matrix). Never read out of bounds.
- Missing values are NaN. **Series aggregates skip NaN** (`mean`, `stdev`, `median`, `quantile`...) unless
  the function description says otherwise; two-series functions (`corr`, `cov`, `beta`) use pairwise
  complete observations. Pure scalar functions propagate NaN.
- Accuracy: aim for ≤ 1e-12 relative error for elementary/special functions where a standard algorithm
  allows, ≥ 1e-9 elsewhere. State known weaker accuracy in the catalog `description`.
- Performance matters: O(n) or O(n log n) algorithms, no needless copies, `std::span` parameters.
- Random numbers use `scrub::math::Rng` (defined by the distributions package) so results are
  reproducible: every random function takes an `Rng&` or a `seed`.

### Types from `core.hpp`

```cpp
namespace scrub {
using f64 = double;  using i64 = std::int64_t;
inline constexpr f64 NaN, Inf;            // quiet NaN, +infinity
inline bool is_nan(f64);  inline bool is_finite(f64);
using Vec  = std::vector<f64>;            // owning series
using Span = std::span<const f64>;        // read-only series view
struct Matrix { i64 rows, cols; std::vector<f64> a;   // row-major
  f64& operator()(i64 r, i64 c);  f64 operator()(i64 r, i64 c) const;
  static Matrix zeros(i64 r, i64 c); static Matrix identity(i64 n); static Matrix nan_matrix(i64 r, i64 c);
  bool empty() const; };
}
```

## 2. Catalog TOML

One file per area under `stdlib/math/` (e.g. `elementary.toml`). Each callable is a `[[fn]]` table; each
constant a `[[const]]` table.

```toml
[[fn]]
name        = "zscore"                    # [a-z][a-z0-9_]*; not a reserved word. The same name may appear again (overload)
                                          # only when the parameter TYPE list differs, e.g. min(a: float, b: float) and min(xs: series)
aliases     = ["z_score", "standard_score"]   # optional; each also globally unique
category    = "statistics/normalization"  # "<area>/<subarea>", lowercase, '/' separated, 2 levels
kind        = "pure"                      # pure | series | stream
sig         = "(x: float, mean: float, sd: float) -> float"
cpp         = "scrub::math::zscore"       # fully qualified function (pure/series) or class (stream)
header      = "math/stats_norm.hpp"       # relative to runtime/include/scrub/
summary     = "Standard deviations a value sits from the mean."          # one line, <= 100 chars
formula     = "z = \\frac{x - \\mu}{\\sigma}"                            # LaTeX (KaTeX subset). Required when a formula exists
description = "Definition, units, edge cases, NaN behaviour, complexity, accuracy."
keywords    = ["standardize", "normalize", "outlier", "sigma", "standard deviations from mean"]   # >= 3, natural-language synonyms
example     = "zscore(12, 10, 2)"         # self-contained Scrub expression, literals only
result      = "1"                         # printed value of `example`; numbers compared with rel tol 1e-9. Omit if not testable
see_also    = ["stdev", "percentile_rank"]
```

`example` must be a single Scrub expression using only literals, list literals and catalog functions
(for `kind = "stream"` omit `example`/`result`, set `example_text = "..."` with an `over` snippet instead).
In Scrub text literals `{` starts an interpolation, so an example that needs a literal brace writes `\{` and `\}`.
`result` for lists prints as `[1, 2, 3]`, tuples as `(a, b)`, text as the raw text, bools `true/false`,
floats with up to 15 significant digits.

### `sig` grammar

`(` param `,` ... `)` `->` ret ; param = `name: type [= default]` ; defaults only on trailing params;
default is a numeric, bool or text literal (`nan` and other named constants are not allowed there; split the
function in two, or use a sentinel such as `0.0`). Types: `float int bool text time clock series ints texts matrix any`.
Return may be a tuple `(float, float)` or named tuple `(macd: float, signal: float, hist: float)`.

| sig type | C++ parameter | C++ return |
|---|---|---|
| `float` | `double` | `double` |
| `int` | `std::int64_t` | `std::int64_t` |
| `bool` | `bool` | `bool` |
| `text` | `std::string_view` | `std::string` |
| `series` | `std::span<const double>` | `std::vector<double>` |
| `ints` | `std::span<const std::int64_t>` | `std::vector<std::int64_t>` |
| `texts` | `std::span<const std::string>` | `std::vector<std::string>` |
| `matrix` | `const scrub::Matrix&` | `scrub::Matrix` |
| tuple | n/a | `std::tuple<...>` |

The C++ signature has **all** parameters; the compiler fills catalog defaults at the call site. Overloads
are not used by the compiler: one catalog entry ↔ one C++ signature. Provide differently named entries for
variants (`mean`, `mean_weighted`).

### Kinds

- **`pure`** — scalar in, scalar out (or tuple). `double f(double...)`.
- **`series`** — takes whole series (`series` params), returns scalar, series, matrix or tuple. Called with
  columns, lists or temporaries. `double f(std::span<const double>, ...)`.
- **`stream`** — per-row stateful function (rolling windows, recursive indicators, cumulative ops). `cpp`
  names a **class** with:

  ```cpp
  struct Sma {
    static constexpr int inputs = 1;            // per-row inputs (leading sig params)
    static constexpr std::int64_t memory = -1;  // rows of history that matter; -1 = unbounded (recursive)
    explicit Sma(std::int64_t n);               // constructor params = the remaining sig params, in order
    double push(double x);                      // returns this row's output (NaN until warmed up)
    void reset();
  };
  ```
  `push` takes exactly `inputs` doubles and returns `double`, or `std::tuple<double...>` for tuple returns.
  `memory = n` for fixed windows lets the runtime replay only the last `n` rows after a jump; recursive
  indicators (`ema`, `rsi`, `atr`) use `-1`. `sig` lists the inputs first, then the constructor params:
  `sig = "(x: float, n: int) -> float"`. The TOML entry MUST also carry `inputs = N` (equal to the class's
  `static constexpr int inputs`), because the compiler reads only the catalog.

### Constants

```toml
[[const]]
name = "speed_of_light"; aliases = ["c0"]; category = "constants/physics"; type = "float"
value = "299792458.0"; cpp = "scrub::math::speed_of_light"; header = "math/constants.hpp"
summary = "Speed of light in vacuum (m/s)."; keywords = ["c", "light speed"]
unit = "m/s"
```

## 3. Naming guidance

- Prefer the name a practitioner searches for: `stdev`, `variance`, `median`, `percentile`, `correlation`
  with common aliases (`std`, `var`, `corr`, `pearson`). Do not shadow language keywords or reserved
  words (`first`, `last`, `at`, `sort`, `join`, `list`, `table`, `time`, `clock`, `text`, `int`, `float`, `bool`).
  Use `first_value`, `last_value`, `sort_values`, `to_text`.
- Whole-series versions use the plain name (`mean`); rolling versions are `rolling_<name>` or the
  indicator's conventional name (`sma`). Cumulative: `cum_<name>`.
- Scalar angle functions use radians; provide `_deg` variants where common.

## 4. Testing

- Every catalog entry's C++ function is called by a test in `tests/math/<area>_test.cpp` using
  `tests/cpp/check.hpp`. Expected values come from SciPy/NumPy (generate once in Python 3.15 with
  numpy 2.5 and scipy 1.18 available on this machine; paste results as literals) or from published
  tables/identities. At least one non-trivial value per function plus NaN/empty edge cases.
- Build and run: `zig c++ -std=c++20 -O1 -Iruntime/include -Itests/cpp tests/math/<area>_test.cpp -o target/tests/<area>_test.exe`
  then run the exe (create `target/tests` first). A test file must exit 0 only when all checks pass.
- Validate the catalog: `python tools/catalog_check.py [stdlib/math/<area>.toml ...]` (schema, unique names,
  header exists, `cpp` symbol appears in the header, sig parses).
- Compile-time budget: one header should compile in < 400 ms with `-O1` on its own. Split large areas
  into several headers (e.g. `stats_desc.hpp`, `stats_tests.hpp`) so programs only include what they use.
