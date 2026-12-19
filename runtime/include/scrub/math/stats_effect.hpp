// Scrub math: effect sizes, confidence intervals, power analysis and multiple-comparison corrections.
// Effect sizes: Cohen's d (two-sample, one-sample, paired, from summary statistics), Hedges' g, Glass's delta, eta/omega/epsilon squared,
// Cohen's f and h, relative risk and odds-ratio intervals. Intervals: mean (t, z, summary), difference of means, proportion (Wilson,
// Clopper-Pearson, Wald, Agresti-Coull, Jeffreys), difference of proportions, Poisson rate, variance, standard deviation, correlation.
// Power: t tests (exact, noncentral t), ANOVA, chi-square, proportions; sample-size solvers. Corrections: Bonferroni, Sidak, Holm, Hochberg,
// Benjamini-Hochberg, Benjamini-Yekutieli over a series of p-values (NaN entries are skipped and stay NaN).
// Series inputs skip NaN; invalid input gives NaN in every slot.
#pragma once
#include <algorithm>
#include <numeric>
#include <span>
#include <string_view>
#include <tuple>
#include "dist_continuous2.hpp"
#include "dist_multivariate.hpp"
#include "tests_parametric.hpp"

namespace scrub::math::effect {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::is_nan;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;
namespace di = ::scrub::math::dist::impl;
namespace ti = ::scrub::math::tests::impl;

using Ci2 = std::tuple<f64, f64>;
using Ci3 = std::tuple<f64, f64, f64>;

namespace impl {
inline constexpr Ci2 nan2() { return {NaN, NaN}; }
inline constexpr Ci3 nan3() { return {NaN, NaN, NaN}; }
inline bool conf_ok(f64 c) { return c > 0.0 && c < 1.0; }
inline f64 zq(f64 conf) { return dist::normisf(0.5 * (1.0 - conf)); }  // two-sided normal quantile
inline f64 clip01(f64 v) { return std::min(1.0, std::max(0.0, v)); }
// exact Hedges small-sample correction factor J(df) = Gamma(df/2) / (sqrt(df/2) Gamma((df-1)/2))
inline f64 hedges_j(f64 df) { return std::exp(dist::impl::lgamma_ratio(0.5 * (df - 1.0), 0.5)) / std::sqrt(0.5 * df); }
// num / sqrt(var); a zero or invalid variance leaves the effect size undefined (NaN)
inline f64 over_sd(f64 num, f64 var) { return var > 0.0 && var < Inf ? num / std::sqrt(var) : NaN; }
inline bool two_samples(Span a, Span b, Vec& x, Vec& y, f64& m1, f64& v1, f64& m2, f64& v2) {
  x = ti::clean(a);
  y = ti::clean(b);
  if (x.size() < 2 || y.size() < 2) return false;
  ti::mean_var(x, m1, v1);
  ti::mean_var(y, m2, v2);
  return true;
}
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// effect sizes for means
// ---------------------------------------------------------------------------------------------------------
inline f64 cohens_d_stats(f64 mean1, f64 sd1, i64 n1, f64 mean2, f64 sd2, i64 n2) {
  if (n1 < 2 || n2 < 2 || !(sd1 >= 0.0) || !(sd2 >= 0.0) || is_nan(mean1) || is_nan(mean2)) return NaN;
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2);
  return impl::over_sd(mean1 - mean2, ((a - 1.0) * sd1 * sd1 + (b - 1.0) * sd2 * sd2) / (a + b - 2.0));
}
inline f64 cohens_d(Span a, Span b) {
  Vec x, y;
  f64 m1, v1, m2, v2;
  if (!impl::two_samples(a, b, x, y, m1, v1, m2, v2)) return NaN;
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size());
  return impl::over_sd(m1 - m2, ((n1 - 1.0) * v1 + (n2 - 1.0) * v2) / (n1 + n2 - 2.0));
}
inline f64 cohens_d_1samp(Span xs, f64 mu = 0.0) {
  const Vec x = ti::clean(xs);
  if (x.size() < 2 || is_nan(mu)) return NaN;
  f64 m, v;
  ti::mean_var(x, m, v);
  return impl::over_sd(m - mu, v);
}
inline f64 cohens_d_paired(Span a, Span b) {
  if (a.size() != b.size()) return NaN;
  Vec d;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!is_nan(a[i]) && !is_nan(b[i])) d.push_back(a[i] - b[i]);
  if (d.size() < 2) return NaN;
  f64 m, v;
  ti::mean_var(d, m, v);
  return impl::over_sd(m, v);
}
inline f64 hedges_g(Span a, Span b) {
  Vec x, y;
  f64 m1, v1, m2, v2;
  if (!impl::two_samples(a, b, x, y, m1, v1, m2, v2)) return NaN;
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size());
  return impl::over_sd(m1 - m2, ((n1 - 1.0) * v1 + (n2 - 1.0) * v2) / (n1 + n2 - 2.0)) * impl::hedges_j(n1 + n2 - 2.0);
}
inline f64 glass_delta(Span treatment, Span control) {
  Vec x, y;
  f64 m1, v1, m2, v2;
  if (!impl::two_samples(treatment, control, x, y, m1, v1, m2, v2)) return NaN;
  return impl::over_sd(m1 - m2, v2);
}
// exact confidence interval for Cohen's d by inverting the noncentral t distribution
inline Ci2 cohens_d_ci(f64 d, i64 n1, i64 n2, f64 confidence = 0.95) {
  if (is_nan(d) || n1 < 2 || n2 < 2 || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2), df = a + b - 2.0, scale = std::sqrt(1.0 / a + 1.0 / b);
  const f64 t = d / scale, alpha = 1.0 - confidence;
  // nc such that P(T <= t | nc) = target; the cdf decreases in nc
  auto solve = [&](f64 target) {
    f64 lo = t - 40.0, hi = t + 40.0;
    lo = std::max(lo, -37.0);
    hi = std::min(hi, 37.0);
    if (dist::nctcdf(t, df, lo) < target) return lo;
    if (dist::nctcdf(t, df, hi) > target) return hi;
    for (int i = 0; i < 200; ++i) {
      const f64 mid = 0.5 * (lo + hi);
      if (dist::nctcdf(t, df, mid) > target) lo = mid; else hi = mid;
      if (hi - lo < 1e-12) break;
    }
    return 0.5 * (lo + hi);
  };
  return {solve(1.0 - 0.5 * alpha) * scale, solve(0.5 * alpha) * scale};
}

// ---------------------------------------------------------------------------------------------------------
// effect sizes from ANOVA / counts
// ---------------------------------------------------------------------------------------------------------
inline f64 eta_squared(f64 f, f64 df_between, f64 df_within) {
  if (!(f >= 0.0) || !(df_between > 0.0) || !(df_within > 0.0)) return NaN;
  return std::isinf(f) ? 1.0 : df_between * f / (df_between * f + df_within);
}
inline f64 omega_squared(f64 f, f64 df_between, f64 df_within) {
  if (!(f >= 0.0) || !(df_between > 0.0) || !(df_within > 0.0)) return NaN;
  const f64 num = df_between * (f - 1.0);
  return num / (num + df_between + df_within + 1.0);
}
inline f64 epsilon_squared(f64 f, f64 df_between, f64 df_within) {
  if (!(f >= 0.0) || !(df_between > 0.0) || !(df_within > 0.0)) return NaN;
  return df_between * (f - 1.0) / (df_between * f + df_within);
}
inline f64 cohens_f(f64 eta_squared) {
  if (!(eta_squared >= 0.0 && eta_squared < 1.0)) return NaN;
  return std::sqrt(eta_squared / (1.0 - eta_squared));
}
inline f64 cohens_h(f64 p1, f64 p2) {
  if (!(p1 >= 0.0 && p1 <= 1.0 && p2 >= 0.0 && p2 <= 1.0)) return NaN;
  return 2.0 * std::asin(std::sqrt(p1)) - 2.0 * std::asin(std::sqrt(p2));
}
// 2x2 table [[a, b], [c, d]]: a and c are the cases among the exposed and the control group
inline f64 relative_risk(i64 a, i64 b, i64 c, i64 d) {
  if (a < 0 || b < 0 || c < 0 || d < 0 || a + b == 0 || c + d == 0) return NaN;
  return (static_cast<f64>(a) / static_cast<f64>(a + b)) / (static_cast<f64>(c) / static_cast<f64>(c + d));
}
inline Ci3 relative_risk_ci(i64 a, i64 b, i64 c, i64 d, f64 confidence = 0.95) {
  const f64 rr = relative_risk(a, b, c, d);
  if (is_nan(rr) || !impl::conf_ok(confidence)) return impl::nan3();
  // zero-cell conventions follow scipy / R epitools: (0, NaN) when no exposed cases, (NaN, inf) when no control cases
  if (a == 0 && c == 0) return impl::nan3();
  if (a == 0) return {rr, 0.0, NaN};
  if (c == 0) return {rr, NaN, Inf};
  const f64 se = std::sqrt(1.0 / static_cast<f64>(a) - 1.0 / static_cast<f64>(a + b) + 1.0 / static_cast<f64>(c) - 1.0 / static_cast<f64>(c + d));
  const f64 z = impl::zq(confidence);
  return {rr, rr * std::exp(-z * se), rr * std::exp(z * se)};
}
inline Ci3 odds_ratio_ci(i64 a, i64 b, i64 c, i64 d, f64 confidence = 0.95) {
  if (a < 0 || b < 0 || c < 0 || d < 0 || !impl::conf_ok(confidence)) return impl::nan3();
  if (a == 0 || b == 0 || c == 0 || d == 0) return impl::nan3();
  const f64 orr = static_cast<f64>(a) * static_cast<f64>(d) / (static_cast<f64>(b) * static_cast<f64>(c));
  const f64 se = std::sqrt(1.0 / static_cast<f64>(a) + 1.0 / static_cast<f64>(b) + 1.0 / static_cast<f64>(c) + 1.0 / static_cast<f64>(d));
  const f64 z = impl::zq(confidence);
  return {orr, orr * std::exp(-z * se), orr * std::exp(z * se)};
}

// ---------------------------------------------------------------------------------------------------------
// confidence intervals for means
// ---------------------------------------------------------------------------------------------------------
inline Ci3 mean_ci_t(Span xs, f64 confidence = 0.95) {
  const Vec x = ti::clean(xs);
  if (x.size() < 2 || !impl::conf_ok(confidence)) return impl::nan3();
  f64 m, v;
  ti::mean_var(x, m, v);
  const f64 n = static_cast<f64>(x.size()), h = dist::tisf(0.5 * (1.0 - confidence), n - 1.0) * std::sqrt(v / n);
  return {m, m - h, m + h};
}
inline Ci3 mean_ci_z(Span xs, f64 sigma, f64 confidence = 0.95) {
  const Vec x = ti::clean(xs);
  if (x.empty() || !(sigma > 0.0) || !impl::conf_ok(confidence)) return impl::nan3();
  f64 m, v;
  ti::mean_var(x, m, v);
  const f64 h = impl::zq(confidence) * sigma / std::sqrt(static_cast<f64>(x.size()));
  return {m, m - h, m + h};
}
inline Ci3 mean_ci_stats(f64 mean, f64 sd, i64 n, f64 confidence = 0.95) {
  if (n < 2 || !(sd >= 0.0) || is_nan(mean) || !impl::conf_ok(confidence)) return impl::nan3();
  const f64 nn = static_cast<f64>(n), h = dist::tisf(0.5 * (1.0 - confidence), nn - 1.0) * sd / std::sqrt(nn);
  return {mean, mean - h, mean + h};
}
// difference of means a - b; equal_var = false uses Welch's degrees of freedom
inline Ci3 mean_diff_ci(Span a, Span b, f64 confidence = 0.95, bool equal_var = false) {
  Vec x, y;
  f64 m1, v1, m2, v2;
  if (!impl::conf_ok(confidence) || !impl::two_samples(a, b, x, y, m1, v1, m2, v2)) return impl::nan3();
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size());
  f64 se, df;
  if (equal_var) {
    df = n1 + n2 - 2.0;
    se = std::sqrt(((n1 - 1.0) * v1 + (n2 - 1.0) * v2) / df * (1.0 / n1 + 1.0 / n2));
  } else {
    const f64 q1 = v1 / n1, q2 = v2 / n2;
    se = std::sqrt(q1 + q2);
    df = (q1 + q2) * (q1 + q2) / (q1 * q1 / (n1 - 1.0) + q2 * q2 / (n2 - 1.0));
  }
  const f64 h = dist::tisf(0.5 * (1.0 - confidence), df) * se, d = m1 - m2;
  return {d, d - h, d + h};
}
inline Ci3 variance_ci(Span xs, f64 confidence = 0.95) {
  const Vec x = ti::clean(xs);
  if (x.size() < 2 || !impl::conf_ok(confidence)) return impl::nan3();
  f64 m, v;
  ti::mean_var(x, m, v);
  const f64 df = static_cast<f64>(x.size()) - 1.0, a = 0.5 * (1.0 - confidence);
  return {v, df * v / dist::chi2isf(a, df), df * v / dist::chi2ppf(a, df)};
}
inline Ci3 sd_ci(Span xs, f64 confidence = 0.95) {
  const Ci3 r = variance_ci(xs, confidence);
  return {std::sqrt(std::get<0>(r)), std::sqrt(std::get<1>(r)), std::sqrt(std::get<2>(r))};
}
// Fisher z interval for a correlation coefficient r measured on n pairs
inline Ci2 corr_ci(f64 r, i64 n, f64 confidence = 0.95) {
  if (!(r >= -1.0 && r <= 1.0) || n < 4 || !impl::conf_ok(confidence)) return impl::nan2();
  if (std::fabs(r) == 1.0) return {r, r};
  const f64 z = std::atanh(r), h = impl::zq(confidence) / std::sqrt(static_cast<f64>(n) - 3.0);
  return {std::tanh(z - h), std::tanh(z + h)};
}

// ---------------------------------------------------------------------------------------------------------
// confidence intervals for proportions and rates
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline bool kn_ok(i64 k, i64 n) { return n >= 1 && k >= 0 && k <= n; }
inline Ci2 wilson(i64 k, i64 n, f64 conf) {
  const f64 nn = static_cast<f64>(n), p = static_cast<f64>(k) / nn, z = zq(conf), z2 = z * z;
  const f64 center = (p + z2 / (2.0 * nn)) / (1.0 + z2 / nn);
  const f64 half = z * std::sqrt(p * (1.0 - p) / nn + z2 / (4.0 * nn * nn)) / (1.0 + z2 / nn);
  return {k == 0 ? 0.0 : clip01(center - half), k == n ? 1.0 : clip01(center + half)};
}
}  // namespace impl
inline Ci2 prop_ci_wilson(i64 k, i64 n, f64 confidence = 0.95) {
  if (!impl::kn_ok(k, n) || !impl::conf_ok(confidence)) return impl::nan2();
  return impl::wilson(k, n, confidence);
}
inline Ci2 prop_ci_clopper_pearson(i64 k, i64 n, f64 confidence = 0.95) {
  if (!impl::kn_ok(k, n) || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 a = 0.5 * (1.0 - confidence), kk = static_cast<f64>(k), nn = static_cast<f64>(n);
  return {k == 0 ? 0.0 : dist::betappf(a, kk, nn - kk + 1.0), k == n ? 1.0 : dist::betaisf(a, kk + 1.0, nn - kk)};
}
inline Ci2 prop_ci_wald(i64 k, i64 n, f64 confidence = 0.95) {
  if (!impl::kn_ok(k, n) || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 nn = static_cast<f64>(n), p = static_cast<f64>(k) / nn, h = impl::zq(confidence) * std::sqrt(p * (1.0 - p) / nn);
  return {impl::clip01(p - h), impl::clip01(p + h)};
}
inline Ci2 prop_ci_agresti_coull(i64 k, i64 n, f64 confidence = 0.95) {
  if (!impl::kn_ok(k, n) || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 z = impl::zq(confidence), nt = static_cast<f64>(n) + z * z, pt = (static_cast<f64>(k) + 0.5 * z * z) / nt, h = z * std::sqrt(pt * (1.0 - pt) / nt);
  return {impl::clip01(pt - h), impl::clip01(pt + h)};
}
inline Ci2 prop_ci_jeffreys(i64 k, i64 n, f64 confidence = 0.95) {
  if (!impl::kn_ok(k, n) || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 a = 0.5 * (1.0 - confidence), kk = static_cast<f64>(k), nn = static_cast<f64>(n);
  return {k == 0 ? 0.0 : dist::betappf(a, kk + 0.5, nn - kk + 0.5), k == n ? 1.0 : dist::betaisf(a, kk + 0.5, nn - kk + 0.5)};
}
// difference of two proportions p1 - p2: method "newcombe" (hybrid score, default) or "wald"; returns (difference, lower, upper)
inline Ci3 prop_diff_ci(i64 x1, i64 n1, i64 x2, i64 n2, f64 confidence = 0.95, std::string_view method = "newcombe") {
  if (!impl::kn_ok(x1, n1) || !impl::kn_ok(x2, n2) || !impl::conf_ok(confidence) || (method != "newcombe" && method != "wald")) return impl::nan3();
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2), p1 = static_cast<f64>(x1) / a, p2 = static_cast<f64>(x2) / b, d = p1 - p2;
  if (method == "wald") {
    const f64 h = impl::zq(confidence) * std::sqrt(p1 * (1.0 - p1) / a + p2 * (1.0 - p2) / b);
    return {d, d - h, d + h};
  }
  const Ci2 w1 = impl::wilson(x1, n1, confidence), w2 = impl::wilson(x2, n2, confidence);
  return {d, d - std::sqrt((p1 - std::get<0>(w1)) * (p1 - std::get<0>(w1)) + (std::get<1>(w2) - p2) * (std::get<1>(w2) - p2)),
          d + std::sqrt((std::get<1>(w1) - p1) * (std::get<1>(w1) - p1) + (p2 - std::get<0>(w2)) * (p2 - std::get<0>(w2)))};
}
// exact (Garwood) interval for a Poisson mean given k observed events
inline Ci2 poisson_ci(i64 k, f64 confidence = 0.95) {
  if (k < 0 || !impl::conf_ok(confidence)) return impl::nan2();
  const f64 a = 0.5 * (1.0 - confidence), kk = static_cast<f64>(k);
  return {k == 0 ? 0.0 : 0.5 * dist::chi2ppf(a, 2.0 * kk), 0.5 * dist::chi2isf(a, 2.0 * kk + 2.0)};
}

// ---------------------------------------------------------------------------------------------------------
// power analysis
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline bool alpha_ok(f64 a) { return a > 0.0 && a < 1.0; }
// power of a t test with noncentrality nc and df degrees of freedom; alt 0 two-sided, 1 greater, -1 less
inline f64 t_power(f64 nc, f64 df, f64 alpha, int alt) {
  if (alt == 0) {
    const f64 tc = dist::tisf(0.5 * alpha, df);
    return dist::nctsf(tc, df, nc) + dist::nctcdf(-tc, df, nc);
  }
  const f64 tc = dist::tisf(alpha, df);
  return alt == 1 ? dist::nctsf(tc, df, nc) : dist::nctcdf(-tc, df, nc);
}
inline f64 normal_power(f64 shift, f64 alpha, int alt) {  // shift = effect * sqrt(effective n)
  if (alt == 0) {
    const f64 c = dist::normisf(0.5 * alpha);
    return dist::normsf(c - shift) + dist::normcdf(-c - shift);
  }
  const f64 c = dist::normisf(alpha);
  return alt == 1 ? dist::normsf(c - shift) : dist::normcdf(-c - shift);
}
// smallest x >= lo with f(x) >= target for a power curve increasing in x; NaN if never reached below hi_cap
template <class F>
inline f64 solve_size(F power, f64 target, f64 lo, f64 hi_cap) {
  if (!(target > 0.0 && target < 1.0) || is_nan(power(lo))) return NaN;
  if (power(lo) >= target) return lo;
  f64 hi = lo * 2.0;
  while (power(hi) < target) {
    lo = hi;
    hi *= 2.0;
    if (hi > hi_cap) return NaN;
  }
  for (int i = 0; i < 200 && hi - lo > 1e-10 * hi; ++i) {
    const f64 mid = 0.5 * (lo + hi);
    if (power(mid) >= target) hi = mid; else lo = mid;
  }
  return 0.5 * (lo + hi);
}
}  // namespace impl

inline f64 ttest_power_1samp(f64 d, f64 n, f64 alpha = 0.05, std::string_view alternative = "two-sided") {
  const int alt = dist::impl::parse_alt(alternative);
  if (is_nan(d) || !(n > 1.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::t_power(d * std::sqrt(n), n - 1.0, alpha, alt);
}
inline f64 ttest_power_2samp(f64 d, f64 n1, f64 alpha = 0.05, std::string_view alternative = "two-sided", f64 ratio = 1.0) {
  const int alt = dist::impl::parse_alt(alternative);
  if (is_nan(d) || !(n1 > 1.0) || !(ratio > 0.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  const f64 n2 = n1 * ratio;
  if (!(n1 + n2 > 2.0)) return NaN;
  return impl::t_power(d * std::sqrt(n1 * n2 / (n1 + n2)), n1 + n2 - 2.0, alpha, alt);
}
inline f64 ttest_samplesize_1samp(f64 d, f64 power = 0.8, f64 alpha = 0.05, std::string_view alternative = "two-sided") {
  const int alt = dist::impl::parse_alt(alternative);
  if (is_nan(d) || d == 0.0 || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::solve_size([&](f64 n) { return ttest_power_1samp(d, n, alpha, alternative); }, power, 2.0, 1e9);
}
inline f64 ttest_samplesize_2samp(f64 d, f64 power = 0.8, f64 alpha = 0.05, std::string_view alternative = "two-sided", f64 ratio = 1.0) {
  const int alt = dist::impl::parse_alt(alternative);
  if (is_nan(d) || d == 0.0 || !(ratio > 0.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::solve_size([&](f64 n) { return ttest_power_2samp(d, n, alpha, alternative, ratio); }, power, 2.0, 1e9);
}
inline f64 anova_power(f64 f, f64 n_total, i64 groups, f64 alpha = 0.05) {
  if (!(f >= 0.0) || groups < 2 || !(n_total > static_cast<f64>(groups)) || !impl::alpha_ok(alpha)) return NaN;
  const f64 k = static_cast<f64>(groups), d1 = k - 1.0, d2 = n_total - k;
  return dist::ncfsf(dist::fisf(alpha, d1, d2), d1, d2, f * f * n_total);
}
inline f64 chisq_power(f64 w, f64 n, i64 df, f64 alpha = 0.05) {
  if (!(w >= 0.0) || !(n > 0.0) || df < 1 || !impl::alpha_ok(alpha)) return NaN;
  const f64 dff = static_cast<f64>(df);
  return dist::ncx2sf(dist::chi2isf(alpha, dff), dff, w * w * n);
}
inline f64 prop_power_1samp(f64 p0, f64 p1, f64 n, f64 alpha = 0.05, std::string_view alternative = "two-sided") {
  const int alt = dist::impl::parse_alt(alternative);
  const f64 h = cohens_h(p1, p0);
  if (is_nan(h) || !(n > 0.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::normal_power(h * std::sqrt(n), alpha, alt);
}
inline f64 prop_power_2samp(f64 p1, f64 p2, f64 n1, f64 alpha = 0.05, std::string_view alternative = "two-sided", f64 ratio = 1.0) {
  const int alt = dist::impl::parse_alt(alternative);
  const f64 h = cohens_h(p1, p2);
  if (is_nan(h) || !(n1 > 0.0) || !(ratio > 0.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  const f64 n2 = n1 * ratio;
  return impl::normal_power(h * std::sqrt(n1 * n2 / (n1 + n2)), alpha, alt);
}
inline f64 prop_samplesize_1samp(f64 p0, f64 p1, f64 power = 0.8, f64 alpha = 0.05, std::string_view alternative = "two-sided") {
  const int alt = dist::impl::parse_alt(alternative);
  const f64 h = cohens_h(p1, p0);
  if (is_nan(h) || h == 0.0 || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::solve_size([&](f64 n) { return prop_power_1samp(p0, p1, n, alpha, alternative); }, power, 1e-6, 1e12);
}
inline f64 prop_samplesize_2samp(f64 p1, f64 p2, f64 power = 0.8, f64 alpha = 0.05, std::string_view alternative = "two-sided", f64 ratio = 1.0) {
  const int alt = dist::impl::parse_alt(alternative);
  const f64 h = cohens_h(p1, p2);
  if (is_nan(h) || h == 0.0 || !(ratio > 0.0) || !impl::alpha_ok(alpha) || alt == 2) return NaN;
  return impl::solve_size([&](f64 n) { return prop_power_2samp(p1, p2, n, alpha, alternative, ratio); }, power, 1e-6, 1e12);
}
// observations needed to estimate a mean to within +- margin (known sd) / a proportion within +- margin
inline f64 samplesize_mean_ci(f64 sigma, f64 margin, f64 confidence = 0.95) {
  if (!(sigma > 0.0) || !(margin > 0.0) || !impl::conf_ok(confidence)) return NaN;
  const f64 z = impl::zq(confidence);
  return z * z * sigma * sigma / (margin * margin);
}
inline f64 samplesize_prop_ci(f64 p, f64 margin, f64 confidence = 0.95) {
  if (!(p >= 0.0 && p <= 1.0) || !(margin > 0.0) || !impl::conf_ok(confidence)) return NaN;
  const f64 z = impl::zq(confidence);
  return z * z * p * (1.0 - p) / (margin * margin);
}

// ---------------------------------------------------------------------------------------------------------
// multiple-comparison corrections: adjusted p-values (same length; NaN or out-of-range entries stay NaN and are not counted)
// ---------------------------------------------------------------------------------------------------------
namespace impl {
// valid indices sorted by ascending p
inline std::vector<std::size_t> order_valid(Span p) {
  std::vector<std::size_t> idx;
  for (std::size_t i = 0; i < p.size(); ++i)
    if (p[i] >= 0.0 && p[i] <= 1.0) idx.push_back(i);
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return p[a] < p[b]; });
  return idx;
}
inline f64 sidak_one(f64 p, f64 m) { return p >= 1.0 ? 1.0 : -std::expm1(m * std::log1p(-p)); }
// step-down: adj_j = max_{i<=j} f(p_i, m - i); step-up: adj_j = min_{i>=j} f(...)
template <class F>
inline Vec step(Span p, F fac, bool down) {
  Vec out(p.size(), NaN);
  const std::vector<std::size_t> idx = order_valid(p);
  const std::size_t m = idx.size();
  if (down) {
    f64 run = 0.0;
    for (std::size_t i = 0; i < m; ++i) {
      run = std::max(run, std::min(1.0, fac(p[idx[i]], i, m)));
      out[idx[i]] = run;
    }
  } else {
    f64 run = 1.0;
    for (std::size_t i = m; i-- > 0;) {
      run = std::min(run, std::min(1.0, fac(p[idx[i]], i, m)));
      out[idx[i]] = run;
    }
  }
  return out;
}
}  // namespace impl
inline Vec bonferroni(Span ps) {
  Vec out(ps.size(), NaN);
  const std::size_t m = impl::order_valid(ps).size();
  for (std::size_t i = 0; i < ps.size(); ++i)
    if (ps[i] >= 0.0 && ps[i] <= 1.0) out[i] = std::min(1.0, ps[i] * static_cast<f64>(m));
  return out;
}
inline Vec sidak(Span ps) {
  Vec out(ps.size(), NaN);
  const f64 m = static_cast<f64>(impl::order_valid(ps).size());
  for (std::size_t i = 0; i < ps.size(); ++i)
    if (ps[i] >= 0.0 && ps[i] <= 1.0) out[i] = impl::sidak_one(ps[i], m);
  return out;
}
inline Vec holm(Span ps) { return impl::step(ps, [](f64 p, std::size_t i, std::size_t m) { return p * static_cast<f64>(m - i); }, true); }
inline Vec holm_sidak(Span ps) { return impl::step(ps, [](f64 p, std::size_t i, std::size_t m) { return impl::sidak_one(p, static_cast<f64>(m - i)); }, true); }
inline Vec hochberg(Span ps) { return impl::step(ps, [](f64 p, std::size_t i, std::size_t m) { return p * static_cast<f64>(m - i); }, false); }
inline Vec benjamini_hochberg(Span ps) { return impl::step(ps, [](f64 p, std::size_t i, std::size_t m) { return p * static_cast<f64>(m) / static_cast<f64>(i + 1); }, false); }
inline Vec benjamini_yekutieli(Span ps) {
  const std::size_t m = impl::order_valid(ps).size();
  f64 c = 0.0;
  for (std::size_t j = 1; j <= m; ++j) c += 1.0 / static_cast<f64>(j);
  return impl::step(ps, [c](f64 p, std::size_t i, std::size_t mm) { return p * static_cast<f64>(mm) / static_cast<f64>(i + 1) * c; }, false);
}

}  // namespace scrub::math::effect
