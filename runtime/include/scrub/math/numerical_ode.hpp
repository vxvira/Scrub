// Ordinary differential equations: callable-template integrators (C++ API for future `define`d functions),
// linear-system / sampled-data integrators, closed-form helpers and named dynamical systems (catalogued).
//
// ---------------------------------------------------------------------------------------------------------------
// Callable template API (not catalogued; the compiler will bind `define`d functions to these later)
//   State is std::vector<double>. The right-hand side is any callable
//       void f(double t, const std::vector<double>& y, std::vector<double>& dydt)       // dydt is pre-sized to y.size()
//   Single steps (return y(t+h)):
//       ode_step_euler, ode_step_heun, ode_step_midpoint, ode_step_ralston, ode_step_rk4   (f, t, y, h)
//   Fixed-grid integrators returning a Matrix (steps+1 rows; column 0 = t, columns 1..n = state):
//       ode_euler, ode_heun, ode_midpoint, ode_ralston, ode_rk4       (f, t0, y0, t1, steps)
//       ode_implicit_euler, ode_trapezoidal, ode_bdf2                 (f, t0, y0, t1, steps)   Newton + finite-difference Jacobian
//       ode_adams_bashforth(f, order 1..4, ...), ode_adams_moulton_pc(f, order 2..4, ...)     (RK4 start-up)
//   Adaptive embedded pairs returning OdeSolution (accepted steps; .at(t) = cubic Hermite dense output):
//       ode_rk45 (Dormand-Prince), ode_rkf45 (Fehlberg), ode_rk23 (Bogacki-Shampine)
//           (f, t0, y0, t1, rtol = 1e-9, atol = 1e-12, h0 = 0 (auto), max_steps = 1000000)
//   Second-order systems q'' = a(t, q) with  void a(double t, const std::vector<double>& q, std::vector<double>& acc):
//       ode_velocity_verlet, ode_leapfrog, ode_symplectic_euler       (a, t0, q0, v0, t1, steps) -> columns t, q.., v..
//   Events: ode_event_rk4(f, g, t0, y0, t_max, h, direction) where  double g(double t, const std::vector<double>& y)
//   Invalid input (empty state, steps < 1, non-finite start, oversize output) yields an empty Matrix / failed solution.
// ---------------------------------------------------------------------------------------------------------------
#pragma once
#include "../core.hpp"
#if __has_include("linalg_decomp.hpp")
#include "linalg_decomp.hpp"
#define SCRUB_ODE_HAVE_LINALG 1
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace scrub::math {

namespace detail::ode {

using V = std::vector<double>;
inline constexpr std::size_t max_cells = std::size_t(1) << 25;  // 256 MB of doubles

inline bool fin(double x) { return x - x == 0.0; }
inline bool all_finite(const V& v) {
  for (double x : v)
    if (!fin(x)) return false;
  return true;
}
inline bool grid_ok(i64 steps, std::size_t n) {
  return steps >= 1 && n >= 1 && static_cast<std::size_t>(steps + 1) * (n + 1) <= max_cells;
}

// Gaussian elimination with partial pivoting, in place (a is n*n row-major). false when singular.
inline bool gauss_solve(V& a, V& b, std::size_t n) {
  for (std::size_t c = 0; c < n; ++c) {
    std::size_t p = c;
    double best = std::fabs(a[c * n + c]);
    for (std::size_t r = c + 1; r < n; ++r)
      if (std::fabs(a[r * n + c]) > best) best = std::fabs(a[r * n + c]), p = r;
    if (!(best > 1e-300) || !fin(best)) return false;
    if (p != c) {
      for (std::size_t j = 0; j < n; ++j) std::swap(a[c * n + j], a[p * n + j]);
      std::swap(b[c], b[p]);
    }
    for (std::size_t r = c + 1; r < n; ++r) {
      double m = a[r * n + c] / a[c * n + c];
      if (m == 0.0) continue;
      for (std::size_t j = c; j < n; ++j) a[r * n + j] -= m * a[c * n + j];
      b[r] -= m * b[c];
    }
  }
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    for (std::size_t j = i + 1; j < n; ++j) s -= a[i * n + j] * b[j];
    b[i] = s / a[i * n + i];
  }
  return true;
}

// Matrix exponential by scaling and squaring with a Taylor series (accuracy ~1e-14 for moderate norms).
inline Matrix expm_taylor(const Matrix& a) {
  const i64 n = a.rows;
  if (n < 1 || a.cols != n || a.a.size() != static_cast<std::size_t>(n * n) || n > 2000) return Matrix{};
  double nrm = 0.0;
  for (i64 j = 0; j < n; ++j) {
    double s = 0.0;
    for (i64 i = 0; i < n; ++i) s += std::fabs(a(i, j));
    nrm = std::max(nrm, s);
  }
  if (!fin(nrm)) return Matrix::nan_matrix(n, n);
  int sq = 0;
  while (nrm > 0.5 && sq < 80) nrm *= 0.5, ++sq;
  if (nrm > 0.5) return Matrix::nan_matrix(n, n);
  const double sc = std::ldexp(1.0, -sq);
  Matrix e = Matrix::identity(n), term = Matrix::identity(n), tmp(n, n);
  for (int k = 1; k <= 24; ++k) {
    for (i64 i = 0; i < n; ++i)
      for (i64 j = 0; j < n; ++j) {
        double s = 0.0;
        for (i64 l = 0; l < n; ++l) s += term(i, l) * a(l, j);
        tmp(i, j) = s * sc / k;
      }
    term = tmp;
    double tn = 0.0, en = 0.0;
    for (i64 i = 0; i < n * n; ++i) {
      e.a[static_cast<std::size_t>(i)] += term.a[static_cast<std::size_t>(i)];
      tn = std::max(tn, std::fabs(term.a[static_cast<std::size_t>(i)]));
      en = std::max(en, std::fabs(e.a[static_cast<std::size_t>(i)]));
    }
    if (tn <= 1e-18 * en) break;
  }
  for (int s = 0; s < sq; ++s) {
    for (i64 i = 0; i < n; ++i)
      for (i64 j = 0; j < n; ++j) {
        double v = 0.0;
        for (i64 l = 0; l < n; ++l) v += e(i, l) * e(l, j);
        tmp(i, j) = v;
      }
    e = tmp;
  }
  return e;
}

inline V matvec_flat(const Matrix& a, const V& x) {
  V y(static_cast<std::size_t>(a.rows), 0.0);
  for (i64 i = 0; i < a.rows; ++i) {
    double s = 0.0;
    for (i64 j = 0; j < a.cols; ++j) s += a(i, j) * x[static_cast<std::size_t>(j)];
    y[static_cast<std::size_t>(i)] = s;
  }
  return y;
}

inline void put_row(Matrix& m, i64 r, double t, const V& y) {
  m(r, 0) = t;
  for (std::size_t j = 0; j < y.size(); ++j) m(r, static_cast<i64>(j) + 1) = y[j];
}

// ---- explicit Runge-Kutta tableau for embedded pairs ----
template <int S>
struct Tableau {
  double c[S];
  double a[S][S];
  double b[S];  // weights of the propagated solution
  double e[S];  // b - b_hat: weights of the error estimate
  int q;        // order of the lower-order (error-estimating) method
  bool fsal;    // last stage equals f at the new point
};

}  // namespace detail::ode

inline constexpr detail::ode::Tableau<7> tableau_dopri5 = {
    {0.0, 1.0 / 5, 3.0 / 10, 4.0 / 5, 8.0 / 9, 1.0, 1.0},
    {{0},
     {1.0 / 5},
     {3.0 / 40, 9.0 / 40},
     {44.0 / 45, -56.0 / 15, 32.0 / 9},
     {19372.0 / 6561, -25360.0 / 2187, 64448.0 / 6561, -212.0 / 729},
     {9017.0 / 3168, -355.0 / 33, 46732.0 / 5247, 49.0 / 176, -5103.0 / 18656},
     {35.0 / 384, 0.0, 500.0 / 1113, 125.0 / 192, -2187.0 / 6784, 11.0 / 84}},
    {35.0 / 384, 0.0, 500.0 / 1113, 125.0 / 192, -2187.0 / 6784, 11.0 / 84, 0.0},
    {35.0 / 384 - 5179.0 / 57600, 0.0, 500.0 / 1113 - 7571.0 / 16695, 125.0 / 192 - 393.0 / 640,
     -2187.0 / 6784 + 92097.0 / 339200, 11.0 / 84 - 187.0 / 2100, -1.0 / 40},
    4, true};

inline constexpr detail::ode::Tableau<6> tableau_fehlberg45 = {
    {0.0, 1.0 / 4, 3.0 / 8, 12.0 / 13, 1.0, 1.0 / 2},
    {{0},
     {1.0 / 4},
     {3.0 / 32, 9.0 / 32},
     {1932.0 / 2197, -7200.0 / 2197, 7296.0 / 2197},
     {439.0 / 216, -8.0, 3680.0 / 513, -845.0 / 4104},
     {-8.0 / 27, 2.0, -3544.0 / 2565, 1859.0 / 4104, -11.0 / 40}},
    {16.0 / 135, 0.0, 6656.0 / 12825, 28561.0 / 56430, -9.0 / 50, 2.0 / 55},
    {16.0 / 135 - 25.0 / 216, 0.0, 6656.0 / 12825 - 1408.0 / 2565, 28561.0 / 56430 - 2197.0 / 4104, -9.0 / 50 + 1.0 / 5, 2.0 / 55},
    4, false};

inline constexpr detail::ode::Tableau<4> tableau_bogacki_shampine23 = {
    {0.0, 1.0 / 2, 3.0 / 4, 1.0},
    {{0}, {1.0 / 2}, {0.0, 3.0 / 4}, {2.0 / 9, 1.0 / 3, 4.0 / 9}},
    {2.0 / 9, 1.0 / 3, 4.0 / 9, 0.0},
    {2.0 / 9 - 7.0 / 24, 1.0 / 3 - 1.0 / 4, 4.0 / 9 - 1.0 / 3, -1.0 / 8},
    2, true};

// Result of an adaptive integration. y[i] is the state at t[i]; dy[i] the derivative there.
struct OdeSolution {
  std::vector<double> t;
  std::vector<std::vector<double>> y, dy;
  bool ok = false;
  std::int64_t accepted = 0, rejected = 0, evaluations = 0;

  std::vector<double> final_state() const { return y.empty() ? std::vector<double>{} : y.back(); }
  // Cubic Hermite interpolation between accepted steps (3rd-order accurate); empty when t is outside the range.
  std::vector<double> at(double tq) const {
    if (t.size() < 2) return t.size() == 1 && tq == t[0] ? y[0] : std::vector<double>{};
    const bool fwd = t.back() >= t.front();
    const double lo = fwd ? t.front() : t.back(), hi = fwd ? t.back() : t.front();
    if (!(tq >= lo && tq <= hi)) return {};
    std::size_t i = 0, j = t.size() - 1;
    while (j - i > 1) {
      std::size_t m = (i + j) / 2;
      if ((t[m] <= tq) == fwd) i = m; else j = m;
    }
    const double h = t[i + 1] - t[i], s = (tq - t[i]) / h;
    const double h00 = (1 + 2 * s) * (1 - s) * (1 - s), h10 = s * (1 - s) * (1 - s), h01 = s * s * (3 - 2 * s), h11 = s * s * (s - 1);
    std::vector<double> out(y[i].size());
    for (std::size_t k = 0; k < out.size(); ++k)
      out[k] = h00 * y[i][k] + h10 * h * dy[i][k] + h01 * y[i + 1][k] + h11 * h * dy[i + 1][k];
    return out;
  }
};

struct OdeEvent {
  bool found = false;
  double t = NaN;
  std::vector<double> y;
};

// ---------------------------------------------------------------------------------------------------------------
// Single explicit steps
// ---------------------------------------------------------------------------------------------------------------
template <class F>
std::vector<double> ode_step_euler(F&& f, double t, const std::vector<double>& y, double h) {
  const std::size_t n = y.size();
  std::vector<double> k(n, 0.0), out(y);
  f(t, y, k);
  for (std::size_t i = 0; i < n; ++i) out[i] += h * k[i];
  return out;
}

template <class F>
std::vector<double> ode_step_heun(F&& f, double t, const std::vector<double>& y, double h) {
  const std::size_t n = y.size();
  std::vector<double> k1(n, 0.0), k2(n, 0.0), tmp(n), out(n);
  f(t, y, k1);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + h * k1[i];
  f(t + h, tmp, k2);
  for (std::size_t i = 0; i < n; ++i) out[i] = y[i] + 0.5 * h * (k1[i] + k2[i]);
  return out;
}

template <class F>
std::vector<double> ode_step_midpoint(F&& f, double t, const std::vector<double>& y, double h) {
  const std::size_t n = y.size();
  std::vector<double> k1(n, 0.0), k2(n, 0.0), tmp(n), out(n);
  f(t, y, k1);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + 0.5 * h * k1[i];
  f(t + 0.5 * h, tmp, k2);
  for (std::size_t i = 0; i < n; ++i) out[i] = y[i] + h * k2[i];
  return out;
}

template <class F>
std::vector<double> ode_step_ralston(F&& f, double t, const std::vector<double>& y, double h) {
  const std::size_t n = y.size();
  std::vector<double> k1(n, 0.0), k2(n, 0.0), tmp(n), out(n);
  f(t, y, k1);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + (2.0 / 3.0) * h * k1[i];
  f(t + (2.0 / 3.0) * h, tmp, k2);
  for (std::size_t i = 0; i < n; ++i) out[i] = y[i] + h * (0.25 * k1[i] + 0.75 * k2[i]);
  return out;
}

template <class F>
std::vector<double> ode_step_rk4(F&& f, double t, const std::vector<double>& y, double h) {
  const std::size_t n = y.size();
  std::vector<double> k1(n, 0.0), k2(n, 0.0), k3(n, 0.0), k4(n, 0.0), tmp(n), out(n);
  f(t, y, k1);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + 0.5 * h * k1[i];
  f(t + 0.5 * h, tmp, k2);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + 0.5 * h * k2[i];
  f(t + 0.5 * h, tmp, k3);
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y[i] + h * k3[i];
  f(t + h, tmp, k4);
  for (std::size_t i = 0; i < n; ++i) out[i] = y[i] + h / 6.0 * (k1[i] + 2 * k2[i] + 2 * k3[i] + k4[i]);
  return out;
}

// Generic fixed-step driver: step(f, t, y, h) -> new state.
template <class F, class Step>
Matrix ode_fixed(F&& f, Step&& step, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  using namespace detail::ode;
  if (y0.empty() || !fin(t0) || !fin(t1) || !all_finite(y0) || !grid_ok(steps, y0.size())) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(y0.size()) + 1);
  std::vector<double> y = y0;
  const double h = (t1 - t0) / static_cast<double>(steps);
  put_row(out, 0, t0, y);
  for (i64 k = 0; k < steps; ++k) {
    y = step(f, t0 + h * static_cast<double>(k), y, h);
    put_row(out, k + 1, k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1), y);
  }
  return out;
}

template <class F>
Matrix ode_euler(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  return ode_fixed(f, [](auto& g, double t, const std::vector<double>& y, double h) { return ode_step_euler(g, t, y, h); }, t0, y0, t1, steps);
}
template <class F>
Matrix ode_heun(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  return ode_fixed(f, [](auto& g, double t, const std::vector<double>& y, double h) { return ode_step_heun(g, t, y, h); }, t0, y0, t1, steps);
}
template <class F>
Matrix ode_midpoint(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  return ode_fixed(f, [](auto& g, double t, const std::vector<double>& y, double h) { return ode_step_midpoint(g, t, y, h); }, t0, y0, t1, steps);
}
template <class F>
Matrix ode_ralston(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  return ode_fixed(f, [](auto& g, double t, const std::vector<double>& y, double h) { return ode_step_ralston(g, t, y, h); }, t0, y0, t1, steps);
}
template <class F>
Matrix ode_rk4(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  return ode_fixed(f, [](auto& g, double t, const std::vector<double>& y, double h) { return ode_step_rk4(g, t, y, h); }, t0, y0, t1, steps);
}

// ---------------------------------------------------------------------------------------------------------------
// Adaptive embedded Runge-Kutta
// ---------------------------------------------------------------------------------------------------------------
namespace detail::ode {

inline double rms_norm(const V& v) {
  if (v.empty()) return 0.0;
  double s = 0.0;
  for (double x : v) s += x * x;
  return std::sqrt(s / static_cast<double>(v.size()));
}

// Initial step size (Hairer, Norsett, Wanner, as used by SciPy).
template <class F>
double initial_step(F& f, double t0, const V& y0, const V& f0, int order, double rtol, double atol, double dir, double span) {
  const std::size_t n = y0.size();
  V scale(n), tmp(n);
  for (std::size_t i = 0; i < n; ++i) scale[i] = atol + std::fabs(y0[i]) * rtol;
  V a(n), b(n);
  for (std::size_t i = 0; i < n; ++i) a[i] = y0[i] / scale[i], b[i] = f0[i] / scale[i];
  const double d0 = rms_norm(a), d1 = rms_norm(b);
  const double h0 = (d0 < 1e-5 || d1 < 1e-5) ? 1e-6 : 0.01 * d0 / d1;
  for (std::size_t i = 0; i < n; ++i) tmp[i] = y0[i] + dir * h0 * f0[i];
  V f1(n, 0.0);
  f(t0 + dir * h0, tmp, f1);
  for (std::size_t i = 0; i < n; ++i) a[i] = (f1[i] - f0[i]) / scale[i];
  const double d2 = rms_norm(a) / h0;
  const double h1 = (d1 <= 1e-15 && d2 <= 1e-15) ? std::max(1e-6, h0 * 1e-3) : std::pow(0.01 / std::max(d1, d2), 1.0 / (order + 1));
  return std::min({100 * h0, h1, span});
}

// Advance (t, y) to tend. k0 holds f(t, y) on entry and exit; h is the (signed) trial step carried between calls.
// observe(t_old, t_new, y_new, k_new) is called after every accepted step.
template <int S, class F, class Obs>
bool advance(F& f, const Tableau<S>& tb, double& t, V& y, V& k0, double tend, double& h, double rtol, double atol, i64 max_steps,
             i64& accepted, i64& rejected, i64& evals, Obs&& observe) {
  const std::size_t n = y.size();
  const double dir = tend >= t ? 1.0 : -1.0;
  std::array<V, S> k;
  for (auto& v : k) v.assign(n, 0.0);
  V ytmp(n), ynew(n), err(n);
  bool prev_rejected = false;
  while ((tend - t) * dir > 0.0) {
    if (accepted + rejected >= max_steps) return false;
    double hh = std::fabs(h);
    if (!(hh > 0.0) || !fin(hh)) return false;
    bool last = false;
    if (hh >= (tend - t) * dir) hh = (tend - t) * dir, last = true;
    const double hs = hh * dir;
    k[0] = k0;
    for (int s = 1; s < S; ++s) {
      for (std::size_t i = 0; i < n; ++i) {
        double acc = 0.0;
        for (int j = 0; j < s; ++j) acc += tb.a[s][j] * k[j][i];
        ytmp[i] = y[i] + hs * acc;
      }
      f(t + tb.c[s] * hs, ytmp, k[s]);
      ++evals;
    }
    for (std::size_t i = 0; i < n; ++i) {
      double accb = 0.0, acce = 0.0;
      for (int s = 0; s < S; ++s) accb += tb.b[s] * k[s][i], acce += tb.e[s] * k[s][i];
      ynew[i] = y[i] + hs * accb;
      err[i] = hs * acce / (atol + rtol * std::max(std::fabs(y[i]), std::fabs(ynew[i])));
    }
    const double en = rms_norm(err);
    const double expo = -1.0 / (tb.q + 1);
    if (!(en <= 1.0)) {
      ++rejected;
      prev_rejected = true;
      const double factor = fin(en) ? std::max(0.2, 0.9 * std::pow(en, expo)) : 0.25;
      h = hh * factor * dir;
      if (std::fabs(h) < 8 * std::numeric_limits<double>::epsilon() * std::fabs(t)) return false;
      continue;
    }
    ++accepted;
    const double told = t;
    t = last ? tend : t + hs;
    y = ynew;
    if (tb.fsal) k0 = k[S - 1];
    else f(t, y, k0), ++evals;
    double factor = en == 0.0 ? 10.0 : std::min(10.0, 0.9 * std::pow(en, expo));
    if (prev_rejected) factor = std::min(1.0, factor);
    prev_rejected = false;
    h = hh * factor * dir;
    observe(told, t, y, k0);
  }
  return true;
}

template <int S, class F>
OdeSolution adaptive(F& f, const Tableau<S>& tb, double t0, const V& y0, double t1, double rtol, double atol, double h0, i64 max_steps) {
  OdeSolution sol;
  if (y0.empty() || !fin(t0) || !fin(t1) || !all_finite(y0) || !(rtol > 0.0) || !(atol >= 0.0) || !fin(rtol) || !fin(atol)) return sol;
  V y = y0, k0(y0.size(), 0.0);
  f(t0, y, k0);
  sol.evaluations = 1;
  sol.t.push_back(t0), sol.y.push_back(y), sol.dy.push_back(k0);
  if (t1 == t0) {
    sol.ok = true;
    return sol;
  }
  const double dir = t1 > t0 ? 1.0 : -1.0;
  double h = h0 > 0.0 ? h0 : initial_step(f, t0, y, k0, tb.q, rtol, atol, dir, std::fabs(t1 - t0));
  h *= dir;
  double t = t0;
  sol.evaluations += 1;
  sol.ok = advance(f, tb, t, y, k0, t1, h, rtol, atol, max_steps, sol.accepted, sol.rejected, sol.evaluations,
                   [&](double, double tn, const V& yn, const V& kn) { sol.t.push_back(tn), sol.y.push_back(yn), sol.dy.push_back(kn); });
  return sol;
}

}  // namespace detail::ode

template <class F>
OdeSolution ode_rk45(F&& f, double t0, const std::vector<double>& y0, double t1, double rtol = 1e-9, double atol = 1e-12,
                     double h0 = 0.0, std::int64_t max_steps = 1000000) {
  return detail::ode::adaptive(f, tableau_dopri5, t0, y0, t1, rtol, atol, h0, max_steps);
}
template <class F>
OdeSolution ode_rkf45(F&& f, double t0, const std::vector<double>& y0, double t1, double rtol = 1e-9, double atol = 1e-12,
                      double h0 = 0.0, std::int64_t max_steps = 1000000) {
  return detail::ode::adaptive(f, tableau_fehlberg45, t0, y0, t1, rtol, atol, h0, max_steps);
}
template <class F>
OdeSolution ode_rk23(F&& f, double t0, const std::vector<double>& y0, double t1, double rtol = 1e-6, double atol = 1e-9,
                     double h0 = 0.0, std::int64_t max_steps = 1000000) {
  return detail::ode::adaptive(f, tableau_bogacki_shampine23, t0, y0, t1, rtol, atol, h0, max_steps);
}

// ---------------------------------------------------------------------------------------------------------------
// Symplectic / second-order integrators for q'' = a(t, q)
// ---------------------------------------------------------------------------------------------------------------
namespace detail::ode {
template <class A, class Kernel>
Matrix second_order(A& acc, Kernel&& kernel, double t0, const V& q0, const V& v0, double t1, i64 steps) {
  const std::size_t n = q0.size();
  if (n == 0 || v0.size() != n || !fin(t0) || !fin(t1) || !all_finite(q0) || !all_finite(v0) || !grid_ok(steps, 2 * n)) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(2 * n) + 1);
  V q = q0, v = v0, a(n, 0.0);
  const double h = (t1 - t0) / static_cast<double>(steps);
  auto row = [&](i64 r, double t) {
    out(r, 0) = t;
    for (std::size_t i = 0; i < n; ++i) out(r, static_cast<i64>(i) + 1) = q[i], out(r, static_cast<i64>(n + i) + 1) = v[i];
  };
  row(0, t0);
  acc(t0, q, a);
  for (i64 k = 0; k < steps; ++k) {
    kernel(acc, t0 + h * static_cast<double>(k), h, q, v, a);
    row(k + 1, k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1));
  }
  return out;
}
}  // namespace detail::ode

// Velocity Verlet: q += h v + h^2/2 a; a' = a(q); v += h/2 (a + a'). Second order, symplectic, time-reversible.
template <class A>
Matrix ode_velocity_verlet(A&& acc, double t0, const std::vector<double>& q0, const std::vector<double>& v0, double t1, std::int64_t steps) {
  return detail::ode::second_order(
      acc,
      [](auto& ac, double t, double h, auto& q, auto& v, auto& a) {
        const std::size_t n = q.size();
        for (std::size_t i = 0; i < n; ++i) q[i] += h * v[i] + 0.5 * h * h * a[i];
        std::vector<double> an(n, 0.0);
        ac(t + h, q, an);
        for (std::size_t i = 0; i < n; ++i) v[i] += 0.5 * h * (a[i] + an[i]);
        a = an;
      },
      t0, q0, v0, t1, steps);
}

// Leapfrog in kick-drift-kick form (same trajectory as velocity Verlet up to rounding, velocities synchronised).
template <class A>
Matrix ode_leapfrog(A&& acc, double t0, const std::vector<double>& q0, const std::vector<double>& v0, double t1, std::int64_t steps) {
  return detail::ode::second_order(
      acc,
      [](auto& ac, double t, double h, auto& q, auto& v, auto& a) {
        const std::size_t n = q.size();
        for (std::size_t i = 0; i < n; ++i) v[i] += 0.5 * h * a[i];
        for (std::size_t i = 0; i < n; ++i) q[i] += h * v[i];
        ac(t + h, q, a);
        for (std::size_t i = 0; i < n; ++i) v[i] += 0.5 * h * a[i];
      },
      t0, q0, v0, t1, steps);
}

// Symplectic (semi-implicit) Euler: v += h a(q); q += h v. First order, symplectic.
template <class A>
Matrix ode_symplectic_euler(A&& acc, double t0, const std::vector<double>& q0, const std::vector<double>& v0, double t1, std::int64_t steps) {
  return detail::ode::second_order(
      acc,
      [](auto& ac, double t, double h, auto& q, auto& v, auto& a) {
        const std::size_t n = q.size();
        for (std::size_t i = 0; i < n; ++i) v[i] += h * a[i];
        for (std::size_t i = 0; i < n; ++i) q[i] += h * v[i];
        ac(t + h, q, a);
      },
      t0, q0, v0, t1, steps);
}

// ---------------------------------------------------------------------------------------------------------------
// Implicit methods (Newton with finite-difference Jacobian)
// ---------------------------------------------------------------------------------------------------------------
namespace detail::ode {

// Solve alpha*z - rhs - bh*f(tn, z) = 0 for z (alpha = 1 for all methods used here).
template <class F>
bool newton_implicit(F& f, double tn, V& z, const V& rhs, double bh, double tol, int maxit) {
  const std::size_t n = z.size();
  V fz(n, 0.0), fp(n, 0.0), r(n), zp(n);
  std::vector<double> jac(n * n);
  for (int it = 0; it < maxit; ++it) {
    f(tn, z, fz);
    for (std::size_t i = 0; i < n; ++i) r[i] = z[i] - rhs[i] - bh * fz[i];
    zp = z;
    for (std::size_t j = 0; j < n; ++j) {
      const double d = 1.4901161193847656e-8 * std::max(1.0, std::fabs(z[j]));
      zp[j] = z[j] + d;
      f(tn, zp, fp);
      zp[j] = z[j];
      for (std::size_t i = 0; i < n; ++i) jac[i * n + j] = (i == j ? 1.0 : 0.0) - bh * (fp[i] - fz[i]) / d;
    }
    V delta = r;
    if (!gauss_solve(jac, delta, n)) return false;
    double dn = 0.0, zn = 0.0;
    for (std::size_t i = 0; i < n; ++i) z[i] -= delta[i], dn = std::max(dn, std::fabs(delta[i])), zn = std::max(zn, std::fabs(z[i]));
    if (!fin(dn) || !fin(zn)) return false;
    if (dn <= tol * (1.0 + zn)) return true;
  }
  return false;
}

inline Matrix nan_traj(i64 steps, std::size_t n) { return Matrix::nan_matrix(steps + 1, static_cast<i64>(n) + 1); }

}  // namespace detail::ode

// Backward Euler: y1 = y0 + h f(t1, y1). L-stable, first order.
template <class F>
Matrix ode_implicit_euler(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps, double tol = 1e-12, int max_newton = 30) {
  using namespace detail::ode;
  if (y0.empty() || !fin(t0) || !fin(t1) || !all_finite(y0) || !grid_ok(steps, y0.size())) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(y0.size()) + 1);
  V y = y0;
  const double h = (t1 - t0) / static_cast<double>(steps);
  put_row(out, 0, t0, y);
  for (i64 k = 0; k < steps; ++k) {
    const double tn = k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1);
    V z = y;
    if (!newton_implicit(f, tn, z, y, h, tol, max_newton)) return nan_traj(steps, y0.size());
    y = z;
    put_row(out, k + 1, tn, y);
  }
  return out;
}

// Implicit trapezoidal rule (Crank-Nicolson): y1 = y0 + h/2 (f(t0,y0) + f(t1,y1)). A-stable, second order.
template <class F>
Matrix ode_trapezoidal(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps, double tol = 1e-12, int max_newton = 30) {
  using namespace detail::ode;
  if (y0.empty() || !fin(t0) || !fin(t1) || !all_finite(y0) || !grid_ok(steps, y0.size())) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(y0.size()) + 1);
  V y = y0, fy(y0.size(), 0.0), rhs(y0.size());
  const double h = (t1 - t0) / static_cast<double>(steps);
  put_row(out, 0, t0, y);
  for (i64 k = 0; k < steps; ++k) {
    const double tk = t0 + h * static_cast<double>(k), tn = k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1);
    f(tk, y, fy);
    for (std::size_t i = 0; i < y.size(); ++i) rhs[i] = y[i] + 0.5 * h * fy[i];
    V z = y;
    if (!newton_implicit(f, tn, z, rhs, 0.5 * h, tol, max_newton)) return nan_traj(steps, y0.size());
    y = z;
    put_row(out, k + 1, tn, y);
  }
  return out;
}

// BDF2: y2 = 4/3 y1 - 1/3 y0 + 2/3 h f(t2, y2); the first step is backward Euler. A-stable, second order.
template <class F>
Matrix ode_bdf2(F&& f, double t0, const std::vector<double>& y0, double t1, std::int64_t steps, double tol = 1e-12, int max_newton = 30) {
  using namespace detail::ode;
  if (y0.empty() || !fin(t0) || !fin(t1) || !all_finite(y0) || !grid_ok(steps, y0.size())) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(y0.size()) + 1);
  V yprev = y0, y = y0, rhs(y0.size());
  const double h = (t1 - t0) / static_cast<double>(steps);
  put_row(out, 0, t0, y);
  for (i64 k = 0; k < steps; ++k) {
    const double tn = k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1);
    V z = y;
    bool ok;
    if (k == 0) {
      ok = newton_implicit(f, tn, z, y, h, tol, max_newton);
    } else {
      for (std::size_t i = 0; i < y.size(); ++i) rhs[i] = 4.0 / 3.0 * y[i] - 1.0 / 3.0 * yprev[i];
      ok = newton_implicit(f, tn, z, rhs, 2.0 / 3.0 * h, tol, max_newton);
    }
    if (!ok) return nan_traj(steps, y0.size());
    yprev = y;
    y = z;
    put_row(out, k + 1, tn, y);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Linear multistep: Adams-Bashforth (explicit, order 1-4) and Adams-Bashforth-Moulton PECE (order 2-4)
// ---------------------------------------------------------------------------------------------------------------
namespace detail::ode {
inline void ab_coeffs(int p, double* c) {
  static const double tab[5][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {1.5, -0.5, 0, 0}, {23.0 / 12, -16.0 / 12, 5.0 / 12, 0}, {55.0 / 24, -59.0 / 24, 37.0 / 24, -9.0 / 24}};
  for (int i = 0; i < 4; ++i) c[i] = tab[p][i];
}
inline void am_coeffs(int p, double* c) {  // weights of f(n+1), f(n), f(n-1), f(n-2)
  static const double tab[5][4] = {{0, 0, 0, 0}, {1, 0, 0, 0}, {0.5, 0.5, 0, 0}, {5.0 / 12, 8.0 / 12, -1.0 / 12, 0}, {9.0 / 24, 19.0 / 24, -5.0 / 24, 1.0 / 24}};
  for (int i = 0; i < 4; ++i) c[i] = tab[p][i];
}
template <class F>
Matrix multistep(F& f, int p, bool pece, double t0, const V& y0, double t1, i64 steps) {
  const std::size_t n = y0.size();
  if (n == 0 || !fin(t0) || !fin(t1) || !all_finite(y0) || !grid_ok(steps, n)) return Matrix{};
  Matrix out(steps + 1, static_cast<i64>(n) + 1);
  const double h = (t1 - t0) / static_cast<double>(steps);
  std::vector<V> ys(1, y0), fs;  // fs[j] = f(t_j, ys[j])
  V tmp(n, 0.0);
  f(t0, y0, tmp);
  fs.push_back(tmp);
  put_row(out, 0, t0, y0);
  double ca[4], cm[4];
  ab_coeffs(p, ca);
  if (pece) am_coeffs(p, cm);
  for (i64 k = 0; k < steps; ++k) {
    const double tn = k + 1 == steps ? t1 : t0 + h * static_cast<double>(k + 1);
    V ynew;
    if (k + 1 < p) {  // start-up with RK4
      ynew = ode_step_rk4(f, t0 + h * static_cast<double>(k), ys[static_cast<std::size_t>(k)], h);
    } else {
      ynew = ys[static_cast<std::size_t>(k)];
      for (int j = 0; j < p; ++j)
        for (std::size_t i = 0; i < n; ++i) ynew[i] += h * ca[j] * fs[static_cast<std::size_t>(k - j)][i];
      if (pece) {
        V fp(n, 0.0);
        f(tn, ynew, fp);
        ynew = ys[static_cast<std::size_t>(k)];
        for (std::size_t i = 0; i < n; ++i) ynew[i] += h * cm[0] * fp[i];
        for (int j = 1; j < p; ++j)
          for (std::size_t i = 0; i < n; ++i) ynew[i] += h * cm[j] * fs[static_cast<std::size_t>(k - j + 1)][i];
      }
    }
    V fn(n, 0.0);
    f(tn, ynew, fn);
    ys.push_back(ynew);
    fs.push_back(fn);
    put_row(out, k + 1, tn, ynew);
  }
  return out;
}
}  // namespace detail::ode

template <class F>
Matrix ode_adams_bashforth(F&& f, int order, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  if (order < 1 || order > 4) return Matrix{};
  return detail::ode::multistep(f, order, false, t0, y0, t1, steps);
}
template <class F>
Matrix ode_adams_moulton_pc(F&& f, int order, double t0, const std::vector<double>& y0, double t1, std::int64_t steps) {
  if (order < 2 || order > 4) return Matrix{};
  return detail::ode::multistep(f, order, true, t0, y0, t1, steps);
}

// ---------------------------------------------------------------------------------------------------------------
// Event location: integrate with RK4 (step h) until g(t, y) changes sign; direction 0 any, +1 rising, -1 falling.
// ---------------------------------------------------------------------------------------------------------------
template <class F, class G>
OdeEvent ode_event_rk4(F&& f, G&& g, double t0, const std::vector<double>& y0, double t_max, double h, int direction = 0) {
  using namespace detail::ode;
  OdeEvent ev;
  if (y0.empty() || !fin(t0) || !fin(t_max) || !all_finite(y0) || !(h > 0.0) || !fin(h) || !(t_max > t0)) return ev;
  V y = y0;
  double t = t0, gp = g(t, y);
  if (!fin(gp)) return ev;
  const i64 cap = 100000000;
  for (i64 k = 0; k < cap && t < t_max; ++k) {
    const double hh = std::min(h, t_max - t);
    V yn = ode_step_rk4(f, t, y, hh);
    const double gn = g(t + hh, yn);
    if (!fin(gn)) return ev;
    const bool cross = (gp < 0.0 && gn >= 0.0 && direction >= 0) || (gp > 0.0 && gn <= 0.0 && direction <= 0);
    if (cross) {
      double lo = 0.0, hi = 1.0, glo = gp;
      V ym = yn;
      for (int it = 0; it < 200 && hi - lo > 1e-16; ++it) {
        const double mid = 0.5 * (lo + hi);
        ym = ode_step_rk4(f, t, y, mid * hh);
        const double gm = g(t + mid * hh, ym);
        if ((glo < 0.0) == (gm < 0.0) && gm != 0.0) lo = mid, glo = gm;
        else hi = mid;
      }
      const double th = 0.5 * (lo + hi);
      ev.found = true;
      ev.t = t + th * hh;
      ev.y = ode_step_rk4(f, t, y, th * hh);
      return ev;
    }
    y = std::move(yn);
    t += hh;
    gp = gn;
  }
  return ev;
}

// ===============================================================================================================
// Catalogued functions
// ===============================================================================================================
namespace detail::ode {
inline bool lin_ok(const Matrix& a, const V& y0, double t_end, i64 steps) {
  return a.rows >= 1 && a.cols == a.rows && a.a.size() == static_cast<std::size_t>(a.rows * a.cols) && y0.size() == static_cast<std::size_t>(a.rows) &&
         fin(t_end) && all_finite(y0) && grid_ok(steps, y0.size());
}
inline bool all_finite_matrix(const Matrix& a) {
  for (double x : a.a)
    if (!fin(x)) return false;
  return true;
}
inline auto linear_rhs(const Matrix& a) {
  return [&a](double, const V& y, V& dy) {
    for (i64 i = 0; i < a.rows; ++i) {
      double s = 0.0;
      for (i64 j = 0; j < a.cols; ++j) s += a(i, j) * y[static_cast<std::size_t>(j)];
      dy[static_cast<std::size_t>(i)] = s;
    }
  };
}
}  // namespace detail::ode

inline Matrix ode_linear_euler(const Matrix& a, std::span<const double> y0, double t_end, std::int64_t steps) {
  std::vector<double> y(y0.begin(), y0.end());
  if (!detail::ode::lin_ok(a, y, t_end, steps) || !detail::ode::all_finite_matrix(a)) return Matrix{};
  return ode_euler(detail::ode::linear_rhs(a), 0.0, y, t_end, steps);
}
inline Matrix ode_linear_heun(const Matrix& a, std::span<const double> y0, double t_end, std::int64_t steps) {
  std::vector<double> y(y0.begin(), y0.end());
  if (!detail::ode::lin_ok(a, y, t_end, steps) || !detail::ode::all_finite_matrix(a)) return Matrix{};
  return ode_heun(detail::ode::linear_rhs(a), 0.0, y, t_end, steps);
}
inline Matrix ode_linear_rk4(const Matrix& a, std::span<const double> y0, double t_end, std::int64_t steps) {
  std::vector<double> y(y0.begin(), y0.end());
  if (!detail::ode::lin_ok(a, y, t_end, steps) || !detail::ode::all_finite_matrix(a)) return Matrix{};
  return ode_rk4(detail::ode::linear_rhs(a), 0.0, y, t_end, steps);
}
inline Matrix ode_linear_exact(const Matrix& a, std::span<const double> y0, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  std::vector<double> y(y0.begin(), y0.end());
  if (!lin_ok(a, y, t_end, steps) || !all_finite_matrix(a)) return Matrix{};
  Matrix ah = a;
  const double h = t_end / static_cast<double>(steps);
  for (double& x : ah.a) x *= h;
  Matrix p = expm_taylor(ah);
  Matrix out(steps + 1, a.rows + 1);
  put_row(out, 0, 0.0, y);
  for (i64 k = 0; k < steps; ++k) {
    y = matvec_flat(p, y);
    put_row(out, k + 1, k + 1 == steps ? t_end : h * static_cast<double>(k + 1), y);
  }
  return out;
}
inline std::vector<double> ode_linear_solution(const Matrix& a, std::span<const double> y0, double t) {
  using namespace detail::ode;
  std::vector<double> y(y0.begin(), y0.end());
  if (!lin_ok(a, y, t, 1) || !all_finite_matrix(a)) return {};
  Matrix at = a;
  for (double& x : at.a) x *= t;
  return matvec_flat(expm_taylor(at), y);
}

// Max-norm difference between one step of `method` and the exact step exp(A h) y.
inline double ode_linear_local_error(const Matrix& a, std::span<const double> y, double h, std::string_view method) {
  using namespace detail::ode;
  std::vector<double> y0(y.begin(), y.end());
  if (!lin_ok(a, y0, h, 1) || !all_finite_matrix(a) || !fin(h)) return NaN;
  auto rhs = linear_rhs(a);
  std::vector<double> num;
  if (method == "euler") num = ode_step_euler(rhs, 0.0, y0, h);
  else if (method == "heun") num = ode_step_heun(rhs, 0.0, y0, h);
  else if (method == "midpoint") num = ode_step_midpoint(rhs, 0.0, y0, h);
  else if (method == "ralston") num = ode_step_ralston(rhs, 0.0, y0, h);
  else if (method == "rk4") num = ode_step_rk4(rhs, 0.0, y0, h);
  else return NaN;
  std::vector<double> ex = ode_linear_solution(a, y, h);
  if (ex.size() != num.size()) return NaN;
  double m = 0.0;
  for (std::size_t i = 0; i < num.size(); ++i) m = std::max(m, std::fabs(num[i] - ex[i]));
  return m;
}

// |R(z)| for z = re + i im, the stability function of a one-step method.
inline double ode_stability_modulus(double re, double im, std::string_view method) {
  if (!detail::ode::fin(re) || !detail::ode::fin(im)) return NaN;
  struct C {
    double r, i;
  };
  auto mul = [](C x, C y) { return C{x.r * y.r - x.i * y.i, x.r * y.i + x.i * y.r}; };
  auto add = [](C x, C y) { return C{x.r + y.r, x.i + y.i}; };
  auto scale = [](C x, double s) { return C{x.r * s, x.i * s}; };
  auto div = [](C x, C y) {
    const double d = y.r * y.r + y.i * y.i;
    return C{(x.r * y.r + x.i * y.i) / d, (x.i * y.r - x.r * y.i) / d};
  };
  const C z{re, im}, one{1.0, 0.0};
  int deg = -1;
  if (method == "euler") deg = 1;
  else if (method == "heun" || method == "midpoint" || method == "ralston") deg = 2;
  else if (method == "rk3") deg = 3;
  else if (method == "rk4") deg = 4;
  C r{0.0, 0.0};
  if (deg > 0) {  // Horner on sum z^k/k!
    for (int k = deg; k >= 0; --k) r = add(one, scale(mul(r, z), 1.0 / (k + 1)));
    // after loop r = sum_{k=0}^{deg} z^k/k!  (Horner with factorial weights)
    return std::hypot(r.r, r.i);
  }
  if (method == "backward_euler") {
    C den = add(one, scale(z, -1.0));
    if (den.r == 0.0 && den.i == 0.0) return Inf;
    r = div(one, den);
    return std::hypot(r.r, r.i);
  }
  if (method == "trapezoidal") {
    C den = add(one, scale(z, -0.5)), num = add(one, scale(z, 0.5));
    if (den.r == 0.0 && den.i == 0.0) return Inf;
    r = div(num, den);
    return std::hypot(r.r, r.i);
  }
  return NaN;
}

// Largest step h with |R(h*lam)| <= 1 for real lam < 0 (contiguous from 0). Inf for A-stable implicit methods.
inline double ode_max_stable_step(double lam, std::string_view method) {
  if (!detail::ode::fin(lam) || !(lam < 0.0)) return NaN;
  if (method == "backward_euler" || method == "trapezoidal") return Inf;
  if (!detail::ode::fin(ode_stability_modulus(-1.0, 0.0, method))) return NaN;
  double lo = 0.0, hi = 0.0;
  const double dx = 1e-3;
  for (int i = 1; i <= 20000; ++i) {
    if (ode_stability_modulus(-dx * i, 0.0, method) > 1.0) {
      lo = dx * (i - 1), hi = dx * i;
      break;
    }
  }
  if (hi == 0.0) return Inf;
  for (int it = 0; it < 100; ++it) {
    const double mid = 0.5 * (lo + hi);
    if (ode_stability_modulus(-mid, 0.0, method) > 1.0) hi = mid;
    else lo = mid;
  }
  return 0.5 * (lo + hi) / std::fabs(lam);
}

// Stiffness ratio max|Re(lambda)| / min|Re(lambda)| over the eigenvalues of a (all must have negative real part).
#ifdef SCRUB_ODE_HAVE_LINALG
inline double stiffness_ratio(const Matrix& a) {
  if (a.rows < 1 || a.cols != a.rows || !detail::ode::all_finite_matrix(a)) return NaN;
  auto [re, im] = eigenvalues(a);
  if (re.empty()) return NaN;
  double mx = 0.0, mn = Inf;
  for (double r : re) {
    if (!(r < 0.0)) return NaN;
    mx = std::max(mx, -r), mn = std::min(mn, -r);
  }
  return mx / mn;
}
#endif

// ---- closed forms ----
inline double exp_growth_value(double n0, double rate, double t) { return n0 * std::exp(rate * t); }
inline double exp_decay_value(double n0, double rate, double t) { return n0 * std::exp(-rate * t); }
inline double decay_rate_from_half_life(double half_life) { return half_life > 0.0 ? 0.6931471805599453094 / half_life : NaN; }
inline double half_life_from_decay_rate(double rate) { return rate > 0.0 ? 0.6931471805599453094 / rate : NaN; }
inline double logistic_growth_value(double n0, double rate, double capacity, double t) {
  if (!(capacity > 0.0) || !(n0 > 0.0)) return NaN;
  const double e = std::exp(-rate * t);
  return capacity / (1.0 + (capacity - n0) / n0 * e);
}
inline double newton_cooling_value(double temp0, double ambient, double k, double t) { return ambient + (temp0 - ambient) * std::exp(-k * t); }

inline double damped_oscillator_value(double x0, double v0, double omega, double zeta, double t) {
  if (!(omega > 0.0) || !(zeta >= 0.0)) return NaN;
  const double a = zeta * omega, c = v0 + a * x0;
  const double w2 = zeta < 1.0 ? omega * std::sqrt((1.0 - zeta) * (1.0 + zeta)) : omega * std::sqrt((zeta - 1.0) * (zeta + 1.0));
  const double u = w2 * t;
  if (zeta < 1.0) {
    const double sinc = std::fabs(u) < 1e-8 ? 1.0 - u * u / 6.0 : std::sin(u) / u;
    return std::exp(-a * t) * (x0 * std::cos(u) + c * t * sinc);
  }
  const double sinhc = std::fabs(u) < 1e-8 ? 1.0 + u * u / 6.0 : std::sinh(u) / u;
  return std::exp(-a * t) * (x0 * std::cosh(u) + c * t * sinhc);
}

// Exact period of a pendulum of given length for amplitude theta0 in [0, pi): T = 2 pi sqrt(L/g) / AGM(1, cos(theta0/2)).
inline double pendulum_period(double length, double g, double theta0) {
  if (!(length > 0.0) || !(g > 0.0) || !detail::ode::fin(theta0)) return NaN;
  const double th = std::fabs(theta0);
  if (th > 3.14159265358979323846) return NaN;
  double a = 1.0, b = std::cos(th / 2.0);
  if (b <= 0.0) return Inf;
  for (int i = 0; i < 60 && std::fabs(a - b) > 1e-16 * a; ++i) {
    const double an = 0.5 * (a + b);
    b = std::sqrt(a * b);
    a = an;
  }
  return 2.0 * 3.14159265358979323846 * std::sqrt(length / g) / a;
}

// ---- closed-form curves on a uniform grid t_k = t_end*k/steps (series of length steps+1) ----
inline std::vector<double> exp_growth_curve(double n0, double rate, double t_end, std::int64_t steps) {
  if (steps < 1 || steps > (std::int64_t(1) << 26) || !detail::ode::fin(t_end)) return {};
  std::vector<double> out(static_cast<std::size_t>(steps + 1));
  for (std::int64_t k = 0; k <= steps; ++k) out[static_cast<std::size_t>(k)] = exp_growth_value(n0, rate, t_end * static_cast<double>(k) / static_cast<double>(steps));
  return out;
}
inline std::vector<double> logistic_growth_curve(double n0, double rate, double capacity, double t_end, std::int64_t steps) {
  if (steps < 1 || steps > (std::int64_t(1) << 26) || !detail::ode::fin(t_end)) return {};
  std::vector<double> out(static_cast<std::size_t>(steps + 1));
  for (std::int64_t k = 0; k <= steps; ++k)
    out[static_cast<std::size_t>(k)] = logistic_growth_value(n0, rate, capacity, t_end * static_cast<double>(k) / static_cast<double>(steps));
  return out;
}
inline std::vector<double> newton_cooling_curve(double temp0, double ambient, double k, double t_end, std::int64_t steps) {
  if (steps < 1 || steps > (std::int64_t(1) << 26) || !detail::ode::fin(t_end)) return {};
  std::vector<double> out(static_cast<std::size_t>(steps + 1));
  for (std::int64_t i = 0; i <= steps; ++i)
    out[static_cast<std::size_t>(i)] = newton_cooling_value(temp0, ambient, k, t_end * static_cast<double>(i) / static_cast<double>(steps));
  return out;
}

// ---- sampled-data integrators ----
// Exact (zero-order-hold) response of y' = -k y + u: y[i] is the state at the end of sample interval i.
inline std::vector<double> first_order_response(double y0, double k, std::span<const double> u, double dt) {
  if (!detail::ode::fin(y0) || !detail::ode::fin(k) || !(dt > 0.0) || !detail::ode::fin(dt) || u.empty()) return {};
  const double decay = std::exp(-k * dt);
  const double gain = k == 0.0 ? dt : -std::expm1(-k * dt) / k;
  std::vector<double> y(u.size());
  double s = y0;
  for (std::size_t i = 0; i < u.size(); ++i) y[i] = s = decay * s + gain * u[i];
  return y;
}

// Exact zero-order-hold response of x'' + 2 zeta omega x' + omega^2 x = omega^2 u(t); returns x at the end of each interval.
inline std::vector<double> second_order_response(double x0, double v0, double omega, double zeta, std::span<const double> u, double dt) {
  using namespace detail::ode;
  if (!fin(x0) || !fin(v0) || !(omega > 0.0) || !fin(omega) || !(zeta >= 0.0) || !fin(zeta) || !(dt > 0.0) || !fin(dt) || u.empty()) return {};
  Matrix m = Matrix::zeros(3, 3);
  m(0, 1) = dt, m(1, 0) = -omega * omega * dt, m(1, 1) = -2.0 * zeta * omega * dt, m(1, 2) = omega * omega * dt;
  Matrix e = expm_taylor(m);
  std::vector<double> x(u.size());
  double px = x0, pv = v0;
  for (std::size_t i = 0; i < u.size(); ++i) {
    const double nx = e(0, 0) * px + e(0, 1) * pv + e(0, 2) * u[i];
    const double nv = e(1, 0) * px + e(1, 1) * pv + e(1, 2) * u[i];
    px = nx, pv = nv;
    x[i] = px;
  }
  return x;
}

// Velocity-Verlet integration of sampled accelerations a[i] (spacing dt). Returns positions / velocities at the samples.
inline std::vector<double> verlet_positions(double x0, double v0, std::span<const double> accel, double dt) {
  if (!detail::ode::fin(x0) || !detail::ode::fin(v0) || !(dt > 0.0) || !detail::ode::fin(dt) || accel.empty()) return {};
  std::vector<double> x(accel.size());
  double p = x0, v = v0;
  x[0] = p;
  for (std::size_t i = 0; i + 1 < accel.size(); ++i) {
    p += v * dt + 0.5 * accel[i] * dt * dt;
    v += 0.5 * (accel[i] + accel[i + 1]) * dt;
    x[i + 1] = p;
  }
  return x;
}
inline std::vector<double> verlet_velocities(double x0, double v0, std::span<const double> accel, double dt) {
  if (!detail::ode::fin(x0) || !detail::ode::fin(v0) || !(dt > 0.0) || !detail::ode::fin(dt) || accel.empty()) return {};
  std::vector<double> vel(accel.size());
  double v = v0;
  vel[0] = v;
  for (std::size_t i = 0; i + 1 < accel.size(); ++i) {
    v += 0.5 * (accel[i] + accel[i + 1]) * dt;
    vel[i + 1] = v;
  }
  return vel;
}

// ===============================================================================================================
// Named dynamical systems. Each returns a Matrix with steps+1 rows; column 0 is t = t_end*k/steps, then the states.
// Integrated with Dormand-Prince (rtol 1e-10, atol 1e-12) between the grid points.
// ===============================================================================================================
namespace detail::ode {

template <class F>
Matrix sample_dp(F&& f, const V& y0, double t_end, i64 steps) {
  if (y0.empty() || !fin(t_end) || !(t_end > 0.0) || !all_finite(y0) || !grid_ok(steps, y0.size())) return Matrix{};
  const double rtol = 1e-10, atol = 1e-12;
  Matrix out(steps + 1, static_cast<i64>(y0.size()) + 1);
  V y = y0, k0(y0.size(), 0.0);
  f(0.0, y, k0);
  double h = initial_step(f, 0.0, y, k0, 4, rtol, atol, 1.0, t_end);
  double t = 0.0;
  i64 acc = 0, rej = 0, ev = 0;
  put_row(out, 0, 0.0, y);
  bool ok = true;
  for (i64 k = 1; k <= steps; ++k) {
    const double tn = k == steps ? t_end : t_end * static_cast<double>(k) / static_cast<double>(steps);
    if (ok) {
      acc = rej = 0;
      ok = advance(f, tableau_dopri5, t, y, k0, tn, h, rtol, atol, 5000000, acc, rej, ev, [](double, double, const V&, const V&) {}) && all_finite(y);
    }
    if (ok) put_row(out, k, tn, y);
    else {
      out(k, 0) = tn;
      for (std::size_t j = 0; j < y0.size(); ++j) out(k, static_cast<i64>(j) + 1) = NaN;
    }
  }
  return out;
}

template <class... T>
inline bool all_fin(T... xs) {
  return (fin(xs) && ...);
}

}  // namespace detail::ode

inline Matrix harmonic_oscillator(double x0, double v0, double omega, double zeta, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, v0, omega, zeta) || !(omega > 0.0) || !(zeta >= 0.0)) return Matrix{};
  auto f = [=](double, const V& y, V& d) { d[0] = y[1], d[1] = -2.0 * zeta * omega * y[1] - omega * omega * y[0]; };
  return sample_dp(f, V{x0, v0}, t_end, steps);
}

inline Matrix driven_oscillator(double x0, double v0, double omega, double zeta, double amplitude, double drive_freq, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, v0, omega, zeta, amplitude, drive_freq) || !(omega > 0.0) || !(zeta >= 0.0)) return Matrix{};
  auto f = [=](double t, const V& y, V& d) {
    d[0] = y[1];
    d[1] = -2.0 * zeta * omega * y[1] - omega * omega * y[0] + amplitude * std::cos(drive_freq * t);
  };
  return sample_dp(f, V{x0, v0}, t_end, steps);
}

inline Matrix nonlinear_pendulum(double theta0, double omega0, double g_over_l, double damping, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(theta0, omega0, g_over_l, damping) || !(g_over_l > 0.0) || !(damping >= 0.0)) return Matrix{};
  auto f = [=](double, const V& y, V& d) { d[0] = y[1], d[1] = -g_over_l * std::sin(y[0]) - damping * y[1]; };
  return sample_dp(f, V{theta0, omega0}, t_end, steps);
}

inline Matrix lotka_volterra(double prey0, double predator0, double alpha, double beta, double delta, double gamma, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(prey0, predator0, alpha, beta, delta, gamma)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    d[0] = alpha * y[0] - beta * y[0] * y[1];
    d[1] = delta * y[0] * y[1] - gamma * y[1];
  };
  return sample_dp(f, V{prey0, predator0}, t_end, steps);
}

inline Matrix sir_model(double s0, double i0, double r0, double beta, double gamma, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(s0, i0, r0, beta, gamma) || !(s0 + i0 + r0 > 0.0)) return Matrix{};
  const double n = s0 + i0 + r0;
  auto f = [=](double, const V& y, V& d) {
    const double inf = beta * y[0] * y[1] / n;
    d[0] = -inf, d[1] = inf - gamma * y[1], d[2] = gamma * y[1];
  };
  return sample_dp(f, V{s0, i0, r0}, t_end, steps);
}

inline Matrix seir_model(double s0, double e0, double i0, double r0, double beta, double sigma, double gamma, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(s0, e0, i0, r0, beta, sigma, gamma) || !(s0 + e0 + i0 + r0 > 0.0)) return Matrix{};
  const double n = s0 + e0 + i0 + r0;
  auto f = [=](double, const V& y, V& d) {
    const double inf = beta * y[0] * y[2] / n;
    d[0] = -inf, d[1] = inf - sigma * y[1], d[2] = sigma * y[1] - gamma * y[2], d[3] = gamma * y[2];
  };
  return sample_dp(f, V{s0, e0, i0, r0}, t_end, steps);
}

inline Matrix lorenz_system(double x0, double y0, double z0, double sigma, double rho, double beta, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, y0, z0, sigma, rho, beta)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    d[0] = sigma * (y[1] - y[0]);
    d[1] = y[0] * (rho - y[2]) - y[1];
    d[2] = y[0] * y[1] - beta * y[2];
  };
  return sample_dp(f, V{x0, y0, z0}, t_end, steps);
}

inline Matrix van_der_pol_oscillator(double x0, double v0, double mu, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, v0, mu)) return Matrix{};
  auto f = [=](double, const V& y, V& d) { d[0] = y[1], d[1] = mu * (1.0 - y[0] * y[0]) * y[1] - y[0]; };
  return sample_dp(f, V{x0, v0}, t_end, steps);
}

inline Matrix rossler_system(double x0, double y0, double z0, double a, double b, double c, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, y0, z0, a, b, c)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    d[0] = -y[1] - y[2];
    d[1] = y[0] + a * y[1];
    d[2] = b + y[2] * (y[0] - c);
  };
  return sample_dp(f, V{x0, y0, z0}, t_end, steps);
}

inline Matrix duffing_oscillator(double x0, double v0, double delta, double alpha, double beta, double amplitude, double drive_freq, double t_end,
                                 std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, v0, delta, alpha, beta, amplitude, drive_freq)) return Matrix{};
  auto f = [=](double t, const V& y, V& d) {
    d[0] = y[1];
    d[1] = -delta * y[1] - alpha * y[0] - beta * y[0] * y[0] * y[0] + amplitude * std::cos(drive_freq * t);
  };
  return sample_dp(f, V{x0, v0}, t_end, steps);
}

inline Matrix brusselator_system(double x0, double y0, double a, double b, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(x0, y0, a, b)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    d[0] = a + y[0] * y[0] * y[1] - (b + 1.0) * y[0];
    d[1] = b * y[0] - y[0] * y[0] * y[1];
  };
  return sample_dp(f, V{x0, y0}, t_end, steps);
}

// Normalised Kepler problem (GM = 1, semi-major axis 1) starting at periapsis: columns t, x, y, vx, vy.
inline Matrix kepler_orbit(double eccentricity, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!fin(eccentricity) || !(eccentricity >= 0.0) || !(eccentricity < 1.0)) return Matrix{};
  auto f = [](double, const V& y, V& d) {
    const double r2 = y[0] * y[0] + y[1] * y[1], r3 = r2 * std::sqrt(r2);
    d[0] = y[2], d[1] = y[3], d[2] = -y[0] / r3, d[3] = -y[1] / r3;
  };
  return sample_dp(f, V{1.0 - eccentricity, 0.0, 0.0, std::sqrt((1.0 + eccentricity) / (1.0 - eccentricity))}, t_end, steps);
}

// Michaelis-Menten substrate depletion: S' = -vmax S/(km+S), P' = +vmax S/(km+S). Columns t, S, P.
inline Matrix michaelis_menten_kinetics(double s0, double p0, double vmax, double km, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(s0, p0, vmax, km) || !(s0 >= 0.0) || !(km > 0.0) || !(vmax >= 0.0)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    const double rate = vmax * y[0] / (km + y[0]);
    d[0] = -rate, d[1] = rate;
  };
  return sample_dp(f, V{s0, p0}, t_end, steps);
}

// Projectile with quadratic drag a = -drag |v| v - (0, g): columns t, x, y, vx, vy. Launch from the origin at `angle` (radians).
inline Matrix projectile_with_drag(double speed, double angle, double drag, double gravity, double t_end, std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(speed, angle, drag, gravity) || !(drag >= 0.0)) return Matrix{};
  auto f = [=](double, const V& y, V& d) {
    const double s = std::sqrt(y[2] * y[2] + y[3] * y[3]);
    d[0] = y[2], d[1] = y[3], d[2] = -drag * s * y[2], d[3] = -gravity - drag * s * y[3];
  };
  return sample_dp(f, V{0.0, 0.0, speed * std::cos(angle), speed * std::sin(angle)}, t_end, steps);
}

// Series RLC circuit with a constant source: L q'' + R q' + q/C = V. Columns t, q, i.
inline Matrix rlc_series_circuit(double q0, double i0, double resistance, double inductance, double capacitance, double voltage, double t_end,
                                 std::int64_t steps) {
  using namespace detail::ode;
  if (!all_fin(q0, i0, resistance, inductance, capacitance, voltage) || !(inductance > 0.0) || !(capacitance > 0.0) || !(resistance >= 0.0)) return Matrix{};
  auto f = [=](double, const V& y, V& d) { d[0] = y[1], d[1] = (voltage - resistance * y[1] - y[0] / capacitance) / inductance; };
  return sample_dp(f, V{q0, i0}, t_end, steps);
}

}  // namespace scrub::math
