// Elementary scalar math: arithmetic helpers, rounding, powers/logs, trig (radians, degrees, pi-scaled),
// hyperbolics, angle conversion, activation/shaping functions, percentages, growth, float inspection.
// Every function is NaN-propagating; domain errors return NaN. Int results use int_invalid (see bits.hpp).
#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <tuple>

#include "../core.hpp"
#include "bits.hpp"

namespace scrub::math {

namespace detail::elem {
inline constexpr double kPi = 3.14159265358979323846264338327950288;
inline constexpr double kTau = 6.28318530717958647692528676655900577;
inline constexpr double kEps = 2.220446049250313e-16;
inline constexpr double kMax = std::numeric_limits<double>::max();

inline double pow10i(std::int64_t n) {
  static constexpr double t[] = {1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
                                 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
  if (n >= 0 && n <= 22) return t[n];
  return std::pow(10.0, static_cast<double>(n));
}

// Rounds y to an integer value. A value within a few ulps of a half is treated as an exact half when
// `fuzzy` is set (so 2.675 * 100 = 267.49999999999997 still counts as .5).
inline double round_scaled(double y, bool half_even, bool fuzzy) {
  double ay = std::fabs(y);
  if (!(ay < 4503599627370496.0)) return y;  // 2^52: already integral (or inf/nan)
  double fl = std::floor(ay), fr = ay - fl, r;
  bool tie = fuzzy ? std::fabs(fr - 0.5) <= 4.0 * kEps * ay : fr == 0.5;
  if (tie) r = half_even ? ((std::fmod(fl, 2.0) == 0.0) ? fl : fl + 1.0) : fl + 1.0;
  else r = fr < 0.5 ? fl : fl + 1.0;
  return std::copysign(r, y);
}

inline double round_to_places(double x, std::int64_t places, bool half_even) {
  if (!is_finite(x)) return x;
  double r;
  if (places > 0) {
    if (places > 300) return x;
    double s = pow10i(places);
    if (!is_finite(x * s)) return x;
    r = round_scaled(x * s, half_even, true) / s;
  } else if (places == 0) {
    r = round_scaled(x, half_even, false);
  } else {
    if (places < -300) return 0.0;
    double s = pow10i(-places);
    r = round_scaled(x / s, half_even, false) * s;
  }
  return r + 0.0;  // turns -0.0 into 0.0
}

// Quadrant reduction. x is an angle in some unit where a full turn is `full`; a quarter turn is `quarter`.
// On return x = (q + 4k) * quarter + d with d in about [-quarter/2, quarter/2].
inline bool reduce_quadrant(double x, double full, double quarter, int& q, double& d) {
  if (!is_finite(x)) return false;
  double r = std::fmod(x, full);
  double qd = std::nearbyint(r / quarter);
  d = r - qd * quarter;
  int qi = static_cast<int>(qd);
  q = ((qi % 4) + 4) % 4;
  return true;
}
inline double sin_q(double x, double full, double quarter, double to_rad) {
  int q; double d;
  if (!reduce_quadrant(x, full, quarter, q, d)) return NaN;
  double a = d * to_rad;
  switch (q) {
    case 0: return std::sin(a);
    case 1: return std::cos(a);
    case 2: return -std::sin(a) + 0.0;
    default: return -std::cos(a);
  }
}
inline double cos_q(double x, double full, double quarter, double to_rad) {
  int q; double d;
  if (!reduce_quadrant(x, full, quarter, q, d)) return NaN;
  double a = d * to_rad;
  switch (q) {
    case 0: return std::cos(a);
    case 1: return -std::sin(a) + 0.0;
    case 2: return -std::cos(a);
    default: return std::sin(a);
  }
}
inline double tan_q(double x, double full, double quarter, double to_rad) {
  int q; double d;
  if (!reduce_quadrant(x, full, quarter, q, d)) return NaN;
  double a = d * to_rad;
  if (q & 1) return d == 0.0 ? NaN : -1.0 / std::tan(a);
  return std::tan(a);
}

inline double cot_q(double x, double full, double quarter, double to_rad) {
  int q; double d;
  if (!reduce_quadrant(x, full, quarter, q, d)) return NaN;
  double a = d * to_rad;
  if (q & 1) return -std::tan(a) + 0.0;
  return 1.0 / std::tan(a);
}

inline double sigmoid_(double x) {
  if (x >= 0) return 1.0 / (1.0 + std::exp(-x));
  double e = std::exp(x);
  return e / (1.0 + e);
}
inline double softplus_(double x) { return std::fmax(x, 0.0) + std::log1p(std::exp(-std::fabs(x))); }
}  // namespace detail::elem

// ---------------------------------------------------------------------------------------------- basic
inline double abs(double x) { return std::fabs(x); }
inline std::int64_t abs(std::int64_t x) { return x == int_invalid ? int_invalid : (x < 0 ? -x : x); }
inline double sign(double x) { return x != x ? NaN : (x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0)); }
inline std::int64_t sign(std::int64_t x) { return x > 0 ? 1 : (x < 0 ? -1 : 0); }
inline double sqrt(double x) { return std::sqrt(x); }
inline double cbrt(double x) { return std::cbrt(x); }
inline double hypot(double x, double y) { return std::hypot(x, y); }
inline double hypot3(double x, double y, double z) { return std::hypot(x, y, z); }
inline double pow(double x, double y) { return std::pow(x, y); }
inline double square(double x) { return x * x; }
inline std::int64_t square(std::int64_t x) {
  std::int64_t r;
  return __builtin_mul_overflow(x, x, &r) ? int_invalid : r;
}
inline double cube(double x) { return x * x * x; }
inline std::int64_t cube(std::int64_t x) {
  std::int64_t r, r2;
  return (__builtin_mul_overflow(x, x, &r) || __builtin_mul_overflow(r, x, &r2)) ? int_invalid : r2;
}
inline double reciprocal(double x) { return 1.0 / x; }
inline std::int64_t int_pow(std::int64_t base, std::int64_t exp) {
  if (exp < 0) return (base == 1) ? 1 : (base == -1 ? ((exp & 1) ? -1 : 1) : int_invalid);
  std::int64_t r = 1;
  while (exp > 0) {
    if (exp & 1) { if (__builtin_mul_overflow(r, base, &r)) return int_invalid; }
    exp >>= 1;
    if (exp > 0 && __builtin_mul_overflow(base, base, &base)) return int_invalid;
  }
  return r;
}
inline double nth_root(double x, std::int64_t n) {
  if (x != x || n == 0) return NaN;
  if (n < 0) return 1.0 / nth_root(x, -n);
  if (n == 1) return x;
  if (n == 2) return std::sqrt(x);
  if (n == 3) return std::cbrt(x);
  if (x < 0) return (n & 1) ? -nth_root(-x, n) : NaN;
  if (x == 0 || !is_finite(x)) return x;
  double r = std::pow(x, 1.0 / static_cast<double>(n));
  double rr = std::nearbyint(r);
  if (std::pow(rr, static_cast<double>(n)) == x) return rr;  // exact roots of perfect powers
  return r;
}
inline double exp(double x) { return std::exp(x); }
inline double exp2(double x) { return std::exp2(x); }
inline double exp10(double x) { return std::pow(10.0, x); }
inline double expm1(double x) { return std::expm1(x); }
inline double log(double x) { return std::log(x); }
inline double log2(double x) { return std::log2(x); }
inline double log10(double x) { return std::log10(x); }
inline double log1p(double x) { return std::log1p(x); }
inline double log_base(double x, double base) {
  if (!(base > 0) || base == 1.0) return NaN;
  if (base == 2.0) return std::log2(x);
  if (base == 10.0) return std::log10(x);
  return std::log(x) / std::log(base);
}
inline double logaddexp(double a, double b) {
  if (a != a || b != b) return NaN;
  if (a == b) return a + 0.6931471805599453;  // also handles +-inf
  double m = std::fmax(a, b), d = std::fabs(a - b);
  return m + std::log1p(std::exp(-d));
}
inline double xlogy(double x, double y) { return x == 0.0 && y == y ? 0.0 : x * std::log(y); }

// ---------------------------------------------------------------------------------------------- rounding
inline double floor(double x) { return std::floor(x); }
inline double ceil(double x) { return std::ceil(x); }
inline double trunc(double x) { return std::trunc(x); }
inline double frac(double x) { return x - std::trunc(x); }
inline std::int64_t round_half_away(double x) {
  if (!(std::fabs(x) < 9.2233720368547758e18)) return int_invalid;
  return static_cast<std::int64_t>(std::round(x));
}
inline double round_places(double x, std::int64_t places) { return detail::elem::round_to_places(x, places, false); }
inline double round_half_even(double x, std::int64_t places) { return detail::elem::round_to_places(x, places, true); }
inline double round_sig(double x, std::int64_t digits) {
  if (!is_finite(x) || x == 0.0 || digits < 1) return digits < 1 ? NaN : x;
  std::int64_t e = static_cast<std::int64_t>(std::floor(std::log10(std::fabs(x))));
  return detail::elem::round_to_places(x, digits - 1 - e, false);
}
inline double round_to_multiple(double x, double m) {
  if (!(m != 0.0) || !is_finite(m)) return NaN;
  m = std::fabs(m);
  return detail::elem::round_scaled(x / m, false, true) * m + 0.0;
}
inline double floor_to_multiple(double x, double m) {
  if (!(m != 0.0) || !is_finite(m)) return NaN;
  m = std::fabs(m);
  double y = x / m, r = std::nearbyint(y);
  return (std::fabs(y - r) <= 4.0 * detail::elem::kEps * std::fabs(y) ? r : std::floor(y)) * m + 0.0;
}
inline double ceil_to_multiple(double x, double m) {
  if (!(m != 0.0) || !is_finite(m)) return NaN;
  m = std::fabs(m);
  double y = x / m, r = std::nearbyint(y);
  return (std::fabs(y - r) <= 4.0 * detail::elem::kEps * std::fabs(y) ? r : std::ceil(y)) * m + 0.0;
}
inline double floor_mod(double a, double b) {
  if (b == 0.0 || a != a || b != b || !is_finite(a)) return NaN;
  if (!is_finite(b)) return ((a < 0) != (b < 0) && a != 0.0) ? b : a;
  double r = std::fmod(a, b);
  if (r != 0.0 && ((r < 0) != (b < 0))) r += b;
  return r;
}
inline std::int64_t floor_mod(std::int64_t a, std::int64_t b) {
  if (b == 0) return int_invalid;
  if (b == -1) return 0;
  std::int64_t r = a % b;
  if (r != 0 && ((r < 0) != (b < 0))) r += b;
  return r;
}
inline double fmod(double a, double b) { return std::fmod(a, b); }
inline double remainder(double a, double b) { return std::remainder(a, b); }
inline double floor_div(double a, double b) { return b == 0.0 ? NaN : std::floor(a / b); }
inline std::int64_t floor_div(std::int64_t a, std::int64_t b) {
  if (b == 0 || (a == int_invalid && b == -1)) return int_invalid;
  std::int64_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}
inline std::int64_t ceil_div(std::int64_t a, std::int64_t b) {
  if (b == 0 || (a == int_invalid && b == -1)) return int_invalid;
  std::int64_t q = a / b;
  if ((a % b != 0) && ((a < 0) == (b < 0))) ++q;
  return q;
}

// ---------------------------------------------------------------------------------------------- comparison, range
inline double clamp(double x, double lo, double hi) {
  if (lo != lo || hi != hi || lo > hi) return NaN;
  return x < lo ? lo : (x > hi ? hi : x);
}
inline std::int64_t clamp(std::int64_t x, std::int64_t lo, std::int64_t hi) {
  if (lo > hi) return int_invalid;
  return x < lo ? lo : (x > hi ? hi : x);
}
inline double clamp01(double x) { return clamp(x, 0.0, 1.0); }
inline double min2(double a, double b) { return (a != a || b != b) ? NaN : (b < a ? b : a); }
inline double max2(double a, double b) { return (a != a || b != b) ? NaN : (b > a ? b : a); }
inline std::int64_t min2(std::int64_t a, std::int64_t b) { return b < a ? b : a; }
inline std::int64_t max2(std::int64_t a, std::int64_t b) { return b > a ? b : a; }
inline double min3(double a, double b, double c) { return min2(min2(a, b), c); }
inline double max3(double a, double b, double c) { return max2(max2(a, b), c); }
inline std::int64_t min3(std::int64_t a, std::int64_t b, std::int64_t c) { return min2(min2(a, b), c); }
inline std::int64_t max3(std::int64_t a, std::int64_t b, std::int64_t c) { return max2(max2(a, b), c); }
inline double median3(double a, double b, double c) {
  if (a != a || b != b || c != c) return NaN;
  return max2(min2(a, b), min2(max2(a, b), c));
}
inline double abs_diff(double a, double b) { return std::fabs(a - b); }
inline double copysign(double x, double s) { return std::copysign(x, s); }
inline bool approx_equal(double a, double b, double rel_tol, double abs_tol) {
  if (a != a || b != b) return false;
  if (a == b) return true;
  if (!is_finite(a) || !is_finite(b)) return false;
  double d = std::fabs(a - b);
  return d <= std::fmax(rel_tol * std::fmax(std::fabs(a), std::fabs(b)), abs_tol);
}
inline double lerp(double a, double b, double t) {
  if (a != a || b != b || t != t) return NaN;  // std::lerp can swallow NaN through its monotonic clamp
  return std::lerp(a, b, t);
}
inline double inverse_lerp(double a, double b, double v) { return a == b ? NaN : (v - a) / (b - a); }
inline double remap(double x, double in_lo, double in_hi, double out_lo, double out_hi) {
  if (in_lo == in_hi) return NaN;
  return lerp(out_lo, out_hi, (x - in_lo) / (in_hi - in_lo));
}
inline double wrap(double x, double lo, double hi) {
  if (!(hi > lo)) return NaN;
  return lo + floor_mod(x - lo, hi - lo);
}
inline double heaviside(double x) { return x != x ? NaN : (x > 0 ? 1.0 : (x == 0 ? 0.5 : 0.0)); }
inline double fma(double x, double y, double z) { return std::fma(x, y, z); }

// ---------------------------------------------------------------------------------------------- inspection
inline bool is_nan_value(double x) { return x != x; }
inline bool is_finite_value(double x) { return x - x == 0.0; }
inline bool is_inf_value(double x) { return x == Inf || x == -Inf; }
inline bool is_whole(double x) { return is_finite(x) && std::floor(x) == x; }
inline double nan_to_num(double x, double fill) {
  if (x != x) return fill;
  if (x == Inf) return detail::elem::kMax;
  if (x == -Inf) return -detail::elem::kMax;
  return x;
}
inline double if_nan(double x, double fallback) { return x != x ? fallback : x; }
inline double mantissa(double x) {
  if (!is_finite(x)) return x;
  int e;
  return std::frexp(x, &e);
}
inline std::int64_t exponent(double x) {
  if (!is_finite(x)) return int_invalid;
  int e;
  std::frexp(x, &e);
  return e;
}
inline double ldexp(double m, std::int64_t e) {
  if (e > 5000) e = 5000;
  if (e < -5000) e = -5000;
  return std::ldexp(m, static_cast<int>(e));
}
inline double ulp(double x) {
  if (!is_finite(x)) return NaN;
  double a = std::fabs(x);
  if (a == detail::elem::kMax) return a - std::nextafter(a, 0.0);
  return std::nextafter(a, Inf) - a;
}
inline double next_float(double x) { return std::nextafter(x, Inf); }
inline double prev_float(double x) { return std::nextafter(x, -Inf); }
inline double next_after(double x, double toward) { return std::nextafter(x, toward); }
inline std::int64_t float_to_bits(double x) { return std::bit_cast<std::int64_t>(x); }
inline double bits_to_float(std::int64_t b) { return std::bit_cast<double>(b); }

// ---------------------------------------------------------------------------------------------- trig (radians)
inline double sin(double x) { return std::sin(x); }
inline double cos(double x) { return std::cos(x); }
inline double tan(double x) { return std::tan(x); }
inline double asin(double x) { return std::asin(x); }
inline double acos(double x) { return std::acos(x); }
inline double atan(double x) { return std::atan(x); }
inline double atan2(double y, double x) { return std::atan2(y, x); }
inline double sec(double x) { return 1.0 / std::cos(x); }
inline double csc(double x) { return 1.0 / std::sin(x); }
inline double cot(double x) { return 1.0 / std::tan(x); }
inline double asec(double x) { return std::fabs(x) < 1.0 ? NaN : std::acos(1.0 / x); }
inline double acsc(double x) { return std::fabs(x) < 1.0 ? NaN : std::asin(1.0 / x); }
inline double acot(double x) { return std::atan(1.0 / x); }
inline std::tuple<double, double> sincos(double x) { return {std::sin(x), std::cos(x)}; }
inline double versine(double x) { double s = std::sin(x / 2); return 2.0 * s * s; }
inline double hav(double x) { double s = std::sin(x / 2); return s * s; }
inline double sinc(double x) {
  if (x != x) return NaN;
  double a = std::fabs(x);
  if (a < 1e-4) { double x2 = x * x; return 1.0 - x2 / 6.0 + x2 * x2 / 120.0; }
  if (!is_finite(x)) return 0.0;
  return std::sin(x) / x;
}
inline double sinc_norm(double x) {
  if (x != x) return NaN;
  if (!is_finite(x)) return 0.0;
  double a = std::fabs(x);
  if (a < 1e-4) { double y = detail::elem::kPi * x, y2 = y * y; return 1.0 - y2 / 6.0 + y2 * y2 / 120.0; }
  return detail::elem::sin_q(x, 2.0, 0.5, detail::elem::kPi) / (detail::elem::kPi * x);
}

// degrees: exact at multiples of 90 (sin_deg(180) is 0, cos_deg(90) is 0)
inline double sin_deg(double x) { return detail::elem::sin_q(x, 360.0, 90.0, detail::elem::kPi / 180.0); }
inline double cos_deg(double x) { return detail::elem::cos_q(x, 360.0, 90.0, detail::elem::kPi / 180.0); }
inline double tan_deg(double x) { return detail::elem::tan_q(x, 360.0, 90.0, detail::elem::kPi / 180.0); }
inline double sec_deg(double x) { return 1.0 / cos_deg(x); }
inline double csc_deg(double x) { return 1.0 / sin_deg(x); }
inline double cot_deg(double x) { return detail::elem::cot_q(x, 360.0, 90.0, detail::elem::kPi / 180.0); }
inline double asin_deg(double x) { return std::asin(x) * (180.0 / detail::elem::kPi); }
inline double acos_deg(double x) { return std::acos(x) * (180.0 / detail::elem::kPi); }
inline double atan_deg(double x) { return std::atan(x) * (180.0 / detail::elem::kPi); }
inline double atan2_deg(double y, double x) { return std::atan2(y, x) * (180.0 / detail::elem::kPi); }
inline double sinpi(double x) { return detail::elem::sin_q(x, 2.0, 0.5, detail::elem::kPi); }
inline double cospi(double x) { return detail::elem::cos_q(x, 2.0, 0.5, detail::elem::kPi); }
inline double tanpi(double x) { return detail::elem::tan_q(x, 2.0, 0.5, detail::elem::kPi); }

// ---------------------------------------------------------------------------------------------- hyperbolic
inline double sinh(double x) { return std::sinh(x); }
inline double cosh(double x) { return std::cosh(x); }
inline double tanh(double x) { return std::tanh(x); }
inline double asinh(double x) { return std::asinh(x); }
inline double acosh(double x) { return std::acosh(x); }
inline double atanh(double x) { return std::atanh(x); }
inline double sech(double x) { return 1.0 / std::cosh(x); }
inline double csch(double x) { return 1.0 / std::sinh(x); }
inline double coth(double x) { return 1.0 / std::tanh(x); }
inline double asech(double x) { return (x > 0.0 && x <= 1.0) ? std::acosh(1.0 / x) : NaN; }
inline double acsch(double x) { return std::asinh(1.0 / x); }
inline double acoth(double x) { return std::fabs(x) > 1.0 ? std::atanh(1.0 / x) : NaN; }

// ---------------------------------------------------------------------------------------------- angle units
inline double deg2rad(double x) { return x * (detail::elem::kPi / 180.0); }
inline double rad2deg(double x) { return x * (180.0 / detail::elem::kPi); }
inline double deg2grad(double x) { return x * (10.0 / 9.0); }
inline double grad2deg(double x) { return x * 0.9; }
inline double rad2grad(double x) { return x * (200.0 / detail::elem::kPi); }
inline double grad2rad(double x) { return x * (detail::elem::kPi / 200.0); }
inline double deg2turns(double x) { return x / 360.0; }
inline double turns2deg(double x) { return x * 360.0; }
inline double rad2turns(double x) { return x / detail::elem::kTau; }
inline double turns2rad(double x) { return x * detail::elem::kTau; }
inline double wrap_degrees(double x) { return wrap(x, 0.0, 360.0); }
inline double wrap_degrees_signed(double x) { return wrap(x, -180.0, 180.0); }
inline double wrap_radians(double x) { return wrap(x, 0.0, detail::elem::kTau); }
inline double wrap_radians_signed(double x) { return wrap(x, -detail::elem::kPi, detail::elem::kPi); }
inline double angle_diff_deg(double from, double to) {
  double d = floor_mod(to - from + 180.0, 360.0) - 180.0;
  return d == -180.0 ? 180.0 : d;
}
inline double angle_diff_rad(double from, double to) {
  double d = floor_mod(to - from + detail::elem::kPi, detail::elem::kTau) - detail::elem::kPi;
  return d == -detail::elem::kPi ? detail::elem::kPi : d;
}
inline double dms_to_deg(double d, double m, double s) {
  double mag = std::fabs(d) + std::fabs(m) / 60.0 + std::fabs(s) / 3600.0;
  return (std::signbit(d) || d < 0) ? -mag : mag;
}

// ---------------------------------------------------------------------------------------------- activation / shaping
inline double sigmoid(double x) { return detail::elem::sigmoid_(x); }
inline double logit(double p) {
  if (!(p >= 0.0 && p <= 1.0)) return NaN;
  return std::log(p) - std::log1p(-p);
}
inline double softplus(double x) { return detail::elem::softplus_(x); }
inline double relu(double x) { return x != x ? NaN : (x > 0 ? x : 0.0); }
inline double relu6(double x) { return x != x ? NaN : (x < 0 ? 0.0 : (x > 6 ? 6.0 : x)); }
inline double leaky_relu(double x, double alpha) { return x != x ? NaN : (x > 0 ? x : alpha * x); }
inline double elu(double x, double alpha) { return x != x ? NaN : (x > 0 ? x : alpha * std::expm1(x)); }
inline double selu(double x) {
  constexpr double lambda = 1.0507009873554804934193349852946, alpha = 1.6732632423543772848170429916717;
  return x != x ? NaN : lambda * (x > 0 ? x : alpha * std::expm1(x));
}
inline double gelu(double x) { return 0.5 * x * (1.0 + std::erf(x * 0.70710678118654752440)); }
inline double gelu_tanh(double x) {
  return 0.5 * x * (1.0 + std::tanh(0.79788456080286535588 * (x + 0.044715 * x * x * x)));
}
inline double swish(double x, double beta) { return x * detail::elem::sigmoid_(beta * x); }
inline double mish(double x) { return x * std::tanh(detail::elem::softplus_(x)); }
inline double hard_sigmoid(double x) { return clamp(x / 6.0 + 0.5, 0.0, 1.0); }
inline double hard_swish(double x) { return x * clamp(x / 6.0 + 0.5, 0.0, 1.0); }
inline double hard_tanh(double x) { return clamp(x, -1.0, 1.0); }
inline double softsign(double x) { return x / (1.0 + std::fabs(x)); }
inline double lecun_tanh(double x) { return 1.7159 * std::tanh(x * (2.0 / 3.0)); }
inline double smoothstep(double e0, double e1, double x) {
  if (e0 == e1) return NaN;
  double t = clamp((x - e0) / (e1 - e0), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}
inline double smootherstep(double e0, double e1, double x) {
  if (e0 == e1) return NaN;
  double t = clamp((x - e0) / (e1 - e0), 0.0, 1.0);
  return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}
inline double signed_log1p(double x) { return std::copysign(std::log1p(std::fabs(x)), x); }
inline double signed_expm1(double x) { return std::copysign(std::expm1(std::fabs(x)), x); }
inline double signed_sqrt(double x) { return std::copysign(std::sqrt(std::fabs(x)), x); }
inline double signed_pow(double x, double p) { return std::copysign(std::pow(std::fabs(x), p), x); }

// ---------------------------------------------------------------------------------------------- ratios, percentages, growth
inline double safe_div(double a, double b, double fallback) { return b == 0.0 ? fallback : a / b; }
inline double percent_change(double a, double b) { return a == 0.0 ? NaN : (b - a) / std::fabs(a) * 100.0; }
inline double fractional_change(double a, double b) { return a == 0.0 ? NaN : (b - a) / std::fabs(a); }
inline double log_return(double a, double b) { return (a > 0 && b > 0) ? std::log(b / a) : NaN; }
inline double percent_of(double pct, double whole) { return whole * pct / 100.0; }
inline double percentage_of(double part, double whole) { return whole == 0.0 ? NaN : part / whole * 100.0; }
inline double percent_diff(double a, double b) {
  double m = (std::fabs(a) + std::fabs(b)) / 2.0;
  return m == 0.0 ? (a == b ? 0.0 : NaN) : std::fabs(a - b) / m * 100.0;
}
inline double add_percent(double x, double pct) { return x * (1.0 + pct / 100.0); }
inline double sub_percent(double x, double pct) { return x * (1.0 - pct / 100.0); }
inline double compound_growth(double principal, double rate, double periods) {
  return principal * std::pow(1.0 + rate, periods);
}
inline double compound_rate(double start, double end, double periods) {
  if (!(start > 0) || !(end > 0) || periods == 0.0) return NaN;
  return std::expm1(std::log(end / start) / periods);
}
inline double compound_periods(double start, double end, double rate) {
  if (!(start > 0) || !(end > 0) || !(rate > -1.0) || rate == 0.0) return NaN;
  return std::log(end / start) / std::log1p(rate);
}
inline double rule_of_72(double rate_percent) { return rate_percent == 0.0 ? NaN : 72.0 / rate_percent; }
inline double continuous_growth(double principal, double rate, double t) { return principal * std::exp(rate * t); }
inline double effective_rate(double nominal, double periods_per_year) {
  if (periods_per_year == 0.0) return NaN;
  return std::expm1(periods_per_year * std::log1p(nominal / periods_per_year));
}
inline double continuous_rate(double effective) { return effective > -1.0 ? std::log1p(effective) : NaN; }

// ---------------------------------------------------------------------------------------------- means of two values
inline double mean2(double a, double b) {
  return (std::fabs(a) < 1e300 && std::fabs(b) < 1e300) ? (a + b) * 0.5 : a * 0.5 + b * 0.5;
}
inline double geometric_mean2(double a, double b) {
  if (a < 0 || b < 0) return NaN;
  return std::sqrt(a) * std::sqrt(b);
}
inline double harmonic_mean2(double a, double b) { return (a == 0.0 && b == 0.0) ? 0.0 : 2.0 * a * b / (a + b); }
inline double rms2(double a, double b) { return std::hypot(a, b) / 1.4142135623730951; }
inline double weighted_mean2(double a, double b, double weight_a, double weight_b) {
  double w = weight_a + weight_b;
  return w == 0.0 ? NaN : (a * weight_a + b * weight_b) / w;
}

// ---------------------------------------------------------------------------------------------- quadratics
inline double quadratic_discriminant(double a, double b, double c) { return std::fma(b, b, -4.0 * a * c); }
inline std::tuple<double, double> quadratic_roots(double a, double b, double c) {
  if (a != a || b != b || c != c) return {NaN, NaN};
  if (a == 0.0) {
    if (b == 0.0) return {NaN, NaN};
    double r = -c / b;
    return {r, r};
  }
  double disc = quadratic_discriminant(a, b, c);
  if (disc < 0) return {NaN, NaN};
  double sq = std::sqrt(disc);
  double q = -0.5 * (b + (b < 0 ? -sq : sq));
  if (q == 0.0) return {0.0, 0.0};
  double r1 = q / a, r2 = c / q;
  return r1 <= r2 ? std::tuple<double, double>{r1, r2} : std::tuple<double, double>{r2, r1};
}
inline std::tuple<double, double> quadratic_vertex(double a, double b, double c) {
  if (a == 0.0) return {NaN, NaN};
  double x = -b / (2.0 * a);
  return {x, std::fma(a * x, x, std::fma(b, x, c))};
}

}  // namespace scrub::math
