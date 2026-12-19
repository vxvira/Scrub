// Linear algebra basics: matrix construction and conversion, arithmetic, vectors, properties, LU based solvers.
//
// Conventions
//  * Matrices are scrub::Matrix, row-major, 0-based indices. Vectors are series (std::span<const double> / std::vector<double>).
//  * No exceptions. A shape or argument error (size mismatch, non-square where square is required, bad index, absurd size) returns
//    an empty Matrix / empty series / NaN. A numerical failure (non-finite input, singular matrix, failed factorisation) returns
//    an all-NaN matrix / series of the natural shape / NaN. Scalar functions propagate NaN.
//  * Matrix aggregates (sum, min, max, mean and the row/column versions) skip NaN like every series aggregate; everything that
//    does algebra (products, solves, norms, decompositions) lets NaN/Inf poison the result instead.
//  * Matrices larger than 25 million elements are refused (empty result) so a typo cannot exhaust memory.
//  * Decompositions (QR, SVD, eigenvalues, ...) live in linalg_decomp.hpp, statistics flavoured helpers in linalg_stats.hpp.
#pragma once
#include "../core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace scrub::math {

namespace detail::la {

inline constexpr i64 kMaxElems = 25'000'000;
inline constexpr f64 kEps = 2.220446049250313e-16;

inline bool dims_ok(i64 r, i64 c) { return r >= 0 && c >= 0 && (r == 0 || c <= kMaxElems / r); }
inline bool valid(const Matrix& m) { return dims_ok(m.rows, m.cols) && m.a.size() == static_cast<std::size_t>(m.rows * m.cols); }
inline bool finite(const Matrix& m) {
  for (f64 v : m.a)
    if (!is_finite(v)) return false;
  return true;
}
inline bool finite(Span v) {
  for (f64 x : v)
    if (!is_finite(x)) return false;
  return true;
}
inline bool square(const Matrix& m) { return m.rows == m.cols && m.rows > 0; }
inline Matrix nanm(i64 r, i64 c) { return dims_ok(r, c) ? Matrix::nan_matrix(r, c) : Matrix{}; }
inline Vec nanv(std::size_t n) { return Vec(n, NaN); }

inline bool ieq(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
    if (x != y) return false;
  }
  return true;
}

// Euclidean norm of n values spaced `stride` apart without overflow/underflow.
inline f64 nrm2(const f64* p, i64 n, i64 stride = 1) {
  f64 mx = 0.0;
  for (i64 i = 0; i < n; ++i) {
    f64 v = std::fabs(p[i * stride]);
    if (v != v) return NaN;
    mx = std::max(mx, v);
  }
  if (mx == 0.0 || mx == Inf) return mx;
  f64 s = 0.0;
  for (i64 i = 0; i < n; ++i) {
    f64 t = p[i * stride] / mx;
    s += t * t;
  }
  return mx * std::sqrt(s);
}
inline f64 nrm2(Span v) { return nrm2(v.data(), static_cast<i64>(v.size())); }

inline Matrix matmul(const Matrix& a, const Matrix& b) {
  Matrix c(a.rows, b.cols, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 k = 0; k < a.cols; ++k) {
      const f64 aik = a(i, k);
      const f64* bk = &b.a[static_cast<std::size_t>(k * b.cols)];
      f64* ci = &c.a[static_cast<std::size_t>(i * b.cols)];
      for (i64 j = 0; j < b.cols; ++j) ci[j] += aik * bk[j];
    }
  return c;
}
inline Matrix transposed(const Matrix& a) {
  Matrix t(a.cols, a.rows, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < a.cols; ++j) t(j, i) = a(i, j);
  return t;
}
inline Matrix eye(i64 n) { return Matrix::identity(n); }
inline f64 max_abs(const Matrix& a) {
  f64 m = 0.0;
  for (f64 v : a.a) m = std::max(m, std::fabs(v));
  return m;
}
inline f64 norm1(const Matrix& a) {
  f64 best = 0.0;
  for (i64 j = 0; j < a.cols; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < a.rows; ++i) s += std::fabs(a(i, j));
    best = std::max(best, s);
  }
  return best;
}

// LU with partial pivoting of an m x n matrix (finite input). PA = LU where row i of PA is row perm[i] of A.
struct Lu {
  Matrix a;               // packed: strictly lower part = L (unit diagonal implied), upper part = U
  std::vector<i64> perm;  // perm[i] = original row now at position i
  int sign = 1;           // sign of the permutation
  bool singular = false;  // a pivot was exactly zero
};
inline Lu lu_factor(const Matrix& in) {
  Lu f;
  f.a = in;
  const i64 m = in.rows, n = in.cols, k = std::min(m, n);
  f.perm.resize(static_cast<std::size_t>(m));
  std::iota(f.perm.begin(), f.perm.end(), i64{0});
  for (i64 j = 0; j < k; ++j) {
    i64 p = j;
    f64 best = std::fabs(f.a(j, j));
    for (i64 i = j + 1; i < m; ++i) {
      const f64 v = std::fabs(f.a(i, j));
      if (v > best) best = v, p = i;
    }
    if (best == 0.0) {
      f.singular = true;
      continue;
    }
    if (p != j) {
      for (i64 c = 0; c < n; ++c) std::swap(f.a(p, c), f.a(j, c));
      std::swap(f.perm[static_cast<std::size_t>(p)], f.perm[static_cast<std::size_t>(j)]);
      f.sign = -f.sign;
    }
    const f64 piv = f.a(j, j);
    for (i64 i = j + 1; i < m; ++i) {
      const f64 l = f.a(i, j) / piv;
      f.a(i, j) = l;
      if (l != 0.0)
        for (i64 c = j + 1; c < n; ++c) f.a(i, c) -= l * f.a(j, c);
    }
  }
  return f;
}
// Solve A X = B for a square factorisation (not singular). B has n rows.
inline Matrix lu_solve(const Lu& f, const Matrix& b) {
  const i64 n = f.a.rows, nr = b.cols;
  Matrix x(n, nr, 0.0);
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < nr; ++j) x(i, j) = b(f.perm[static_cast<std::size_t>(i)], j);
  for (i64 i = 0; i < n; ++i)
    for (i64 k = 0; k < i; ++k) {
      const f64 l = f.a(i, k);
      if (l != 0.0)
        for (i64 j = 0; j < nr; ++j) x(i, j) -= l * x(k, j);
    }
  for (i64 i = n - 1; i >= 0; --i) {
    for (i64 k = i + 1; k < n; ++k) {
      const f64 u = f.a(i, k);
      if (u != 0.0)
        for (i64 j = 0; j < nr; ++j) x(i, j) -= u * x(k, j);
    }
    const f64 d = f.a(i, i);
    for (i64 j = 0; j < nr; ++j) x(i, j) /= d;
  }
  return x;
}
// Inverse of a finite square matrix; returns false when a pivot is exactly zero.
inline bool invert(const Matrix& a, Matrix& out) {
  Lu f = lu_factor(a);
  if (f.singular) return false;
  out = lu_solve(f, Matrix::identity(a.rows));
  return true;
}
// Solve A x = b with the sign of the answer checked for finiteness of the factorisation only.
inline bool solve(const Matrix& a, const Matrix& b, Matrix& out) {
  Lu f = lu_factor(a);
  if (f.singular) return false;
  out = lu_solve(f, b);
  return true;
}

}  // namespace detail::la

// ===============================================================================================================
// Construction and conversion
// ===============================================================================================================

// values listed row by row
inline Matrix mat_from_rows(Span values, i64 cols) {
  if (cols < 1 || values.empty() || values.size() % static_cast<std::size_t>(cols) != 0) return Matrix{};
  const i64 rows = static_cast<i64>(values.size()) / cols;
  if (!detail::la::dims_ok(rows, cols)) return Matrix{};
  Matrix m(rows, cols, 0.0);
  std::copy(values.begin(), values.end(), m.a.begin());
  return m;
}
// values listed column by column
inline Matrix mat_from_cols(Span values, i64 rows) {
  if (rows < 1 || values.empty() || values.size() % static_cast<std::size_t>(rows) != 0) return Matrix{};
  const i64 cols = static_cast<i64>(values.size()) / rows;
  if (!detail::la::dims_ok(rows, cols)) return Matrix{};
  Matrix m(rows, cols, 0.0);
  for (i64 j = 0; j < cols; ++j)
    for (i64 i = 0; i < rows; ++i) m(i, j) = values[static_cast<std::size_t>(j * rows + i)];
  return m;
}
inline Vec mat_to_list(const Matrix& m) { return detail::la::valid(m) ? m.a : Vec{}; }
// column-major flattening (the "vec" operator)
inline Vec mat_vectorize(const Matrix& m) {
  if (!detail::la::valid(m)) return {};
  Vec v(m.a.size());
  for (i64 j = 0; j < m.cols; ++j)
    for (i64 i = 0; i < m.rows; ++i) v[static_cast<std::size_t>(j * m.rows + i)] = m(i, j);
  return v;
}
inline i64 mat_rows(const Matrix& m) { return m.rows; }
inline i64 mat_cols(const Matrix& m) { return m.cols; }
inline f64 mat_get(const Matrix& m, i64 i, i64 j) {
  if (!detail::la::valid(m) || i < 0 || j < 0 || i >= m.rows || j >= m.cols) return NaN;
  return m(i, j);
}
inline Matrix mat_set(const Matrix& m, i64 i, i64 j, f64 value) {
  if (!detail::la::valid(m) || i < 0 || j < 0 || i >= m.rows || j >= m.cols) return Matrix{};
  Matrix r = m;
  r(i, j) = value;
  return r;
}
inline Vec mat_row(const Matrix& m, i64 i) {
  if (!detail::la::valid(m) || i < 0 || i >= m.rows) return {};
  return Vec(m.a.begin() + i * m.cols, m.a.begin() + (i + 1) * m.cols);
}
inline Vec mat_col(const Matrix& m, i64 j) {
  if (!detail::la::valid(m) || j < 0 || j >= m.cols) return {};
  Vec v(static_cast<std::size_t>(m.rows));
  for (i64 i = 0; i < m.rows; ++i) v[static_cast<std::size_t>(i)] = m(i, j);
  return v;
}
// k-th diagonal: k = 0 main, k > 0 above, k < 0 below
inline Vec mat_diagonal(const Matrix& m, i64 k) {
  if (!detail::la::valid(m) || m.empty()) return {};
  const i64 n = k >= 0 ? std::min(m.rows, m.cols - k) : std::min(m.rows + k, m.cols);
  if (n <= 0) return {};
  Vec v(static_cast<std::size_t>(n));
  for (i64 t = 0; t < n; ++t) v[static_cast<std::size_t>(t)] = k >= 0 ? m(t, t + k) : m(t - k, t);
  return v;
}
inline Matrix mat_identity(i64 n) { return (n >= 1 && detail::la::dims_ok(n, n)) ? Matrix::identity(n) : Matrix{}; }
inline Matrix mat_zeros(i64 r, i64 c) { return (r >= 1 && c >= 1 && detail::la::dims_ok(r, c)) ? Matrix(r, c, 0.0) : Matrix{}; }
inline Matrix mat_ones(i64 r, i64 c) { return (r >= 1 && c >= 1 && detail::la::dims_ok(r, c)) ? Matrix(r, c, 1.0) : Matrix{}; }
inline Matrix mat_full(i64 r, i64 c, f64 value) { return (r >= 1 && c >= 1 && detail::la::dims_ok(r, c)) ? Matrix(r, c, value) : Matrix{}; }
// square matrix with v on the k-th diagonal
inline Matrix mat_diag(Span v, i64 k) {
  if (v.empty()) return Matrix{};
  const i64 n = static_cast<i64>(v.size()) + (k < 0 ? -k : k);
  if (!detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 0.0);
  for (i64 t = 0; t < static_cast<i64>(v.size()); ++t) {
    if (k >= 0) m(t, t + k) = v[static_cast<std::size_t>(t)];
    else m(t - k, t) = v[static_cast<std::size_t>(t)];
  }
  return m;
}
inline Matrix mat_transpose(const Matrix& m) { return detail::la::valid(m) ? detail::la::transposed(m) : Matrix{}; }
// Row-major reshape; one of r, c may be -1 (inferred).
inline Matrix mat_reshape(const Matrix& m, i64 r, i64 c) {
  if (!detail::la::valid(m) || m.empty()) return Matrix{};
  const i64 total = m.rows * m.cols;
  if (r == -1 && c > 0 && total % c == 0) r = total / c;
  else if (c == -1 && r > 0 && total % r == 0) c = total / r;
  if (r < 1 || c < 1 || !detail::la::dims_ok(r, c) || r * c != total) return Matrix{};
  Matrix o = m;
  o.rows = r;
  o.cols = c;
  return o;
}
inline Matrix mat_hstack(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || !detail::la::dims_ok(a.rows, a.cols + b.cols)) return Matrix{};
  Matrix m(a.rows, a.cols + b.cols, 0.0);
  for (i64 i = 0; i < a.rows; ++i) {
    for (i64 j = 0; j < a.cols; ++j) m(i, j) = a(i, j);
    for (i64 j = 0; j < b.cols; ++j) m(i, a.cols + j) = b(i, j);
  }
  return m;
}
inline Matrix mat_vstack(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.cols != b.cols || !detail::la::dims_ok(a.rows + b.rows, a.cols)) return Matrix{};
  Matrix m(a.rows + b.rows, a.cols, 0.0);
  std::copy(a.a.begin(), a.a.end(), m.a.begin());
  std::copy(b.a.begin(), b.a.end(), m.a.begin() + static_cast<std::ptrdiff_t>(a.a.size()));
  return m;
}
// rows r0..r1-1 and columns c0..c1-1 (half open, like slicing)
inline Matrix mat_submatrix(const Matrix& m, i64 r0, i64 r1, i64 c0, i64 c1) {
  if (!detail::la::valid(m) || r0 < 0 || c0 < 0 || r1 <= r0 || c1 <= c0 || r1 > m.rows || c1 > m.cols) return Matrix{};
  Matrix s(r1 - r0, c1 - c0, 0.0);
  for (i64 i = r0; i < r1; ++i)
    for (i64 j = c0; j < c1; ++j) s(i - r0, j - c0) = m(i, j);
  return s;
}
inline Matrix mat_triu(const Matrix& m, i64 k) {
  if (!detail::la::valid(m) || m.empty()) return Matrix{};
  Matrix r = m;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if (j - i < k) r(i, j) = 0.0;
  return r;
}
inline Matrix mat_tril(const Matrix& m, i64 k) {
  if (!detail::la::valid(m) || m.empty()) return Matrix{};
  Matrix r = m;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if (j - i > k) r(i, j) = 0.0;
  return r;
}
inline Matrix mat_swap_rows(const Matrix& m, i64 i, i64 j) {
  if (!detail::la::valid(m) || i < 0 || j < 0 || i >= m.rows || j >= m.rows) return Matrix{};
  Matrix r = m;
  for (i64 c = 0; c < m.cols; ++c) std::swap(r(i, c), r(j, c));
  return r;
}
inline Matrix mat_swap_cols(const Matrix& m, i64 i, i64 j) {
  if (!detail::la::valid(m) || i < 0 || j < 0 || i >= m.cols || j >= m.cols) return Matrix{};
  Matrix r = m;
  for (i64 c = 0; c < m.rows; ++c) std::swap(r(c, i), r(c, j));
  return r;
}
inline Matrix mat_drop_row(const Matrix& m, i64 i) {
  if (!detail::la::valid(m) || i < 0 || i >= m.rows || m.rows < 2) return Matrix{};
  Matrix r(m.rows - 1, m.cols, 0.0);
  for (i64 a = 0, o = 0; a < m.rows; ++a) {
    if (a == i) continue;
    for (i64 c = 0; c < m.cols; ++c) r(o, c) = m(a, c);
    ++o;
  }
  return r;
}
inline Matrix mat_drop_col(const Matrix& m, i64 j) {
  if (!detail::la::valid(m) || j < 0 || j >= m.cols || m.cols < 2) return Matrix{};
  Matrix r(m.rows, m.cols - 1, 0.0);
  for (i64 a = 0; a < m.rows; ++a)
    for (i64 c = 0, o = 0; c < m.cols; ++c) {
      if (c == j) continue;
      r(a, o++) = m(a, c);
    }
  return r;
}
inline Matrix mat_flip_lr(const Matrix& m) {
  if (!detail::la::valid(m)) return Matrix{};
  Matrix r = m;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j) r(i, j) = m(i, m.cols - 1 - j);
  return r;
}
inline Matrix mat_flip_ud(const Matrix& m) {
  if (!detail::la::valid(m)) return Matrix{};
  Matrix r = m;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j) r(i, j) = m(m.rows - 1 - i, j);
  return r;
}

// ---- special matrices --------------------------------------------------------------------------------------------

// numpy.vander: columns x^(n-1) ... x^0 (or ascending when increasing)
inline Matrix mat_vandermonde(Span x, i64 n, bool increasing) {
  if (x.empty() || n < 1 || !detail::la::dims_ok(static_cast<i64>(x.size()), n)) return Matrix{};
  Matrix m(static_cast<i64>(x.size()), n, 1.0);
  for (i64 i = 0; i < m.rows; ++i) {
    f64 p = 1.0;
    for (i64 k = 0; k < n; ++k) {
      m(i, increasing ? k : n - 1 - k) = p;
      p *= x[static_cast<std::size_t>(i)];
    }
  }
  return m;
}
inline Matrix mat_hilbert(i64 n) {
  if (n < 1 || !detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 0.0);
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) m(i, j) = 1.0 / static_cast<f64>(i + j + 1);
  return m;
}
// scipy.linalg.toeplitz(c, r): first column c, first row r (r[0] is ignored, c[0] wins)
inline Matrix mat_toeplitz(Span c, Span r) {
  if (c.empty() || r.empty() || !detail::la::dims_ok(static_cast<i64>(c.size()), static_cast<i64>(r.size()))) return Matrix{};
  Matrix m(static_cast<i64>(c.size()), static_cast<i64>(r.size()), 0.0);
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j) m(i, j) = i >= j ? c[static_cast<std::size_t>(i - j)] : r[static_cast<std::size_t>(j - i)];
  return m;
}
// scipy.linalg.circulant(c): first column c, each column is the previous one rotated down by one
inline Matrix mat_circulant(Span c) {
  const i64 n = static_cast<i64>(c.size());
  if (n < 1 || !detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 0.0);
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) m(i, j) = c[static_cast<std::size_t>(((i - j) % n + n) % n)];
  return m;
}
// scipy.linalg.hankel(c, r): first column c, last row r (r[0] is ignored, c.back() wins)
inline Matrix mat_hankel(Span c, Span r) {
  if (c.empty() || r.empty() || !detail::la::dims_ok(static_cast<i64>(c.size()), static_cast<i64>(r.size()))) return Matrix{};
  const i64 nc = static_cast<i64>(c.size());
  Matrix m(nc, static_cast<i64>(r.size()), 0.0);
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j) m(i, j) = i + j < nc ? c[static_cast<std::size_t>(i + j)] : r[static_cast<std::size_t>(i + j - (nc - 1))];
  return m;
}
// Companion matrix of a polynomial given highest degree first (scipy.linalg.companion)
inline Matrix mat_companion(Span p) {
  if (p.size() < 2 || !(p[0] != 0.0) || !is_finite(p[0])) return Matrix{};
  const i64 n = static_cast<i64>(p.size()) - 1;
  if (!detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 0.0);
  for (i64 j = 0; j < n; ++j) m(0, j) = -p[static_cast<std::size_t>(j + 1)] / p[0];
  for (i64 i = 1; i < n; ++i) m(i, i - 1) = 1.0;
  return m;
}
// symmetric Pascal matrix P(i, j) = C(i + j, i)
inline Matrix mat_pascal(i64 n) {
  if (n < 1 || !detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 1.0);
  for (i64 i = 1; i < n; ++i)
    for (i64 j = 1; j < n; ++j) m(i, j) = m(i - 1, j) + m(i, j - 1);
  return m;
}
// counter-clockwise 2-D rotation by theta radians
inline Matrix mat_rotation(f64 theta) {
  if (!is_finite(theta)) return Matrix::nan_matrix(2, 2);
  Matrix m(2, 2, 0.0);
  m(0, 0) = m(1, 1) = std::cos(theta);
  m(1, 0) = std::sin(theta);
  m(0, 1) = -m(1, 0);
  return m;
}
// n x n tridiagonal matrix from sub-diagonal (n-1), diagonal (n), super-diagonal (n-1)
inline Matrix mat_tridiagonal(Span lower, Span diag, Span upper) {
  const i64 n = static_cast<i64>(diag.size());
  if (n < 1 || lower.size() + 1 != diag.size() || upper.size() + 1 != diag.size() || !detail::la::dims_ok(n, n)) return Matrix{};
  Matrix m(n, n, 0.0);
  for (i64 i = 0; i < n; ++i) {
    m(i, i) = diag[static_cast<std::size_t>(i)];
    if (i + 1 < n) m(i + 1, i) = lower[static_cast<std::size_t>(i)], m(i, i + 1) = upper[static_cast<std::size_t>(i)];
  }
  return m;
}

// ===============================================================================================================
// Arithmetic
// ===============================================================================================================

inline Matrix mat_add(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] += b.a[i];
  return r;
}
inline Matrix mat_sub(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] -= b.a[i];
  return r;
}
inline Matrix mat_hadamard(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] *= b.a[i];
  return r;
}
inline Matrix mat_hdiv(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] /= b.a[i];
  return r;
}
inline Matrix mat_scale(const Matrix& m, f64 s) {
  if (!detail::la::valid(m)) return Matrix{};
  Matrix r = m;
  for (f64& v : r.a) v *= s;
  return r;
}
inline Matrix mat_add_scalar(const Matrix& m, f64 s) {
  if (!detail::la::valid(m)) return Matrix{};
  Matrix r = m;
  for (f64& v : r.a) v += s;
  return r;
}
inline Matrix mat_abs(const Matrix& m) {
  if (!detail::la::valid(m)) return Matrix{};
  Matrix r = m;
  for (f64& v : r.a) v = std::fabs(v);
  return r;
}
// alpha * A + beta * B
inline Matrix mat_lincomb(const Matrix& a, f64 alpha, const Matrix& b, f64 beta) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  Matrix r = a;
  for (std::size_t i = 0; i < r.a.size(); ++i) r.a[i] = alpha * a.a[i] + beta * b.a[i];
  return r;
}
inline Matrix mat_mul(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.cols != b.rows || !detail::la::dims_ok(a.rows, b.cols)) return Matrix{};
  return detail::la::matmul(a, b);
}
inline Matrix mat_commutator(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || !detail::la::square(a) || a.rows != b.rows || a.cols != b.cols) return Matrix{};
  return mat_sub(detail::la::matmul(a, b), detail::la::matmul(b, a));
}
// Kronecker product
inline Matrix mat_kron(const Matrix& a, const Matrix& b) {
  if (!detail::la::valid(a) || !detail::la::valid(b) || a.empty() || b.empty()) return Matrix{};
  if (!detail::la::dims_ok(a.rows, b.rows) || !detail::la::dims_ok(a.cols, b.cols) || !detail::la::dims_ok(a.rows * b.rows, a.cols * b.cols)) return Matrix{};
  Matrix k(a.rows * b.rows, a.cols * b.cols, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < a.cols; ++j) {
      const f64 s = a(i, j);
      for (i64 p = 0; p < b.rows; ++p)
        for (i64 q = 0; q < b.cols; ++q) k(i * b.rows + p, j * b.cols + q) = s * b(p, q);
    }
  return k;
}
// A^n for integer n (negative n uses the inverse). Square matrices only.
inline Matrix mat_power(const Matrix& a, i64 n) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  if (n == 0) return Matrix::identity(a.rows);
  Matrix base = a;
  if (n < 0) {
    Matrix inv;
    if (!invert(a, inv)) return nanm(a.rows, a.cols);
    base = inv;
  }
  std::uint64_t e = n < 0 ? static_cast<std::uint64_t>(-(n + 1)) + 1u : static_cast<std::uint64_t>(n);
  Matrix result = Matrix::identity(a.rows);
  bool have = false;
  while (e) {
    if (e & 1u) result = have ? matmul(result, base) : base, have = true;
    e >>= 1;
    if (e) base = matmul(base, base);
  }
  return result;
}
inline f64 mat_dot(Span a, Span b) {
  if (a.empty() || a.size() != b.size()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
  return s;
}
inline Matrix mat_outer(Span a, Span b) {
  if (a.empty() || b.empty() || !detail::la::dims_ok(static_cast<i64>(a.size()), static_cast<i64>(b.size()))) return Matrix{};
  Matrix m(static_cast<i64>(a.size()), static_cast<i64>(b.size()), 0.0);
  for (std::size_t i = 0; i < a.size(); ++i)
    for (std::size_t j = 0; j < b.size(); ++j) m(static_cast<i64>(i), static_cast<i64>(j)) = a[i] * b[j];
  return m;
}
// M v
inline Vec mat_apply_vec(const Matrix& m, Span v) {
  if (!detail::la::valid(m) || m.empty() || m.cols != static_cast<i64>(v.size())) return {};
  Vec r(static_cast<std::size_t>(m.rows), 0.0);
  for (i64 i = 0; i < m.rows; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < m.cols; ++j) s += m(i, j) * v[static_cast<std::size_t>(j)];
    r[static_cast<std::size_t>(i)] = s;
  }
  return r;
}
// v^T M (row vector times matrix)
inline Vec vec_apply_mat(Span v, const Matrix& m) {
  if (!detail::la::valid(m) || m.empty() || m.rows != static_cast<i64>(v.size())) return {};
  Vec r(static_cast<std::size_t>(m.cols), 0.0);
  for (i64 i = 0; i < m.rows; ++i) {
    const f64 vi = v[static_cast<std::size_t>(i)];
    for (i64 j = 0; j < m.cols; ++j) r[static_cast<std::size_t>(j)] += vi * m(i, j);
  }
  return r;
}
// x^T M y
inline f64 mat_bilinear_form(Span x, const Matrix& m, Span y) {
  if (!detail::la::valid(m) || m.empty() || m.rows != static_cast<i64>(x.size()) || m.cols != static_cast<i64>(y.size())) return NaN;
  f64 s = 0.0;
  for (i64 i = 0; i < m.rows; ++i) {
    f64 t = 0.0;
    for (i64 j = 0; j < m.cols; ++j) t += m(i, j) * y[static_cast<std::size_t>(j)];
    s += x[static_cast<std::size_t>(i)] * t;
  }
  return s;
}
// x^T M x
inline f64 mat_quadratic_form(Span x, const Matrix& m) { return mat_bilinear_form(x, m, x); }
inline Vec cross3(Span a, Span b) {
  if (a.size() != 3 || b.size() != 3) return {};
  return Vec{a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
// a . (b x c)
inline f64 triple_product(Span a, Span b, Span c) {
  if (a.size() != 3 || b.size() != 3 || c.size() != 3) return NaN;
  const Vec x = cross3(b, c);
  return a[0] * x[0] + a[1] * x[1] + a[2] * x[2];
}

// ===============================================================================================================
// Vectors
// ===============================================================================================================

// p-norm: p = 2 default, p = inf max |x|, p = -inf min |x|, p = 0 counts non-zeros, other p: (sum |x|^p)^(1/p)
inline f64 vec_norm(Span v, f64 p) {
  if (v.empty() || p != p) return NaN;
  for (f64 x : v)
    if (x != x) return NaN;
  if (p == 2.0) return detail::la::nrm2(v);
  if (p == Inf) {
    f64 m = 0.0;
    for (f64 x : v) m = std::max(m, std::fabs(x));
    return m;
  }
  if (p == -Inf) {
    f64 m = Inf;
    for (f64 x : v) m = std::min(m, std::fabs(x));
    return m;
  }
  if (p == 0.0) {
    f64 c = 0.0;
    for (f64 x : v) c += x != 0.0;
    return c;
  }
  if (p == 1.0) {
    f64 s = 0.0;
    for (f64 x : v) s += std::fabs(x);
    return s;
  }
  f64 mx = 0.0;
  for (f64 x : v) mx = std::max(mx, std::fabs(x));
  if (mx == 0.0) return p > 0.0 ? 0.0 : Inf;
  if (mx == Inf) return p > 0.0 ? Inf : NaN;
  if (p < 0.0) {
    f64 s = 0.0;
    for (f64 x : v) s += std::pow(std::fabs(x), p);
    return std::pow(s, 1.0 / p);
  }
  f64 s = 0.0;
  for (f64 x : v) s += std::pow(std::fabs(x) / mx, p);
  return mx * std::pow(s, 1.0 / p);
}
inline Vec vec_normalize(Span v, f64 p) {
  if (v.empty()) return {};
  const f64 n = vec_norm(v, p);
  Vec r(v.size());
  if (!(n > 0.0) || !is_finite(n)) return Vec(v.size(), NaN);
  for (std::size_t i = 0; i < v.size(); ++i) r[i] = v[i] / n;
  return r;
}
// angle in radians in [0, pi] between two vectors (Kahan's stable formula)
inline f64 vec_angle(Span a, Span b) {
  if (a.empty() || a.size() != b.size()) return NaN;
  const f64 na = detail::la::nrm2(a), nb = detail::la::nrm2(b);
  if (!(na > 0.0) || !(nb > 0.0) || !is_finite(na) || !is_finite(nb)) return NaN;
  Vec d(a.size()), s(a.size());
  for (std::size_t i = 0; i < a.size(); ++i) d[i] = a[i] / na - b[i] / nb, s[i] = a[i] / na + b[i] / nb;
  return 2.0 * std::atan2(detail::la::nrm2(d), detail::la::nrm2(s));
}
inline f64 vec_cosine_similarity(Span a, Span b) {
  if (a.empty() || a.size() != b.size()) return NaN;
  const f64 na = detail::la::nrm2(a), nb = detail::la::nrm2(b);
  if (!(na > 0.0) || !(nb > 0.0) || !is_finite(na) || !is_finite(nb)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += (a[i] / na) * (b[i] / nb);
  return std::max(-1.0, std::min(1.0, s));
}
// projection of a onto b
inline Vec vec_project(Span a, Span onto) {
  if (a.empty() || a.size() != onto.size()) return {};
  const f64 bb = mat_dot(onto, onto);
  if (!(bb > 0.0) || !is_finite(bb)) return Vec(a.size(), NaN);
  const f64 k = mat_dot(a, onto) / bb;
  Vec r(a.size());
  for (std::size_t i = 0; i < a.size(); ++i) r[i] = k * onto[i];
  return r;
}
inline f64 vec_distance(Span a, Span b, f64 p) {
  if (a.empty() || a.size() != b.size()) return NaN;
  Vec d(a.size());
  for (std::size_t i = 0; i < a.size(); ++i) d[i] = a[i] - b[i];
  return vec_norm(d, p);
}

// ===============================================================================================================
// Properties
// ===============================================================================================================

inline f64 mat_trace(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return NaN;
  f64 s = 0.0;
  for (i64 i = 0; i < std::min(m.rows, m.cols); ++i) s += m(i, i);
  return s;
}
inline f64 mat_det(const Matrix& m) {
  using namespace detail::la;
  if (!valid(m) || !square(m)) return NaN;
  if (!finite(m)) return NaN;
  Lu f = lu_factor(m);
  if (f.singular) return 0.0;
  f64 d = f.sign;
  for (i64 i = 0; i < m.rows; ++i) d *= f.a(i, i);
  return d;
}
// (sign, log|det|): sign 0 and log -inf for a singular matrix; avoids overflow of the plain determinant
inline std::tuple<f64, f64> mat_slogdet(const Matrix& m) {
  using namespace detail::la;
  if (!valid(m) || !square(m) || !finite(m)) return {NaN, NaN};
  Lu f = lu_factor(m);
  if (f.singular) return {0.0, -Inf};
  f64 sign = f.sign, logd = 0.0;
  for (i64 i = 0; i < m.rows; ++i) {
    const f64 d = f.a(i, i);
    if (d < 0.0) sign = -sign;
    logd += std::log(std::fabs(d));
  }
  return {sign, logd};
}
inline f64 mat_sum(const Matrix& m) {
  if (!detail::la::valid(m)) return NaN;
  f64 s = 0.0, c = 0.0;  // Kahan-Neumaier
  for (f64 v : m.a) {
    if (v != v) continue;
    const f64 t = s + v;
    c += std::fabs(s) >= std::fabs(v) ? (s - t) + v : (v - t) + s;
    s = t;
  }
  return s + c;
}
inline f64 mat_min(const Matrix& m) {
  if (!detail::la::valid(m)) return NaN;
  f64 r = NaN;
  for (f64 v : m.a)
    if (v == v && !(r <= v)) r = v;
  return r;
}
inline f64 mat_max(const Matrix& m) {
  if (!detail::la::valid(m)) return NaN;
  f64 r = NaN;
  for (f64 v : m.a)
    if (v == v && !(r >= v)) r = v;
  return r;
}
inline f64 mat_mean(const Matrix& m) {
  if (!detail::la::valid(m)) return NaN;
  f64 n = 0.0;
  for (f64 v : m.a) n += v == v;
  return n > 0.0 ? mat_sum(m) / n : NaN;
}
inline Vec mat_row_sums(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return {};
  Vec r(static_cast<std::size_t>(m.rows), 0.0);
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if (m(i, j) == m(i, j)) r[static_cast<std::size_t>(i)] += m(i, j);
  return r;
}
inline Vec mat_col_sums(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return {};
  Vec r(static_cast<std::size_t>(m.cols), 0.0);
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if (m(i, j) == m(i, j)) r[static_cast<std::size_t>(j)] += m(i, j);
  return r;
}
inline Vec mat_row_means(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return {};
  Vec r(static_cast<std::size_t>(m.rows), NaN);
  for (i64 i = 0; i < m.rows; ++i) {
    f64 s = 0.0, n = 0.0;
    for (i64 j = 0; j < m.cols; ++j)
      if (m(i, j) == m(i, j)) s += m(i, j), n += 1.0;
    if (n > 0.0) r[static_cast<std::size_t>(i)] = s / n;
  }
  return r;
}
inline Vec mat_col_means(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return {};
  Vec r(static_cast<std::size_t>(m.cols), NaN);
  for (i64 j = 0; j < m.cols; ++j) {
    f64 s = 0.0, n = 0.0;
    for (i64 i = 0; i < m.rows; ++i)
      if (m(i, j) == m(i, j)) s += m(i, j), n += 1.0;
    if (n > 0.0) r[static_cast<std::size_t>(j)] = s / n;
  }
  return r;
}
inline f64 mat_norm_fro(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return NaN;
  return detail::la::nrm2(m.a.data(), static_cast<i64>(m.a.size()));
}
inline f64 mat_norm_1(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return NaN;
  f64 best = 0.0;
  for (i64 j = 0; j < m.cols; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < m.rows; ++i) s += std::fabs(m(i, j));
    if (s != s) return NaN;
    best = std::max(best, s);
  }
  return best;
}
inline f64 mat_norm_inf(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return NaN;
  f64 best = 0.0;
  for (i64 i = 0; i < m.rows; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < m.cols; ++j) s += std::fabs(m(i, j));
    if (s != s) return NaN;
    best = std::max(best, s);
  }
  return best;
}
inline f64 mat_norm_max(const Matrix& m) {
  if (!detail::la::valid(m) || m.empty()) return NaN;
  f64 best = 0.0;
  for (f64 v : m.a) {
    if (v != v) return NaN;
    best = std::max(best, std::fabs(v));
  }
  return best;
}
inline bool mat_is_square(const Matrix& m) { return detail::la::valid(m) && detail::la::square(m); }
inline bool mat_has_nan(const Matrix& m) {
  for (f64 v : m.a)
    if (v != v) return true;
  return false;
}
// |a_ij - a_ji| <= tol * (1 + max(|a_ij|, |a_ji|)) for all i, j
inline bool mat_is_symmetric(const Matrix& m, f64 tol) {
  if (!detail::la::valid(m) || !detail::la::square(m) || !(tol >= 0.0)) return false;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = i + 1; j < m.cols; ++j) {
      const f64 x = m(i, j), y = m(j, i);
      if (!(std::fabs(x - y) <= tol * (1.0 + std::max(std::fabs(x), std::fabs(y))))) return false;
    }
  return true;
}
// every off-diagonal entry has magnitude <= tol
inline bool mat_is_diagonal(const Matrix& m, f64 tol) {
  if (!detail::la::valid(m) || m.empty() || !(tol >= 0.0)) return false;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if (i != j && !(std::fabs(m(i, j)) <= tol)) return false;
  return true;
}
// upper = true: all entries below the diagonal have magnitude <= tol; false: all entries above
inline bool mat_is_triangular(const Matrix& m, bool upper, f64 tol) {
  if (!detail::la::valid(m) || m.empty() || !(tol >= 0.0)) return false;
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.cols; ++j)
      if ((upper ? i > j : i < j) && !(std::fabs(m(i, j)) <= tol)) return false;
  return true;
}
// square with max |M^T M - I| <= tol
inline bool mat_is_orthogonal(const Matrix& m, f64 tol) {
  using namespace detail::la;
  if (!valid(m) || !square(m) || !(tol >= 0.0)) return false;
  const Matrix g = matmul(transposed(m), m);
  for (i64 i = 0; i < g.rows; ++i)
    for (i64 j = 0; j < g.cols; ++j)
      if (!(std::fabs(g(i, j) - (i == j ? 1.0 : 0.0)) <= tol)) return false;
  return true;
}

// ===============================================================================================================
// Solvers (LU with partial pivoting)
// ===============================================================================================================

// Inverse of a square matrix. A matrix with an exactly zero pivot is singular (all-NaN result); a numerically singular
// matrix returns huge entries, check mat_cond.
inline Matrix mat_inverse(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || !square(a)) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.cols);
  Matrix inv;
  return invert(a, inv) ? inv : nanm(a.rows, a.cols);
}
// Solve A X = B, B has the same number of rows as A.
inline Matrix mat_solve(const Matrix& a, const Matrix& b) {
  using namespace detail::la;
  if (!valid(a) || !valid(b) || !square(a) || b.rows != a.rows || b.cols < 1) return Matrix{};
  if (!finite(a) || !finite(b)) return nanm(b.rows, b.cols);
  Matrix x;
  return solve(a, b, x) ? x : nanm(b.rows, b.cols);
}
inline Vec solve_vec(const Matrix& a, Span b) {
  using namespace detail::la;
  if (!valid(a) || !square(a) || static_cast<i64>(b.size()) != a.rows) return {};
  if (!finite(a) || !finite(b)) return nanv(b.size());
  Matrix rhs(a.rows, 1, 0.0);
  for (i64 i = 0; i < a.rows; ++i) rhs(i, 0) = b[static_cast<std::size_t>(i)];
  Matrix x;
  if (!solve(a, rhs, x)) return nanv(b.size());
  return x.a;
}
// Forward (lower) or backward (upper) substitution; only the relevant triangle of a is read.
inline Matrix mat_solve_triangular(const Matrix& a, const Matrix& b, bool lower) {
  using namespace detail::la;
  if (!valid(a) || !valid(b) || !square(a) || b.rows != a.rows || b.cols < 1) return Matrix{};
  if (!finite(a) || !finite(b)) return nanm(b.rows, b.cols);
  const i64 n = a.rows, nr = b.cols;
  for (i64 i = 0; i < n; ++i)
    if (a(i, i) == 0.0) return nanm(b.rows, b.cols);
  Matrix x = b;
  if (lower) {
    for (i64 i = 0; i < n; ++i) {
      for (i64 k = 0; k < i; ++k)
        for (i64 j = 0; j < nr; ++j) x(i, j) -= a(i, k) * x(k, j);
      for (i64 j = 0; j < nr; ++j) x(i, j) /= a(i, i);
    }
  } else {
    for (i64 i = n - 1; i >= 0; --i) {
      for (i64 k = i + 1; k < n; ++k)
        for (i64 j = 0; j < nr; ++j) x(i, j) -= a(i, k) * x(k, j);
      for (i64 j = 0; j < nr; ++j) x(i, j) /= a(i, i);
    }
  }
  return x;
}
// Thomas algorithm for a tridiagonal system without pivoting (diagonally dominant or SPD systems)
inline Vec tridiagonal_solve(Span lower, Span diag, Span upper, Span rhs) {
  const std::size_t n = diag.size();
  if (n < 1 || lower.size() + 1 != n || upper.size() + 1 != n || rhs.size() != n) return {};
  if (!detail::la::finite(lower) || !detail::la::finite(diag) || !detail::la::finite(upper) || !detail::la::finite(rhs)) return Vec(n, NaN);
  Vec c(n, 0.0), d(n, 0.0), x(n, 0.0);
  if (diag[0] == 0.0) return Vec(n, NaN);
  c[0] = n > 1 ? upper[0] / diag[0] : 0.0;
  d[0] = rhs[0] / diag[0];
  for (std::size_t i = 1; i < n; ++i) {
    const f64 den = diag[i] - lower[i - 1] * c[i - 1];
    if (den == 0.0) return Vec(n, NaN);
    if (i + 1 < n) c[i] = upper[i] / den;
    d[i] = (rhs[i] - lower[i - 1] * d[i - 1]) / den;
  }
  x[n - 1] = d[n - 1];
  for (std::size_t i = n - 1; i-- > 0;) x[i] = d[i] - c[i] * x[i + 1];
  return x;
}
// Reduced row echelon form by Gauss-Jordan with partial pivoting; entries with |pivot| <= tol * max|a| count as zero.
inline Matrix mat_rref(const Matrix& m, f64 tol) {
  using namespace detail::la;
  if (!valid(m) || m.empty() || !(tol >= 0.0)) return Matrix{};
  if (!finite(m)) return nanm(m.rows, m.cols);
  Matrix a = m;
  const f64 cut = tol * max_abs(m);
  i64 r = 0;
  for (i64 c = 0; c < a.cols && r < a.rows; ++c) {
    i64 p = r;
    for (i64 i = r + 1; i < a.rows; ++i)
      if (std::fabs(a(i, c)) > std::fabs(a(p, c))) p = i;
    if (!(std::fabs(a(p, c)) > cut)) {
      for (i64 i = r; i < a.rows; ++i) a(i, c) = 0.0;
      continue;
    }
    for (i64 j = 0; j < a.cols; ++j) std::swap(a(p, j), a(r, j));
    const f64 piv = a(r, c);
    for (i64 j = 0; j < a.cols; ++j) a(r, j) /= piv;
    a(r, c) = 1.0;
    for (i64 i = 0; i < a.rows; ++i) {
      if (i == r) continue;
      const f64 f = a(i, c);
      if (f == 0.0) continue;
      for (i64 j = 0; j < a.cols; ++j) a(i, j) -= f * a(r, j);
      a(i, c) = 0.0;
    }
    ++r;
  }
  return a;
}
// Conjugate gradient for symmetric positive definite A. Stops when |r| <= tol |b|; max_iter <= 0 means 10 n + 100.
// Returns all-NaN if it does not converge or A is not positive definite along the search path.
inline Vec conjugate_gradient(const Matrix& a, Span b, f64 tol, i64 max_iter) {
  using namespace detail::la;
  const i64 n = a.rows;
  if (!valid(a) || !square(a) || static_cast<i64>(b.size()) != n || !(tol > 0.0)) return {};
  if (!finite(a) || !finite(b)) return nanv(b.size());
  if (max_iter <= 0) max_iter = 10 * n + 100;
  Vec x(b.size(), 0.0), r(b.begin(), b.end()), p = r, ap(b.size());
  const f64 bn = nrm2(b);
  if (bn == 0.0) return x;
  f64 rs = 0.0;
  for (f64 v : r) rs += v * v;
  for (i64 it = 0; it < max_iter; ++it) {
    if (std::sqrt(rs) <= tol * bn) return x;
    ap = mat_apply_vec(a, p);
    f64 pap = 0.0;
    for (std::size_t i = 0; i < p.size(); ++i) pap += p[i] * ap[i];
    if (!(pap > 0.0)) return nanv(b.size());
    const f64 alpha = rs / pap;
    f64 rs2 = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i) {
      x[i] += alpha * p[i];
      r[i] -= alpha * ap[i];
      rs2 += r[i] * r[i];
    }
    const f64 beta = rs2 / rs;
    rs = rs2;
    for (std::size_t i = 0; i < p.size(); ++i) p[i] = r[i] + beta * p[i];
  }
  return std::sqrt(rs) <= tol * bn ? x : nanv(b.size());
}
// Gauss-Seidel sweeps from x = 0 until the max change is <= tol * (1 + max|x|); NaN when it fails to converge.
inline Vec gauss_seidel(const Matrix& a, Span b, f64 tol, i64 max_iter) {
  using namespace detail::la;
  const i64 n = a.rows;
  if (!valid(a) || !square(a) || static_cast<i64>(b.size()) != n || !(tol > 0.0)) return {};
  if (!finite(a) || !finite(b)) return nanv(b.size());
  for (i64 i = 0; i < n; ++i)
    if (a(i, i) == 0.0) return nanv(b.size());
  if (max_iter <= 0) max_iter = 10000;
  Vec x(b.size(), 0.0);
  for (i64 it = 0; it < max_iter; ++it) {
    f64 change = 0.0, mx = 0.0;
    for (i64 i = 0; i < n; ++i) {
      f64 s = b[static_cast<std::size_t>(i)];
      for (i64 j = 0; j < n; ++j)
        if (j != i) s -= a(i, j) * x[static_cast<std::size_t>(j)];
      s /= a(i, i);
      change = std::max(change, std::fabs(s - x[static_cast<std::size_t>(i)]));
      x[static_cast<std::size_t>(i)] = s;
      mx = std::max(mx, std::fabs(s));
    }
    if (!is_finite(mx)) return nanv(b.size());
    if (change <= tol * (1.0 + mx)) return x;
  }
  return nanv(b.size());
}

}  // namespace scrub::math
