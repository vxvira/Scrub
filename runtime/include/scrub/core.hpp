// Scrub runtime core types. Header-only, C++20, no heavy includes.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace scrub {

using f64 = double;
using i64 = std::int64_t;

inline constexpr f64 NaN = std::numeric_limits<f64>::quiet_NaN();
inline constexpr f64 Inf = std::numeric_limits<f64>::infinity();

inline bool is_nan(f64 x) noexcept { return x != x; }
inline bool is_finite(f64 x) noexcept { return x - x == 0.0; }

using Vec = std::vector<f64>;
using Span = std::span<const f64>;

// Dense row-major matrix of doubles. Invalid results are all-NaN matrices (see nan_matrix) or empty().
struct Matrix {
  i64 rows = 0, cols = 0;
  std::vector<f64> a;

  Matrix() = default;
  Matrix(i64 r, i64 c, f64 fill = 0.0) : rows(r), cols(c), a(static_cast<std::size_t>(r * c), fill) {}

  f64& operator()(i64 r, i64 c) { return a[static_cast<std::size_t>(r * cols + c)]; }
  f64 operator()(i64 r, i64 c) const { return a[static_cast<std::size_t>(r * cols + c)]; }

  bool empty() const { return rows == 0 || cols == 0; }
  static Matrix zeros(i64 r, i64 c) { return Matrix(r, c, 0.0); }
  static Matrix nan_matrix(i64 r, i64 c) { return Matrix(r, c, NaN); }
  static Matrix identity(i64 n) {
    Matrix m(n, n, 0.0);
    for (i64 i = 0; i < n; ++i) m(i, i) = 1.0;
    return m;
  }
};

// Nanosecond time helpers. `time` values are i64 ns since the Unix epoch (UTC); `clock` values are i64 ns since midnight.
inline constexpr i64 ns_per_sec = 1'000'000'000LL;
inline constexpr i64 ns_per_min = 60 * ns_per_sec;
inline constexpr i64 ns_per_hour = 3600 * ns_per_sec;
inline constexpr i64 ns_per_day = 86400 * ns_per_sec;

}  // namespace scrub
