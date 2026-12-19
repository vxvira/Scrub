// Scrub math: portfolio construction, risk decomposition, Black-Litterman, shrinkage, Kelly and rebalancing (finance/portfolio).
// Conventions
//   * Weights are fractions of portfolio value (they normally sum to 1); mean_returns, cov and vols use the SAME period (for example
//     annual). Matrices are square covariance matrices unless stated; n assets means a weights/mean list of length n and an n x n cov.
//   * Closed-form optimisers (tangency, efficient frontier, Kelly) are unconstrained: shorting and leverage are allowed.
//     risk_parity_weights / risk_budget_weights are long-only (positive weights summing to 1).
//   * Length mismatches give an empty series (or NaN for a scalar result); non-finite input or a singular covariance gives NaN.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "linalg.hpp"
#include "linalg_decomp.hpp"
#include "numerical_roots.hpp"

namespace scrub::math::fin {

namespace detail_port {
inline bool finite_span(Span a) {
  for (f64 x : a)
    if (!std::isfinite(x)) return false;
  return true;
}
inline bool finite_mat(const Matrix& m) {
  for (f64 x : m.a)
    if (!std::isfinite(x)) return false;
  return true;
}
inline bool sq(const Matrix& m, std::size_t n) { return n > 0 && m.rows == static_cast<i64>(n) && m.cols == static_cast<i64>(n) && finite_mat(m); }
inline Vec matvec(const Matrix& m, Span x) {
  Vec o(static_cast<std::size_t>(m.rows), 0.0);
  for (i64 i = 0; i < m.rows; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < m.cols; ++j) s += m(i, j) * x[static_cast<std::size_t>(j)];
    o[static_cast<std::size_t>(i)] = s;
  }
  return o;
}
inline f64 dot(Span a, Span b) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
  return s;
}
inline bool bad(const Vec& v) {
  for (f64 x : v)
    if (!std::isfinite(x)) return true;
  return v.empty();
}
inline Vec solve_checked(const Matrix& a, Span b) {
  Vec x = solve_vec(a, b);
  return bad(x) ? Vec{} : x;
}
inline Vec nanvec(std::size_t n) { return Vec(n, NaN); }
}  // namespace detail_port

// ---------------------------------------------------------------------------------------------------------------
// Basic portfolio statistics
// ---------------------------------------------------------------------------------------------------------------
inline f64 portfolio_return(std::span<const double> weights, std::span<const double> mean_returns) {
  using namespace detail_port;
  if (weights.empty() || weights.size() != mean_returns.size() || !finite_span(weights) || !finite_span(mean_returns)) return NaN;
  return dot(weights, mean_returns);
}
inline f64 portfolio_volatility(std::span<const double> weights, const Matrix& cov) {
  using namespace detail_port;
  if (!sq(cov, weights.size()) || !finite_span(weights)) return NaN;
  const f64 v = dot(weights, matvec(cov, weights));
  return v >= 0.0 ? std::sqrt(v) : NaN;
}
inline f64 portfolio_sharpe(std::span<const double> weights, std::span<const double> mean_returns, const Matrix& cov, f64 rf = 0.0) {
  const f64 r = portfolio_return(weights, mean_returns), s = portfolio_volatility(weights, cov);
  if (!(s > 0.0) || !std::isfinite(rf)) return NaN;
  return (r - rf) / s;
}
inline f64 portfolio_beta(std::span<const double> weights, std::span<const double> betas) { return portfolio_return(weights, betas); }
inline f64 active_share(std::span<const double> weights, std::span<const double> benchmark_weights) {
  using namespace detail_port;
  if (weights.empty() || weights.size() != benchmark_weights.size() || !finite_span(weights) || !finite_span(benchmark_weights)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < weights.size(); ++i) s += std::fabs(weights[i] - benchmark_weights[i]);
  return 0.5 * s;
}
inline f64 ex_ante_tracking_error(std::span<const double> weights, std::span<const double> benchmark_weights, const Matrix& cov) {
  if (weights.size() != benchmark_weights.size()) return NaN;
  Vec a(weights.size());
  for (std::size_t i = 0; i < a.size(); ++i) a[i] = weights[i] - benchmark_weights[i];
  return portfolio_volatility(a, cov);
}
inline f64 tracking_error(std::span<const double> returns, std::span<const double> benchmark_returns, f64 periods = 252.0) {
  if (returns.size() != benchmark_returns.size() || returns.size() < 2 || !std::isfinite(periods) || !(periods > 0.0)) return NaN;
  f64 m = 0.0;
  std::int64_t n = 0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (!std::isfinite(returns[i]) || !std::isfinite(benchmark_returns[i])) continue;
    m += returns[i] - benchmark_returns[i];
    ++n;
  }
  if (n < 2) return NaN;
  m /= static_cast<f64>(n);
  f64 ss = 0.0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (!std::isfinite(returns[i]) || !std::isfinite(benchmark_returns[i])) continue;
    const f64 d = returns[i] - benchmark_returns[i] - m;
    ss += d * d;
  }
  return std::sqrt(ss / static_cast<f64>(n - 1) * periods);
}
inline f64 capm_expected_return(f64 rf, f64 beta, f64 market_return) {
  if (!std::isfinite(rf) || !std::isfinite(beta) || !std::isfinite(market_return)) return NaN;
  return rf + beta * (market_return - rf);
}
inline f64 certainty_equivalent(f64 mean, f64 variance, f64 risk_aversion) {
  if (!std::isfinite(mean) || !std::isfinite(variance) || !std::isfinite(risk_aversion) || variance < 0.0) return NaN;
  return mean - 0.5 * risk_aversion * variance;
}
inline f64 optimal_risky_allocation(f64 expected_return, f64 rf, f64 volatility, f64 risk_aversion) {
  if (!std::isfinite(expected_return) || !std::isfinite(rf) || !std::isfinite(volatility) || !std::isfinite(risk_aversion) || !(volatility > 0.0) || !(risk_aversion > 0.0)) return NaN;
  return (expected_return - rf) / (risk_aversion * volatility * volatility);
}

// ---------------------------------------------------------------------------------------------------------------
// Mean-variance optimisation (closed forms)
// ---------------------------------------------------------------------------------------------------------------
inline Vec tangency_weights(std::span<const double> mean_returns, const Matrix& cov, f64 rf = 0.0) {
  using namespace detail_port;
  const std::size_t n = mean_returns.size();
  if (!sq(cov, n) || !finite_span(mean_returns) || !std::isfinite(rf)) return nanvec(n);
  Vec z(n);
  for (std::size_t i = 0; i < n; ++i) z[i] = mean_returns[i] - rf;
  Vec x = solve_checked(cov, z);
  if (x.empty()) return nanvec(n);
  f64 s = 0.0, scale = 0.0;
  for (f64 v : x) {
    s += v;
    scale += std::fabs(v);
  }
  if (!(std::fabs(s) > 1e-12 * scale)) return nanvec(n);
  for (f64& v : x) v /= s;
  return x;
}
inline f64 max_sharpe_ratio(std::span<const double> mean_returns, const Matrix& cov, f64 rf = 0.0) {
  using namespace detail_port;
  const std::size_t n = mean_returns.size();
  if (!sq(cov, n) || !finite_span(mean_returns) || !std::isfinite(rf)) return NaN;
  Vec z(n);
  for (std::size_t i = 0; i < n; ++i) z[i] = mean_returns[i] - rf;
  const Vec x = solve_checked(cov, z);
  if (x.empty()) return NaN;
  const f64 v = dot(z, x);
  return v >= 0.0 ? std::sqrt(v) : NaN;
}
namespace detail_port {
struct Frontier {
  bool ok = false;
  f64 A = NaN, B = NaN, C = NaN, D = NaN;
  Vec a1, am;  // Sigma^-1 1 and Sigma^-1 mu
};
inline Frontier frontier(std::span<const double> mu, const Matrix& cov) {
  Frontier f;
  const std::size_t n = mu.size();
  if (!sq(cov, n) || !finite_span(mu)) return f;
  const Vec ones(n, 1.0);
  f.a1 = solve_checked(cov, ones);
  f.am = solve_checked(cov, mu);
  if (f.a1.empty() || f.am.empty()) return f;
  f.A = dot(ones, f.a1);
  f.B = dot(ones, f.am);
  f.C = dot(mu, f.am);
  f.D = f.A * f.C - f.B * f.B;
  f.ok = std::fabs(f.D) > 1e-12 * std::fabs(f.A * f.C) && f.A > 0.0;
  return f;
}
}  // namespace detail_port
inline Vec efficient_frontier_weights(std::span<const double> mean_returns, const Matrix& cov, f64 target_return) {
  using namespace detail_port;
  const std::size_t n = mean_returns.size();
  const auto f = frontier(mean_returns, cov);
  if (!f.ok || !std::isfinite(target_return)) return nanvec(n);
  const f64 lam = (f.A * target_return - f.B) / f.D, gam = (f.C - f.B * target_return) / f.D;
  Vec w(n);
  for (std::size_t i = 0; i < n; ++i) w[i] = gam * f.a1[i] + lam * f.am[i];
  return w;
}
inline f64 efficient_frontier_volatility(std::span<const double> mean_returns, const Matrix& cov, f64 target_return) {
  const auto f = detail_port::frontier(mean_returns, cov);
  if (!f.ok || !std::isfinite(target_return)) return NaN;
  const f64 v = (f.A * target_return * target_return - 2.0 * f.B * target_return + f.C) / f.D;
  return v >= 0.0 ? std::sqrt(v) : NaN;
}
inline std::tuple<f64, f64> gmv_stats(std::span<const double> mean_returns, const Matrix& cov) {
  const auto f = detail_port::frontier(mean_returns, cov);
  if (!f.ok) return {NaN, NaN};
  return {f.B / f.A, std::sqrt(1.0 / f.A)};
}
inline Matrix efficient_frontier_curve(std::span<const double> mean_returns, const Matrix& cov, f64 min_return, f64 max_return, std::int64_t points = 20) {
  if (points < 2 || points > 100000) return Matrix{};
  const auto f = detail_port::frontier(mean_returns, cov);
  Matrix m(points, 2, NaN);
  if (!f.ok || !std::isfinite(min_return) || !std::isfinite(max_return)) return m;
  for (std::int64_t k = 0; k < points; ++k) {
    const f64 r = min_return + (max_return - min_return) * static_cast<f64>(k) / static_cast<f64>(points - 1);
    const f64 v = (f.A * r * r - 2.0 * f.B * r + f.C) / f.D;
    m(k, 0) = v >= 0.0 ? std::sqrt(v) : NaN;
    m(k, 1) = r;
  }
  return m;
}
inline Vec inverse_volatility_weights(std::span<const double> volatilities) {
  Vec w(volatilities.size(), NaN);
  f64 s = 0.0;
  for (f64 v : volatilities) {
    if (!std::isfinite(v) || !(v > 0.0)) return w;
    s += 1.0 / v;
  }
  for (std::size_t i = 0; i < w.size(); ++i) w[i] = 1.0 / volatilities[i] / s;
  return w;
}
inline Vec risk_budget_weights(const Matrix& cov, std::span<const double> budgets, f64 tol = 1e-12) {
  using namespace detail_port;
  const std::size_t n = budgets.size();
  if (!sq(cov, n) || !finite_span(budgets) || !(tol > 0.0)) return nanvec(n);
  f64 bs = 0.0;
  for (f64 b : budgets) {
    if (!(b > 0.0)) return nanvec(n);
    bs += b;
  }
  Vec b(n);
  for (std::size_t i = 0; i < n; ++i) b[i] = budgets[i] / bs;
  // Spinu's convex problem: minimise 0.5 y' S y - sum b_i ln y_i; the solution y / sum(y) has risk contributions proportional to b
  auto obj = [&](const Vec& y) {
    f64 v = 0.5 * dot(y, matvec(cov, y));
    for (std::size_t i = 0; i < n; ++i) v -= b[i] * std::log(y[i]);
    return v;
  };
  Vec y(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!(cov(static_cast<i64>(i), static_cast<i64>(i)) > 0.0)) return nanvec(n);
    y[i] = std::sqrt(b[i] / cov(static_cast<i64>(i), static_cast<i64>(i)));
  }
  for (int it = 0; it < 300; ++it) {
    const Vec sy = matvec(cov, y);
    Vec g(n);
    f64 gmax = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
      g[i] = sy[i] - b[i] / y[i];
      gmax = std::max(gmax, std::fabs(g[i]) * y[i]);
    }
    if (gmax < tol) {
      f64 s = 0.0;
      for (f64 v : y) s += v;
      for (f64& v : y) v /= s;
      return y;
    }
    Matrix h = cov;
    for (std::size_t i = 0; i < n; ++i) h(static_cast<i64>(i), static_cast<i64>(i)) += b[i] / (y[i] * y[i]);
    Vec ng(n);
    for (std::size_t i = 0; i < n; ++i) ng[i] = -g[i];
    const Vec d = solve_checked(h, ng);
    if (d.empty()) return nanvec(n);
    const f64 f0 = obj(y), slope = dot(g, d);
    f64 step = 1.0;
    Vec yn(n);
    for (int ls = 0; ls < 60; ++ls) {
      bool pos = true;
      for (std::size_t i = 0; i < n; ++i) {
        yn[i] = y[i] + step * d[i];
        if (!(yn[i] > 0.0)) pos = false;
      }
      if (pos && obj(yn) <= f0 + 1e-4 * step * slope + 1e-15 * std::fabs(f0)) break;
      step *= 0.5;
    }
    y = yn;
  }
  return nanvec(n);
}
inline Vec risk_parity_weights(const Matrix& cov, f64 tol = 1e-12) {
  return risk_budget_weights(cov, Vec(static_cast<std::size_t>(std::max<i64>(cov.rows, 0)), 1.0), tol);
}

// ---------------------------------------------------------------------------------------------------------------
// Risk decomposition
// ---------------------------------------------------------------------------------------------------------------
inline Vec marginal_risk_contributions(std::span<const double> weights, const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = weights.size();
  if (!sq(cov, n) || !finite_span(weights)) return nanvec(n);
  const f64 s = portfolio_volatility(weights, cov);
  Vec m = matvec(cov, weights);
  for (f64& v : m) v = s > 0.0 ? v / s : NaN;
  return m;
}
inline Vec percent_risk_contributions(std::span<const double> weights, const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = weights.size();
  if (!sq(cov, n) || !finite_span(weights)) return nanvec(n);
  const Vec sw = matvec(cov, weights);
  const f64 v = dot(weights, sw);
  Vec o(n, NaN);
  if (!(v > 0.0)) return o;
  for (std::size_t i = 0; i < n; ++i) o[i] = weights[i] * sw[i] / v;
  return o;
}
inline f64 diversification_ratio(std::span<const double> weights, const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = weights.size();
  if (!sq(cov, n) || !finite_span(weights)) return NaN;
  const f64 s = portfolio_volatility(weights, cov);
  if (!(s > 0.0)) return NaN;
  f64 wv = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const f64 d = cov(static_cast<i64>(i), static_cast<i64>(i));
    if (d < 0.0) return NaN;
    wv += std::fabs(weights[i]) * std::sqrt(d);
  }
  return wv / s;
}
inline f64 effective_number_of_bets(std::span<const double> weights, const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = weights.size();
  if (!sq(cov, n) || !finite_span(weights)) return NaN;
  const auto [lam, vec] = eig_sym(cov);
  if (lam.size() != n || bad(lam)) return NaN;
  Vec p(n, 0.0);
  f64 tot = 0.0;
  for (std::size_t k = 0; k < n; ++k) {
    f64 y = 0.0;
    for (std::size_t i = 0; i < n; ++i) y += vec(static_cast<i64>(i), static_cast<i64>(k)) * weights[i];
    p[k] = y * y * std::max(lam[k], 0.0);
    tot += p[k];
  }
  if (!(tot > 0.0)) return NaN;
  f64 h = 0.0;
  for (f64 v : p) {
    const f64 q = v / tot;
    if (q > 0.0) h -= q * std::log(q);
  }
  return std::exp(h);
}
inline f64 effective_number_of_assets(std::span<const double> weights) {
  if (weights.empty() || !detail_port::finite_span(weights)) return NaN;
  f64 s = 0.0, s2 = 0.0;
  for (f64 w : weights) {
    s += w;
    s2 += w * w;
  }
  return s2 > 0.0 ? s * s / s2 : NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Black-Litterman, covariance estimation, conversions
// ---------------------------------------------------------------------------------------------------------------
inline Vec implied_equilibrium_returns(const Matrix& cov, std::span<const double> market_weights, f64 risk_aversion = 2.5) {
  using namespace detail_port;
  const std::size_t n = market_weights.size();
  if (!sq(cov, n) || !finite_span(market_weights) || !std::isfinite(risk_aversion)) return nanvec(n);
  Vec r = matvec(cov, market_weights);
  for (f64& v : r) v *= risk_aversion;
  return r;
}
namespace detail_port {
// returns false on failure; fills Pi (prior), tS (tau Sigma), K = tS P' (PtSP' + Omega)^-1 as a n x k matrix, via solves
inline bool bl_parts(const Matrix& cov, const Matrix& p, Span qv, Span om, std::size_t n, f64 tau, Matrix& tps, Matrix& sinv_pt) {
  const std::size_t k = om.size();
  if (!sq(cov, n) || p.rows != static_cast<i64>(k) || p.cols != static_cast<i64>(n) || !finite_mat(p) || k == 0 || !(tau > 0.0) || !std::isfinite(tau)) return false;
  if (!finite_span(om) || (!qv.empty() && qv.size() != k)) return false;
  for (f64 v : om)
    if (!(v > 0.0)) return false;
  Matrix ts = cov;
  for (f64& v : ts.a) v *= tau;
  const Matrix pt = mat_transpose(p);
  const Matrix tspt = mat_mul(ts, pt);          // n x k
  Matrix s = mat_mul(p, tspt);                  // k x k
  for (std::size_t i = 0; i < k; ++i) s(static_cast<i64>(i), static_cast<i64>(i)) += om[i];
  tps = tspt;
  // solve S X = (tS P')' -> X = S^-1 P tS  (k x n); sinv_pt = X'  (n x k) is tS P' S^-1 because S and tS are symmetric
  const Matrix rhs = mat_transpose(tspt);       // k x n
  Matrix x(static_cast<i64>(k), static_cast<i64>(n), 0.0);
  for (std::size_t c = 0; c < n; ++c) {
    Vec col(k);
    for (std::size_t r = 0; r < k; ++r) col[r] = rhs(static_cast<i64>(r), static_cast<i64>(c));
    const Vec sol = solve_checked(s, col);
    if (sol.empty()) return false;
    for (std::size_t r = 0; r < k; ++r) x(static_cast<i64>(r), static_cast<i64>(c)) = sol[r];
  }
  sinv_pt = mat_transpose(x);  // n x k
  return true;
}
}  // namespace detail_port
inline Vec black_litterman_returns(const Matrix& cov, std::span<const double> market_weights, const Matrix& views_p, std::span<const double> views_q, std::span<const double> view_variances, f64 risk_aversion = 2.5, f64 tau = 0.05) {
  using namespace detail_port;
  const std::size_t n = market_weights.size();
  Matrix tps, gain;
  if (!finite_span(market_weights) || !std::isfinite(risk_aversion) || views_q.size() != view_variances.size() || !bl_parts(cov, views_p, views_q, view_variances, n, tau, tps, gain)) return nanvec(n);
  if (!finite_span(views_q)) return nanvec(n);
  Vec pi = matvec(cov, market_weights);
  for (f64& v : pi) v *= risk_aversion;
  const Vec ppi = matvec(views_p, pi);
  Vec diff(views_q.size());
  for (std::size_t i = 0; i < diff.size(); ++i) diff[i] = views_q[i] - ppi[i];
  const Vec adj = matvec(gain, diff);
  Vec mu(n);
  for (std::size_t i = 0; i < n; ++i) mu[i] = pi[i] + adj[i];
  return mu;
}
inline Matrix black_litterman_covariance(const Matrix& cov, const Matrix& views_p, std::span<const double> view_variances, f64 tau = 0.05) {
  using namespace detail_port;
  const std::size_t n = static_cast<std::size_t>(std::max<i64>(cov.rows, 0));
  Matrix tps, gain;
  if (!bl_parts(cov, views_p, Span{}, view_variances, n, tau, tps, gain)) return Matrix::nan_matrix(cov.rows, cov.cols);
  // posterior covariance = Sigma + tau Sigma - (tS P' S^-1) (P tS)
  const Matrix sub = mat_mul(gain, mat_transpose(tps));
  Matrix out = cov;
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < n; ++j) out(static_cast<i64>(i), static_cast<i64>(j)) += tau * cov(static_cast<i64>(i), static_cast<i64>(j)) - sub(static_cast<i64>(i), static_cast<i64>(j));
  return out;
}
namespace detail_port {
struct LWcc {
  bool ok = false;
  f64 shrink = NaN;
  Matrix sample, prior;
};
// Ledoit & Wolf (2004) "Honey, I shrunk the sample covariance matrix", constant-correlation target; rows with NaN are dropped
inline LWcc lw_cc(const Matrix& data) {
  LWcc r;
  const i64 n = data.cols;
  std::vector<std::size_t> rows;
  for (i64 i = 0; i < data.rows; ++i) {
    bool good = true;
    for (i64 j = 0; j < n; ++j)
      if (!std::isfinite(data(i, j))) good = false;
    if (good) rows.push_back(static_cast<std::size_t>(i));
  }
  const i64 t = static_cast<i64>(rows.size());
  if (n < 2 || t < 3) return r;
  Matrix x(t, n, 0.0);
  for (i64 j = 0; j < n; ++j) {
    f64 m = 0.0;
    for (i64 i = 0; i < t; ++i) m += data(static_cast<i64>(rows[static_cast<std::size_t>(i)]), j);
    m /= static_cast<f64>(t);
    for (i64 i = 0; i < t; ++i) x(i, j) = data(static_cast<i64>(rows[static_cast<std::size_t>(i)]), j) - m;
  }
  const f64 T = static_cast<f64>(t);
  Matrix s(n, n, 0.0), m22(n, n, 0.0), m31(n, n, 0.0);
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) {
      f64 a = 0.0, b = 0.0, c = 0.0;
      for (i64 k = 0; k < t; ++k) {
        const f64 xi = x(k, i), xj = x(k, j);
        a += xi * xj;
        b += xi * xi * xj * xj;
        c += xi * xi * xi * xj;
      }
      s(i, j) = a / T;
      m22(i, j) = b / T;
      m31(i, j) = c / T;
    }
  Vec sd(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) {
    if (!(s(i, i) > 0.0)) return r;
    sd[static_cast<std::size_t>(i)] = std::sqrt(s(i, i));
  }
  f64 rsum = 0.0;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) rsum += s(i, j) / (sd[static_cast<std::size_t>(i)] * sd[static_cast<std::size_t>(j)]);
  const f64 rbar = (rsum - static_cast<f64>(n)) / (static_cast<f64>(n) * static_cast<f64>(n - 1));
  Matrix prior(n, n, 0.0);
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) prior(i, j) = (i == j) ? s(i, i) : rbar * sd[static_cast<std::size_t>(i)] * sd[static_cast<std::size_t>(j)];
  f64 phi = 0.0, rho = 0.0, gamma = 0.0, thsum = 0.0;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) {
      const f64 phij = m22(i, j) - s(i, j) * s(i, j);
      phi += phij;
      if (i == j) {
        rho += phij;
      } else {
        const f64 theta = m31(i, j) - s(i, i) * s(i, j);
        thsum += sd[static_cast<std::size_t>(j)] / sd[static_cast<std::size_t>(i)] * theta;
      }
      const f64 d = s(i, j) - prior(i, j);
      gamma += d * d;
    }
  rho += rbar * thsum;
  if (!(gamma > 0.0)) return r;
  const f64 kappa = (phi - rho) / gamma;
  r.shrink = std::max(0.0, std::min(1.0, kappa / T));
  r.sample = s;
  r.prior = prior;
  r.ok = true;
  return r;
}
}  // namespace detail_port
inline f64 ledoit_wolf_cc_shrinkage(const Matrix& data) { return detail_port::lw_cc(data).shrink; }
inline Matrix ledoit_wolf_cc_covariance(const Matrix& data) {
  const auto r = detail_port::lw_cc(data);
  if (!r.ok) return Matrix::nan_matrix(data.cols, data.cols);
  Matrix o = r.sample;
  for (std::size_t i = 0; i < o.a.size(); ++i) o.a[i] = r.shrink * r.prior.a[i] + (1.0 - r.shrink) * r.sample.a[i];
  return o;
}
inline Matrix correlation_to_covariance(const Matrix& corr, std::span<const double> volatilities) {
  using namespace detail_port;
  const std::size_t n = volatilities.size();
  if (!sq(corr, n) || !finite_span(volatilities)) return Matrix::nan_matrix(corr.rows, corr.cols);
  Matrix o = corr;
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < n; ++j) o(static_cast<i64>(i), static_cast<i64>(j)) = corr(static_cast<i64>(i), static_cast<i64>(j)) * volatilities[i] * volatilities[j];
  return o;
}

// ---------------------------------------------------------------------------------------------------------------
// Kelly
// ---------------------------------------------------------------------------------------------------------------
inline Vec kelly_multi_asset(std::span<const double> mean_excess_returns, const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = mean_excess_returns.size();
  if (!sq(cov, n) || !finite_span(mean_excess_returns)) return nanvec(n);
  const Vec x = solve_checked(cov, mean_excess_returns);
  return x.empty() ? nanvec(n) : x;
}
inline f64 kelly_discrete(std::span<const double> probabilities, std::span<const double> returns) {
  using namespace detail_port;
  const std::size_t n = probabilities.size();
  if (n == 0 || returns.size() != n || !finite_span(probabilities) || !finite_span(returns)) return NaN;
  f64 ps = 0.0, rmin = returns[0], rmax = returns[0];
  for (std::size_t i = 0; i < n; ++i) {
    if (probabilities[i] < 0.0) return NaN;
    ps += probabilities[i];
    rmin = std::min(rmin, returns[i]);
    rmax = std::max(rmax, returns[i]);
  }
  if (!(std::fabs(ps - 1.0) < 1e-9)) return NaN;
  if (!(rmin < 0.0 && rmax > 0.0)) return NaN;  // without both gains and losses the growth rate is unbounded
  const f64 lo = -1.0 / rmax, hi = -1.0 / rmin;
  auto g = [&](f64 f) {
    f64 s = 0.0;
    for (std::size_t i = 0; i < n; ++i) s += probabilities[i] * returns[i] / (1.0 + f * returns[i]);
    return s;
  };
  const f64 eps = 1e-12 * (hi - lo);
  return brent_root(g, lo + eps, hi - eps, 1e-15, 300);
}

// ---------------------------------------------------------------------------------------------------------------
// Rebalancing
// ---------------------------------------------------------------------------------------------------------------
inline Vec drift_weights(std::span<const double> weights, std::span<const double> returns) {
  using namespace detail_port;
  if (weights.empty() || weights.size() != returns.size() || !finite_span(weights) || !finite_span(returns)) return Vec(weights.size() == returns.size() ? weights.size() : 0, NaN);
  Vec w(weights.size());
  f64 s = 0.0;
  for (std::size_t i = 0; i < w.size(); ++i) {
    w[i] = weights[i] * (1.0 + returns[i]);
    s += w[i];
  }
  for (f64& v : w) v = s != 0.0 ? v / s : NaN;
  return w;
}
inline f64 portfolio_turnover(std::span<const double> old_weights, std::span<const double> new_weights) { return active_share(new_weights, old_weights); }
inline Vec rebalance_amounts(std::span<const double> holdings, std::span<const double> target_weights) {
  using namespace detail_port;
  if (holdings.empty() || holdings.size() != target_weights.size() || !finite_span(holdings) || !finite_span(target_weights)) return Vec(holdings.size() == target_weights.size() ? holdings.size() : 0, NaN);
  f64 total = 0.0;
  for (f64 h : holdings) total += h;
  Vec o(holdings.size());
  for (std::size_t i = 0; i < o.size(); ++i) o[i] = target_weights[i] * total - holdings[i];
  return o;
}
inline std::int64_t rebalance_breaches(std::span<const double> weights, std::span<const double> target_weights, f64 band) {
  if (weights.empty() || weights.size() != target_weights.size() || !detail_port::finite_span(weights) || !detail_port::finite_span(target_weights) || !std::isfinite(band) || band < 0.0) return -1;
  std::int64_t c = 0;
  for (std::size_t i = 0; i < weights.size(); ++i)
    if (std::fabs(weights[i] - target_weights[i]) > band) ++c;
  return c;
}
inline Vec threshold_rebalance_weights(std::span<const double> weights, std::span<const double> target_weights, f64 band) {
  using namespace detail_port;
  const std::size_t n = weights.size();
  if (n == 0 || n != target_weights.size() || !finite_span(weights) || !finite_span(target_weights) || !std::isfinite(band) || band < 0.0) return Vec(n == target_weights.size() ? n : 0, NaN);
  Vec w(weights.begin(), weights.end());
  f64 hit_target = 0.0, free_now = 0.0, total = 0.0;
  std::vector<bool> hit(n, false);
  for (std::size_t i = 0; i < n; ++i) {
    total += weights[i];
    if (std::fabs(weights[i] - target_weights[i]) > band) {
      hit[i] = true;
      hit_target += target_weights[i];
    } else {
      free_now += weights[i];
    }
  }
  const f64 scale = free_now != 0.0 ? (total - hit_target) / free_now : 1.0;
  for (std::size_t i = 0; i < n; ++i) w[i] = hit[i] ? target_weights[i] : weights[i] * scale;
  return w;
}

// ---------------------------------------------------------------------------------------------------------------
// Additional allocation helpers
// ---------------------------------------------------------------------------------------------------------------
inline Vec max_diversification_weights(const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = static_cast<std::size_t>(std::max<i64>(cov.rows, 0));
  if (!sq(cov, n)) return nanvec(n);
  Vec sd(n);
  for (std::size_t i = 0; i < n; ++i) {
    const f64 d = cov(static_cast<i64>(i), static_cast<i64>(i));
    if (!(d > 0.0)) return nanvec(n);
    sd[i] = std::sqrt(d);
  }
  return tangency_weights(sd, cov, 0.0);
}
inline Vec inverse_variance_weights(const Matrix& cov) {
  using namespace detail_port;
  const std::size_t n = static_cast<std::size_t>(std::max<i64>(cov.rows, 0));
  if (!sq(cov, n)) return nanvec(n);
  Vec w(n);
  f64 s = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const f64 d = cov(static_cast<i64>(i), static_cast<i64>(i));
    if (!(d > 0.0)) return nanvec(n);
    w[i] = 1.0 / d;
    s += w[i];
  }
  for (f64& v : w) v /= s;
  return w;
}
inline Vec mean_variance_weights(std::span<const double> mean_excess_returns, const Matrix& cov, f64 risk_aversion) {
  using namespace detail_port;
  const std::size_t n = mean_excess_returns.size();
  if (!std::isfinite(risk_aversion) || !(risk_aversion > 0.0)) return nanvec(n);
  Vec w = kelly_multi_asset(mean_excess_returns, cov);
  for (f64& v : w) v /= risk_aversion;
  return w;
}
inline f64 mean_variance_utility(std::span<const double> weights, std::span<const double> mean_returns, const Matrix& cov, f64 risk_aversion) {
  const f64 r = portfolio_return(weights, mean_returns), s = portfolio_volatility(weights, cov);
  if (!std::isfinite(risk_aversion)) return NaN;
  return r - 0.5 * risk_aversion * s * s;
}
inline f64 market_implied_risk_aversion(f64 market_return, f64 rf, f64 market_volatility) {
  if (!std::isfinite(market_return) || !std::isfinite(rf) || !std::isfinite(market_volatility) || !(market_volatility > 0.0)) return NaN;
  return (market_return - rf) / (market_volatility * market_volatility);
}
inline Vec black_litterman_default_view_variances(const Matrix& cov, const Matrix& views_p, f64 tau = 0.05) {
  using namespace detail_port;
  const std::size_t n = static_cast<std::size_t>(std::max<i64>(cov.rows, 0));
  const std::size_t k = static_cast<std::size_t>(std::max<i64>(views_p.rows, 0));
  if (!sq(cov, n) || views_p.cols != static_cast<i64>(n) || k == 0 || !finite_mat(views_p) || !std::isfinite(tau) || !(tau > 0.0)) return nanvec(k);
  Vec o(k);
  for (std::size_t i = 0; i < k; ++i) {
    Vec row(n);
    for (std::size_t j = 0; j < n; ++j) row[j] = views_p(static_cast<i64>(i), static_cast<i64>(j));
    o[i] = tau * dot(row, matvec(cov, row));
  }
  return o;
}
inline Vec portfolio_returns(const Matrix& returns, std::span<const double> weights) {
  using namespace detail_port;
  if (returns.empty() || returns.cols != static_cast<i64>(weights.size()) || !finite_span(weights)) return Vec{};
  Vec o(static_cast<std::size_t>(returns.rows), NaN);
  for (i64 i = 0; i < returns.rows; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < returns.cols; ++j) s += returns(i, j) * weights[static_cast<std::size_t>(j)];
    o[static_cast<std::size_t>(i)] = s;  // NaN if any return in the row is NaN
  }
  return o;
}
inline f64 apt_expected_return(f64 rf, std::span<const double> betas, std::span<const double> factor_premia) {
  using namespace detail_port;
  if (!std::isfinite(rf) || betas.empty() || betas.size() != factor_premia.size() || !finite_span(betas) || !finite_span(factor_premia)) return NaN;
  return rf + dot(betas, factor_premia);
}

}  // namespace scrub::math::fin
