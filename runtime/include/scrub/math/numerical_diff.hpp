// Numerical differentiation (sampled data + callable templates) and compensated summation.
//
// Callable template API (not catalogued). F is `double(double)` unless stated; `h` is the step.
//   derivative_central(f, x, h)       (f(x+h) - f(x-h)) / 2h, O(h^2)
//   derivative_forward(f, x, h)       (f(x+h) - f(x)) / h, O(h)
//   derivative_five_point_f(f, x, h)  O(h^4)
//   derivative_richardson(f, x, h, &err)  Ridders' extrapolation of central differences, returns value + error estimate
//   second_derivative_f(f, x, h)      (f(x+h) - 2 f(x) + f(x-h)) / h^2
//   gradient_f(f, x, h)   f: double(std::span<const double>) -> Vec of partials
//   jacobian_f(F, x, h)   F: Vec(std::span<const double>) -> Matrix (m x n)
//   hessian_f(f, x, h)    f: double(std::span<const double>) -> Matrix (n x n)
// Sampled-data functions that take `dx` use uniform spacing; `_xy` variants take the abscissae.
// Edges that a stencil cannot reach are NaN unless the description of the function says otherwise.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

// ======================================================================= sampled differentiation

inline Vec diff_forward(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  for (std::size_t i = 0; i + 1 < y.size(); ++i) out[i] = (y[i + 1] - y[i]) / dx;
  return out;
}
inline Vec diff_backward(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  for (std::size_t i = 1; i < y.size(); ++i) out[i] = (y[i] - y[i - 1]) / dx;
  return out;
}
inline Vec diff_central(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  for (std::size_t i = 1; i + 1 < y.size(); ++i) out[i] = (y[i + 1] - y[i - 1]) / (2.0 * dx);
  return out;
}
inline Vec diff_five_point(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  for (std::size_t i = 2; i + 2 < y.size(); ++i)
    out[i] = (y[i - 2] - 8.0 * y[i - 1] + 8.0 * y[i + 1] - y[i + 2]) / (12.0 * dx);
  return out;
}

// numpy.gradient for uniform spacing; edge_order 1 or 2.
inline Vec gradient(std::span<const double> y, double dx, std::int64_t edge_order = 1) {
  const std::size_t n = y.size();
  if ((edge_order != 1 && edge_order != 2) || n < static_cast<std::size_t>(edge_order) + 1 || !(dx != 0)) return Vec(n, NaN);
  Vec g(n);
  for (std::size_t i = 1; i + 1 < n; ++i) g[i] = (y[i + 1] - y[i - 1]) / (2.0 * dx);
  if (edge_order == 1) {
    g[0] = (y[1] - y[0]) / dx;
    g[n - 1] = (y[n - 1] - y[n - 2]) / dx;
  } else {
    g[0] = (-1.5 * y[0] + 2.0 * y[1] - 0.5 * y[2]) / dx;
    g[n - 1] = (1.5 * y[n - 1] - 2.0 * y[n - 2] + 0.5 * y[n - 3]) / dx;
  }
  return g;
}

// numpy.gradient(y, x) for non-uniform spacing (second-order interior formula).
inline Vec gradient_xy(std::span<const double> x, std::span<const double> y, std::int64_t edge_order = 1) {
  const std::size_t n = y.size();
  if (x.size() != n || (edge_order != 1 && edge_order != 2) || n < static_cast<std::size_t>(edge_order) + 1) return Vec(n, NaN);
  Vec g(n);
  for (std::size_t i = 1; i + 1 < n; ++i) {
    double hl = x[i] - x[i - 1], hr = x[i + 1] - x[i];
    g[i] = -hr / (hl * (hl + hr)) * y[i - 1] + (hr - hl) / (hl * hr) * y[i] + hl / (hr * (hl + hr)) * y[i + 1];
  }
  if (edge_order == 1) {
    g[0] = (y[1] - y[0]) / (x[1] - x[0]);
    g[n - 1] = (y[n - 1] - y[n - 2]) / (x[n - 1] - x[n - 2]);
  } else {
    double d1 = x[1] - x[0], d2 = x[2] - x[1];
    g[0] = -(2 * d1 + d2) / (d1 * (d1 + d2)) * y[0] + (d1 + d2) / (d1 * d2) * y[1] - d1 / (d2 * (d1 + d2)) * y[2];
    d1 = x[n - 2] - x[n - 3];
    d2 = x[n - 1] - x[n - 2];
    g[n - 1] = d2 / (d1 * (d1 + d2)) * y[n - 3] - (d2 + d1) / (d1 * d2) * y[n - 2] + (2 * d2 + d1) / (d2 * (d1 + d2)) * y[n - 1];
  }
  return g;
}

// Second derivative; interior central, edges use second-order one-sided stencils (4 points; 3 points when n == 3).
inline Vec second_derivative(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n < 3 || !(dx != 0)) return Vec(n, NaN);
  const double d2 = dx * dx;
  Vec out(n);
  for (std::size_t i = 1; i + 1 < n; ++i) out[i] = (y[i - 1] - 2.0 * y[i] + y[i + 1]) / d2;
  if (n >= 4) {
    out[0] = (2.0 * y[0] - 5.0 * y[1] + 4.0 * y[2] - y[3]) / d2;
    out[n - 1] = (2.0 * y[n - 1] - 5.0 * y[n - 2] + 4.0 * y[n - 3] - y[n - 4]) / d2;
  } else {
    out[0] = out[n - 1] = out[1];
  }
  return out;
}
inline Vec third_derivative(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  const double d3 = dx * dx * dx;
  for (std::size_t i = 2; i + 2 < y.size(); ++i)
    out[i] = (-y[i - 2] + 2.0 * y[i - 1] - 2.0 * y[i + 1] + y[i + 2]) / (2.0 * d3);
  return out;
}
inline Vec fourth_derivative(std::span<const double> y, double dx) {
  Vec out(y.size(), NaN);
  const double d4 = dx * dx * dx * dx;
  for (std::size_t i = 2; i + 2 < y.size(); ++i)
    out[i] = (y[i - 2] - 4.0 * y[i - 1] + 6.0 * y[i] - 4.0 * y[i + 1] + y[i + 2]) / d4;
  return out;
}

// numpy.diff(y, order): repeated forward differences, length n - order.
inline Vec finite_difference(std::span<const double> y, std::int64_t order) {
  if (order < 0 || static_cast<std::size_t>(order) >= y.size() + 1 || order > 1000) return {};
  Vec cur(y.begin(), y.end());
  for (std::int64_t k = 0; k < order; ++k) {
    if (cur.empty()) return {};
    for (std::size_t i = 0; i + 1 < cur.size(); ++i) cur[i] = cur[i + 1] - cur[i];
    cur.pop_back();
  }
  return cur;
}

// Fornberg's algorithm: weights w_j such that f^(order)(x0) ~ sum w_j f(points[j]) for arbitrary distinct points.
inline Vec fd_weights(std::int64_t order, double x0, std::span<const double> points) {
  const std::size_t n = points.size();
  if (order < 0 || n == 0 || static_cast<std::size_t>(order) >= n || !(x0 - x0 == 0.0)) return {};
  for (double p : points)
    if (!(p - p == 0.0)) return {};
  const std::size_t M = static_cast<std::size_t>(order);
  std::vector<Vec> c(n, Vec(M + 1, 0.0));
  double c1 = 1.0, c4 = points[0] - x0;
  c[0][0] = 1.0;
  for (std::size_t i = 1; i < n; ++i) {
    std::size_t mn = std::min(i, M);
    double c2 = 1.0, c5 = c4;
    c4 = points[i] - x0;
    for (std::size_t j = 0; j < i; ++j) {
      double c3 = points[i] - points[j];
      c2 *= c3;
      if (c3 == 0) return Vec(n, NaN);
      if (j == i - 1) {
        for (std::size_t k = mn; k >= 1; --k) c[i][k] = c1 * (static_cast<double>(k) * c[i - 1][k - 1] - c5 * c[i - 1][k]) / c2;
        c[i][0] = -c1 * c5 * c[i - 1][0] / c2;
      }
      for (std::size_t k = mn; k >= 1; --k) c[j][k] = (c4 * c[j][k] - static_cast<double>(k) * c[j][k - 1]) / c3;
      c[j][0] = c4 * c[j][0] / c3;
    }
    c1 = c2;
  }
  Vec w(n);
  for (std::size_t j = 0; j < n; ++j) w[j] = c[j][M];
  return w;
}

// ======================================================================= callable templates

template <class F>
double derivative_central(F&& f, double x, double h = 1e-5) {
  return (f(x + h) - f(x - h)) / (2.0 * h);
}
template <class F>
double derivative_forward(F&& f, double x, double h = 1e-7) {
  return (f(x + h) - f(x)) / h;
}
template <class F>
double derivative_five_point_f(F&& f, double x, double h = 1e-3) {
  return (f(x - 2 * h) - 8.0 * f(x - h) + 8.0 * f(x + h) - f(x + 2 * h)) / (12.0 * h);
}
// Ridders' method; h is a starting step (not required to be small). err receives an error estimate.
template <class F>
double derivative_richardson(F&& f, double x, double h = 0.1, double* err = nullptr) {
  constexpr int NTAB = 10;
  constexpr double CON = 1.4, CON2 = CON * CON, SAFE = 2.0;
  if (!(h > 0) || !(x - x == 0.0)) return NaN;
  double a[NTAB][NTAB], ans = NaN, e = std::numeric_limits<double>::infinity();
  a[0][0] = (f(x + h) - f(x - h)) / (2.0 * h);
  for (int i = 1; i < NTAB; ++i) {
    h /= CON;
    a[0][i] = (f(x + h) - f(x - h)) / (2.0 * h);
    double fac = CON2;
    for (int j = 1; j <= i; ++j) {
      a[j][i] = (a[j - 1][i] * fac - a[j - 1][i - 1]) / (fac - 1.0);
      fac *= CON2;
      double errt = std::max(std::fabs(a[j][i] - a[j - 1][i]), std::fabs(a[j][i] - a[j - 1][i - 1]));
      if (errt <= e) {
        e = errt;
        ans = a[j][i];
      }
    }
    if (std::fabs(a[i][i] - a[i - 1][i - 1]) >= SAFE * e) break;
  }
  if (err) *err = e;
  return ans;
}
template <class F>
double second_derivative_f(F&& f, double x, double h = 1e-4) {
  return (f(x + h) - 2.0 * f(x) + f(x - h)) / (h * h);
}
template <class F>
Vec gradient_f(F&& f, std::span<const double> x, double h = 1e-6) {
  Vec p(x.begin(), x.end()), g(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) {
    p[i] = x[i] + h;
    double fp = f(std::span<const double>(p));
    p[i] = x[i] - h;
    double fm = f(std::span<const double>(p));
    p[i] = x[i];
    g[i] = (fp - fm) / (2.0 * h);
  }
  return g;
}
template <class F>
Matrix jacobian_f(F&& f, std::span<const double> x, double h = 1e-6) {
  const std::size_t n = x.size();
  Vec p(x.begin(), x.end());
  Matrix J;
  for (std::size_t j = 0; j < n; ++j) {
    p[j] = x[j] + h;
    Vec fp = f(std::span<const double>(p));
    p[j] = x[j] - h;
    Vec fm = f(std::span<const double>(p));
    p[j] = x[j];
    if (fp.size() != fm.size() || fp.empty()) return Matrix{};
    if (j == 0) J = Matrix(static_cast<i64>(fp.size()), static_cast<i64>(n), 0.0);
    for (std::size_t i = 0; i < fp.size(); ++i) J(static_cast<i64>(i), static_cast<i64>(j)) = (fp[i] - fm[i]) / (2.0 * h);
  }
  return J;
}
template <class F>
Matrix hessian_f(F&& f, std::span<const double> x, double h = 1e-4) {
  const std::size_t n = x.size();
  Matrix H(static_cast<i64>(n), static_cast<i64>(n), 0.0);
  Vec p(x.begin(), x.end());
  auto ev = [&](std::size_t i, double di, std::size_t j, double dj) {
    p[i] += di;
    p[j] += dj;
    double v = f(std::span<const double>(p));
    p[i] = x[i];
    p[j] = x[j];
    return v;
  };
  double f0 = f(x);
  for (std::size_t i = 0; i < n; ++i) {
    H(static_cast<i64>(i), static_cast<i64>(i)) = (ev(i, h, i, 0) - 2.0 * f0 + ev(i, -h, i, 0)) / (h * h);
    for (std::size_t j = i + 1; j < n; ++j) {
      double v = (ev(i, h, j, h) - ev(i, h, j, -h) - ev(i, -h, j, h) + ev(i, -h, j, -h)) / (4.0 * h * h);
      H(static_cast<i64>(i), static_cast<i64>(j)) = v;
      H(static_cast<i64>(j), static_cast<i64>(i)) = v;
    }
  }
  return H;
}

// ======================================================================= compensated summation
// All series sums skip NaN entries (like every Scrub aggregate). Infinities fall back to ordinary summation, so
// +inf stays +inf and +inf + -inf is NaN. An empty (or all-NaN) series sums to 0.

namespace detail::sums {
inline bool has_inf(std::span<const double> xs) {
  for (double x : xs)
    if (!is_nan(x) && !(x - x == 0.0)) return true;
  return false;
}
inline double plain(std::span<const double> xs) {
  double s = 0;
  for (double x : xs)
    if (!is_nan(x)) s += x;
  return s;
}
inline void two_sum(double a, double b, double& s, double& e) {
  s = a + b;
  double bb = s - a;
  e = (a - (s - bb)) + (b - bb);
}
inline double pairwise(const double* p, std::size_t n) {
  if (n <= 16) {
    double s = 0;
    for (std::size_t i = 0; i < n; ++i) s += p[i];
    return s;
  }
  std::size_t h = n / 2;
  return pairwise(p, h) + pairwise(p + h, n - h);
}
}  // namespace detail::sums

// Kahan-Babuska (Neumaier) summation: error independent of n for well-conditioned sums.
inline double sum_neumaier(std::span<const double> xs) {
  if (detail::sums::has_inf(xs)) return detail::sums::plain(xs);
  double s = 0, c = 0;
  for (double x : xs) {
    if (is_nan(x)) continue;
    double t = s + x;
    c += std::fabs(s) >= std::fabs(x) ? (s - t) + x : (x - t) + s;
    s = t;
  }
  return s + c;
}
// Classic Kahan summation.
inline double sum_kahan(std::span<const double> xs) {
  if (detail::sums::has_inf(xs)) return detail::sums::plain(xs);
  double s = 0, c = 0;
  for (double x : xs) {
    if (is_nan(x)) continue;
    double y = x - c, t = s + y;
    c = (t - s) - y;
    s = t;
  }
  return s;
}
// Klein's second-order iterated Kahan-Babuska summation.
inline double sum_klein(std::span<const double> xs) {
  if (detail::sums::has_inf(xs)) return detail::sums::plain(xs);
  double s = 0, cs = 0, ccs = 0;
  for (double x : xs) {
    if (is_nan(x)) continue;
    double t = s + x, c = std::fabs(s) >= std::fabs(x) ? (s - t) + x : (x - t) + s;
    s = t;
    t = cs + c;
    double cc = std::fabs(cs) >= std::fabs(c) ? (cs - t) + c : (c - t) + cs;
    cs = t;
    ccs += cc;
  }
  return s + cs + ccs;
}
// Recursive halving: O(log n) error growth with no extra state.
inline double sum_pairwise(std::span<const double> xs) {
  Vec clean;
  clean.reserve(xs.size());
  for (double x : xs)
    if (!is_nan(x)) clean.push_back(x);
  return detail::sums::pairwise(clean.data(), clean.size());
}
// Shewchuk exact summation with a single final rounding (Python math.fsum).
inline double sum_exact(std::span<const double> xs) {
  if (detail::sums::has_inf(xs)) return detail::sums::plain(xs);
  Vec p;
  for (double x : xs) {
    if (is_nan(x)) continue;
    std::size_t i = 0;
    for (std::size_t k = 0; k < p.size(); ++k) {
      double y = p[k];
      if (std::fabs(x) < std::fabs(y)) std::swap(x, y);
      double hi = x + y, lo = y - (hi - x);
      if (lo != 0.0) p[i++] = lo;
      x = hi;
    }
    p.resize(i);
    p.push_back(x);
    if (!(x - x == 0.0)) return x;  // overflow of an intermediate
  }
  if (p.empty()) return 0.0;
  std::size_t n = p.size();
  double hi = p[--n], lo = 0;
  while (n > 0) {
    double x = hi, y = p[--n];
    hi = x + y;
    lo = y - (hi - x);
    if (lo != 0.0) break;
  }
  if (n > 0 && ((lo < 0.0 && p[n - 1] < 0.0) || (lo > 0.0 && p[n - 1] > 0.0))) {
    double y = lo * 2.0, x = hi + y;
    if (y == x - hi) hi = x;
  }
  return hi;
}
// Running sum with Neumaier compensation; out[i] = sum of xs[0..i]. NaN entries are skipped (the running value carries).
inline Vec cumsum_kahan(std::span<const double> xs) {
  Vec out(xs.size());
  double s = 0, c = 0;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    double x = xs[i];
    if (!is_nan(x)) {
      double t = s + x;
      c += std::fabs(s) >= std::fabs(x) ? (s - t) + x : (x - t) + s;
      s = t;
    }
    out[i] = s + c;
  }
  return out;
}
// Ogita-Rump-Oishi Dot2: result as accurate as if computed in doubled precision. Pairs with a NaN are skipped.
inline double dot_compensated(std::span<const double> a, std::span<const double> b) {
  if (a.size() != b.size()) return NaN;
  double s = 0, c = 0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (is_nan(a[i]) || is_nan(b[i])) continue;
    double p = a[i] * b[i], pe = std::fma(a[i], b[i], -p);
    double t, te;
    detail::sums::two_sum(s, p, t, te);
    s = t;
    c += te + pe;
  }
  return s + c;
}
inline double mean_compensated(std::span<const double> xs) {
  std::size_t n = 0;
  for (double x : xs)
    if (!is_nan(x)) ++n;
  if (n == 0) return NaN;
  return sum_neumaier(xs) / static_cast<double>(n);
}

}  // namespace scrub::math
