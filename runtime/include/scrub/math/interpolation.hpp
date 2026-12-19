// Interpolation: piecewise linear/step, global polynomial (Lagrange, Newton, Neville, barycentric, Chebyshev),
// cubic splines (natural, clamped, not-a-knot, periodic), shape-preserving PCHIP, Akima/makima, Hermite, piecewise
// polynomials, 2-D grids, B-splines, smoothing spline (Reinsch), 1-D radial basis functions, NaN filling, scalar helpers.
//
// Conventions
//  * Knot series `x` must be finite and strictly increasing for the piecewise methods; global polynomial methods only
//    need distinct finite nodes (any order). Invalid knots or mismatched sizes give NaN for every query.
//  * Query points are a series; the result has the same length. NaN query -> NaN.
//  * `extrap` selects the behaviour outside the knot range: 0 = NaN, 1 = clamp to the end value (derivatives 0),
//    2 = linear extension from the end value and end slope, 3 = extend the end polynomial piece. Methods where 2 and 3
//    are the same thing say so; step methods treat any non-zero mode as clamp. Periodic splines wrap instead.
//  * 2-D grids are matrices with rows = y samples and columns = x samples: z(r, c) = f(xs[c], ys[r]).
#pragma once
#include "../core.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

namespace scrub::math {
namespace detail::interp {

inline bool finite_all(Span a) {
  for (double v : a)
    if (!is_finite(v)) return false;
  return true;
}
inline bool increasing(Span x) {
  if (x.empty() || !is_finite(x[0])) return false;
  for (std::size_t i = 1; i < x.size(); ++i)
    if (!(is_finite(x[i]) && x[i] > x[i - 1])) return false;
  return true;
}
inline bool distinct_finite(Span x) {
  if (x.empty() || !finite_all(x)) return false;
  std::vector<double> s(x.begin(), x.end());
  std::sort(s.begin(), s.end());
  for (std::size_t i = 1; i < s.size(); ++i)
    if (s[i] == s[i - 1]) return false;
  return true;
}
// index i with x[i] <= q < x[i+1], clamped to [0, n-2] (n >= 2)
inline std::size_t find_interval(Span x, double q) {
  std::size_t j = static_cast<std::size_t>(std::upper_bound(x.begin(), x.end(), q) - x.begin());
  std::size_t i = j == 0 ? 0 : j - 1;
  return i > x.size() - 2 ? x.size() - 2 : i;
}
// Applies the extrapolation policy; false means "result is NaN".
inline bool prep_query(double& q, double lo, double hi, std::int64_t mode) {
  if (is_nan(q)) return false;
  if (q < lo || q > hi) {
    if (mode < 0 || mode > 3 || mode == 0) return false;
    if (mode == 1) q = q < lo ? lo : hi;
  }
  return true;
}
// Tridiagonal solve (Thomas). sub[i] multiplies unknown i-1 in row i, sup[i] multiplies unknown i+1. Solution in rhs.
inline bool tridiag_solve(std::vector<double>& sub, std::vector<double>& dia, std::vector<double>& sup, std::vector<double>& rhs) {
  const std::size_t n = dia.size();
  if (n == 0) return false;
  for (std::size_t i = 1; i < n; ++i) {
    if (!(std::fabs(dia[i - 1]) > 0.0)) return false;
    double m = sub[i] / dia[i - 1];
    dia[i] -= m * sup[i - 1];
    rhs[i] -= m * rhs[i - 1];
  }
  if (!(std::fabs(dia[n - 1]) > 0.0)) return false;
  rhs[n - 1] /= dia[n - 1];
  for (std::size_t i = n - 1; i-- > 0;) rhs[i] = (rhs[i] - sup[i] * rhs[i + 1]) / dia[i];
  for (double v : rhs)
    if (!is_finite(v)) return false;
  return true;
}
// Cyclic tridiagonal solve by Sherman-Morrison. alpha = A[n-1][0], beta = A[0][n-1]. Needs n >= 3.
inline bool cyclic_thomas(std::vector<double> sub, std::vector<double> dia, std::vector<double> sup, double alpha, double beta,
                          std::vector<double>& rhs) {
  const std::size_t n = dia.size();
  if (n < 3) return false;
  double gamma = -dia[0];
  if (gamma == 0.0) gamma = 1.0;
  std::vector<double> d2 = dia;
  d2[0] = dia[0] - gamma;
  d2[n - 1] = dia[n - 1] - alpha * beta / gamma;
  std::vector<double> u(n, 0.0);
  u[0] = gamma;
  u[n - 1] = alpha;
  std::vector<double> s1 = sub, s2 = sub, p1 = sup, p2 = sup, d3 = d2;
  if (!tridiag_solve(s1, d2, p1, rhs)) return false;
  if (!tridiag_solve(s2, d3, p2, u)) return false;
  double fact = (rhs[0] + beta * rhs[n - 1] / gamma) / (1.0 + u[0] + beta * u[n - 1] / gamma);
  for (std::size_t i = 0; i < n; ++i) rhs[i] -= fact * u[i];
  return true;
}
// Dense Gaussian elimination with partial pivoting, row-major n x n. Solution in b.
inline bool solve_dense(std::vector<double>& a, std::vector<double>& b, std::size_t n) {
  double scale = 0.0;
  for (double v : a) scale = std::max(scale, std::fabs(v));
  if (!(scale > 0.0) || !is_finite(scale)) return false;
  for (std::size_t c = 0; c < n; ++c) {
    std::size_t p = c;
    for (std::size_t r = c + 1; r < n; ++r)
      if (std::fabs(a[r * n + c]) > std::fabs(a[p * n + c])) p = r;
    if (!(std::fabs(a[p * n + c]) > 1e-15 * scale)) return false;
    if (p != c) {
      for (std::size_t k = 0; k < n; ++k) std::swap(a[c * n + k], a[p * n + k]);
      std::swap(b[c], b[p]);
    }
    for (std::size_t r = c + 1; r < n; ++r) {
      double m = a[r * n + c] / a[c * n + c];
      if (m == 0.0) continue;
      for (std::size_t k = c; k < n; ++k) a[r * n + k] -= m * a[c * n + k];
      b[r] -= m * b[c];
    }
  }
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    for (std::size_t k = i + 1; k < n; ++k) s -= a[i * n + k] * b[k];
    b[i] = s / a[i * n + i];
  }
  for (std::size_t i = 0; i < n; ++i)
    if (!is_finite(b[i])) return false;
  return true;
}
// Banded symmetric positive definite solve (Cholesky). band[i*(w+1) + (i-j)] = A[i][j] for max(0,i-w) <= j <= i.
inline bool solve_band_spd(std::vector<double>& band, std::vector<double>& b, std::size_t n, std::size_t w) {
  const std::size_t W = w + 1;
  for (std::size_t i = 0; i < n; ++i) {
    std::size_t j0 = i > w ? i - w : 0;
    for (std::size_t j = j0; j <= i; ++j) {
      double s = band[i * W + (i - j)];
      std::size_t k0 = std::max(j0, j > w ? j - w : 0);
      for (std::size_t k = k0; k < j; ++k) s -= band[i * W + (i - k)] * band[j * W + (j - k)];
      if (j < i) {
        band[i * W + (i - j)] = s / band[j * W];
      } else {
        if (!(s > 0.0)) return false;
        band[i * W] = std::sqrt(s);
      }
    }
  }
  for (std::size_t i = 0; i < n; ++i) {
    double s = b[i];
    for (std::size_t k = i > w ? i - w : 0; k < i; ++k) s -= band[i * W + (i - k)] * b[k];
    b[i] = s / band[i * W];
  }
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    std::size_t k1 = std::min(n - 1, i + w);
    for (std::size_t k = i + 1; k <= k1; ++k) s -= band[k * W + (k - i)] * b[k];
    b[i] = s / band[i * W];
  }
  for (double v : b)
    if (!is_finite(v)) return false;
  return true;
}

// Cubic Hermite piecewise polynomial: knots, values and first derivatives. All cubic interpolants reduce to this.
struct CubicPP {
  std::vector<double> x, y, s;
  bool ok = false;
  std::size_t n() const { return x.size(); }
  // local coefficients of piece i: y + t (c1 + t (c2 + t c3)), t = q - x[i]
  void piece(std::size_t i, double& c1, double& c2, double& c3) const {
    double h = x[i + 1] - x[i];
    double p = (y[i + 1] - y[i]) / h;
    c1 = s[i];
    c2 = (3.0 * p - 2.0 * s[i] - s[i + 1]) / h;
    c3 = (s[i] + s[i + 1] - 2.0 * p) / (h * h);
  }
  double eval_piece(std::size_t i, double q, int order) const {
    double c1, c2, c3;
    piece(i, c1, c2, c3);
    double t = q - x[i];
    switch (order) {
      case 0: return y[i] + t * (c1 + t * (c2 + t * c3));
      case 1: return c1 + t * (2.0 * c2 + 3.0 * c3 * t);
      case 2: return 2.0 * c2 + 6.0 * c3 * t;
      case 3: return 6.0 * c3;
      default: return NaN;
    }
  }
  // integral of piece i from x[i] to q
  double integral_piece(std::size_t i, double q) const {
    double c1, c2, c3;
    piece(i, c1, c2, c3);
    double t = q - x[i];
    return t * (y[i] + t * (c1 / 2.0 + t * (c2 / 3.0 + t * c3 / 4.0)));
  }
  double eval(double q, std::int64_t extrap, int order, bool periodic = false) const {
    const std::size_t m = n();
    if (is_nan(q)) return NaN;
    if (periodic) {
      double P = x[m - 1] - x[0];
      q = x[0] + std::fmod(q - x[0], P);
      if (q < x[0]) q += P;
      if (q >= x[m - 1]) q = x[0];
    } else if (q < x[0] || q > x[m - 1]) {
      if (extrap < 0 || extrap > 3 || extrap == 0) return NaN;
      std::size_t e = q < x[0] ? 0 : m - 1;
      if (extrap == 1) return order == 0 ? y[e] : (order > 3 ? NaN : 0.0);
      if (extrap == 2) {
        if (order == 0) return y[e] + s[e] * (q - x[e]);
        return order == 1 ? s[e] : (order > 3 ? NaN : 0.0);
      }
    }
    return eval_piece(find_interval(std::span<const double>(x), q), q, order);
  }
};

inline CubicPP make_pp(Span x, Span y, std::vector<double> s) {
  CubicPP pp;
  pp.x.assign(x.begin(), x.end());
  pp.y.assign(y.begin(), y.end());
  pp.s = std::move(s);
  pp.ok = pp.s.size() == pp.x.size();
  for (double v : pp.s)
    if (!is_finite(v)) pp.ok = false;
  return pp;
}

// bc codes: 0 natural, 1 not-a-knot, 2 periodic, 3 clamped (end slopes given)
inline bool spline_slopes(Span x, Span y, int bc, double sl, double sr, std::vector<double>& s) {
  const std::size_t n = x.size();
  if (n < 2 || x.size() != y.size() || !increasing(x) || !finite_all(y)) return false;
  std::vector<double> dx(n - 1), p(n - 1);
  for (std::size_t i = 0; i + 1 < n; ++i) {
    dx[i] = x[i + 1] - x[i];
    p[i] = (y[i + 1] - y[i]) / dx[i];
  }
  s.assign(n, 0.0);
  if (bc == 2) {
    if (std::fabs(y[0] - y[n - 1]) > 1e-12 * std::max({1.0, std::fabs(y[0]), std::fabs(y[n - 1])})) return false;
    const std::size_t m = n - 1;
    if (m == 1) return true;  // constant
    auto at = [&](std::size_t i, const std::vector<double>& v) { return v[i % m]; };
    if (m == 2) {
      double c = dx[0] + dx[1];
      double a00 = 2.0 * c, a01 = c, r0 = 3.0 * (dx[0] * p[1] + dx[1] * p[0]);
      // rows: dx_i s_{i-1} + 2 (dx_{i-1}+dx_i) s_i + dx_{i-1} s_{i+1}
      double a10 = c, a11 = 2.0 * c, r1 = 3.0 * (dx[1] * p[0] + dx[0] * p[1]);
      double det = a00 * a11 - a01 * a10;
      if (det == 0.0) return false;
      s[0] = (r0 * a11 - a01 * r1) / det;
      s[1] = (a00 * r1 - r0 * a10) / det;
      s[2] = s[0];
      return true;
    }
    std::vector<double> sub(m), dia(m), sup(m), rhs(m);
    for (std::size_t i = 0; i < m; ++i) {
      std::size_t im = (i + m - 1) % m;
      sub[i] = at(i, dx);
      dia[i] = 2.0 * (dx[im] + dx[i]);
      sup[i] = dx[im];
      rhs[i] = 3.0 * (dx[i] * p[im] + dx[im] * p[i]);
    }
    if (!cyclic_thomas(sub, dia, sup, /*alpha=*/sup[m - 1], /*beta=*/sub[0], rhs)) return false;
    for (std::size_t i = 0; i < m; ++i) s[i] = rhs[i];
    s[n - 1] = s[0];
    return true;
  }
  if (n == 2) {
    if (bc == 3) {
      s[0] = sl;
      s[1] = sr;
    } else {
      s[0] = s[1] = p[0];
    }
    return true;
  }
  if (bc == 1 && n == 3) {  // not-a-knot with 3 points is the parabola through them
    double f01 = p[0], f12 = p[1], f012 = (f12 - f01) / (x[2] - x[0]);
    s[0] = f01 + f012 * (x[0] - x[1]);
    s[1] = f01 + f012 * (x[1] - x[0]);
    s[2] = f01 + f012 * ((x[2] - x[0]) + (x[2] - x[1]));
    return true;
  }
  std::vector<double> sub(n, 0.0), dia(n, 0.0), sup(n, 0.0), rhs(n, 0.0);
  for (std::size_t i = 1; i + 1 < n; ++i) {
    sub[i] = dx[i];
    dia[i] = 2.0 * (dx[i - 1] + dx[i]);
    sup[i] = dx[i - 1];
    rhs[i] = 3.0 * (dx[i] * p[i - 1] + dx[i - 1] * p[i]);
  }
  if (bc == 0) {
    dia[0] = 2.0; sup[0] = 1.0; rhs[0] = 3.0 * p[0];
    sub[n - 1] = 1.0; dia[n - 1] = 2.0; rhs[n - 1] = 3.0 * p[n - 2];
  } else if (bc == 3) {
    dia[0] = 1.0; sup[0] = 0.0; rhs[0] = sl;
    sub[n - 1] = 0.0; dia[n - 1] = 1.0; rhs[n - 1] = sr;
  } else {  // not-a-knot
    double d = x[2] - x[0];
    dia[0] = dx[1]; sup[0] = d;
    rhs[0] = ((dx[0] + 2.0 * d) * dx[1] * p[0] + dx[0] * dx[0] * p[1]) / d;
    double e = x[n - 1] - x[n - 3];
    sub[n - 1] = e; dia[n - 1] = dx[n - 3];
    rhs[n - 1] = (dx[n - 2] * dx[n - 2] * p[n - 3] + (2.0 * e + dx[n - 2]) * dx[n - 3] * p[n - 2]) / e;
  }
  if (!tridiag_solve(sub, dia, sup, rhs)) return false;
  s = rhs;
  return true;
}

inline double sgn_of(double v) { return v > 0.0 ? 1.0 : (v < 0.0 ? -1.0 : 0.0); }

// Fritsch-Carlson / scipy PchipInterpolator slopes
inline bool pchip_slopes(Span x, Span y, std::vector<double>& d) {
  const std::size_t n = x.size();
  if (n < 2 || y.size() != n || !increasing(x) || !finite_all(y)) return false;
  std::vector<double> h(n - 1), m(n - 1);
  for (std::size_t i = 0; i + 1 < n; ++i) {
    h[i] = x[i + 1] - x[i];
    m[i] = (y[i + 1] - y[i]) / h[i];
  }
  d.assign(n, 0.0);
  if (n == 2) {
    d[0] = d[1] = m[0];
    return true;
  }
  for (std::size_t k = 1; k + 1 < n; ++k) {
    if (sgn_of(m[k - 1]) != sgn_of(m[k]) || m[k - 1] == 0.0 || m[k] == 0.0) {
      d[k] = 0.0;
    } else {
      double w1 = 2.0 * h[k] + h[k - 1], w2 = h[k] + 2.0 * h[k - 1];
      d[k] = (w1 + w2) / (w1 / m[k - 1] + w2 / m[k]);
    }
  }
  auto edge = [](double h0, double h1, double m0, double m1) {
    double v = ((2.0 * h0 + h1) * m0 - h0 * m1) / (h0 + h1);
    if (sgn_of(v) != sgn_of(m0)) return 0.0;
    if (sgn_of(m0) != sgn_of(m1) && std::fabs(v) > 3.0 * std::fabs(m0)) return 3.0 * m0;
    return v;
  };
  d[0] = edge(h[0], h[1], m[0], m[1]);
  d[n - 1] = edge(h[n - 2], h[n - 3], m[n - 2], m[n - 3]);
  return true;
}

// Akima (modified = false) and makima (modified = true) slopes, as scipy Akima1DInterpolator
inline bool akima_slopes(Span x, Span y, bool modified, std::vector<double>& t) {
  const std::size_t n = x.size();
  if (n < 2 || y.size() != n || !increasing(x) || !finite_all(y)) return false;
  std::vector<double> m(n - 1);
  for (std::size_t i = 0; i + 1 < n; ++i) m[i] = (y[i + 1] - y[i]) / (x[i + 1] - x[i]);
  t.assign(n, 0.0);
  if (n == 2) {
    t[0] = t[1] = m[0];
    return true;
  }
  std::vector<double> mm(n + 3);
  for (std::size_t i = 0; i + 1 < n; ++i) mm[i + 2] = m[i];
  mm[1] = 2.0 * m[0] - m[1];
  mm[0] = 2.0 * mm[1] - m[0];
  mm[n + 1] = 2.0 * m[n - 2] - m[n - 3];
  mm[n + 2] = 2.0 * mm[n + 1] - m[n - 2];
  std::vector<double> dm(n + 2), pm(n + 2), f1(n), f2(n);
  for (std::size_t i = 0; i < n + 2; ++i) {
    dm[i] = std::fabs(mm[i + 1] - mm[i]);
    pm[i] = std::fabs(mm[i + 1] + mm[i]);
  }
  double fmax = -Inf;
  for (std::size_t i = 0; i < n; ++i) {
    f1[i] = dm[i + 2] + (modified ? 0.5 * pm[i + 2] : 0.0);
    f2[i] = dm[i] + (modified ? 0.5 * pm[i] : 0.0);
    fmax = std::max(fmax, f1[i] + f2[i]);
  }
  for (std::size_t i = 0; i < n; ++i) {
    double f12 = f1[i] + f2[i];
    if (f12 > 1e-9 * fmax)
      t[i] = (f1[i] * mm[i + 1] + f2[i] * mm[i + 2]) / f12;
    else
      t[i] = 0.5 * (mm[i + 3] + mm[i]);
  }
  return true;
}

inline Vec eval_pp(const CubicPP& pp, Span xq, std::int64_t extrap, int order, bool periodic = false) {
  Vec out(xq.size(), NaN);
  if (!pp.ok) return out;
  for (std::size_t k = 0; k < xq.size(); ++k) out[k] = pp.eval(xq[k], extrap, order, periodic);
  return out;
}

inline CubicPP spline_pp(Span x, Span y, std::int64_t bc, double sl = 0.0, double sr = 0.0) {
  std::vector<double> s;
  if (bc < 0 || bc > 3 || !spline_slopes(x, y, static_cast<int>(bc), sl, sr, s)) return CubicPP{};
  return make_pp(x, y, std::move(s));
}

// Barycentric weights with the capacity scaling 4/(hi-lo) that keeps the products in range for large n.
inline bool bary_weights(Span x, std::vector<double>& w) {
  const std::size_t n = x.size();
  if (n == 0 || !distinct_finite(x)) return false;
  auto mm = std::minmax_element(x.begin(), x.end());
  double c = 4.0 / (*mm.second - *mm.first);
  if (n == 1) c = 1.0;
  w.assign(n, 1.0);
  for (std::size_t j = 0; j < n; ++j) {
    double p = 1.0;
    for (std::size_t k = 0; k < n; ++k)
      if (k != j) p *= c * (x[j] - x[k]);
    w[j] = 1.0 / p;
  }
  for (double v : w)
    if (!is_finite(v) || v == 0.0) return false;
  return true;
}
inline double bary_eval(Span x, Span y, const std::vector<double>& w, double q) {
  double num = 0.0, den = 0.0;
  for (std::size_t j = 0; j < x.size(); ++j) {
    double d = q - x[j];
    if (d == 0.0) return y[j];
    double t = w[j] / d;
    num += t * y[j];
    den += t;
  }
  return num / den;
}

// Cox-de Boor: value of B_{i,k}(q) on knot vector t. t must have at least i+k+2 entries.
inline double bspline_basis_value(Span t, std::size_t k, std::size_t i, double q) {
  const std::size_t m = t.size();
  if (i + k + 1 >= m) return NaN;
  std::vector<double> N(k + 1, 0.0);
  double tlast = t[m - 1];
  for (std::size_t r = 0; r <= k; ++r) {
    std::size_t j = i + r;
    bool in = (t[j] <= q && q < t[j + 1]) || (q == tlast && t[j] < t[j + 1] && t[j + 1] == tlast);
    N[r] = in ? 1.0 : 0.0;
  }
  for (std::size_t p = 1; p <= k; ++p) {
    for (std::size_t r = 0; r + p <= k; ++r) {
      std::size_t j = i + r;
      double a = 0.0, b = 0.0;
      double d1 = t[j + p] - t[j], d2 = t[j + p + 1] - t[j + 1];
      if (d1 > 0.0) a = (q - t[j]) / d1 * N[r];
      if (d2 > 0.0) b = (t[j + p + 1] - q) / d2 * N[r + 1];
      N[r] = a + b;
    }
  }
  return N[0];
}

}  // namespace detail::interp

// ===================================================================== piecewise linear / step

inline Vec interp_linear(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (x.size() != y.size() || x.size() < 2 || !increasing(x)) return out;
  const std::size_t n = x.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, x[0], x[n - 1], extrap)) continue;
    std::size_t i = find_interval(x, q);
    if (q == x[i]) { out[k] = y[i]; continue; }
    if (q == x[i + 1]) { out[k] = y[i + 1]; continue; }
    double t = (q - x[i]) / (x[i + 1] - x[i]);
    out[k] = y[i] * (1.0 - t) + y[i + 1] * t;
  }
  return out;
}

inline Vec interp_nearest(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (x.size() != y.size() || x.size() < 2 || !increasing(x)) return out;
  const std::size_t n = x.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, x[0], x[n - 1], extrap > 0 ? 1 : 0)) continue;
    std::size_t i = find_interval(x, q);
    out[k] = (q <= 0.5 * (x[i] + x[i + 1])) ? y[i] : y[i + 1];
  }
  return out;
}

inline Vec interp_previous(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (x.size() != y.size() || x.size() < 2 || !increasing(x)) return out;
  const std::size_t n = x.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, x[0], x[n - 1], extrap > 0 ? 1 : 0)) continue;
    std::size_t j = static_cast<std::size_t>(std::upper_bound(x.begin(), x.end(), q) - x.begin());
    out[k] = y[j - 1];
  }
  return out;
}

inline Vec interp_next(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (x.size() != y.size() || x.size() < 2 || !increasing(x)) return out;
  const std::size_t n = x.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, x[0], x[n - 1], extrap > 0 ? 1 : 0)) continue;
    std::size_t j = static_cast<std::size_t>(std::lower_bound(x.begin(), x.end(), q) - x.begin());
    out[k] = y[j];
  }
  return out;
}

// ===================================================================== global polynomial interpolation

inline Vec barycentric_weights(Span x) {
  Vec w;
  if (!detail::interp::bary_weights(x, w)) return Vec(x.size(), NaN);
  return w;
}

inline Vec barycentric_interp(Span x, Span y, Span w, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  const std::size_t n = x.size();
  if (n == 0 || y.size() != n || w.size() != n || !finite_all(x) || !finite_all(y) || !finite_all(w)) return out;
  auto mm = std::minmax_element(x.begin(), x.end());
  std::vector<double> wv(w.begin(), w.end());
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, *mm.first, *mm.second, extrap)) continue;
    out[k] = bary_eval(x, y, wv, q);
  }
  return out;
}

inline Vec lagrange_interp(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (x.size() != y.size() || !finite_all(y)) return out;
  std::vector<double> w;
  if (!bary_weights(x, w)) return out;
  auto mm = std::minmax_element(x.begin(), x.end());
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, *mm.first, *mm.second, extrap)) continue;
    out[k] = bary_eval(x, y, w, q);
  }
  return out;
}

inline Vec newton_divided_differences(Span x, Span y) {
  using namespace detail::interp;
  const std::size_t n = x.size();
  if (n == 0 || y.size() != n || !distinct_finite(x) || !finite_all(y)) return Vec(n, NaN);
  Vec c(y.begin(), y.end());
  for (std::size_t j = 1; j < n; ++j)
    for (std::size_t i = n - 1; i >= j; --i) {
      c[i] = (c[i] - c[i - 1]) / (x[i] - x[i - j]);
      if (i == j) break;
    }
  return c;
}

inline Vec newton_interp(Span x, Span coeffs, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  const std::size_t n = x.size();
  if (n == 0 || coeffs.size() != n || !finite_all(x) || !finite_all(coeffs)) return out;
  auto mm = std::minmax_element(x.begin(), x.end());
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, *mm.first, *mm.second, extrap)) continue;
    double p = coeffs[n - 1];
    for (std::size_t j = n - 1; j-- > 0;) p = p * (q - x[j]) + coeffs[j];
    out[k] = p;
  }
  return out;
}

inline Vec neville_interp(Span x, Span y, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  const std::size_t n = x.size();
  if (n == 0 || y.size() != n || !distinct_finite(x) || !finite_all(y)) return out;
  auto mm = std::minmax_element(x.begin(), x.end());
  Vec p(n);
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, *mm.first, *mm.second, extrap)) continue;
    std::copy(y.begin(), y.end(), p.begin());
    for (std::size_t m = 1; m < n; ++m)
      for (std::size_t i = 0; i + m < n; ++i) p[i] = ((q - x[i + m]) * p[i] + (x[i] - q) * p[i + 1]) / (x[i] - x[i + m]);
    out[k] = p[0];
  }
  return out;
}

inline Vec chebyshev_nodes(std::int64_t n, double lo, double hi, std::int64_t kind) {
  if (n < 1 || n > 10'000'000 || !is_finite(lo) || !is_finite(hi) || !(lo < hi) || (kind != 1 && kind != 2)) return {};
  if (kind == 2 && n < 2) return {};
  const double pi = 3.14159265358979323846;
  double c = 0.5 * (lo + hi), r = 0.5 * (hi - lo);
  Vec x(static_cast<std::size_t>(n));
  for (std::int64_t k = 0; k < n; ++k) {
    double th = kind == 1 ? (2.0 * k + 1.0) * pi / (2.0 * n) : k * pi / (n - 1.0);
    x[static_cast<std::size_t>(k)] = c - r * std::cos(th);
  }
  if (kind == 2) {
    x.front() = lo;
    x.back() = hi;
  }
  return x;
}

inline Vec chebyshev_interp(Span y, double lo, double hi, Span xq, std::int64_t kind, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  const std::int64_t n = static_cast<std::int64_t>(y.size());
  if (n < 1 || !finite_all(y)) return out;
  Vec x = chebyshev_nodes(n, lo, hi, kind);
  if (x.empty()) return out;
  const double pi = 3.14159265358979323846;
  Vec w(y.size());
  for (std::int64_t k = 0; k < n; ++k) {
    double sgn_k = (k % 2 == 0) ? 1.0 : -1.0;
    double mag = kind == 1 ? std::sin((2.0 * k + 1.0) * pi / (2.0 * n)) : ((k == 0 || k == n - 1) ? 0.5 : 1.0);
    w[static_cast<std::size_t>(k)] = sgn_k * mag;
  }
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, lo, hi, extrap)) continue;
    out[k] = bary_eval(x, y, w, q);
  }
  return out;
}

// ===================================================================== cubic splines

inline Vec spline_natural(Span x, Span y, Span xq, std::int64_t extrap) {
  return detail::interp::eval_pp(detail::interp::spline_pp(x, y, 0), xq, extrap, 0);
}
inline Vec spline_not_a_knot(Span x, Span y, Span xq, std::int64_t extrap) {
  return detail::interp::eval_pp(detail::interp::spline_pp(x, y, 1), xq, extrap, 0);
}
inline Vec spline_clamped(Span x, Span y, double slope_left, double slope_right, Span xq, std::int64_t extrap) {
  if (!is_finite(slope_left) || !is_finite(slope_right)) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::spline_pp(x, y, 3, slope_left, slope_right), xq, extrap, 0);
}
inline Vec spline_periodic(Span x, Span y, Span xq) {
  return detail::interp::eval_pp(detail::interp::spline_pp(x, y, 2), xq, 0, 0, true);
}
// bc: 0 natural, 1 not-a-knot, 2 periodic. order 1..3 selects the derivative.
inline Vec spline_derivative(Span x, Span y, Span xq, std::int64_t order, std::int64_t bc, std::int64_t extrap) {
  if (order < 1 || order > 3 || bc < 0 || bc > 2) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::spline_pp(x, y, bc), xq, extrap, static_cast<int>(order), bc == 2);
}
inline double spline_integral(Span x, Span y, double lo, double hi, std::int64_t bc) {
  using namespace detail::interp;
  if (bc < 0 || bc > 2 || !is_finite(lo) || !is_finite(hi)) return NaN;
  CubicPP pp = spline_pp(x, y, bc);
  if (!pp.ok) return NaN;
  const std::size_t n = pp.n();
  if (lo < pp.x[0] || hi > pp.x[n - 1] || lo > pp.x[n - 1] || hi < pp.x[0]) return NaN;
  auto F = [&](double q) {
    std::size_t i = find_interval(std::span<const double>(pp.x), q);
    double acc = 0.0;
    for (std::size_t j = 0; j < i; ++j) acc += pp.integral_piece(j, pp.x[j + 1]);
    return acc + pp.integral_piece(i, q);
  };
  return F(hi) - F(lo);
}
inline Vec spline_cumulative_integral(Span x, Span y, std::int64_t bc) {
  using namespace detail::interp;
  if (bc < 0 || bc > 2) return Vec(x.size(), NaN);
  CubicPP pp = spline_pp(x, y, bc);
  if (!pp.ok) return Vec(x.size(), NaN);
  Vec out(pp.n(), 0.0);
  for (std::size_t i = 0; i + 1 < pp.n(); ++i) out[i + 1] = out[i] + pp.integral_piece(i, pp.x[i + 1]);
  return out;
}
// (n-1) x 4 matrix, row i = [c3, c2, c1, c0] of the local polynomial c3 t^3 + c2 t^2 + c1 t + c0, t = q - x[i]
inline Matrix spline_coefficients(Span x, Span y, std::int64_t bc) {
  using namespace detail::interp;
  if (bc < 0 || bc > 2) return Matrix{};
  CubicPP pp = spline_pp(x, y, bc);
  if (!pp.ok) return Matrix{};
  Matrix m(static_cast<std::int64_t>(pp.n()) - 1, 4, 0.0);
  for (std::size_t i = 0; i + 1 < pp.n(); ++i) {
    double c1, c2, c3;
    pp.piece(i, c1, c2, c3);
    auto r = static_cast<std::int64_t>(i);
    m(r, 0) = c3; m(r, 1) = c2; m(r, 2) = c1; m(r, 3) = pp.y[i];
  }
  return m;
}

inline Vec cubic_hermite(Span x, Span y, Span dydx, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  if (x.size() != y.size() || x.size() != dydx.size() || x.size() < 2 || !increasing(x) || !finite_all(y) || !finite_all(dydx))
    return Vec(xq.size(), NaN);
  return eval_pp(make_pp(x, y, std::vector<double>(dydx.begin(), dydx.end())), xq, extrap, 0);
}

inline Vec pchip_slopes(Span x, Span y) {
  std::vector<double> d;
  if (!detail::interp::pchip_slopes(x, y, d)) return Vec(x.size(), NaN);
  return d;
}
inline Vec pchip(Span x, Span y, Span xq, std::int64_t extrap) {
  std::vector<double> d;
  if (!detail::interp::pchip_slopes(x, y, d)) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::make_pp(x, y, std::move(d)), xq, extrap, 0);
}
inline Vec pchip_derivative(Span x, Span y, Span xq, std::int64_t extrap) {
  std::vector<double> d;
  if (!detail::interp::pchip_slopes(x, y, d)) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::make_pp(x, y, std::move(d)), xq, extrap, 1);
}
inline Vec akima_slopes(Span x, Span y, bool modified) {
  std::vector<double> d;
  if (!detail::interp::akima_slopes(x, y, modified, d)) return Vec(x.size(), NaN);
  return d;
}
inline Vec akima(Span x, Span y, Span xq, std::int64_t extrap) {
  std::vector<double> d;
  if (!detail::interp::akima_slopes(x, y, false, d)) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::make_pp(x, y, std::move(d)), xq, extrap, 0);
}
inline Vec makima(Span x, Span y, Span xq, std::int64_t extrap) {
  std::vector<double> d;
  if (!detail::interp::akima_slopes(x, y, true, d)) return Vec(xq.size(), NaN);
  return detail::interp::eval_pp(detail::interp::make_pp(x, y, std::move(d)), xq, extrap, 0);
}

// ===================================================================== piecewise polynomials (local powers, highest first)

namespace detail::interp {
inline bool pp_ok(Span breaks, const Matrix& c) {
  return breaks.size() >= 2 && increasing(breaks) && c.cols >= 1 && c.rows == static_cast<std::int64_t>(breaks.size()) - 1 &&
         c.a.size() == static_cast<std::size_t>(c.rows * c.cols);
}
}  // namespace detail::interp

inline Vec piecewise_poly_eval(Span breaks, const Matrix& coeffs, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (!pp_ok(breaks, coeffs)) return out;
  const std::size_t nb = breaks.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, breaks[0], breaks[nb - 1], extrap)) continue;
    std::size_t i = find_interval(breaks, q);
    double t = q - breaks[i];
    double v = 0.0;
    for (std::int64_t j = 0; j < coeffs.cols; ++j) v = v * t + coeffs(static_cast<std::int64_t>(i), j);
    out[k] = v;
  }
  return out;
}

inline Matrix piecewise_poly_derivative(Span breaks, const Matrix& coeffs) {
  using namespace detail::interp;
  if (!pp_ok(breaks, coeffs)) return Matrix{};
  const std::int64_t d = coeffs.cols - 1;
  if (d == 0) return Matrix(coeffs.rows, 1, 0.0);
  Matrix r(coeffs.rows, d, 0.0);
  for (std::int64_t i = 0; i < coeffs.rows; ++i)
    for (std::int64_t j = 0; j < d; ++j) r(i, j) = coeffs(i, j) * static_cast<double>(d - j);
  return r;
}

inline double piecewise_poly_integral(Span breaks, const Matrix& coeffs, double lo, double hi) {
  using namespace detail::interp;
  if (!pp_ok(breaks, coeffs) || !is_finite(lo) || !is_finite(hi)) return NaN;
  const std::size_t nb = breaks.size();
  if (lo < breaks[0] || lo > breaks[nb - 1] || hi < breaks[0] || hi > breaks[nb - 1]) return NaN;
  const std::int64_t d = coeffs.cols - 1;
  auto part = [&](std::size_t i, double t) {  // integral of piece i from its left break to offset t
    double v = 0.0;
    for (std::int64_t j = 0; j <= d; ++j) {
      double p = static_cast<double>(d - j + 1);
      v = v * t + coeffs(static_cast<std::int64_t>(i), j) / p;
    }
    return v * t;
  };
  auto F = [&](double q) {
    std::size_t i = find_interval(breaks, q);
    double acc = 0.0;
    for (std::size_t j = 0; j < i; ++j) acc += part(j, breaks[j + 1] - breaks[j]);
    return acc + part(i, q - breaks[i]);
  };
  return F(hi) - F(lo);
}

// ===================================================================== 2-D grids

namespace detail::interp {
inline bool grid_ok(const Matrix& z, Span xs, Span ys, Span xq, Span yq) {
  return xs.size() >= 2 && ys.size() >= 2 && z.rows == static_cast<std::int64_t>(ys.size()) &&
         z.cols == static_cast<std::int64_t>(xs.size()) && z.a.size() == static_cast<std::size_t>(z.rows * z.cols) && xq.size() == yq.size() &&
         increasing(xs) && increasing(ys);
}
// three-point derivative on a non-uniform grid at local index a of (t, f); one-sided at the ends
inline double slope3(const double* t, const double* f, int cnt, int a) {
  if (cnt < 2) return 0.0;
  if (a == 0) return (f[1] - f[0]) / (t[1] - t[0]);
  if (a == cnt - 1) return (f[a] - f[a - 1]) / (t[a] - t[a - 1]);
  double h0 = t[a] - t[a - 1], h1 = t[a + 1] - t[a];
  return -h1 / (h0 * (h0 + h1)) * f[a - 1] + (h1 - h0) / (h0 * h1) * f[a] + h0 / (h1 * (h0 + h1)) * f[a + 1];
}
inline double hermite_pt(double p0, double m0, double p1, double m1, double h, double t) {
  double s = t, s2 = s * s, s3 = s2 * s;
  return (2 * s3 - 3 * s2 + 1) * p0 + (s3 - 2 * s2 + s) * h * m0 + (-2 * s3 + 3 * s2) * p1 + (s3 - s2) * h * m1;
}
}  // namespace detail::interp

inline Vec bilinear(const Matrix& z, Span xs, Span ys, Span xq, Span yq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (!grid_ok(z, xs, ys, xq, yq)) return out;
  const std::size_t nx = xs.size(), ny = ys.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double qx = xq[k], qy = yq[k];
    if (!prep_query(qx, xs[0], xs[nx - 1], extrap) || !prep_query(qy, ys[0], ys[ny - 1], extrap)) continue;
    std::size_t c = find_interval(xs, qx), r = find_interval(ys, qy);
    double tx = (qx - xs[c]) / (xs[c + 1] - xs[c]), ty = (qy - ys[r]) / (ys[r + 1] - ys[r]);
    auto R = static_cast<std::int64_t>(r);
    auto C = static_cast<std::int64_t>(c);
    double a = z(R, C) * (1.0 - tx) + z(R, C + 1) * tx;
    double b = z(R + 1, C) * (1.0 - tx) + z(R + 1, C + 1) * tx;
    out[k] = a * (1.0 - ty) + b * ty;
  }
  return out;
}

inline Vec bicubic(const Matrix& z, Span xs, Span ys, Span xq, Span yq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (!grid_ok(z, xs, ys, xq, yq)) return out;
  const std::int64_t nx = static_cast<std::int64_t>(xs.size()), ny = static_cast<std::int64_t>(ys.size());
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double qx = xq[k], qy = yq[k];
    if (!prep_query(qx, xs[0], xs[nx - 1], extrap) || !prep_query(qy, ys[0], ys[ny - 1], extrap)) continue;
    std::int64_t c = static_cast<std::int64_t>(find_interval(xs, qx)), r = static_cast<std::int64_t>(find_interval(ys, qy));
    double hx = xs[static_cast<std::size_t>(c + 1)] - xs[static_cast<std::size_t>(c)];
    double tx = (qx - xs[static_cast<std::size_t>(c)]) / hx;
    // interpolate along x in rows r-1 .. r+2 (those that exist), then along y
    std::int64_t r0 = std::max<std::int64_t>(0, r - 1), r1 = std::min<std::int64_t>(ny - 1, r + 2);
    double tt[4], gg[4];
    int cnt = 0, loc = 0;
    for (std::int64_t rr = r0; rr <= r1; ++rr) {
      std::int64_t c0 = std::max<std::int64_t>(0, c - 1), c1 = std::min<std::int64_t>(nx - 1, c + 2);
      double xt[4], zf[4];
      int m = 0, lc = 0;
      for (std::int64_t cc = c0; cc <= c1; ++cc) {
        xt[m] = xs[static_cast<std::size_t>(cc)];
        zf[m] = z(rr, cc);
        if (cc == c) lc = m;
        ++m;
      }
      double m0 = slope3(xt, zf, m, lc), m1 = slope3(xt, zf, m, lc + 1);
      gg[cnt] = hermite_pt(zf[lc], m0, zf[lc + 1], m1, hx, tx);
      tt[cnt] = ys[static_cast<std::size_t>(rr)];
      if (rr == r) loc = cnt;
      ++cnt;
    }
    double hy = ys[static_cast<std::size_t>(r + 1)] - ys[static_cast<std::size_t>(r)];
    double ty = (qy - ys[static_cast<std::size_t>(r)]) / hy;
    out[k] = hermite_pt(gg[loc], slope3(tt, gg, cnt, loc), gg[loc + 1], slope3(tt, gg, cnt, loc + 1), hy, ty);
  }
  return out;
}

inline Vec nearest_2d(const Matrix& z, Span xs, Span ys, Span xq, Span yq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (!grid_ok(z, xs, ys, xq, yq)) return out;
  const std::size_t nx = xs.size(), ny = ys.size();
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double qx = xq[k], qy = yq[k];
    std::int64_t m = extrap > 0 ? 1 : 0;
    if (!prep_query(qx, xs[0], xs[nx - 1], m) || !prep_query(qy, ys[0], ys[ny - 1], m)) continue;
    std::size_t c = find_interval(xs, qx), r = find_interval(ys, qy);
    if ((qx - xs[c]) / (xs[c + 1] - xs[c]) > 0.5) ++c;
    if ((qy - ys[r]) / (ys[r + 1] - ys[r]) > 0.5) ++r;
    out[k] = z(static_cast<std::int64_t>(r), static_cast<std::int64_t>(c));
  }
  return out;
}

// ===================================================================== resampling, inversion, monotonicity

inline Vec resample_uniform(Span x, Span y, std::int64_t n) {
  if (n < 1 || n > 100'000'000 || x.size() != y.size() || x.size() < 2 || !detail::interp::increasing(x)) return {};
  Vec q(static_cast<std::size_t>(n));
  double a = x.front(), b = x.back();
  for (std::int64_t i = 0; i < n; ++i) q[static_cast<std::size_t>(i)] = n == 1 ? a : (i == n - 1 ? b : a + (b - a) * static_cast<double>(i) / static_cast<double>(n - 1));
  return interp_linear(x, y, q, 1);
}

inline Vec resample_step(Span x, Span y, double dx) {
  if (!(dx > 0.0) || !is_finite(dx) || x.size() != y.size() || x.size() < 2 || !detail::interp::increasing(x)) return {};
  double span = x.back() - x.front();
  double cnt = std::floor(span / dx * (1.0 + 1e-12)) + 1.0;
  if (!(cnt >= 1.0) || cnt > 1e8) return {};
  Vec q(static_cast<std::size_t>(cnt));
  for (std::size_t i = 0; i < q.size(); ++i) q[i] = std::min(x.front() + dx * static_cast<double>(i), x.back());
  return interp_linear(x, y, q, 1);
}

inline std::int64_t interp_monotone_check(Span y) {
  if (y.size() < 2 || !detail::interp::finite_all(y)) return 0;
  bool inc = true, dec = true, sinc = true, sdec = true;
  for (std::size_t i = 1; i < y.size(); ++i) {
    if (y[i] < y[i - 1]) { inc = false; sinc = false; }
    if (y[i] > y[i - 1]) { dec = false; sdec = false; }
    if (y[i] == y[i - 1]) { sinc = false; sdec = false; }
  }
  if (sinc) return 1;
  if (sdec) return -1;
  if (inc) return 2;
  if (dec) return -2;
  return 0;
}

// x such that the interpolant through (x, y) equals yq; y must be strictly monotone. method 0 = linear, 1 = PCHIP.
inline Vec inverse_interp(Span x, Span y, Span yq, std::int64_t method) {
  using namespace detail::interp;
  Vec out(yq.size(), NaN);
  if (x.size() != y.size() || x.size() < 2 || !increasing(x) || (method != 0 && method != 1)) return out;
  std::int64_t mono = interp_monotone_check(y);
  if (mono != 1 && mono != -1) return out;
  const std::size_t n = x.size();
  const bool asc = mono == 1;
  CubicPP pp;
  if (method == 1) {
    std::vector<double> d;
    if (!pchip_slopes(x, y, d)) return out;
    pp = make_pp(x, y, std::move(d));
  }
  for (std::size_t k = 0; k < yq.size(); ++k) {
    double v = yq[k];
    if (is_nan(v)) continue;
    double lo_y = asc ? y[0] : y[n - 1], hi_y = asc ? y[n - 1] : y[0];
    if (v < lo_y || v > hi_y) continue;
    // locate interval [i, i+1] with v between y[i] and y[i+1]
    std::size_t a = 0, b = n - 1;
    while (b - a > 1) {
      std::size_t mid = (a + b) / 2;
      if (asc ? (y[mid] <= v) : (y[mid] >= v)) a = mid; else b = mid;
    }
    if (method == 0) {
      double t = (v - y[a]) / (y[a + 1] - y[a]);
      out[k] = x[a] + t * (x[a + 1] - x[a]);
    } else {
      double lo = x[a], hi = x[a + 1];
      double flo = pp.eval_piece(a, lo, 0) - v, fhi = pp.eval_piece(a, hi, 0) - v;
      if (flo == 0.0) { out[k] = lo; continue; }
      if (fhi == 0.0) { out[k] = hi; continue; }
      for (int it = 0; it < 200; ++it) {
        double mid = 0.5 * (lo + hi);
        double fm = pp.eval_piece(a, mid, 0) - v;
        if ((fm < 0.0) == (flo < 0.0)) { lo = mid; flo = fm; } else { hi = mid; }
        if (hi - lo <= 1e-15 * std::max(1.0, std::fabs(mid))) break;
      }
      out[k] = 0.5 * (lo + hi);
    }
  }
  return out;
}

// ===================================================================== B-splines

inline Vec bspline_clamped_knots(std::int64_t ncoeffs, std::int64_t degree, double lo, double hi) {
  if (degree < 0 || ncoeffs <= degree || ncoeffs > 100'000'000 || !is_finite(lo) || !is_finite(hi) || !(lo < hi)) return {};
  std::size_t n = static_cast<std::size_t>(ncoeffs), k = static_cast<std::size_t>(degree);
  Vec t(n + k + 1);
  std::size_t interior = n - k - 1;
  for (std::size_t i = 0; i < t.size(); ++i) {
    if (i <= k) t[i] = lo;
    else if (i >= n) t[i] = hi;
    else t[i] = lo + (hi - lo) * static_cast<double>(i - k) / static_cast<double>(interior + 1);
  }
  return t;
}

inline Vec bspline_basis(Span knots, std::int64_t degree, std::int64_t index, Span xq) {
  Vec out(xq.size(), NaN);
  if (degree < 0 || index < 0 || knots.size() < 2 || !detail::interp::finite_all(knots)) return out;
  for (std::size_t i = 1; i < knots.size(); ++i)
    if (knots[i] < knots[i - 1]) return out;
  if (static_cast<std::size_t>(index) + static_cast<std::size_t>(degree) + 1 >= knots.size()) return out;
  for (std::size_t k = 0; k < xq.size(); ++k) {
    if (is_nan(xq[k])) continue;
    if (xq[k] < knots.front() || xq[k] > knots.back()) { out[k] = 0.0; continue; }
    out[k] = detail::interp::bspline_basis_value(knots, static_cast<std::size_t>(degree), static_cast<std::size_t>(index), xq[k]);
  }
  return out;
}

inline Vec bspline_eval(Span knots, Span coeffs, std::int64_t degree, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  if (degree < 0 || degree > 64) return out;
  const std::size_t k = static_cast<std::size_t>(degree), n = coeffs.size();
  if (n <= k || knots.size() != n + k + 1 || !finite_all(knots) || !finite_all(coeffs)) return out;
  for (std::size_t i = 1; i < knots.size(); ++i)
    if (knots[i] < knots[i - 1]) return out;
  const double lo = knots[k], hi = knots[n];
  if (!(lo < hi)) return out;
  std::vector<double> d(k + 1);
  for (std::size_t j = 0; j < xq.size(); ++j) {
    double q = xq[j];
    if (!prep_query(q, lo, hi, extrap)) continue;
    // interval l in [k, n-1] with t[l] <= q < t[l+1] (q == hi uses the last non-empty interval)
    std::size_t l = static_cast<std::size_t>(std::upper_bound(knots.begin() + static_cast<std::ptrdiff_t>(k), knots.begin() + static_cast<std::ptrdiff_t>(n + 1), q) - knots.begin());
    l = l == 0 ? 0 : l - 1;
    if (l < k) l = k;
    if (l > n - 1) l = n - 1;
    while (l > k && !(knots[l] < knots[l + 1])) --l;
    for (std::size_t i = 0; i <= k; ++i) d[i] = coeffs[i + l - k];
    for (std::size_t r = 1; r <= k; ++r)
      for (std::size_t i = k; i >= r; --i) {
        double den = knots[i + 1 + l - r] - knots[i + l - k];
        double alpha = den > 0.0 ? (q - knots[i + l - k]) / den : 0.0;
        d[i] = (1.0 - alpha) * d[i - 1] + alpha * d[i];
        if (i == r) break;
      }
    out[j] = d[k];
  }
  return out;
}

// ===================================================================== smoothing spline and RBF

namespace detail::interp {
// Reinsch smoothing: fitted values g minimising sum (y-g)^2 + lam * integral g''^2 (natural cubic spline through g).
inline bool smoothing_fit(Span x, Span y, double lam, std::vector<double>& g) {
  const std::size_t n = x.size();
  if (n < 2 || y.size() != n || !increasing(x) || !finite_all(y) || !(lam >= 0.0) || !is_finite(lam)) return false;
  g.assign(y.begin(), y.end());
  if (n == 2) return true;
  const std::size_t m = n - 2;
  std::vector<double> h(n - 1);
  for (std::size_t i = 0; i + 1 < n; ++i) h[i] = x[i + 1] - x[i];
  // band storage of A = R + lam Q^T Q (half bandwidth 2)
  std::vector<double> band(m * 3, 0.0), rhs(m);
  auto A = [&](std::size_t i, std::size_t j) -> double& { return band[i * 3 + (i - j)]; };
  for (std::size_t j = 0; j < m; ++j) {
    double q0 = 1.0 / h[j], q1 = -1.0 / h[j] - 1.0 / h[j + 1], q2 = 1.0 / h[j + 1];
    A(j, j) = (h[j] + h[j + 1]) / 3.0 + lam * (q0 * q0 + q1 * q1 + q2 * q2);
    rhs[j] = q0 * y[j] + q1 * y[j + 1] + q2 * y[j + 2];
    if (j + 1 < m) {
      double r0 = 1.0 / h[j + 1], r1 = -1.0 / h[j + 1] - 1.0 / h[j + 2];
      A(j + 1, j) = h[j + 1] / 6.0 + lam * (q1 * r0 + q2 * r1);
    }
    if (j + 2 < m) {
      double r0 = 1.0 / h[j + 2];
      A(j + 2, j) = lam * (q2 * r0);
    }
  }
  if (!solve_band_spd(band, rhs, m, 2)) return false;
  for (std::size_t j = 0; j < m; ++j) {
    double q0 = 1.0 / h[j], q1 = -1.0 / h[j] - 1.0 / h[j + 1], q2 = 1.0 / h[j + 1];
    g[j] -= lam * q0 * rhs[j];
    g[j + 1] -= lam * q1 * rhs[j];
    g[j + 2] -= lam * q2 * rhs[j];
  }
  return true;
}
inline double rbf_kernel(int kernel, double r, double eps) {
  double e = eps * r;
  switch (kernel) {
    case 0: return std::exp(-e * e);
    case 1: return std::sqrt(1.0 + e * e);
    case 2: return 1.0 / std::sqrt(1.0 + e * e);
    case 3: return e == 0.0 ? 0.0 : e * e * std::log(e);
    case 4: return e;
    case 5: return e * e * e;
    default: return NaN;
  }
}
}  // namespace detail::interp

inline Vec smoothing_spline_fit(Span x, Span y, double lam) {
  std::vector<double> g;
  if (!detail::interp::smoothing_fit(x, y, lam, g)) return Vec(x.size(), NaN);
  return g;
}

inline Vec smoothing_spline(Span x, Span y, double lam, Span xq, std::int64_t extrap) {
  using namespace detail::interp;
  std::vector<double> g;
  if (!smoothing_fit(x, y, lam, g)) return Vec(xq.size(), NaN);
  return spline_natural(x, g, xq, extrap);
}

// kernel: 0 gaussian, 1 multiquadric, 2 inverse multiquadric, 3 thin plate, 4 linear, 5 cubic. A polynomial tail is added as in
// scipy.interpolate.RBFInterpolator defaults: degree 1 (a + b x) for thin plate and cubic, degree 0 (constant) for the others.
inline Vec rbf_interp_1d(Span x, Span y, Span xq, std::int64_t kernel, double epsilon, std::int64_t extrap) {
  using namespace detail::interp;
  Vec out(xq.size(), NaN);
  const std::size_t n = x.size();
  if (n == 0 || y.size() != n || kernel < 0 || kernel > 5 || !(epsilon > 0.0) || !is_finite(epsilon) || !distinct_finite(x) || !finite_all(y) || n > 4000) return out;
  const int kern = static_cast<int>(kernel);
  const int deg = (kern == 3 || kern == 5) ? 1 : 0;
  const std::size_t p = static_cast<std::size_t>(deg + 1), N = n + p;
  std::vector<double> A(N * N, 0.0), b(N, 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    for (std::size_t j = 0; j < n; ++j) A[i * N + j] = rbf_kernel(kern, std::fabs(x[i] - x[j]), epsilon);
    if (p >= 1) { A[i * N + n] = 1.0; A[n * N + i] = 1.0; }
    if (p >= 2) { A[i * N + n + 1] = x[i]; A[(n + 1) * N + i] = x[i]; }
    b[i] = y[i];
  }
  if (!solve_dense(A, b, N)) return out;
  auto mm = std::minmax_element(x.begin(), x.end());
  for (std::size_t k = 0; k < xq.size(); ++k) {
    double q = xq[k];
    if (!prep_query(q, *mm.first, *mm.second, extrap)) continue;
    double v = 0.0;
    for (std::size_t j = 0; j < n; ++j) v += b[j] * rbf_kernel(kern, std::fabs(q - x[j]), epsilon);
    if (p >= 1) v += b[n];
    if (p >= 2) v += b[n + 1] * q;
    out[k] = v;
  }
  return out;
}

// ===================================================================== NaN filling

// Fill NaN gaps in y by linear interpolation between the nearest valid neighbours. Positions are x (strictly increasing).
// edge: 0 leaves leading/trailing NaN, 1 repeats the nearest valid value.
inline Vec fill_nan_interp(Span x, Span y, std::int64_t edge) {
  using namespace detail::interp;
  const std::size_t n = y.size();
  Vec out(y.begin(), y.end());
  if (x.size() != n || !increasing(x) || (edge != 0 && edge != 1)) return Vec(n, NaN);
  std::ptrdiff_t prev = -1;
  for (std::size_t i = 0; i < n; ++i) {
    if (is_nan(y[i])) continue;
    if (prev < 0) {
      if (edge == 1)
        for (std::size_t j = 0; j < i; ++j) out[j] = y[i];
    } else if (static_cast<std::size_t>(prev) + 1 < i) {
      auto p = static_cast<std::size_t>(prev);
      for (std::size_t j = p + 1; j < i; ++j) {
        double t = (x[j] - x[p]) / (x[i] - x[p]);
        out[j] = y[p] * (1.0 - t) + y[i] * t;
      }
    }
    prev = static_cast<std::ptrdiff_t>(i);
  }
  if (prev >= 0 && edge == 1)
    for (std::size_t j = static_cast<std::size_t>(prev) + 1; j < n; ++j) out[j] = y[static_cast<std::size_t>(prev)];
  return out;
}

inline Vec fill_nan_linear(Span y, std::int64_t edge) {
  Vec x(y.size());
  for (std::size_t i = 0; i < x.size(); ++i) x[i] = static_cast<double>(i);
  if (y.empty()) return {};
  return fill_nan_interp(x, y, edge);
}

// ===================================================================== single-query helpers

inline double interp_linear_at(Span x, Span y, double q, std::int64_t extrap) {
  const double a[1] = {q};
  return interp_linear(x, y, Span(a, 1), extrap)[0];
}
// bc: 0 natural, 1 not-a-knot, 2 periodic
inline double spline_at(Span x, Span y, double q, std::int64_t bc, std::int64_t extrap) {
  using namespace detail::interp;
  if (bc < 0 || bc > 2) return NaN;
  CubicPP pp = spline_pp(x, y, bc);
  return pp.ok ? pp.eval(q, extrap, 0, bc == 2) : NaN;
}
inline double pchip_at(Span x, Span y, double q, std::int64_t extrap) {
  const double a[1] = {q};
  return pchip(x, y, Span(a, 1), extrap)[0];
}

// ===================================================================== scalar helpers (lerp, remap, smoothstep live in elementary.hpp)

inline double cosine_interp(double a, double b, double t) {
  const double pi = 3.14159265358979323846;
  double w = 0.5 * (1.0 - std::cos(pi * t));
  return a * (1.0 - w) + b * w;
}
inline double catmull_rom_scalar(double y0, double y1, double y2, double y3, double t) {
  double t2 = t * t, t3 = t2 * t;
  return 0.5 * (2.0 * y1 + (y2 - y0) * t + (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3) * t2 + (3.0 * y1 - y0 - 3.0 * y2 + y3) * t3);
}
inline double hermite_scalar(double p0, double m0, double p1, double m1, double t) {
  return detail::interp::hermite_pt(p0, m0, p1, m1, 1.0, t);
}
inline double bilinear_scalar(double q00, double q10, double q01, double q11, double tx, double ty) {
  return (q00 * (1.0 - tx) + q10 * tx) * (1.0 - ty) + (q01 * (1.0 - tx) + q11 * tx) * ty;
}

}  // namespace scrub::math
