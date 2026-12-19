// Scrub math: continuous probability distributions, part 2: Cauchy, Laplace, logistic, Gumbel, Pareto, Rayleigh,
// triangular, generalised extreme value, inverse gamma, noncentral t / chi-square / F, skew normal, von Mises, Levy,
// half-normal, Maxwell, inverse Gaussian (Wald) and log-logistic. Same conventions as dist_continuous.hpp:
// NaN in -> NaN out, invalid parameters -> NaN, cdf/sf each accurate in its own tail.
#pragma once
#include "dist_continuous.hpp"

namespace scrub::math::dist {

namespace impl {
inline constexpr f64 kEulerGamma = 0.57721566490153286060651209008240243;
inline constexpr f64 kLn2 = 0.693147180559945309417232121458176568;
inline bool ok2(f64 a, f64 b) { return !is_nan(a) && b > 0.0; }  // location finite-or-inf, scale > 0
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// Cauchy
// ---------------------------------------------------------------------------------------------------------
inline f64 cauchypdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return 1.0 / (impl::kPi * scale * (1.0 + z * z));
}
inline f64 cauchylogpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return -std::log(impl::kPi * scale) - std::log1p(z * z);
}
inline f64 cauchycdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  if (z < 0.0) return std::atan(1.0 / -z) / impl::kPi;
  return 1.0 - std::atan(1.0 / z) / impl::kPi;
}
inline f64 cauchysf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return cauchycdf(2.0 * loc - x, loc, scale);
}
namespace impl {
inline f64 cauchy_q(f64 p) {  // standard Cauchy quantile, p in (0,1)
  if (p == 0.5) return 0.0;
  if (p < 0.25) return -1.0 / std::tan(kPi * p);
  if (p > 0.75) return 1.0 / std::tan(kPi * (1.0 - p));
  return std::tan(kPi * (p - 0.5));
}
}  // namespace impl
inline f64 cauchyppf(f64 p, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  return loc + scale * impl::cauchy_q(p);
}
inline f64 cauchyisf(f64 q, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  if (q == 0.0) return Inf;
  if (q == 1.0) return -Inf;
  return loc - scale * impl::cauchy_q(q);
}

// ---------------------------------------------------------------------------------------------------------
// Laplace
// ---------------------------------------------------------------------------------------------------------
inline f64 laplacepdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return std::exp(-std::fabs(x - loc) / scale) / (2.0 * scale);
}
inline f64 laplacelogpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return -std::fabs(x - loc) / scale - std::log(2.0 * scale);
}
inline f64 laplacecdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return z < 0.0 ? 0.5 * std::exp(z) : 1.0 - 0.5 * std::exp(-z);
}
inline f64 laplacesf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return z > 0.0 ? 0.5 * std::exp(-z) : 1.0 - 0.5 * std::exp(z);
}
inline f64 laplaceppf(f64 p, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  return p < 0.5 ? loc + scale * std::log(2.0 * p) : loc - scale * (impl::kLn2 + std::log1p(-p));
}
inline f64 laplaceisf(f64 q, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  return q < 0.5 ? loc - scale * std::log(2.0 * q) : loc + scale * (impl::kLn2 + std::log1p(-q));
}
inline impl::Stats4 laplacestats(f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale)) return {NaN, NaN, NaN, NaN};
  return {loc, 2.0 * scale * scale, 0.0, 3.0};
}

// ---------------------------------------------------------------------------------------------------------
// Logistic
// ---------------------------------------------------------------------------------------------------------
inline f64 logisticpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 e = std::exp(-std::fabs((x - loc) / scale));
  return e / (scale * (1.0 + e) * (1.0 + e));
}
inline f64 logisticlogpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 a = std::fabs((x - loc) / scale);
  return -a - std::log(scale) - 2.0 * std::log1p(std::exp(-a));
}
inline f64 logisticcdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return 1.0 / (1.0 + std::exp(-(x - loc) / scale));
}
inline f64 logisticsf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return 1.0 / (1.0 + std::exp((x - loc) / scale));
}
inline f64 logisticppf(f64 p, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  return loc + scale * (std::log(p) - std::log1p(-p));
}
inline f64 logisticisf(f64 q, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  return loc + scale * (std::log1p(-q) - std::log(q));
}
inline impl::Stats4 logisticstats(f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale)) return {NaN, NaN, NaN, NaN};
  return {loc, scale * scale * impl::kPi * impl::kPi / 3.0, 0.0, 1.2};
}

// ---------------------------------------------------------------------------------------------------------
// Gumbel (largest extreme value, right-skewed)
// ---------------------------------------------------------------------------------------------------------
inline f64 gumbelpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return std::exp(-z - std::exp(-z)) / scale;
}
inline f64 gumbellogpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return -z - std::exp(-z) - std::log(scale);
}
inline f64 gumbelcdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return std::exp(-std::exp(-(x - loc) / scale));
}
inline f64 gumbelsf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  return -std::expm1(-std::exp(-(x - loc) / scale));
}
inline f64 gumbelppf(f64 p, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  return loc - scale * std::log(-std::log(p));
}
inline f64 gumbelisf(f64 q, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  return loc - scale * std::log(-std::log1p(-q));
}
inline impl::Stats4 gumbelstats(f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale)) return {NaN, NaN, NaN, NaN};
  return {loc + impl::kEulerGamma * scale, scale * scale * impl::kPi * impl::kPi / 6.0, 1.1395470994046486, 2.4};
}

// ---------------------------------------------------------------------------------------------------------
// Pareto (type I): scale xm > 0 (lower bound), shape alpha > 0
// ---------------------------------------------------------------------------------------------------------
inline f64 paretopdf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x < scale ? 0.0 : shape / x * std::pow(scale / x, shape);
}
inline f64 paretologpdf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x < scale ? -Inf : std::log(shape) + shape * std::log(scale) - (shape + 1.0) * std::log(x);
}
inline f64 paretocdf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x <= scale ? 0.0 : -std::expm1(shape * std::log(scale / x));
}
inline f64 paretosf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x <= scale ? 1.0 : std::exp(shape * std::log(scale / x));
}
inline f64 paretoppf(f64 p, f64 scale, f64 shape) {
  if (!(scale > 0.0) || !(shape > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * std::exp(-std::log1p(-p) / shape);
}
inline f64 paretoisf(f64 q, f64 scale, f64 shape) {
  if (!(scale > 0.0) || !(shape > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * std::exp(-std::log(q) / shape);
}
inline impl::Stats4 paretostats(f64 scale, f64 shape) {
  if (!(scale > 0.0) || !(shape > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 a = shape;
  const f64 mean = a > 1.0 ? a * scale / (a - 1.0) : Inf;
  const f64 var = a > 2.0 ? scale * scale * a / ((a - 1.0) * (a - 1.0) * (a - 2.0)) : (a > 1.0 ? Inf : NaN);
  const f64 skew = a > 3.0 ? 2.0 * (1.0 + a) / (a - 3.0) * std::sqrt((a - 2.0) / a) : NaN;
  const f64 kurt = a > 4.0 ? 6.0 * (a * a * a + a * a - 6.0 * a - 2.0) / (a * (a - 3.0) * (a - 4.0)) : NaN;
  return {mean, var, skew, kurt};
}

// ---------------------------------------------------------------------------------------------------------
// Rayleigh
// ---------------------------------------------------------------------------------------------------------
inline f64 rayleighpdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x < 0.0 ? 0.0 : x / (scale * scale) * std::exp(-0.5 * x * x / (scale * scale));
}
inline f64 rayleighcdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : -std::expm1(-0.5 * x * x / (scale * scale));
}
inline f64 rayleighsf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : std::exp(-0.5 * x * x / (scale * scale));
}
inline f64 rayleighppf(f64 p, f64 scale = 1.0) {
  if (!(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * std::sqrt(-2.0 * std::log1p(-p));
}
inline f64 rayleighisf(f64 q, f64 scale = 1.0) {
  if (!(scale > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * std::sqrt(-2.0 * std::log(q));
}
inline impl::Stats4 rayleighstats(f64 scale = 1.0) {
  if (!(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 pi = impl::kPi;
  return {scale * std::sqrt(0.5 * pi), 0.5 * (4.0 - pi) * scale * scale, 2.0 * std::sqrt(pi) * (pi - 3.0) / std::pow(4.0 - pi, 1.5),
          -(6.0 * pi * pi - 24.0 * pi + 16.0) / ((4.0 - pi) * (4.0 - pi))};
}

// ---------------------------------------------------------------------------------------------------------
// Triangular: minimum a, mode c, maximum b
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline bool tri_ok(f64 a, f64 c, f64 b) { return a < b && c >= a && c <= b; }
}
inline f64 triangularpdf(f64 x, f64 a, f64 c, f64 b) {
  if (is_nan(x) || !impl::tri_ok(a, c, b)) return NaN;
  if (x < a || x > b) return 0.0;
  if (x < c) return 2.0 * (x - a) / ((b - a) * (c - a));
  if (x == c) return 2.0 / (b - a);
  return 2.0 * (b - x) / ((b - a) * (b - c));
}
inline f64 triangularcdf(f64 x, f64 a, f64 c, f64 b) {
  if (is_nan(x) || !impl::tri_ok(a, c, b)) return NaN;
  if (x <= a) return 0.0;
  if (x >= b) return 1.0;
  if (x <= c) return (x - a) * (x - a) / ((b - a) * (c - a));
  return 1.0 - (b - x) * (b - x) / ((b - a) * (b - c));
}
inline f64 triangularsf(f64 x, f64 a, f64 c, f64 b) {
  if (is_nan(x) || !impl::tri_ok(a, c, b)) return NaN;
  if (x <= a) return 1.0;
  if (x >= b) return 0.0;
  if (x <= c) return 1.0 - (x - a) * (x - a) / ((b - a) * (c - a));
  return (b - x) * (b - x) / ((b - a) * (b - c));
}
inline f64 triangularppf(f64 p, f64 a, f64 c, f64 b) {
  if (!impl::tri_ok(a, c, b) || !impl::unit_p(p)) return NaN;
  if (p < (c - a) / (b - a)) return a + std::sqrt(p * (b - a) * (c - a));
  return b - std::sqrt((1.0 - p) * (b - a) * (b - c));
}
inline impl::Stats4 triangularstats(f64 a, f64 c, f64 b) {
  if (!impl::tri_ok(a, c, b)) return {NaN, NaN, NaN, NaN};
  const f64 q = a * a + b * b + c * c - a * b - a * c - b * c;
  return {(a + b + c) / 3.0, q / 18.0, std::sqrt(2.0) * (a + b - 2.0 * c) * (2.0 * a - b - c) * (a - 2.0 * b + c) / (5.0 * std::pow(q, 1.5)), -0.6};
}

// ---------------------------------------------------------------------------------------------------------
// Generalised extreme value: shape xi (xi > 0 heavy tail / Frechet, xi = 0 Gumbel, xi < 0 Weibull), loc, scale
// ---------------------------------------------------------------------------------------------------------
namespace impl {
// t = (1 + xi z)^(-1/xi); sets in_support = false outside the support
inline f64 gev_t(f64 z, f64 xi, bool& in_support) {
  in_support = true;
  if (std::fabs(xi) < 1e-12) return std::exp(-z);
  const f64 s = xi * z;
  if (s <= -1.0) { in_support = false; return xi > 0.0 ? Inf : 0.0; }
  return std::exp(-std::log1p(s) / xi);
}
}  // namespace impl
inline f64 gevpdf(f64 x, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(shape) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  bool in;
  const f64 t = impl::gev_t(z, shape, in);
  if (!in) return 0.0;
  if (std::isinf(t)) return 0.0;
  return std::exp((shape + 1.0) * std::log(t) - t) / scale;
}
inline f64 gevlogpdf(f64 x, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(shape) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  bool in;
  const f64 t = impl::gev_t(z, shape, in);
  if (!in || std::isinf(t)) return -Inf;
  return (shape + 1.0) * std::log(t) - t - std::log(scale);
}
inline f64 gevcdf(f64 x, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(shape) || !impl::ok2(loc, scale)) return NaN;
  bool in;
  const f64 t = impl::gev_t((x - loc) / scale, shape, in);
  if (!in) return shape > 0.0 ? 0.0 : 1.0;
  return std::exp(-t);
}
inline f64 gevsf(f64 x, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(shape) || !impl::ok2(loc, scale)) return NaN;
  bool in;
  const f64 t = impl::gev_t((x - loc) / scale, shape, in);
  if (!in) return shape > 0.0 ? 1.0 : 0.0;
  return -std::expm1(-t);
}
namespace impl {
inline f64 gev_from_l(f64 l, f64 xi, f64 loc, f64 scale) {  // l = -ln(p) = t
  if (std::fabs(xi) < 1e-12) return loc - scale * std::log(l);
  return loc + scale * std::expm1(-xi * std::log(l)) / xi;
}
}  // namespace impl
inline f64 gevppf(f64 p, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(shape) || !impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  return impl::gev_from_l(-std::log(p), shape, loc, scale);
}
inline f64 gevisf(f64 q, f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(shape) || !impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  return impl::gev_from_l(-std::log1p(-q), shape, loc, scale);
}
inline impl::Stats4 gevstats(f64 shape, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(shape) || !impl::ok2(loc, scale)) return {NaN, NaN, NaN, NaN};
  const f64 xi = shape;
  if (std::fabs(xi) < 1e-9) return {loc + impl::kEulerGamma * scale, scale * scale * impl::kPi * impl::kPi / 6.0, 1.1395470994046486, 2.4};
  const f64 g1 = xi < 1.0 ? gamma(1.0 - xi) : NaN, g2 = xi < 0.5 ? gamma(1.0 - 2.0 * xi) : NaN;
  const f64 g3 = xi < 1.0 / 3.0 ? gamma(1.0 - 3.0 * xi) : NaN, g4 = xi < 0.25 ? gamma(1.0 - 4.0 * xi) : NaN;
  const f64 mean = xi < 1.0 ? loc + scale * (g1 - 1.0) / xi : Inf;
  const f64 var = xi < 0.5 ? scale * scale * (g2 - g1 * g1) / (xi * xi) : Inf;
  const f64 v = g2 - g1 * g1;
  const f64 skew = (xi > 0.0 ? 1.0 : -1.0) * (g3 - 3.0 * g1 * g2 + 2.0 * g1 * g1 * g1) / std::pow(v, 1.5);
  const f64 kurt = (g4 - 4.0 * g1 * g3 + 6.0 * g1 * g1 * g2 - 3.0 * g1 * g1 * g1 * g1) / (v * v) - 3.0;
  return {mean, var, skew, kurt};
}

// ---------------------------------------------------------------------------------------------------------
// Inverse gamma (shape a, scale b): 1/X ~ Gamma(a, 1/b)
// ---------------------------------------------------------------------------------------------------------
inline f64 invgammapdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x <= 0.0 || std::isinf(x)) return 0.0;
  return std::exp(impl::ldgamma(scale / x, shape, 1.0) + std::log(scale) - 2.0 * std::log(x));
}
inline f64 invgammalogpdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  if (x <= 0.0 || std::isinf(x)) return -Inf;
  return impl::ldgamma(scale / x, shape, 1.0) + std::log(scale) - 2.0 * std::log(x);
}
inline f64 invgammacdf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : gamma_q(shape, scale / x);
}
inline f64 invgammasf(f64 x, f64 shape, f64 scale = 1.0) {
  if (is_nan(x) || !(shape > 0.0) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : gamma_p(shape, scale / x);
}
inline f64 invgammappf(f64 p, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale / gamma_q_inv(shape, p);
}
inline f64 invgammaisf(f64 q, f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0) || !impl::unit_p(q)) return NaN;
  return scale / gamma_p_inv(shape, q);
}
inline impl::Stats4 invgammastats(f64 shape, f64 scale = 1.0) {
  if (!(shape > 0.0) || !(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 a = shape;
  return {a > 1.0 ? scale / (a - 1.0) : Inf, a > 2.0 ? scale * scale / ((a - 1.0) * (a - 1.0) * (a - 2.0)) : Inf,
          a > 3.0 ? 4.0 * std::sqrt(a - 2.0) / (a - 3.0) : NaN, a > 4.0 ? 6.0 * (5.0 * a - 11.0) / ((a - 3.0) * (a - 4.0)) : NaN};
}

// ---------------------------------------------------------------------------------------------------------
// Noncentral t (AS 243 series, accurate to about 1e-14 absolute), noncentral chi-square and noncentral F
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline f64 nct_cdf_raw(f64 t, f64 df, f64 delta) {  // P(T <= t)
  if (is_nan(t) || is_nan(delta) || !(df > 0.0) || std::isinf(delta)) return NaN;
  if (std::isinf(t)) return t < 0.0 ? 0.0 : 1.0;
  if (delta == 0.0) return t_cdf_std(t, df, false);
  const bool neg = t < 0.0;
  const f64 tt = neg ? -t : t, del = neg ? -delta : delta;
  if (df > 4e5 || del * del > 2.0 * kLn2 * 1021.0) {  // normal approximation of Abramowitz & Stegun 26.7.10
    const f64 s = 1.0 / (4.0 * df);
    const f64 v = ndtr((tt * (1.0 - s) - del) / std::sqrt(1.0 + tt * tt * 2.0 * s));
    return neg ? 1.0 - v : v;
  }
  f64 x = t * t;
  x = x / (x + df);
  f64 tnc = 0.0;
  if (x > 0.0) {
    const f64 lambda = del * del;
    f64 p = 0.5 * std::exp(-0.5 * lambda);
    f64 q = std::sqrt(2.0 / kPi) * p * del;
    f64 s = 0.5 - p;
    if (s < 1e-7) s = -0.5 * std::expm1(-0.5 * lambda);
    f64 a = 0.5;
    const f64 b = 0.5 * df;
    const f64 rxb = std::pow(1.0 - x, b);
    const f64 albeta = 0.5 * std::log(kPi) + log_gamma(b) - log_gamma(0.5 + b);
    f64 xodd = beta_inc(a, b, x);
    f64 godd = 2.0 * rxb * std::exp(a * std::log(x) - albeta);
    const f64 tnc0 = b * x;
    f64 xeven = (tnc0 < 2.2e-16) ? tnc0 : 1.0 - rxb;
    f64 geven = tnc0 * rxb;
    tnc = p * xodd + q * xeven;
    for (int it = 1; it <= 100000; ++it) {
      a += 1.0;
      xodd -= godd;
      xeven -= geven;
      godd *= x * (a + b - 1.0) / a;
      geven *= x * (a + b - 0.5) / (a + 0.5);
      p *= lambda / (2.0 * it);
      q *= lambda / (2.0 * it + 1.0);
      tnc += p * xodd + q * xeven;
      s -= p;
      if (s < -1e-10) break;
      if (s >= 0.0 && std::fabs(2.0 * s * (xodd - godd)) < 1e-16) break;
    }
  }
  tnc += ndtr(-del);
  tnc = std::min(tnc, 1.0);
  return neg ? 1.0 - tnc : tnc;
}
// solve increasing cdf(x) = p over the reals (bracket by doubling, then bisect)
template <class C>
inline f64 invert_real(C cdf, f64 p, f64 guess, f64 step) {
  f64 lo = guess - step, hi = guess + step;
  for (int i = 0; i < 2000 && cdf(lo) > p; ++i) { step *= 2.0; lo = guess - step; }
  for (int i = 0; i < 2000 && cdf(hi) < p; ++i) { step *= 2.0; hi = guess + step; }
  return bisect_inc([&](f64 x) { return cdf(x) - p; }, lo, hi);
}
}  // namespace impl
inline f64 nctcdf(f64 x, f64 df, f64 nc) { return impl::nct_cdf_raw(x, df, nc); }
inline f64 nctsf(f64 x, f64 df, f64 nc) {
  const f64 c = impl::nct_cdf_raw(x, df, nc);
  return is_nan(c) ? NaN : 1.0 - c;
}
inline f64 nctpdf(f64 x, f64 df, f64 nc) {
  if (is_nan(x) || is_nan(nc) || !(df > 0.0) || std::isinf(nc)) return NaN;
  if (std::isinf(x)) return 0.0;
  if (std::fabs(x) <= std::sqrt(df * 2.220446049250313e-16))
    return std::exp(log_gamma(0.5 * (df + 1.0)) - log_gamma(0.5 * df) - 0.5 * (std::log(impl::kPi) + std::log(df) + nc * nc));
  const f64 d = impl::nct_cdf_raw(x * std::sqrt((df + 2.0) / df), df + 2.0, nc) - impl::nct_cdf_raw(x, df, nc);
  return df / std::fabs(x) * std::fabs(d);
}
inline f64 nctppf(f64 p, f64 df, f64 nc) {
  if (is_nan(nc) || !(df > 0.0) || std::isinf(nc) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  return impl::invert_real([&](f64 x) { return impl::nct_cdf_raw(x, df, nc); }, p, nc, 1.0);
}

namespace impl {
// sum_j Poisson(j; lam) * term(j): start at the Poisson mode and walk both ways until the weights are negligible
template <class G>
inline f64 poisson_mix(f64 lam, G term) {
  if (lam == 0.0) return term(0);
  const f64 j0 = std::floor(lam);
  const f64 w0 = std::exp(ldpois_raw(j0, lam));
  f64 total = w0 * term(static_cast<i64>(j0));
  f64 w = w0;
  for (i64 j = static_cast<i64>(j0) + 1; j < static_cast<i64>(j0) + 1000000; ++j) {
    w *= lam / static_cast<f64>(j);
    const f64 add = w * term(j);
    total += add;
    if (w < 1e-18 * total && j > lam) break;
  }
  w = w0;
  for (i64 j = static_cast<i64>(j0); j >= 1; --j) {
    w *= static_cast<f64>(j) / lam;
    const f64 add = w * term(j - 1);
    total += add;
    if (w < 1e-18 * total) break;
  }
  return total;
}
}  // namespace impl
inline f64 ncx2pdf(f64 x, f64 df, f64 nc) {
  if (is_nan(x) || !(df > 0.0) || !(nc >= 0.0) || std::isinf(nc)) return NaN;
  if (x < 0.0 || std::isinf(x)) return 0.0;
  if (x == 0.0) return df < 2.0 ? Inf : (df == 2.0 ? 0.5 * std::exp(-0.5 * nc) : 0.0);
  return impl::poisson_mix(0.5 * nc, [&](i64 j) { return chi2pdf(x, df + 2.0 * static_cast<f64>(j)); });
}
inline f64 ncx2cdf(f64 x, f64 df, f64 nc) {
  if (is_nan(x) || !(df > 0.0) || !(nc >= 0.0) || std::isinf(nc)) return NaN;
  if (x <= 0.0) return 0.0;
  if (std::isinf(x)) return 1.0;
  return std::min(1.0, impl::poisson_mix(0.5 * nc, [&](i64 j) { return gamma_p(0.5 * df + static_cast<f64>(j), 0.5 * x); }));
}
inline f64 ncx2sf(f64 x, f64 df, f64 nc) {
  if (is_nan(x) || !(df > 0.0) || !(nc >= 0.0) || std::isinf(nc)) return NaN;
  if (x <= 0.0) return 1.0;
  if (std::isinf(x)) return 0.0;
  return std::min(1.0, impl::poisson_mix(0.5 * nc, [&](i64 j) { return gamma_q(0.5 * df + static_cast<f64>(j), 0.5 * x); }));
}
inline f64 ncfcdf(f64 x, f64 df1, f64 df2, f64 nc) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0) || !(nc >= 0.0) || std::isinf(nc)) return NaN;
  if (x <= 0.0) return 0.0;
  if (std::isinf(x)) return 1.0;
  const f64 y = df1 * x / (df1 * x + df2);
  return std::min(1.0, impl::poisson_mix(0.5 * nc, [&](i64 j) { return beta_inc(0.5 * df1 + static_cast<f64>(j), 0.5 * df2, y); }));
}
inline f64 ncfsf(f64 x, f64 df1, f64 df2, f64 nc) {
  if (is_nan(x) || !(df1 > 0.0) || !(df2 > 0.0) || !(nc >= 0.0) || std::isinf(nc)) return NaN;
  if (x <= 0.0) return 1.0;
  if (std::isinf(x)) return 0.0;
  const f64 y = df1 * x / (df1 * x + df2);
  return std::min(1.0, impl::poisson_mix(0.5 * nc, [&](i64 j) { return beta_inc_c(0.5 * df1 + static_cast<f64>(j), 0.5 * df2, y); }));
}

// ---------------------------------------------------------------------------------------------------------
// Skew normal (shape alpha, location, scale)
// ---------------------------------------------------------------------------------------------------------
inline f64 skewnormpdf(f64 x, f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(alpha) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return 2.0 * impl::kInvSqrt2Pi * std::exp(-0.5 * z * z) * impl::ndtr(alpha * z) / scale;
}
inline f64 skewnormlogpdf(f64 x, f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(alpha) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return std::log(2.0) - 0.5 * z * z - impl::kLnSqrt2Pi - std::log(scale) + normlogcdf(alpha * z);
}
namespace impl {
// P(Z <= z) for z <= 0, alpha > 0: 2 * integral of phi(t) Phi(alpha t) over (-inf, z], by panelled Gauss-Legendre in u = z - t.
// The integrand is positive and log-concave, so this keeps full relative accuracy deep in the thin left tail.
inline f64 sn_left_tail(f64 z, f64 alpha) {
  f64 xs[18], ws[18];
  sp::gauss_legendre18(xs, ws);
  const f64 g = std::max(-z + alpha * std::exp(normlogpdf(alpha * z) - normlogcdf(alpha * z)), 1.0);  // log-slope at z
  const f64 w = 1.0 / g, top = 45.0 / g;
  const f64 lf0 = normlogpdf(z) + normlogcdf(alpha * z);
  f64 total = 0.0;
  for (f64 a = 0.0; a < top; a += w) {
    f64 s = 0.0;
    for (int j = 0; j < 18; ++j) {
      const f64 t = z - (a + w * xs[j]);
      s += ws[j] * std::exp(normlogpdf(t) + normlogcdf(alpha * t) - lf0);
    }
    total += s * w;
  }
  return std::min(1.0, 2.0 * std::exp(lf0) * total);
}
inline f64 sn_cdf_pos(f64 z, f64 alpha) {  // alpha >= 0
  if (std::isinf(z)) return z < 0.0 ? 0.0 : 1.0;
  if (alpha == 0.0) return ndtr(z);
  if (z < 0.0) return sn_left_tail(z, alpha);
  return std::max(0.0, ndtr(z) - 2.0 * owens_t(z, alpha));
}
inline f64 sn_sf_pos(f64 z, f64 alpha) {
  if (std::isinf(z)) return z < 0.0 ? 1.0 : 0.0;
  if (alpha == 0.0) return ndtr_sf(z);
  if (z < 0.0) return 1.0 - sn_left_tail(z, alpha);
  return std::min(1.0, ndtr_sf(z) + 2.0 * owens_t(z, alpha));
}
}  // namespace impl
inline f64 skewnormcdf(f64 x, f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(alpha) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return alpha >= 0.0 ? impl::sn_cdf_pos(z, alpha) : impl::sn_sf_pos(-z, -alpha);
}
inline f64 skewnormsf(f64 x, f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || is_nan(alpha) || !impl::ok2(loc, scale)) return NaN;
  const f64 z = (x - loc) / scale;
  return alpha >= 0.0 ? impl::sn_sf_pos(z, alpha) : impl::sn_cdf_pos(-z, -alpha);
}
inline f64 skewnormppf(f64 p, f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(alpha) || !impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  const f64 z = impl::invert_real([&](f64 t) { return p <= 0.5 ? skewnormcdf(t, alpha) : 1.0 - skewnormsf(t, alpha); }, p, impl::sp::ndtri(p), 1.0);
  return loc + scale * z;
}
inline impl::Stats4 skewnormstats(f64 alpha, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(alpha) || !impl::ok2(loc, scale)) return {NaN, NaN, NaN, NaN};
  const f64 d = alpha / std::sqrt(1.0 + alpha * alpha), m = d * std::sqrt(2.0 / impl::kPi), v = 1.0 - m * m;
  return {loc + scale * m, scale * scale * v, 0.5 * (4.0 - impl::kPi) * m * m * m / std::pow(v, 1.5),
          2.0 * (impl::kPi - 3.0) * m * m * m * m / (v * v)};
}

// ---------------------------------------------------------------------------------------------------------
// von Mises (circular normal) on the circle, concentration kappa >= 0, mean direction mu
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline f64 vm_i0e(f64 k) {  // exp(-k) I0(k), k >= 0
  if (k <= 30.0) {
    const f64 q = 0.25 * k * k;
    f64 term = 1.0, sum = 1.0;
    for (int j = 1; j < 400; ++j) {
      term *= q / (static_cast<f64>(j) * static_cast<f64>(j));
      sum += term;
      if (term < 1e-17 * sum) break;
    }
    return sum * std::exp(-k);
  }
  f64 term = 1.0, sum = 1.0;
  for (int j = 1; j < 60; ++j) {
    const f64 nt = term * (2.0 * j - 1.0) * (2.0 * j - 1.0) / (8.0 * k * j);
    if (nt > term) break;
    term = nt;
    sum += term;
    if (term < 1e-17) break;
  }
  return sum / std::sqrt(2.0 * kPi * k);
}
// integral of exp(kappa (cos t - 1)) over [lo, hi] within [-pi, pi]
inline f64 vm_int(f64 kappa, f64 lo, f64 hi) {
  if (hi <= lo) return 0.0;
  f64 xs[18], ws[18];
  sp::gauss_legendre18(xs, ws);
  const f64 h = std::min(1.0, 2.0 / std::sqrt(std::max(kappa, 1e-12)));
  const int panels = std::max(1, static_cast<int>(std::ceil((hi - lo) / h)));
  const f64 w = (hi - lo) / panels;
  f64 total = 0.0;
  for (int k = 0; k < panels; ++k) {
    const f64 a = lo + k * w;
    f64 s = 0.0;
    for (int j = 0; j < 18; ++j) {
      const f64 t = a + w * xs[j], sn = std::sin(0.5 * t);
      s += ws[j] * std::exp(-2.0 * kappa * sn * sn);
    }
    total += s * w;
  }
  return total;
}
inline f64 vm_cdf(f64 x, f64 kappa, f64 mu, bool upper) {
  const f64 z = x - mu;
  const f64 turns = std::round(z / (2.0 * kPi));
  const f64 r = z - turns * 2.0 * kPi;
  const f64 norm = 2.0 * kPi * vm_i0e(kappa);
  if (!upper) return vm_int(kappa, -kPi, r) / norm + turns;
  return vm_int(kappa, r, kPi) / norm - turns;
}
}  // namespace impl
inline f64 vonmisespdf(f64 x, f64 kappa, f64 mu = 0.0) {
  if (is_nan(x) || is_nan(mu) || !(kappa >= 0.0) || std::isinf(kappa)) return NaN;
  const f64 sn = std::sin(0.5 * (x - mu));
  return std::exp(-2.0 * kappa * sn * sn) / (2.0 * impl::kPi * impl::vm_i0e(kappa));
}
inline f64 vonmiseslogpdf(f64 x, f64 kappa, f64 mu = 0.0) {
  if (is_nan(x) || is_nan(mu) || !(kappa >= 0.0) || std::isinf(kappa)) return NaN;
  const f64 sn = std::sin(0.5 * (x - mu));
  return -2.0 * kappa * sn * sn - std::log(2.0 * impl::kPi * impl::vm_i0e(kappa));
}
inline f64 vonmisescdf(f64 x, f64 kappa, f64 mu = 0.0) {
  if (is_nan(x) || is_nan(mu) || !(kappa >= 0.0) || std::isinf(kappa) || std::isinf(x)) return NaN;
  return impl::vm_cdf(x, kappa, mu, false);
}
inline f64 vonmisessf(f64 x, f64 kappa, f64 mu = 0.0) {
  if (is_nan(x) || is_nan(mu) || !(kappa >= 0.0) || std::isinf(kappa) || std::isinf(x)) return NaN;
  return impl::vm_cdf(x, kappa, mu, true);
}

// ---------------------------------------------------------------------------------------------------------
// Levy (stable with alpha = 1/2), half-normal, Maxwell, inverse Gaussian (Wald), log-logistic
// ---------------------------------------------------------------------------------------------------------
inline f64 levypdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 d = x - loc;
  if (d <= 0.0 || std::isinf(d)) return 0.0;
  return std::sqrt(scale / (2.0 * impl::kPi)) * std::exp(-0.5 * scale / d) / (d * std::sqrt(d));
}
inline f64 levylogpdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 d = x - loc;
  if (d <= 0.0 || std::isinf(d)) return -Inf;
  return 0.5 * std::log(scale / (2.0 * impl::kPi)) - 0.5 * scale / d - 1.5 * std::log(d);
}
inline f64 levycdf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 d = x - loc;
  return d <= 0.0 ? 0.0 : erfc(std::sqrt(0.5 * scale / d));
}
inline f64 levysf(f64 x, f64 loc = 0.0, f64 scale = 1.0) {
  if (is_nan(x) || !impl::ok2(loc, scale)) return NaN;
  const f64 d = x - loc;
  return d <= 0.0 ? 1.0 : erf(std::sqrt(0.5 * scale / d));
}
inline f64 levyppf(f64 p, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return loc;
  const f64 w = p > 0.5 ? erfinv(1.0 - p) : erfcinv(p);
  return loc + 0.5 * scale / (w * w);
}
inline f64 levyisf(f64 q, f64 loc = 0.0, f64 scale = 1.0) {
  if (!impl::ok2(loc, scale) || !impl::unit_p(q)) return NaN;
  if (q == 1.0) return loc;
  const f64 w = q <= 0.5 ? erfinv(q) : erfcinv(1.0 - q);
  return loc + 0.5 * scale / (w * w);
}

inline f64 halfnormpdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x < 0.0 ? 0.0 : 2.0 * normpdf(x, 0.0, scale);
}
inline f64 halfnormcdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : erf(x / (scale * impl::sp::kSqrt2));
}
inline f64 halfnormsf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : erfc(x / (scale * impl::sp::kSqrt2));
}
inline f64 halfnormppf(f64 p, f64 scale = 1.0) {
  if (!(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * impl::sp::kSqrt2 * (p < 0.5 ? erfinv(p) : erfcinv(1.0 - p));
}
inline f64 halfnormisf(f64 q, f64 scale = 1.0) {
  if (!(scale > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * impl::sp::kSqrt2 * (q < 0.5 ? erfcinv(q) : erfinv(1.0 - q));
}
inline impl::Stats4 halfnormstats(f64 scale = 1.0) {
  if (!(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 pi = impl::kPi;
  return {scale * std::sqrt(2.0 / pi), scale * scale * (1.0 - 2.0 / pi), std::sqrt(2.0) * (4.0 - pi) / std::pow(pi - 2.0, 1.5),
          8.0 * (pi - 3.0) / ((pi - 2.0) * (pi - 2.0))};
}

inline f64 maxwellpdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  if (x < 0.0 || std::isinf(x)) return 0.0;
  const f64 z = x / scale;
  return std::sqrt(2.0 / impl::kPi) * z * z * std::exp(-0.5 * z * z) / scale;
}
inline f64 maxwellcdf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  const f64 z = x / scale;
  return x <= 0.0 ? 0.0 : gamma_p(1.5, 0.5 * z * z);
}
inline f64 maxwellsf(f64 x, f64 scale = 1.0) {
  if (is_nan(x) || !(scale > 0.0)) return NaN;
  const f64 z = x / scale;
  return x <= 0.0 ? 1.0 : gamma_q(1.5, 0.5 * z * z);
}
inline f64 maxwellppf(f64 p, f64 scale = 1.0) {
  if (!(scale > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * std::sqrt(2.0 * gamma_p_inv(1.5, p));
}
inline impl::Stats4 maxwellstats(f64 scale = 1.0) {
  if (!(scale > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 pi = impl::kPi;
  return {2.0 * scale * std::sqrt(2.0 / pi), scale * scale * (3.0 * pi - 8.0) / pi, 2.0 * std::sqrt(2.0) * (16.0 - 5.0 * pi) / std::pow(3.0 * pi - 8.0, 1.5),
          4.0 * (-96.0 + 40.0 * pi - 3.0 * pi * pi) / ((3.0 * pi - 8.0) * (3.0 * pi - 8.0))};
}

// inverse Gaussian with mean mu and shape lambda
inline f64 waldpdf(f64 x, f64 mean, f64 shape) {
  if (is_nan(x) || !(mean > 0.0) || !(shape > 0.0)) return NaN;
  if (x <= 0.0 || std::isinf(x)) return 0.0;
  const f64 d = x - mean;
  return std::sqrt(shape / (2.0 * impl::kPi * x * x * x)) * std::exp(-shape * d * d / (2.0 * mean * mean * x));
}
inline f64 waldcdf(f64 x, f64 mean, f64 shape) {
  if (is_nan(x) || !(mean > 0.0) || !(shape > 0.0)) return NaN;
  if (x <= 0.0) return 0.0;
  if (std::isinf(x)) return 1.0;
  const f64 r = std::sqrt(shape / x);
  return impl::ndtr(r * (x / mean - 1.0)) + std::exp(2.0 * shape / mean + normlogcdf(-r * (x / mean + 1.0)));
}
inline f64 waldsf(f64 x, f64 mean, f64 shape) {
  if (is_nan(x) || !(mean > 0.0) || !(shape > 0.0)) return NaN;
  if (x <= 0.0) return 1.0;
  if (std::isinf(x)) return 0.0;
  const f64 r = std::sqrt(shape / x);
  return std::max(0.0, impl::ndtr_sf(r * (x / mean - 1.0)) - std::exp(2.0 * shape / mean + normlogcdf(-r * (x / mean + 1.0))));
}
inline f64 waldppf(f64 p, f64 mean, f64 shape) {
  if (!(mean > 0.0) || !(shape > 0.0) || !impl::unit_p(p)) return NaN;
  if (p == 0.0) return 0.0;
  if (p == 1.0) return Inf;
  f64 lo = mean, hi = mean;
  if (p <= 0.5) {
    while (waldcdf(lo, mean, shape) > p && lo > 1e-300) lo *= 0.5;
    while (waldcdf(hi, mean, shape) < p && hi < 1e300) hi *= 2.0;
    return impl::bisect_inc([&](f64 x) { return waldcdf(x, mean, shape) - p; }, lo, hi);
  }
  const f64 q = 1.0 - p;  // upper tail target, exact for p >= 0.5
  while (waldsf(lo, mean, shape) < q && lo > 1e-300) lo *= 0.5;
  while (waldsf(hi, mean, shape) > q && hi < 1e300) hi *= 2.0;
  return impl::bisect_inc([&](f64 x) { return q - waldsf(x, mean, shape); }, lo, hi);
}
inline impl::Stats4 waldstats(f64 mean, f64 shape) {
  if (!(mean > 0.0) || !(shape > 0.0)) return {NaN, NaN, NaN, NaN};
  return {mean, mean * mean * mean / shape, 3.0 * std::sqrt(mean / shape), 15.0 * mean / shape};
}

// log-logistic (Fisk): scale alpha > 0, shape beta > 0
inline f64 loglogisticpdf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  if (x <= 0.0 || std::isinf(x)) return x == 0.0 && shape < 1.0 ? Inf : (x == 0.0 && shape == 1.0 ? 1.0 / scale : 0.0);
  const f64 z = std::pow(x / scale, shape);
  return (shape / scale) * (z / (x / scale)) / ((1.0 + z) * (1.0 + z));
}
inline f64 loglogisticcdf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x <= 0.0 ? 0.0 : 1.0 / (1.0 + std::pow(x / scale, -shape));
}
inline f64 loglogisticsf(f64 x, f64 scale, f64 shape) {
  if (is_nan(x) || !(scale > 0.0) || !(shape > 0.0)) return NaN;
  return x <= 0.0 ? 1.0 : 1.0 / (1.0 + std::pow(x / scale, shape));
}
inline f64 loglogisticppf(f64 p, f64 scale, f64 shape) {
  if (!(scale > 0.0) || !(shape > 0.0) || !impl::unit_p(p)) return NaN;
  return scale * std::exp((std::log(p) - std::log1p(-p)) / shape);
}
inline f64 loglogisticisf(f64 q, f64 scale, f64 shape) {
  if (!(scale > 0.0) || !(shape > 0.0) || !impl::unit_p(q)) return NaN;
  return scale * std::exp((std::log1p(-q) - std::log(q)) / shape);
}

}  // namespace scrub::math::dist
