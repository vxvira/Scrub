// Scrub math: continuous probability distributions, part 1: normal, lognormal, Student t, chi-square, F, gamma, beta,
// exponential, uniform and Weibull (pdf / logpdf / cdf / sf / ppf / isf / moments), plus critical-value and p-value helpers.
// Pure scalar functions: NaN in -> NaN out; invalid parameters or p outside [0,1] -> NaN. Densities use the saddle-point
// (Loader) algorithm for gamma/beta/chi-square/F so they stay accurate for large shapes; cdf/sf use the incomplete
// gamma/beta functions of special.hpp with full relative accuracy in both tails.
#pragma once
#include "special.hpp"

#include <string_view>
#include <tuple>

namespace scrub::math::dist {

using scrub::f64;
using scrub::i64;

namespace impl {
namespace sp = ::scrub::math::detail::special;
inline constexpr f64 kPi = 3.14159265358979323846264338327950288;
inline constexpr f64 kLn2Pi = 1.83787706640934548356065947281123527;  // ln(2 pi)
inline constexpr f64 kLnSqrt2Pi = 0.918938533204672741780329736405617639;
inline constexpr f64 kInvSqrt2Pi = 0.398942280401432677939946059934381868;
inline constexpr f64 kDblMin = 2.2250738585072014e-308;
using Stats4 = std::tuple<f64, f64, f64, f64>;

inline bool unit_p(f64 p) { return p >= 0.0 && p <= 1.0; }  // false for NaN

// exp(-z^2/2) with z^2 formed without rounding error (Veltkamp split), so the far tails keep ~1e-16 relative accuracy
inline f64 exp_neg_half_sq(f64 z) {
  const f64 c = 134217729.0 * z, zh = c - (c - z), zl = z - zh;
  return std::exp(-0.5 * zh * zh) * std::exp(-0.5 * zl * (z + zh));
}
// standard normal upper tail P(Z > z) and cdf P(Z <= z), relative error about 2e-16 down to the underflow limit
inline f64 ndtr_sf(f64 z) {
  if (z <= 1.0) return sp::ndtr_sf(z);
  if (z > 40.0) return 0.0;
  return 0.5 * exp_neg_half_sq(z) * erfcx(z / sp::kSqrt2);
}
inline f64 ndtr(f64 z) { return ndtr_sf(-z); }

// alternative hypothesis flag: 0 two-sided, 1 greater, -1 less, 2 invalid text
inline int parse_alt(std::string_view s) {
  if (s == "two-sided" || s == "two_sided" || s == "two.sided" || s == "two sided" || s == "both" || s == "!=" || s == "two") return 0;
  if (s == "greater" || s == "upper" || s == ">" || s == "right" || s == "larger") return 1;
  if (s == "less" || s == "lower" || s == "<" || s == "left" || s == "smaller") return -1;
  return 2;
}

// ln(n!) - ln(sqrt(2 pi n) (n/e)^n)
inline f64 stirlerr(f64 n) {
  if (n >= 10.0) return sp::stirling_corr(n);
  if (!(n > 0.0)) return 0.0;
  return log_gamma(n + 1.0) - ((n + 0.5) * std::log(n) - n + kLnSqrt2Pi);
}
// deviance term x ln(x/np) + np - x, accurate when x is close to np
inline f64 bd0(f64 x, f64 np) {
  if (!std::isfinite(x) || !std::isfinite(np) || np == 0.0) return NaN;
  if (std::fabs(x - np) < 0.1 * (x + np)) {
    f64 v = (x - np) / (x + np);
    f64 s = (x - np) * v;
    if (std::fabs(s) < kDblMin) return s;
    f64 ej = 2.0 * x * v;
    v *= v;
    for (int j = 1; j < 1000; ++j) {
      ej *= v;
      const f64 s1 = s + ej / (2 * j + 1);
      if (s1 == s) return s1;
      s = s1;
    }
  }
  return x * std::log(x / np) + np - x;
}
// log of exp(-lambda) lambda^x / Gamma(x+1) for real x >= 0
inline f64 ldpois_raw(f64 x, f64 lambda) {
  if (lambda == 0.0) return x == 0.0 ? 0.0 : -Inf;
  if (!std::isfinite(lambda) || x < 0.0) return -Inf;
  if (x <= lambda * kDblMin) return -lambda;
  if (lambda < x * kDblMin) return std::isfinite(x) ? -lambda + x * std::log(lambda) - log_gamma(x + 1.0) : -Inf;
  return -stirlerr(x) - bd0(x, lambda) - 0.5 * (kLn2Pi + std::log(x));
}
// log of C(n,x) p^x q^(n-x) for real n, x (p + q = 1)
inline f64 ldbinom_raw(f64 x, f64 n, f64 p, f64 q) {
  if (p == 0.0) return x == 0.0 ? 0.0 : -Inf;
  if (q == 0.0) return x == n ? 0.0 : -Inf;
  if (x == 0.0) return n == 0.0 ? 0.0 : ((p < 0.1) ? -bd0(n, n * q) - n * p : n * std::log(q));
  if (x == n) return (q < 0.1) ? -bd0(n, n * p) - n * q : n * std::log(p);
  if (x < 0.0 || x > n) return -Inf;
  const f64 lc = stirlerr(n) - stirlerr(x) - stirlerr(n - x) - bd0(x, n * p) - bd0(n - x, n * q);
  return lc - 0.5 * (kLn2Pi + std::log(x) + std::log1p(-x / n));
}
// smallest-bracket root finder for a monotone increasing f on [lo, hi]; stops at relative width 4e-16
template <class F>
inline f64 bisect_inc(F f, f64 lo, f64 hi) {
  for (int it = 0; it < 400; ++it) {
    const f64 mid = lo + 0.5 * (hi - lo);
    if (mid <= lo || mid >= hi) break;
    if (f(mid) < 0.0) lo = mid; else hi = mid;
  }
  return 0.5 * (lo + hi);
}
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// Normal
// ---------------------------------------------------------------------------------------------------------
inline f64 normpdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  const f64 z = (x - mu) / sigma;
  return impl::kInvSqrt2Pi * std::exp(-0.5 * z * z) / sigma;
}
inline f64 normlogpdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  const f64 z = (x - mu) / sigma;
  return -0.5 * z * z - impl::kLnSqrt2Pi - std::log(sigma);
}
inline f64 normcdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  return impl::ndtr((x - mu) / sigma);
}
inline f64 normsf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  return impl::ndtr_sf((x - mu) / sigma);
}
inline f64 normlogcdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  const f64 z = (x - mu) / sigma;
  if (z > 0.0) return std::log1p(-impl::ndtr_sf(z));
  if (z > -20.0) return std::log(impl::ndtr(z));
  if (std::isinf(z)) return -Inf;
  return std::log(0.5 * erfcx(-z / impl::sp::kSqrt2)) - 0.5 * z * z;
}
inline f64 normppf(f64 p, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(mu) || !(sigma > 0.0) || !impl::unit_p(p)) return NaN;
  return mu + sigma * impl::sp::ndtri(p);
}
inline f64 normisf(f64 q, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(mu) || !(sigma > 0.0) || !impl::unit_p(q)) return NaN;
  return mu - sigma * impl::sp::ndtri(q);
}
// P(a < X < b) without cancellation, either tail
inline f64 normprob(f64 a, f64 b, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(a) || is_nan(b) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  if (b <= a) return 0.0;
  const f64 za = (a - mu) / sigma, zb = (b - mu) / sigma;
  return za > 0.0 ? impl::ndtr_sf(za) - impl::ndtr_sf(zb) : impl::ndtr(zb) - impl::ndtr(za);
}
// Mills ratio sf(x)/pdf(x) of the standard normal; finite for all x (about 1/x for large x)
inline f64 mills_ratio(f64 x) {
  if (is_nan(x)) return NaN;
  return std::sqrt(0.5 * impl::kPi) * erfcx(x / impl::sp::kSqrt2);
}
// hazard rate pdf/sf of the standard normal
inline f64 normhazard(f64 x) {
  if (is_nan(x)) return NaN;
  return 1.0 / mills_ratio(x);
}
// z with P(|Z| <= z) = confidence (two-sided critical value, 1.959964 for 0.95)
inline f64 z_critical(f64 confidence = 0.95) {
  if (!(confidence >= 0.0 && confidence <= 1.0)) return NaN;
  return -impl::sp::ndtri(0.5 * (1.0 - confidence));
}
// p-value of a z statistic: alternative "two-sided", "less" or "greater"
inline f64 z_pvalue(f64 z, std::string_view alternative = "two-sided") {
  const int a = impl::parse_alt(alternative);
  if (is_nan(z) || a == 2) return NaN;
  if (a == 1) return impl::ndtr_sf(z);
  if (a == -1) return impl::ndtr(z);
  return 2.0 * impl::ndtr_sf(std::fabs(z));
}

// ---------------------------------------------------------------------------------------------------------
// Lognormal: ln X ~ Normal(mu, sigma)
// ---------------------------------------------------------------------------------------------------------
inline f64 lognormpdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  if (x <= 0.0) return 0.0;
  const f64 z = (std::log(x) - mu) / sigma;
  return impl::kInvSqrt2Pi * std::exp(-0.5 * z * z) / (x * sigma);
}
inline f64 lognormlogpdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  if (x <= 0.0) return -Inf;
  const f64 lx = std::log(x), z = (lx - mu) / sigma;
  return -0.5 * z * z - impl::kLnSqrt2Pi - std::log(sigma) - lx;
}
inline f64 lognormcdf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  if (x <= 0.0) return 0.0;
  return impl::ndtr((std::log(x) - mu) / sigma);
}
inline f64 lognormsf(f64 x, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(x) || is_nan(mu) || !(sigma > 0.0)) return NaN;
  if (x <= 0.0) return 1.0;
  return impl::ndtr_sf((std::log(x) - mu) / sigma);
}
inline f64 lognormppf(f64 p, f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(mu) || !(sigma > 0.0) || !impl::unit_p(p)) return NaN;
  return std::exp(mu + sigma * impl::sp::ndtri(p));
}
inline impl::Stats4 lognormstats(f64 mu = 0.0, f64 sigma = 1.0) {
  if (is_nan(mu) || !(sigma > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 s2 = sigma * sigma, em1 = std::expm1(s2), e = em1 + 1.0;
  return {std::exp(mu + 0.5 * s2), em1 * std::exp(2.0 * mu + s2), (e + 2.0) * std::sqrt(em1),
          std::exp(4.0 * s2) + 2.0 * std::exp(3.0 * s2) + 3.0 * e * e - 6.0};
}

// ---------------------------------------------------------------------------------------------------------
// Student t (optional location and scale)
// ---------------------------------------------------------------------------------------------------------
namespace impl {
// P(T > at) and P(T <= at) for at >= 0, each accurate on its own side
inline void t_tails(f64 at, f64 df, f64& upper, f64& lower) {
  const f64 t2 = at * at;
  f64 p, q;
  if (t2 < df) {
    sp::beta_pq(0.5, 0.5 * df, t2 / (df + t2), p, q);
    lower = 0.5 + 0.5 * p;
    upper = 0.5 * q;
  } else {
    sp::beta_pq(0.5 * df, 0.5, df / (df + t2), p, q);
    upper = 0.5 * p;
    lower = 1.0 - upper;
  }
}
inline f64 t_cdf_std(f64 t, f64 df, bool upper_tail) {
  if (is_nan(t) || !(df > 0.0)) return NaN;
  if (std::isinf(t)) return (t < 0.0) == upper_tail ? 1.0 : 0.0;
  if (std::isinf(df) || df > 1e13) return upper_tail ? ndtr_sf(t) : ndtr(t);
  f64 up, lo;
  t_tails(std::fabs(t), df, up, lo);
  if (t >= 0.0) return upper_tail ? up : lo;
  return upper_tail ? lo : up;
}
inline f64 t_ppf_std(f64 p, f64 df) {  // p in (0, 1)
  if (p == 0.5) return 0.0;
  if (p > 0.5) return -t_ppf_std(1.0 - p, df);
  if (df == 1.0) return -1.0 / std::tan(kPi * p);
  if (df == 2.0) return (2.0 * p - 1.0) / std::sqrt(2.0 * p * (1.0 - p));
  if (std::isinf(df) || df > 1e13) return sp::ndtri(p);
  if (p >= 0.25) {
    const f64 y = beta_inc_inv(0.5, 0.5 * df, 1.0 - 2.0 * p);
    return -std::sqrt(df * y / (1.0 - y));
  }
  const f64 x = beta_inc_inv(0.5 * df, 0.5, 2.0 * p);
  return -std::sqrt(df * (1.0 - x) / x);
}
inline f64 t_logpdf_std(f64 x, f64 df) {
  if (std::isinf(df)) return -0.5 * x * x - kLnSqrt2Pi;
  return -log_beta(0.5 * df, 0.5) - 0.5 * std::log(df) - 0.5 * (df + 1.0) * std::log1p(x * x / df);
}
}  // namespace impl

inline f64 tpdf(f64 x, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(loc) || !(df > 0.0) || !(scale > 0.0)) return NaN;
  const f64 z = (x - loc) / scale;
  if (std::isinf(z)) return 0.0;
  return std::exp(impl::t_logpdf_std(z, df)) / scale;
}
inline f64 tlogpdf(f64 x, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(loc) || !(df > 0.0) || !(scale > 0.0)) return NaN;
  const f64 z = (x - loc) / scale;
  return std::isinf(z) ? -Inf : impl::t_logpdf_std(z, df) - std::log(scale);
}
inline f64 tcdf(f64 x, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(loc) || !(scale > 0.0)) return NaN;
  return impl::t_cdf_std((x - loc) / scale, df, false);
}
inline f64 tsurv(f64 x, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(loc) || !(scale > 0.0)) return NaN;
  return impl::t_cdf_std((x - loc) / scale, df, true);
}
inline f64 tppf(f64 p, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(loc) || !(df > 0.0) || !(scale > 0.0) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  return loc + scale * impl::t_ppf_std(p, df);
}
inline f64 tisf(f64 q, f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(loc) || !(df > 0.0) || !(scale > 0.0) || !impl::unit_p(q)) return NaN;
  if (q == 0.0) return Inf;
  if (q == 1.0) return -Inf;
  return loc - scale * impl::t_ppf_std(q, df);
}
inline impl::Stats4 tstats(f64 df, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(loc) || !(df > 0.0) || !(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 mean = df > 1.0 ? loc : NaN;
  const f64 var = df > 2.0 ? scale * scale * df / (df - 2.0) : (df > 1.0 ? Inf : NaN);
  const f64 skew = df > 3.0 ? 0.0 : NaN;
  const f64 kurt = df > 4.0 ? 6.0 / (df - 4.0) : (df > 2.0 ? Inf : NaN);
  return {mean, var, skew, kurt};
}
// t* with P(|T| <= t*) = confidence
inline f64 t_critical(f64 df, f64 confidence = 0.95) {
  if (!(df > 0.0) || !(confidence >= 0.0 && confidence <= 1.0)) return NaN;
  if (confidence == 1.0) return Inf;
  return -impl::t_ppf_std(0.5 * (1.0 - confidence), df);
}
inline f64 t_pvalue(f64 t, f64 df, std::string_view alternative = "two-sided") {
  const int a = impl::parse_alt(alternative);
  if (is_nan(t) || !(df > 0.0) || a == 2) return NaN;
  if (a == 1) return impl::t_cdf_std(t, df, true);
  if (a == -1) return impl::t_cdf_std(t, df, false);
  return std::min(1.0, 2.0 * impl::t_cdf_std(-std::fabs(t), df, false));
}

// ---------------------------------------------------------------------------------------------------------
// Gamma family: gamma(shape, scale), chi-square(df)
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline f64 ldgamma(f64 x, f64 a, f64 scale) {  // log density, x > 0
  const f64 y = x / scale;
  if (a < 1.0) return ldpois_raw(a, y) + std::log(a / x);
  return ldpois_raw(a - 1.0, y) - std::log(scale);
}
}  // namespace impl
inline f64 gammapdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x < 0.0) return 0.0;
  if (x == 0.0) return shape < 1.0 ? Inf : (shape == 1.0 ? 1.0 / scale : 0.0);
  if (std::isinf(x)) return 0.0;
  return std::exp(impl::ldgamma(x, shape, scale));
}
inline f64 gammalogpdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x < 0.0 || std::isinf(x)) return -Inf;
  if (x == 0.0) return shape < 1.0 ? Inf : (shape == 1.0 ? -std::log(scale) : -Inf);
  return impl::ldgamma(x, shape, scale);
}
inline f64 gammacdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : gamma_p(shape, x / scale);
}
inline f64 gammasf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : gamma_q(shape, x / scale);
}
inline f64 gammappf(f64 p, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * gamma_p_inv(shape, p);
}
inline f64 gammaisf(f64 q, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * gamma_q_inv(shape, q);
}
inline impl::Stats4 gammastats(f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  return {shape * scale, shape * scale * scale, 2.0 / std::sqrt(shape), 6.0 / shape};
}
inline f64 chi2pdf(f64 x, f64 df) { return gammapdf(x, 0.5 * df, 2.0); }
inline f64 chi2logpdf(f64 x, f64 df) { return gammalogpdf(x, 0.5 * df, 2.0); }
inline f64 chi2cdf(f64 x, f64 df) { return gammacdf(x, 0.5 * df, 2.0); }
inline f64 chi2sf(f64 x, f64 df) { return gammasf(x, 0.5 * df, 2.0); }
inline f64 chi2ppf(f64 p, f64 df) { return gammappf(p, 0.5 * df, 2.0); }
inline f64 chi2isf(f64 q, f64 df) { return gammaisf(q, 0.5 * df, 2.0); }
inline impl::Stats4 chi2stats(f64 df) { return gammastats(0.5 * df, 2.0); }
// upper-tail critical value: P(X > x) = 1 - confidence
inline f64 chi2_critical(f64 df, f64 confidence = 0.95) {
  if (!(confidence >= 0.0 && confidence <= 1.0)) return NaN;
  return chi2isf(1.0 - confidence, df);
}

// ---------------------------------------------------------------------------------------------------------
// F distribution
// ---------------------------------------------------------------------------------------------------------
inline f64 fpdf(f64 x, f64 df1, f64 df2) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0)) return NaN;
  if (x < 0.0 || std::isinf(x)) return 0.0;
  if (x == 0.0) return df1 < 2.0 ? Inf : (df1 == 2.0 ? 1.0 : 0.0);
  const f64 f = 1.0 / (df2 + x * df1), q = df2 * f, p = x * df1 * f;
  if (df1 >= 2.0) return df1 * q * 0.5 * std::exp(impl::ldbinom_raw(0.5 * (df1 - 2.0), 0.5 * (df1 + df2 - 2.0), p, q));
  return df1 * df1 * q / (2.0 * p * (df1 + df2)) * std::exp(impl::ldbinom_raw(0.5 * df1, 0.5 * (df1 + df2), p, q));
}
inline f64 flogpdf(f64 x, f64 df1, f64 df2) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0)) return NaN;
  if (x < 0.0 || std::isinf(x)) return -Inf;
  if (x == 0.0) return df1 < 2.0 ? Inf : (df1 == 2.0 ? 0.0 : -Inf);
  const f64 a = 0.5 * df1, b = 0.5 * df2;
  return a * std::log(df1 / df2) + (a - 1.0) * std::log(x) - (a + b) * std::log1p(df1 * x / df2) - log_beta(a, b);
}
inline f64 fcdf(f64 x, f64 df1, f64 df2) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0)) return NaN;
  if (x <= 0.0) return 0.0;
  if (std::isinf(x)) return 1.0;
  const f64 d = df1 * x + df2;
  return df1 * x > df2 ? beta_inc_c(0.5 * df2, 0.5 * df1, df2 / d) : beta_inc(0.5 * df1, 0.5 * df2, df1 * x / d);
}
inline f64 fsf(f64 x, f64 df1, f64 df2) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0)) return NaN;
  if (x <= 0.0) return 1.0;
  if (std::isinf(x)) return 0.0;
  const f64 d = df1 * x + df2;
  return df1 * x > df2 ? beta_inc(0.5 * df2, 0.5 * df1, df2 / d) : beta_inc_c(0.5 * df1, 0.5 * df2, df1 * x / d);
}
inline f64 fppf(f64 p, f64 df1, f64 df2) {
  if (!(df1 > 0.0) || !(df2 > 0.0) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return 0.0;
  if (p == 1.0) return Inf;
  if (p <= 0.5) {
    const f64 y = beta_inc_inv(0.5 * df1, 0.5 * df2, p);
    return df2 * y / (df1 * (1.0 - y));
  }
  const f64 y1 = beta_inc_inv(0.5 * df2, 0.5 * df1, 1.0 - p);  // 1 - y
  return df2 * (1.0 - y1) / (df1 * y1);
}
inline f64 fisf(f64 q, f64 df1, f64 df2) {
  if (!(df1 > 0.0) || !(df2 > 0.0) || !impl::unit_p(q)) return NaN;
  if (q == 0.0) return Inf;
  if (q == 1.0) return 0.0;
  if (q <= 0.5) {
    const f64 y1 = beta_inc_inv(0.5 * df2, 0.5 * df1, q);
    return df2 * (1.0 - y1) / (df1 * y1);
  }
  const f64 y = beta_inc_inv(0.5 * df1, 0.5 * df2, 1.0 - q);
  return df2 * y / (df1 * (1.0 - y));
}
inline impl::Stats4 fstats(f64 df1, f64 df2) {
  if (!(df1 > 0.0) || !(df2 > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 s = df1 + df2 - 2.0;
  const f64 mean = df2 > 2.0 ? df2 / (df2 - 2.0) : Inf;
  const f64 var = df2 > 4.0 ? 2.0 * df2 * df2 * s / (df1 * (df2 - 2.0) * (df2 - 2.0) * (df2 - 4.0)) : Inf;
  const f64 skew = df2 > 6.0 ? (2.0 * df1 + df2 - 2.0) * std::sqrt(8.0 * (df2 - 4.0)) / ((df2 - 6.0) * std::sqrt(df1 * s)) : NaN;
  const f64 kurt = df2 > 8.0 ? 12.0 * (df1 * (5.0 * df2 - 22.0) * s + (df2 - 4.0) * (df2 - 2.0) * (df2 - 2.0)) /
                                   (df1 * (df2 - 6.0) * (df2 - 8.0) * s)
                             : NaN;
  return {mean, var, skew, kurt};
}
inline f64 f_critical(f64 df1, f64 df2, f64 confidence = 0.95) {
  if (!(confidence >= 0.0 && confidence <= 1.0)) return NaN;
  return fisf(1.0 - confidence, df1, df2);
}

// ---------------------------------------------------------------------------------------------------------
// Beta
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline f64 ldbeta(f64 x, f64 a, f64 b) {  // 0 < x < 1
  if (a <= 2.0 || b <= 2.0) return (a - 1.0) * std::log(x) + (b - 1.0) * std::log1p(-x) - log_beta(a, b);
  return std::log(a + b - 1.0) + ldbinom_raw(a - 1.0, a + b - 2.0, x, 1.0 - x);
}
}  // namespace impl
inline f64 betapdf(f64 x, f64 a, f64 b) {
  if (is_nan(x) || !(a > 0.0) || !(b > 0.0)) return NaN;
  if (x < 0.0 || x > 1.0) return 0.0;
  if (x == 0.0) return a < 1.0 ? Inf : (a == 1.0 ? b : 0.0);
  if (x == 1.0) return b < 1.0 ? Inf : (b == 1.0 ? a : 0.0);
  return std::exp(impl::ldbeta(x, a, b));
}
inline f64 betalogpdf(f64 x, f64 a, f64 b) {
  if (is_nan(x) || !(a > 0.0) || !(b > 0.0)) return NaN;
  if (x < 0.0 || x > 1.0) return -Inf;
  if (x == 0.0) return a < 1.0 ? Inf : (a == 1.0 ? std::log(b) : -Inf);
  if (x == 1.0) return b < 1.0 ? Inf : (b == 1.0 ? std::log(a) : -Inf);
  return impl::ldbeta(x, a, b);
}
inline f64 betacdf(f64 x, f64 a, f64 b) {
  if (is_nan(x) || !(a > 0.0) || !(b > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : (x >= 1.0 ? 1.0 : beta_inc(a, b, x));
}
inline f64 betasf(f64 x, f64 a, f64 b) {
  if (is_nan(x) || !(a > 0.0) || !(b > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : (x >= 1.0 ? 0.0 : beta_inc_c(a, b, x));
}
inline f64 betappf(f64 p, f64 a, f64 b) {
  if (!(a > 0.0) || !(b > 0.0) || !impl::unit_p(p)) return NaN;
  return beta_inc_inv(a, b, p);
}
inline f64 betaisf(f64 q, f64 a, f64 b) {
  if (!(a > 0.0) || !(b > 0.0) || !impl::unit_p(q)) return NaN;
  if (q == 0.0) return 1.0;
  if (q == 1.0) return 0.0;
  return q <= 0.5 ? 1.0 - beta_inc_inv(b, a, q) : beta_inc_inv(a, b, 1.0 - q);
}
inline impl::Stats4 betastats(f64 a, f64 b) {
  if (!(a > 0.0) || !(b > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 s = a + b;
  return {a / s, a * b / (s * s * (s + 1.0)), 2.0 * (b - a) * std::sqrt(s + 1.0) / ((s + 2.0) * std::sqrt(a * b)),
          6.0 * ((a - b) * (a - b) * (s + 1.0) - a * b * (s + 2.0)) / (a * b * (s + 2.0) * (s + 3.0))};
}

// ---------------------------------------------------------------------------------------------------------
// Exponential (rate), uniform, Weibull
// ---------------------------------------------------------------------------------------------------------
inline f64 exponpdf(f64 x, f64 rate = 1.0) {
  if (is_nan(x) || !(rate > 0.0)) return NaN;
  return x < 0.0 ? 0.0 : rate * std::exp(-rate * x);
}
inline f64 exponlogpdf(f64 x, f64 rate = 1.0) {
  if (is_nan(x) || !(rate > 0.0)) return NaN;
  return x < 0.0 ? -Inf : std::log(rate) - rate * x;
}
inline f64 exponcdf(f64 x, f64 rate = 1.0) {
  if (is_nan(x) || !(rate > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : -std::expm1(-rate * x);
}
inline f64 exponsf(f64 x, f64 rate = 1.0) {
  if (is_nan(x) || !(rate > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : std::exp(-rate * x);
}
inline f64 exponppf(f64 p, f64 rate = 1.0) {
  if (!(rate > 0.0) || !impl::unit_p(p)) return NaN;
  return -std::log1p(-p) / rate;
}
inline f64 exponisf(f64 q, f64 rate = 1.0) {
  if (!(rate > 0.0) || !impl::unit_p(q)) return NaN;
  return -std::log(q) / rate;
}
inline impl::Stats4 exponstats(f64 rate = 1.0) {
  if (!(rate > 0.0)) return {NaN, NaN, NaN, NaN};
  return {1.0 / rate, 1.0 / (rate * rate), 2.0, 6.0};
}

inline f64 uniformpdf(f64 x, f64 a = 0.0, f64 b = 1.0) {
  if (is_nan(x) || is_nan(a) || !(b > a)) return NaN;
  return (x >= a && x <= b) ? 1.0 / (b - a) : 0.0;
}
inline f64 uniformcdf(f64 x, f64 a = 0.0, f64 b = 1.0) {
  if (is_nan(x) || is_nan(a) || !(b > a)) return NaN;
  return x <= a ? 0.0 : (x >= b ? 1.0 : (x - a) / (b - a));
}
inline f64 uniformsf(f64 x, f64 a = 0.0, f64 b = 1.0) {
  if (is_nan(x) || is_nan(a) || !(b > a)) return NaN;
  return x <= a ? 1.0 : (x >= b ? 0.0 : (b - x) / (b - a));
}
inline f64 uniformppf(f64 p, f64 a = 0.0, f64 b = 1.0) {
  if (is_nan(a) || !(b > a) || !impl::unit_p(p)) return NaN;
  return a + p * (b - a);
}
inline impl::Stats4 uniformstats(f64 a = 0.0, f64 b = 1.0) {
  if (is_nan(a) || !(b > a)) return {NaN, NaN, NaN, NaN};
  return {0.5 * (a + b), (b - a) * (b - a) / 12.0, 0.0, -1.2};
}

inline f64 weibullpdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x < 0.0) return 0.0;
  if (x == 0.0) return shape < 1.0 ? Inf : (shape == 1.0 ? 1.0 / scale : 0.0);
  const f64 z = x / scale;
  return shape / scale * std::pow(z, shape - 1.0) * std::exp(-std::pow(z, shape));
}
inline f64 weibulllogpdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x < 0.0) return -Inf;
  if (x == 0.0) return shape < 1.0 ? Inf : (shape == 1.0 ? -std::log(scale) : -Inf);
  const f64 z = x / scale;
  return std::log(shape / scale) + (shape - 1.0) * std::log(z) - std::pow(z, shape);
}
inline f64 weibullcdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : -std::expm1(-std::pow(x / scale, shape));
}
inline f64 weibullsf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : std::exp(-std::pow(x / scale, shape));
}
inline f64 weibullppf(f64 p, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * std::pow(-std::log1p(-p), 1.0 / shape);
}
inline f64 weibullisf(f64 q, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * std::pow(-std::log(q), 1.0 / shape);
}
inline impl::Stats4 weibullstats(f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 g1 = gamma(1.0 + 1.0 / shape), g2 = gamma(1.0 + 2.0 / shape), g3 = gamma(1.0 + 3.0 / shape), g4 = gamma(1.0 + 4.0 / shape);
  const f64 v = g2 - g1 * g1;
  return {scale * g1, scale * scale * v, (g3 - 3.0 * g1 * g2 + 2.0 * g1 * g1 * g1) / std::pow(v, 1.5),
          (g4 - 4.0 * g1 * g3 + 6.0 * g1 * g1 * g2 - 3.0 * g1 * g1 * g1 * g1) / (v * v) - 3.0};
}

}  // namespace scrub::math::dist
