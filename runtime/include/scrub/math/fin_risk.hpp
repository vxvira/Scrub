// Scrub math: market risk measures, VaR backtests, extreme value tools and market-microstructure estimators (finance/risk).
// Conventions
//   * VaR and expected shortfall are POSITIVE numbers for a loss, in the units of the inputs (fractions for returns, money for exposures).
//     `confidence` is in (0, 1) (0.95, 0.99, ...); `horizon` is a number of periods of the input data and parametric results scale
//     with the square root of the horizon (mean with the horizon); historical results are not scaled.
//   * Returns are simple returns. Non-finite observations are ignored by the estimators that take return samples.
//   * Invalid input (confidence outside (0, 1), non-positive horizon, mismatched lengths, too few observations) gives NaN
//     (or an empty/NaN series); an integer result that cannot be computed is -1.
#pragma once
#include <algorithm>
#include <functional>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "dist_continuous.hpp"
#include "dist_discrete.hpp"
#include "fin_portfolio.hpp"
#include "numerical_roots.hpp"
#include "stats_desc.hpp"

namespace scrub::math::fin {

namespace detail_risk {
inline bool conf_ok(f64 c) { return std::isfinite(c) && c > 0.0 && c < 1.0; }
inline bool pos(f64 x) { return std::isfinite(x) && x > 0.0; }
inline Vec clean(Span x) {
  Vec v;
  v.reserve(x.size());
  for (f64 a : x)
    if (std::isfinite(a)) v.push_back(a);
  return v;
}
inline f64 mean_of(const Vec& v) {
  f64 s = 0.0;
  for (f64 a : v) s += a;
  return s / static_cast<f64>(v.size());
}
inline f64 sd_of(const Vec& v) {  // sample standard deviation (n - 1)
  const f64 m = mean_of(v);
  f64 s = 0.0;
  for (f64 a : v) s += (a - m) * (a - m);
  return std::sqrt(s / static_cast<f64>(v.size() - 1));
}
inline f64 xlogy(f64 c, f64 p) { return c == 0.0 ? 0.0 : c * std::log(p); }
// Cornish-Fisher quantile adjustment of a standard normal quantile z for skewness s and excess kurtosis k
inline f64 cf_quantile(f64 z, f64 s, f64 k) { return z + (z * z - 1.0) * s / 6.0 + (z * z * z - 3.0 * z) * k / 24.0 - (2.0 * z * z * z - 5.0 * z) * s * s / 36.0; }
}  // namespace detail_risk

// ---------------------------------------------------------------------------------------------------------------
// Historical and parametric VaR / ES
// ---------------------------------------------------------------------------------------------------------------
inline f64 var_historical(std::span<const double> returns, f64 confidence = 0.95) {
  using namespace detail_risk;
  if (!conf_ok(confidence)) return NaN;
  const Vec v = clean(returns);
  if (v.empty()) return NaN;
  return -stats::quantile(v, 1.0 - confidence, 7);
}
inline f64 cvar_historical(std::span<const double> returns, f64 confidence = 0.95) {
  using namespace detail_risk;
  if (!conf_ok(confidence)) return NaN;
  Vec v = clean(returns);
  if (v.empty()) return NaN;
  std::sort(v.begin(), v.end());
  const f64 m = static_cast<f64>(v.size()) * (1.0 - confidence);
  const std::size_t k = static_cast<std::size_t>(std::floor(m));
  f64 s = 0.0;
  for (std::size_t i = 0; i < k && i < v.size(); ++i) s += v[i];
  if (k < v.size()) s += (m - static_cast<f64>(k)) * v[k];
  return -s / m;
}
inline f64 var_normal(f64 mean, f64 volatility, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(mean) || !std::isfinite(volatility) || volatility < 0.0) return NaN;
  return -mean * horizon + dist::normppf(confidence) * volatility * std::sqrt(horizon);
}
inline f64 es_normal(f64 mean, f64 volatility, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(mean) || !std::isfinite(volatility) || volatility < 0.0) return NaN;
  return -mean * horizon + dist::normpdf(dist::normppf(confidence)) / (1.0 - confidence) * volatility * std::sqrt(horizon);
}
inline f64 var_parametric(std::span<const double> returns, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  const Vec v = clean(returns);
  if (v.size() < 2) return NaN;
  return var_normal(mean_of(v), sd_of(v), confidence, horizon);
}
inline f64 es_parametric(std::span<const double> returns, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  const Vec v = clean(returns);
  if (v.size() < 2) return NaN;
  return es_normal(mean_of(v), sd_of(v), confidence, horizon);
}
inline f64 var_cornish_fisher(f64 mean, f64 volatility, f64 skewness, f64 excess_kurtosis, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(mean) || !std::isfinite(volatility) || volatility < 0.0 || !std::isfinite(skewness) || !std::isfinite(excess_kurtosis)) return NaN;
  const f64 z = dist::normppf(1.0 - confidence);
  const f64 zc = cf_quantile(z, skewness / std::sqrt(horizon), excess_kurtosis / horizon);  // iid sums: skewness / sqrt(h), excess kurtosis / h
  return -(mean * horizon + volatility * std::sqrt(horizon) * zc);
}
inline f64 var_cornish_fisher_sample(std::span<const double> returns, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  const Vec v = clean(returns);
  if (v.size() < 4) return NaN;
  return var_cornish_fisher(mean_of(v), sd_of(v), stats::skewness_biased(v), stats::kurtosis_biased(v), confidence, horizon);
}
inline f64 var_student_t(f64 mean, f64 volatility, f64 dof, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(mean) || !std::isfinite(volatility) || volatility < 0.0 || !std::isfinite(dof) || !(dof > 2.0)) return NaN;
  const f64 scale = volatility * std::sqrt((dof - 2.0) / dof);
  return -mean * horizon + scale * std::sqrt(horizon) * dist::tppf(confidence, dof);
}
inline f64 es_student_t(f64 mean, f64 volatility, f64 dof, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(mean) || !std::isfinite(volatility) || volatility < 0.0 || !std::isfinite(dof) || !(dof > 2.0)) return NaN;
  const f64 scale = volatility * std::sqrt((dof - 2.0) / dof), tq = dist::tppf(confidence, dof);
  const f64 es_std = dist::tpdf(tq, dof) * (dof + tq * tq) / (dof - 1.0) / (1.0 - confidence);
  return -mean * horizon + scale * std::sqrt(horizon) * es_std;
}
inline f64 var_ewma(std::span<const double> returns, f64 confidence = 0.95, f64 decay = 0.94, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(decay) || !(decay > 0.0 && decay < 1.0)) return NaN;
  const Vec v = clean(returns);
  if (v.empty()) return NaN;
  f64 s2 = v[0] * v[0];
  for (std::size_t i = 1; i < v.size(); ++i) s2 = decay * s2 + (1.0 - decay) * v[i] * v[i];
  return dist::normppf(confidence) * std::sqrt(s2 * horizon);
}
inline f64 scale_var_sqrt_time(f64 var, f64 base_horizon, f64 target_horizon) {
  using namespace detail_risk;
  if (!std::isfinite(var) || !pos(base_horizon) || !pos(target_horizon)) return NaN;
  return var * std::sqrt(target_horizon / base_horizon);
}

// ---------------------------------------------------------------------------------------------------------------
// Portfolio (delta-normal) VaR and its decomposition
// ---------------------------------------------------------------------------------------------------------------
inline f64 var_delta_normal(std::span<const double> exposures, const Matrix& cov, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon)) return NaN;
  const f64 s = portfolio_volatility(exposures, cov);
  return std::isfinite(s) ? dist::normppf(confidence) * s * std::sqrt(horizon) : NaN;
}
inline f64 es_delta_normal(std::span<const double> exposures, const Matrix& cov, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon)) return NaN;
  const f64 s = portfolio_volatility(exposures, cov);
  return std::isfinite(s) ? dist::normpdf(dist::normppf(confidence)) / (1.0 - confidence) * s * std::sqrt(horizon) : NaN;
}
inline Vec marginal_var(std::span<const double> exposures, const Matrix& cov, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  using namespace detail_port;
  const std::size_t n = exposures.size();
  if (!conf_ok(confidence) || !pos(horizon) || !sq(cov, n) || !finite_span(exposures)) return nanvec(n);
  const f64 s = portfolio_volatility(exposures, cov);
  Vec m = matvec(cov, exposures);
  const f64 k = dist::normppf(confidence) * std::sqrt(horizon);
  for (f64& v : m) v = s > 0.0 ? k * v / s : NaN;
  return m;
}
inline Vec component_var(std::span<const double> exposures, const Matrix& cov, f64 confidence = 0.95, f64 horizon = 1.0) {
  Vec m = marginal_var(exposures, cov, confidence, horizon);
  for (std::size_t i = 0; i < m.size(); ++i) m[i] *= exposures[i];
  return m;
}
inline f64 incremental_var(std::span<const double> exposures, std::span<const double> trade, const Matrix& cov, f64 confidence = 0.95, f64 horizon = 1.0) {
  if (exposures.size() != trade.size()) return NaN;
  Vec after(exposures.size());
  for (std::size_t i = 0; i < after.size(); ++i) after[i] = exposures[i] + trade[i];
  return var_delta_normal(after, cov, confidence, horizon) - var_delta_normal(exposures, cov, confidence, horizon);
}

// ---------------------------------------------------------------------------------------------------------------
// Delta-gamma VaR for an option position: P&L = Delta x + Gamma x^2 / 2 with x ~ N(0, volatility^2 horizon) the underlying return
// ---------------------------------------------------------------------------------------------------------------
namespace detail_risk {
// P(a x + g x^2 / 2 <= q) for x ~ N(0, s^2) from the roots of the quadratic (stable form of the roots; no noncentral chi-square needed)
inline f64 dg_cdf(f64 q, f64 a, f64 g, f64 s) {
  const f64 disc = a * a + 2.0 * g * q;
  if (g > 0.0 ? disc < 0.0 : disc <= 0.0) return g > 0.0 ? 0.0 : 1.0;
  const f64 r = std::sqrt(disc);
  const f64 t = -(a + (a >= 0.0 ? r : -r));  // x1 = t / g, x2 = -2 q / t  (product of the roots is -2 q / g)
  f64 x1, x2;
  if (t == 0.0) {
    x1 = x2 = 0.0;
  } else {
    x1 = t / g;
    x2 = -2.0 * q / t;
  }
  const f64 lo = std::min(x1, x2), hi = std::max(x1, x2);
  if (g > 0.0) return lo >= 0.0 ? dist::normcdf(-lo / s) - dist::normcdf(-hi / s) : dist::normcdf(hi / s) - dist::normcdf(lo / s);
  return dist::normcdf(lo / s) + dist::normcdf(-hi / s);  // g < 0: the payoff is below q outside the roots
}
}  // namespace detail_risk
inline f64 var_delta_gamma_exact(f64 dollar_delta, f64 dollar_gamma, f64 volatility, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(dollar_delta) || !std::isfinite(dollar_gamma) || !std::isfinite(volatility) || !(volatility >= 0.0)) return NaN;
  const f64 s = volatility * std::sqrt(horizon), a = dollar_delta, g = dollar_gamma;
  if (s == 0.0) return 0.0;
  if (g == 0.0) return dist::normppf(confidence) * std::fabs(a) * s;
  const f64 p = 1.0 - confidence, z = std::max(1.0, std::fabs(dist::normppf(confidence)));
  // the quantile is of the size of the delta-normal / gamma terms; bracket around the delta-normal guess and expand until the cdf brackets p
  const f64 scale = z * std::fabs(a) * s + 0.5 * std::fabs(g) * s * s * z * z;
  const f64 q0 = -z * std::fabs(a) * s;
  f64 lo = q0 - scale, hi = q0 + scale, w = scale;
  for (int i = 0; i < 200 && dg_cdf(hi, a, g, s) < p; ++i) {
    w *= 2.0;
    hi = q0 + w;
  }
  w = scale;
  for (int i = 0; i < 200 && dg_cdf(lo, a, g, s) > p; ++i) {
    w *= 2.0;
    lo = q0 - w;
  }
  const f64 q = brent_root([&](f64 x) { return dg_cdf(x, a, g, s) - p; }, lo, hi, 1e-15 * scale, 500);
  return std::isfinite(q) ? -q : NaN;
}
inline f64 var_delta_gamma_cf(f64 dollar_delta, f64 dollar_gamma, f64 volatility, f64 confidence = 0.95, f64 horizon = 1.0) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !pos(horizon) || !std::isfinite(dollar_delta) || !std::isfinite(dollar_gamma) || !std::isfinite(volatility) || !(volatility >= 0.0)) return NaN;
  const f64 s2 = volatility * volatility * horizon, a = dollar_delta, g = dollar_gamma;
  const f64 k1 = 0.5 * g * s2, k2 = a * a * s2 + 0.5 * g * g * s2 * s2, k3 = 3.0 * a * a * g * s2 * s2 + g * g * g * s2 * s2 * s2, k4 = 12.0 * a * a * g * g * s2 * s2 * s2 + 3.0 * g * g * g * g * s2 * s2 * s2 * s2;
  if (!(k2 > 0.0)) return -k1;
  const f64 sd = std::sqrt(k2);
  const f64 z = dist::normppf(1.0 - confidence);
  return -(k1 + sd * cf_quantile(z, k3 / (k2 * sd), k4 / (k2 * k2)));
}

// ---------------------------------------------------------------------------------------------------------------
// Backtests
// ---------------------------------------------------------------------------------------------------------------
inline std::tuple<f64, f64> kupiec_pof_test(std::int64_t exceptions, std::int64_t observations, f64 confidence = 0.99) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || observations <= 0 || exceptions < 0 || exceptions > observations) return {NaN, NaN};
  const f64 x = static_cast<f64>(exceptions), t = static_cast<f64>(observations), p = 1.0 - confidence, ph = x / t;
  const f64 ll0 = xlogy(t - x, 1.0 - p) + xlogy(x, p);
  const f64 ll1 = xlogy(t - x, 1.0 - ph) + xlogy(x, ph);
  const f64 lr = std::max(0.0, -2.0 * (ll0 - ll1));
  return {lr, dist::chi2sf(lr, 1.0)};
}
inline Vec var_violations(std::span<const double> returns, std::span<const double> var_forecasts) {
  if (returns.size() != var_forecasts.size()) return Vec{};
  Vec o(returns.size(), NaN);
  for (std::size_t i = 0; i < o.size(); ++i)
    if (std::isfinite(returns[i]) && std::isfinite(var_forecasts[i])) o[i] = returns[i] < -var_forecasts[i] ? 1.0 : 0.0;
  return o;
}
namespace detail_risk {
struct Trans {
  f64 n00 = 0, n01 = 0, n10 = 0, n11 = 0;
};
inline bool transitions(Span e, Trans& t) {
  if (e.size() < 2) return false;
  for (f64 x : e)
    if (!std::isfinite(x)) return false;
  for (std::size_t i = 1; i < e.size(); ++i) {
    const bool a = e[i - 1] != 0.0, b = e[i] != 0.0;
    (a ? (b ? t.n11 : t.n10) : (b ? t.n01 : t.n00)) += 1.0;
  }
  return true;
}
inline f64 lr_independence(const Trans& t) {
  const f64 n0 = t.n00 + t.n01, n1 = t.n10 + t.n11, n = n0 + n1;
  const f64 pi = (t.n01 + t.n11) / n, p0 = n0 > 0.0 ? t.n01 / n0 : 0.0, p1 = n1 > 0.0 ? t.n11 / n1 : 0.0;
  const f64 ll0 = xlogy(t.n00 + t.n10, 1.0 - pi) + xlogy(t.n01 + t.n11, pi);
  const f64 ll1 = xlogy(t.n00, 1.0 - p0) + xlogy(t.n01, p0) + xlogy(t.n10, 1.0 - p1) + xlogy(t.n11, p1);
  return std::max(0.0, -2.0 * (ll0 - ll1));
}
}  // namespace detail_risk
inline std::tuple<f64, f64> christoffersen_independence_test(std::span<const double> exceedances) {
  using namespace detail_risk;
  Trans t;
  if (!transitions(exceedances, t)) return {NaN, NaN};
  const f64 lr = lr_independence(t);
  return {lr, dist::chi2sf(lr, 1.0)};
}
inline std::tuple<f64, f64> christoffersen_conditional_coverage_test(std::span<const double> exceedances, f64 confidence = 0.99) {
  using namespace detail_risk;
  Trans t;
  if (!conf_ok(confidence) || !transitions(exceedances, t)) return {NaN, NaN};
  std::int64_t x = 0;
  for (f64 e : exceedances)
    if (e != 0.0) ++x;
  const auto [lr_pof, pv] = kupiec_pof_test(x, static_cast<std::int64_t>(exceedances.size()), confidence);
  (void)pv;
  const f64 lr = lr_pof + lr_independence(t);
  return {lr, dist::chi2sf(lr, 2.0)};
}
inline std::int64_t basel_traffic_light(std::int64_t exceptions, std::int64_t observations = 250, f64 confidence = 0.99) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || observations <= 0 || exceptions < 0 || exceptions > observations) return -1;
  const f64 cum = dist::binomcdf(static_cast<f64>(exceptions), observations, 1.0 - confidence);
  return cum < 0.95 ? 0 : (cum < 0.9999 ? 1 : 2);
}
inline f64 basel_plus_factor(std::int64_t exceptions) {
  if (exceptions < 0) return NaN;
  static const f64 table[] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.40, 0.50, 0.65, 0.75, 0.85};
  return exceptions >= 10 ? 1.0 : table[exceptions];
}
inline f64 es_backtest_z1(std::span<const double> returns, std::span<const double> var_forecasts, std::span<const double> es_forecasts) {
  if (returns.size() != var_forecasts.size() || returns.size() != es_forecasts.size()) return NaN;
  f64 s = 0.0;
  std::int64_t n = 0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (!std::isfinite(returns[i]) || !std::isfinite(var_forecasts[i]) || !std::isfinite(es_forecasts[i])) return NaN;
    if (returns[i] < -var_forecasts[i]) {
      if (!(es_forecasts[i] > 0.0)) return NaN;
      s += -returns[i] / es_forecasts[i];
      ++n;
    }
  }
  return n > 0 ? s / static_cast<f64>(n) - 1.0 : NaN;
}
inline f64 stress_pnl(std::span<const double> exposures, std::span<const double> shocks) {
  if (exposures.empty() || exposures.size() != shocks.size() || !detail_port::finite_span(exposures) || !detail_port::finite_span(shocks)) return NaN;
  return detail_port::dot(exposures, shocks);
}

// ---------------------------------------------------------------------------------------------------------------
// Extreme value theory
// ---------------------------------------------------------------------------------------------------------------
namespace detail_risk {
inline Vec sorted_desc(Span x) {
  Vec v = clean(x);
  std::sort(v.begin(), v.end(), std::greater<f64>());
  return v;
}
inline bool hill_ok(const Vec& v, std::int64_t k) { return k >= 1 && static_cast<std::size_t>(k) < v.size() && v[static_cast<std::size_t>(k)] > 0.0; }
inline f64 hill_mean_log(const Vec& v, std::int64_t k) {
  f64 s = 0.0;
  for (std::int64_t i = 0; i < k; ++i) s += std::log(v[static_cast<std::size_t>(i)] / v[static_cast<std::size_t>(k)]);
  return s / static_cast<f64>(k);
}
}  // namespace detail_risk
inline f64 hill_estimator(std::span<const double> data, std::int64_t k) {
  using namespace detail_risk;
  const Vec v = sorted_desc(data);
  if (!hill_ok(v, k)) return NaN;
  const f64 g = hill_mean_log(v, k);
  return g > 0.0 ? 1.0 / g : NaN;
}
inline f64 hill_var(std::span<const double> data, std::int64_t k, f64 confidence = 0.99) {
  using namespace detail_risk;
  const Vec v = sorted_desc(data);
  if (!conf_ok(confidence) || !hill_ok(v, k)) return NaN;
  const f64 g = hill_mean_log(v, k), n = static_cast<f64>(v.size());
  if (!(g > 0.0)) return NaN;
  const f64 ratio = static_cast<f64>(k) / (n * (1.0 - confidence));
  if (!(ratio >= 1.0)) return NaN;  // the confidence level must lie in the tail used for the estimate
  return v[static_cast<std::size_t>(k)] * std::pow(ratio, g);
}
inline std::tuple<f64, f64> gpd_fit_mom(std::span<const double> excesses) {
  using namespace detail_risk;
  const Vec v = clean(excesses);
  if (v.size() < 3 || v.size() != excesses.size()) return {NaN, NaN};
  for (f64 y : v)
    if (y < 0.0) return {NaN, NaN};
  const f64 m = mean_of(v), s = sd_of(v);
  if (!(s > 0.0) || !(m > 0.0)) return {NaN, NaN};
  const f64 r = m * m / (s * s);
  return {0.5 * (1.0 - r), 0.5 * m * (1.0 + r)};
}
inline std::tuple<f64, f64> gpd_fit_pwm(std::span<const double> excesses) {
  using namespace detail_risk;
  Vec v = clean(excesses);
  if (v.size() < 3 || v.size() != excesses.size()) return {NaN, NaN};
  for (f64 y : v)
    if (y < 0.0) return {NaN, NaN};
  std::sort(v.begin(), v.end());
  const f64 n = static_cast<f64>(v.size());
  const f64 a0 = mean_of(v);
  f64 a1 = 0.0;
  for (std::size_t i = 0; i < v.size(); ++i) a1 += (n - static_cast<f64>(i + 1)) / (n * (n - 1.0)) * v[i];
  const f64 d = a0 - 2.0 * a1;
  if (!(d > 0.0) || !(a0 > 0.0)) return {NaN, NaN};
  return {2.0 - a0 / d, 2.0 * a0 * a1 / d};
}
inline f64 gpd_var(f64 threshold, f64 shape, f64 scale, f64 n_total, f64 n_exceed, f64 confidence = 0.99) {
  using namespace detail_risk;
  if (!conf_ok(confidence) || !std::isfinite(threshold) || !std::isfinite(shape) || !pos(scale) || !pos(n_total) || !pos(n_exceed) || n_exceed > n_total) return NaN;
  const f64 r = n_total / n_exceed * (1.0 - confidence);
  if (!(r < 1.0)) return NaN;  // confidence level below the threshold's own level
  if (std::fabs(shape) < 1e-12) return threshold - scale * std::log(r);
  return threshold + scale / shape * (std::pow(r, -shape) - 1.0);
}
inline f64 gpd_es(f64 threshold, f64 shape, f64 scale, f64 n_total, f64 n_exceed, f64 confidence = 0.99) {
  const f64 v = gpd_var(threshold, shape, scale, n_total, n_exceed, confidence);
  if (!std::isfinite(v) || !(shape < 1.0)) return NaN;
  return (v + scale - shape * threshold) / (1.0 - shape);
}
inline f64 gpd_return_level(f64 threshold, f64 shape, f64 scale, f64 exceedance_rate, f64 return_period) {
  using namespace detail_risk;
  if (!std::isfinite(threshold) || !std::isfinite(shape) || !pos(scale) || !pos(exceedance_rate) || exceedance_rate > 1.0 || !pos(return_period)) return NaN;
  const f64 m = return_period * exceedance_rate;
  if (!(m > 1.0)) return NaN;
  if (std::fabs(shape) < 1e-12) return threshold + scale * std::log(m);
  return threshold + scale / shape * (std::pow(m, shape) - 1.0);
}
namespace detail_risk {
inline bool evt_fit(Span losses, f64 threshold, f64 confidence, f64& shape, f64& scale, f64& n, f64& nu) {
  if (!conf_ok(confidence) || !std::isfinite(threshold)) return false;
  const Vec v = clean(losses);
  Vec ex;
  for (f64 x : v)
    if (x > threshold) ex.push_back(x - threshold);
  if (ex.size() < 3) return false;
  const auto [xi, beta] = gpd_fit_pwm(ex);
  if (!std::isfinite(xi) || !std::isfinite(beta) || !(beta > 0.0)) return false;
  shape = xi;
  scale = beta;
  n = static_cast<f64>(v.size());
  nu = static_cast<f64>(ex.size());
  return true;
}
}  // namespace detail_risk
inline f64 evt_var_pwm(std::span<const double> losses, f64 threshold, f64 confidence = 0.99) {
  f64 xi, beta, n, nu;
  if (!detail_risk::evt_fit(losses, threshold, confidence, xi, beta, n, nu)) return NaN;
  return gpd_var(threshold, xi, beta, n, nu, confidence);
}
inline f64 evt_es_pwm(std::span<const double> losses, f64 threshold, f64 confidence = 0.99) {
  f64 xi, beta, n, nu;
  if (!detail_risk::evt_fit(losses, threshold, confidence, xi, beta, n, nu)) return NaN;
  return gpd_es(threshold, xi, beta, n, nu, confidence);
}

// ---------------------------------------------------------------------------------------------------------------
// Capital and concentration
// ---------------------------------------------------------------------------------------------------------------
inline f64 liquidity_adjusted_var(f64 var, f64 position_value, f64 mean_spread, f64 spread_volatility, f64 spread_multiplier = 3.0) {
  using namespace detail_risk;
  if (!std::isfinite(var) || !std::isfinite(position_value) || !std::isfinite(mean_spread) || !std::isfinite(spread_volatility) || spread_volatility < 0.0 || !std::isfinite(spread_multiplier)) return NaN;
  return var + 0.5 * position_value * (mean_spread + spread_multiplier * spread_volatility);
}
inline f64 raroc(f64 revenue, f64 costs, f64 expected_loss, f64 economic_capital) {
  if (!std::isfinite(revenue) || !std::isfinite(costs) || !std::isfinite(expected_loss) || !detail_risk::pos(economic_capital)) return NaN;
  return (revenue - costs - expected_loss) / economic_capital;
}
inline f64 normalized_herfindahl(std::span<const double> shares) {
  using namespace detail_port;
  const std::size_t n = shares.size();
  if (n < 2 || !finite_span(shares)) return NaN;
  f64 s = 0.0, s2 = 0.0;
  for (f64 x : shares) {
    if (x < 0.0) return NaN;
    s += x;
    s2 += x * x;
  }
  if (!(s > 0.0)) return NaN;
  const f64 h = s2 / (s * s), inv = 1.0 / static_cast<f64>(n);
  return (h - inv) / (1.0 - inv);
}

// ---------------------------------------------------------------------------------------------------------------
// Market microstructure / liquidity estimators
// ---------------------------------------------------------------------------------------------------------------
inline f64 amihud_illiquidity(std::span<const double> returns, std::span<const double> volumes) {
  if (returns.size() != volumes.size()) return NaN;
  f64 s = 0.0;
  std::int64_t n = 0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (!std::isfinite(returns[i]) || !std::isfinite(volumes[i]) || !(volumes[i] > 0.0)) continue;
    s += std::fabs(returns[i]) / volumes[i];
    ++n;
  }
  return n > 0 ? s / static_cast<f64>(n) : NaN;
}
inline f64 roll_spread(std::span<const double> prices) {
  using namespace detail_risk;
  const Vec p = clean(prices);
  if (p.size() != prices.size() || p.size() < 4) return NaN;
  Vec a, b;  // price changes dp_t (t = 2..n-1) and dp_{t-1}
  for (std::size_t i = 2; i < p.size(); ++i) {
    a.push_back(p[i] - p[i - 1]);
    b.push_back(p[i - 1] - p[i - 2]);
  }
  const f64 ma = mean_of(a), mb = mean_of(b);
  f64 c = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) c += (a[i] - ma) * (b[i] - mb);
  c /= static_cast<f64>(a.size() - 1);
  return c < 0.0 ? 2.0 * std::sqrt(-c) : NaN;
}
inline f64 kyle_lambda(std::span<const double> price_changes, std::span<const double> signed_volume) {
  using namespace detail_risk;
  if (price_changes.size() != signed_volume.size() || price_changes.size() < 3) return NaN;
  if (!detail_port::finite_span(price_changes) || !detail_port::finite_span(signed_volume)) return NaN;
  const Vec dp(price_changes.begin(), price_changes.end()), q(signed_volume.begin(), signed_volume.end());
  const f64 mp = mean_of(dp), mq = mean_of(q);
  f64 cov = 0.0, var = 0.0;
  for (std::size_t i = 0; i < q.size(); ++i) {
    cov += (dp[i] - mp) * (q[i] - mq);
    var += (q[i] - mq) * (q[i] - mq);
  }
  return var > 0.0 ? cov / var : NaN;
}
inline Vec corwin_schultz_spread(std::span<const double> high, std::span<const double> low, bool floor_zero = true) {
  if (high.size() != low.size() || high.size() < 2) return Vec{};
  const std::size_t n = high.size();
  Vec o(n - 1, NaN);
  const f64 k = 3.0 - 2.0 * std::sqrt(2.0);
  for (std::size_t t = 0; t + 1 < n; ++t) {
    const f64 h0 = high[t], l0 = low[t], h1 = high[t + 1], l1 = low[t + 1];
    if (!(std::isfinite(h0) && std::isfinite(l0) && std::isfinite(h1) && std::isfinite(l1)) || !(l0 > 0.0 && l1 > 0.0 && h0 >= l0 && h1 >= l1)) continue;
    const f64 b = std::pow(std::log(h0 / l0), 2) + std::pow(std::log(h1 / l1), 2);
    const f64 g = std::pow(std::log(std::max(h0, h1) / std::min(l0, l1)), 2);
    const f64 alpha = (std::sqrt(2.0 * b) - std::sqrt(b)) / k - std::sqrt(g / k);
    f64 s = 2.0 * (std::exp(alpha) - 1.0) / (1.0 + std::exp(alpha));
    if (floor_zero && s < 0.0) s = 0.0;
    o[t] = s;
  }
  return o;
}
inline f64 abdi_ranaldo_spread(std::span<const double> close, std::span<const double> high, std::span<const double> low) {
  const std::size_t n = close.size();
  if (n < 2 || high.size() != n || low.size() != n) return NaN;
  Vec c(n), eta(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!(std::isfinite(close[i]) && std::isfinite(high[i]) && std::isfinite(low[i]) && close[i] > 0.0 && low[i] > 0.0 && high[i] >= low[i])) return NaN;
    c[i] = std::log(close[i]);
    eta[i] = 0.5 * (std::log(high[i]) + std::log(low[i]));
  }
  f64 s = 0.0;
  for (std::size_t i = 0; i + 1 < n; ++i) s += (c[i] - eta[i]) * (c[i] - eta[i + 1]);
  const f64 s2 = 4.0 * s / static_cast<f64>(n - 1);
  return std::sqrt(std::max(s2, 0.0));
}
inline f64 relative_quoted_spread(f64 bid, f64 ask) {
  if (!std::isfinite(bid) || !std::isfinite(ask) || !(bid > 0.0) || !(ask >= bid)) return NaN;
  return (ask - bid) / (0.5 * (ask + bid));
}
inline f64 relative_effective_spread(f64 trade_price, f64 mid_price, f64 side) {
  if (!std::isfinite(trade_price) || !std::isfinite(mid_price) || !(mid_price > 0.0) || !(side == 1.0 || side == -1.0)) return NaN;
  return 2.0 * side * (trade_price - mid_price) / mid_price;
}

}  // namespace scrub::math::fin
