// Regression: ordinary / weighted / penalised least squares with full inference, influence diagnostics, total least
// squares and Deming, curve fits, benchmark (CAPM) helpers, logistic and Poisson regression (IRLS), and rolling /
// expanding one-regressor OLS streams.
//
// Conventions (all functions in namespace scrub::math::reg unless they are stream classes)
//  * The design matrix `x` has one row per observation and one column per regressor. With intercept = true a constant column is
//    added in front, so coefficient vectors are [intercept, b1, ..., bp]; with intercept = false they are [b1, ..., bp].
//  * Rows with a non-finite value (NaN or +-Inf) in y, in any x column or in a weight are dropped (listwise deletion). Series
//    results that are aligned with the rows (fitted values, residuals, hat values, ...) have NaN at the dropped rows. Scalar
//    statistics use the complete rows only.
//  * A shape error (rows of x != length of y, empty design, wrong weight length, bad argument) returns an empty series / NaN.
//    A numerical failure (fewer complete rows than coefficients, exactly or numerically collinear columns, non-convergence)
//    returns NaN of the natural shape. Inference that needs residual degrees of freedom (n > k) is NaN when n == k.
//  * Least squares is solved by Householder QR (linalg_decomp.hpp); (X'X)^-1 = R^-1 R^-T. A column is declared collinear when
//    |R_jj| <= 1e-12 * ||x_j|| (the pivot of the QR factorisation, no column pivoting).
//  * R^2 is centred when an intercept is present and uncentred (1 - RSS / sum y^2) when it is not, like statsmodels.
//  * p-values are two-sided Student t / F tail probabilities from dist_continuous.hpp.
#pragma once
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "dist_continuous.hpp"
#include "linalg_decomp.hpp"
#include "streams.hpp"

namespace scrub::math::reg {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;

namespace detail {
namespace la = ::scrub::math::detail::la;

inline bool fin(f64 v) { return v - v == 0.0; }
inline constexpr f64 kRankTol = 1e-12;
inline Vec nanv(i64 k) { return Vec(static_cast<std::size_t>(k < 0 ? 0 : k), NaN); }

// Thin QR least squares of A (n x k, n >= k) against b: coefficients, R^-1 and the diagonal of the hat matrix.
struct Qr {
  bool ok = false;
  Vec beta, hat;
  Matrix rinv;
};
inline Qr qr_solve(const Matrix& a_in, Span b) {
  Qr r;
  const i64 n = a_in.rows, k = a_in.cols;
  if (k < 1 || n < k || static_cast<i64>(b.size()) != n) return r;
  Vec cn(static_cast<std::size_t>(k), 0.0);
  for (i64 j = 0; j < k; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < n; ++i) s += a_in(i, j) * a_in(i, j);
    cn[static_cast<std::size_t>(j)] = std::sqrt(s);
  }
  Matrix a = a_in;
  Vec tau;
  la::qr_factor(a, tau);
  for (i64 j = 0; j < k; ++j)
    if (!(std::fabs(a(j, j)) > kRankTol * cn[static_cast<std::size_t>(j)])) return r;
  const Matrix q = la::qr_form_q(a, tau, k);
  Vec qty(static_cast<std::size_t>(k), 0.0);
  for (i64 j = 0; j < k; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < n; ++i) s += q(i, j) * b[static_cast<std::size_t>(i)];
    qty[static_cast<std::size_t>(j)] = s;
  }
  r.beta.assign(static_cast<std::size_t>(k), 0.0);
  for (i64 i = k - 1; i >= 0; --i) {
    f64 s = qty[static_cast<std::size_t>(i)];
    for (i64 c = i + 1; c < k; ++c) s -= a(i, c) * r.beta[static_cast<std::size_t>(c)];
    r.beta[static_cast<std::size_t>(i)] = s / a(i, i);
  }
  r.rinv = Matrix(k, k, 0.0);
  for (i64 c = 0; c < k; ++c) {
    for (i64 i = c; i >= 0; --i) {
      f64 s = (i == c) ? 1.0 : 0.0;
      for (i64 m = i + 1; m <= c; ++m) s -= a(i, m) * r.rinv(m, c);
      r.rinv(i, c) = s / a(i, i);
    }
  }
  r.hat.assign(static_cast<std::size_t>(n), 0.0);
  for (i64 i = 0; i < n; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < k; ++j) s += q(i, j) * q(i, j);
    r.hat[static_cast<std::size_t>(i)] = s;
  }
  r.ok = true;
  return r;
}

// Fitted (weighted) least squares model on the complete rows.
struct Ols {
  int status = 0;  // 0 ok, 1 shape error, 2 numerical failure (too few rows, collinear, bad weights)
  bool intercept = true, weighted = false;
  i64 total = 0, n = 0, k = 0, df = 0;
  std::vector<i64> idx;  // original row of every used row
  Matrix X;              // n x k design (with the intercept column)
  Vec y, w, beta, resid, fitted, hat;
  Matrix xtxi;  // (X'WX)^-1
  f64 rss = NaN, tss = NaN, s2 = NaN;
  bool ok() const { return status == 0; }
};

inline Ols fit_ols(const Matrix& x, Span y, bool intercept, Span w = Span{}, bool weighted = false) {
  Ols f;
  f.intercept = intercept;
  f.weighted = weighted;
  if (!la::valid(x) || x.rows < 1 || x.cols < 1 || static_cast<i64>(y.size()) != x.rows ||
      (weighted && w.size() != y.size())) {
    f.status = 1;
    return f;
  }
  f.total = x.rows;
  f.k = x.cols + (intercept ? 1 : 0);
  const i64 p = x.cols;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = fin(y[static_cast<std::size_t>(i)]);
    if (weighted) ok = ok && fin(w[static_cast<std::size_t>(i)]);
    for (i64 j = 0; j < p && ok; ++j) ok = fin(x(i, j));
    if (ok) f.idx.push_back(i);
  }
  f.n = static_cast<i64>(f.idx.size());
  if (f.n < f.k) {
    f.status = 2;
    return f;
  }
  f.X = Matrix(f.n, f.k, 1.0);
  f.y.resize(static_cast<std::size_t>(f.n));
  if (weighted) f.w.resize(static_cast<std::size_t>(f.n));
  for (i64 r = 0; r < f.n; ++r) {
    const i64 i = f.idx[static_cast<std::size_t>(r)];
    f.y[static_cast<std::size_t>(r)] = y[static_cast<std::size_t>(i)];
    if (weighted) {
      f.w[static_cast<std::size_t>(r)] = w[static_cast<std::size_t>(i)];
      if (f.w[static_cast<std::size_t>(r)] < 0.0) {
        f.status = 2;
        return f;
      }
    }
    for (i64 j = 0; j < p; ++j) f.X(r, j + (intercept ? 1 : 0)) = x(i, j);
  }
  Matrix a = f.X;
  Vec b = f.y;
  if (weighted) {
    for (i64 r = 0; r < f.n; ++r) {
      const f64 s = std::sqrt(f.w[static_cast<std::size_t>(r)]);
      for (i64 j = 0; j < f.k; ++j) a(r, j) *= s;
      b[static_cast<std::size_t>(r)] *= s;
    }
  }
  Qr q = qr_solve(a, b);
  if (!q.ok) {
    f.status = 2;
    return f;
  }
  f.beta = q.beta;
  f.hat = q.hat;
  f.xtxi = Matrix(f.k, f.k, 0.0);
  for (i64 i = 0; i < f.k; ++i)
    for (i64 j = 0; j < f.k; ++j) {
      f64 s = 0.0;
      for (i64 m = 0; m < f.k; ++m) s += q.rinv(i, m) * q.rinv(j, m);
      f.xtxi(i, j) = s;
    }
  f.fitted.assign(static_cast<std::size_t>(f.n), 0.0);
  f.resid.assign(static_cast<std::size_t>(f.n), 0.0);
  f64 rss = 0.0, sw = 0.0, swy = 0.0, swyy = 0.0;
  for (i64 r = 0; r < f.n; ++r) {
    f64 s = 0.0;
    for (i64 j = 0; j < f.k; ++j) s += f.X(r, j) * f.beta[static_cast<std::size_t>(j)];
    const f64 e = f.y[static_cast<std::size_t>(r)] - s;
    const f64 wt = weighted ? f.w[static_cast<std::size_t>(r)] : 1.0;
    f.fitted[static_cast<std::size_t>(r)] = s;
    f.resid[static_cast<std::size_t>(r)] = e;
    rss += wt * e * e;
    sw += wt;
    swy += wt * f.y[static_cast<std::size_t>(r)];
    swyy += wt * f.y[static_cast<std::size_t>(r)] * f.y[static_cast<std::size_t>(r)];
  }
  f.rss = rss;
  if (intercept) {
    const f64 m = swy / sw;
    f64 t = 0.0;
    for (i64 r = 0; r < f.n; ++r) {
      const f64 d = f.y[static_cast<std::size_t>(r)] - m;
      t += (weighted ? f.w[static_cast<std::size_t>(r)] : 1.0) * d * d;
    }
    f.tss = t;
  } else {
    f.tss = swyy;
  }
  f.df = f.n - f.k;
  f.s2 = f.df > 0 ? rss / static_cast<f64>(f.df) : NaN;
  return f;
}

// scatter values for the used rows back onto the original rows (NaN elsewhere)
inline Vec scatter(const Ols& f, const Vec& v) {
  Vec out(static_cast<std::size_t>(f.total), NaN);
  for (std::size_t r = 0; r < f.idx.size(); ++r) out[static_cast<std::size_t>(f.idx[r])] = v[r];
  return out;
}
inline Vec bad_vec(const Ols& f) { return f.status == 1 ? Vec{} : nanv(f.k); }
inline Vec bad_rows(const Ols& f) { return f.status == 1 ? Vec{} : nanv(f.total); }
inline f64 r2_of(const Ols& f) { return (f.ok() && f.tss > 0.0) ? 1.0 - f.rss / f.tss : NaN; }
inline f64 adj_r2_of(const Ols& f) {
  const f64 r2 = r2_of(f);
  if (!(f.df > 0)) return NaN;
  return 1.0 - (static_cast<f64>(f.n) - (f.intercept ? 1.0 : 0.0)) / static_cast<f64>(f.df) * (1.0 - r2);
}
inline Vec se_of(const Ols& f) {
  Vec out(static_cast<std::size_t>(f.k), NaN);
  if (!(f.df > 0)) return out;
  for (i64 j = 0; j < f.k; ++j) out[static_cast<std::size_t>(j)] = std::sqrt(f.s2 * f.xtxi(j, j));
  return out;
}
inline f64 df_model(const Ols& f) { return static_cast<f64>(f.k - (f.intercept ? 1 : 0)); }
// F statistic of the regression and its p value
inline std::tuple<f64, f64, f64, f64> f_of(const Ols& f) {
  const f64 dfm = df_model(f), dfr = static_cast<f64>(f.df);
  if (!f.ok() || !(f.df > 0) || !(dfm > 0.0) || !(f.tss > 0.0)) return {NaN, NaN, dfm, dfr};
  const f64 ess = f.tss - f.rss;
  const f64 fs = (ess / dfm) / (f.rss / dfr);
  return {fs, dist::fsf(fs, dfm, dfr), dfm, dfr};
}
inline f64 loglik_of(const Ols& f) {
  if (!f.ok() || f.weighted || !(f.rss > 0.0)) return NaN;
  const f64 n = static_cast<f64>(f.n);
  return -0.5 * n * (std::log(2.0 * 3.14159265358979323846) + std::log(f.rss / n) + 1.0);
}
inline f64 dw_of(Span e) {
  f64 num = 0.0, den = 0.0, prev = NaN;
  bool have = false;
  for (f64 v : e) {
    if (!fin(v)) continue;
    den += v * v;
    if (have) num += (v - prev) * (v - prev);
    prev = v;
    have = true;
  }
  return den > 0.0 ? num / den : NaN;
}
}  // namespace detail

// ===============================================================================================================
// Ordinary least squares
// ===============================================================================================================

inline Vec ols_coefficients(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? f.beta : detail::bad_vec(f);
}
inline Vec ols_std_errors(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? detail::se_of(f) : detail::bad_vec(f);
}
inline Vec ols_t_stats(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_vec(f);
  Vec se = detail::se_of(f);
  for (std::size_t j = 0; j < se.size(); ++j) se[j] = f.beta[j] / se[j];
  return se;
}
inline Vec ols_p_values(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_vec(f);
  Vec t = detail::se_of(f);
  for (std::size_t j = 0; j < t.size(); ++j)
    t[j] = f.df > 0 ? dist::t_pvalue(f.beta[j] / t[j], static_cast<f64>(f.df)) : NaN;
  return t;
}
// k x 2 matrix: [lower, upper] per coefficient
inline Matrix ols_conf_int(const Matrix& x, Span y, f64 level = 0.95, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (f.status == 1 || !(level > 0.0 && level < 1.0)) return Matrix{};
  Matrix m = Matrix::nan_matrix(f.k, 2);
  if (!f.ok() || !(f.df > 0)) return m;
  const Vec se = detail::se_of(f);
  const f64 tc = dist::t_critical(static_cast<f64>(f.df), level);
  for (i64 j = 0; j < f.k; ++j) {
    m(j, 0) = f.beta[static_cast<std::size_t>(j)] - tc * se[static_cast<std::size_t>(j)];
    m(j, 1) = f.beta[static_cast<std::size_t>(j)] + tc * se[static_cast<std::size_t>(j)];
  }
  return m;
}
inline Vec ols_fitted(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? detail::scatter(f, f.fitted) : detail::bad_rows(f);
}
inline Vec ols_residuals(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? detail::scatter(f, f.resid) : detail::bad_rows(f);
}
inline f64 ols_r2(const Matrix& x, Span y, bool intercept = true) { return detail::r2_of(detail::fit_ols(x, y, intercept)); }
inline f64 ols_adj_r2(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? detail::adj_r2_of(f) : NaN;
}
// residual standard error sqrt(RSS / (n - k))
inline f64 ols_sigma(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return (f.ok() && f.df > 0) ? std::sqrt(f.s2) : NaN;
}
// (F, p-value, df_model, df_resid)
inline std::tuple<f64, f64, f64, f64> ols_f_test(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return {NaN, NaN, NaN, NaN};
  return detail::f_of(f);
}
inline f64 ols_log_likelihood(const Matrix& x, Span y, bool intercept = true) {
  return detail::loglik_of(detail::fit_ols(x, y, intercept));
}
inline f64 ols_aic(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return -2.0 * detail::loglik_of(f) + 2.0 * static_cast<f64>(f.k);
}
inline f64 ols_bic(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return -2.0 * detail::loglik_of(f) + static_cast<f64>(f.k) * std::log(static_cast<f64>(f.n));
}
// Durbin-Watson statistic of a residual series (non-finite values are dropped): sum (e_t - e_{t-1})^2 / sum e_t^2
inline f64 durbin_watson(Span residuals) { return detail::dw_of(residuals); }

// One-stop summary: (nobs, df_model, df_resid, r2, adj_r2, sigma, f_stat, f_pvalue, aic, bic, log_likelihood, durbin_watson)
inline std::tuple<f64, f64, f64, f64, f64, f64, f64, f64, f64, f64, f64, f64> ols_summary(const Matrix& x, Span y,
                                                                                         bool intercept = true) {
  using R = std::tuple<f64, f64, f64, f64, f64, f64, f64, f64, f64, f64, f64, f64>;
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return R{NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN};
  const auto [fs, fp, dfm, dfr] = detail::f_of(f);
  const f64 ll = detail::loglik_of(f);
  return R{static_cast<f64>(f.n), dfm, dfr, detail::r2_of(f), detail::adj_r2_of(f), f.df > 0 ? std::sqrt(f.s2) : NaN, fs, fp,
           -2.0 * ll + 2.0 * static_cast<f64>(f.k), -2.0 * ll + static_cast<f64>(f.k) * std::log(static_cast<f64>(f.n)), ll,
           detail::dw_of(f.resid)};
}

namespace detail {
// design row of x_new (with the intercept) or false when it has a non-finite value
inline bool new_row(const Matrix& xn, i64 r, bool intercept, i64 k, Vec& row) {
  row.assign(static_cast<std::size_t>(k), 1.0);
  const i64 off = intercept ? 1 : 0;
  for (i64 j = 0; j < xn.cols; ++j) {
    if (!fin(xn(r, j))) return false;
    row[static_cast<std::size_t>(j + off)] = xn(r, j);
  }
  return true;
}
inline bool new_ok(const Ols& /*f*/, const Matrix& xn, const Matrix& x) { return la::valid(xn) && xn.cols == x.cols && xn.rows >= 1; }
}  // namespace detail

inline Vec ols_predict(const Matrix& x, Span y, const Matrix& x_new, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (f.status == 1 || !detail::new_ok(f, x_new, x)) return {};
  Vec out(static_cast<std::size_t>(x_new.rows), NaN), row;
  if (!f.ok()) return out;
  for (i64 r = 0; r < x_new.rows; ++r) {
    if (!detail::new_row(x_new, r, intercept, f.k, row)) continue;
    f64 s = 0.0;
    for (i64 j = 0; j < f.k; ++j) s += row[static_cast<std::size_t>(j)] * f.beta[static_cast<std::size_t>(j)];
    out[static_cast<std::size_t>(r)] = s;
  }
  return out;
}
namespace detail {
inline std::tuple<Vec, Vec, Vec> interval(const Matrix& x, Span y, const Matrix& xn, f64 level, bool intercept, bool obs) {
  const auto f = fit_ols(x, y, intercept);
  if (f.status == 1 || !new_ok(f, xn, x) || !(level > 0.0 && level < 1.0)) return {};
  const std::size_t m = static_cast<std::size_t>(xn.rows);
  std::tuple<Vec, Vec, Vec> res{Vec(m, NaN), Vec(m, NaN), Vec(m, NaN)};
  if (!f.ok() || !(f.df > 0)) return res;
  const f64 tc = dist::t_critical(static_cast<f64>(f.df), level);
  Vec row;
  for (i64 r = 0; r < xn.rows; ++r) {
    if (!new_row(xn, r, intercept, f.k, row)) continue;
    f64 mean = 0.0, q = 0.0;
    for (i64 j = 0; j < f.k; ++j) {
      mean += row[static_cast<std::size_t>(j)] * f.beta[static_cast<std::size_t>(j)];
      for (i64 l = 0; l < f.k; ++l) q += row[static_cast<std::size_t>(j)] * f.xtxi(j, l) * row[static_cast<std::size_t>(l)];
    }
    const f64 se = std::sqrt(f.s2 * (obs ? 1.0 + q : q));
    std::get<0>(res)[static_cast<std::size_t>(r)] = mean;
    std::get<1>(res)[static_cast<std::size_t>(r)] = mean - tc * se;
    std::get<2>(res)[static_cast<std::size_t>(r)] = mean + tc * se;
  }
  return res;
}
}  // namespace detail
// (prediction, lower, upper) interval for a new observation
inline std::tuple<Vec, Vec, Vec> ols_predict_interval(const Matrix& x, Span y, const Matrix& x_new, f64 level = 0.95,
                                                      bool intercept = true) {
  return detail::interval(x, y, x_new, level, intercept, true);
}
// (mean, lower, upper) confidence interval for the regression line
inline std::tuple<Vec, Vec, Vec> ols_mean_interval(const Matrix& x, Span y, const Matrix& x_new, f64 level = 0.95,
                                                   bool intercept = true) {
  return detail::interval(x, y, x_new, level, intercept, false);
}

// ---- influence diagnostics -----------------------------------------------------------------------------------
inline Vec ols_hat_values(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  return f.ok() ? detail::scatter(f, f.hat) : detail::bad_rows(f);
}
inline Vec ols_cooks_distance(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_rows(f);
  Vec d(static_cast<std::size_t>(f.n), NaN);
  if (f.df > 0)
    for (std::size_t r = 0; r < d.size(); ++r) {
      const f64 h = f.hat[r], e = f.resid[r];
      if (h < 1.0) d[r] = e * e / (static_cast<f64>(f.k) * f.s2) * h / ((1.0 - h) * (1.0 - h));
    }
  return detail::scatter(f, d);
}
// internally studentised residuals e_i / (s sqrt(1 - h_i))
inline Vec ols_studentized_residuals(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_rows(f);
  Vec d(static_cast<std::size_t>(f.n), NaN);
  if (f.df > 0)
    for (std::size_t r = 0; r < d.size(); ++r)
      if (f.hat[r] < 1.0) d[r] = f.resid[r] / std::sqrt(f.s2 * (1.0 - f.hat[r]));
  return detail::scatter(f, d);
}
// externally studentised (leave-one-out, "RStudent") residuals
inline Vec ols_external_studentized_residuals(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_rows(f);
  Vec d(static_cast<std::size_t>(f.n), NaN);
  if (f.df > 1)
    for (std::size_t r = 0; r < d.size(); ++r) {
      const f64 h = f.hat[r], e = f.resid[r];
      if (!(h < 1.0)) continue;
      const f64 s2i = (f.rss - e * e / (1.0 - h)) / static_cast<f64>(f.df - 1);
      if (s2i > 0.0) d[r] = e / std::sqrt(s2i * (1.0 - h));
    }
  return detail::scatter(f, d);
}
// DFFITS_i = t_i sqrt(h_i / (1 - h_i)) with the externally studentised residual t_i
inline Vec ols_dffits(const Matrix& x, Span y, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_rows(f);
  Vec d(static_cast<std::size_t>(f.n), NaN);
  if (f.df > 1)
    for (std::size_t r = 0; r < d.size(); ++r) {
      const f64 h = f.hat[r], e = f.resid[r];
      if (!(h < 1.0)) continue;
      const f64 s2i = (f.rss - e * e / (1.0 - h)) / static_cast<f64>(f.df - 1);
      if (s2i > 0.0) d[r] = e / std::sqrt(s2i * (1.0 - h)) * std::sqrt(h / (1.0 - h));
    }
  return detail::scatter(f, d);
}
// Variance inflation factor of every column of x: 1 / (1 - R^2_j) of column j regressed on the others plus a constant.
inline Vec ols_vif(const Matrix& x) {
  if (!detail::la::valid(x) || x.rows < 1 || x.cols < 1) return {};
  const i64 p = x.cols;
  std::vector<i64> keep;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = true;
    for (i64 j = 0; j < p && ok; ++j) ok = detail::fin(x(i, j));
    if (ok) keep.push_back(i);
  }
  Vec out(static_cast<std::size_t>(p), NaN);
  const i64 n = static_cast<i64>(keep.size());
  for (i64 j = 0; j < p; ++j) {
    if (p == 1) {
      out[0] = 1.0;
      break;
    }
    Matrix others(n, p - 1, 0.0);
    Vec yj(static_cast<std::size_t>(n));
    for (i64 r = 0; r < n; ++r) {
      const i64 i = keep[static_cast<std::size_t>(r)];
      yj[static_cast<std::size_t>(r)] = x(i, j);
      i64 c = 0;
      for (i64 m = 0; m < p; ++m)
        if (m != j) others(r, c++) = x(i, m);
    }
    const auto f = detail::fit_ols(others, yj, true);
    if (!f.ok() || !(f.tss > 0.0)) continue;
    const f64 r2 = 1.0 - f.rss / f.tss;
    out[static_cast<std::size_t>(j)] = r2 < 1.0 ? 1.0 / (1.0 - r2) : Inf;
  }
  return out;
}

// ---- heteroskedasticity / autocorrelation robust standard errors ----------------------------------------------
// kind: "hc0" (White), "hc1" (n/(n-k) scaled), "hc2" (e^2/(1-h)), "hc3" (e^2/(1-h)^2); others give NaN.
inline Vec ols_robust_std_errors(const Matrix& x, Span y, std::string_view kind = "hc1", bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_vec(f);
  int t = -1;
  if (detail::la::ieq(kind, "hc0")) t = 0;
  else if (detail::la::ieq(kind, "hc1")) t = 1;
  else if (detail::la::ieq(kind, "hc2")) t = 2;
  else if (detail::la::ieq(kind, "hc3")) t = 3;
  if (t < 0 || !(f.df > 0)) return detail::nanv(f.k);
  Matrix meat = Matrix::zeros(f.k, f.k);
  for (i64 r = 0; r < f.n; ++r) {
    const f64 e = f.resid[static_cast<std::size_t>(r)], h = f.hat[static_cast<std::size_t>(r)];
    f64 om = e * e;
    if (t == 2) om /= (1.0 - h);
    if (t == 3) om /= (1.0 - h) * (1.0 - h);
    for (i64 a = 0; a < f.k; ++a)
      for (i64 b = 0; b < f.k; ++b) meat(a, b) += om * f.X(r, a) * f.X(r, b);
  }
  Vec se(static_cast<std::size_t>(f.k));
  const f64 scale = t == 1 ? static_cast<f64>(f.n) / static_cast<f64>(f.df) : 1.0;
  for (i64 a = 0; a < f.k; ++a) {
    f64 v = 0.0;
    for (i64 i = 0; i < f.k; ++i)
      for (i64 j = 0; j < f.k; ++j) v += f.xtxi(a, i) * meat(i, j) * f.xtxi(j, a);
    se[static_cast<std::size_t>(a)] = std::sqrt(v * scale);
  }
  return se;
}
// Newey-West (Bartlett kernel) HAC standard errors with `lags` lags; the lags count compacted (complete) rows.
// correction = true multiplies the covariance by n / (n - k).
inline Vec ols_newey_west_std_errors(const Matrix& x, Span y, i64 lags, bool intercept = true, bool correction = false) {
  const auto f = detail::fit_ols(x, y, intercept);
  if (!f.ok()) return detail::bad_vec(f);
  if (lags < 0 || !(f.df > 0)) return detail::nanv(f.k);
  const i64 L = std::min<i64>(lags, f.n - 1);
  Matrix s = Matrix::zeros(f.k, f.k);
  Vec g(static_cast<std::size_t>(f.n * f.k));
  for (i64 r = 0; r < f.n; ++r)
    for (i64 a = 0; a < f.k; ++a) g[static_cast<std::size_t>(r * f.k + a)] = f.resid[static_cast<std::size_t>(r)] * f.X(r, a);
  for (i64 l = 0; l <= L; ++l) {
    const f64 wl = l == 0 ? 1.0 : 1.0 - static_cast<f64>(l) / static_cast<f64>(L + 1);
    for (i64 r = l; r < f.n; ++r)
      for (i64 a = 0; a < f.k; ++a)
        for (i64 b = 0; b < f.k; ++b) {
          const f64 v = g[static_cast<std::size_t>(r * f.k + a)] * g[static_cast<std::size_t>((r - l) * f.k + b)];
          s(a, b) += wl * v;
          if (l > 0) s(b, a) += wl * v;
        }
  }
  Vec se(static_cast<std::size_t>(f.k));
  const f64 scale = correction ? static_cast<f64>(f.n) / static_cast<f64>(f.df) : 1.0;
  for (i64 a = 0; a < f.k; ++a) {
    f64 v = 0.0;
    for (i64 i = 0; i < f.k; ++i)
      for (i64 j = 0; j < f.k; ++j) v += f.xtxi(a, i) * s(i, j) * f.xtxi(j, a);
    se[static_cast<std::size_t>(a)] = std::sqrt(v * scale);
  }
  return se;
}

// ---- one regressor ------------------------------------------------------------------------------------------------
namespace detail {
inline Matrix col_matrix(Span x) {
  Matrix m(static_cast<i64>(x.size()), 1, 0.0);
  for (std::size_t i = 0; i < x.size(); ++i) m(static_cast<i64>(i), 0) = x[i];
  return m;
}
}  // namespace detail
// (intercept, slope, r2, intercept_se, slope_se, slope_p) of y = a + b x on the complete pairs
inline std::tuple<f64, f64, f64, f64, f64, f64> ols_simple(Span x, Span y) {
  using R = std::tuple<f64, f64, f64, f64, f64, f64>;
  const auto f = detail::fit_ols(detail::col_matrix(x), y, true);
  if (!f.ok()) return R{NaN, NaN, NaN, NaN, NaN, NaN};
  const Vec se = detail::se_of(f);
  const f64 p = f.df > 0 ? dist::t_pvalue(f.beta[1] / se[1], static_cast<f64>(f.df)) : NaN;
  return R{f.beta[0], f.beta[1], detail::r2_of(f), se[0], se[1], p};
}
// regression through the origin y = b x: (slope, standard_error, uncentred_r2)
inline std::tuple<f64, f64, f64> ols_through_origin(Span x, Span y) {
  using R = std::tuple<f64, f64, f64>;
  const auto f = detail::fit_ols(detail::col_matrix(x), y, false);
  if (!f.ok()) return R{NaN, NaN, NaN};
  return R{f.beta[0], detail::se_of(f)[0], detail::r2_of(f)};
}

// ===============================================================================================================
// Weighted least squares (weights are inverse error variances; weighted R^2 as in statsmodels WLS)
// ===============================================================================================================
inline Vec wls_coefficients(const Matrix& x, Span y, Span w, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept, w, true);
  return f.ok() ? f.beta : detail::bad_vec(f);
}
inline Vec wls_std_errors(const Matrix& x, Span y, Span w, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept, w, true);
  return f.ok() ? detail::se_of(f) : detail::bad_vec(f);
}
// unweighted residuals y - X b (NaN at dropped rows)
inline Vec wls_residuals(const Matrix& x, Span y, Span w, bool intercept = true) {
  const auto f = detail::fit_ols(x, y, intercept, w, true);
  return f.ok() ? detail::scatter(f, f.resid) : detail::bad_rows(f);
}
inline f64 wls_r2(const Matrix& x, Span y, Span w, bool intercept = true) {
  return detail::r2_of(detail::fit_ols(x, y, intercept, w, true));
}

// ===============================================================================================================
// Penalised regression: ridge (closed form), lasso and elastic net (cyclic coordinate descent)
// ===============================================================================================================
namespace detail {
struct Centered {
  bool ok = false;
  i64 n = 0, p = 0;
  Matrix X;  // n x p, centred when intercept
  Vec y, xm;
  f64 ym = 0.0;
};
inline Centered center_rows(const Matrix& x, Span y, bool intercept) {
  Centered c;
  if (!la::valid(x) || x.rows < 1 || x.cols < 1 || static_cast<i64>(y.size()) != x.rows) return c;
  std::vector<i64> keep;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = fin(y[static_cast<std::size_t>(i)]);
    for (i64 j = 0; j < x.cols && ok; ++j) ok = fin(x(i, j));
    if (ok) keep.push_back(i);
  }
  c.n = static_cast<i64>(keep.size());
  c.p = x.cols;
  if (c.n < 1) return c;
  c.X = Matrix(c.n, c.p, 0.0);
  c.y.resize(static_cast<std::size_t>(c.n));
  c.xm.assign(static_cast<std::size_t>(c.p), 0.0);
  for (i64 r = 0; r < c.n; ++r) {
    const i64 i = keep[static_cast<std::size_t>(r)];
    c.y[static_cast<std::size_t>(r)] = y[static_cast<std::size_t>(i)];
    c.ym += y[static_cast<std::size_t>(i)];
    for (i64 j = 0; j < c.p; ++j) {
      c.X(r, j) = x(i, j);
      c.xm[static_cast<std::size_t>(j)] += x(i, j);
    }
  }
  c.ym /= static_cast<f64>(c.n);
  for (i64 j = 0; j < c.p; ++j) c.xm[static_cast<std::size_t>(j)] /= static_cast<f64>(c.n);
  if (intercept) {
    for (i64 r = 0; r < c.n; ++r) {
      c.y[static_cast<std::size_t>(r)] -= c.ym;
      for (i64 j = 0; j < c.p; ++j) c.X(r, j) -= c.xm[static_cast<std::size_t>(j)];
    }
  } else {
    c.ym = 0.0;
    std::fill(c.xm.begin(), c.xm.end(), 0.0);
  }
  c.ok = true;
  return c;
}
inline Vec with_intercept(const Centered& c, const Vec& w, bool intercept) {
  if (!intercept) return w;
  Vec out(static_cast<std::size_t>(c.p + 1));
  f64 b0 = c.ym;
  for (i64 j = 0; j < c.p; ++j) b0 -= c.xm[static_cast<std::size_t>(j)] * w[static_cast<std::size_t>(j)];
  out[0] = b0;
  for (i64 j = 0; j < c.p; ++j) out[static_cast<std::size_t>(j + 1)] = w[static_cast<std::size_t>(j)];
  return out;
}
inline f64 soft(f64 z, f64 g) { return z > g ? z - g : (z < -g ? z + g : 0.0); }
// minimise 1/(2n) |y - X w|^2 + alpha l1 |w|_1 + 0.5 alpha (1 - l1) |w|^2 (sklearn ElasticNet objective)
inline bool enet_cd(const Matrix& X, const Vec& y, f64 alpha, f64 l1, i64 max_iter, f64 tol, Vec& w) {
  const i64 n = X.rows, p = X.cols;
  w.assign(static_cast<std::size_t>(p), 0.0);
  Vec r = y, c(static_cast<std::size_t>(p), 0.0);
  const f64 dn = static_cast<f64>(n);
  for (i64 j = 0; j < p; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < n; ++i) s += X(i, j) * X(i, j);
    c[static_cast<std::size_t>(j)] = s / dn;
  }
  const f64 a1 = alpha * l1, a2 = alpha * (1.0 - l1);
  for (i64 it = 0; it < max_iter; ++it) {
    f64 dmax = 0.0, wmax = 0.0;
    for (i64 j = 0; j < p; ++j) {
      const f64 cj = c[static_cast<std::size_t>(j)];
      if (cj == 0.0) continue;
      f64 g = 0.0;
      for (i64 i = 0; i < n; ++i) g += X(i, j) * r[static_cast<std::size_t>(i)];
      const f64 wj = w[static_cast<std::size_t>(j)];
      const f64 rho = g / dn + cj * wj;
      const f64 wn = soft(rho, a1) / (cj + a2);
      const f64 d = wn - wj;
      if (d != 0.0) {
        for (i64 i = 0; i < n; ++i) r[static_cast<std::size_t>(i)] -= X(i, j) * d;
        w[static_cast<std::size_t>(j)] = wn;
      }
      dmax = std::max(dmax, std::fabs(d) * std::sqrt(cj));
      wmax = std::max(wmax, std::fabs(wn) * std::sqrt(cj));
    }
    if (dmax <= tol * std::max(wmax, 1e-300) || dmax == 0.0) return true;
  }
  return false;
}
inline Vec penalised(const Matrix& x, Span y, f64 alpha, f64 l1, bool intercept, i64 max_iter) {
  const Centered c = center_rows(x, y, intercept);
  if (!c.ok) return {};
  const i64 k = c.p + (intercept ? 1 : 0);
  if (!(alpha >= 0.0) || !(l1 >= 0.0 && l1 <= 1.0) || max_iter < 1) return nanv(k);
  Vec w;
  if (!enet_cd(c.X, c.y, alpha, l1, max_iter, 1e-12, w)) return nanv(k);
  return with_intercept(c, w, intercept);
}
}  // namespace detail

// Ridge: minimise |y - b0 - X b|^2 + alpha |b|^2 (intercept not penalised, no standardisation; sklearn Ridge).
// Solved as an augmented least squares problem with QR, so alpha = 0 is plain OLS.
inline Vec ridge_coefficients(const Matrix& x, Span y, f64 alpha, bool intercept = true) {
  const auto c = detail::center_rows(x, y, intercept);
  if (!c.ok) return {};
  const i64 k = c.p + (intercept ? 1 : 0);
  if (!(alpha >= 0.0) || c.n < 1) return detail::nanv(k);
  const i64 m = c.n + (alpha > 0.0 ? c.p : 0);
  if (m < c.p) return detail::nanv(k);
  Matrix a(m, c.p, 0.0);
  Vec b(static_cast<std::size_t>(m), 0.0);
  for (i64 i = 0; i < c.n; ++i) {
    b[static_cast<std::size_t>(i)] = c.y[static_cast<std::size_t>(i)];
    for (i64 j = 0; j < c.p; ++j) a(i, j) = c.X(i, j);
  }
  if (alpha > 0.0)
    for (i64 j = 0; j < c.p; ++j) a(c.n + j, j) = std::sqrt(alpha);
  const auto q = detail::qr_solve(a, b);
  if (!q.ok) return detail::nanv(k);
  return detail::with_intercept(c, q.beta, intercept);
}
// effective degrees of freedom of ridge: sum s_i^2 / (s_i^2 + alpha) over the singular values of the (centred) design
inline f64 ridge_effective_df(const Matrix& x, f64 alpha, bool intercept = true) {
  Vec dummy(static_cast<std::size_t>(x.rows > 0 ? x.rows : 0), 0.0);
  if (!detail::la::valid(x) || x.rows < 1 || x.cols < 1) return NaN;
  auto c = detail::center_rows(x, dummy, intercept);
  if (!c.ok || !(alpha >= 0.0) || c.n != x.rows) return NaN;
  const Vec s = singular_values(c.X);
  f64 t = 0.0;
  for (f64 v : s) t += v * v / (v * v + alpha);
  return t;
}
// Lasso (sklearn objective 1/(2n) |y - b0 - X b|^2 + alpha |b|_1), coordinate descent; NaN if it does not converge in max_iter sweeps.
inline Vec lasso_coefficients(const Matrix& x, Span y, f64 alpha, bool intercept = true, i64 max_iter = 100000) {
  return detail::penalised(x, y, alpha, 1.0, intercept, max_iter);
}
// Elastic net: 1/(2n) |y - b0 - X b|^2 + alpha l1_ratio |b|_1 + alpha (1 - l1_ratio) |b|^2 / 2.
inline Vec elastic_net_coefficients(const Matrix& x, Span y, f64 alpha, f64 l1_ratio = 0.5, bool intercept = true,
                                    i64 max_iter = 100000) {
  return detail::penalised(x, y, alpha, l1_ratio, intercept, max_iter);
}
// smallest alpha for which the lasso solution is all zero: max_j |x_j'(y - mean y)| / n
inline f64 lasso_alpha_max(const Matrix& x, Span y, bool intercept = true) {
  const auto c = detail::center_rows(x, y, intercept);
  if (!c.ok) return NaN;
  f64 best = 0.0;
  for (i64 j = 0; j < c.p; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i < c.n; ++i) s += c.X(i, j) * c.y[static_cast<std::size_t>(i)];
    best = std::max(best, std::fabs(s) / static_cast<f64>(c.n));
  }
  return best;
}

// ===============================================================================================================
// Polynomial regression helpers
// ===============================================================================================================
// n x degree matrix with columns x, x^2, ..., x^degree (feed it to the ols_* functions with intercept = true)
inline Matrix polyreg_design(Span x, i64 degree) {
  if (degree < 1 || degree > 64 || x.empty()) return Matrix{};
  Matrix m(static_cast<i64>(x.size()), degree, 0.0);
  for (std::size_t i = 0; i < x.size(); ++i) {
    f64 p = 1.0;
    for (i64 d = 1; d <= degree; ++d) {
      p *= x[i];
      m(static_cast<i64>(i), d - 1) = p;
    }
  }
  return m;
}
// least squares polynomial of the given degree evaluated at x_new (NaN rows are dropped from the fit)
inline Vec polyreg_predict(Span x, Span y, i64 degree, Span x_new) {
  const Matrix d = polyreg_design(x, degree);
  if (d.empty() || x.size() != y.size()) return {};
  const Matrix dn = polyreg_design(x_new, degree);
  if (dn.empty()) return {};
  return ols_predict(d, y, dn, true);
}

// ===============================================================================================================
// Errors-in-variables: total least squares, orthogonal / Deming / reduced major axis lines
// ===============================================================================================================
namespace detail {
struct Pairs {
  i64 n = 0;
  f64 mx = 0, my = 0, sxx = 0, syy = 0, sxy = 0;
};
inline Pairs pair_moments(Span x, Span y) {
  Pairs p;
  if (x.size() != y.size()) return p;
  f64 sx = 0.0, sy = 0.0;
  for (std::size_t i = 0; i < x.size(); ++i)
    if (fin(x[i]) && fin(y[i])) {
      ++p.n;
      sx += x[i];
      sy += y[i];
    }
  if (p.n == 0) return p;
  p.mx = sx / static_cast<f64>(p.n);
  p.my = sy / static_cast<f64>(p.n);
  for (std::size_t i = 0; i < x.size(); ++i)
    if (fin(x[i]) && fin(y[i])) {
      const f64 dx = x[i] - p.mx, dy = y[i] - p.my;
      p.sxx += dx * dx;
      p.syy += dy * dy;
      p.sxy += dx * dy;
    }
  return p;
}
}  // namespace detail

// Deming regression with error-variance ratio delta = var(error in y) / var(error in x); delta = 1 is orthogonal regression.
// Returns (intercept, slope).
inline std::tuple<f64, f64> deming_regression(Span x, Span y, f64 delta = 1.0) {
  const auto p = detail::pair_moments(x, y);
  if (x.size() != y.size() || p.n < 2 || !(delta > 0.0) || !detail::fin(delta)) return {NaN, NaN};
  if (p.sxy == 0.0) {
    if (p.sxx == 0.0 && p.syy == 0.0) return {NaN, NaN};
    return p.sxx == 0.0 ? std::tuple<f64, f64>{NaN, NaN} : std::tuple<f64, f64>{p.my, 0.0};
  }
  const f64 d = p.syy - delta * p.sxx;
  const f64 slope = (d + std::sqrt(d * d + 4.0 * delta * p.sxy * p.sxy)) / (2.0 * p.sxy);
  return {p.my - slope * p.mx, slope};
}
inline std::tuple<f64, f64> orthogonal_regression(Span x, Span y) { return deming_regression(x, y, 1.0); }
// Reduced major axis (geometric mean) line: slope = sign(r) sd(y) / sd(x). Returns (intercept, slope).
inline std::tuple<f64, f64> reduced_major_axis(Span x, Span y) {
  const auto p = detail::pair_moments(x, y);
  if (x.size() != y.size() || p.n < 2 || !(p.sxx > 0.0) || !(p.syy > 0.0)) return {NaN, NaN};
  const f64 slope = (p.sxy < 0.0 ? -1.0 : 1.0) * std::sqrt(p.syy / p.sxx);
  return {p.my - slope * p.mx, slope};
}
// Total least squares (errors in every column of x and in y) through the SVD of the centred [X y]: coefficients
// [intercept, b1..bp] (intercept first when requested).
inline Vec tls_coefficients(const Matrix& x, Span y, bool intercept = true) {
  const auto c = detail::center_rows(x, y, intercept);
  if (!c.ok) return {};
  const i64 k = c.p + (intercept ? 1 : 0);
  if (c.n < c.p + 1) return detail::nanv(k);
  Matrix z(c.n, c.p + 1, 0.0);
  for (i64 i = 0; i < c.n; ++i) {
    for (i64 j = 0; j < c.p; ++j) z(i, j) = c.X(i, j);
    z(i, c.p) = c.y[static_cast<std::size_t>(i)];
  }
  const auto [u, s, vt] = svd(z);  // rows of vt are the right singular vectors; the last one belongs to the smallest value
  (void)u;
  if (s.size() != static_cast<std::size_t>(c.p + 1)) return detail::nanv(k);
  const f64 vl = vt(c.p, c.p);
  if (!(std::fabs(vl) > 1e-14) || (s.size() > 1 && !(s[s.size() - 2] > s.back()))) return detail::nanv(k);
  Vec w(static_cast<std::size_t>(c.p));
  for (i64 j = 0; j < c.p; ++j) w[static_cast<std::size_t>(j)] = -vt(c.p, j) / vl;
  return detail::with_intercept(c, w, intercept);
}

// ===============================================================================================================
// Curve fits by linearisation (least squares on transformed data): (a, b, r2 of the linearised regression)
// ===============================================================================================================
namespace detail {
inline std::tuple<f64, f64, f64> linear_fit_xy(Span x, Span y) {
  const auto f = fit_ols(col_matrix(x), y, true);
  if (!f.ok()) return {NaN, NaN, NaN};
  return {f.beta[0], f.beta[1], r2_of(f)};
}
}  // namespace detail
// y = a x^b  (needs x > 0 and y > 0; rows violating that are dropped)
inline std::tuple<f64, f64, f64> power_law_fit(Span x, Span y) {
  if (x.size() != y.size()) return {NaN, NaN, NaN};
  Vec lx(x.size(), NaN), ly(x.size(), NaN);
  for (std::size_t i = 0; i < x.size(); ++i)
    if (x[i] > 0.0 && y[i] > 0.0) {
      lx[i] = std::log(x[i]);
      ly[i] = std::log(y[i]);
    }
  const auto [a, b, r2] = detail::linear_fit_xy(lx, ly);
  return {std::exp(a), b, r2};
}
// y = a exp(b x)  (needs y > 0)
inline std::tuple<f64, f64, f64> exponential_fit(Span x, Span y) {
  if (x.size() != y.size()) return {NaN, NaN, NaN};
  Vec ly(x.size(), NaN);
  for (std::size_t i = 0; i < x.size(); ++i)
    if (y[i] > 0.0) ly[i] = std::log(y[i]);
  const auto [a, b, r2] = detail::linear_fit_xy(x, ly);
  return {std::exp(a), b, r2};
}
// y = a + b ln(x)  (needs x > 0)
inline std::tuple<f64, f64, f64> logarithmic_fit(Span x, Span y) {
  if (x.size() != y.size()) return {NaN, NaN, NaN};
  Vec lx(x.size(), NaN);
  for (std::size_t i = 0; i < x.size(); ++i)
    if (x[i] > 0.0) lx[i] = std::log(x[i]);
  return detail::linear_fit_xy(lx, y);
}

// ===============================================================================================================
// Benchmark regression (CAPM) and hedge-ratio helpers
// ===============================================================================================================
// (alpha, beta, r2, alpha_t, beta_t, residual_sd) of (r - rf) = alpha + beta (b - rf) + e, per-period constant rf
inline std::tuple<f64, f64, f64, f64, f64, f64> capm_regression(Span returns, Span benchmark, f64 risk_free = 0.0) {
  using R = std::tuple<f64, f64, f64, f64, f64, f64>;
  if (returns.size() != benchmark.size() || !detail::fin(risk_free)) return R{NaN, NaN, NaN, NaN, NaN, NaN};
  Vec r(returns.begin(), returns.end()), b(benchmark.begin(), benchmark.end());
  for (auto& v : r) v -= risk_free;
  for (auto& v : b) v -= risk_free;
  const auto f = detail::fit_ols(detail::col_matrix(b), r, true);
  if (!f.ok() || !(f.df > 0)) return R{NaN, NaN, NaN, NaN, NaN, NaN};
  const Vec se = detail::se_of(f);
  return R{f.beta[0], f.beta[1], detail::r2_of(f), f.beta[0] / se[0], f.beta[1] / se[1], std::sqrt(f.s2)};
}
inline f64 capm_beta(Span returns, Span benchmark) {
  const auto p = detail::pair_moments(benchmark, returns);
  return (p.n >= 2 && p.sxx > 0.0) ? p.sxy / p.sxx : NaN;
}
inline f64 capm_alpha(Span returns, Span benchmark, f64 risk_free = 0.0) { return std::get<0>(capm_regression(returns, benchmark, risk_free)); }

// OLS hedge ratio of y on x: (intercept, ratio); intercept = 0 when intercept is false
inline std::tuple<f64, f64> hedge_ratio_ols(Span y, Span x, bool intercept = true) {
  if (x.size() != y.size()) return {NaN, NaN};
  const auto f = detail::fit_ols(detail::col_matrix(x), y, intercept);
  if (!f.ok()) return {NaN, NaN};
  return intercept ? std::tuple<f64, f64>{f.beta[0], f.beta[1]} : std::tuple<f64, f64>{0.0, f.beta[0]};
}
// spread y - a - ratio x (the cointegration regression residual), NaN where an input is missing
inline Vec spread_ols(Span y, Span x, bool intercept = true) {
  if (x.size() != y.size()) return {};
  const auto [a, b] = hedge_ratio_ols(y, x, intercept);
  Vec out(y.size(), NaN);
  for (std::size_t i = 0; i < y.size(); ++i)
    if (detail::fin(x[i]) && detail::fin(y[i])) out[i] = y[i] - a - b * x[i];
  return out;
}
// the OLS spread standardised by its sample standard deviation (ddof = 1) around the sample mean
inline Vec spread_zscore_ols(Span y, Span x, bool intercept = true) {
  Vec s = spread_ols(y, x, intercept);
  f64 m = 0.0;
  i64 n = 0;
  for (f64 v : s)
    if (detail::fin(v)) {
      m += v;
      ++n;
    }
  if (n < 2) return Vec(s.size(), NaN);
  m /= static_cast<f64>(n);
  f64 ss = 0.0;
  for (f64 v : s)
    if (detail::fin(v)) ss += (v - m) * (v - m);
  const f64 sd = std::sqrt(ss / static_cast<f64>(n - 1));
  for (auto& v : s) v = (detail::fin(v) && sd > 0.0) ? (v - m) / sd : NaN;
  return s;
}

// ===============================================================================================================
// Generalised linear models by IRLS: logistic (binomial / logit) and Poisson (log link)
// ===============================================================================================================
namespace detail {
struct Glm {
  int status = 0;  // 0 ok, 1 shape, 2 numerical failure / not converged
  i64 total = 0, n = 0, k = 0, iters = 0;
  bool intercept = true;
  Vec beta, y;
  Matrix X, xtxi;
  f64 loglik = NaN, deviance = NaN;
  bool ok() const { return status == 0; }
};
inline f64 sigmoid(f64 z) { return z >= 0.0 ? 1.0 / (1.0 + std::exp(-z)) : std::exp(z) / (1.0 + std::exp(z)); }
inline f64 xlogy(f64 x, f64 y) { return x == 0.0 ? 0.0 : x * std::log(y); }

// family 0 = logistic (y in [0, 1]), 1 = Poisson (y >= 0)
inline Glm fit_glm(const Matrix& x, Span y, bool intercept, int family, i64 max_iter, f64 tol) {
  Glm g;
  g.intercept = intercept;
  if (!la::valid(x) || x.rows < 1 || x.cols < 1 || static_cast<i64>(y.size()) != x.rows) {
    g.status = 1;
    return g;
  }
  g.total = x.rows;
  g.k = x.cols + (intercept ? 1 : 0);
  if (max_iter < 1 || !(tol > 0.0)) {
    g.status = 1;
    return g;
  }
  std::vector<i64> idx;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = fin(y[static_cast<std::size_t>(i)]);
    for (i64 j = 0; j < x.cols && ok; ++j) ok = fin(x(i, j));
    if (ok) idx.push_back(i);
  }
  g.n = static_cast<i64>(idx.size());
  if (g.n < g.k) {
    g.status = 2;
    return g;
  }
  g.X = Matrix(g.n, g.k, 1.0);
  g.y.resize(static_cast<std::size_t>(g.n));
  f64 ybar = 0.0;
  for (i64 r = 0; r < g.n; ++r) {
    const i64 i = idx[static_cast<std::size_t>(r)];
    const f64 yi = y[static_cast<std::size_t>(i)];
    if (yi < 0.0 || (family == 0 && yi > 1.0)) {
      g.status = 2;
      return g;
    }
    g.y[static_cast<std::size_t>(r)] = yi;
    ybar += yi;
    for (i64 j = 0; j < x.cols; ++j) g.X(r, j + (intercept ? 1 : 0)) = x(i, j);
  }
  ybar /= static_cast<f64>(g.n);
  const std::size_t n = static_cast<std::size_t>(g.n);
  Vec eta(n), mu(n), wt(n), z(n);
  for (std::size_t i = 0; i < n; ++i) {
    mu[i] = family == 0 ? (g.y[i] + 0.5) / 2.0 : (g.y[i] + ybar) / 2.0;
    if (!(mu[i] > 0.0)) {
      g.status = 2;
      return g;
    }
    eta[i] = family == 0 ? std::log(mu[i] / (1.0 - mu[i])) : std::log(mu[i]);
  }
  auto deviance = [&](const Vec& m) {
    f64 d = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      if (family == 0) d += xlogy(g.y[i], g.y[i] / m[i]) + xlogy(1.0 - g.y[i], (1.0 - g.y[i]) / (1.0 - m[i]));
      else d += xlogy(g.y[i], g.y[i] / m[i]) - (g.y[i] - m[i]);
    }
    return 2.0 * d;
  };
  f64 dev_old = Inf;
  bool conv = false, polish = false;
  Matrix a(g.n, g.k, 0.0);
  Vec b(n);
  for (i64 it = 1; it <= max_iter; ++it) {
    for (std::size_t i = 0; i < n; ++i) {
      wt[i] = family == 0 ? mu[i] * (1.0 - mu[i]) : mu[i];
      if (!(wt[i] > 1e-300)) {
        g.status = 2;
        return g;
      }
      z[i] = eta[i] + (g.y[i] - mu[i]) / wt[i];
      const f64 s = std::sqrt(wt[i]);
      for (i64 j = 0; j < g.k; ++j) a(static_cast<i64>(i), j) = g.X(static_cast<i64>(i), j) * s;
      b[i] = z[i] * s;
    }
    const Qr q = qr_solve(a, b);
    if (!q.ok) {
      g.status = 2;
      return g;
    }
    g.beta = q.beta;
    g.xtxi = Matrix(g.k, g.k, 0.0);
    for (i64 i = 0; i < g.k; ++i)
      for (i64 j = 0; j < g.k; ++j) {
        f64 s = 0.0;
        for (i64 m = 0; m < g.k; ++m) s += q.rinv(i, m) * q.rinv(j, m);
        g.xtxi(i, j) = s;
      }
    for (std::size_t i = 0; i < n; ++i) {
      f64 s = 0.0;
      for (i64 j = 0; j < g.k; ++j) s += g.X(static_cast<i64>(i), j) * g.beta[static_cast<std::size_t>(j)];
      eta[i] = s;
      if (family == 0) {
        mu[i] = sigmoid(s);
        if (mu[i] < 1e-300) mu[i] = 1e-300;
        if (mu[i] > 1.0 - 1e-16) mu[i] = 1.0 - 1e-16;
      } else {
        mu[i] = std::exp(s > 700.0 ? 700.0 : s);
      }
    }
    const f64 dev = deviance(mu);
    g.iters = it;
    g.deviance = dev;
    if (!fin(dev)) {
      g.status = 2;
      return g;
    }
    if (polish) break;  // one more Newton step after convergence so that beta and (X'WX)^-1 are evaluated at the optimum
    if (std::fabs(dev - dev_old) < tol * (std::fabs(dev) + 0.1)) conv = polish = true;
    dev_old = dev;
  }
  if (!conv) {
    g.status = 2;
    return g;
  }
  // quasi- / complete separation guard: coefficients diverge
  f64 maxv = 0.0;
  for (i64 j = 0; j < g.k; ++j) maxv = std::max(maxv, g.xtxi(j, j));
  if (family == 0 && (maxv > 1e10 || g.deviance < 1e-9)) {
    g.status = 2;
    return g;
  }
  f64 ll = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    if (family == 0) ll += xlogy(g.y[i], mu[i]) + xlogy(1.0 - g.y[i], 1.0 - mu[i]);
    else ll += g.y[i] * std::log(mu[i]) - mu[i] - log_gamma(g.y[i] + 1.0);
  }
  g.loglik = ll;
  return g;
}
inline Vec glm_se(const Glm& g) {
  Vec se(static_cast<std::size_t>(g.k));
  for (i64 j = 0; j < g.k; ++j) se[static_cast<std::size_t>(j)] = std::sqrt(g.xtxi(j, j));
  return se;
}
inline Vec glm_bad(const Glm& g) { return g.status == 1 ? Vec{} : nanv(g.k); }
inline Vec glm_predict(const Matrix& x, Span y, const Matrix& xn, bool intercept, int family, i64 max_iter, f64 tol) {
  const Glm g = fit_glm(x, y, intercept, family, max_iter, tol);
  if (g.status == 1 || !la::valid(xn) || xn.cols != x.cols || xn.rows < 1) return {};
  Vec out(static_cast<std::size_t>(xn.rows), NaN), row;
  if (!g.ok()) return out;
  for (i64 r = 0; r < xn.rows; ++r) {
    if (!new_row(xn, r, intercept, g.k, row)) continue;
    f64 s = 0.0;
    for (i64 j = 0; j < g.k; ++j) s += row[static_cast<std::size_t>(j)] * g.beta[static_cast<std::size_t>(j)];
    out[static_cast<std::size_t>(r)] = family == 0 ? sigmoid(s) : std::exp(s);
  }
  return out;
}
}  // namespace detail

// Logistic regression by IRLS (Newton / Fisher scoring, canonical logit link). y holds 0/1 (or proportions in [0, 1]).
// NaN when it does not converge within max_iter iterations or the classes are (quasi-)completely separated.
inline Vec logistic_coefficients(const Matrix& x, Span y, bool intercept = true, i64 max_iter = 100, f64 tol = 1e-12) {
  const auto g = detail::fit_glm(x, y, intercept, 0, max_iter, tol);
  return g.ok() ? g.beta : detail::glm_bad(g);
}
inline Vec logistic_std_errors(const Matrix& x, Span y, bool intercept = true, i64 max_iter = 100, f64 tol = 1e-12) {
  const auto g = detail::fit_glm(x, y, intercept, 0, max_iter, tol);
  return g.ok() ? detail::glm_se(g) : detail::glm_bad(g);
}
// predicted probabilities for new rows
inline Vec logistic_predict(const Matrix& x, Span y, const Matrix& x_new, bool intercept = true) {
  return detail::glm_predict(x, y, x_new, intercept, 0, 100, 1e-12);
}
// (log_likelihood, null_log_likelihood, mcfadden_r2, aic, bic, deviance)
inline std::tuple<f64, f64, f64, f64, f64, f64> logistic_summary(const Matrix& x, Span y, bool intercept = true) {
  using R = std::tuple<f64, f64, f64, f64, f64, f64>;
  const auto g = detail::fit_glm(x, y, intercept, 0, 100, 1e-12);
  if (!g.ok()) return R{NaN, NaN, NaN, NaN, NaN, NaN};
  f64 ybar = 0.0;
  for (f64 v : g.y) ybar += v;
  ybar /= static_cast<f64>(g.n);
  f64 ll0 = 0.0;
  if (intercept) {
    ll0 = static_cast<f64>(g.n) * (detail::xlogy(ybar, ybar) + detail::xlogy(1.0 - ybar, 1.0 - ybar));
  } else {
    ll0 = static_cast<f64>(g.n) * std::log(0.5);
  }
  const f64 kk = static_cast<f64>(g.k), nn = static_cast<f64>(g.n);
  return R{g.loglik, ll0, 1.0 - g.loglik / ll0, -2.0 * g.loglik + 2.0 * kk, -2.0 * g.loglik + kk * std::log(nn), g.deviance};
}

// Poisson regression with log link by IRLS. y >= 0 (counts or rates).
inline Vec poisson_coefficients(const Matrix& x, Span y, bool intercept = true, i64 max_iter = 100, f64 tol = 1e-12) {
  const auto g = detail::fit_glm(x, y, intercept, 1, max_iter, tol);
  return g.ok() ? g.beta : detail::glm_bad(g);
}
inline Vec poisson_std_errors(const Matrix& x, Span y, bool intercept = true, i64 max_iter = 100, f64 tol = 1e-12) {
  const auto g = detail::fit_glm(x, y, intercept, 1, max_iter, tol);
  return g.ok() ? detail::glm_se(g) : detail::glm_bad(g);
}
// predicted means exp(x b) for new rows
inline Vec poisson_predict(const Matrix& x, Span y, const Matrix& x_new, bool intercept = true) {
  return detail::glm_predict(x, y, x_new, intercept, 1, 100, 1e-12);
}
// (log_likelihood, deviance, aic, bic, pearson_chi2_over_df)
inline std::tuple<f64, f64, f64, f64> poisson_summary(const Matrix& x, Span y, bool intercept = true) {
  using R = std::tuple<f64, f64, f64, f64>;
  const auto g = detail::fit_glm(x, y, intercept, 1, 100, 1e-12);
  if (!g.ok()) return R{NaN, NaN, NaN, NaN};
  const f64 kk = static_cast<f64>(g.k), nn = static_cast<f64>(g.n);
  return R{g.loglik, g.deviance, -2.0 * g.loglik + 2.0 * kk, -2.0 * g.loglik + kk * std::log(nn)};
}

}  // namespace scrub::math::reg

// =================================================================================================================
// Streams: rolling and expanding regression of y on x (one regressor), recursive O(1) updates
// =================================================================================================================
namespace scrub::math {

namespace rx {
enum class Stat { Slope, Intercept, R2, Residual, Zscore, Stderr, TStat };

// regression summary of one (windowed or expanding) set of pairs
struct Reg {
  f64 n = 0, mx = 0, my = 0, sxx = 0, syy = 0, sxy = 0;
  bool flat_x = false, flat_y = false;
};
inline double stat_of(Stat s, const Reg& r, double x, double y) {
  if (r.n < 2.0 || r.flat_x) return NaN;
  const double b = r.sxy / r.sxx;
  switch (s) {
    case Stat::Slope: return b;
    case Stat::Intercept: return r.my - b * r.mx;
    case Stat::R2: return r.flat_y ? NaN : std::min(1.0, r.sxy * r.sxy / (r.sxx * r.syy));
    case Stat::Residual: return y - (r.my + b * (x - r.mx));
    default: break;
  }
  if (r.n < 3.0) return NaN;
  double rss = r.flat_y ? 0.0 : r.syy - r.sxy * r.sxy / r.sxx;
  if (rss < 1e-14 * r.syy) rss = 0.0;
  const double sd = std::sqrt(rss / (r.n - 2.0));
  if (s == Stat::Stderr) return sd;
  if (!(sd > 0.0)) return NaN;
  if (s == Stat::Zscore) return (y - (r.my + b * (x - r.mx))) / sd;
  return b / (sd / std::sqrt(r.sxx));  // TStat
}
}  // namespace rx

// Rolling OLS of y on x over the last n rows (current included): one statistic per class.
//   RollingOlsSlope / Intercept / R2 : the fitted line y = a + b x and its R^2 (NaN when x or y is constant for R^2)
//   RollingOlsResidual               : y_t - (a + b x_t) with the line fitted on the window that includes row t
//   RollingOlsZscore                 : that residual divided by the window's residual standard error (ddof = 2)
//   RollingOlsStderr / RollingOlsTStat : residual standard error and the t statistic of the slope
// Row layout: push(y, x). NaN in either input poisons the window until it leaves (NaN output).
template <rx::Stat S>
class RollingOlsT {
 public:
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit RollingOlsT(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double y, double x) {
    if (bad_) return NaN;
    w_.push(x, y);
    if (!w_.valid()) return NaN;
    rx::Reg r;
    r.n = static_cast<double>(n_);
    r.mx = w_.mean_x();
    r.my = w_.mean_y();
    r.sxx = w_.sxx();
    r.syy = w_.syy();
    r.sxy = w_.sxy();
    r.flat_x = w_.flat_x();
    r.flat_y = w_.flat_y();
    return rx::stat_of(S, r, x, y);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_;
  bool bad_;
  sx::Win2 w_;
};
using RollingOlsSlope = RollingOlsT<rx::Stat::Slope>;
using RollingOlsIntercept = RollingOlsT<rx::Stat::Intercept>;
using RollingOlsR2 = RollingOlsT<rx::Stat::R2>;
using RollingOlsResidual = RollingOlsT<rx::Stat::Residual>;
using RollingOlsZscore = RollingOlsT<rx::Stat::Zscore>;
using RollingOlsStderr = RollingOlsT<rx::Stat::Stderr>;
using RollingOlsTStat = RollingOlsT<rx::Stat::TStat>;

// (intercept, slope, r2) of the rolling regression in one stream
class RollingOls {
 public:
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit RollingOls(std::int64_t n) : a_(n), b_(n), c_(n) {}
  std::tuple<double, double, double> push(double y, double x) { return {a_.push(y, x), b_.push(y, x), c_.push(y, x)}; }
  void reset() { a_.reset(); b_.reset(); c_.reset(); }
  std::int64_t memory_rows() const { return a_.memory_rows(); }
 private:
  RollingOlsIntercept a_;
  RollingOlsSlope b_;
  RollingOlsR2 c_;
};

// Expanding OLS of y on x over all rows so far (rows with a NaN input are skipped and output NaN). Needs min_periods
// valid rows (at least 2; the residual statistics need 3).
template <rx::Stat S>
class ExpandingOlsT {
 public:
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingOlsT(std::int64_t min_periods = 2) : mp_(min_periods < 2 ? 2 : min_periods) {}
  double push(double y, double x) {
    if (y != y || x != x) return NaN;
    n_ += 1.0;
    const double dx = x - mx_, dy = y - my_;
    mx_ += dx / n_;
    my_ += dy / n_;
    sxx_ += dx * (x - mx_);
    syy_ += dy * (y - my_);
    sxy_ += dx * (y - my_);
    if (n_ < static_cast<double>(mp_)) return NaN;
    rx::Reg r;
    r.n = n_;
    r.mx = mx_;
    r.my = my_;
    r.sxx = sxx_;
    r.syy = syy_;
    r.sxy = sxy_;
    r.flat_x = sxx_ <= 1e-22 * n_ * mx_ * mx_ || sxx_ <= 0.0;
    r.flat_y = syy_ <= 1e-22 * n_ * my_ * my_ || syy_ <= 0.0;
    return rx::stat_of(S, r, x, y);
  }
  void reset() { n_ = mx_ = my_ = sxx_ = syy_ = sxy_ = 0.0; }
 private:
  std::int64_t mp_;
  double n_ = 0.0, mx_ = 0.0, my_ = 0.0, sxx_ = 0.0, syy_ = 0.0, sxy_ = 0.0;
};
using ExpandingOlsSlope = ExpandingOlsT<rx::Stat::Slope>;
using ExpandingOlsIntercept = ExpandingOlsT<rx::Stat::Intercept>;
using ExpandingOlsR2 = ExpandingOlsT<rx::Stat::R2>;
using ExpandingOlsResidual = ExpandingOlsT<rx::Stat::Residual>;
using ExpandingOlsZscore = ExpandingOlsT<rx::Stat::Zscore>;

}  // namespace scrub::math
