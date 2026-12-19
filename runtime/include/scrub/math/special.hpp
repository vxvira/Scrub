// Special functions, core set: gamma/beta families, incomplete gamma/beta (+inverses), error functions,
// Lambert W, Owen's T, log-sum-exp. Header-only, C++20, no exceptions, NaN on invalid input.
// Zeta/polylog live in special_zeta.hpp, exponential integrals in special_expint.hpp, Bessel/Airy/Struve/Kelvin
// in special_bessel.hpp, elliptic integrals in special_elliptic.hpp, hypergeometric/orthogonal polynomials in
// special_hyper.hpp and special_poly.hpp.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>
#include "../core.hpp"

namespace scrub::math {
namespace detail::special {

inline constexpr double kPi = 3.14159265358979323846264338327950288;
inline constexpr double kEulerGamma = 0.57721566490153286060651209008240243;
inline constexpr double kHalfLn2Pi = 0.91893853320467274178032973640561764;  // ln(sqrt(2 pi))
inline constexpr double kSqrtPi = 1.77245385090551602729816748334114518;
inline constexpr double kSqrt2 = 1.41421356237309504880168872420969808;
inline constexpr double kSqrt2Pi = 2.50662827463100050241576528481104525;
inline constexpr double kLn2 = 0.693147180559945309417232121458176568;
inline constexpr double kEps = 2.220446049250313e-16;
inline constexpr double kTiny = 1e-300;

// sin(pi x) and cos(pi x) with exact zeros at integers / half integers.
inline double sinpi(double x) {
  if (!std::isfinite(x)) return NaN;
  double r = std::fmod(std::fabs(x), 2.0);
  double s = 1.0;
  if (r > 1.0) { r -= 1.0; s = -1.0; }
  if (r > 0.5) r = 1.0 - r;
  double v = (r <= 0.25) ? std::sin(kPi * r) : std::cos(kPi * (0.5 - r));
  return (x < 0 ? -s : s) * v;
}
inline double cospi(double x) {
  if (!std::isfinite(x)) return NaN;
  return sinpi(0.5 - std::fabs(x));
}

// ln(1+y) - y without cancellation near y = 0.
inline double log1pmx(double y) {
  if (std::fabs(y) < 0.1) {
    double sum = 0.0, yk = y * y;  // sum_{k>=2} (-1)^(k+1) y^k / k
    for (int k = 2; k < 40; ++k) {
      const double term = ((k & 1) ? 1.0 : -1.0) * yk / k;
      sum += term;
      if (std::fabs(term) < 1e-18 * std::fabs(sum)) break;
      yk *= y;
    }
    return sum;
  }
  return std::log1p(y) - y;
}
// ln(t) - t + 1 for t >= 0, accurate near t = 1.
inline double logmx(double t) {
  if (t > 0.5 && t < 2.0) return log1pmx(t - 1.0);
  return std::log(t) - t + 1.0;
}

inline constexpr std::array<double, 171> make_fact() {
  std::array<double, 171> t{};
  t[0] = 1.0;
  for (int i = 1; i < 171; ++i) t[static_cast<std::size_t>(i)] = t[static_cast<std::size_t>(i - 1)] * i;
  return t;
}
inline constexpr std::array<double, 171> kFact = make_fact();  // 0! .. 170!

// Stirling series correction: ln Gamma(z) = (z-1/2) ln z - z + ln sqrt(2 pi) + stirling_corr(z), z >= 10.
inline double stirling_corr(double z) {
  const double iz = 1.0 / z, iz2 = iz * iz;
  return iz * (1.0 / 12 + iz2 * (-1.0 / 360 + iz2 * (1.0 / 1260 + iz2 * (-1.0 / 1680 + iz2 * (1.0 / 1188 +
         iz2 * (-691.0 / 360360 + iz2 * (1.0 / 156 + iz2 * (-3617.0 / 122400 + iz2 * (43867.0 / 244188)))))))));
}

// Taylor coefficients of ln Gamma(1+z) = -gamma z + sum_{k>=2} (-1)^k zeta(k) z^k / k   (k = 2 .. 63)
inline constexpr double kLgTaylor[62] = {
  0.8224670334241132, -0.40068563438653143, 0.27058080842778454, -0.207385551028674, 0.16955717699740822,
  -0.14404989676884614, 0.12550966952474304, -0.11133426586956469, 0.10009945751278179, -0.09095401714582904,
  0.083353840546109, -0.0769325164113522, 0.07143294629536134, -0.06666870588242046, 0.06250095514121304,
  -0.05882397865868458, 0.055555767627403614, -0.05263167937961666, 0.05000004769810169, -0.04761907033014223,
  0.04545455629320467, -0.04347826605304026, 0.04166666915034121, -0.04000000119214014, 0.03846153903467519,
  -0.037037037312989324, 0.03571428584733336, -0.034482758684919304, 0.03333333336437758, -0.03225806453115041,
  0.03125000000727597, -0.030303030306558048, 0.029411764707594344, -0.02857142857226011, 0.027777777778181998,
  -0.027027027027223673, 0.02631578947377995, -0.025641025641072283, 0.025000000000022737, -0.024390243902450117,
  0.023809523809529224, -0.023255813953491015, 0.02272727272727402, -0.022222222222222855, 0.021739130434782917,
  -0.021276595744681003, 0.02083333333333341, -0.02040816326530616, 0.020000000000000018, -0.019607843137254912,
  0.019230769230769235, -0.01886792452830189, 0.018518518518518517, -0.01818181818181818, 0.017857142857142856,
  -0.017543859649122806, 0.017241379310344827, -0.01694915254237288, 0.016666666666666666, -0.01639344262295082,
  0.016129032258064516, -0.015873015873015872};

// ln Gamma(1+z) for |z| <= 0.5
inline double lgamma1p_taylor(double z) {
  double s = 0.0;
  for (int i = 61; i >= 0; --i) s = s * z + kLgTaylor[i];
  return z * (-kEulerGamma + z * s);
}

inline double gamma_stirling(double z) {  // z >= 10
  if (z > 172.0) return Inf;
  const double p = std::pow(z, 0.5 * z);
  return (std::sqrt(2.0 * kPi / z) * p) * std::exp(-z) * p * std::exp(stirling_corr(z));
}
inline double gamma_pos(double x) {  // x > 0
  if (x >= 10.0) return gamma_stirling(x);
  double prod = 1.0;
  while (x < 10.0) { prod *= x; x += 1.0; }
  return gamma_stirling(x) / prod;
}

}  // namespace detail::special

// ---------------------------------------------------------------------------------------------------------
// Gamma family
// ---------------------------------------------------------------------------------------------------------

// Gamma(x). Poles (0, -1, -2, ...) give NaN; overflow above ~171.62 gives +Inf.
inline double gamma(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (x == std::floor(x)) {
    if (x <= 0.0) return NaN;
    if (x <= 171.0) return kFact[static_cast<std::size_t>(x) - 1];
    return Inf;
  }
  if (std::isinf(x)) return x > 0 ? Inf : NaN;
  if (x < 0.0) {
    const double g = gamma_pos(1.0 - x);
    return kPi / (detail::special::sinpi(x) * g);
  }
  return gamma_pos(x);
}

// ln|Gamma(x)|. +Inf at poles.
inline double log_gamma(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (std::isinf(x)) return Inf;
  if (x <= 0.0) {
    if (x == std::floor(x)) return Inf;
    return std::log(kPi / std::fabs(detail::special::sinpi(x))) - log_gamma(1.0 - x);
  }
  if (x < 0.5) return lgamma1p_taylor(x) - std::log(x);  // lgamma(x) = lgamma(1+x) - ln x
  if (x <= 1.5) return lgamma1p_taylor(x - 1.0);
  if (x <= 2.5) { const double z = x - 2.0; return lgamma1p_taylor(z) + std::log1p(z); }
  if (x < 10.0) {
    double prod = 1.0, y = x;
    while (y < 10.0) { prod *= y; y += 1.0; }
    return (y - 0.5) * std::log(y) - y + kHalfLn2Pi + stirling_corr(y) - std::log(prod);
  }
  if (x > 2.5e305) return Inf;
  return (x - 0.5) * std::log(x) - x + kHalfLn2Pi + stirling_corr(x);
}

// Sign of Gamma(x): +1 or -1 (NaN at poles).
inline double gamma_sign(double x) {
  if (is_nan(x)) return NaN;
  if (x > 0) return 1.0;
  if (x == std::floor(x)) return NaN;
  return (static_cast<long long>(std::floor(x)) % 2 == 0) ? 1.0 : -1.0;
}

// 1/Gamma(x), an entire function (0 at the poles of Gamma).
inline double rgamma(double x) {
  if (is_nan(x)) return NaN;
  if (x <= 0.0 && x == std::floor(x)) return 0.0;
  if (x > 171.7) return 0.0;
  if (x < -170.6) {
    const double s = detail::special::sinpi(x);
    return s * detail::special::gamma_pos(1.0 - x) / detail::special::kPi;
  }
  return 1.0 / gamma(x);
}

// Digamma psi(x) = d/dx ln Gamma(x). NaN at the poles.
inline double digamma(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (std::isinf(x)) return x > 0 ? Inf : NaN;
  if (x <= 0.0) {
    if (x == std::floor(x)) return NaN;
    // reflection: psi(1-x) - psi(x) = pi cot(pi x)
    return digamma(1.0 - x) - kPi * detail::special::cospi(x) / detail::special::sinpi(x);
  }
  double acc = 0.0;
  while (x < 10.0) { acc -= 1.0 / x; x += 1.0; }
  const double iz = 1.0 / x, iz2 = iz * iz;
  const double tail = iz2 * (1.0 / 12 + iz2 * (-1.0 / 120 + iz2 * (1.0 / 252 + iz2 * (-1.0 / 240 + iz2 * (1.0 / 132 +
                      iz2 * (-691.0 / 32760 + iz2 * (1.0 / 12 + iz2 * (-3617.0 / 8160))))))));
  return acc + std::log(x) - 0.5 * iz - tail;
}

// Trigamma psi'(x). NaN at the poles.
inline double trigamma(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (std::isinf(x)) return x > 0 ? 0.0 : NaN;
  if (x <= 0.0) {
    if (x == std::floor(x)) return NaN;
    const double s = detail::special::sinpi(x);
    return kPi * kPi / (s * s) - trigamma(1.0 - x);
  }
  double acc = 0.0;
  while (x < 10.0) { acc += 1.0 / (x * x); x += 1.0; }
  const double iz = 1.0 / x, iz2 = iz * iz;
  const double tail = iz + 0.5 * iz2 + iz * iz2 * (1.0 / 6 + iz2 * (-1.0 / 30 + iz2 * (1.0 / 42 + iz2 * (-1.0 / 30 +
                      iz2 * (5.0 / 66 + iz2 * (-691.0 / 2730 + iz2 * (7.0 / 6)))))));
  return acc + tail;
}

// ln B(a,b) for a,b > 0, avoiding the cancellation of lgamma(a)+lgamma(b)-lgamma(a+b) for large arguments.
inline double log_beta(double a, double b) {
  using namespace detail::special;
  if (is_nan(a) || is_nan(b)) return NaN;
  if (!(a > 0.0) || !(b > 0.0)) {
    // outside the positive quadrant use |Gamma| ratios
    const double lg = log_gamma(a) + log_gamma(b) - log_gamma(a + b);
    return lg;
  }
  if (std::isinf(a) || std::isinf(b)) return -Inf;
  double lo = std::min(a, b), hi = std::max(a, b);
  if (lo >= 10.0) {
    const double s = lo + hi;
    return kHalfLn2Pi + lo * std::log(lo / s) + hi * std::log(hi / s) - 0.5 * std::log(lo * hi / s) +
           stirling_corr(lo) + stirling_corr(hi) - stirling_corr(s);
  }
  if (hi >= 10.0) {
    const double s = lo + hi;
    return log_gamma(lo) - lo * std::log(s) + (hi - 0.5) * std::log1p(-lo / s) + lo + stirling_corr(hi) - stirling_corr(s);
  }
  return log_gamma(lo) + log_gamma(hi) - log_gamma(lo + hi);
}

// Beta function B(a,b) = Gamma(a)Gamma(b)/Gamma(a+b).
inline double beta_function(double a, double b) {
  if (is_nan(a) || is_nan(b)) return NaN;
  if (a > 0.0 && b > 0.0) {
    if (a + b < 170.0) return gamma(a) * gamma(b) / gamma(a + b);
    return std::exp(log_beta(a, b));
  }
  if ((a <= 0.0 && a == std::floor(a)) || (b <= 0.0 && b == std::floor(b))) return NaN;
  return gamma(a) * gamma(b) * rgamma(a + b);
}

// ln(n!) = lgamma(n+1) for real n > -1.
inline double log_factorial(double n) { return (n > -1.0) ? log_gamma(n + 1.0) : NaN; }

// Pochhammer symbol (rising factorial) (x)_n = Gamma(x+n)/Gamma(x), real n.
inline double pochhammer(double x, double n) {
  if (is_nan(x) || is_nan(n)) return NaN;
  if (n == 0.0) return 1.0;
  if (n == std::floor(n) && n > 0.0 && n <= 170.0) {
    double p = 1.0;
    for (int i = 0; i < static_cast<int>(n); ++i) p *= (x + i);
    return p;
  }
  if (x > 0.0 && x + n > 0.0) return std::exp(log_gamma(x + n) - log_gamma(x));
  return gamma(x + n) * rgamma(x);
}

// Log of the multivariate gamma function Gamma_d(a) = pi^{d(d-1)/4} prod_{j=1..d} Gamma(a + (1-j)/2).
inline double log_multivariate_gamma(double a, std::int64_t d) {
  if (is_nan(a) || d < 1) return NaN;
  if (!(a > 0.5 * static_cast<double>(d - 1))) return NaN;
  double s = 0.25 * static_cast<double>(d) * static_cast<double>(d - 1) * std::log(detail::special::kPi);
  for (std::int64_t j = 1; j <= d; ++j) s += log_gamma(a + 0.5 * static_cast<double>(1 - j));
  return s;
}

// Binomial coefficient C(n, k) for real n, k (exact products for small integer cases).
inline double binomial_coefficient(double n, double k) {
  if (is_nan(n) || is_nan(k)) return NaN;
  const bool kint = (k == std::floor(k)), nint = (n == std::floor(n));
  if (kint && k < 0.0) return 0.0;
  if (nint && kint) {
    if (n >= 0.0) {
      if (k > n) return 0.0;
      const double kk = std::min(k, n - k);
      if (kk <= 120.0) {
        double r = 1.0;
        for (int i = 1; i <= static_cast<int>(kk); ++i) r = r * (n - kk + i) / i;
        return r;
      }
      return std::exp(log_gamma(n + 1.0) - log_gamma(k + 1.0) - log_gamma(n - k + 1.0));
    }
    // negative integer n: C(n,k) = (-1)^k C(k-n-1, k)
    const double v = binomial_coefficient(k - n - 1.0, k);
    return (static_cast<long long>(k) % 2 == 0) ? v : -v;
  }
  if (nint && n >= 0.0) return (k > n) ? 0.0 : std::exp(log_gamma(n + 1.0) - log_gamma(k + 1.0) - log_gamma(n - k + 1.0));
  if (std::fabs(n) < 170.0 && std::fabs(k) < 170.0 && std::fabs(n - k) < 170.0) return gamma(n + 1.0) * rgamma(k + 1.0) * rgamma(n - k + 1.0);
  return gamma_sign(n + 1.0) * gamma_sign(k + 1.0) * gamma_sign(n - k + 1.0) *
         std::exp(log_gamma(n + 1.0) - log_gamma(k + 1.0) - log_gamma(n - k + 1.0));
}
inline double log_binomial_coefficient(double n, double k) {
  if (is_nan(n) || is_nan(k)) return NaN;
  if (k < 0.0 || k > n || n < 0.0) return -Inf;
  return log_gamma(n + 1.0) - log_gamma(k + 1.0) - log_gamma(n - k + 1.0);
}

// Stirling's approximation sqrt(2 pi n) (n/e)^n (1 + 1/(12 n)) to n! (n > 0).
inline double stirling_approx(double n) {
  if (is_nan(n) || !(n > 0.0)) return NaN;
  return std::exp(0.5 * std::log(2.0 * detail::special::kPi * n) + n * (std::log(n) - 1.0)) * (1.0 + 1.0 / (12.0 * n));
}

// ---------------------------------------------------------------------------------------------------------
// Error functions
// ---------------------------------------------------------------------------------------------------------
namespace detail::special {

// Scaled complementary error function by the contracted Laplace continued fraction (x >= 1, accurate ~1e-16).
inline double erfcx_cf(double x) {
  const double x2 = x * x;
  const int n = std::min(160, 12 + static_cast<int>(110.0 / x2));
  double t = 0.0;
  for (int k = n; k >= 1; --k) t = -(0.5 * k * (2.0 * k - 1.0)) / (x2 + (4.0 * k + 1.0) * 0.5 + t);
  return (x / kSqrtPi) / (x2 + 0.5 + t);
}
// erf(x) for |x| < 1 (Kummer series, all terms positive).
inline double erf_small(double x) {
  const double x2 = x * x;
  double term = 1.0, sum = 1.0;
  for (int n = 1; n < 100; ++n) {
    term *= 2.0 * x2 / (2.0 * n + 1.0);
    sum += term;
    if (term < 1e-17 * sum) break;
  }
  return 2.0 / kSqrtPi * x * std::exp(-x2) * sum;
}

}  // namespace detail::special

inline double erf(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  const double ax = std::fabs(x);
  if (ax < 1.0) return erf_small(x);
  if (ax > 6.0) return x > 0 ? 1.0 : -1.0;
  const double r = 1.0 - std::exp(-ax * ax) * erfcx_cf(ax);
  return x > 0 ? r : -r;
}

inline double erfc(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (x < 1.0) {
    if (x < -1.0) return 2.0 - erfc(-x);
    return 1.0 - erf_small(x);
  }
  if (x > 27.3) return 0.0;
  return std::exp(-x * x) * erfcx_cf(x);
}

// exp(x^2) erfc(x); overflows to +Inf for x < -26.7.
inline double erfcx(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  if (x >= 1.0) return erfcx_cf(x);
  if (x > -1.0) return std::exp(x * x) * (1.0 - erf_small(x));
  if (x < -26.7) return Inf;
  return 2.0 * std::exp(x * x) - erfcx_cf(-x);
}

namespace detail::special {

// Dawson's integral F(x) = exp(-x^2) int_0^x exp(t^2) dt.
inline double dawson_pos(double x) {  // x >= 0
  if (x < 6.5) {
    const double x2 = x * x;
    double term = x, sum = x;  // term = x^(2n+1)/n!
    for (int n = 1; n < 400; ++n) {
      term *= x2 / n;
      const double add = term / (2.0 * n + 1.0);
      sum += add;
      if (add < 1e-17 * sum) break;
    }
    return std::exp(-x2) * sum;
  }
  const double h = 1.0 / (2.0 * x * x);
  double term = 1.0, sum = 1.0;
  for (int k = 1; k < 60; ++k) {
    const double nt = term * (2.0 * k - 1.0) * h;
    if (nt > term) break;
    term = nt;
    sum += term;
    if (term < 1e-17) break;
  }
  return sum / (2.0 * x);
}

// Standard normal quantile: Acklam's rational approximation (rel. error 1.2e-9) refined by Halley steps on erfc.
inline double ndtri_acklam(double p) {
  static constexpr double a[6] = {-3.969683028665376e+01, 2.209460984245205e+02, -2.759285104469687e+02,
                                  1.383577518672690e+02, -3.066479806614716e+01, 2.506628277459239e+00};
  static constexpr double b[5] = {-5.447609879822406e+01, 1.615858368580409e+02, -1.556989798598866e+02,
                                  6.680131188771972e+01, -1.328068155288572e+01};
  static constexpr double c[6] = {-7.784894002430293e-03, -3.223964580411365e-01, -2.400758277161838e+00,
                                  -2.549732539343734e+00, 4.374664141464968e+00, 2.938163982698783e+00};
  static constexpr double d[4] = {7.784695709041462e-03, 3.224671290700398e-01, 2.445134137142996e+00,
                                  3.754408661907416e+00};
  const double plow = 0.02425;
  if (p < plow) {
    const double q = std::sqrt(-2.0 * std::log(p));
    return (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
           ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
  }
  if (p > 1.0 - plow) {
    const double q = std::sqrt(-2.0 * std::log1p(-p));
    return -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
           ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
  }
  const double q = p - 0.5, r = q * q;
  return (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
         (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
}

// Standard normal CDF / survival with full relative accuracy in the tails.
inline double ndtr(double x) { return 0.5 * erfc(-x / kSqrt2); }
inline double ndtr_sf(double x) { return 0.5 * erfc(x / kSqrt2); }

// Standard normal quantile for p in (0,1).
inline double ndtri(double p) {
  if (is_nan(p) || p < 0.0 || p > 1.0) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  double x = ndtri_acklam(p);
  if (!std::isfinite(x)) return x;
  const bool upper = p > 0.5;
  const double pp = upper ? 1.0 - p : p;  // exact for p >= 0.5; work in the lower tail
  if (upper) x = -x;
  for (int i = 0; i < 3; ++i) {
    const double e = 0.5 * erfc(-x / kSqrt2) - pp;
    const double u = e * kSqrt2Pi * std::exp(0.5 * x * x);
    const double dx = u / (1.0 + 0.5 * x * u);
    x -= dx;
    if (std::fabs(dx) < 1e-16 * std::fabs(x)) break;
  }
  return upper ? -x : x;
}

}  // namespace detail::special

inline double erfi(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  const double ax = std::fabs(x);
  if (ax > 26.7) return x > 0 ? Inf : -Inf;
  const double r = 2.0 / kSqrtPi * std::exp(ax * ax) * dawson_pos(ax);
  return x < 0 ? -r : r;
}
inline double dawson(double x) {
  if (is_nan(x)) return NaN;
  const double r = detail::special::dawson_pos(std::fabs(x));
  return x < 0 ? -r : r;
}

// erfc^-1(q) for q in (0,2).
inline double erfcinv(double q) {
  using namespace detail::special;
  if (is_nan(q) || q < 0.0 || q > 2.0) return NaN;
  if (q == 0.0) return Inf;
  if (q == 2.0) return -Inf;
  if (q == 1.0) return 0.0;
  if (q > 1.0) {
    // erfc^-1(q) = -erfc^-1(2-q); for q near 2, 2-q is exact enough (Sterbenz) when q >= 1
    return -erfcinv(2.0 - q);
  }
  // q in (0,1): x >= 0. Normal quantile gives x0 = -ndtri(q/2)/sqrt2.
  double x = -ndtri(0.5 * q) / kSqrt2;
  return x;
}

// erf^-1(y) for y in (-1,1).
inline double erfinv(double y) {
  using namespace detail::special;
  if (is_nan(y) || y < -1.0 || y > 1.0) return NaN;
  if (y == 1.0) return Inf;
  if (y == -1.0) return -Inf;
  if (y == 0.0) return y;
  const double ay = std::fabs(y);
  double x;
  if (ay >= 0.5) {
    x = erfcinv(1.0 - ay);
  } else {
    // initial guess then Halley on erf
    if (ay < 1e-3) x = 0.5 * kSqrtPi * ay * (1.0 + kPi * ay * ay / 12.0);
    else x = -ndtri(0.5 - 0.5 * ay) / kSqrt2;
    for (int i = 0; i < 6; ++i) {
      const double f = erf(x) - ay;
      const double fp = 2.0 / kSqrtPi * std::exp(-x * x);
      const double dx = f / (fp + x * f);
      x -= dx;
      if (std::fabs(dx) < 1e-16 * std::fabs(x)) break;
    }
  }
  return y < 0 ? -x : x;
}

// ---------------------------------------------------------------------------------------------------------
// Incomplete gamma
// ---------------------------------------------------------------------------------------------------------
namespace detail::special {

inline void gauss_legendre18(double* xs, double* ws) {
  constexpr int N = 18;
  for (int i = 0; i < N / 2; ++i) {
    double z = std::cos(kPi * (i + 0.75) / (N + 0.5)), pp = 1.0;
    for (int it = 0; it < 50; ++it) {
      double p1 = 1.0, p2 = 0.0;
      for (int j = 0; j < N; ++j) { const double p3 = p2; p2 = p1; p1 = ((2.0 * j + 1.0) * z * p2 - j * p3) / (j + 1); }
      pp = N * (z * p1 - p2) / (z * z - 1.0);
      const double z1 = z;
      z = z1 - p1 / pp;
      if (std::fabs(z - z1) < 1e-15) break;
    }
    xs[i] = 0.5 * (1.0 - z); xs[N - 1 - i] = 0.5 * (1.0 + z);
    ws[i] = ws[N - 1 - i] = 1.0 / ((1.0 - z * z) * pp * pp);
  }
}

// x^a e^-x / Gamma(a)
inline double gamma_pref(double a, double x) {
  if (x == 0.0) return 0.0;
  if (a >= 10.0) return std::sqrt(a / (2.0 * kPi)) * std::exp(a * logmx(x / a) - stirling_corr(a));
  return std::exp(a * std::log(x) - x - log_gamma(a));
}

// Both regularised incomplete gammas P(a,x), Q(a,x); a > 0, x >= 0.
inline void gamma_pq(double a, double x, double& p, double& q) {
  if (x == 0.0) { p = 0.0; q = 1.0; return; }
  if (std::isinf(x)) { p = 1.0; q = 0.0; return; }
  const double pref = gamma_pref(a, x);
  const bool use_series = (x < a + 1.0) && !(a < 1.0 && x > 0.5);
  if (use_series) {
    double term = 1.0 / a, sum = term;
    for (int n = 1; n < 50000000; ++n) {
      term *= x / (a + n);
      sum += term;
      if (term < sum * 1e-17) break;
    }
    p = std::min(1.0, pref * sum);
    q = 1.0 - p;
  } else {
    const double fpmin = 1e-300;
    double b = x + 1.0 - a, c = 1.0 / fpmin, d = 1.0 / b, h = d;
    for (int i = 1; i < 50000000; ++i) {
      const double an = -i * (i - a);
      b += 2.0;
      d = an * d + b; if (std::fabs(d) < fpmin) d = fpmin;
      c = b + an / c; if (std::fabs(c) < fpmin) c = fpmin;
      d = 1.0 / d;
      const double del = d * c;
      h *= del;
      if (std::fabs(del - 1.0) < 1e-16) break;
    }
    q = std::min(1.0, pref * h);
    p = 1.0 - q;
  }
}

}  // namespace detail::special

// Regularised lower incomplete gamma P(a,x) = gamma(a,x)/Gamma(a).
inline double gamma_p(double a, double x) {
  if (is_nan(a) || is_nan(x) || !(a > 0.0) || x < 0.0) return NaN;
  double p, q;
  detail::special::gamma_pq(a, x, p, q);
  return p;
}
// Regularised upper incomplete gamma Q(a,x) = 1 - P(a,x).
inline double gamma_q(double a, double x) {
  if (is_nan(a) || is_nan(x) || !(a > 0.0) || x < 0.0) return NaN;
  double p, q;
  detail::special::gamma_pq(a, x, p, q);
  return q;
}
inline double gamma_lower(double a, double x) { const double p = gamma_p(a, x); return p * gamma(a); }
inline double gamma_upper(double a, double x) { const double q = gamma_q(a, x); return q * gamma(a); }

namespace detail::special {
// Solve P(a,x) = p (side = lower) or Q(a,x) = q for x with safeguarded Halley iteration.
inline double gamma_inv_solve(double a, double target, bool target_is_p) {
  // target in (0,1); `target_is_p` selects which tail target refers to.
  double x;
  const double pp = target_is_p ? target : 1.0 - target;  // lower-tail probability estimate for the start
  if (a > 1.0) {
    const double pt = std::min(pp, 1.0 - pp);
    const double t = std::sqrt(-2.0 * std::log(pt));
    double z = (2.30753 + t * 0.27061) / (1.0 + t * (0.99229 + t * 0.04481)) - t;
    if (pp < 0.5) z = -z;
    x = std::max(1e-3, a * std::pow(1.0 - 1.0 / (9.0 * a) - z / (3.0 * std::sqrt(a)), 3.0));
  } else {
    const double t = 1.0 - a * (0.253 + a * 0.12);
    if (pp < t) x = std::pow(pp / t, 1.0 / a);
    else x = 1.0 - std::log(1.0 - (pp - t) / (1.0 - t));
  }
  double lo = 0.0, hi = Inf;
  for (int it = 0; it < 200; ++it) {
    if (!(x > 0.0)) x = 1e-300;
    double p, q;
    gamma_pq(a, x, p, q);
    const double f = target_is_p ? (p - target) : (target - q);  // increasing in x
    if (f == 0.0) return x;
    if (f > 0.0) hi = x; else lo = x;
    const double dens = gamma_pref(a, x) / x;  // dP/dx
    double xn;
    if (dens > 0.0 && std::isfinite(dens)) {
      const double u = f / dens;
      double den = 1.0 - 0.5 * std::min(1.0, u * ((a - 1.0) / x - 1.0));
      if (!(den > 0.1)) den = 0.1;
      xn = x - u / den;
    } else {
      xn = std::numeric_limits<double>::quiet_NaN();
    }
    if (!(xn > lo) || !(xn < hi)) xn = std::isinf(hi) ? 2.0 * x : 0.5 * (lo + hi);
    if (std::fabs(xn - x) <= 4.0 * kEps * xn) { x = xn; break; }
    x = xn;
  }
  return x;
}
}  // namespace detail::special

// Inverse of P(a, .): x such that P(a,x) = p.
inline double gamma_p_inv(double a, double p) {
  if (is_nan(a) || is_nan(p) || !(a > 0.0) || p < 0.0 || p > 1.0) return NaN;
  if (p == 0.0) return 0.0;
  if (p == 1.0) return Inf;
  return p <= 0.5 ? detail::special::gamma_inv_solve(a, p, true) : detail::special::gamma_inv_solve(a, 1.0 - p, false);
}
// Inverse of Q(a, .): x such that Q(a,x) = q.
inline double gamma_q_inv(double a, double q) {
  if (is_nan(a) || is_nan(q) || !(a > 0.0) || q < 0.0 || q > 1.0) return NaN;
  if (q == 0.0) return Inf;
  if (q == 1.0) return 0.0;
  return q <= 0.5 ? detail::special::gamma_inv_solve(a, q, false) : detail::special::gamma_inv_solve(a, 1.0 - q, true);
}

// ---------------------------------------------------------------------------------------------------------
// Incomplete beta
// ---------------------------------------------------------------------------------------------------------
namespace detail::special {

// x^a (1-x)^b / B(a,b)
inline double beta_pref(double a, double b, double x) {
  if (a >= 10.0 && b >= 10.0) {
    const double s = a + b;
    const double e = a * logmx(x * s / a) + b * logmx((1.0 - x) * s / b) - stirling_corr(a) - stirling_corr(b) + stirling_corr(s);
    return std::sqrt(a * b / (2.0 * kPi * s)) * std::exp(e);
  }
  return std::exp(a * std::log(x) + b * std::log1p(-x) - log_beta(a, b));
}

inline double beta_cf(double a, double b, double x) {
  const double fpmin = 1e-300;
  const double qab = a + b, qap = a + 1.0, qam = a - 1.0;
  double c = 1.0, d = 1.0 - qab * x / qap;
  if (std::fabs(d) < fpmin) d = fpmin;
  d = 1.0 / d;
  double h = d;
  for (int m = 1; m < 5000000; ++m) {
    const int m2 = 2 * m;
    double aa = m * (b - m) * x / ((qam + m2) * (a + m2));
    d = 1.0 + aa * d; if (std::fabs(d) < fpmin) d = fpmin;
    c = 1.0 + aa / c; if (std::fabs(c) < fpmin) c = fpmin;
    d = 1.0 / d; h *= d * c;
    aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2));
    d = 1.0 + aa * d; if (std::fabs(d) < fpmin) d = fpmin;
    c = 1.0 + aa / c; if (std::fabs(c) < fpmin) c = fpmin;
    d = 1.0 / d;
    const double del = d * c;
    h *= del;
    if (std::fabs(del - 1.0) < 1e-16) break;
  }
  return h;
}

// Regularised incomplete beta I_x(a,b) and its complement 1 - I_x(a,b), each computed on the accurate side.
inline void beta_pq(double a, double b, double x, double& p, double& q) {
  if (x <= 0.0) { p = 0.0; q = 1.0; return; }
  if (x >= 1.0) { p = 1.0; q = 0.0; return; }
  const double bt = beta_pref(a, b, x);
  if (x < (a + 1.0) / (a + b + 2.0)) {
    p = std::min(1.0, bt * beta_cf(a, b, x) / a);
    q = 1.0 - p;
  } else {
    q = std::min(1.0, bt * beta_cf(b, a, 1.0 - x) / b);
    p = 1.0 - q;
  }
}

}  // namespace detail::special

// Regularised incomplete beta I_x(a,b).
inline double beta_inc(double a, double b, double x) {
  if (is_nan(a) || is_nan(b) || is_nan(x) || !(a > 0.0) || !(b > 0.0) || x < 0.0 || x > 1.0) return NaN;
  if (std::isinf(a) || std::isinf(b)) return NaN;
  double p, q;
  detail::special::beta_pq(a, b, x, p, q);
  return p;
}
// Complement 1 - I_x(a,b), accurate in the upper tail.
inline double beta_inc_c(double a, double b, double x) {
  if (is_nan(a) || is_nan(b) || is_nan(x) || !(a > 0.0) || !(b > 0.0) || x < 0.0 || x > 1.0) return NaN;
  if (std::isinf(a) || std::isinf(b)) return NaN;
  double p, q;
  detail::special::beta_pq(a, b, x, p, q);
  return q;
}
// Non-regularised incomplete beta B(x; a, b).
inline double beta_incomplete(double a, double b, double x) {
  const double i = beta_inc(a, b, x);
  return is_nan(i) ? NaN : i * beta_function(a, b);
}

// Inverse of I_x(a,b) in x.
inline double beta_inc_inv(double a, double b, double p) {
  using namespace detail::special;
  if (is_nan(a) || is_nan(b) || is_nan(p) || !(a > 0.0) || !(b > 0.0) || p < 0.0 || p > 1.0) return NaN;
  if (p == 0.0) return 0.0;
  if (p == 1.0) return 1.0;
  // Work with the smaller tail target; solve I_x = p, or complement q.
  const bool use_q = p > 0.5;
  const double tgt = use_q ? 1.0 - p : p;
  double x;
  if (a >= 1.0 && b >= 1.0) {
    const double t = std::sqrt(-2.0 * std::log(std::min(p, 1.0 - p)));
    double z = (2.30753 + t * 0.27061) / (1.0 + t * (0.99229 + t * 0.04481)) - t;
    if (p < 0.5) z = -z;
    const double al = (z * z - 3.0) / 6.0;
    const double h = 2.0 / (1.0 / (2.0 * a - 1.0) + 1.0 / (2.0 * b - 1.0));
    const double w = (z * std::sqrt(al + h) / h) - (1.0 / (2.0 * b - 1.0) - 1.0 / (2.0 * a - 1.0)) * (al + 5.0 / 6.0 - 2.0 / (3.0 * h));
    x = a / (a + b * std::exp(2.0 * w));
  } else {
    const double lna = std::log(a / (a + b)), lnb = std::log(b / (a + b));
    const double t = std::exp(a * lna) / a, u = std::exp(b * lnb) / b, w = t + u;
    if (p < t / w) x = std::pow(a * w * p, 1.0 / a);
    else x = 1.0 - std::pow(b * w * (1.0 - p), 1.0 / b);
  }
  double lo = 0.0, hi = 1.0;
  if (!(x > 0.0 && x < 1.0)) x = 0.5;
  const double lbeta = log_beta(a, b);
  for (int it = 0; it < 200; ++it) {
    double pp, qq;
    beta_pq(a, b, x, pp, qq);
    const double f = use_q ? (tgt - qq) : (pp - tgt);  // increasing in x
    if (f == 0.0) return x;
    if (f > 0.0) hi = x; else lo = x;
    const double dens = std::exp((a - 1.0) * std::log(x) + (b - 1.0) * std::log1p(-x) - lbeta);
    double xn;
    if (dens > 0.0 && std::isfinite(dens)) {
      const double u = f / dens;
      double den = 1.0 - 0.5 * std::min(1.0, u * ((a - 1.0) / x - (b - 1.0) / (1.0 - x)));
      if (!(den > 0.1)) den = 0.1;
      xn = x - u / den;
    } else {
      xn = NaN;
    }
    if (!(xn > lo) || !(xn < hi)) xn = 0.5 * (lo + hi);
    if (std::fabs(xn - x) <= 4.0 * kEps * xn || hi - lo < 1e-300) { x = xn; break; }
    x = xn;
  }
  return x;
}

// ---------------------------------------------------------------------------------------------------------
// Lambert W
// ---------------------------------------------------------------------------------------------------------
namespace detail::special {
inline double lambert_halley(double w, double x) {
  for (int i = 0; i < 60; ++i) {
    const double ew = std::exp(w);
    const double f = w * ew - x;
    const double wp1 = w + 1.0;
    if (wp1 == 0.0) break;
    const double dw = f / (ew * wp1 - (w + 2.0) * f / (2.0 * wp1));
    w -= dw;
    if (std::fabs(dw) <= 1e-16 * (1.0 + std::fabs(w))) break;
  }
  return w;
}
}  // namespace detail::special

// Principal branch W0(x) of the Lambert W function (x >= -1/e).
inline double lambert_w(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  const double xb = -0.36787944117144232160;  // -1/e
  if (x < xb) return (x > xb - 1e-16) ? -1.0 : NaN;
  if (std::isinf(x)) return Inf;
  if (x == 0.0) return 0.0;
  double w;
  if (x < -0.25) {
    const double p = std::sqrt(std::max(0.0, 2.0 * (2.71828182845904523536 * x + 1.0)));
    w = -1.0 + p * (1.0 + p * (-1.0 / 3 + p * (11.0 / 72 + p * (-43.0 / 540 + p * (769.0 / 17280)))));
    if (p < 1e-6) return w;
  } else if (x < 3.0) {
    w = std::log1p(x);
  } else {
    const double l1 = std::log(x), l2 = std::log(l1);
    w = l1 - l2 + l2 / l1 + l2 * (l2 - 2.0) / (2.0 * l1 * l1);
  }
  return lambert_halley(w, x);
}

// Lower branch W_{-1}(x) for x in [-1/e, 0).
inline double lambert_w_m1(double x) {
  using namespace detail::special;
  if (is_nan(x)) return NaN;
  const double xb = -0.36787944117144232160;
  if (x < xb) return (x > xb - 1e-16) ? -1.0 : NaN;
  if (x >= 0.0) return x == 0.0 ? -Inf : NaN;
  double w;
  if (x < -0.25) {
    const double p = -std::sqrt(std::max(0.0, 2.0 * (2.71828182845904523536 * x + 1.0)));
    w = -1.0 + p * (1.0 + p * (-1.0 / 3 + p * (11.0 / 72 + p * (-43.0 / 540 + p * (769.0 / 17280)))));
    if (std::fabs(p) < 1e-6) return w;
  } else {
    const double l1 = std::log(-x), l2 = std::log(-l1);
    w = l1 - l2 + l2 / l1 + l2 * (l2 - 2.0) / (2.0 * l1 * l1);
  }
  return lambert_halley(w, x);
}

// ---------------------------------------------------------------------------------------------------------
// Owen's T, log-sum-exp family
// ---------------------------------------------------------------------------------------------------------
namespace detail::special {
inline double owens_t_small(double h, double a) {  // 0 <= a <= 1, h >= 0: (1/2pi) int_0^a exp(-h^2(1+x^2)/2)/(1+x^2) dx
  if (a == 0.0) return 0.0;
  double xs[18], ws[18];
  gauss_legendre18(xs, ws);
  const int panels = std::max(1, static_cast<int>(std::ceil(a * std::max(h, 1.0) / 2.0)));
  const double w = a / panels;
  double total = 0.0;
  for (int k = 0; k < panels; ++k) {
    const double lo = k * w;
    double s = 0.0;
    for (int j = 0; j < 18; ++j) {
      const double t = lo + w * xs[j];
      const double q = 1.0 + t * t;
      s += ws[j] * std::exp(-0.5 * h * h * q) / q;
    }
    total += s * w;
  }
  return total / (2.0 * kPi);
}
}  // namespace detail::special

inline double owens_t(double h, double a) {
  using namespace detail::special;
  if (is_nan(h) || is_nan(a)) return NaN;
  if (a < 0.0) return -owens_t(h, -a);
  h = std::fabs(h);
  if (a == 0.0) return 0.0;
  if (std::isinf(h)) return 0.0;
  if (a <= 1.0) return owens_t_small(h, a);
  if (std::isinf(a)) return 0.5 * ndtr_sf(h);
  const double ah = a * h;
  const double q_h = ndtr_sf(h), q_ah = ndtr_sf(ah);
  const double p_h = ndtr(h), p_ah = ndtr(ah);
  const double base = 0.5 * (p_h * q_ah + p_ah * q_h);
  return base - owens_t_small(ah, 1.0 / a);
}

inline double logsumexp(std::span<const double> xs) {
  double m = -Inf;
  bool any = false;
  for (double v : xs) { if (is_nan(v)) continue; any = true; if (v > m) m = v; }
  if (!any) return -Inf;
  if (std::isinf(m)) return m;
  double s = 0.0;
  for (double v : xs) if (!is_nan(v)) s += std::exp(v - m);
  return m + std::log(s);
}
inline std::vector<double> softmax(std::span<const double> xs) {
  std::vector<double> out(xs.size(), NaN);
  double m = -Inf;
  for (double v : xs) if (!is_nan(v) && v > m) m = v;
  if (std::isinf(m)) return out;
  double s = 0.0;
  for (double v : xs) if (!is_nan(v)) s += std::exp(v - m);
  for (std::size_t i = 0; i < xs.size(); ++i) if (!is_nan(xs[i])) out[i] = std::exp(xs[i] - m) / s;
  return out;
}
inline std::vector<double> log_softmax(std::span<const double> xs) {
  std::vector<double> out(xs.size(), NaN);
  const double lse = logsumexp(xs);
  if (std::isinf(lse)) return out;
  for (std::size_t i = 0; i < xs.size(); ++i) if (!is_nan(xs[i])) out[i] = xs[i] - lse;
  return out;
}

}  // namespace scrub::math
