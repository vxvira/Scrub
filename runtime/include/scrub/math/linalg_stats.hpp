// Statistics flavoured linear algebra: Mahalanobis distance, Gram/hat matrices and leverage, PCA, ridge regression, centering and
// standardising columns, portfolio variance helpers, covariance shrinkage and whitening.
//
// Conventions
//  * A data matrix has one row per observation and one column per variable.
//  * Covariance and correlation matrices themselves are computed by stats_corr.hpp (covariance_matrix, correlation_matrix); the
//    functions here take such matrices as input.
//  * See linalg.hpp for the error conventions (shape errors give empty results, NaN data or numerical failure gives NaN).
#pragma once
#include "linalg_decomp.hpp"

namespace scrub::math {

// Squared Mahalanobis distance (x - mean)^T cov^-1 (x - mean) through the Cholesky factor; NaN if cov is not positive definite.
inline f64 mahalanobis_sq(Span x, Span mean, const Matrix& cov) {
  using namespace detail::la;
  const i64 n = static_cast<i64>(x.size());
  if (n < 1 || mean.size() != x.size() || !valid(cov) || cov.rows != n || cov.cols != n) return NaN;
  if (!finite(x) || !finite(mean) || !finite(cov)) return NaN;
  Matrix l;
  if (!chol_lower(cov, l)) return NaN;
  Vec y(x.size());
  for (i64 i = 0; i < n; ++i) {
    f64 s = x[static_cast<std::size_t>(i)] - mean[static_cast<std::size_t>(i)];
    for (i64 k = 0; k < i; ++k) s -= l(i, k) * y[static_cast<std::size_t>(k)];
    y[static_cast<std::size_t>(i)] = s / l(i, i);
  }
  f64 q = 0.0;
  for (f64 v : y) q += v * v;
  return q;
}
inline f64 mahalanobis(Span x, Span mean, const Matrix& cov) { return std::sqrt(mahalanobis_sq(x, mean, cov)); }

// M^T M (columns x columns)
inline Matrix gram_matrix(const Matrix& m) {
  using namespace detail::la;
  if (!valid(m) || m.empty()) return Matrix{};
  if (!finite(m)) return nanm(m.cols, m.cols);
  Matrix g(m.cols, m.cols, 0.0);
  for (i64 r = 0; r < m.rows; ++r)
    for (i64 i = 0; i < m.cols; ++i) {
      const f64 v = m(r, i);
      for (i64 j = i; j < m.cols; ++j) g(i, j) += v * m(r, j);
    }
  for (i64 i = 0; i < m.cols; ++i)
    for (i64 j = 0; j < i; ++j) g(i, j) = g(j, i);
  return g;
}
// Orthogonal projector onto the column space of a (the regression hat matrix X (X^T X)^+ X^T), m x m.
inline Matrix hat_matrix(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return Matrix{};
  if (!finite(a)) return nanm(a.rows, a.rows);
  const SvdThin d = svd_thin(a, true);
  const i64 r = rank_from(d.s, default_rcond(a) * d.s[0]);
  Matrix h(a.rows, a.rows, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < a.rows; ++j) {
      f64 s = 0.0;
      for (i64 t = 0; t < r; ++t) s += d.u(i, t) * d.u(j, t);
      h(i, j) = s;
    }
  return h;
}
// Diagonal of the hat matrix: the leverage of each observation (sums to the rank).
inline Vec leverage(const Matrix& a) {
  using namespace detail::la;
  if (!valid(a) || a.empty()) return {};
  if (!finite(a)) return nanv(static_cast<std::size_t>(a.rows));
  const SvdThin d = svd_thin(a, true);
  const i64 r = rank_from(d.s, default_rcond(a) * d.s[0]);
  Vec h(static_cast<std::size_t>(a.rows), 0.0);
  for (i64 i = 0; i < a.rows; ++i) {
    f64 s = 0.0;
    for (i64 t = 0; t < r; ++t) s += d.u(i, t) * d.u(i, t);
    h[static_cast<std::size_t>(i)] = s;
  }
  return h;
}
// Principal component analysis of the column-centred data: (scores n x k, components k x p, explained variance ratio k).
inline std::tuple<Matrix, Matrix, Vec> pca(const Matrix& data, i64 k) {
  using namespace detail::la;
  if (!valid(data) || data.rows < 2 || data.cols < 1 || k < 1 || k > std::min(data.rows, data.cols)) return {Matrix{}, Matrix{}, Vec{}};
  if (!finite(data)) return {nanm(data.rows, k), nanm(k, data.cols), nanv(static_cast<std::size_t>(k))};
  Matrix x = data;
  for (i64 j = 0; j < x.cols; ++j) {
    f64 mean = 0.0;
    for (i64 i = 0; i < x.rows; ++i) mean += x(i, j);
    mean /= static_cast<f64>(x.rows);
    for (i64 i = 0; i < x.rows; ++i) x(i, j) -= mean;
  }
  const SvdThin d = svd_thin(x, true);
  f64 total = 0.0;
  for (f64 s : d.s) total += s * s;
  Matrix comp(k, x.cols, 0.0), scores(x.rows, k, 0.0);
  Vec ratio(static_cast<std::size_t>(k), 0.0);
  for (i64 c = 0; c < k; ++c) {
    for (i64 j = 0; j < x.cols; ++j) comp(c, j) = d.v(j, c);
    ratio[static_cast<std::size_t>(c)] = total > 0.0 ? d.s[static_cast<std::size_t>(c)] * d.s[static_cast<std::size_t>(c)] / total : NaN;
  }
  for (i64 i = 0; i < x.rows; ++i)
    for (i64 c = 0; c < k; ++c) {
      f64 s = 0.0;
      for (i64 j = 0; j < x.cols; ++j) s += x(i, j) * comp(c, j);
      scores(i, c) = s;
    }
  return {scores, comp, ratio};
}
// Ridge regression coefficients argmin |A x - b|^2 + lambda |x|^2 through the SVD (no centring, no intercept).
inline Vec ridge_solve(const Matrix& a, Span b, f64 lambda) {
  using namespace detail::la;
  if (!valid(a) || a.empty() || static_cast<i64>(b.size()) != a.rows || !(lambda >= 0.0)) return {};
  if (!finite(a) || !finite(b) || !is_finite(lambda)) return nanv(static_cast<std::size_t>(a.cols));
  const SvdThin d = svd_thin(a, true);
  const f64 cut = lambda == 0.0 ? default_rcond(a) * d.s[0] : 0.0;
  Vec x(static_cast<std::size_t>(a.cols), 0.0);
  for (std::size_t j = 0; j < d.s.size(); ++j) {
    const f64 s = d.s[j];
    if (!(s > cut) || s == 0.0) continue;
    f64 ub = 0.0;
    for (i64 i = 0; i < a.rows; ++i) ub += d.u(i, static_cast<i64>(j)) * b[static_cast<std::size_t>(i)];
    const f64 coef = ub * s / (s * s + lambda);
    for (i64 i = 0; i < a.cols; ++i) x[static_cast<std::size_t>(i)] += coef * d.v(i, static_cast<i64>(j));
  }
  return x;
}
// Subtract each column's mean (NaN entries are skipped when computing the mean and stay NaN).
inline Matrix mat_center(const Matrix& m) {
  using namespace detail::la;
  if (!valid(m) || m.empty()) return Matrix{};
  Matrix r = m;
  for (i64 j = 0; j < m.cols; ++j) {
    f64 s = 0.0, n = 0.0;
    for (i64 i = 0; i < m.rows; ++i)
      if (m(i, j) == m(i, j)) s += m(i, j), n += 1.0;
    const f64 mean = n > 0.0 ? s / n : NaN;
    for (i64 i = 0; i < m.rows; ++i) r(i, j) = m(i, j) - mean;
  }
  return r;
}
// Z-score each column: (x - mean) / sd with the given ddof (1 = sample sd). Constant or too short columns give NaN.
inline Matrix mat_standardize(const Matrix& m, i64 ddof) {
  using namespace detail::la;
  if (!valid(m) || m.empty() || ddof < 0) return Matrix{};
  Matrix r = Matrix::nan_matrix(m.rows, m.cols);
  for (i64 j = 0; j < m.cols; ++j) {
    f64 s = 0.0, n = 0.0;
    for (i64 i = 0; i < m.rows; ++i)
      if (m(i, j) == m(i, j)) s += m(i, j), n += 1.0;
    if (!(n > static_cast<f64>(ddof))) continue;
    const f64 mean = s / n;
    f64 ss = 0.0;
    for (i64 i = 0; i < m.rows; ++i)
      if (m(i, j) == m(i, j)) ss += (m(i, j) - mean) * (m(i, j) - mean);
    const f64 sd = std::sqrt(ss / (n - static_cast<f64>(ddof)));
    if (!(sd > 0.0)) continue;
    for (i64 i = 0; i < m.rows; ++i) r(i, j) = (m(i, j) - mean) / sd;
  }
  return r;
}
// Portfolio variance w^T cov w
inline f64 portfolio_variance(Span w, const Matrix& cov) {
  using namespace detail::la;
  if (w.empty() || !valid(cov) || cov.rows != static_cast<i64>(w.size()) || cov.cols != cov.rows) return NaN;
  return mat_quadratic_form(w, cov);
}
// Global minimum variance weights cov^-1 1 / (1^T cov^-1 1), summing to one (shorting allowed).
inline Vec min_variance_weights(const Matrix& cov) {
  using namespace detail::la;
  if (!valid(cov) || !square(cov)) return {};
  const std::size_t n = static_cast<std::size_t>(cov.rows);
  if (!finite(cov)) return nanv(n);
  Matrix ones(cov.rows, 1, 1.0), x;
  if (!solve(cov, ones, x)) return nanv(n);
  f64 s = 0.0;
  for (f64 v : x.a) s += v;
  if (!(s != 0.0) || !is_finite(s)) return nanv(n);
  for (f64& v : x.a) v /= s;
  return x.a;
}
// Contribution of each asset to portfolio volatility: w_i (cov w)_i / sqrt(w^T cov w); the entries sum to the volatility.
inline Vec risk_contributions(Span w, const Matrix& cov) {
  using namespace detail::la;
  if (w.empty() || !valid(cov) || cov.rows != static_cast<i64>(w.size()) || cov.cols != cov.rows) return {};
  if (!finite(w) || !finite(cov)) return nanv(w.size());
  const Vec m = mat_apply_vec(cov, w);
  f64 var = 0.0;
  for (std::size_t i = 0; i < w.size(); ++i) var += w[i] * m[i];
  if (!(var > 0.0)) return nanv(w.size());
  const f64 sd = std::sqrt(var);
  Vec rc(w.size());
  for (std::size_t i = 0; i < w.size(); ++i) rc[i] = w[i] * m[i] / sd;
  return rc;
}
// Linear shrinkage towards a scaled identity: (1 - alpha) cov + alpha (trace(cov) / p) I, 0 <= alpha <= 1.
inline Matrix covariance_shrunk(const Matrix& cov, f64 alpha) {
  using namespace detail::la;
  if (!valid(cov) || !square(cov)) return Matrix{};
  if (!(alpha >= 0.0 && alpha <= 1.0) || !finite(cov)) return nanm(cov.rows, cov.cols);
  const f64 mu = mat_trace(cov) / static_cast<f64>(cov.rows);
  Matrix r = cov;
  for (f64& v : r.a) v *= 1.0 - alpha;
  for (i64 i = 0; i < r.rows; ++i) r(i, i) += alpha * mu;
  return r;
}
// Symmetric whitening matrix cov^(-1/2): W cov W = I. All-NaN unless cov is symmetric positive definite.
inline Matrix whitening_matrix(const Matrix& cov) {
  using namespace detail::la;
  if (!valid(cov) || !square(cov)) return Matrix{};
  const i64 n = cov.rows;
  if (!finite(cov) || !nearly_symmetric(cov, 1e-10)) return nanm(n, n);
  Vec w;
  Matrix v;
  if (!eigh(cov, w, &v)) return nanm(n, n);
  Matrix r(n, n, 0.0);
  for (i64 k = 0; k < n; ++k) {
    if (!(w[static_cast<std::size_t>(k)] > 0.0)) return nanm(n, n);
    const f64 s = 1.0 / std::sqrt(w[static_cast<std::size_t>(k)]);
    for (i64 i = 0; i < n; ++i) {
      const f64 vik = v(i, k) * s;
      for (i64 j = 0; j < n; ++j) r(i, j) += vik * v(j, k);
    }
  }
  return symmetrized(r);
}

}  // namespace scrub::math
