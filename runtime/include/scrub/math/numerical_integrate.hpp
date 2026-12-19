// Numerical integration: quadrature rules (nodes/weights), sampled-data integrators (catalogued) and callable
// templates (for `define`d functions, not catalogued).
//
// Callable template API. F is any callable `double(double)` (2-D rules take `double(double, double)`). a > b gives the
// negated integral. Invalid arguments (n < 1, non-finite limits, absurd n) return NaN.
//   trapezoid_f(f, a, b, n)  midpoint_f(f, a, b, n)  simpson_f(f, a, b, n)  boole_f(f, a, b, n)   composite rules, n panels
//   romberg_f(f, a, b, tol, maxlevel)       Richardson-extrapolated trapezoid
//   adaptive_simpson(f, a, b, tol, maxdepth)  recursive Simpson with Richardson error control
//   gauss_legendre_f(f, a, b, n)            n-point Gauss-Legendre on [a, b], exact for degree 2n-1
//   gauss_legendre_panels_f(f, a, b, panels, n)  composite Gauss-Legendre
//   gauss_lobatto_f(f, a, b, n)  clenshaw_curtis_f(f, a, b, n)   closed rules with endpoints
//   gauss_laguerre_f(f, n)   integral of e^-x f(x) over [0, inf)
//   gauss_hermite_f(f, n)    integral of e^-x^2 f(x) over the real line
//   gauss_chebyshev_f(f, n)  integral of f(x) / sqrt(1 - x^2) over [-1, 1]
//   gauss_legendre_2d_f(f, ax, bx, ay, by, n)   tensor-product rule for f(x, y)
//   tanh_sinh_f(f, a, b, tol, maxlevel) -> QuadResult   double-exponential rule, tolerant of endpoint singularities
//   gk15_adaptive(f, a, b, abstol, reltol, maxsub) -> QuadResult   globally adaptive Gauss-Kronrod 7/15 (QUADPACK qag)
//   quad(f, a, b, abstol, reltol, maxsub) -> QuadResult   gk15_adaptive plus infinite limits (a or b = +-inf)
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

struct QuadResult {
  double value = NaN;
  double error = NaN;  // estimated absolute error
  std::int64_t evaluations = 0;
  bool converged = false;
};

namespace detail::quad {

inline constexpr double pi = 3.14159265358979323846264338327950288;

inline bool fin(double x) { return x - x == 0.0; }

// ---- Gauss-Legendre by Newton iteration on P_n; nodes ascending.
inline void legendre_rule(std::int64_t n, Vec& x, Vec& w) {
  x.assign(static_cast<std::size_t>(n), 0.0);
  w.assign(static_cast<std::size_t>(n), 0.0);
  const std::int64_t m = (n + 1) / 2;
  for (std::int64_t i = 0; i < m; ++i) {
    double z = std::cos(pi * (static_cast<double>(i) + 0.75) / (static_cast<double>(n) + 0.5)), pp = 1;
    for (int it = 0; it < 100; ++it) {
      double p1 = 1, p2 = 0;
      for (std::int64_t j = 1; j <= n; ++j) {
        double p3 = p2;
        p2 = p1;
        p1 = ((2.0 * static_cast<double>(j) - 1.0) * z * p2 - (static_cast<double>(j) - 1.0) * p3) / static_cast<double>(j);
      }
      pp = static_cast<double>(n) * (z * p1 - p2) / (z * z - 1.0);
      double z1 = z;
      z = z1 - p1 / pp;
      if (std::fabs(z - z1) < 1e-16) {
        // one more derivative evaluation at the converged node for the weight
        p1 = 1;
        p2 = 0;
        for (std::int64_t j = 1; j <= n; ++j) {
          double p3 = p2;
          p2 = p1;
          p1 = ((2.0 * static_cast<double>(j) - 1.0) * z * p2 - (static_cast<double>(j) - 1.0) * p3) / static_cast<double>(j);
        }
        pp = static_cast<double>(n) * (z * p1 - p2) / (z * z - 1.0);
        break;
      }
    }
    x[static_cast<std::size_t>(i)] = -z;
    x[static_cast<std::size_t>(n - 1 - i)] = z;
    double wi = 2.0 / ((1.0 - z * z) * pp * pp);
    w[static_cast<std::size_t>(i)] = wi;
    w[static_cast<std::size_t>(n - 1 - i)] = wi;
  }
  if (n % 2 == 1) x[static_cast<std::size_t>(n / 2)] = 0.0;
}

// Symmetric tridiagonal QL (eigenvalues only). d: diagonal, e[i]: coupling between i-1 and i (e[0] unused). Returns false on failure.
inline bool tridiag_eigenvalues(Vec& d, Vec e) {
  const std::size_t n = d.size();
  if (n == 0) return true;
  for (std::size_t i = 1; i < n; ++i) e[i - 1] = e[i];
  e[n - 1] = 0.0;
  for (std::size_t l = 0; l < n; ++l) {
    int iter = 0;
    std::size_t m;
    do {
      for (m = l; m + 1 < n; ++m) {
        double dd = std::fabs(d[m]) + std::fabs(d[m + 1]);
        if (std::fabs(e[m]) <= 1e-16 * dd) break;
      }
      if (m != l) {
        if (iter++ == 80) return false;
        double g = (d[l + 1] - d[l]) / (2.0 * e[l]);
        double r = std::hypot(g, 1.0);
        g = d[m] - d[l] + e[l] / (g + (g >= 0 ? std::fabs(r) : -std::fabs(r)));
        double s = 1.0, c = 1.0, p = 0.0;
        std::size_t i = m;
        bool early = false;
        while (i-- > l) {
          double f = s * e[i], b = c * e[i];
          r = std::hypot(f, g);
          e[i + 1] = r;
          if (r == 0.0) {
            d[i + 1] -= p;
            e[m] = 0.0;
            early = true;
            break;
          }
          s = f / r;
          c = g / r;
          g = d[i + 1] - p;
          r = (d[i] - g) * s + 2.0 * c * b;
          p = s * r;
          d[i + 1] = g + p;
          g = c * r - b;
        }
        if (early) continue;
        d[l] -= p;
        e[l] = g;
        e[m] = 0.0;
      }
    } while (m != l);
  }
  std::sort(d.begin(), d.end());
  return true;
}

// Orthonormal-polynomial Gauss rule from Jacobi recurrence coefficients: a[k] (k < n), b[k] (k = 1..n, b[0] unused),
// total mass mu0. Nodes by QL on the Jacobi matrix, Newton-polished, weights by the Christoffel formula.
inline bool jacobi_rule(std::int64_t n, const Vec& a, const Vec& b, double mu0, Vec& x, Vec& w) {
  const std::size_t N = static_cast<std::size_t>(n);
  x.assign(a.begin(), a.begin() + static_cast<std::ptrdiff_t>(N));
  Vec e(N, 0.0);
  for (std::size_t k = 1; k < N; ++k) e[k] = b[k];
  if (!tridiag_eigenvalues(x, e)) return false;
  w.assign(N, 0.0);
  for (std::size_t i = 0; i < N; ++i) {
    double xi = x[i];
    for (int pass = 0; pass < 4; ++pass) {
      double pk = 1.0 / std::sqrt(mu0), pm = 0.0, dk = 0.0, dm = 0.0;
      for (std::size_t k = 0; k < N; ++k) {
        double pn = ((xi - a[k]) * pk - (k ? b[k] * pm : 0.0)) / b[k + 1];
        double dn = ((xi - a[k]) * dk + pk - (k ? b[k] * dm : 0.0)) / b[k + 1];
        pm = pk;
        dm = dk;
        pk = pn;
        dk = dn;
      }
      if (pass == 3 || dk == 0.0) break;
      double step = pk / dk;
      if (!fin(step)) break;
      xi -= step;
      if (std::fabs(step) <= 1e-16 * (1.0 + std::fabs(xi))) break;
    }
    x[i] = xi;
    double pk = 1.0 / std::sqrt(mu0), pm = 0.0, sum = pk * pk;
    for (std::size_t k = 0; k + 1 < N; ++k) {
      double pn = ((xi - a[k]) * pk - (k ? b[k] * pm : 0.0)) / b[k + 1];
      pm = pk;
      pk = pn;
      sum += pk * pk;
    }
    w[i] = 1.0 / sum;
  }
  return true;
}

inline bool hermite_rule(std::int64_t n, Vec& x, Vec& w) {
  const std::size_t N = static_cast<std::size_t>(n);
  Vec a(N, 0.0), b(N + 1, 0.0);
  for (std::size_t k = 1; k <= N; ++k) b[k] = std::sqrt(static_cast<double>(k) / 2.0);
  bool ok = jacobi_rule(n, a, b, std::sqrt(pi), x, w);
  if (ok) {  // symmetrise to remove asymmetry from rounding
    for (std::size_t i = 0; i < N / 2; ++i) {
      double xm = 0.5 * (x[N - 1 - i] - x[i]), wm = 0.5 * (w[N - 1 - i] + w[i]);
      x[i] = -xm;
      x[N - 1 - i] = xm;
      w[i] = wm;
      w[N - 1 - i] = wm;
    }
    if (N % 2 == 1) x[N / 2] = 0.0;
  }
  return ok;
}

inline bool laguerre_rule(std::int64_t n, Vec& x, Vec& w) {
  const std::size_t N = static_cast<std::size_t>(n);
  Vec a(N), b(N + 1, 0.0);
  for (std::size_t k = 0; k < N; ++k) a[k] = 2.0 * static_cast<double>(k) + 1.0;
  for (std::size_t k = 1; k <= N; ++k) b[k] = static_cast<double>(k);
  return jacobi_rule(n, a, b, 1.0, x, w);
}

// Gauss-Lobatto with n >= 2 points (endpoints included).
inline void lobatto_rule(std::int64_t n, Vec& x, Vec& w) {
  const std::int64_t N = n - 1;
  const std::size_t sz = static_cast<std::size_t>(n);
  x.assign(sz, 0.0);
  w.assign(sz, 0.0);
  const double nn = static_cast<double>(N) * static_cast<double>(N + 1);
  x[0] = -1.0;
  x[sz - 1] = 1.0;
  w[0] = w[sz - 1] = 2.0 / nn;
  for (std::int64_t i = 1; i < N; ++i) {
    double z = -std::cos(pi * static_cast<double>(i) / static_cast<double>(N));
    double pn = 1, dpn = 0;
    for (int it = 0; it < 100; ++it) {
      double p0 = 1, p1 = z, d0 = 0, d1 = 1;
      for (std::int64_t k = 1; k < N; ++k) {
        double kk = static_cast<double>(k);
        double p2 = ((2 * kk + 1) * z * p1 - kk * p0) / (kk + 1);
        double d2 = d0 + (2 * kk + 1) * p1;
        p0 = p1;
        p1 = p2;
        d0 = d1;
        d1 = d2;
      }
      pn = p1;
      dpn = d1;
      double d2n = (2 * z * dpn - nn * pn) / (1 - z * z);  // P_N'' from Legendre's ODE
      double dz = dpn / d2n;
      z -= dz;
      if (std::fabs(dz) < 1e-16) break;
    }
    // recompute P_N at the final node
    double p0 = 1, p1 = z;
    for (std::int64_t k = 1; k < N; ++k) {
      double kk = static_cast<double>(k);
      double p2 = ((2 * kk + 1) * z * p1 - kk * p0) / (kk + 1);
      p0 = p1;
      p1 = p2;
    }
    x[static_cast<std::size_t>(i)] = z;
    w[static_cast<std::size_t>(i)] = 2.0 / (nn * p1 * p1);
  }
  for (std::size_t i = 1; i <= sz / 2 && i + 1 < sz; ++i) {  // exact symmetry
    std::size_t j = sz - 1 - i;
    if (j <= i) break;
    double xm = 0.5 * (x[j] - x[i]), wm = 0.5 * (w[j] + w[i]);
    x[i] = -xm;
    x[j] = xm;
    w[i] = w[j] = wm;
  }
  if (sz % 2 == 1) x[sz / 2] = 0.0;
}

// Clenshaw-Curtis nodes (ascending) and weights on [-1, 1] with n+1 points (Waldvogel/Trefethen).
inline void clenshaw_curtis_rule(std::int64_t n, Vec& x, Vec& w) {
  const std::size_t sz = static_cast<std::size_t>(n) + 1;
  x.assign(sz, 0.0);
  w.assign(sz, 0.0);
  const double N = static_cast<double>(n);
  if (n == 0) {
    x[0] = 0.0;
    w[0] = 2.0;
    return;
  }
  for (std::int64_t k = 0; k <= n; ++k) x[static_cast<std::size_t>(k)] = -std::cos(pi * static_cast<double>(k) / N);
  Vec v(sz, 1.0);
  if (n % 2 == 0) {
    w[0] = w[sz - 1] = 1.0 / (N * N - 1.0);
    for (std::int64_t k = 1; k <= n / 2 - 1; ++k)
      for (std::int64_t i = 1; i < n; ++i)
        v[static_cast<std::size_t>(i)] -= 2.0 * std::cos(2.0 * static_cast<double>(k) * pi * static_cast<double>(i) / N) /
                                          (4.0 * static_cast<double>(k * k) - 1.0);
    for (std::int64_t i = 1; i < n; ++i)
      v[static_cast<std::size_t>(i)] -= std::cos(pi * static_cast<double>(i)) / (N * N - 1.0);
  } else {
    w[0] = w[sz - 1] = 1.0 / (N * N);
    for (std::int64_t k = 1; k <= (n - 1) / 2; ++k)
      for (std::int64_t i = 1; i < n; ++i)
        v[static_cast<std::size_t>(i)] -= 2.0 * std::cos(2.0 * static_cast<double>(k) * pi * static_cast<double>(i) / N) /
                                          (4.0 * static_cast<double>(k * k) - 1.0);
  }
  for (std::int64_t i = 1; i < n; ++i) w[static_cast<std::size_t>(i)] = 2.0 * v[static_cast<std::size_t>(i)] / N;
}

inline bool nonfinite(std::span<const double> v) {
  for (double a : v)
    if (!fin(a)) return true;
  return false;
}

}  // namespace detail::quad

// ======================================================================= nodes and weights (catalogued)

inline Vec gauss_legendre_nodes(std::int64_t n) {
  if (n < 1 || n > 1000) return {};
  Vec x, w;
  detail::quad::legendre_rule(n, x, w);
  return x;
}
inline Vec gauss_legendre_weights(std::int64_t n) {
  if (n < 1 || n > 1000) return {};
  Vec x, w;
  detail::quad::legendre_rule(n, x, w);
  return w;
}
inline Vec gauss_hermite_nodes(std::int64_t n) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::hermite_rule(n, x, w)) return {};
  return x;
}
inline Vec gauss_hermite_weights(std::int64_t n) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::hermite_rule(n, x, w)) return {};
  return w;
}
inline Vec gauss_laguerre_nodes(std::int64_t n) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::laguerre_rule(n, x, w)) return {};
  return x;
}
inline Vec gauss_laguerre_weights(std::int64_t n) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::laguerre_rule(n, x, w)) return {};
  return w;
}
inline Vec gauss_lobatto_nodes(std::int64_t n) {
  if (n < 2 || n > 1000) return {};
  Vec x, w;
  detail::quad::lobatto_rule(n, x, w);
  return x;
}
inline Vec gauss_lobatto_weights(std::int64_t n) {
  if (n < 2 || n > 1000) return {};
  Vec x, w;
  detail::quad::lobatto_rule(n, x, w);
  return w;
}
inline Vec clenshaw_curtis_nodes(std::int64_t n) {
  if (n < 1 || n > 4000) return {};
  Vec x, w;
  detail::quad::clenshaw_curtis_rule(n, x, w);
  return x;
}
inline Vec clenshaw_curtis_weights(std::int64_t n) {
  if (n < 1 || n > 4000) return {};
  Vec x, w;
  detail::quad::clenshaw_curtis_rule(n, x, w);
  return w;
}
// Closed Newton-Cotes weights for n equal panels (n + 1 points), normalised so they sum to n (multiply by h).
// w_i = integral over [0, n] of the Lagrange basis polynomial l_i(t); each integral is evaluated with a Gauss-Legendre rule
// that is exact for degree n, which avoids the cancellation of expanding the polynomial.
inline Vec newton_cotes_weights(std::int64_t n) {
  if (n < 1 || n > 20) return {};
  const std::size_t m = static_cast<std::size_t>(n);
  Vec gx, gw;
  detail::quad::legendre_rule(n / 2 + 2, gx, gw);
  Vec out(m + 1, 0.0);
  for (std::size_t i = 0; i <= m; ++i) {
    double denom = 1.0;
    for (std::size_t j = 0; j <= m; ++j)
      if (j != i) denom *= static_cast<double>(i) - static_cast<double>(j);
    Vec terms(gx.size());
    for (std::size_t q = 0; q < gx.size(); ++q) {
      double t = 0.5 * static_cast<double>(n) * (gx[q] + 1.0), prod = 1.0;
      for (std::size_t j = 0; j <= m; ++j)
        if (j != i) prod *= t - static_cast<double>(j);
      terms[q] = gw[q] * prod;
    }
    double sum = 0;
    for (double v : terms) sum += v;
    out[i] = 0.5 * static_cast<double>(n) * sum / denom;
  }
  return out;
}

// ======================================================================= sampled data (catalogued)
// NaN anywhere in the data gives NaN (no skipping): an integral over a gap is undefined.

inline double integrate_trapezoid(std::span<const double> y, double dx) {
  if (y.empty() || !detail::quad::fin(dx)) return NaN;
  double s = 0;
  for (std::size_t i = 0; i + 1 < y.size(); ++i) s += y[i] + y[i + 1];
  if (y.size() == 1) return y[0] - y[0];  // 0, or NaN for NaN input
  return 0.5 * dx * s;
}
inline double integrate_trapezoid_xy(std::span<const double> x, std::span<const double> y) {
  if (y.empty() || x.size() != y.size()) return NaN;
  double s = 0;
  for (std::size_t i = 0; i + 1 < y.size(); ++i) s += (x[i + 1] - x[i]) * (y[i] + y[i + 1]);
  if (y.size() == 1) return (x[0] - x[0]) + (y[0] - y[0]);
  return 0.5 * s;
}

namespace detail::quad {
// Simpson over samples [0, m) with m odd, uniform spacing (sum of weights 1,4,1 / 3).
inline double simpson_uniform_odd(std::span<const double> y, std::size_t m, double dx) {
  double s = y[0] + y[m - 1];
  for (std::size_t i = 1; i + 1 < m; ++i) s += (i % 2 ? 4.0 : 2.0) * y[i];
  return s * dx / 3.0;
}
}  // namespace detail::quad

// Composite Simpson; for an even number of samples the last interval gets the Cartwright parabola correction (as SciPy).
inline double integrate_simpson(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n == 0 || !detail::quad::fin(dx)) return NaN;
  if (n == 1) return y[0] - y[0];
  if (n == 2) return 0.5 * dx * (y[0] + y[1]);
  if (n % 2 == 1) return detail::quad::simpson_uniform_odd(y, n, dx);
  double head = detail::quad::simpson_uniform_odd(y, n - 1, dx);
  return head + dx / 12.0 * (-y[n - 3] + 8.0 * y[n - 2] + 5.0 * y[n - 1]);
}

inline double integrate_simpson_xy(std::span<const double> x, std::span<const double> y) {
  const std::size_t n = y.size();
  if (n == 0 || x.size() != n) return NaN;
  if (n == 1) return (x[0] - x[0]) + (y[0] - y[0]);
  if (n == 2) return 0.5 * (x[1] - x[0]) * (y[0] + y[1]);
  auto pair_sum = [&](std::size_t last_sample) {  // Simpson over samples [0, last_sample] (even number of intervals)
    double r = 0;
    for (std::size_t i = 0; i + 2 <= last_sample; i += 2) {
      double h0 = x[i + 1] - x[i], h1 = x[i + 2] - x[i + 1], hs = h0 + h1;
      double c0 = h1 != 0 ? 2.0 - h0 / h1 : 0.0;
      double c2 = h0 != 0 ? 2.0 - h1 / h0 : 0.0;
      double c1 = h0 * h1 != 0 ? hs * hs / (h0 * h1) : 0.0;
      r += hs / 6.0 * (y[i] * c2 + y[i + 1] * c1 + y[i + 2] * c0);
    }
    return r;
  };
  if (n % 2 == 1) return pair_sum(n - 1);
  double r = pair_sum(n - 2);
  double h0 = x[n - 2] - x[n - 3], h1 = x[n - 1] - x[n - 2];
  double alpha = (h1 + h0) != 0 ? (2 * h1 * h1 + 3 * h0 * h1) / (6 * (h1 + h0)) : 0.0;
  double beta = h0 != 0 ? (h1 * h1 + 3 * h0 * h1) / (6 * h0) : 0.0;
  double eta = h0 * (h0 + h1) != 0 ? h1 * h1 * h1 / (6 * h0 * (h0 + h1)) : 0.0;
  return r + alpha * y[n - 1] + beta * y[n - 2] - eta * y[n - 3];
}

// Simpson's 3/8 rule; needs 3k + 1 samples.
inline double integrate_simpson_38(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n < 4 || (n - 1) % 3 != 0 || !detail::quad::fin(dx)) return NaN;
  double s = y[0] + y[n - 1];
  for (std::size_t i = 1; i + 1 < n; ++i) s += (i % 3 == 0 ? 2.0 : 3.0) * y[i];
  return 3.0 * dx / 8.0 * s;
}

// Boole's rule; needs 4k + 1 samples.
inline double integrate_boole(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n < 5 || (n - 1) % 4 != 0 || !detail::quad::fin(dx)) return NaN;
  double s = 7.0 * (y[0] + y[n - 1]);
  for (std::size_t i = 1; i + 1 < n; ++i) {
    std::size_t r = i % 4;
    s += (r == 0 ? 14.0 : (r == 2 ? 12.0 : 32.0)) * y[i];
  }
  return 2.0 * dx / 45.0 * s;
}

// Romberg on 2^k + 1 equally spaced samples (SciPy romb).
inline double integrate_romberg(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n < 2 || !detail::quad::fin(dx)) return NaN;
  std::size_t m = n - 1, levels = 0;
  while ((static_cast<std::size_t>(1) << levels) < m) ++levels;
  if ((static_cast<std::size_t>(1) << levels) != m) return NaN;
  std::vector<double> prev, cur;
  for (std::size_t k = 0; k <= levels; ++k) {
    std::size_t stride = m >> k;  // 2^k panels
    std::size_t panels = static_cast<std::size_t>(1) << k;
    double h = dx * static_cast<double>(stride);
    double s = 0.5 * (y[0] + y[m]);
    for (std::size_t i = 1; i < panels; ++i) s += y[i * stride];
    cur.assign(k + 1, 0.0);
    cur[0] = s * h;
    double f4 = 1.0;
    for (std::size_t j = 1; j <= k; ++j) {
      f4 *= 4.0;
      cur[j] = (f4 * cur[j - 1] - prev[j - 1]) / (f4 - 1.0);
    }
    prev = cur;
  }
  return prev[levels];
}

inline double integrate_left_riemann(std::span<const double> y, double dx) {
  if (y.empty() || !detail::quad::fin(dx)) return NaN;
  double s = 0;
  for (std::size_t i = 0; i + 1 < y.size(); ++i) s += y[i];
  if (y.size() == 1) return y[0] - y[0];
  return s * dx;
}
inline double integrate_right_riemann(std::span<const double> y, double dx) {
  if (y.empty() || !detail::quad::fin(dx)) return NaN;
  double s = 0;
  for (std::size_t i = 1; i < y.size(); ++i) s += y[i];
  if (y.size() == 1) return y[0] - y[0];
  return s * dx;
}
// y[i] are values at the centres of cells of width dx.
inline double integrate_midpoint_cells(std::span<const double> y, double dx) {
  if (y.empty() || !detail::quad::fin(dx)) return NaN;
  double s = 0;
  for (double v : y) s += v;
  return s * dx;
}

inline Vec cumulative_trapezoid(std::span<const double> y, double dx) {
  Vec out(y.size());
  double s = 0;
  for (std::size_t i = 0; i < y.size(); ++i) {
    if (i > 0) s += 0.5 * dx * (y[i - 1] + y[i]);
    out[i] = s;
  }
  return out;
}
inline Vec cumulative_trapezoid_xy(std::span<const double> x, std::span<const double> y) {
  if (x.size() != y.size()) return {};
  Vec out(y.size());
  double s = 0;
  for (std::size_t i = 0; i < y.size(); ++i) {
    if (i > 0) s += 0.5 * (x[i] - x[i - 1]) * (y[i - 1] + y[i]);
    out[i] = s;
  }
  return out;
}
// Running integral with quadratic pieces (SciPy cumulative_simpson with initial = 0), uniform spacing.
inline Vec cumulative_simpson(std::span<const double> y, double dx) {
  const std::size_t n = y.size();
  if (n < 3) return cumulative_trapezoid(y, dx);
  Vec out(n, 0.0);
  double s = 0;
  for (std::size_t i = 0; i + 1 < n; ++i) {
    double piece;
    if (i % 2 == 0 && i + 2 < n)
      piece = dx / 12.0 * (5.0 * y[i] + 8.0 * y[i + 1] - y[i + 2]);
    else
      piece = dx / 12.0 * (-y[i - 1] + 8.0 * y[i] + 5.0 * y[i + 1]);
    s += piece;
    out[i + 1] = s;
  }
  return out;
}

inline double arc_length(std::span<const double> x, std::span<const double> y) {
  if (x.size() != y.size() || y.empty()) return NaN;
  double s = 0;
  for (std::size_t i = 0; i + 1 < y.size(); ++i) s += std::hypot(x[i + 1] - x[i], y[i + 1] - y[i]);
  if (y.size() == 1) return (x[0] - x[0]) + (y[0] - y[0]);
  return s;
}
// Mean value of y over the x range: integral / (x_last - x_first), trapezoid rule.
inline double average_value_xy(std::span<const double> x, std::span<const double> y) {
  if (x.size() != y.size() || y.size() < 2) return NaN;
  double w = x.back() - x.front();
  if (w == 0) return NaN;
  return integrate_trapezoid_xy(x, y) / w;
}
// Integral of |y1 - y2| dx for piecewise-linear curves, splitting segments exactly where the curves cross.
inline double area_between_curves(std::span<const double> x, std::span<const double> y1, std::span<const double> y2) {
  if (x.size() != y1.size() || x.size() != y2.size() || x.size() < 2) return NaN;
  double s = 0;
  for (std::size_t i = 0; i + 1 < x.size(); ++i) {
    double d0 = y1[i] - y2[i], d1 = y1[i + 1] - y2[i + 1], h = x[i + 1] - x[i];
    if ((d0 >= 0) == (d1 >= 0) || d0 == d1) {
      s += 0.5 * h * (std::fabs(d0) + std::fabs(d1));
    } else {
      double t = d0 / (d0 - d1);  // crossing at fraction t of the segment
      s += 0.5 * h * (t * std::fabs(d0) + (1 - t) * std::fabs(d1));
    }
  }
  return s;
}

// Error bounds for composite rules with n panels given a bound on the relevant derivative over [a, b].
inline double trapezoid_error_bound(double max_d2, double a, double b, std::int64_t n) {
  if (n < 1) return NaN;
  double w = std::fabs(b - a), nn = static_cast<double>(n);
  return w * w * w * std::fabs(max_d2) / (12.0 * nn * nn);
}
inline double midpoint_error_bound(double max_d2, double a, double b, std::int64_t n) {
  if (n < 1) return NaN;
  double w = std::fabs(b - a), nn = static_cast<double>(n);
  return w * w * w * std::fabs(max_d2) / (24.0 * nn * nn);
}
inline double simpson_error_bound(double max_d4, double a, double b, std::int64_t n) {
  if (n < 2 || n % 2 != 0) return NaN;
  double w = std::fabs(b - a), nn = static_cast<double>(n);
  return w * w * w * w * w * std::fabs(max_d4) / (180.0 * nn * nn * nn * nn);
}

// ======================================================================= callable templates

namespace detail::quad {
template <class F>
inline bool bad_interval(F&&, double a, double b) {
  return !fin(a) || !fin(b);
}
}  // namespace detail::quad

template <class F>
double trapezoid_f(F&& f, double a, double b, std::int64_t n) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 100'000'000) return NaN;
  double h = (b - a) / static_cast<double>(n), s = 0.5 * (f(a) + f(b));
  for (std::int64_t i = 1; i < n; ++i) s += f(a + h * static_cast<double>(i));
  return s * h;
}
template <class F>
double midpoint_f(F&& f, double a, double b, std::int64_t n) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 100'000'000) return NaN;
  double h = (b - a) / static_cast<double>(n), s = 0;
  for (std::int64_t i = 0; i < n; ++i) s += f(a + h * (static_cast<double>(i) + 0.5));
  return s * h;
}
template <class F>
double simpson_f(F&& f, double a, double b, std::int64_t n) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 100'000'000) return NaN;
  if (n % 2) ++n;
  double h = (b - a) / static_cast<double>(n), s = f(a) + f(b);
  for (std::int64_t i = 1; i < n; ++i) s += (i % 2 ? 4.0 : 2.0) * f(a + h * static_cast<double>(i));
  return s * h / 3.0;
}
template <class F>
double boole_f(F&& f, double a, double b, std::int64_t n) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 100'000'000) return NaN;
  n = (n + 3) / 4 * 4;
  double h = (b - a) / static_cast<double>(n), s = 7.0 * (f(a) + f(b));
  for (std::int64_t i = 1; i < n; ++i) {
    std::int64_t r = i % 4;
    s += (r == 0 ? 14.0 : (r == 2 ? 12.0 : 32.0)) * f(a + h * static_cast<double>(i));
  }
  return 2.0 * h / 45.0 * s;
}
template <class F>
double romberg_f(F&& f, double a, double b, double tol = 1e-10, int maxlevel = 20) {
  if (detail::quad::bad_interval(f, a, b) || maxlevel < 1 || maxlevel > 30) return NaN;
  std::vector<double> prev, cur;
  double h = b - a, t = 0.5 * h * (f(a) + f(b));
  prev.push_back(t);
  for (int k = 1; k <= maxlevel; ++k) {
    double s = 0;
    std::int64_t m = static_cast<std::int64_t>(1) << (k - 1);
    for (std::int64_t i = 1; i <= m; ++i) s += f(a + h * (static_cast<double>(i) - 0.5));
    h *= 0.5;
    cur.assign(static_cast<std::size_t>(k) + 1, 0.0);
    cur[0] = 0.5 * prev[0] + h * s;
    double f4 = 1.0;
    for (int j = 1; j <= k; ++j) {
      f4 *= 4.0;
      cur[static_cast<std::size_t>(j)] =
          (f4 * cur[static_cast<std::size_t>(j) - 1] - prev[static_cast<std::size_t>(j) - 1]) / (f4 - 1.0);
    }
    double best = cur[static_cast<std::size_t>(k)], old = prev[static_cast<std::size_t>(k) - 1];
    if (!detail::quad::fin(best)) return NaN;
    if (k >= 3 && std::fabs(best - old) <= tol * std::fabs(best) + 1e-300 + tol * 1e-3) return best;
    prev = cur;
  }
  return prev.back();
}

namespace detail::quad {
template <class F>
double simpson_rec(F& f, double a, double b, double fa, double fm, double fb, double whole, double tol, int depth) {
  double c = 0.5 * (a + b), d = 0.5 * (a + c), e = 0.5 * (c + b);
  double fd = f(d), fe = f(e);
  double left = (c - a) / 6.0 * (fa + 4 * fd + fm), right = (b - c) / 6.0 * (fm + 4 * fe + fb);
  double delta = left + right - whole;
  if (depth <= 0 || std::fabs(delta) <= 15.0 * tol) return left + right + delta / 15.0;
  return simpson_rec(f, a, c, fa, fd, fm, left, 0.5 * tol, depth - 1) +
         simpson_rec(f, c, b, fm, fe, fb, right, 0.5 * tol, depth - 1);
}
}  // namespace detail::quad

// Adaptive Simpson with Richardson correction; starts from 8 panels so smooth oscillatory integrands are not accepted too early.
template <class F>
double adaptive_simpson(F&& f, double a, double b, double tol = 1e-10, int maxdepth = 40) {
  if (detail::quad::bad_interval(f, a, b) || !(tol > 0) || maxdepth < 1 || maxdepth > 60) return NaN;
  const int panels = 8;
  double h = (b - a) / panels, total = 0;
  for (int i = 0; i < panels; ++i) {
    double lo = a + h * i, hi = i == panels - 1 ? b : a + h * (i + 1);
    double flo = f(lo), fhi = f(hi), fm = f(0.5 * (lo + hi));
    double whole = (hi - lo) / 6.0 * (flo + 4 * fm + fhi);
    total += detail::quad::simpson_rec(f, lo, hi, flo, fm, fhi, whole, tol / panels, maxdepth);
  }
  return total;
}

template <class F>
double gauss_legendre_f(F&& f, double a, double b, std::int64_t n = 20) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 1000) return NaN;
  Vec x, w;
  detail::quad::legendre_rule(n, x, w);
  double c = 0.5 * (a + b), r = 0.5 * (b - a), s = 0;
  for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(c + r * x[i]);
  return s * r;
}
template <class F>
double gauss_legendre_panels_f(F&& f, double a, double b, std::int64_t panels, std::int64_t n = 10) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 1000 || panels < 1 || panels > 1'000'000) return NaN;
  Vec x, w;
  detail::quad::legendre_rule(n, x, w);
  double h = (b - a) / static_cast<double>(panels), total = 0;
  for (std::int64_t p = 0; p < panels; ++p) {
    double lo = a + h * static_cast<double>(p), c = lo + 0.5 * h, r = 0.5 * h, s = 0;
    for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(c + r * x[i]);
    total += s * r;
  }
  return total;
}
template <class F>
double gauss_lobatto_f(F&& f, double a, double b, std::int64_t n = 8) {
  if (detail::quad::bad_interval(f, a, b) || n < 2 || n > 1000) return NaN;
  Vec x, w;
  detail::quad::lobatto_rule(n, x, w);
  double c = 0.5 * (a + b), r = 0.5 * (b - a), s = 0;
  for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(c + r * x[i]);
  return s * r;
}
template <class F>
double clenshaw_curtis_f(F&& f, double a, double b, std::int64_t n = 16) {
  if (detail::quad::bad_interval(f, a, b) || n < 1 || n > 4000) return NaN;
  Vec x, w;
  detail::quad::clenshaw_curtis_rule(n, x, w);
  double c = 0.5 * (a + b), r = 0.5 * (b - a), s = 0;
  for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(c + r * x[i]);
  return s * r;
}
template <class F>
double gauss_laguerre_f(F&& f, std::int64_t n = 20) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::laguerre_rule(n, x, w)) return NaN;
  double s = 0;
  for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(x[i]);
  return s;
}
template <class F>
double gauss_hermite_f(F&& f, std::int64_t n = 20) {
  Vec x, w;
  if (n < 1 || n > 100 || !detail::quad::hermite_rule(n, x, w)) return NaN;
  double s = 0;
  for (std::size_t i = 0; i < x.size(); ++i) s += w[i] * f(x[i]);
  return s;
}
template <class F>
double gauss_chebyshev_f(F&& f, std::int64_t n = 20) {
  if (n < 1 || n > 1'000'000) return NaN;
  double s = 0;
  for (std::int64_t i = 1; i <= n; ++i)
    s += f(std::cos((2.0 * static_cast<double>(i) - 1.0) * detail::quad::pi / (2.0 * static_cast<double>(n))));
  return s * detail::quad::pi / static_cast<double>(n);
}
template <class F>
double gauss_legendre_2d_f(F&& f, double ax, double bx, double ay, double by, std::int64_t n = 10) {
  if (!detail::quad::fin(ax) || !detail::quad::fin(bx) || !detail::quad::fin(ay) || !detail::quad::fin(by) || n < 1 || n > 200)
    return NaN;
  Vec x, w;
  detail::quad::legendre_rule(n, x, w);
  double cx = 0.5 * (ax + bx), rx = 0.5 * (bx - ax), cy = 0.5 * (ay + by), ry = 0.5 * (by - ay), s = 0;
  for (std::size_t i = 0; i < x.size(); ++i)
    for (std::size_t j = 0; j < x.size(); ++j) s += w[i] * w[j] * f(cx + rx * x[i], cy + ry * x[j]);
  return s * rx * ry;
}

// Tanh-sinh (double exponential). Points where f is not finite (singular endpoints) are dropped.
template <class F>
QuadResult tanh_sinh_f(F&& f, double a, double b, double tol = 1e-12, int maxlevel = 9) {
  QuadResult res;
  if (detail::quad::bad_interval(f, a, b) || !(tol > 0) || maxlevel < 1 || maxlevel > 12) return res;
  const double hp = 1.5707963267948966192;
  const double c = 0.5 * (a + b), r = 0.5 * (b - a);
  const double tmax = 4.0;
  double sum = 0, prev = NaN;
  auto term = [&](double t) {
    double u = hp * std::sinh(t), ch = std::cosh(u);
    double w = hp * std::cosh(t) / (ch * ch);
    double off = 2.0 / (std::exp(2.0 * std::fabs(u)) + 1.0);  // 1 - |tanh u|
    double xr = std::tanh(std::fabs(u));
    double x_hi = u >= 0 ? (b - r * off) : (a + r * off);  // keeps the endpoint distance accurate
    (void)xr;
    ++res.evaluations;
    double fv = f(x_hi);
    if (!detail::quad::fin(fv)) return 0.0;
    return w * fv;
  };
  double h = 1.0;
  for (int level = 0; level <= maxlevel; ++level) {
    if (level == 0) {
      sum += term(0.0);
      for (double t = h; t <= tmax; t += h) sum += term(t) + term(-t);
    } else {
      for (double t = h; t <= tmax; t += 2 * h) sum += term(t) + term(-t);
    }
    h *= 0.5;
    double val = sum * h * 2.0 * r;  // h was halved above: current step is 2h
    if (level > 0 && !is_nan(prev)) {
      double err = std::fabs(val - prev);
      res.value = val;
      res.error = err;
      if (err <= tol * std::fabs(val) || err <= 1e-300) {
        res.converged = true;
        return res;
      }
    }
    res.value = val;
    prev = val;
  }
  res.error = std::fabs(res.value - prev);
  return res;
}

namespace detail::quad {
inline constexpr double xgk[8] = {0.991455371120812639206854697526329, 0.949107912342758524526189684047851,
                                  0.864864423359769072789712788640926, 0.741531185599394439863864773280788,
                                  0.586087235467691130294144838258730, 0.405845151377397166906606412076961,
                                  0.207784955007898467600689403773245, 0.000000000000000000000000000000000};
inline constexpr double wgk[8] = {0.022935322010529224963732008058970, 0.063092092629978553290700663189204,
                                  0.104790010322250183839876322541518, 0.140653259715525918745189590510238,
                                  0.169004726639267902826583426598550, 0.190350578064785409913256402421014,
                                  0.204432940075298892414161999234649, 0.209482141084727828012999174891714};
inline constexpr double wg[4] = {0.129484966168869693270611432679082, 0.279705391489276667901467771423780,
                                 0.381830050505118944950369775488975, 0.417959183673469387755102040816327};

struct Seg {
  double a, b, val, err;
};

template <class F>
Seg gk15(F& f, double a, double b, std::int64_t& evals) {
  const double c = 0.5 * (a + b), h = 0.5 * (b - a);
  double fc = f(c), resg = fc * wg[3], resk = fc * wgk[7], resabs = std::fabs(resk);
  double fv1[7], fv2[7];
  for (int j = 0; j < 7; ++j) {
    double dx = h * xgk[j];
    fv1[j] = f(c - dx);
    fv2[j] = f(c + dx);
    resk += wgk[j] * (fv1[j] + fv2[j]);
    resabs += wgk[j] * (std::fabs(fv1[j]) + std::fabs(fv2[j]));
    if (j % 2 == 1) resg += wg[j / 2] * (fv1[j] + fv2[j]);
  }
  evals += 15;
  double reskh = resk * 0.5, resasc = wgk[7] * std::fabs(fc - reskh);
  for (int j = 0; j < 7; ++j) resasc += wgk[j] * (std::fabs(fv1[j] - reskh) + std::fabs(fv2[j] - reskh));
  double result = resk * h, hh = std::fabs(h);
  resabs *= hh;
  resasc *= hh;
  double err = std::fabs((resk - resg) * h);
  if (resasc != 0 && err != 0) err = resasc * std::min(1.0, std::pow(200.0 * err / resasc, 1.5));
  if (resabs > 2.2250738585072014e-308 / (50 * 2.220446049250313e-16)) err = std::max(50 * 2.220446049250313e-16 * resabs, err);
  return {a, b, result, err};
}
}  // namespace detail::quad

// Globally adaptive Gauss-Kronrod 7/15 on a finite interval (error = |K15 - G7| with the QUADPACK scaling).
template <class F>
QuadResult gk15_adaptive(F&& f, double a, double b, double abstol = 1e-10, double reltol = 1e-10, std::int64_t maxsub = 500) {
  QuadResult res;
  if (detail::quad::bad_interval(f, a, b) || !(abstol >= 0) || !(reltol >= 0) || maxsub < 1 || maxsub > 100000) return res;
  if (a == b) {
    res.value = 0;
    res.error = 0;
    res.converged = true;
    return res;
  }
  std::vector<detail::quad::Seg> segs;
  segs.push_back(detail::quad::gk15(f, a, b, res.evaluations));
  for (;;) {
    double total = 0, err = 0;
    std::size_t worst = 0;
    for (std::size_t i = 0; i < segs.size(); ++i) {
      total += segs[i].val;
      err += segs[i].err;
      if (segs[i].err > segs[worst].err) worst = i;
    }
    res.value = total;
    res.error = err;
    if (!detail::quad::fin(total) || !detail::quad::fin(err)) {
      res.value = NaN;
      res.error = NaN;
      return res;
    }
    if (err <= std::max(abstol, reltol * std::fabs(total))) {
      res.converged = true;
      return res;
    }
    if (static_cast<std::int64_t>(segs.size()) >= maxsub) return res;
    detail::quad::Seg s = segs[worst];
    double m = 0.5 * (s.a + s.b);
    if (!(s.a < m && m < s.b)) return res;  // interval collapsed to machine precision
    segs[worst] = detail::quad::gk15(f, s.a, m, res.evaluations);
    segs.push_back(detail::quad::gk15(f, m, s.b, res.evaluations));
  }
}

// Adaptive integration with infinite limits via x = a + (1 - t) / t (QUADPACK qagi mapping).
template <class F>
QuadResult quad(F&& f, double a, double b, double abstol = 1e-10, double reltol = 1e-10, std::int64_t maxsub = 500) {
  if (is_nan(a) || is_nan(b)) return {};
  const bool ia = std::isinf(a), ib = std::isinf(b);
  if (!ia && !ib) return gk15_adaptive(f, a, b, abstol, reltol, maxsub);
  if (ia && ib && a == b) return {};
  if (ia && ib) {
    QuadResult r;
    double sign = a < b ? 1.0 : -1.0;
    auto g = [&](double t) {
      double x = (1.0 - t) / t;
      return (f(x) + f(-x)) / (t * t);
    };
    r = gk15_adaptive(g, 0.0, 1.0, abstol, reltol, maxsub);
    r.value *= sign;
    return r;
  }
  if (ib) {  // [a, +inf) or (a, -inf) handled by sign
    if (b < 0) {
      QuadResult r = quad(f, b, a, abstol, reltol, maxsub);
      r.value = -r.value;
      return r;
    }
    auto g = [&](double t) { return f(a + (1.0 - t) / t) / (t * t); };
    return gk15_adaptive(g, 0.0, 1.0, abstol, reltol, maxsub);
  }
  // a is infinite
  if (a > 0) {
    QuadResult r = quad(f, b, a, abstol, reltol, maxsub);
    r.value = -r.value;
    return r;
  }
  auto g = [&](double t) { return f(b - (1.0 - t) / t) / (t * t); };
  return gk15_adaptive(g, 0.0, 1.0, abstol, reltol, maxsub);
}

}  // namespace scrub::math
