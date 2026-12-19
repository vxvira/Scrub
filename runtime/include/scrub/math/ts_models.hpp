// Time-series models and forecasting: autoregressions (Yule-Walker, Burg, OLS, order selection), ARMA / ARIMA by conditional sum of
// squares, ARMA theory (impulse response, autocorrelation, stationarity / invertibility), exponential smoothing (simple, Holt,
// damped, Holt-Winters additive / multiplicative), forecast accuracy metrics, GARCH(1,1) / RiskMetrics variance and the
// Ornstein-Uhlenbeck mean-reversion fit.
//
// Conventions (namespace scrub::math::ts, see ts_filters.hpp for the series rules)
//  * Leading and trailing NaN of an input series are ignored; a NaN inside the series gives NaN results.
//  * Coefficient vectors list the intercept (or mean) first when it is fitted, then the AR terms, then the MA terms.
//  * ARMA models: x_t - mu = sum phi_i (x_{t-i} - mu) + e_t + sum theta_j e_{t-j} (MA coefficients with a plus sign).
//    "CSS" = conditional sum of squares: the first p observations are taken as given and presample innovations are zero. The fit is
//    unconstrained (it can return a non-stationary AR or a non-invertible MA part; check with ar_is_stationary / ma_is_invertible).
//  * Exponential smoothing starts at the "simple" initial state of Hyndman & Athanasopoulos (level = first value, trend = first
//    difference, seasonals from the first cycle) and applies the recursions from the first observation on.
//  * Accuracy metrics drop pairs with a non-finite actual or forecast value.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "numerical_optimize.hpp"
#include "polynomial.hpp"
#include "ts_filters.hpp"

namespace scrub::math::ts {

namespace detail {

// solve A z = b (k x k, general) by Gaussian elimination with partial pivoting; false when singular
inline bool solve_small(std::vector<Vec> A, Vec b, Vec& z) {
  const std::size_t k = b.size();
  for (std::size_t c = 0; c < k; ++c) {
    std::size_t piv = c;
    for (std::size_t r = c + 1; r < k; ++r)
      if (std::fabs(A[r][c]) > std::fabs(A[piv][c])) piv = r;
    if (!(std::fabs(A[piv][c]) > 1e-300)) return false;
    std::swap(A[piv], A[c]);
    std::swap(b[piv], b[c]);
    for (std::size_t r = c + 1; r < k; ++r) {
      const f64 f = A[r][c] / A[c][c];
      if (f == 0.0) continue;
      for (std::size_t j = c; j < k; ++j) A[r][j] -= f * A[c][j];
      b[r] -= f * b[c];
    }
  }
  z.assign(k, 0.0);
  for (std::size_t i = k; i-- > 0;) {
    f64 s = b[i];
    for (std::size_t j = i + 1; j < k; ++j) s -= A[i][j] * z[j];
    z[i] = s / A[i][i];
  }
  return true;
}

// least-squares AR(p) with intercept on rows t = first..n-1 of v (regressors: lags 1..p); coefficient order [c, phi1..phip]
struct ArOls {
  bool ok = false;
  Vec beta, resid;
  i64 nobs = 0;
  f64 rss = NaN;
};
inline ArOls ar_ols_rows(const Vec& v, i64 p, i64 first, bool intercept) {
  ArOls r;
  const i64 n = static_cast<i64>(v.size());
  const i64 rows = n - first;
  const i64 k = p + (intercept ? 1 : 0);
  if (p < 0 || first < p || rows < k + 0 || rows < 1) return r;
  if (k == 0) {
    r.ok = true;
    r.nobs = rows;
    r.rss = 0.0;
    for (i64 t = first; t < n; ++t) {
      r.rss += v[static_cast<std::size_t>(t)] * v[static_cast<std::size_t>(t)];
      r.resid.push_back(v[static_cast<std::size_t>(t)]);
    }
    return r;
  }
  Matrix X(rows, k, 1.0);
  Vec y(static_cast<std::size_t>(rows));
  for (i64 t = first; t < n; ++t) {
    y[static_cast<std::size_t>(t - first)] = v[static_cast<std::size_t>(t)];
    for (i64 j = 1; j <= p; ++j) X(t - first, j - 1 + (intercept ? 1 : 0)) = v[static_cast<std::size_t>(t - j)];
  }
  const auto f = ::scrub::math::reg::detail::fit_ols(X, Span(y), false);
  if (!f.ok()) return r;
  r.ok = true;
  r.beta = f.beta;
  r.resid = f.resid;
  r.nobs = rows;
  r.rss = f.rss;
  return r;
}

}  // namespace detail

// ===============================================================================================================
// Autoregressions
// ===============================================================================================================
namespace detail {
struct YW {
  bool ok = false;
  Vec phi;
  f64 sigma2 = NaN;
};
inline YW yule_walker_of(Span x, i64 order, bool adjusted) {
  YW r;
  const auto s = segment(x);
  if (!s.ok || order < 1 || static_cast<i64>(s.size()) <= order) return r;
  const Vec c = centred(x, s, true);
  const Vec g = acov_of(c, order, adjusted);
  for (const f64 e : g)
    if (!fin(e)) return r;
  const auto ld = levinson(g.data(), order);
  r.phi = ld.phi_last;
  r.sigma2 = ld.sig[static_cast<std::size_t>(order)];
  r.ok = fin(r.sigma2);
  return r;
}
inline int yw_method(std::string_view m) {
  if (la::ieq(m, "mle") || la::ieq(m, "ml") || la::ieq(m, "biased")) return 0;
  if (la::ieq(m, "adjusted") || la::ieq(m, "unbiased") || la::ieq(m, "yw")) return 1;
  return -1;
}
// Burg recursion: reflection coefficients and innovation variances (statsmodels pacf_burg)
struct BurgFit {
  bool ok = false;
  Vec pacf, phi;
  f64 sigma2 = NaN;
};
inline BurgFit burg_of(Vec x, i64 p, bool demean) {
  BurgFit r;
  const i64 n = static_cast<i64>(x.size());
  if (p < 1 || p > n - 1) return r;
  if (demean) {
    const f64 m = mean_of(x);
    for (auto& e : x) e -= m;
  }
  Vec d(static_cast<std::size_t>(p + 1), 0.0), pac(static_cast<std::size_t>(p + 1), 0.0), u(x.rbegin(), x.rend()), v(x.rbegin(), x.rend());
  f64 xx = 0.0;
  for (const f64 e : x) xx += e * e;
  d[0] = 2.0 * xx;
  f64 a = 0.0, b = 0.0, c = 0.0;
  for (i64 t = 0; t + 1 < n; ++t) {
    a += u[static_cast<std::size_t>(t)] * u[static_cast<std::size_t>(t)];
    b += v[static_cast<std::size_t>(t + 1)] * v[static_cast<std::size_t>(t + 1)];
    c += v[static_cast<std::size_t>(t + 1)] * u[static_cast<std::size_t>(t)];
  }
  d[1] = a + b;
  if (!(d[1] > 0.0)) return r;
  pac[1] = 2.0 / d[1] * c;
  Vec lu(static_cast<std::size_t>(n)), lv(static_cast<std::size_t>(n));
  for (i64 i = 1; i < p; ++i) {
    lu = u;
    lv = v;
    for (i64 t = 1; t < n; ++t) {
      u[static_cast<std::size_t>(t)] = lu[static_cast<std::size_t>(t - 1)] - pac[static_cast<std::size_t>(i)] * lv[static_cast<std::size_t>(t)];
      v[static_cast<std::size_t>(t)] = lv[static_cast<std::size_t>(t)] - pac[static_cast<std::size_t>(i)] * lu[static_cast<std::size_t>(t - 1)];
    }
    d[static_cast<std::size_t>(i + 1)] = (1.0 - pac[static_cast<std::size_t>(i)] * pac[static_cast<std::size_t>(i)]) * d[static_cast<std::size_t>(i)] -
                                         v[static_cast<std::size_t>(i)] * v[static_cast<std::size_t>(i)] - u[static_cast<std::size_t>(n - 1)] * u[static_cast<std::size_t>(n - 1)];
    if (!(d[static_cast<std::size_t>(i + 1)] > 0.0)) return r;
    f64 dot = 0.0;
    for (i64 t = i + 1; t < n; ++t) dot += v[static_cast<std::size_t>(t)] * u[static_cast<std::size_t>(t - 1)];
    pac[static_cast<std::size_t>(i + 1)] = 2.0 / d[static_cast<std::size_t>(i + 1)] * dot;
  }
  r.sigma2 = (1.0 - pac[static_cast<std::size_t>(p)] * pac[static_cast<std::size_t>(p)]) * d[static_cast<std::size_t>(p)] / (2.0 * static_cast<f64>(n - p));
  pac[0] = 1.0;
  r.pacf = pac;
  // step-up from reflection coefficients to AR coefficients
  Vec ar(pac.begin() + 1, pac.end());
  for (i64 i = 1; i < p; ++i) {
    Vec prev(ar.begin(), ar.begin() + i);
    for (i64 j = 0; j < i; ++j) ar[static_cast<std::size_t>(j)] = prev[static_cast<std::size_t>(j)] - ar[static_cast<std::size_t>(i)] * prev[static_cast<std::size_t>(i - 1 - j)];
  }
  r.phi = ar;
  r.ok = true;
  return r;
}
}  // namespace detail

// AR(p) coefficients from the Yule-Walker equations of the demeaned series; method "mle" (divisor n) or "adjusted" (n - k)
inline Vec ar_yule_walker(Span x, i64 order, std::string_view method = "mle") {
  if (order < 1) return Vec{};
  const int m = detail::yw_method(method);
  if (m < 0) return detail::nans(order);
  const auto r = detail::yule_walker_of(x, order, m == 1);
  return r.ok ? r.phi : detail::nans(order);
}
// innovation variance of that Yule-Walker fit: gamma(0) - phi' gamma(1..p)
inline f64 ar_yule_walker_sigma2(Span x, i64 order, std::string_view method = "mle") {
  const int m = detail::yw_method(method);
  if (order < 1 || m < 0) return NaN;
  return detail::yule_walker_of(x, order, m == 1).sigma2;
}
// Burg's maximum-entropy AR(p) estimates (reflection coefficients from forward and backward prediction errors)
inline Vec ar_burg(Span x, i64 order, bool demean = true) {
  if (order < 1) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(order);
  const auto r = detail::burg_of(detail::seg_vec(x, s), order, demean);
  return r.ok ? r.phi : detail::nans(order);
}
inline f64 ar_burg_sigma2(Span x, i64 order, bool demean = true) {
  const auto s = detail::segment(x);
  if (order < 1 || !s.ok) return NaN;
  return detail::burg_of(detail::seg_vec(x, s), order, demean).sigma2;
}
// AR(p) by conditional least squares: regress x_t on a constant and x_{t-1..t-p}; returns [intercept, phi_1..phi_p]
// (just the phi's when intercept = false)
inline Vec ar_ols(Span x, i64 order, bool intercept = true) {
  if (order < 0) return Vec{};
  const i64 k = order + (intercept ? 1 : 0);
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(k);
  const auto f = detail::ar_ols_rows(detail::seg_vec(x, s), order, order, intercept);
  return f.ok ? f.beta : detail::nans(k);
}
// residual variance of that fit, RSS / (n - p) (maximum-likelihood divisor)
inline f64 ar_ols_sigma2(Span x, i64 order, bool intercept = true) {
  const auto s = detail::segment(x);
  if (order < 0 || !s.ok) return NaN;
  const auto f = detail::ar_ols_rows(detail::seg_vec(x, s), order, order, intercept);
  return f.ok ? f.rss / static_cast<f64>(f.nobs) : NaN;
}
// information criterion of the AR(0..max_order) models fitted by least squares on the common sample t = max_order..n-1:
// aic = -2 logL + 2 k, bic = -2 logL + k ln N, hqic = -2 logL + 2 k ln(ln N) with k = order + 1 (constant) and the Gaussian logL at
// sigma2 = RSS / N (statsmodels ar_select_order). Entry j belongs to the AR(j) model.
inline Vec ar_information_criteria(Span x, i64 max_order, std::string_view criterion = "aic") {
  if (max_order < 0) return Vec{};
  int kind;
  if (detail::la::ieq(criterion, "aic")) kind = 0;
  else if (detail::la::ieq(criterion, "bic") || detail::la::ieq(criterion, "sic")) kind = 1;
  else if (detail::la::ieq(criterion, "hqic")) kind = 2;
  else return detail::nans(max_order + 1);
  const auto s = detail::segment(x);
  Vec out = detail::nans(max_order + 1);
  if (!s.ok) return out;
  const Vec v = detail::seg_vec(x, s);
  for (i64 p = 0; p <= max_order; ++p) {
    const auto f = detail::ar_ols_rows(v, p, max_order, true);
    f64 yy = 0.0;
    for (i64 t = max_order; t < static_cast<i64>(v.size()); ++t) yy += v[static_cast<std::size_t>(t)] * v[static_cast<std::size_t>(t)];
    if (!f.ok || !(f.rss > 1e-26 * yy)) continue;  // an exact fit (constant series, noise-free AR) has no finite likelihood
    const f64 nn = static_cast<f64>(f.nobs), k = static_cast<f64>(p + 1);
    const f64 m2ll = nn * (std::log(f.rss / nn) + std::log(2.0 * 3.14159265358979323846) + 1.0);  // -2 log-likelihood at sigma2 = RSS / N
    out[static_cast<std::size_t>(p)] = kind == 0 ? m2ll + 2.0 * k : kind == 1 ? m2ll + k * std::log(nn) : m2ll + 2.0 * k * std::log(std::log(nn));
  }
  return out;
}
// the AR order (0..max_order) with the smallest information criterion; NaN if none can be computed
inline f64 ar_order_select(Span x, i64 max_order, std::string_view criterion = "aic") {
  const Vec ic = ar_information_criteria(x, max_order, criterion);
  f64 best = Inf;
  f64 arg = NaN;
  for (std::size_t i = 0; i < ic.size(); ++i)
    if (detail::fin(ic[i]) && ic[i] < best) {
      best = ic[i];
      arg = static_cast<f64>(i);
    }
  return arg;
}
// h-step forecasts x_{n+h} = c + sum phi_i x_{n+h-i} from the end of the series (earlier forecasts feed later ones)
inline Vec ar_forecast(Span x, Span phi, f64 intercept, i64 steps) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(x);
  const i64 p = static_cast<i64>(phi.size());
  if (!s.ok || static_cast<i64>(s.size()) < p || !detail::fin(intercept)) return detail::nans(steps);
  for (const f64 e : phi)
    if (!detail::fin(e)) return detail::nans(steps);
  Vec h = detail::seg_vec(x, s), out;
  for (i64 k = 0; k < steps; ++k) {
    f64 v = intercept;
    for (i64 i = 1; i <= p; ++i) v += phi[static_cast<std::size_t>(i - 1)] * h[h.size() - static_cast<std::size_t>(i)];
    h.push_back(v);
    out.push_back(v);
  }
  return out;
}
// one-step residuals x_t - c - sum phi_i x_{t-i}; NaN for the first p rows of the series
inline Vec ar_residuals(Span x, Span phi, f64 intercept = 0.0) {
  const i64 n = static_cast<i64>(x.size()), p = static_cast<i64>(phi.size());
  Vec out = detail::nans(n);
  const auto s = detail::segment(x);
  if (!s.ok || !detail::fin(intercept)) return out;
  for (const f64 e : phi)
    if (!detail::fin(e)) return out;
  const Vec v = detail::seg_vec(x, s);
  for (i64 t = p; t < static_cast<i64>(v.size()); ++t) {
    f64 r = v[static_cast<std::size_t>(t)] - intercept;
    for (i64 i = 1; i <= p; ++i) r -= phi[static_cast<std::size_t>(i - 1)] * v[static_cast<std::size_t>(t - i)];
    out[s.lo + static_cast<std::size_t>(t)] = r;
  }
  return out;
}

// ===============================================================================================================
// ARMA theory
// ===============================================================================================================
namespace detail {
// all roots of coeffs (highest degree first) strictly inside the unit circle? (coefficient list trimmed of exact zeros at the front)
inline bool roots_inside(std::vector<f64> poly) {
  while (!poly.empty() && poly.front() == 0.0) poly.erase(poly.begin());
  if (poly.size() <= 1) return true;
  const auto [re, im] = ::scrub::math::polyroots(Span(poly));
  if (re.size() + 1 != poly.size()) return false;
  for (std::size_t i = 0; i < re.size(); ++i)
    if (!(std::hypot(re[i], im[i]) < 1.0)) return false;
  return true;
}
}  // namespace detail

// Is the AR part stationary (all roots of 1 - phi_1 z - ... - phi_p z^p outside the unit circle)? Non-finite coefficients: false.
inline bool ar_is_stationary(Span phi) {
  std::vector<f64> poly{1.0};
  for (const f64 e : phi) {
    if (!detail::fin(e)) return false;
    poly.push_back(-e);
  }
  return detail::roots_inside(poly);  // z^p - phi_1 z^(p-1) - ... has its roots inside iff the AR polynomial's lie outside
}
// Is the MA part invertible (all roots of 1 + theta_1 z + ... + theta_q z^q outside the unit circle)?
inline bool ma_is_invertible(Span theta) {
  std::vector<f64> poly{1.0};
  for (const f64 e : theta) {
    if (!detail::fin(e)) return false;
    poly.push_back(e);
  }
  return detail::roots_inside(poly);
}
// psi_0..psi_{n-1}: coefficients of the MA(infinity) representation of the ARMA process, psi_0 = 1
inline Vec arma_impulse_response(Span phi, Span theta, i64 n) {
  if (n < 1) return Vec{};
  Vec psi(static_cast<std::size_t>(n), 0.0);
  psi[0] = 1.0;
  const i64 p = static_cast<i64>(phi.size()), q = static_cast<i64>(theta.size());
  for (i64 j = 1; j < n; ++j) {
    f64 v = j <= q ? theta[static_cast<std::size_t>(j - 1)] : 0.0;
    for (i64 i = 1; i <= std::min(j, p); ++i) v += phi[static_cast<std::size_t>(i - 1)] * psi[static_cast<std::size_t>(j - i)];
    psi[static_cast<std::size_t>(j)] = v;
  }
  return psi;
}
// theoretical autocorrelations at lags 0..nlags of a stationary ARMA process (sum of psi weights; NaN if not stationary or the
// weights do not decay within 100000 terms)
inline Vec arma_acf(Span phi, Span theta, i64 nlags) {
  if (nlags < 0) return Vec{};
  if (!ar_is_stationary(phi)) return detail::nans(nlags + 1);
  for (const f64 e : theta)
    if (!detail::fin(e)) return detail::nans(nlags + 1);
  const i64 p = static_cast<i64>(phi.size()), q = static_cast<i64>(theta.size());
  Vec psi{1.0};
  i64 quiet = 0;
  const i64 cap = 100000;
  while (static_cast<i64>(psi.size()) < cap) {
    const i64 j = static_cast<i64>(psi.size());
    f64 v = j <= q ? theta[static_cast<std::size_t>(j - 1)] : 0.0;
    for (i64 i = 1; i <= std::min(j, p); ++i) v += phi[static_cast<std::size_t>(i - 1)] * psi[static_cast<std::size_t>(j - i)];
    psi.push_back(v);
    quiet = std::fabs(v) < 1e-18 ? quiet + 1 : 0;
    if (quiet >= std::max<i64>(p, 1) + 1 && j > q + nlags) break;
  }
  if (static_cast<i64>(psi.size()) >= cap) return detail::nans(nlags + 1);
  Vec g(static_cast<std::size_t>(nlags + 1), 0.0);
  for (i64 k = 0; k <= nlags; ++k) {
    f64 s = 0.0;
    for (std::size_t j = 0; j + static_cast<std::size_t>(k) < psi.size(); ++j) s += psi[j] * psi[j + static_cast<std::size_t>(k)];
    g[static_cast<std::size_t>(k)] = s;
  }
  const f64 g0 = g[0];
  for (auto& v : g) v /= g0;
  return g;
}

// ===============================================================================================================
// ARMA / ARIMA by conditional sum of squares
// ===============================================================================================================
namespace detail {

// innovations of the demeaned series given phi, theta; entries before index p are 0 (conditioning)
inline Vec css_innovations(const Vec& y, f64 mu, const Vec& phi, const Vec& theta) {
  const i64 n = static_cast<i64>(y.size()), p = static_cast<i64>(phi.size()), q = static_cast<i64>(theta.size());
  Vec e(static_cast<std::size_t>(n), 0.0);
  for (i64 t = p; t < n; ++t) {
    f64 v = y[static_cast<std::size_t>(t)] - mu;
    for (i64 i = 1; i <= p; ++i) v -= phi[static_cast<std::size_t>(i - 1)] * (y[static_cast<std::size_t>(t - i)] - mu);
    for (i64 j = 1; j <= q && j <= t; ++j) v -= theta[static_cast<std::size_t>(j - 1)] * e[static_cast<std::size_t>(t - j)];
    e[static_cast<std::size_t>(t)] = v;
  }
  return e;
}

struct CssFit {
  bool ok = false;
  Vec par;  // [mu?, phi..., theta...]
  f64 sse = NaN;
  i64 nres = 0;
};

inline f64 css_sse(const Vec& y, bool mean, i64 p, i64 q, const Vec& par, Vec* resid = nullptr) {
  const f64 mu = mean ? par[0] : 0.0;
  const std::size_t o = mean ? 1 : 0;
  Vec phi(par.begin() + static_cast<std::ptrdiff_t>(o), par.begin() + static_cast<std::ptrdiff_t>(o + static_cast<std::size_t>(p)));
  Vec theta(par.begin() + static_cast<std::ptrdiff_t>(o + static_cast<std::size_t>(p)), par.begin() + static_cast<std::ptrdiff_t>(o + static_cast<std::size_t>(p + q)));
  const Vec e = css_innovations(y, mu, phi, theta);
  f64 s = 0.0;
  for (i64 t = p; t < static_cast<i64>(y.size()); ++t) s += e[static_cast<std::size_t>(t)] * e[static_cast<std::size_t>(t)];
  if (resid) *resid = e;
  return s;
}

// Levenberg-Marquardt on the CSS residuals with an analytic Jacobian, finished by undamped Gauss-Newton steps
inline CssFit css_fit(const Vec& y, i64 p, i64 q, bool mean) {
  CssFit r;
  const i64 n = static_cast<i64>(y.size());
  const i64 k = (mean ? 1 : 0) + p + q;
  const i64 m = n - p;
  if (p < 0 || q < 0 || p > 50 || q > 50 || k < 1 || m < k + 1) return r;
  Vec par(static_cast<std::size_t>(k), 0.0);
  std::size_t o = 0;
  if (mean) par[o++] = mean_of(y);
  if (p > 0) {
    const f64 mu0 = mean ? par[0] : 0.0;
    Vec yc(y);
    for (auto& e : yc) e -= mu0;
    const Vec g = acov_of(yc, p, false);
    bool okg = true;
    for (const f64 e : g) okg = okg && fin(e);
    if (okg && g[0] > 0.0) {
      const auto ld = levinson(g.data(), p);
      for (i64 i = 0; i < p; ++i) par[o + static_cast<std::size_t>(i)] = fin(ld.phi_last[static_cast<std::size_t>(i)]) ? ld.phi_last[static_cast<std::size_t>(i)] : 0.0;
    }
  }
  auto residuals = [&](const Vec& pp, Vec& out) {
    const f64 mu = mean ? pp[0] : 0.0;
    const std::size_t oo = mean ? 1 : 0;
    const Vec phi(pp.begin() + static_cast<std::ptrdiff_t>(oo), pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p)));
    const Vec th(pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p)), pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p + q)));
    const Vec e = css_innovations(y, mu, phi, th);
    out.assign(e.begin() + p, e.end());
    f64 s = 0.0;
    for (const f64 v : out) s += v * v;
    return s;
  };
  Vec res;
  f64 sse = residuals(par, res);
  if (!fin(sse)) return r;
  // normal equations A d = g (Gauss-Newton) at `pp` with residuals `rr`; the Jacobian of the residuals e_t (t >= p) is analytic:
  // its derivatives obey the same recursion as e_t itself
  auto normal_eq = [&](const Vec& pp, const Vec& rr, std::vector<Vec>& AA, Vec& gg) {
    // analytic Jacobian of the residuals e_t (t >= p): the derivatives obey the same recursion as e_t itself
    std::vector<Vec> J(static_cast<std::size_t>(k), Vec(static_cast<std::size_t>(m), 0.0));
    {
      const f64 mu = mean ? pp[0] : 0.0;
      const std::size_t oo = mean ? 1 : 0;
      const Vec phi(pp.begin() + static_cast<std::ptrdiff_t>(oo), pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p)));
      const Vec th(pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p)), pp.begin() + static_cast<std::ptrdiff_t>(oo + static_cast<std::size_t>(p + q)));
      const Vec e = css_innovations(y, mu, phi, th);
      f64 sphi = 0.0;
      for (const f64 v : phi) sphi += v;
      std::vector<Vec> D(static_cast<std::size_t>(k), Vec(static_cast<std::size_t>(n), 0.0));  // D[j][t] = d e_t / d par_j
      for (i64 t = p; t < n; ++t) {
        for (i64 j = 0; j < k; ++j) {
          f64 d = 0.0;
          if (mean && j == 0) d = -(1.0 - sphi);
          else if (j >= static_cast<i64>(oo) && j < static_cast<i64>(oo) + p) d = -(y[static_cast<std::size_t>(t - (j - static_cast<i64>(oo)) - 1)] - mu);
          else if (j >= static_cast<i64>(oo) + p) {
            const i64 lag = j - static_cast<i64>(oo) - p + 1;
            if (t - lag >= 0) d = -e[static_cast<std::size_t>(t - lag)];
          }
          for (i64 l = 1; l <= q && l <= t; ++l) d -= th[static_cast<std::size_t>(l - 1)] * D[static_cast<std::size_t>(j)][static_cast<std::size_t>(t - l)];
          D[static_cast<std::size_t>(j)][static_cast<std::size_t>(t)] = d;
          J[static_cast<std::size_t>(j)][static_cast<std::size_t>(t - p)] = d;
        }
      }
    }
    AA.assign(static_cast<std::size_t>(k), Vec(static_cast<std::size_t>(k), 0.0));
    gg.assign(static_cast<std::size_t>(k), 0.0);
    for (i64 a = 0; a < k; ++a) {
      for (i64 b = a; b < k; ++b) {
        f64 s = 0.0;
        for (i64 t = 0; t < m; ++t) s += J[static_cast<std::size_t>(a)][static_cast<std::size_t>(t)] * J[static_cast<std::size_t>(b)][static_cast<std::size_t>(t)];
        AA[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)] = AA[static_cast<std::size_t>(b)][static_cast<std::size_t>(a)] = s;
      }
      f64 s = 0.0;
      for (i64 t = 0; t < m; ++t) s += J[static_cast<std::size_t>(a)][static_cast<std::size_t>(t)] * rr[static_cast<std::size_t>(t)];
      gg[static_cast<std::size_t>(a)] = -s;
    }
  };
  f64 lam = 1e-3;
  bool converged = false;
  std::vector<Vec> A;
  Vec g;
  for (int it = 0; it < 300; ++it) {
    normal_eq(par, res, A, g);
    bool improved = false;
    for (int tries = 0; tries < 40; ++tries) {
      auto B = A;
      for (i64 a = 0; a < k; ++a) B[static_cast<std::size_t>(a)][static_cast<std::size_t>(a)] += lam * (A[static_cast<std::size_t>(a)][static_cast<std::size_t>(a)] + 1e-12);
      Vec d;
      if (!solve_small(B, g, d)) {
        lam *= 10.0;
        continue;
      }
      Vec cand = par;
      f64 dmax = 0.0;
      for (i64 a = 0; a < k; ++a) {
        cand[static_cast<std::size_t>(a)] += d[static_cast<std::size_t>(a)];
        dmax = std::max(dmax, std::fabs(d[static_cast<std::size_t>(a)]) / (1.0 + std::fabs(par[static_cast<std::size_t>(a)])));
      }
      Vec rc;
      const f64 sc = residuals(cand, rc);
      if (fin(sc) && sc <= sse) {
        const f64 drop = sse - sc;
        par = cand;
        res = rc;
        sse = sc;
        lam = std::max(lam / 10.0, 1e-12);
        improved = true;
        if (dmax < 1e-11 || drop <= 1e-15 * sse) converged = true;
        break;
      }
      lam *= 10.0;
      if (lam > 1e14) break;
    }
    if (!improved) {
      converged = true;  // no step lowers the objective: at a (local) minimum to working precision
      break;
    }
    if (converged) break;
  }
  if (!converged) return r;
  // Gauss-Newton polish: accepting steps only when the sum of squares drops stops short of the accuracy the gradient allows
  // (the objective is flat to rounding near the minimum), so take undamped steps while they keep shrinking
  {
    Vec bp = par;
    f64 bsse = sse, prev = Inf;
    for (int it = 0; it < 200; ++it) {
      normal_eq(par, res, A, g);
      Vec d;
      if (!solve_small(A, g, d)) break;
      Vec cand = par;
      f64 dmax = 0.0;
      for (i64 a = 0; a < k; ++a) {
        cand[static_cast<std::size_t>(a)] += d[static_cast<std::size_t>(a)];
        dmax = std::max(dmax, std::fabs(d[static_cast<std::size_t>(a)]) / (1.0 + std::fabs(par[static_cast<std::size_t>(a)])));
      }
      Vec rc;
      const f64 sc = residuals(cand, rc);
      if (!fin(sc) || sc > bsse * (1.0 + 1e-10) || dmax > 0.999 * prev) break;
      par = cand;
      res = rc;
      prev = dmax;
      if (sc <= bsse * (1.0 + 1e-13)) {
        bp = cand;
        bsse = std::min(bsse, sc);
      }
      if (dmax < 1e-14) break;
    }
    par = bp;
    sse = bsse;
  }
  r.ok = true;
  r.par = par;
  r.sse = sse;
  r.nres = m;
  return r;
}

}  // namespace detail

// innovations of the ARMA model for the observed series (conditioning on the first p values); NaN for the first p rows
inline Vec arma_css_residuals(Span x, Span phi, Span theta, f64 mean = 0.0) {
  const i64 n = static_cast<i64>(x.size()), p = static_cast<i64>(phi.size());
  Vec out = detail::nans(n);
  const auto s = detail::segment(x);
  if (!s.ok || !detail::fin(mean)) return out;
  for (const f64 e : phi) if (!detail::fin(e)) return out;
  for (const f64 e : theta) if (!detail::fin(e)) return out;
  const Vec y = detail::seg_vec(x, s);
  const Vec e = detail::css_innovations(y, mean, Vec(phi.begin(), phi.end()), Vec(theta.begin(), theta.end()));
  for (i64 t = p; t < static_cast<i64>(y.size()); ++t) out[s.lo + static_cast<std::size_t>(t)] = e[static_cast<std::size_t>(t)];
  return out;
}
// ARMA(p, q) fitted by minimising the conditional sum of squares (Levenberg-Marquardt, Yule-Walker start): [mean, phi_1..phi_p,
// theta_1..theta_q] (no mean entry when include_mean = false). NaN when the series is too short or the search does not settle.
inline Vec arma_css_fit(Span x, i64 p, i64 q, bool include_mean = true) {
  if (p < 0 || q < 0) return Vec{};
  const i64 k = (include_mean ? 1 : 0) + p + q;
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(k);
  const auto f = detail::css_fit(detail::seg_vec(x, s), p, q, include_mean);
  return f.ok ? f.par : detail::nans(k);
}
// innovation variance of that fit: CSS / (n - p)
inline f64 arma_css_sigma2(Span x, i64 p, i64 q, bool include_mean = true) {
  const auto s = detail::segment(x);
  if (p < 0 || q < 0 || !s.ok) return NaN;
  const auto f = detail::css_fit(detail::seg_vec(x, s), p, q, include_mean);
  return f.ok ? f.sse / static_cast<f64>(f.nres) : NaN;
}
// forecasts x_{n+1..n+steps} of an ARMA model with the given parameters: past innovations from the CSS filter, future ones zero
inline Vec arma_forecast(Span x, Span phi, Span theta, f64 mean, i64 steps) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(x);
  const i64 p = static_cast<i64>(phi.size()), q = static_cast<i64>(theta.size());
  if (!s.ok || static_cast<i64>(s.size()) < std::max<i64>(p, 1) || !detail::fin(mean)) return detail::nans(steps);
  for (const f64 e : phi) if (!detail::fin(e)) return detail::nans(steps);
  for (const f64 e : theta) if (!detail::fin(e)) return detail::nans(steps);
  Vec y = detail::seg_vec(x, s);
  Vec e = detail::css_innovations(y, mean, Vec(phi.begin(), phi.end()), Vec(theta.begin(), theta.end()));
  Vec out;
  for (i64 h = 0; h < steps; ++h) {
    const i64 t = static_cast<i64>(y.size());
    f64 v = mean;
    for (i64 i = 1; i <= p; ++i) v += phi[static_cast<std::size_t>(i - 1)] * (y[static_cast<std::size_t>(t - i)] - mean);
    for (i64 j = 1; j <= q; ++j)
      if (t - j >= 0) v += theta[static_cast<std::size_t>(j - 1)] * e[static_cast<std::size_t>(t - j)];
    y.push_back(v);
    e.push_back(0.0);
    out.push_back(v);
  }
  return out;
}
// ARIMA(p, d, q): difference the series d times and fit the ARMA part by CSS; the mean is that of the differenced series (drift)
inline Vec arima_css_fit(Span x, i64 p, i64 d, i64 q, bool include_mean = true) {
  if (p < 0 || q < 0 || d < 0) return Vec{};
  const i64 k = (include_mean ? 1 : 0) + p + q;
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(k);
  Vec w = detail::seg_vec(x, s);
  for (i64 i = 0; i < d; ++i) {
    if (w.size() < 2) return detail::nans(k);
    Vec nw(w.size() - 1);
    for (std::size_t t = 1; t < w.size(); ++t) nw[t - 1] = w[t] - w[t - 1];
    w = std::move(nw);
  }
  const auto f = detail::css_fit(w, p, q, include_mean);
  return f.ok ? f.par : detail::nans(k);
}
// forecasts of the levels: fit ARIMA(p, d, q) by CSS, forecast the d-times differenced series and integrate back
inline Vec arima_css_forecast(Span x, i64 p, i64 d, i64 q, i64 steps, bool include_mean = true) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(x);
  if (p < 0 || q < 0 || d < 0 || !s.ok) return detail::nans(steps);
  const Vec lev = detail::seg_vec(x, s);
  std::vector<f64> last(static_cast<std::size_t>(d));  // last value of each differencing stage 0..d-1
  Vec w = lev;
  for (i64 i = 0; i < d; ++i) {
    if (w.size() < 2) return detail::nans(steps);
    last[static_cast<std::size_t>(i)] = w.back();
    Vec nw(w.size() - 1);
    for (std::size_t t = 1; t < w.size(); ++t) nw[t - 1] = w[t] - w[t - 1];
    w = std::move(nw);
  }
  const auto f = detail::css_fit(w, p, q, include_mean);
  if (!f.ok) return detail::nans(steps);
  const std::size_t o = include_mean ? 1 : 0;
  const f64 mu = include_mean ? f.par[0] : 0.0;
  const Vec phi(f.par.begin() + static_cast<std::ptrdiff_t>(o), f.par.begin() + static_cast<std::ptrdiff_t>(o + static_cast<std::size_t>(p)));
  const Vec th(f.par.begin() + static_cast<std::ptrdiff_t>(o + static_cast<std::size_t>(p)), f.par.end());
  const Vec wf = arma_forecast(Span(w), Span(phi), Span(th), mu, steps);
  Vec out;
  for (i64 h = 0; h < steps; ++h) {
    f64 cur = wf[static_cast<std::size_t>(h)];
    for (i64 i = d - 1; i >= 0; --i) {
      cur += last[static_cast<std::size_t>(i)];
      last[static_cast<std::size_t>(i)] = cur;
    }
    out.push_back(cur);
  }
  return out;
}

// ===============================================================================================================
// Exponential smoothing
// ===============================================================================================================
namespace detail {

struct Ets {
  bool ok = false;
  Vec level, trend, season, fitted;  // level / trend / seasonal factor (of the cycle position just observed) after each observation
  f64 sse = NaN;
  f64 lN = NaN, bN = 0.0;       // final level / trend
  std::vector<f64> ring;        // seasonal ring after the last row: slot t mod m holds the estimate for the next occurrence
  i64 n = 0, m = 1;
};

// trend: 0 none, 1 additive (damping phi); season: 0 none, 1 additive, 2 multiplicative with period m
inline Ets ets_run(const Vec& y, int trend, int season, i64 m, f64 alpha, f64 beta, f64 gamma, f64 phi) {
  Ets r;
  const i64 n = static_cast<i64>(y.size());
  r.n = n;
  r.m = season ? m : 1;
  if (!(alpha >= 0.0 && alpha <= 1.0) || (trend && !(beta >= 0.0 && beta <= 1.0)) || (season && !(gamma >= 0.0 && gamma <= 1.0)) || !(phi > 0.0 && phi <= 1.0))
    return r;
  if (n < 2 || (season && (m < 2 || n < 2 * m))) return r;
  if (season == 2)
    for (const f64 v : y)
      if (!(v > 0.0)) return r;
  f64 l, b = 0.0;
  std::vector<f64> ring;
  if (!season) {
    l = y[0];
    if (trend) b = y[1] - y[0];
  } else {
    l = 0.0;
    for (i64 t = 0; t < m; ++t) l += y[static_cast<std::size_t>(t)];
    l /= static_cast<f64>(m);
    if (trend) {
      f64 s = 0.0;
      for (i64 t = 0; t < m; ++t) s += y[static_cast<std::size_t>(t + m)] - y[static_cast<std::size_t>(t)];
      b = s / static_cast<f64>(m) / static_cast<f64>(m);
    }
    ring.resize(static_cast<std::size_t>(m));
    for (i64 t = 0; t < m; ++t) ring[static_cast<std::size_t>(t)] = season == 1 ? y[static_cast<std::size_t>(t)] - l : y[static_cast<std::size_t>(t)] / l;
  }
  r.level.assign(static_cast<std::size_t>(n), 0.0);
  r.trend.assign(static_cast<std::size_t>(n), 0.0);
  r.season.assign(static_cast<std::size_t>(n), season == 2 ? 1.0 : 0.0);
  r.fitted.assign(static_cast<std::size_t>(n), 0.0);
  f64 sse = 0.0;
  for (i64 t = 0; t < n; ++t) {
    const f64 yt = y[static_cast<std::size_t>(t)];
    const f64 base = l + (trend ? phi * b : 0.0);
    f64 st = 0.0;
    if (season) st = ring[static_cast<std::size_t>(t % m)];
    const f64 fit = season == 0 ? base : season == 1 ? base + st : base * st;
    const f64 e = yt - fit;
    sse += e * e;
    const f64 ln = season == 0 ? alpha * yt + (1.0 - alpha) * base : season == 1 ? alpha * (yt - st) + (1.0 - alpha) * base : alpha * (yt / st) + (1.0 - alpha) * base;
    const f64 bn = trend ? beta * (ln - l) + (1.0 - beta) * phi * b : 0.0;
    if (season) ring[static_cast<std::size_t>(t % m)] = season == 1 ? gamma * (yt - base) + (1.0 - gamma) * st : gamma * (yt / base) + (1.0 - gamma) * st;
    r.fitted[static_cast<std::size_t>(t)] = fit;
    l = ln;
    b = bn;
    r.level[static_cast<std::size_t>(t)] = l;
    r.trend[static_cast<std::size_t>(t)] = b;
    if (season) r.season[static_cast<std::size_t>(t)] = ring[static_cast<std::size_t>(t % m)];
  }
  r.sse = sse;
  r.lN = l;
  r.bN = b;
  r.ring = ring;
  r.ok = fin(sse);
  return r;
}

inline f64 ets_forecast_at(const Ets& e, int trend, int season, f64 phi, i64 h) {
  f64 base = e.lN;
  if (trend) {
    f64 pw = 1.0, sum = 0.0;
    for (i64 i = 1; i <= h; ++i) {
      pw *= phi;
      sum += pw;
    }
    base += sum * e.bN;
  }
  if (!season) return base;
  const f64 st = e.ring[static_cast<std::size_t>((e.n - 1 + h) % e.m)];
  return season == 1 ? base + st : base * st;
}
inline f64 logistic(f64 u) { return 1.0 / (1.0 + std::exp(-u)); }

// minimise the one-step SSE over the smoothing parameters (logistic transform) with Nelder-Mead restarts
struct EtsFit {
  bool ok = false;
  f64 alpha = NaN, beta = NaN, gamma = NaN, phi = 1.0, sse = NaN;
};
inline EtsFit ets_fit(const Vec& y, int trend, int season, i64 m, bool damped) {
  EtsFit r;
  const int dim = 1 + (trend ? 1 : 0) + (season ? 1 : 0) + (damped ? 1 : 0);
  auto unpack = [&](const Vec& u, f64& a, f64& b, f64& g, f64& ph) {
    std::size_t i = 0;
    a = 1e-6 + (1.0 - 2e-6) * logistic(u[i++]);
    b = trend ? 1e-6 + (1.0 - 2e-6) * logistic(u[i++]) : 0.0;
    g = season ? 1e-6 + (1.0 - 2e-6) * logistic(u[i++]) : 0.0;
    ph = damped ? 0.8 + 0.1999 * logistic(u[i++]) : 1.0;
  };
  auto obj = [&](const Vec& u) {
    f64 a, b, g, ph;
    unpack(u, a, b, g, ph);
    const auto e = ets_run(y, trend, season, m, a, b, g, ph);
    return e.ok ? e.sse : 1e300;
  };
  Vec best;
  f64 bestf = Inf;
  const f64 starts[3][4] = {{-0.8, -2.2, -2.2, 1.5}, {0.5, -0.5, -0.5, 0.0}, {-2.0, -3.5, 0.0, 1.0}};
  for (const auto& st : starts) {
    Vec u0(static_cast<std::size_t>(dim));
    for (int i = 0; i < dim; ++i) u0[static_cast<std::size_t>(i)] = st[i];
    ::scrub::math::MinResult res;
    for (int rep = 0; rep < 4; ++rep) {
      res = ::scrub::math::nelder_mead_minimize(obj, u0, 1e-10, 1e-14, 4000);
      if (!(res.fx < Inf)) break;
      u0 = res.x;
    }
    if (res.fx < bestf) {
      bestf = res.fx;
      best = res.x;
    }
  }
  if (!(bestf < 1e299)) return r;
  unpack(best, r.alpha, r.beta, r.gamma, r.phi);
  r.sse = bestf;
  r.ok = true;
  return r;
}

inline int season_id(std::string_view s) {
  if (la::ieq(s, "add") || la::ieq(s, "additive")) return 1;
  if (la::ieq(s, "mul") || la::ieq(s, "multiplicative")) return 2;
  return -1;
}

}  // namespace detail

// simple exponential smoothing: level l_t = alpha x_t + (1 - alpha) l_{t-1} starting from l_0 = x_0 (the first value)
inline Vec ses_smooth(Span x, f64 alpha) {
  const i64 n = static_cast<i64>(x.size());
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(n);
  const auto e = detail::ets_run(detail::seg_vec(x, s), 0, 0, 1, alpha, 0.0, 0.0, 1.0);
  return e.ok ? detail::put_seg(n, s, e.level) : detail::nans(n);
}
// flat forecasts equal to the last smoothed level
inline Vec ses_forecast(Span x, f64 alpha, i64 steps) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(steps);
  const auto e = detail::ets_run(detail::seg_vec(x, s), 0, 0, 1, alpha, 0.0, 0.0, 1.0);
  return Vec(static_cast<std::size_t>(steps), e.ok ? e.lN : NaN);
}
// alpha minimising the sum of squared one-step errors e_t = x_t - l_{t-1}, and that sum of squares
inline std::tuple<f64, f64> ses_fit(Span x) {
  const auto s = detail::segment(x);
  if (!s.ok) return {NaN, NaN};
  const Vec v = detail::seg_vec(x, s);
  if (v.size() < 3) return {NaN, NaN};
  auto f = [&](f64 a) {
    const auto e = detail::ets_run(v, 0, 0, 1, a, 0.0, 0.0, 1.0);
    return e.ok ? e.sse : 1e300;
  };
  const auto m1 = ::scrub::math::brent_minimize(f, 1e-6, 1.0 - 1e-6, 1e-13, 500);
  // the SSE can have its minimum at the boundary: compare with the end points
  f64 a = m1.x, best = f(a);
  for (const f64 c : {1e-6, 1.0 - 1e-6}) {
    const f64 fc = f(c);
    if (fc < best) {
      best = fc;
      a = c;
    }
  }
  return {a, best};
}
// Holt's linear trend (damped when phi < 1): (level, trend) after each observation; l_0 = x_0, b_0 = x_1 - x_0
inline std::tuple<Vec, Vec> holt_smooth(Span x, f64 alpha, f64 beta, f64 phi = 1.0) {
  const i64 n = static_cast<i64>(x.size());
  const auto s = detail::segment(x);
  if (!s.ok) return {detail::nans(n), detail::nans(n)};
  const auto e = detail::ets_run(detail::seg_vec(x, s), 1, 0, 1, alpha, beta, 0.0, phi);
  if (!e.ok) return {detail::nans(n), detail::nans(n)};
  return {detail::put_seg(n, s, e.level), detail::put_seg(n, s, e.trend)};
}
inline Vec holt_forecast(Span x, f64 alpha, f64 beta, i64 steps, f64 phi = 1.0) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(steps);
  const auto e = detail::ets_run(detail::seg_vec(x, s), 1, 0, 1, alpha, beta, 0.0, phi);
  if (!e.ok) return detail::nans(steps);
  Vec out;
  for (i64 h = 1; h <= steps; ++h) out.push_back(detail::ets_forecast_at(e, 1, 0, phi, h));
  return out;
}
// least-squares (alpha, beta, phi, sse); phi = 1 unless damped (then 0.8 <= phi <= 0.9999)
inline std::tuple<f64, f64, f64, f64> holt_fit(Span x, bool damped = false) {
  const auto s = detail::segment(x);
  if (!s.ok || s.size() < 4) return {NaN, NaN, NaN, NaN};
  const auto f = detail::ets_fit(detail::seg_vec(x, s), 1, 0, 1, damped);
  if (!f.ok) return {NaN, NaN, NaN, NaN};
  return {f.alpha, f.beta, f.phi, f.sse};
}
// Holt-Winters (additive trend, additive or multiplicative seasonality of the given period): (level, trend, season) after each
// observation (season = the updated factor of the observed cycle position, which applies one period later). Needs two full cycles;
// multiplicative needs positive data.
inline std::tuple<Vec, Vec, Vec> holt_winters_smooth(Span x, i64 period, f64 alpha, f64 beta, f64 gamma, std::string_view seasonal = "add", f64 phi = 1.0) {
  const i64 n = static_cast<i64>(x.size());
  const int sid = detail::season_id(seasonal);
  const auto s = detail::segment(x);
  if (!s.ok || sid < 0) return {detail::nans(n), detail::nans(n), detail::nans(n)};
  const auto e = detail::ets_run(detail::seg_vec(x, s), 1, sid, period, alpha, beta, gamma, phi);
  if (!e.ok) return {detail::nans(n), detail::nans(n), detail::nans(n)};
  return {detail::put_seg(n, s, e.level), detail::put_seg(n, s, e.trend), detail::put_seg(n, s, e.season)};
}
inline Vec holt_winters_forecast(Span x, i64 period, f64 alpha, f64 beta, f64 gamma, i64 steps, std::string_view seasonal = "add", f64 phi = 1.0) {
  if (steps < 1) return Vec{};
  const int sid = detail::season_id(seasonal);
  const auto s = detail::segment(x);
  if (!s.ok || sid < 0) return detail::nans(steps);
  const auto e = detail::ets_run(detail::seg_vec(x, s), 1, sid, period, alpha, beta, gamma, phi);
  if (!e.ok) return detail::nans(steps);
  Vec out;
  for (i64 h = 1; h <= steps; ++h) out.push_back(detail::ets_forecast_at(e, 1, sid, phi, h));
  return out;
}
// least-squares (alpha, beta, gamma, phi, sse) by Nelder-Mead from three starting points
inline std::tuple<f64, f64, f64, f64, f64> holt_winters_fit(Span x, i64 period, std::string_view seasonal = "add", bool damped = false) {
  const std::tuple<f64, f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN, NaN};
  const int sid = detail::season_id(seasonal);
  const auto s = detail::segment(x);
  if (!s.ok || sid < 0 || period < 2 || static_cast<i64>(s.size()) < 2 * period) return bad;
  const Vec v = detail::seg_vec(x, s);
  if (sid == 2)
    for (const f64 e : v)
      if (!(e > 0.0)) return bad;
  const auto f = detail::ets_fit(v, 1, sid, period, damped);
  if (!f.ok) return bad;
  return {f.alpha, f.beta, f.gamma, f.phi, f.sse};
}

// ===============================================================================================================
// Forecast accuracy
// ===============================================================================================================
namespace detail {
struct AF {
  bool ok = false;
  Vec a, f;
};
inline AF pairs_af(Span a, Span f) {
  AF r;
  if (a.size() != f.size()) return r;
  r.ok = true;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (fin(a[i]) && fin(f[i])) {
      r.a.push_back(a[i]);
      r.f.push_back(f[i]);
    }
  return r;
}
}  // namespace detail

inline f64 mae(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) s += std::fabs(p.a[i] - p.f[i]);
  return s / static_cast<f64>(p.a.size());
}
inline f64 mse(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) s += (p.a[i] - p.f[i]) * (p.a[i] - p.f[i]);
  return s / static_cast<f64>(p.a.size());
}
inline f64 rmse(Span actual, Span forecast) { return std::sqrt(mse(actual, forecast)); }
// mean forecast error f - a (positive: the forecasts are too high)
inline f64 forecast_bias(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) s += p.f[i] - p.a[i];
  return s / static_cast<f64>(p.a.size());
}
// 100 mean |a - f| / |a| over the pairs with a != 0
inline f64 mape(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok) return NaN;
  f64 s = 0.0;
  i64 c = 0;
  for (std::size_t i = 0; i < p.a.size(); ++i)
    if (p.a[i] != 0.0) {
      s += std::fabs(p.a[i] - p.f[i]) / std::fabs(p.a[i]);
      ++c;
    }
  return c ? 100.0 * s / static_cast<f64>(c) : NaN;
}
// 100 mean 2 |a - f| / (|a| + |f|) over the pairs where that denominator is not 0 (range 0..200)
inline f64 smape(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok) return NaN;
  f64 s = 0.0;
  i64 c = 0;
  for (std::size_t i = 0; i < p.a.size(); ++i) {
    const f64 d = std::fabs(p.a[i]) + std::fabs(p.f[i]);
    if (d > 0.0) {
      s += 2.0 * std::fabs(p.a[i] - p.f[i]) / d;
      ++c;
    }
  }
  return c ? 100.0 * s / static_cast<f64>(c) : NaN;
}
// mean absolute scaled error: MAE of the forecasts / mean |train_t - train_{t-m}| of the naive (seasonal) forecast in the training data
inline f64 mase(Span actual, Span forecast, Span train, i64 m = 1) {
  if (m < 1) return NaN;
  const f64 num = mae(actual, forecast);
  Vec t;
  for (const f64 e : train)
    if (detail::fin(e)) t.push_back(e);
  if (static_cast<i64>(t.size()) <= m || !detail::fin(num)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = static_cast<std::size_t>(m); i < t.size(); ++i) s += std::fabs(t[i] - t[i - static_cast<std::size_t>(m)]);
  const f64 den = s / static_cast<f64>(t.size() - static_cast<std::size_t>(m));
  return den > 0.0 ? num / den : NaN;
}
// Theil's inequality coefficient U1 = rmse / (sqrt(mean a^2) + sqrt(mean f^2)), 0 (perfect) to 1
inline f64 theil_u1(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty()) return NaN;
  f64 se = 0.0, aa = 0.0, ff = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) {
    se += (p.a[i] - p.f[i]) * (p.a[i] - p.f[i]);
    aa += p.a[i] * p.a[i];
    ff += p.f[i] * p.f[i];
  }
  const f64 n = static_cast<f64>(p.a.size());
  const f64 den = std::sqrt(aa / n) + std::sqrt(ff / n);
  return den > 0.0 ? std::sqrt(se / n) / den : NaN;
}
// Theil's U2: forecast error relative to the naive "no change" forecast; sqrt(sum ((f_t - a_t)/a_{t-1})^2 / sum ((a_t - a_{t-1})/a_{t-1})^2).
// Below 1 the forecasts beat the random walk. Uses rows t >= 1 with a_{t-1} != 0 (all of a_{t-1}, a_t, f_t finite).
inline f64 theil_u2(Span actual, Span forecast) {
  if (actual.size() != forecast.size()) return NaN;
  f64 num = 0.0, den = 0.0;
  i64 c = 0;
  for (std::size_t t = 1; t < actual.size(); ++t) {
    if (!(detail::fin(actual[t - 1]) && detail::fin(actual[t]) && detail::fin(forecast[t])) || actual[t - 1] == 0.0) continue;
    const f64 b = actual[t - 1];
    num += ((forecast[t] - actual[t]) / b) * ((forecast[t] - actual[t]) / b);
    den += ((actual[t] - b) / b) * ((actual[t] - b) / b);
    ++c;
  }
  return (c && den > 0.0) ? std::sqrt(num / den) : NaN;
}
// tracking signal: cumulative error sum (a - f) divided by the mean absolute error; beyond about +-4 the forecasts are biased
inline f64 tracking_signal(Span actual, Span forecast) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty()) return NaN;
  f64 s = 0.0, ab = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) {
    s += p.a[i] - p.f[i];
    ab += std::fabs(p.a[i] - p.f[i]);
  }
  return ab > 0.0 ? s / (ab / static_cast<f64>(p.a.size())) : NaN;
}
// mean pinball (quantile) loss of quantile forecasts at level tau in (0, 1)
inline f64 pinball_loss(Span actual, Span forecast, f64 tau = 0.5) {
  const auto p = detail::pairs_af(actual, forecast);
  if (!p.ok || p.a.empty() || !(tau > 0.0 && tau < 1.0)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.a.size(); ++i) {
    const f64 e = p.a[i] - p.f[i];
    s += e >= 0.0 ? tau * e : (tau - 1.0) * e;
  }
  return s / static_cast<f64>(p.a.size());
}

// ===============================================================================================================
// GARCH(1,1), RiskMetrics variance
// ===============================================================================================================
namespace detail {
inline Vec garch_var(const Vec& r, f64 w, f64 a, f64 b) {
  const std::size_t n = r.size();
  Vec v(n);
  f64 s0 = 0.0;
  for (const f64 e : r) s0 += e * e;
  v[0] = s0 / static_cast<f64>(n);
  for (std::size_t t = 1; t < n; ++t) v[t] = w + a * r[t - 1] * r[t - 1] + b * v[t - 1];
  return v;
}
inline f64 garch_nll(const Vec& r, f64 w, f64 a, f64 b) {
  if (!(w > 0.0 && a >= 0.0 && b >= 0.0 && a + b < 1.0)) return 1e300;
  const Vec v = garch_var(r, w, a, b);
  f64 s = 0.0;
  for (std::size_t t = 0; t < r.size(); ++t) {
    if (!(v[t] > 0.0) || !fin(v[t])) return 1e300;
    s += std::log(v[t]) + r[t] * r[t] / v[t];
  }
  return 0.5 * (s + static_cast<f64>(r.size()) * std::log(2.0 * 3.14159265358979323846));
}
// gradient of the negative log-likelihood with respect to (omega, alpha, beta)
inline std::array<f64, 3> garch_grad(const Vec& r, f64 w, f64 a, f64 b) {
  const std::size_t n = r.size();
  f64 s0 = 0.0;
  for (const f64 e : r) s0 += e * e;
  f64 v = s0 / static_cast<f64>(n), dw = 0.0, da = 0.0, db = 0.0;
  std::array<f64, 3> g{0.0, 0.0, 0.0};
  for (std::size_t t = 0; t < n; ++t) {
    if (t > 0) {
      const f64 vp = v;
      v = w + a * r[t - 1] * r[t - 1] + b * vp;
      dw = 1.0 + b * dw;
      da = r[t - 1] * r[t - 1] + b * da;
      db = vp + b * db;
    }
    const f64 k = 0.5 * (1.0 / v - r[t] * r[t] / (v * v));
    g[0] += k * dw;
    g[1] += k * da;
    g[2] += k * db;
  }
  return g;
}
// Newton iterations on the score (finite-difference Hessian of the analytic gradient) from the Nelder-Mead optimum; keeps the
// parameters inside the admissible region and never accepts a step that raises the likelihood
inline void garch_polish(const Vec& r, f64& w, f64& a, f64& b) {
  std::array<f64, 3> th{w, a, b};
  f64 cur = garch_nll(r, th[0], th[1], th[2]);
  for (int it = 0; it < 40; ++it) {
    const auto g = garch_grad(r, th[0], th[1], th[2]);
    std::vector<Vec> H(3, Vec(3, 0.0));
    for (int j = 0; j < 3; ++j) {
      const f64 h = 1e-6 * std::max(std::fabs(th[static_cast<std::size_t>(j)]), 1e-2);
      auto tp = th, tm = th;
      tp[static_cast<std::size_t>(j)] += h;
      tm[static_cast<std::size_t>(j)] -= h;
      const auto gp = garch_grad(r, tp[0], tp[1], tp[2]), gm = garch_grad(r, tm[0], tm[1], tm[2]);
      for (int i = 0; i < 3; ++i) H[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = (gp[static_cast<std::size_t>(i)] - gm[static_cast<std::size_t>(i)]) / (2.0 * h);
    }
    for (int i = 0; i < 3; ++i)
      for (int j = i + 1; j < 3; ++j) H[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] = H[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)] = 0.5 * (H[static_cast<std::size_t>(i)][static_cast<std::size_t>(j)] + H[static_cast<std::size_t>(j)][static_cast<std::size_t>(i)]);
    Vec d, rhs{-g[0], -g[1], -g[2]};
    if (!solve_small(H, rhs, d)) return;
    if (!(d[0] * g[0] + d[1] * g[1] + d[2] * g[2] < 0.0)) return;  // not a descent direction: the Hessian is not positive definite here
    bool moved = false;
    for (f64 t = 1.0; t > 1e-6; t *= 0.5) {
      const f64 c0 = th[0] + t * d[0], c1 = th[1] + t * d[1], c2 = th[2] + t * d[2];
      const f64 nl = garch_nll(r, c0, c1, c2);
      if (nl < 1e299 && nl <= cur + 1e-13 * std::fabs(cur)) {
        const f64 rel = std::max({std::fabs(t * d[0]) / std::fabs(th[0]), std::fabs(t * d[1]) / (std::fabs(th[1]) + 1e-12), std::fabs(t * d[2]) / (std::fabs(th[2]) + 1e-12)});
        th = {c0, c1, c2};
        cur = nl;
        moved = rel > 1e-14;
        break;
      }
    }
    if (!moved) break;
  }
  w = th[0];
  a = th[1];
  b = th[2];
}
}  // namespace detail

// conditional variances sigma2_t = omega + alpha r_{t-1}^2 + beta sigma2_{t-1} with sigma2_0 = mean(r^2) (the series is taken as
// zero-mean: subtract the mean first if needed)
inline Vec garch11_variance(Span r, f64 omega, f64 alpha, f64 beta) {
  const i64 n = static_cast<i64>(r.size());
  const auto s = detail::segment(r);
  if (!s.ok || !(omega > 0.0 && alpha >= 0.0 && beta >= 0.0) || !detail::fin(omega + alpha + beta)) return detail::nans(n);
  return detail::put_seg(n, s, detail::garch_var(detail::seg_vec(r, s), omega, alpha, beta));
}
// Gaussian log-likelihood of the GARCH(1,1) model (NaN outside omega > 0, alpha, beta >= 0, alpha + beta < 1)
inline f64 garch11_log_likelihood(Span r, f64 omega, f64 alpha, f64 beta) {
  const auto s = detail::segment(r);
  if (!s.ok) return NaN;
  const f64 nll = detail::garch_nll(detail::seg_vec(r, s), omega, alpha, beta);
  return nll < 1e299 ? -nll : NaN;
}
// omega / (1 - alpha - beta) (NaN unless alpha + beta < 1)
inline f64 garch11_unconditional_variance(f64 omega, f64 alpha, f64 beta) {
  const f64 p = alpha + beta;
  return (omega > 0.0 && alpha >= 0.0 && beta >= 0.0 && p < 1.0) ? omega / (1.0 - p) : NaN;
}
// Gaussian quasi-maximum-likelihood fit: (omega, alpha, beta, log_likelihood); the mean is removed first when demean = true.
// Nelder-Mead on log omega and logit transforms of the persistence alpha + beta and of the share alpha / (alpha + beta), then
// Newton steps on the analytic score so the estimates are accurate to about 1e-10.
inline std::tuple<f64, f64, f64, f64> garch11_fit(Span r, bool demean = true) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto s = detail::segment(r);
  if (!s.ok || s.size() < 30) return bad;
  Vec v = detail::seg_vec(r, s);
  if (demean) {
    const f64 m = detail::mean_of(v);
    for (auto& e : v) e -= m;
  }
  f64 var = 0.0;
  for (const f64 e : v) var += e * e;
  var /= static_cast<f64>(v.size());
  if (!(var > 0.0)) return bad;
  auto unpack = [&](const Vec& u, f64& w, f64& a, f64& b) {
    const f64 pers = detail::logistic(u[1]), share = detail::logistic(u[2]);
    w = std::exp(u[0]);
    a = pers * share;
    b = pers * (1.0 - share);
  };
  auto obj = [&](const Vec& u) {
    f64 w, a, b;
    unpack(u, w, a, b);
    return detail::garch_nll(v, w, a, b);
  };
  Vec best;
  f64 bestf = Inf;
  const f64 starts[3][2] = {{0.9, 0.1}, {0.97, 0.05}, {0.6, 0.3}};  // (persistence, alpha share)
  for (const auto& st : starts) {
    Vec u0{std::log(var * (1.0 - st[0])), std::log(st[0] / (1.0 - st[0])), std::log(st[1] / (1.0 - st[1]))};
    ::scrub::math::MinResult res;
    for (int rep = 0; rep < 5; ++rep) {
      res = ::scrub::math::nelder_mead_minimize(obj, u0, 1e-11, 1e-14, 6000);
      if (!(res.fx < 1e299)) break;
      u0 = res.x;
    }
    if (res.fx < bestf) {
      bestf = res.fx;
      best = res.x;
    }
  }
  if (!(bestf < 1e299)) return bad;
  f64 w, a, b;
  unpack(best, w, a, b);
  detail::garch_polish(v, w, a, b);
  const f64 nll = detail::garch_nll(v, w, a, b);
  return {w, a, b, -(nll < 1e299 ? nll : bestf)};
}
// variance forecasts sigma2_{n+1..n+steps}: omega + alpha r_n^2 + beta sigma2_n, then omega + (alpha + beta) sigma2_{n+h-1}
inline Vec garch11_forecast(Span r, f64 omega, f64 alpha, f64 beta, i64 steps) {
  if (steps < 1) return Vec{};
  const auto s = detail::segment(r);
  if (!s.ok || !(omega > 0.0 && alpha >= 0.0 && beta >= 0.0) || !detail::fin(omega + alpha + beta)) return detail::nans(steps);
  const Vec v = detail::seg_vec(r, s);
  const Vec sig = detail::garch_var(v, omega, alpha, beta);
  Vec out;
  f64 cur = omega + alpha * v.back() * v.back() + beta * sig.back();
  out.push_back(cur);
  for (i64 h = 1; h < steps; ++h) {
    cur = omega + (alpha + beta) * cur;
    out.push_back(cur);
  }
  return out;
}
// RiskMetrics / EWMA variance of zero-mean returns: sigma2_t = lambda sigma2_{t-1} + (1 - lambda) r_t^2 with sigma2_0 = r_0^2
inline Vec riskmetrics_variance(Span r, f64 lambda = 0.94) {
  const i64 n = static_cast<i64>(r.size());
  const auto s = detail::segment(r);
  if (!s.ok || !(lambda >= 0.0 && lambda < 1.0)) return detail::nans(n);
  const Vec v = detail::seg_vec(r, s);
  Vec out(v.size());
  out[0] = v[0] * v[0];
  for (std::size_t t = 1; t < v.size(); ++t) out[t] = lambda * out[t - 1] + (1.0 - lambda) * v[t] * v[t];
  return detail::put_seg(n, s, out);
}

// ===============================================================================================================
// Ornstein-Uhlenbeck / AR(1) mean reversion
// ===============================================================================================================
namespace detail {
struct Ar1 {
  bool ok = false;
  f64 c = NaN, phi = NaN, s2 = NaN;
};
inline Ar1 ar1_fit(Span x) {
  Ar1 r;
  const auto s = segment(x);
  if (!s.ok || s.size() < 4) return r;
  const auto f = ar_ols_rows(seg_vec(x, s), 1, 1, true);
  if (!f.ok) return r;
  r.ok = true;
  r.c = f.beta[0];
  r.phi = f.beta[1];
  r.s2 = f.rss / static_cast<f64>(f.nobs);
  return r;
}
}  // namespace detail

// half-life of mean reversion in rows, -ln 2 / ln(phi) with phi the AR(1) coefficient of x_t on x_{t-1} (with intercept);
// NaN unless 0 < phi < 1
inline f64 half_life_ou(Span x) {
  const auto f = detail::ar1_fit(x);
  return (f.ok && f.phi > 0.0 && f.phi < 1.0) ? -std::log(2.0) / std::log(f.phi) : NaN;
}
// exact-discretisation OU fit dX = theta (mu - X) dt + sigma dW from observations spaced dt apart: (theta, mu, sigma, half_life)
// with phi = exp(-theta dt) the AR(1) coefficient, mu = c / (1 - phi), sigma^2 = s2 * 2 theta / (1 - phi^2) (s2 = RSS / N)
inline std::tuple<f64, f64, f64, f64> ou_fit(Span x, f64 dt = 1.0) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto f = detail::ar1_fit(x);
  if (!f.ok || !(dt > 0.0) || !(f.phi > 0.0 && f.phi < 1.0)) return bad;
  const f64 theta = -std::log(f.phi) / dt;
  const f64 mu = f.c / (1.0 - f.phi);
  const f64 sigma = std::sqrt(f.s2 * 2.0 * theta / (1.0 - f.phi * f.phi));
  return {theta, mu, sigma, std::log(2.0) / theta};
}

}  // namespace scrub::math::ts

namespace scrub::math {

// GARCH(1,1) conditional variance stream: sigma2_t = omega + alpha r_{t-1}^2 + beta sigma2_{t-1}, started at the unconditional variance
// omega / (1 - alpha - beta). The first row outputs that value (it uses no previous return). Invalid parameters give NaN. A NaN return
// is skipped: the output is NaN and the state is untouched.
class Garch11Variance {
 public:
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  Garch11Variance(double omega, double alpha, double beta)
      : omega_(omega), alpha_(alpha), beta_(beta), ok_(omega > 0.0 && alpha >= 0.0 && beta >= 0.0 && alpha + beta < 1.0) {
    reset();
  }
  double push(double r) {
    if (!ok_ || r != r) return NaN;
    if (first_) {
      first_ = false;
    } else {
      var_ = omega_ + alpha_ * last_ * last_ + beta_ * var_;
    }
    last_ = r;
    return var_;
  }
  void reset() {
    first_ = true;
    last_ = 0.0;
    var_ = ok_ ? omega_ / (1.0 - alpha_ - beta_) : NaN;
  }

 private:
  double omega_, alpha_, beta_;
  bool ok_;
  bool first_ = true;
  double last_ = 0.0, var_ = NaN;
};

}  // namespace scrub::math
