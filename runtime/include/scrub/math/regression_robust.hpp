// Robust and nonparametric regression: Theil-Sen, Siegel repeated medians, Huber / Tukey M-estimation (IRLS), quantile
// regression (exact, simplex-like edge descent), isotonic regression (pool adjacent violators), LOWESS / LOESS local
// polynomials, Nadaraya-Watson and local-linear kernel regression, kernel bandwidth rules.
//
// Conventions (namespace scrub::math::reg)
//  * x, y pairs with a non-finite value are dropped; outputs that are aligned with the input rows have NaN at the dropped
//    rows. A size mismatch returns an empty result / NaN, a numerical failure returns NaN of the natural shape.
//  * Design matrices (Huber / Tukey / quantile) follow regression.hpp: intercept = true adds a leading constant column and
//    coefficients are [intercept, b1, ..., bp].
//  * Theil-Sen and Siegel are O(n^2): inputs longer than 5000 pairs return NaN.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "regression.hpp"

namespace scrub::math::reg {

namespace detail {

inline constexpr i64 kPairLimit = 5000;
inline constexpr f64 kMadC = 0.6744897501960817;  // Phi^-1(3/4)

// median of a non-empty vector (reorders it); the mean of the two middle values for even sizes
inline f64 median_inplace(Vec& v) {
  const std::size_t n = v.size();
  auto m = v.begin() + static_cast<std::ptrdiff_t>(n / 2);
  std::nth_element(v.begin(), m, v.end());
  const f64 hi = *m;
  if (n % 2 == 1) return hi;
  const f64 lo = *std::max_element(v.begin(), m);
  return 0.5 * (lo + hi);
}

// complete (x, y) pairs and the original row of each
struct XYPairs {
  bool shape_ok = false;
  i64 total = 0;
  Vec x, y;
  std::vector<i64> idx;
};
inline XYPairs complete_pairs(Span x, Span y) {
  XYPairs p;
  if (x.size() != y.size()) return p;
  p.shape_ok = true;
  p.total = static_cast<i64>(x.size());
  for (std::size_t i = 0; i < x.size(); ++i)
    if (fin(x[i]) && fin(y[i])) {
      p.x.push_back(x[i]);
      p.y.push_back(y[i]);
      p.idx.push_back(static_cast<i64>(i));
    }
  return p;
}
inline Vec scatter_pairs(const XYPairs& p, const Vec& v) {
  Vec out(static_cast<std::size_t>(p.total), NaN);
  for (std::size_t r = 0; r < p.idx.size(); ++r) out[static_cast<std::size_t>(p.idx[r])] = v[r];
  return out;
}
inline Vec bad_rows_p(const XYPairs& p) { return p.shape_ok ? Vec(static_cast<std::size_t>(p.total), NaN) : Vec{}; }

// sum over groups of equal values of k (k - 1) (2k + 5) for k > 1 (the tie correction of the Theil-Sen interval)
inline f64 tie_term(Vec v) {
  std::sort(v.begin(), v.end());
  f64 s = 0.0;
  std::size_t i = 0;
  while (i < v.size()) {
    std::size_t j = i;
    while (j < v.size() && v[j] == v[i]) ++j;
    const f64 k = static_cast<f64>(j - i);
    if (k > 1.0) s += k * (k - 1.0) * (2.0 * k + 5.0);
    i = j;
  }
  return s;
}

// Theil-Sen pair slopes (x_i != x_j, each pair once), sorted
inline Vec sorted_pair_slopes(const Vec& x, const Vec& y) {
  Vec s;
  const std::size_t n = x.size();
  s.reserve(n * (n - 1) / 2);
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = i + 1; j < n; ++j)
      if (x[i] != x[j]) s.push_back((y[j] - y[i]) / (x[j] - x[i]));
  std::sort(s.begin(), s.end());
  return s;
}

}  // namespace detail

// ===============================================================================================================
// Theil-Sen and Siegel repeated medians
// ===============================================================================================================
// slope = median of all pair slopes; intercept = median(y - slope x) ("joint"); interval from Sen (1968) with tie correction
inline std::tuple<f64, f64, f64, f64> theil_sen(Span x, Span y, f64 confidence = 0.95) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok || !(confidence > 0.0 && confidence < 1.0)) return bad;
  const i64 n = static_cast<i64>(p.x.size());
  if (n < 2 || n > detail::kPairLimit) return bad;
  Vec slopes = detail::sorted_pair_slopes(p.x, p.y);
  if (slopes.empty()) return bad;
  const std::size_t nt = slopes.size();
  const f64 med = (nt % 2 == 1) ? slopes[nt / 2] : 0.5 * (slopes[nt / 2 - 1] + slopes[nt / 2]);
  Vec r(p.x.size());
  for (std::size_t i = 0; i < r.size(); ++i) r[i] = p.y[i] - med * p.x[i];
  const f64 inter = detail::median_inplace(r);
  const f64 z = dist::normppf(0.5 * (1.0 - confidence));
  const f64 nn = static_cast<f64>(n);
  const f64 sigsq = (nn * (nn - 1.0) * (2.0 * nn + 5.0) - detail::tie_term(p.x) - detail::tie_term(p.y)) / 18.0;
  f64 lo = NaN, hi = NaN;
  if (sigsq >= 0.0) {
    const f64 sigma = std::sqrt(sigsq), ntf = static_cast<f64>(nt);
    const i64 ru = std::min<i64>(static_cast<i64>(std::nearbyint((ntf - z * sigma) / 2.0)), static_cast<i64>(nt) - 1);
    const i64 rl = std::max<i64>(static_cast<i64>(std::nearbyint((ntf + z * sigma) / 2.0)) - 1, 0);
    lo = slopes[static_cast<std::size_t>(std::clamp<i64>(rl, 0, static_cast<i64>(nt) - 1))];
    hi = slopes[static_cast<std::size_t>(std::clamp<i64>(ru, 0, static_cast<i64>(nt) - 1))];
  }
  return {inter, med, lo, hi};
}

inline f64 theil_sen_slope(Span x, Span y) { return std::get<1>(theil_sen(x, y, 0.95)); }

// Siegel repeated medians: slope = median_j median_{i, x_i != x_j} (y_i - y_j) / (x_i - x_j); intercept = median(y - slope x)
inline std::tuple<f64, f64> siegel_repeated_medians(Span x, Span y) {
  const std::tuple<f64, f64> bad{NaN, NaN};
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return bad;
  const std::size_t n = p.x.size();
  if (n < 2 || static_cast<i64>(n) > detail::kPairLimit) return bad;
  Vec meds, tmp;
  meds.reserve(n);
  for (std::size_t j = 0; j < n; ++j) {
    tmp.clear();
    for (std::size_t i = 0; i < n; ++i)
      if (p.x[i] != p.x[j]) tmp.push_back((p.y[i] - p.y[j]) / (p.x[i] - p.x[j]));
    if (!tmp.empty()) meds.push_back(detail::median_inplace(tmp));
  }
  if (meds.empty()) return bad;
  const f64 slope = detail::median_inplace(meds);
  Vec r(n);
  for (std::size_t i = 0; i < n; ++i) r[i] = p.y[i] - slope * p.x[i];
  return {detail::median_inplace(r), slope};
}

// ===============================================================================================================
// M-estimation by iteratively reweighted least squares (Huber, Tukey bisquare), MAD scale re-estimated every pass
// ===============================================================================================================
namespace detail {

struct MFit {
  bool ok = false, shape = true;
  Vec beta, weights_rows;  // weights aligned with the input rows (NaN at dropped rows)
  f64 scale = NaN;
};

// kind 0 = Huber(c), 1 = Tukey biweight(c). Same iteration as statsmodels RLM: OLS start, scale = MAD of the residuals about 0,
// then weights from residual / scale, a WLS fit and a new scale, until the largest coefficient change is <= tol.
inline MFit m_estimate(const Matrix& x, Span y, int kind, f64 c, bool intercept, i64 max_iter, f64 tol) {
  MFit out;
  Ols f = fit_ols(x, y, intercept);
  if (f.status == 1) {
    out.shape = false;
    return out;
  }
  if (!f.ok() || !(c > 0.0) || !(tol >= 0.0) || max_iter < 1) return out;
  const i64 n = f.n;
  Vec res = f.resid, beta = f.beta, w(static_cast<std::size_t>(n), 1.0);
  auto scale_of = [&](const Vec& r) {
    Vec a(r.size());
    for (std::size_t i = 0; i < r.size(); ++i) a[i] = std::fabs(r[i]);
    return median_inplace(a) / kMadC;
  };
  f64 scale = scale_of(res);
  bool converged = false;
  for (i64 it = 0; it < max_iter; ++it) {
    if (scale == 0.0) {
      converged = true;  // perfect fit of the weighted data (statsmodels stops here as well)
      break;
    }
    for (i64 i = 0; i < n; ++i) {
      const f64 z = res[static_cast<std::size_t>(i)] / scale, az = std::fabs(z);
      if (kind == 0) {
        w[static_cast<std::size_t>(i)] = az <= c ? 1.0 : c / az;
      } else {
        const f64 u = z / c;
        w[static_cast<std::size_t>(i)] = az <= c ? (1.0 - u * u) * (1.0 - u * u) : 0.0;
      }
    }
    Vec yy(static_cast<std::size_t>(n));
    for (i64 i = 0; i < n; ++i) yy[static_cast<std::size_t>(i)] = f.y[static_cast<std::size_t>(i)];
    // WLS on the complete rows only (the design already holds the intercept column)
    Matrix xs(n, f.k - (intercept ? 1 : 0), 0.0);
    for (i64 i = 0; i < n; ++i)
      for (i64 j = 0; j < xs.cols; ++j) xs(i, j) = f.X(i, j + (intercept ? 1 : 0));
    Ols g = fit_ols(xs, Span(yy), intercept, Span(w), true);
    if (!g.ok()) return out;
    f64 dmax = 0.0;
    for (std::size_t j = 0; j < beta.size(); ++j) dmax = std::max(dmax, std::fabs(g.beta[j] - beta[j]));
    beta = g.beta;
    res = g.resid;
    scale = scale_of(res);
    if (!(dmax > tol)) {
      converged = true;
      break;
    }
  }
  if (!converged) return out;
  out.ok = true;
  out.beta = beta;
  out.scale = scale;
  out.weights_rows.assign(static_cast<std::size_t>(f.total), NaN);
  for (i64 i = 0; i < n; ++i) out.weights_rows[static_cast<std::size_t>(f.idx[static_cast<std::size_t>(i)])] = w[static_cast<std::size_t>(i)];
  return out;
}

inline int robust_kind(std::string_view k) {
  if (la::ieq(k, "huber")) return 0;
  if (la::ieq(k, "tukey") || la::ieq(k, "bisquare") || la::ieq(k, "biweight")) return 1;
  return -1;
}
inline Vec m_beta(const MFit& m, const Matrix& x, bool intercept) {
  if (m.ok) return m.beta;
  if (!m.shape) return Vec{};
  return nanv(x.cols + (intercept ? 1 : 0));
}

}  // namespace detail

// Huber M-estimator (default tuning constant 1.345 gives 95% efficiency at the normal)
inline Vec huber_regression(const Matrix& x, Span y, f64 t = 1.345, bool intercept = true, i64 max_iter = 200, f64 tol = 1e-12) {
  return detail::m_beta(detail::m_estimate(x, y, 0, t, intercept, max_iter, tol), x, intercept);
}
// Tukey bisquare M-estimator (redescending: gross outliers get weight 0; default 4.685 gives 95% efficiency)
inline Vec tukey_regression(const Matrix& x, Span y, f64 c = 4.685, bool intercept = true, i64 max_iter = 200, f64 tol = 1e-12) {
  return detail::m_beta(detail::m_estimate(x, y, 1, c, intercept, max_iter, tol), x, intercept);
}
// final IRLS weights (0..1) of the rows; kind "huber" or "tukey"
inline Vec robust_regression_weights(const Matrix& x, Span y, std::string_view kind = "huber", f64 c = 1.345, bool intercept = true) {
  const int k = detail::robust_kind(kind);
  if (k < 0) return detail::la::valid(x) && static_cast<i64>(y.size()) == x.rows ? detail::nanv(x.rows) : Vec{};
  const auto m = detail::m_estimate(x, y, k, c, intercept, 200, 1e-12);
  if (m.ok) return m.weights_rows;
  return m.shape && static_cast<i64>(y.size()) == x.rows ? detail::nanv(x.rows) : Vec{};
}
// MAD-based residual scale of the final robust fit (median |e| / 0.6745)
inline f64 robust_regression_scale(const Matrix& x, Span y, std::string_view kind = "huber", f64 c = 1.345, bool intercept = true) {
  const int k = detail::robust_kind(kind);
  if (k < 0) return NaN;
  return detail::m_estimate(x, y, k, c, intercept, 200, 1e-12).scale;
}

// ===============================================================================================================
// Quantile regression (exact solution of the linear program by descent along the edges of the vertex polytope)
// ===============================================================================================================
namespace detail {

// invert a small dense matrix in place by Gauss-Jordan with partial pivoting; false when singular
inline bool invert_small(const Matrix& a, Matrix& inv) {
  const i64 k = a.rows;
  Matrix m = a;
  inv = Matrix(k, k, 0.0);
  for (i64 i = 0; i < k; ++i) inv(i, i) = 1.0;
  for (i64 c = 0; c < k; ++c) {
    i64 piv = c;
    for (i64 r = c + 1; r < k; ++r)
      if (std::fabs(m(r, c)) > std::fabs(m(piv, c))) piv = r;
    if (!(std::fabs(m(piv, c)) > 1e-13)) return false;
    if (piv != c)
      for (i64 j = 0; j < k; ++j) {
        std::swap(m(piv, j), m(c, j));
        std::swap(inv(piv, j), inv(c, j));
      }
    const f64 d = 1.0 / m(c, c);
    for (i64 j = 0; j < k; ++j) {
      m(c, j) *= d;
      inv(c, j) *= d;
    }
    for (i64 r = 0; r < k; ++r) {
      if (r == c) continue;
      const f64 f = m(r, c);
      if (f == 0.0) continue;
      for (i64 j = 0; j < k; ++j) {
        m(r, j) -= f * m(c, j);
        inv(r, j) -= f * inv(c, j);
      }
    }
  }
  return true;
}

// minimise sum rho_tau(y - X b) with X n x k (full design); returns false when not solvable
inline bool rq_solve(const Matrix& X, Span y, f64 tau, Vec& beta_out) {
  const i64 n = X.rows, k = X.cols;
  if (n < k || k < 1) return false;
  // start: the rows with the smallest OLS residuals that are linearly independent
  std::vector<i64> order(static_cast<std::size_t>(n));
  std::iota(order.begin(), order.end(), i64{0});
  {
    const Ols ols = fit_ols(X, y, false);
    if (!ols.ok()) return false;
    Vec ar(static_cast<std::size_t>(n));
    for (i64 i = 0; i < n; ++i) ar[static_cast<std::size_t>(i)] = std::fabs(ols.resid[static_cast<std::size_t>(i)]);
    std::stable_sort(order.begin(), order.end(), [&](i64 a, i64 b) { return ar[static_cast<std::size_t>(a)] < ar[static_cast<std::size_t>(b)]; });
  }
  std::vector<Vec> q;  // orthonormal basis of the selected rows
  std::vector<i64> H;
  for (const i64 i : order) {
    Vec v(static_cast<std::size_t>(k));
    f64 n0 = 0.0;
    for (i64 j = 0; j < k; ++j) {
      v[static_cast<std::size_t>(j)] = X(i, j);
      n0 += X(i, j) * X(i, j);
    }
    for (int pass = 0; pass < 2; ++pass)
      for (const auto& b : q) {
        f64 d = 0.0;
        for (i64 j = 0; j < k; ++j) d += b[static_cast<std::size_t>(j)] * v[static_cast<std::size_t>(j)];
        for (i64 j = 0; j < k; ++j) v[static_cast<std::size_t>(j)] -= d * b[static_cast<std::size_t>(j)];
      }
    f64 n1 = 0.0;
    for (i64 j = 0; j < k; ++j) n1 += v[static_cast<std::size_t>(j)] * v[static_cast<std::size_t>(j)];
    if (n1 > 1e-20 * n0 && n1 > 0.0) {
      const f64 s = 1.0 / std::sqrt(n1);
      for (auto& e : v) e *= s;
      q.push_back(std::move(v));
      H.push_back(i);
      if (static_cast<i64>(H.size()) == k) break;
    }
  }
  if (static_cast<i64>(H.size()) < k) return false;
  f64 ymax = 0.0;
  for (const f64 v : y) ymax = std::max(ymax, std::fabs(v));
  const f64 ztol = 1e-11 * (ymax > 0.0 ? ymax : 1.0);
  Vec b(static_cast<std::size_t>(k)), r(static_cast<std::size_t>(n)), g(static_cast<std::size_t>(n));
  std::vector<char> inH(static_cast<std::size_t>(n));
  const i64 max_it = 200 + 40 * n;
  for (i64 it = 0; it < max_it; ++it) {
    Matrix B(k, k, 0.0), Binv;
    for (i64 a = 0; a < k; ++a)
      for (i64 j = 0; j < k; ++j) B(a, j) = X(H[static_cast<std::size_t>(a)], j);
    if (!invert_small(B, Binv)) return false;
    // b = Binv * y_H (the columns of Binv are the edge directions)
    for (i64 j = 0; j < k; ++j) {
      f64 s = 0.0;
      for (i64 a = 0; a < k; ++a) s += Binv(j, a) * y[static_cast<std::size_t>(H[static_cast<std::size_t>(a)])];
      b[static_cast<std::size_t>(j)] = s;
    }
    std::fill(inH.begin(), inH.end(), 0);
    for (const i64 h : H) inH[static_cast<std::size_t>(h)] = 1;
    for (i64 i = 0; i < n; ++i) {
      f64 s = y[static_cast<std::size_t>(i)];
      for (i64 j = 0; j < k; ++j) s -= X(i, j) * b[static_cast<std::size_t>(j)];
      r[static_cast<std::size_t>(i)] = (inH[static_cast<std::size_t>(i)] || std::fabs(s) <= ztol) ? 0.0 : s;
    }
    // best edge: direction d_j (column j of Binv) or its negative
    f64 best = 0.0;
    i64 bj = -1;
    int bs = 0;
    for (i64 j = 0; j < k; ++j) {
      f64 dp = 1.0 - tau, dm = tau, gsum = 1.0;
      for (i64 i = 0; i < n; ++i) {
        if (inH[static_cast<std::size_t>(i)]) continue;
        f64 gi = 0.0;
        for (i64 a = 0; a < k; ++a) gi += X(i, a) * Binv(a, j);
        const f64 ri = r[static_cast<std::size_t>(i)];
        gsum += std::fabs(gi);
        // derivative of rho(r_i - t s g_i) at t = 0+ for s = +1 (dp) and s = -1 (dm)
        auto slope = [&](f64 gg) {
          if (ri > 0.0) return -tau * gg;
          if (ri < 0.0) return (1.0 - tau) * gg;
          return gg > 0.0 ? (1.0 - tau) * gg : -tau * gg;
        };
        dp += slope(gi);
        dm += slope(-gi);
      }
      const f64 tol = -1e-10 * gsum;
      if (dp < tol && dp < best) {
        best = dp;
        bj = j;
        bs = 1;
      }
      if (dm < tol && dm < best) {
        best = dm;
        bj = j;
        bs = -1;
      }
    }
    if (bj < 0) {
      beta_out = b;
      return true;
    }
    // line search along s d_j: slope starts at `best` and grows by |s g_i| at every sign change of a residual
    std::vector<std::pair<f64, i64>> bp;
    Vec gg(static_cast<std::size_t>(n), 0.0);
    for (i64 i = 0; i < n; ++i) {
      if (inH[static_cast<std::size_t>(i)]) continue;
      f64 gi = 0.0;
      for (i64 a = 0; a < k; ++a) gi += X(i, a) * Binv(a, bj);
      gi *= bs;
      gg[static_cast<std::size_t>(i)] = gi;
      const f64 ri = r[static_cast<std::size_t>(i)];
      if (ri != 0.0 && ri * gi > 0.0 && std::fabs(gi) > 1e-14) bp.emplace_back(ri / gi, i);
    }
    std::sort(bp.begin(), bp.end());
    f64 slope = best;
    i64 enter = -1;
    for (const auto& e : bp) {
      slope += std::fabs(gg[static_cast<std::size_t>(e.second)]);
      if (slope >= -1e-12 * (1.0 + std::fabs(best))) {
        enter = e.second;
        break;
      }
    }
    if (enter < 0) return false;
    H[static_cast<std::size_t>(bj)] = enter;
  }
  return false;
}

inline Vec rq_beta(const Matrix& x, Span y, f64 tau, bool intercept) {
  if (!la::valid(x) || x.rows < 1 || x.cols < 1 || static_cast<i64>(y.size()) != x.rows) return Vec{};
  const i64 p = x.cols, k = p + (intercept ? 1 : 0);
  if (!(tau > 0.0 && tau < 1.0)) return nanv(k);
  std::vector<i64> rows;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = fin(y[static_cast<std::size_t>(i)]);
    for (i64 j = 0; j < p && ok; ++j) ok = fin(x(i, j));
    if (ok) rows.push_back(i);
  }
  const i64 n = static_cast<i64>(rows.size());
  if (n < k) return nanv(k);
  Matrix X(n, k, 1.0);
  Vec yy(static_cast<std::size_t>(n));
  for (i64 r = 0; r < n; ++r) {
    const i64 i = rows[static_cast<std::size_t>(r)];
    yy[static_cast<std::size_t>(r)] = y[static_cast<std::size_t>(i)];
    for (i64 j = 0; j < p; ++j) X(r, j + (intercept ? 1 : 0)) = x(i, j);
  }
  Vec beta;
  if (!rq_solve(X, Span(yy), tau, beta)) return nanv(k);
  return beta;
}

}  // namespace detail

// minimises sum tau (e)+ + (1 - tau) (e)- exactly; a vertex solution when the minimiser is not unique
inline Vec quantile_regression(const Matrix& x, Span y, f64 tau = 0.5, bool intercept = true) { return detail::rq_beta(x, y, tau, intercept); }
inline Vec lad_regression(const Matrix& x, Span y, bool intercept = true) { return detail::rq_beta(x, y, 0.5, intercept); }
// coefficients for several quantile levels: one column per tau
inline Matrix quantile_regression_path(const Matrix& x, Span y, Span taus, bool intercept = true) {
  const i64 k = x.cols + (intercept ? 1 : 0), m = static_cast<i64>(taus.size());
  if (!detail::la::valid(x) || x.rows < 1 || x.cols < 1 || static_cast<i64>(y.size()) != x.rows || m < 1) return Matrix{};
  Matrix out(k, m, NaN);
  for (i64 c = 0; c < m; ++c) {
    const Vec b = detail::rq_beta(x, y, taus[static_cast<std::size_t>(c)], intercept);
    for (i64 j = 0; j < k && j < static_cast<i64>(b.size()); ++j) out(j, c) = b[static_cast<std::size_t>(j)];
  }
  return out;
}

// ===============================================================================================================
// Isotonic regression (pool adjacent violators)
// ===============================================================================================================
namespace detail {

// weighted PAV on non-decreasing fit; w must be positive
inline Vec pav_increasing(const Vec& y, const Vec& w) {
  struct Block {
    f64 swy, sw;
    i64 n;
  };
  std::vector<Block> st;
  st.reserve(y.size());
  for (std::size_t i = 0; i < y.size(); ++i) {
    st.push_back({w[i] * y[i], w[i], 1});
    while (st.size() >= 2) {
      const Block& a = st[st.size() - 2];
      const Block& b = st[st.size() - 1];
      if (a.swy / a.sw >= b.swy / b.sw) {
        Block m{a.swy + b.swy, a.sw + b.sw, a.n + b.n};
        st.pop_back();
        st.back() = m;
      } else {
        break;
      }
    }
  }
  Vec out;
  out.reserve(y.size());
  for (const auto& b : st) out.insert(out.end(), static_cast<std::size_t>(b.n), b.swy / b.sw);
  return out;
}
inline Vec pav(const Vec& y, const Vec& w, bool increasing) {
  if (increasing) return pav_increasing(y, w);
  Vec ny(y.size());
  for (std::size_t i = 0; i < y.size(); ++i) ny[i] = -y[i];
  Vec f = pav_increasing(ny, w);
  for (auto& v : f) v = -v;
  return f;
}

struct IsoFit {
  Vec ux, fit;  // unique sorted x and the fitted value at each
};
// ties in x are pooled to their (weighted) mean first, like scikit-learn
inline IsoFit iso_fit_xy(const Vec& x, const Vec& y, bool increasing) {
  std::vector<std::size_t> o(x.size());
  std::iota(o.begin(), o.end(), std::size_t{0});
  std::stable_sort(o.begin(), o.end(), [&](std::size_t a, std::size_t b) { return x[a] < x[b]; });
  IsoFit r;
  Vec uy, uw;
  for (std::size_t i = 0; i < o.size();) {
    std::size_t j = i;
    f64 s = 0.0;
    while (j < o.size() && x[o[j]] == x[o[i]]) s += y[o[j++]];
    r.ux.push_back(x[o[i]]);
    uy.push_back(s / static_cast<f64>(j - i));
    uw.push_back(static_cast<f64>(j - i));
    i = j;
  }
  r.fit = pav(uy, uw, increasing);
  return r;
}

}  // namespace detail

// fit to y in the given order (a monotone step sequence); NaN entries are skipped and stay NaN
inline Vec isotonic_regression(Span y, bool increasing = true) {
  Vec yy, ww;
  std::vector<std::size_t> id;
  for (std::size_t i = 0; i < y.size(); ++i)
    if (detail::fin(y[i])) {
      yy.push_back(y[i]);
      ww.push_back(1.0);
      id.push_back(i);
    }
  Vec out(y.size(), NaN);
  if (yy.empty()) return out;
  const Vec f = detail::pav(yy, ww, increasing);
  for (std::size_t r = 0; r < id.size(); ++r) out[id[r]] = f[r];
  return out;
}
inline Vec isotonic_regression_weighted(Span y, Span w, bool increasing = true) {
  if (y.size() != w.size()) return Vec{};
  Vec yy, ww;
  std::vector<std::size_t> id;
  for (std::size_t i = 0; i < y.size(); ++i) {
    if (detail::fin(y[i]) && detail::fin(w[i])) {
      if (!(w[i] > 0.0)) return Vec(y.size(), NaN);
      yy.push_back(y[i]);
      ww.push_back(w[i]);
      id.push_back(i);
    }
  }
  Vec out(y.size(), NaN);
  if (yy.empty()) return out;
  const Vec f = detail::pav(yy, ww, increasing);
  for (std::size_t r = 0; r < id.size(); ++r) out[id[r]] = f[r];
  return out;
}
// fitted value at every (x, y) row of the monotone regression of y on x (rows may be in any order; tied x are pooled)
inline Vec isotonic_fit(Span x, Span y, bool increasing = true) {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  if (p.x.empty()) return detail::bad_rows_p(p);
  const auto fit = detail::iso_fit_xy(p.x, p.y, increasing);
  Vec v(p.x.size());
  for (std::size_t i = 0; i < v.size(); ++i) {
    const auto it = std::lower_bound(fit.ux.begin(), fit.ux.end(), p.x[i]);
    v[i] = fit.fit[static_cast<std::size_t>(it - fit.ux.begin())];
  }
  return detail::scatter_pairs(p, v);
}
// predictions at new x by linear interpolation of the fit between the training x; clipped to the fitted range outside it
inline Vec isotonic_predict(Span x, Span y, Span x_new, bool increasing = true) {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  Vec out(x_new.size(), NaN);
  if (p.x.empty()) return out;
  const auto fit = detail::iso_fit_xy(p.x, p.y, increasing);
  for (std::size_t i = 0; i < x_new.size(); ++i) {
    const f64 v = x_new[i];
    if (!detail::fin(v)) continue;
    if (v <= fit.ux.front()) {
      out[i] = fit.fit.front();
    } else if (v >= fit.ux.back()) {
      out[i] = fit.fit.back();
    } else {
      const std::size_t hi = static_cast<std::size_t>(std::lower_bound(fit.ux.begin(), fit.ux.end(), v) - fit.ux.begin());
      const std::size_t lo = hi - 1;
      if (fit.ux[hi] == v) {
        out[i] = fit.fit[hi];
      } else {
        const f64 a = (v - fit.ux[lo]) / (fit.ux[hi] - fit.ux[lo]);
        out[i] = fit.fit[lo] + a * (fit.fit[hi] - fit.fit[lo]);
      }
    }
  }
  return out;
}

// ===============================================================================================================
// LOWESS (Cleveland 1979, the statsmodels algorithm with delta = 0) and local polynomial regression (LOESS)
// ===============================================================================================================
// robust locally weighted linear regression evaluated at every x: the nearest int(frac n) neighbours with tricube weights,
// `iterations` bisquare reweighting passes on the residuals. Returns the fit in the input row order (NaN at dropped rows).
inline Vec lowess(Span x, Span y, f64 frac = 2.0 / 3.0, i64 iterations = 3) {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  const i64 n = static_cast<i64>(p.x.size());
  if (!(frac >= 0.0 && frac <= 1.0) || iterations < 0 || n < 2) return detail::bad_rows_p(p);
  std::vector<std::size_t> o(static_cast<std::size_t>(n));
  std::iota(o.begin(), o.end(), std::size_t{0});
  std::stable_sort(o.begin(), o.end(), [&](std::size_t a, std::size_t b) { return p.x[a] < p.x[b]; });
  Vec xs(static_cast<std::size_t>(n)), ys(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) {
    xs[static_cast<std::size_t>(i)] = p.x[o[static_cast<std::size_t>(i)]];
    ys[static_cast<std::size_t>(i)] = p.y[o[static_cast<std::size_t>(i)]];
  }
  i64 k = static_cast<i64>(frac * static_cast<f64>(n) + 1e-10);
  k = std::clamp<i64>(k, 2, n);
  Vec rw(static_cast<std::size_t>(n), 1.0), fit(static_cast<std::size_t>(n)), wt(static_cast<std::size_t>(n));
  for (i64 pass = 0; pass <= iterations; ++pass) {
    std::fill(fit.begin(), fit.end(), 0.0);
    i64 i = 0, last = -1, left = 0, right = k;
    while (true) {
      const f64 xv = xs[static_cast<std::size_t>(i)];
      std::fill(wt.begin(), wt.end(), 0.0);
      while (right < n && xv > 0.5 * (xs[static_cast<std::size_t>(left)] + xs[static_cast<std::size_t>(right)])) {
        ++left;
        ++right;
      }
      const f64 radius = std::max(xv - xs[static_cast<std::size_t>(left)], xs[static_cast<std::size_t>(right - 1)] - xv);
      bool ok = radius > 0.0;
      f64 sw = 0.0;
      if (ok) {
        i64 nz = 0;
        for (i64 j = left; j < right; ++j) {
          f64 d = std::fabs(xs[static_cast<std::size_t>(j)] - xv) / radius;
          d = d * d * d;
          d = 1.0 - d;
          d = d * d * d;
          const f64 w = d * rw[static_cast<std::size_t>(j)];
          wt[static_cast<std::size_t>(j)] = w;
          sw += w;
          if (w > 1e-12) ++nz;
        }
        ok = nz >= 2;
      }
      if (!ok) {
        fit[static_cast<std::size_t>(i)] = ys[static_cast<std::size_t>(i)];
      } else {
        f64 mx = 0.0, sq = 0.0, acc = 0.0;
        for (i64 j = left; j < right; ++j) {
          wt[static_cast<std::size_t>(j)] /= sw;
          mx += wt[static_cast<std::size_t>(j)] * xs[static_cast<std::size_t>(j)];
        }
        for (i64 j = left; j < right; ++j) sq += wt[static_cast<std::size_t>(j)] * (xs[static_cast<std::size_t>(j)] - mx) * (xs[static_cast<std::size_t>(j)] - mx);
        sq = std::max(sq, 1e-12);
        for (i64 j = left; j < right; ++j)
          acc += wt[static_cast<std::size_t>(j)] * (1.0 + (xv - mx) * (xs[static_cast<std::size_t>(j)] - mx) / sq) * ys[static_cast<std::size_t>(j)];
        fit[static_cast<std::size_t>(i)] = acc;
      }
      // a point tied in x with the one just fitted reuses its fit; then step to the next distinct x
      last = i;
      i64 kk = last + 1;
      for (; kk < n; ++kk) {
        if (xs[static_cast<std::size_t>(kk)] > xv) break;
        fit[static_cast<std::size_t>(kk)] = fit[static_cast<std::size_t>(last)];
        last = kk;
      }
      i = std::max(kk - 1, last + 1);
      if (last >= n - 1) break;
    }
    // residual weights: bisquare of |e| / (6 median |e|), trimmed at 1
    Vec ar(static_cast<std::size_t>(n));
    for (i64 j = 0; j < n; ++j) ar[static_cast<std::size_t>(j)] = std::fabs(ys[static_cast<std::size_t>(j)] - fit[static_cast<std::size_t>(j)]);
    Vec tmp = ar;
    const f64 med = detail::median_inplace(tmp);
    for (i64 j = 0; j < n; ++j) {
      f64 s = med == 0.0 ? (ar[static_cast<std::size_t>(j)] > 0.0 ? 1.0 : 0.0) : ar[static_cast<std::size_t>(j)] / (6.0 * med);
      if (s > 1.0) s = 1.0;
      const f64 t = 1.0 - s * s;
      rw[static_cast<std::size_t>(j)] = t * t;
    }
  }
  Vec back(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) back[o[static_cast<std::size_t>(i)]] = fit[static_cast<std::size_t>(i)];
  return detail::scatter_pairs(p, back);
}

// local polynomial fit at each new x using the ceil(frac n) nearest neighbours (tricube weights on the distance to the
// farthest of them; that farthest point gets weight 0). degree 0..4.
inline Vec loess_predict(Span x, Span y, Span x_new, f64 frac = 0.75, i64 degree = 1) {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  Vec out(x_new.size(), NaN);
  const i64 n = static_cast<i64>(p.x.size());
  if (!(frac > 0.0 && frac <= 1.0) || degree < 0 || degree > 4 || n < degree + 1) return out;
  const i64 q = std::clamp<i64>(static_cast<i64>(std::ceil(frac * static_cast<f64>(n) - 1e-9)), degree + 1, n);
  Vec dist(static_cast<std::size_t>(n)), tmp;
  for (std::size_t m = 0; m < x_new.size(); ++m) {
    const f64 x0 = x_new[m];
    if (!detail::fin(x0)) continue;
    for (i64 i = 0; i < n; ++i) dist[static_cast<std::size_t>(i)] = std::fabs(p.x[static_cast<std::size_t>(i)] - x0);
    tmp = dist;
    std::nth_element(tmp.begin(), tmp.begin() + (q - 1), tmp.end());
    const f64 h = tmp[static_cast<std::size_t>(q - 1)];
    if (!(h > 0.0)) continue;
    std::vector<i64> rows;
    Vec ws;
    for (i64 i = 0; i < n; ++i) {
      const f64 u = dist[static_cast<std::size_t>(i)] / h;
      if (u < 1.0) {
        const f64 t = 1.0 - u * u * u;
        rows.push_back(i);
        ws.push_back(t * t * t);
      }
    }
    const i64 r = static_cast<i64>(rows.size());
    if (r < degree + 1) continue;
    Matrix xs(r, degree, 0.0);
    Vec ys(static_cast<std::size_t>(r));
    for (i64 a = 0; a < r; ++a) {
      const i64 i = rows[static_cast<std::size_t>(a)];
      const f64 t = (p.x[static_cast<std::size_t>(i)] - x0) / h;
      f64 pw = 1.0;
      for (i64 d = 0; d < degree; ++d) {
        pw *= t;
        xs(a, d) = pw;
      }
      ys[static_cast<std::size_t>(a)] = p.y[static_cast<std::size_t>(i)];
    }
    if (degree == 0) {
      f64 sw = 0.0, swy = 0.0;
      for (i64 a = 0; a < r; ++a) {
        sw += ws[static_cast<std::size_t>(a)];
        swy += ws[static_cast<std::size_t>(a)] * ys[static_cast<std::size_t>(a)];
      }
      if (sw > 0.0) out[m] = swy / sw;
      continue;
    }
    const auto f = detail::fit_ols(xs, Span(ys), true, Span(ws), true);
    if (f.ok()) out[m] = f.beta[0];
  }
  return out;
}

// ===============================================================================================================
// Kernel regression
// ===============================================================================================================
namespace detail {

inline int kernel_id(std::string_view k) {
  if (la::ieq(k, "gaussian") || la::ieq(k, "normal")) return 0;
  if (la::ieq(k, "epanechnikov")) return 1;
  if (la::ieq(k, "uniform") || la::ieq(k, "box")) return 2;
  if (la::ieq(k, "triangular")) return 3;
  if (la::ieq(k, "biweight") || la::ieq(k, "quartic")) return 4;
  return -1;
}
// kernel weight of u = (x - x0) / h (not normalised: only ratios matter)
inline f64 kernel_w(int id, f64 u) {
  const f64 a = std::fabs(u);
  switch (id) {
    case 0: return std::exp(-0.5 * u * u);
    case 1: return a <= 1.0 ? 1.0 - u * u : 0.0;
    case 2: return a <= 1.0 ? 1.0 : 0.0;
    case 3: return a <= 1.0 ? 1.0 - a : 0.0;
    default: return a <= 1.0 ? (1.0 - u * u) * (1.0 - u * u) : 0.0;
  }
}
// weights of all pairs at x0; the Gaussian kernel is shifted by its smallest |u| so that tiny bandwidths do not underflow
inline void kernel_weights(const XYPairs& p, f64 x0, f64 h, int id, Vec& w) {
  const std::size_t n = p.x.size();
  w.resize(n);
  f64 umin2 = 0.0;
  if (id == 0) {
    umin2 = Inf;
    for (std::size_t i = 0; i < n; ++i) {
      const f64 u = (p.x[i] - x0) / h;
      umin2 = std::min(umin2, u * u);
    }
  }
  for (std::size_t i = 0; i < n; ++i) {
    const f64 u = (p.x[i] - x0) / h;
    w[i] = id == 0 ? std::exp(-0.5 * (u * u - umin2)) : kernel_w(id, u);
  }
}

}  // namespace detail

// kernel-weighted local mean; NaN where no training point has positive weight
inline Vec nadaraya_watson(Span x, Span y, Span x_new, f64 bandwidth, std::string_view kernel = "gaussian") {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  Vec out(x_new.size(), NaN);
  const int id = detail::kernel_id(kernel);
  if (id < 0 || !(bandwidth > 0.0) || !detail::fin(bandwidth) || p.x.empty()) return out;
  Vec w;
  for (std::size_t m = 0; m < x_new.size(); ++m) {
    if (!detail::fin(x_new[m])) continue;
    detail::kernel_weights(p, x_new[m], bandwidth, id, w);
    f64 sw = 0.0, swy = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i) {
      sw += w[i];
      swy += w[i] * p.y[i];
    }
    if (sw > 0.0) out[m] = swy / sw;
  }
  return out;
}

// kernel-weighted local linear fit (removes the boundary bias of the local mean); NaN when fewer than two points carry weight
inline Vec local_linear_regression(Span x, Span y, Span x_new, f64 bandwidth, std::string_view kernel = "gaussian") {
  const auto p = detail::complete_pairs(x, y);
  if (!p.shape_ok) return Vec{};
  Vec out(x_new.size(), NaN);
  const int id = detail::kernel_id(kernel);
  if (id < 0 || !(bandwidth > 0.0) || !detail::fin(bandwidth) || p.x.empty()) return out;
  Vec w;
  for (std::size_t m = 0; m < x_new.size(); ++m) {
    const f64 x0 = x_new[m];
    if (!detail::fin(x0)) continue;
    detail::kernel_weights(p, x0, bandwidth, id, w);
    f64 s0 = 0.0, s1 = 0.0, s2 = 0.0, t0 = 0.0, t1 = 0.0;
    for (std::size_t i = 0; i < w.size(); ++i) {
      const f64 d = p.x[i] - x0;
      s0 += w[i];
      s1 += w[i] * d;
      s2 += w[i] * d * d;
      t0 += w[i] * p.y[i];
      t1 += w[i] * d * p.y[i];
    }
    const f64 den = s0 * s2 - s1 * s1;
    if (s0 > 0.0 && den > 1e-12 * s0 * s2) out[m] = (s2 * t0 - s1 * t1) / den;
  }
  return out;
}

namespace detail {
inline f64 bw_sigma(Span x) {
  Vec v;
  for (const f64 e : x)
    if (fin(e)) v.push_back(e);
  if (v.size() < 2) return NaN;
  std::sort(v.begin(), v.end());
  const f64 n = static_cast<f64>(v.size());
  f64 m = 0.0;
  for (const f64 e : v) m += e;
  m /= n;
  f64 ss = 0.0;
  for (const f64 e : v) ss += (e - m) * (e - m);
  const f64 sd = std::sqrt(ss / (n - 1.0));
  auto pct = [&](f64 q) {  // linear interpolation, numpy default
    const f64 pos = q * (n - 1.0);
    const std::size_t lo = static_cast<std::size_t>(std::floor(pos));
    const std::size_t hi = std::min(lo + 1, v.size() - 1);
    return v[lo] + (pos - static_cast<f64>(lo)) * (v[hi] - v[lo]);
  };
  const f64 iqr = (pct(0.75) - pct(0.25)) / 1.349;  // Silverman's rounded normalising constant (as statsmodels)
  return iqr > 0.0 ? std::min(sd, iqr) : sd;
}
inline f64 bw_count(Span x) {
  f64 c = 0.0;
  for (const f64 e : x)
    if (fin(e)) c += 1.0;
  return c;
}
}  // namespace detail

// Silverman's rule of thumb 0.9 min(sd, IQR / 1.349) n^(-1/5)
inline f64 bandwidth_silverman(Span x) { return 0.9 * detail::bw_sigma(x) * std::pow(detail::bw_count(x), -0.2); }
// Scott's rule 1.059 min(sd, IQR / 1.349) n^(-1/5)
inline f64 bandwidth_scott(Span x) { return 1.059 * detail::bw_sigma(x) * std::pow(detail::bw_count(x), -0.2); }

}  // namespace scrub::math::reg
