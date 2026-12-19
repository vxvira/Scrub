// Root finding: bracketing / open iterations as callable templates (for `define`d functions), plus closed-form
// solvers and sampled-data helpers that are catalogued (stdlib/math/numerical.toml).
//
// Callable template API (not catalogued: the Scrub language cannot pass functions into catalog functions yet).
// F is any callable `double(double)`. `tol` is an absolute tolerance on x; a relative term of 4 ulp is always
// added, so tol = 0 is fine. Every routine returns NaN when the bracket is invalid, a value is non-finite or the
// iteration cap `maxit` is reached without convergence.
//   bisection(f, a, b, tol, maxit)          bracketing, linear convergence, always converges if f(a) f(b) < 0
//   regula_falsi_root(f, a, b, tol, maxit)  Illinois variant, superlinear, keeps the bracket
//   ridder_root(f, a, b, tol, maxit)        exponential-fit bracketing, quadratic convergence
//   brent_root(f, a, b, tol, maxit)         Brent's zeroin: bisection + secant + inverse quadratic interpolation
//   newton_root(f, df, x0, tol, maxit)      Newton-Raphson
//   newton_bracketed(f, df, a, b, tol, maxit)   safeguarded Newton (rtsafe): Newton steps inside a bracket
//   secant_root(f, x0, x1, tol, maxit)      secant method
//   halley_root(f, df, d2f, x0, tol, maxit) Halley (cubic convergence)
//   steffensen_root(f, x0, tol, maxit)      derivative-free quadratic convergence
//   fixed_point_iteration(g, x0, tol, maxit)  x <- g(x)
//   find_roots_in_interval(f, a, b, n_scan, tol)  all sign-change roots on a grid, polished with Brent (Vec)
//   bracket_roots(f, a, b, n_scan)          list of [lo, hi] sub-intervals with a sign change
//   find_bracket(f, x0, step, maxit)        expands an interval around x0 until f changes sign
// A future compiler feature will bind `define`d functions to these templates.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

namespace detail::roots {

inline constexpr double eps = std::numeric_limits<double>::epsilon();

inline bool fin(double x) { return x - x == 0.0; }
inline double sgn_of(double x) { return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0); }

struct Cx {
  double re = 0, im = 0;
};
inline Cx operator+(Cx a, Cx b) { return {a.re + b.re, a.im + b.im}; }
inline Cx operator-(Cx a, Cx b) { return {a.re - b.re, a.im - b.im}; }
inline Cx operator*(Cx a, Cx b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
inline Cx operator*(double s, Cx a) { return {s * a.re, s * a.im}; }
inline Cx operator/(Cx a, Cx b) {
  if (std::fabs(b.re) >= std::fabs(b.im)) {
    double r = b.im / b.re, d = b.re + b.im * r;
    return {(a.re + a.im * r) / d, (a.im - a.re * r) / d};
  }
  double r = b.re / b.im, d = b.re * r + b.im;
  return {(a.re * r + a.im) / d, (a.im * r - a.re) / d};
}
inline double cabs(Cx a) { return std::hypot(a.re, a.im); }
// principal square root
inline Cx csqrt(Cx z) {
  if (z.re == 0 && z.im == 0) return {0, 0};
  double m = cabs(z);
  double t = std::sqrt(0.5 * (m + std::fabs(z.re)));
  if (z.re >= 0) return {t, z.im / (2 * t)};
  return {std::fabs(z.im) / (2 * t), z.im >= 0 ? t : -t};
}

// Horner on coefficients in descending order; also returns the derivative.
inline void horner(const double* c, int deg, Cx z, Cx& p, Cx& dp) {
  p = {c[0], 0};
  dp = {0, 0};
  for (int i = 1; i <= deg; ++i) {
    dp = dp * z + p;
    p = p * z + Cx{c[i], 0};
  }
}
inline void horner_real(const double* c, int deg, double x, double& p, double& dp) {
  p = c[0];
  dp = 0;
  for (int i = 1; i <= deg; ++i) {
    dp = dp * x + p;
    p = p * x + c[i];
  }
}
// A few Newton steps on the original polynomial; keeps the better of old/new, so it can only improve.
inline Cx polish(const double* c, int deg, Cx z) {
  if (z.im == 0.0) {
    double x = z.re, p, dp;
    horner_real(c, deg, x, p, dp);
    for (int it = 0; it < 6 && dp != 0 && p != 0; ++it) {
      double xn = x - p / dp, pn, dpn;
      horner_real(c, deg, xn, pn, dpn);
      if (!(std::fabs(pn) < std::fabs(p))) break;
      x = xn;
      p = pn;
      dp = dpn;
    }
    return {x, 0.0};
  }
  Cx p, dp;
  horner(c, deg, z, p, dp);
  for (int it = 0; it < 6 && cabs(dp) != 0 && cabs(p) != 0; ++it) {
    Cx zn = z - p / dp, pn, dpn;
    horner(c, deg, zn, pn, dpn);
    if (!(cabs(pn) < cabs(p))) break;
    z = zn;
    p = pn;
    dp = dpn;
  }
  return z;
}
inline void sort_roots(Cx* r, int n) {
  std::sort(r, r + n, [](const Cx& a, const Cx& b) { return a.re < b.re || (a.re == b.re && a.im < b.im); });
}

// a x^2 + b x + c, a != 0, no cancellation (q = -(b + sign(b) sqrt(disc))/2).
inline void quadratic(double a, double b, double c, Cx* out) {
  double disc = b * b - 4 * a * c;
  if (disc >= 0) {
    double s = std::sqrt(disc);
    double q = -0.5 * (b + (b >= 0 ? s : -s));
    if (q == 0) {  // b == 0 and disc == 0: double root at 0
      out[0] = out[1] = {0, 0};
      return;
    }
    out[0] = {q / a, 0};
    out[1] = {c / q, 0};
  } else {
    double re = -b / (2 * a), im = std::sqrt(-disc) / (2 * std::fabs(a));
    out[0] = {re, -im};
    out[1] = {re, im};
  }
}

// a x^3 + b x^2 + c x + d, a != 0. Cardano (one real root) or trigonometric (three real), then Newton polish.
inline void cubic(double a, double b, double c, double d, Cx* out) {
  const double c0[4] = {a, b, c, d};
  double B = b / a, C = c / a, D = d / a;
  double p = C - B * B / 3.0, q = 2.0 * B * B * B / 27.0 - B * C / 3.0 + D;
  double shift = B / 3.0;
  double disc = q * q / 4.0 + p * p * p / 27.0;
  if (q == 0) {
    out[0] = {-shift, 0};
    if (p > 0) {
      out[1] = {-shift, -std::sqrt(p)};
      out[2] = {-shift, std::sqrt(p)};
    } else {
      double s = std::sqrt(-p);
      out[1] = {-s - shift, 0};
      out[2] = {s - shift, 0};
    }
  } else if (disc >= 0) {
    double sd = std::sqrt(disc);
    double A1 = -q / 2 + sd, B1 = -q / 2 - sd;
    double u = std::cbrt(std::fabs(A1) >= std::fabs(B1) ? A1 : B1);
    double v = u != 0 ? -p / (3 * u) : 0.0;
    out[0] = {u + v - shift, 0};
    double re = -(u + v) / 2 - shift, im = 0.8660254037844386467637 * (u - v);
    out[1] = {re, -std::fabs(im)};
    out[2] = {re, std::fabs(im)};
    if (im == 0) {  // multiple root: all three real
      out[1] = {re, 0};
      out[2] = {re, 0};
    }
  } else {
    double m = 2 * std::sqrt(-p / 3);
    double arg = 3 * q / (p * m);
    arg = std::max(-1.0, std::min(1.0, arg));
    double th = std::acos(arg) / 3;
    for (int k = 0; k < 3; ++k) out[k] = {m * std::cos(th - 2.0943951023931954923 * k) - shift, 0};
  }
  for (int k = 0; k < 3; ++k) out[k] = polish(c0, 3, out[k]);
  sort_roots(out, 3);
}

inline void quartic(double a, double b, double c, double d, double e, Cx* out) {
  const double c0[5] = {a, b, c, d, e};
  double B = b / a, C = c / a, D = d / a, E = e / a;
  double shift = B / 4.0;
  double p = C - 3.0 * B * B / 8.0;
  double q = D - B * C / 2.0 + B * B * B / 8.0;
  double r = E - B * D / 4.0 + B * B * C / 16.0 - 3.0 * B * B * B * B / 256.0;
  double scale = std::max({1.0, std::fabs(p) * std::sqrt(std::fabs(p)), std::pow(std::fabs(r), 0.75)});
  Cx y[4];
  if (std::fabs(q) <= 1e-13 * scale) {  // biquadratic y^4 + p y^2 + r
    Cx z[2];
    double dd = p * p - 4 * r;
    if (dd >= 0) {
      double s = std::sqrt(dd);
      double qq = -0.5 * (p + (p >= 0 ? s : -s));
      z[0] = {qq, 0};
      z[1] = {qq != 0 ? r / qq : 0.0, 0};
    } else {
      z[0] = {-p / 2, -std::sqrt(-dd) / 2};
      z[1] = {-p / 2, std::sqrt(-dd) / 2};
    }
    for (int k = 0; k < 2; ++k) {
      Cx s = csqrt(z[k]);
      y[2 * k] = s;
      y[2 * k + 1] = {-s.re, -s.im};
    }
  } else {
    Cx rc[3];
    cubic(8.0, 8.0 * p, 2.0 * p * p - 8.0 * r, -q * q, rc);
    double m = rc[0].re;
    bool have = false;
    for (int k = 0; k < 3; ++k)
      if (rc[k].im == 0 && (!have || rc[k].re > m)) {
        m = rc[k].re;
        have = true;
      }
    double s = std::sqrt(2 * m);
    double h1 = p / 2 + m - q / (2 * s), h2 = p / 2 + m + q / (2 * s);
    Cx qa[2], qb[2];
    quadratic(1.0, s, h1, qa);
    quadratic(1.0, -s, h2, qb);
    y[0] = qa[0];
    y[1] = qa[1];
    y[2] = qb[0];
    y[3] = qb[1];
  }
  for (int k = 0; k < 4; ++k) {
    y[k].re -= shift;
    out[k] = polish(c0, 4, y[k]);
  }
  sort_roots(out, 4);
}

inline bool all_fin(std::span<const double> v) {
  for (double x : v)
    if (!fin(x)) return false;
  return true;
}
inline std::tuple<Vec, Vec> pack(const Cx* r, int n) {
  Vec re(static_cast<std::size_t>(n)), im(static_cast<std::size_t>(n));
  for (int i = 0; i < n; ++i) {
    re[static_cast<std::size_t>(i)] = r[i].re;
    im[static_cast<std::size_t>(i)] = r[i].im;
  }
  return {std::move(re), std::move(im)};
}

}  // namespace detail::roots

// ======================================================================= callable templates

// Bisection. Requires f(a) and f(b) of opposite sign (or an exact zero at an endpoint).
template <class F>
double bisection(F&& f, double a, double b, double tol = 1e-12, int maxit = 200) {
  using namespace detail::roots;
  double fa = f(a), fb = f(b);
  if (!fin(a) || !fin(b) || !fin(fa) || !fin(fb)) return NaN;
  if (fa == 0) return a;
  if (fb == 0) return b;
  if ((fa > 0) == (fb > 0)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    double m = 0.5 * (a + b), fm = f(m);
    if (!fin(fm)) return NaN;
    if (fm == 0) return m;
    if ((fm > 0) == (fa > 0)) {
      a = m;
      fa = fm;
    } else {
      b = m;
      fb = fm;
    }
    if (std::fabs(b - a) <= tol + 4 * eps * std::fabs(m)) return 0.5 * (a + b);
  }
  return NaN;
}

// Regula falsi with the Illinois modification (halves the retained endpoint's f value to avoid stagnation).
template <class F>
double regula_falsi_root(F&& f, double a, double b, double tol = 1e-12, int maxit = 200) {
  using namespace detail::roots;
  double fa = f(a), fb = f(b);
  if (!fin(a) || !fin(b) || !fin(fa) || !fin(fb)) return NaN;
  if (fa == 0) return a;
  if (fb == 0) return b;
  if ((fa > 0) == (fb > 0)) return NaN;
  int side = 0;
  double x = a;
  for (int i = 0; i < maxit; ++i) {
    x = (a * fb - b * fa) / (fb - fa);
    double fx = f(x);
    if (!fin(fx) || !fin(x)) return NaN;
    if (fx == 0) return x;
    if ((fx > 0) == (fb > 0)) {
      b = x;
      fb = fx;
      if (side == -1) fa *= 0.5;
      side = -1;
    } else {
      a = x;
      fa = fx;
      if (side == 1) fb *= 0.5;
      side = 1;
    }
    if (std::fabs(b - a) <= tol + 4 * eps * std::fabs(x)) return x;
  }
  return NaN;
}

// Ridder's method.
template <class F>
double ridder_root(F&& f, double a, double b, double tol = 1e-12, int maxit = 100) {
  using namespace detail::roots;
  double fl = f(a), fh = f(b);
  if (!fin(a) || !fin(b) || !fin(fl) || !fin(fh)) return NaN;
  if (fl == 0) return a;
  if (fh == 0) return b;
  if ((fl > 0) == (fh > 0)) return NaN;
  double xl = a, xh = b, ans = NaN;
  for (int j = 0; j < maxit; ++j) {
    double xm = 0.5 * (xl + xh), fm = f(xm);
    if (!fin(fm)) return NaN;
    double s = std::sqrt(fm * fm - fl * fh);
    if (s == 0) return fm == 0 ? xm : ans;
    double xnew = xm + (xm - xl) * ((fl >= fh ? 1.0 : -1.0) * fm / s);
    if (!fin(xnew)) return NaN;
    if (!is_nan(ans) && std::fabs(xnew - ans) <= tol + 4 * eps * std::fabs(xnew)) return xnew;
    ans = xnew;
    double fnew = f(ans);
    if (!fin(fnew)) return NaN;
    if (fnew == 0) return ans;
    if (sgn_of(fm) * sgn_of(fnew) < 0) {
      xl = xm;
      fl = fm;
      xh = ans;
      fh = fnew;
    } else if (sgn_of(fl) * sgn_of(fnew) < 0) {
      xh = ans;
      fh = fnew;
    } else if (sgn_of(fh) * sgn_of(fnew) < 0) {
      xl = ans;
      fl = fnew;
    } else {
      return ans;
    }
    if (std::fabs(xh - xl) <= tol + 4 * eps * std::fabs(ans)) return ans;
  }
  return NaN;
}

// Brent's method (zeroin). Guaranteed convergence for a valid bracket; usually superlinear.
template <class F>
double brent_root(F&& f, double a, double b, double tol = 1e-12, int maxit = 200) {
  using namespace detail::roots;
  double fa = f(a), fb = f(b);
  if (!fin(a) || !fin(b) || !fin(fa) || !fin(fb)) return NaN;
  if (fa == 0) return a;
  if (fb == 0) return b;
  if ((fa > 0) == (fb > 0)) return NaN;
  double c = b, fc = fb, d = b - a, e = d;
  for (int it = 0; it < maxit; ++it) {
    if ((fb > 0) == (fc > 0)) {
      c = a;
      fc = fa;
      d = b - a;
      e = d;
    }
    if (std::fabs(fc) < std::fabs(fb)) {
      a = b;
      b = c;
      c = a;
      fa = fb;
      fb = fc;
      fc = fa;
    }
    double tol1 = 2 * eps * std::fabs(b) + 0.5 * tol;
    double xm = 0.5 * (c - b);
    if (std::fabs(xm) <= tol1 || fb == 0) return b;
    if (std::fabs(e) >= tol1 && std::fabs(fa) > std::fabs(fb)) {
      double s = fb / fa, p, q;
      if (a == c) {
        p = 2 * xm * s;
        q = 1 - s;
      } else {
        double qq = fa / fc, r = fb / fc;
        p = s * (2 * xm * qq * (qq - r) - (b - a) * (r - 1));
        q = (qq - 1) * (r - 1) * (s - 1);
      }
      if (p > 0) q = -q;
      p = std::fabs(p);
      double min1 = 3 * xm * q - std::fabs(tol1 * q), min2 = std::fabs(e * q);
      if (2 * p < (min1 < min2 ? min1 : min2)) {
        e = d;
        d = p / q;
      } else {
        d = xm;
        e = d;
      }
    } else {
      d = xm;
      e = d;
    }
    a = b;
    fa = fb;
    b += std::fabs(d) > tol1 ? d : (xm >= 0 ? tol1 : -tol1);
    fb = f(b);
    if (!fin(fb)) return NaN;
  }
  return NaN;
}

// Newton-Raphson with derivative df.
template <class F, class DF>
double newton_root(F&& f, DF&& df, double x0, double tol = 1e-12, int maxit = 100) {
  using namespace detail::roots;
  double x = x0;
  if (!fin(x)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    double fx = f(x), dfx = df(x);
    if (!fin(fx) || !fin(dfx) || dfx == 0) return NaN;
    if (fx == 0) return x;
    double dx = fx / dfx;
    x -= dx;
    if (!fin(x)) return NaN;
    if (std::fabs(dx) <= tol + 4 * eps * std::fabs(x)) return x;
  }
  return NaN;
}

// Safeguarded Newton inside a bracket (falls back to bisection when a Newton step leaves the bracket or converges too slowly).
template <class F, class DF>
double newton_bracketed(F&& f, DF&& df, double a, double b, double tol = 1e-12, int maxit = 200) {
  using namespace detail::roots;
  double fa = f(a), fb = f(b);
  if (!fin(a) || !fin(b) || !fin(fa) || !fin(fb)) return NaN;
  if (fa == 0) return a;
  if (fb == 0) return b;
  if ((fa > 0) == (fb > 0)) return NaN;
  double xl = fa < 0 ? a : b, xh = fa < 0 ? b : a;  // f(xl) < 0 < f(xh)
  double x = 0.5 * (a + b), dxold = std::fabs(b - a), dx = dxold;
  double fx = f(x), dfx = df(x);
  for (int i = 0; i < maxit; ++i) {
    if (!fin(fx) || !fin(dfx)) return NaN;
    if ((((x - xh) * dfx - fx) * ((x - xl) * dfx - fx) > 0) || (std::fabs(2 * fx) > std::fabs(dxold * dfx))) {
      dxold = dx;
      dx = 0.5 * (xh - xl);
      x = xl + dx;
      if (xl == x) return x;
    } else {
      dxold = dx;
      dx = fx / dfx;
      double t = x;
      x -= dx;
      if (t == x) return x;
    }
    if (std::fabs(dx) <= tol + 4 * eps * std::fabs(x)) return x;
    fx = f(x);
    dfx = df(x);
    if (fx == 0) return x;
    if (fx < 0)
      xl = x;
    else
      xh = x;
  }
  return NaN;
}

template <class F>
double secant_root(F&& f, double x0, double x1, double tol = 1e-12, int maxit = 100) {
  using namespace detail::roots;
  double f0 = f(x0), f1 = f(x1);
  if (!fin(x0) || !fin(x1) || !fin(f0) || !fin(f1)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    if (f1 == 0) return x1;
    if (f1 == f0) return NaN;
    double x2 = x1 - f1 * (x1 - x0) / (f1 - f0);
    if (!fin(x2)) return NaN;
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = f(x1);
    if (!fin(f1)) return NaN;
    if (std::fabs(x1 - x0) <= tol + 4 * eps * std::fabs(x1)) return x1;
  }
  return NaN;
}

template <class F, class DF, class D2F>
double halley_root(F&& f, DF&& df, D2F&& d2f, double x0, double tol = 1e-12, int maxit = 100) {
  using namespace detail::roots;
  double x = x0;
  if (!fin(x)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    double fx = f(x), d1 = df(x), d2 = d2f(x);
    if (!fin(fx) || !fin(d1) || !fin(d2)) return NaN;
    if (fx == 0) return x;
    double den = 2 * d1 * d1 - fx * d2;
    if (den == 0) return NaN;
    double dx = 2 * fx * d1 / den;
    x -= dx;
    if (!fin(x)) return NaN;
    if (std::fabs(dx) <= tol + 4 * eps * std::fabs(x)) return x;
  }
  return NaN;
}

// Steffensen's method: Aitken-accelerated fixed point on g(x) = x - f(x), no derivative needed.
template <class F>
double steffensen_root(F&& f, double x0, double tol = 1e-12, int maxit = 100) {
  using namespace detail::roots;
  double x = x0;
  if (!fin(x)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    double fx = f(x);
    if (!fin(fx)) return NaN;
    if (fx == 0) return x;
    double den = f(x + fx) - fx;
    if (!fin(den) || den == 0) return NaN;
    double dx = fx * fx / den;
    x -= dx;
    if (!fin(x)) return NaN;
    if (std::fabs(dx) <= tol + 4 * eps * std::fabs(x)) return x;
  }
  return NaN;
}

// Fixed-point iteration x <- g(x); converges when |g'| < 1 near the fixed point.
template <class G>
double fixed_point_iteration(G&& g, double x0, double tol = 1e-12, int maxit = 1000) {
  using namespace detail::roots;
  double x = x0;
  if (!fin(x)) return NaN;
  for (int i = 0; i < maxit; ++i) {
    double xn = g(x);
    if (!fin(xn)) return NaN;
    if (std::fabs(xn - x) <= tol + 4 * eps * std::fabs(xn)) return xn;
    x = xn;
  }
  return NaN;
}

// Sub-intervals [lo, hi] of [a, b] (n_scan equal cells) where f changes sign or vanishes at a grid point.
template <class F>
std::vector<std::pair<double, double>> bracket_roots(F&& f, double a, double b, std::int64_t n_scan = 200) {
  using namespace detail::roots;
  std::vector<std::pair<double, double>> out;
  if (!fin(a) || !fin(b) || n_scan < 1 || n_scan > 10'000'000 || !(a < b)) return out;
  double x0 = a, f0 = f(a);
  for (std::int64_t i = 1; i <= n_scan; ++i) {
    double x1 = i == n_scan ? b : a + (b - a) * static_cast<double>(i) / static_cast<double>(n_scan);
    double f1 = f(x1);
    if (fin(f0) && fin(f1) && (f0 == 0 || f1 == 0 || (f0 > 0) != (f1 > 0))) out.emplace_back(x0, x1);
    x0 = x1;
    f0 = f1;
  }
  return out;
}

// All roots of f on [a, b] that show up as sign changes on an n_scan grid (even-multiplicity roots are missed).
template <class F>
Vec find_roots_in_interval(F&& f, double a, double b, std::int64_t n_scan = 200, double tol = 1e-12) {
  Vec roots;
  for (auto [lo, hi] : bracket_roots(f, a, b, n_scan)) {
    double r;
    if (f(lo) == 0)
      r = lo;
    else if (f(hi) == 0)
      r = hi;
    else
      r = brent_root(f, lo, hi, tol);
    if (!is_nan(r) && (roots.empty() || std::fabs(r - roots.back()) > 1e-9 * (1 + std::fabs(r)))) roots.push_back(r);
  }
  return roots;
}

// Expands [x0 - step, x0 + step] geometrically until f changes sign. Returns {NaN, NaN} on failure.
template <class F>
std::pair<double, double> find_bracket(F&& f, double x0, double step = 1.0, int maxit = 60) {
  using namespace detail::roots;
  if (!fin(x0) || !fin(step) || step <= 0) return {NaN, NaN};
  double lo = x0 - step, hi = x0 + step, flo = f(lo), fhi = f(hi);
  for (int i = 0; i < maxit; ++i) {
    if (fin(flo) && fin(fhi) && ((flo > 0) != (fhi > 0) || flo == 0 || fhi == 0)) return {lo, hi};
    double w = hi - lo;
    lo -= w;
    hi += w;
    flo = f(lo);
    fhi = f(hi);
  }
  return {NaN, NaN};
}

// ======================================================================= catalogued: single steps and counts

inline double newton_step(double x, double fx, double dfx) { return x - fx / dfx; }
inline double halley_step(double x, double fx, double dfx, double d2fx) {
  return x - 2.0 * fx * dfx / (2.0 * dfx * dfx - fx * d2fx);
}
inline double secant_step(double x0, double x1, double f0, double f1) { return x1 - f1 * (x1 - x0) / (f1 - f0); }
inline double ridder_step(double a, double b, double fa, double fb, double fm) {
  double m = 0.5 * (a + b), s = std::sqrt(fm * fm - fa * fb);
  if (s == 0) return NaN;
  return m + (m - a) * ((fa >= fb ? 1.0 : -1.0) * fm / s);
}
inline double inverse_quadratic_step(double x0, double x1, double x2, double f0, double f1, double f2) {
  return x0 * f1 * f2 / ((f0 - f1) * (f0 - f2)) + x1 * f0 * f2 / ((f1 - f0) * (f1 - f2)) +
         x2 * f0 * f1 / ((f2 - f0) * (f2 - f1));
}
inline std::int64_t bisection_step_count(double a, double b, double tol) {
  double w = std::fabs(b - a);
  if (!(tol > 0) || !detail::roots::fin(w) || !detail::roots::fin(tol)) return -1;
  if (w <= tol) return 0;
  double n = std::ceil(std::log2(w / tol));
  if (n > 2000) return -1;
  return static_cast<std::int64_t>(n);
}
inline double newton_sqrt(double a, std::int64_t iterations) {
  if (is_nan(a) || a < 0 || iterations < 0 || iterations > 1000) return NaN;
  if (a == 0) return 0.0;
  if (!detail::roots::fin(a)) return a;
  double x = a >= 1 ? a : 1.0;  // starts above the root so the iteration decreases monotonically
  for (std::int64_t i = 0; i < iterations; ++i) x = 0.5 * (x + a / x);
  return x;
}
// Solves E - e sin E = M (Kepler's equation) for the eccentric anomaly E, elliptic orbits 0 <= e < 1.
inline double kepler_solve(double mean_anomaly, double ecc) {
  using namespace detail::roots;
  if (!fin(mean_anomaly) || !(ecc >= 0 && ecc < 1)) return NaN;
  const double two_pi = 6.283185307179586476925;
  double k = std::floor((mean_anomaly + 3.14159265358979323846) / two_pi);
  double M = mean_anomaly - k * two_pi;  // in [-pi, pi)
  double E = ecc < 0.8 ? M : (M >= 0 ? 3.14159265358979323846 : -3.14159265358979323846);
  for (int i = 0; i < 50; ++i) {
    double f = E - ecc * std::sin(E) - M, fp = 1 - ecc * std::cos(E);
    double dE = f / fp;
    E -= dE;
    if (std::fabs(dE) <= 4 * eps * std::max(1.0, std::fabs(E))) break;
  }
  return E + k * two_pi;
}

// ======================================================================= catalogued: sampled data

// x positions where the piecewise-linear curve through (x[i], y[i]) crosses zero. Points with y == 0 count once;
// segments touching a NaN are skipped.
inline Vec zero_crossings(std::span<const double> x, std::span<const double> y) {
  Vec out;
  if (x.size() != y.size()) return out;
  const std::size_t n = x.size();
  for (std::size_t i = 0; i < n; ++i) {
    if (is_nan(y[i]) || is_nan(x[i])) continue;
    if (y[i] == 0) {
      out.push_back(x[i]);
      continue;
    }
    if (i + 1 < n && !is_nan(y[i + 1]) && !is_nan(x[i + 1]) && y[i + 1] != 0 && ((y[i] > 0) != (y[i + 1] > 0)))
      out.push_back(x[i] - y[i] * (x[i + 1] - x[i]) / (y[i + 1] - y[i]));
  }
  return out;
}
inline double first_zero_crossing(std::span<const double> x, std::span<const double> y) {
  Vec r = zero_crossings(x, y);
  return r.empty() ? NaN : r[0];
}
// Fractional indices (x = 0, 1, 2, ...) of zero crossings of y.
inline Vec zero_crossing_positions(std::span<const double> y) {
  Vec idx(y.size());
  for (std::size_t i = 0; i < y.size(); ++i) idx[i] = static_cast<double>(i);
  return zero_crossings(idx, y);
}
// Number of sign changes along the non-zero, non-NaN entries.
inline std::int64_t sign_changes(std::span<const double> y) {
  std::int64_t n = 0;
  int last = 0;
  for (double v : y) {
    if (is_nan(v) || v == 0) continue;
    int s = v > 0 ? 1 : -1;
    if (last != 0 && s != last) ++n;
    last = s;
  }
  return n;
}

// ======================================================================= catalogued: closed-form polynomial solvers
// Return (real parts, imaginary parts), sorted by real part then imaginary part. A zero leading coefficient lowers
// the degree. Any non-finite coefficient gives empty series.

inline std::tuple<Vec, Vec> quadratic_roots_complex(double a, double b, double c) {
  using namespace detail::roots;
  if (!fin(a) || !fin(b) || !fin(c)) return {Vec{}, Vec{}};
  Cx r[2];
  if (a == 0) {
    if (b == 0) return {Vec{}, Vec{}};
    r[0] = {-c / b, 0};
    return pack(r, 1);
  }
  quadratic(a, b, c, r);
  sort_roots(r, 2);
  return pack(r, 2);
}

inline std::tuple<Vec, Vec> cubic_roots(double a, double b, double c, double d) {
  using namespace detail::roots;
  if (!fin(a) || !fin(b) || !fin(c) || !fin(d)) return {Vec{}, Vec{}};
  if (a == 0) return quadratic_roots_complex(b, c, d);
  Cx r[3];
  cubic(a, b, c, d, r);
  return pack(r, 3);
}

inline std::tuple<Vec, Vec> quartic_roots(double a, double b, double c, double d, double e) {
  using namespace detail::roots;
  if (!fin(a) || !fin(b) || !fin(c) || !fin(d) || !fin(e)) return {Vec{}, Vec{}};
  if (a == 0) return cubic_roots(b, c, d, e);
  Cx r[4];
  quartic(a, b, c, d, e, r);
  return pack(r, 4);
}

inline double cubic_discriminant(double a, double b, double c, double d) {
  return 18 * a * b * c * d - 4 * b * b * b * d + b * b * c * c - 4 * a * c * c * c - 27 * a * a * d * d;
}
inline double quartic_discriminant(double a, double b, double c, double d, double e) {
  double a2 = a * a, a3 = a2 * a, b2 = b * b, b3 = b2 * b, b4 = b2 * b2, c2 = c * c, c3 = c2 * c, c4 = c2 * c2,
         d2 = d * d, d3 = d2 * d, d4 = d2 * d2, e2 = e * e, e3 = e2 * e;
  return 256 * a3 * e3 - 192 * a2 * b * d * e2 - 128 * a2 * c2 * e2 + 144 * a2 * c * d2 * e - 27 * a2 * d4 +
         144 * a * b2 * c * e2 - 6 * a * b2 * d2 * e - 80 * a * b * c2 * d * e + 18 * a * b * c * d3 +
         16 * a * c4 * e - 4 * a * c3 * d2 - 27 * b4 * e2 + 18 * b3 * c * d * e - 4 * b3 * d3 - 4 * b2 * c3 * e +
         b2 * c2 * d2;
}

// Cramer's rule. Singular systems (|det| below 1e-14 of the product of row norms) give NaN entries.
inline Vec cramer_2x2(double a11, double a12, double a21, double a22, double b1, double b2) {
  double det = a11 * a22 - a12 * a21;
  double scale = std::hypot(a11, a12) * std::hypot(a21, a22);
  if (!(std::fabs(det) > 1e-14 * scale)) return Vec{NaN, NaN};
  return Vec{(b1 * a22 - a12 * b2) / det, (a11 * b2 - b1 * a21) / det};
}
inline Vec cramer_3x3(double a11, double a12, double a13, double a21, double a22, double a23, double a31, double a32,
                      double a33, double b1, double b2, double b3) {
  auto det3 = [](double p, double q, double r, double s, double t, double u, double v, double w, double x) {
    return p * (t * x - u * w) - q * (s * x - u * v) + r * (s * w - t * v);
  };
  double det = det3(a11, a12, a13, a21, a22, a23, a31, a32, a33);
  double scale = std::hypot(a11, a12, a13) * std::hypot(a21, a22, a23) * std::hypot(a31, a32, a33);
  if (!(std::fabs(det) > 1e-14 * scale)) return Vec{NaN, NaN, NaN};
  return Vec{det3(b1, a12, a13, b2, a22, a23, b3, a32, a33) / det, det3(a11, b1, a13, a21, b2, a23, a31, b3, a33) / det,
             det3(a11, a12, b1, a21, a22, b2, a31, a32, b3) / det};
}

}  // namespace scrub::math
