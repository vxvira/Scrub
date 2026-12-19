// Numerical optimization, linear programming and discrete optimization (dynamic programming, graphs).
//
// ---------------------------------------------------------------------------------------------------------------
// Callable template API (not catalogued; a future compiler feature binds `define`d functions to these)
//   Scalar objective:  double f(double x).            Vector objective:  double f(const std::vector<double>& x).
//   Gradient:          void g(const std::vector<double>& x, std::vector<double>& grad)   (grad pre-sized to x.size())
//   Results:  ScalarMin {x, fx, iterations, converged}  and  MinResult {x, fx, iterations, evaluations, converged}.
//   1-D:      golden_section_min, brent_minimize, ternary_search_min, parabolic_search_min   (f, a, b[, tol, maxit])
//             bisect_monotone(f, target, lo, hi, tol, maxit) -> x with f(x) = target for monotone f (NaN if not bracketed)
//   Line search:  armijo_backtracking(f, x, fx, grad, dir, alpha0, c1, rho, maxit)
//                 wolfe_line_search(f, g, x, dir, alpha0, c1, c2, maxit)        (strong Wolfe, Nocedal-Wright 3.5/3.6)
//   Gradient based (f, g, x0, ...):  gradient_descent, momentum_descent, nesterov_descent, adam_minimize, newton_minimize,
//             bfgs_minimize, lbfgs_minimize, cg_minimize
//   Derivative free (f, x0, ...):    nelder_mead_minimize, powell_minimize, coordinate_descent_minimize
//   Global (f, lo, hi, seed, ...):   anneal_minimize, differential_evolution_minimize, particle_swarm_minimize,
//             random_search_minimize, grid_search_minimize
//   All stochastic routines use a private deterministic xoshiro256** generator: same seed, same result.
//   Invalid input (empty vector, size mismatch, lo >= hi, non-finite start) returns MinResult with x all NaN, fx NaN.
// ---------------------------------------------------------------------------------------------------------------
#pragma once
#include "../core.hpp"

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

struct ScalarMin {
  double x = NaN, fx = NaN;
  std::int64_t iterations = 0;
  bool converged = false;
};

struct MinResult {
  std::vector<double> x;
  double fx = NaN;
  std::int64_t iterations = 0, evaluations = 0;
  bool converged = false;
};

namespace detail::opt {

using V = std::vector<double>;
inline constexpr double kPi = 3.14159265358979323846;

inline bool fin(double x) { return x - x == 0.0; }
inline bool all_finite(const V& v) {
  for (double x : v)
    if (!fin(x)) return false;
  return true;
}
inline double dot(const V& a, const V& b) {
  double s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += a[i] * b[i];
  return s;
}
inline double norm2(const V& a) { return std::sqrt(dot(a, a)); }
inline double norm_inf(const V& a) {
  double m = 0.0;
  for (double x : a) m = std::max(m, std::fabs(x));
  return m;
}
inline MinResult bad(std::size_t n) {
  MinResult r;
  r.x.assign(n, NaN);
  return r;
}

// xoshiro256** seeded through splitmix64.
struct Rng {
  std::uint64_t s[4];
  explicit Rng(std::uint64_t seed) {
    for (auto& w : s) {
      seed += 0x9E3779B97F4A7C15ULL;
      std::uint64_t z = seed;
      z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
      z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
      w = z ^ (z >> 31);
    }
  }
  static std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
  std::uint64_t next() {
    const std::uint64_t r = rotl(s[1] * 5, 7) * 9, t = s[1] << 17;
    s[2] ^= s[0], s[3] ^= s[1], s[1] ^= s[2], s[0] ^= s[3], s[2] ^= t, s[3] = rotl(s[3], 45);
    return r;
  }
  double uniform() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
  std::size_t index(std::size_t n) { return static_cast<std::size_t>(uniform() * static_cast<double>(n)) % n; }
  double normal() {
    const double u1 = std::max(uniform(), 1e-300), u2 = uniform();
    return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * u2);
  }
};

// Cholesky solve of a symmetric positive definite system (a is n*n row-major, destroyed). false if not SPD.
inline bool chol_solve(V a, V b, std::size_t n, V& x) {
  for (std::size_t j = 0; j < n; ++j) {
    double d = a[j * n + j];
    for (std::size_t k = 0; k < j; ++k) d -= a[j * n + k] * a[j * n + k];
    if (!(d > 0.0) || !fin(d)) return false;
    d = std::sqrt(d);
    a[j * n + j] = d;
    for (std::size_t i = j + 1; i < n; ++i) {
      double s = a[i * n + j];
      for (std::size_t k = 0; k < j; ++k) s -= a[i * n + k] * a[j * n + k];
      a[i * n + j] = s / d;
    }
  }
  for (std::size_t i = 0; i < n; ++i) {
    double s = b[i];
    for (std::size_t k = 0; k < i; ++k) s -= a[i * n + k] * b[k];
    b[i] = s / a[i * n + i];
  }
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    for (std::size_t k = i + 1; k < n; ++k) s -= a[k * n + i] * b[k];
    b[i] = s / a[i * n + i];
  }
  x = std::move(b);
  return true;
}

// Gaussian elimination with partial pivoting (a destroyed). false if singular.
inline bool gauss_solve(V a, V b, std::size_t n, V& x) {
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
      const double m = a[r * n + c] / a[c * n + c];
      for (std::size_t j = c; j < n; ++j) a[r * n + j] -= m * a[c * n + j];
      b[r] -= m * b[c];
    }
  }
  for (std::size_t i = n; i-- > 0;) {
    double s = b[i];
    for (std::size_t j = i + 1; j < n; ++j) s -= a[i * n + j] * b[j];
    b[i] = s / a[i * n + i];
  }
  x = std::move(b);
  return true;
}

// Central-difference gradient.
template <class F>
void fd_grad(F& f, const V& x, V& g) {
  V xp = x;
  for (std::size_t i = 0; i < x.size(); ++i) {
    const double h = 6.0554544523933395e-6 * std::max(1.0, std::fabs(x[i]));
    xp[i] = x[i] + h;
    const double fp = f(xp);
    xp[i] = x[i] - h;
    const double fm = f(xp);
    xp[i] = x[i];
    g[i] = (fp - fm) / (2.0 * h);
  }
}

// Brent's method on [a, b] for a unimodal phi; returns the abscissa, fx via reference.
template <class F>
double brent_core(F&& phi, double a, double b, double tol, int maxit, double& fx_out, std::int64_t& iters, bool& converged) {
  const double c = 0.3819660112501051;
  double v = a + c * (b - a), w = v, x = v, d = 0.0, e = 0.0;
  double fx = phi(x), fv = fx, fw = fx;
  converged = false;
  iters = 0;
  for (int it = 0; it < maxit; ++it) {
    iters = it + 1;
    const double xm = 0.5 * (a + b), tol1 = 1.4901161193847656e-8 * std::fabs(x) + tol / 3.0, tol2 = 2.0 * tol1;
    if (std::fabs(x - xm) <= tol2 - 0.5 * (b - a)) {
      converged = true;
      break;
    }
    bool golden = true;
    if (std::fabs(e) > tol1) {
      double r = (x - w) * (fx - fv), q = (x - v) * (fx - fw), p = (x - v) * q - (x - w) * r;
      q = 2.0 * (q - r);
      if (q > 0.0) p = -p;
      q = std::fabs(q);
      const double etemp = e;
      e = d;
      if (!(std::fabs(p) >= std::fabs(0.5 * q * etemp) || p <= q * (a - x) || p >= q * (b - x))) {
        d = p / q;
        const double u = x + d;
        if (u - a < tol2 || b - u < tol2) d = xm - x >= 0.0 ? tol1 : -tol1;
        golden = false;
      }
    }
    if (golden) {
      e = x >= xm ? a - x : b - x;
      d = c * e;
    }
    const double u = std::fabs(d) >= tol1 ? x + d : x + (d >= 0.0 ? tol1 : -tol1);
    const double fu = phi(u);
    if (fu <= fx) {
      if (u >= x) a = x; else b = x;
      v = w, w = x, x = u;
      fv = fw, fw = fx, fx = fu;
    } else {
      if (u < x) a = u; else b = u;
      if (fu <= fw || w == x) {
        v = w, w = u;
        fv = fw, fw = fu;
      } else if (fu <= fv || v == x || v == w) {
        v = u, fv = fu;
      }
    }
  }
  fx_out = fx;
  return x;
}

// Bracket a minimum of phi starting from t = 0 with an initial step; returns false on failure.
template <class F>
bool bracket(F&& phi, double step, double& a, double& b, double& c) {
  const double gold = 1.618033988749895;
  a = 0.0;
  b = step;
  double fa = phi(a), fb = phi(b);
  if (fb > fa) {
    std::swap(a, b);
    std::swap(fa, fb);
  }
  c = b + gold * (b - a);
  double fc = phi(c);
  for (int i = 0; i < 60 && fb > fc; ++i) {
    a = b, fa = fb;
    b = c, fb = fc;
    c = b + gold * (b - a);
    if (!fin(c)) return false;
    fc = phi(c);
  }
  return fin(fa) && fin(fb) && fin(fc) && fb <= fc;
}

// Minimize f(x + t d) over t; returns the step t and fx.
template <class F>
double line_min(F& f, const V& x, const V& d, double& fx_out, double step0 = 1.0) {
  V xt(x.size());
  auto phi = [&](double t) {
    for (std::size_t i = 0; i < x.size(); ++i) xt[i] = x[i] + t * d[i];
    return f(xt);
  };
  double a, b, c, fx;
  if (!bracket(phi, step0, a, b, c)) {
    fx_out = phi(0.0);
    return 0.0;
  }
  std::int64_t it;
  bool conv;
  const double t = brent_core(phi, std::min(a, c), std::max(a, c), 1e-12, 200, fx, it, conv);
  fx_out = fx;
  return t;
}

}  // namespace detail::opt

// ---------------------------------------------------------------------------------------------------------------
// One-dimensional minimisation
// ---------------------------------------------------------------------------------------------------------------
template <class F>
ScalarMin golden_section_min(F&& f, double a, double b, double tol = 1e-10, std::int64_t maxit = 500) {
  ScalarMin r;
  if (!detail::opt::fin(a) || !detail::opt::fin(b) || !(a < b) || !(tol > 0.0)) return r;
  const double gr = 0.6180339887498949;
  double c = b - gr * (b - a), d = a + gr * (b - a), fc = f(c), fd = f(d);
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it + 1;
    if (std::fabs(b - a) <= tol) {
      r.converged = true;
      break;
    }
    if (fc < fd) {
      b = d, d = c, fd = fc;
      c = b - gr * (b - a), fc = f(c);
    } else {
      a = c, c = d, fc = fd;
      d = a + gr * (b - a), fd = f(d);
    }
  }
  r.x = fc < fd ? c : d;
  r.fx = fc < fd ? fc : fd;
  return r;
}

template <class F>
ScalarMin brent_minimize(F&& f, double a, double b, double tol = 1e-10, std::int64_t maxit = 500) {
  ScalarMin r;
  if (!detail::opt::fin(a) || !detail::opt::fin(b) || !(a < b) || !(tol > 0.0)) return r;
  double fx;
  r.x = detail::opt::brent_core(f, a, b, tol, static_cast<int>(maxit), fx, r.iterations, r.converged);
  r.fx = fx;
  return r;
}

template <class F>
ScalarMin ternary_search_min(F&& f, double a, double b, double tol = 1e-10, std::int64_t maxit = 500) {
  ScalarMin r;
  if (!detail::opt::fin(a) || !detail::opt::fin(b) || !(a < b) || !(tol > 0.0)) return r;
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it + 1;
    if (b - a <= tol) {
      r.converged = true;
      break;
    }
    const double m1 = a + (b - a) / 3.0, m2 = b - (b - a) / 3.0;
    if (f(m1) < f(m2)) b = m2; else a = m1;
  }
  r.x = 0.5 * (a + b);
  r.fx = f(r.x);
  return r;
}

// Successive parabolic interpolation through three starting abscissae (no bracketing guarantee).
template <class F>
ScalarMin parabolic_search_min(F&& f, double x0, double x1, double x2, double tol = 1e-10, std::int64_t maxit = 200) {
  ScalarMin r;
  double f0 = f(x0), f1 = f(x1), f2 = f(x2);
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it + 1;
    const double num = (x1 - x0) * (x1 - x0) * (f1 - f2) - (x1 - x2) * (x1 - x2) * (f1 - f0);
    const double den = (x1 - x0) * (f1 - f2) - (x1 - x2) * (f1 - f0);
    if (den == 0.0 || !detail::opt::fin(num / den)) break;
    const double xn = x1 - 0.5 * num / den;
    const double fnew = f(xn);
    if (std::fabs(xn - x1) <= tol * (1.0 + std::fabs(xn))) {
      r.x = xn, r.fx = fnew, r.converged = true;
      return r;
    }
    // keep the three best points
    x0 = x1, f0 = f1, x1 = x2, f1 = f2;
    x2 = xn, f2 = fnew;
    if (!detail::opt::fin(fnew)) return r;
  }
  r.x = x2, r.fx = f2;
  return r;
}

// x such that f(x) = target for monotone f on [lo, hi] (increasing or decreasing); NaN when not bracketed.
template <class F>
double bisect_monotone(F&& f, double target, double lo, double hi, double tol = 1e-12, std::int64_t maxit = 200) {
  if (!detail::opt::fin(lo) || !detail::opt::fin(hi) || !(lo < hi) || !detail::opt::fin(target)) return NaN;
  const double flo = f(lo) - target, fhi = f(hi) - target;
  if (flo == 0.0) return lo;
  if (fhi == 0.0) return hi;
  if (!((flo < 0.0) != (fhi < 0.0))) return NaN;
  const bool inc = flo < 0.0;
  for (std::int64_t it = 0; it < maxit && hi - lo > tol * std::max(1.0, std::fabs(lo)); ++it) {
    const double mid = 0.5 * (lo + hi), fm = f(mid) - target;
    if (fm == 0.0) return mid;
    if ((fm < 0.0) == inc) lo = mid; else hi = mid;
  }
  return 0.5 * (lo + hi);
}

// ---------------------------------------------------------------------------------------------------------------
// Line searches
// ---------------------------------------------------------------------------------------------------------------
// Backtracking until f(x + a d) <= f(x) + c1 a g.d. Returns the step, NaN if d is not a descent direction or no step found.
template <class F>
double armijo_backtracking(F&& f, const std::vector<double>& x, double fx, const std::vector<double>& grad, const std::vector<double>& dir,
                           double alpha0 = 1.0, double c1 = 1e-4, double rho = 0.5, std::int64_t maxit = 60) {
  if (x.size() != grad.size() || x.size() != dir.size() || x.empty()) return NaN;
  const double slope = detail::opt::dot(grad, dir);
  if (!(slope < 0.0) || !(alpha0 > 0.0) || !(rho > 0.0 && rho < 1.0)) return NaN;
  std::vector<double> xt(x.size());
  double a = alpha0;
  for (std::int64_t i = 0; i < maxit; ++i) {
    for (std::size_t k = 0; k < x.size(); ++k) xt[k] = x[k] + a * dir[k];
    const double ft = f(xt);
    if (ft <= fx + c1 * a * slope) return a;
    a *= rho;
  }
  return NaN;
}

// Strong Wolfe line search (Nocedal & Wright Alg. 3.5 with zoom 3.6). Returns the step or NaN.
template <class F, class G>
double wolfe_line_search(F&& f, G&& g, const std::vector<double>& x, const std::vector<double>& dir, double alpha0 = 1.0, double c1 = 1e-4,
                         double c2 = 0.9, std::int64_t maxit = 40) {
  using namespace detail::opt;
  const std::size_t n = x.size();
  if (n == 0 || dir.size() != n || !(alpha0 > 0.0) || !(0.0 < c1 && c1 < c2 && c2 < 1.0)) return NaN;
  V xt(n), gt(n, 0.0);
  auto phi = [&](double a) {
    for (std::size_t i = 0; i < n; ++i) xt[i] = x[i] + a * dir[i];
    return f(xt);
  };
  auto dphi = [&](double a) {
    for (std::size_t i = 0; i < n; ++i) xt[i] = x[i] + a * dir[i];
    g(xt, gt);
    return dot(gt, dir);
  };
  const double f0 = phi(0.0), s0 = dphi(0.0);
  if (!(s0 < 0.0) || !fin(f0)) return NaN;
  auto zoom = [&](double lo, double flo, double slo, double hi, double fhi) -> double {
    for (int j = 0; j < 50; ++j) {
      const double dd = hi - lo;
      double a = NaN;
      const double den = fhi - flo - slo * dd;
      if (den != 0.0) a = lo - 0.5 * slo * dd * dd / den;
      const double mn = std::min(lo, hi), mx = std::max(lo, hi), w = mx - mn;
      if (!fin(a) || a <= mn + 0.1 * w || a >= mx - 0.1 * w) a = 0.5 * (lo + hi);
      const double fa = phi(a);
      if (!fin(fa) || fa > f0 + c1 * a * s0 || fa >= flo) {
        hi = a, fhi = fa;
        if (!fin(fa)) fhi = std::numeric_limits<double>::max();
      } else {
        const double sa = dphi(a);
        if (std::fabs(sa) <= -c2 * s0) return a;
        if (sa * (hi - lo) >= 0.0) hi = lo, fhi = flo;
        lo = a, flo = fa, slo = sa;
      }
      if (std::fabs(hi - lo) < 1e-16 * std::max(1.0, std::fabs(lo))) return lo > 0.0 ? lo : NaN;
    }
    return lo > 0.0 ? lo : NaN;
  };
  double aprev = 0.0, fprev = f0, sprev = s0, a = alpha0;
  for (std::int64_t i = 1; i <= maxit; ++i) {
    const double fa = phi(a);
    if (!fin(fa)) {
      a = 0.5 * (aprev + a);
      continue;
    }
    if (fa > f0 + c1 * a * s0 || (i > 1 && fa >= fprev)) return zoom(aprev, fprev, sprev, a, fa);
    const double sa = dphi(a);
    if (std::fabs(sa) <= -c2 * s0) return a;
    if (sa >= 0.0) return zoom(a, fa, sa, aprev, fprev);
    aprev = a, fprev = fa, sprev = sa;
    a *= 2.0;
    if (a > 1e20) break;
  }
  return aprev > 0.0 ? aprev : NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Gradient based multivariate minimisers. Convergence: max|grad| <= tol.
// ---------------------------------------------------------------------------------------------------------------
template <class F, class G>
MinResult gradient_descent(F&& f, G&& g, const std::vector<double>& x0, double tol = 1e-8, std::int64_t maxit = 10000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), d(n);
  double fx = f(x);
  g(x, gr);
  r.evaluations = 2;
  double alpha = 1.0;
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    for (std::size_t i = 0; i < n; ++i) d[i] = -gr[i];
    const double a = armijo_backtracking(f, x, fx, gr, d, std::min(1e3, alpha * 2.0));
    if (!fin(a)) break;
    alpha = a;
    for (std::size_t i = 0; i < n; ++i) x[i] += a * d[i];
    fx = f(x);
    g(x, gr);
    r.evaluations += 3;
  }
  r.x = x, r.fx = fx;
  return r;
}

template <class F, class G>
MinResult momentum_descent(F&& f, G&& g, const std::vector<double>& x0, double lr, double beta = 0.9, double tol = 1e-8, std::int64_t maxit = 10000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(lr > 0.0) || !(beta >= 0.0 && beta < 1.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), vel(n, 0.0);
  for (std::int64_t it = 0; it < maxit; ++it) {
    g(x, gr);
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    for (std::size_t i = 0; i < n; ++i) vel[i] = beta * vel[i] - lr * gr[i], x[i] += vel[i];
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

template <class F, class G>
MinResult nesterov_descent(F&& f, G&& g, const std::vector<double>& x0, double lr, double beta = 0.9, double tol = 1e-8, std::int64_t maxit = 10000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(lr > 0.0) || !(beta >= 0.0 && beta < 1.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), vel(n, 0.0), look(n);
  for (std::int64_t it = 0; it < maxit; ++it) {
    for (std::size_t i = 0; i < n; ++i) look[i] = x[i] + beta * vel[i];
    g(look, gr);
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      x = look;
      r.converged = true;
      break;
    }
    for (std::size_t i = 0; i < n; ++i) vel[i] = beta * vel[i] - lr * gr[i], x[i] += vel[i];
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

template <class F, class G>
MinResult adam_minimize(F&& f, G&& g, const std::vector<double>& x0, double lr = 1e-3, double b1 = 0.9, double b2 = 0.999, double eps = 1e-8,
                        double tol = 1e-8, std::int64_t maxit = 20000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(lr > 0.0) || !(b1 >= 0.0 && b1 < 1.0) || !(b2 >= 0.0 && b2 < 1.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), m(n, 0.0), v(n, 0.0);
  double b1t = 1.0, b2t = 1.0;
  for (std::int64_t it = 0; it < maxit; ++it) {
    g(x, gr);
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    b1t *= b1, b2t *= b2;
    for (std::size_t i = 0; i < n; ++i) {
      m[i] = b1 * m[i] + (1.0 - b1) * gr[i];
      v[i] = b2 * v[i] + (1.0 - b2) * gr[i] * gr[i];
      x[i] -= lr * (m[i] / (1.0 - b1t)) / (std::sqrt(v[i] / (1.0 - b2t)) + eps);
    }
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

// Newton's method with a finite-difference Hessian built from the gradient, Levenberg-style damping when not positive definite.
template <class F, class G>
MinResult newton_minimize(F&& f, G&& g, const std::vector<double>& x0, double tol = 1e-9, std::int64_t maxit = 200) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), gp(n, 0.0), gm(n, 0.0), p(n), xp(n);
  V hess(n * n);
  double fx = f(x);
  for (std::int64_t it = 0; it < maxit; ++it) {
    g(x, gr);
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    xp = x;
    for (std::size_t j = 0; j < n; ++j) {
      const double h = 6.0554544523933395e-6 * std::max(1.0, std::fabs(x[j]));
      xp[j] = x[j] + h;
      g(xp, gp);
      xp[j] = x[j] - h;
      g(xp, gm);
      xp[j] = x[j];
      for (std::size_t i = 0; i < n; ++i) hess[i * n + j] = (gp[i] - gm[i]) / (2.0 * h);
    }
    for (std::size_t i = 0; i < n; ++i)
      for (std::size_t j = i + 1; j < n; ++j) hess[i * n + j] = hess[j * n + i] = 0.5 * (hess[i * n + j] + hess[j * n + i]);
    V neg(n);
    for (std::size_t i = 0; i < n; ++i) neg[i] = -gr[i];
    double mu = 0.0, dmax = 1e-12;
    for (std::size_t i = 0; i < n; ++i) dmax = std::max(dmax, std::fabs(hess[i * n + i]));
    bool solved = false;
    for (int tries = 0; tries < 40 && !solved; ++tries) {
      V h2 = hess;
      for (std::size_t i = 0; i < n; ++i) h2[i * n + i] += mu;
      solved = chol_solve(h2, neg, n, p);
      if (!solved) mu = mu == 0.0 ? 1e-6 * dmax : mu * 10.0;
    }
    if (!solved) {
      p = neg;
    }
    double a = armijo_backtracking(f, x, fx, gr, p, 1.0);
    if (!fin(a)) {
      p = neg;
      a = armijo_backtracking(f, x, fx, gr, p, 1.0);
      if (!fin(a)) break;
    }
    for (std::size_t i = 0; i < n; ++i) x[i] += a * p[i];
    fx = f(x);
  }
  r.x = x, r.fx = fx;
  return r;
}

template <class F, class G>
MinResult bfgs_minimize(F&& f, G&& g, const std::vector<double>& x0, double tol = 1e-8, std::int64_t maxit = 1000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0)) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), gn(n, 0.0), p(n), s(n), y(n), hy(n);
  V h(n * n, 0.0);
  auto reset = [&] {
    std::fill(h.begin(), h.end(), 0.0);
    for (std::size_t i = 0; i < n; ++i) h[i * n + i] = 1.0;
  };
  reset();
  g(x, gr);
  bool first = true;
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    for (std::size_t i = 0; i < n; ++i) {
      double acc = 0.0;
      for (std::size_t j = 0; j < n; ++j) acc += h[i * n + j] * gr[j];
      p[i] = -acc;
    }
    if (!(dot(p, gr) < 0.0)) {
      reset(), first = true;
      for (std::size_t i = 0; i < n; ++i) p[i] = -gr[i];
    }
    double a = wolfe_line_search(f, g, x, p, first ? std::min(1.0, 1.0 / std::max(norm2(gr), 1e-300)) : 1.0, 1e-4, 0.9);
    if (!fin(a) || a <= 0.0) {
      reset(), first = true;
      for (std::size_t i = 0; i < n; ++i) p[i] = -gr[i];
      a = wolfe_line_search(f, g, x, p, std::min(1.0, 1.0 / std::max(norm2(gr), 1e-300)), 1e-4, 0.9);
      if (!fin(a) || a <= 0.0) break;
    }
    for (std::size_t i = 0; i < n; ++i) s[i] = a * p[i], x[i] += s[i];
    g(x, gn);
    for (std::size_t i = 0; i < n; ++i) y[i] = gn[i] - gr[i];
    gr = gn;
    const double sy = dot(s, y);
    if (sy > 1e-10 * norm2(s) * norm2(y)) {
      if (first) {
        const double sc = sy / dot(y, y);
        for (std::size_t i = 0; i < n; ++i) h[i * n + i] = sc;
        first = false;
      }
      double yhy = 0.0;
      for (std::size_t i = 0; i < n; ++i) {
        double acc = 0.0;
        for (std::size_t j = 0; j < n; ++j) acc += h[i * n + j] * y[j];
        hy[i] = acc;
        yhy += y[i] * acc;
      }
      const double c1 = (1.0 + yhy / sy) / sy;
      for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = 0; j < n; ++j) h[i * n + j] += c1 * s[i] * s[j] - (hy[i] * s[j] + s[i] * hy[j]) / sy;
    }
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

template <class F, class G>
MinResult lbfgs_minimize(F&& f, G&& g, const std::vector<double>& x0, std::int64_t m = 10, double tol = 1e-8, std::int64_t maxit = 1000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0) || m < 1 || m > 100) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), gn(n, 0.0), q(n), p(n);
  std::vector<V> S, Y;
  std::vector<double> rho;
  g(x, gr);
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    q = gr;
    const std::size_t k = S.size();
    std::vector<double> alpha(k);
    for (std::size_t i = k; i-- > 0;) {
      alpha[i] = rho[i] * dot(S[i], q);
      for (std::size_t j = 0; j < n; ++j) q[j] -= alpha[i] * Y[i][j];
    }
    double gamma = 1.0;
    if (k > 0) gamma = dot(S[k - 1], Y[k - 1]) / dot(Y[k - 1], Y[k - 1]);
    for (std::size_t j = 0; j < n; ++j) q[j] *= gamma;
    for (std::size_t i = 0; i < k; ++i) {
      const double b = rho[i] * dot(Y[i], q);
      for (std::size_t j = 0; j < n; ++j) q[j] += S[i][j] * (alpha[i] - b);
    }
    for (std::size_t j = 0; j < n; ++j) p[j] = -q[j];
    if (!(dot(p, gr) < 0.0)) {
      S.clear(), Y.clear(), rho.clear();
      for (std::size_t j = 0; j < n; ++j) p[j] = -gr[j];
    }
    const double a0 = S.empty() ? std::min(1.0, 1.0 / std::max(norm2(gr), 1e-300)) : 1.0;
    const double a = wolfe_line_search(f, g, x, p, a0, 1e-4, 0.9);
    if (!fin(a) || a <= 0.0) {
      if (S.empty()) break;
      S.clear(), Y.clear(), rho.clear();
      continue;
    }
    V s(n), y(n);
    for (std::size_t j = 0; j < n; ++j) s[j] = a * p[j], x[j] += s[j];
    g(x, gn);
    for (std::size_t j = 0; j < n; ++j) y[j] = gn[j] - gr[j];
    gr = gn;
    const double sy = dot(s, y);
    if (sy > 1e-10 * norm2(s) * norm2(y)) {
      if (static_cast<std::int64_t>(S.size()) == m) S.erase(S.begin()), Y.erase(Y.begin()), rho.erase(rho.begin());
      S.push_back(s), Y.push_back(y), rho.push_back(1.0 / sy);
    }
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

// Nonlinear conjugate gradient; variant 0 = Polak-Ribiere+, 1 = Fletcher-Reeves, 2 = Hestenes-Stiefel+.
template <class F, class G>
MinResult cg_minimize(F&& f, G&& g, const std::vector<double>& x0, int variant = 0, double tol = 1e-8, std::int64_t maxit = 2000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0) || variant < 0 || variant > 2) return bad(n);
  MinResult r;
  V x = x0, gr(n, 0.0), gn(n, 0.0), d(n), diff(n);
  g(x, gr);
  for (std::size_t i = 0; i < n; ++i) d[i] = -gr[i];
  std::int64_t since_restart = 0;
  for (std::int64_t it = 0; it < maxit; ++it) {
    r.iterations = it;
    if (norm_inf(gr) <= tol) {
      r.converged = true;
      break;
    }
    if (!(dot(d, gr) < 0.0)) {
      for (std::size_t i = 0; i < n; ++i) d[i] = -gr[i];
      since_restart = 0;
    }
    double a = wolfe_line_search(f, g, x, d, since_restart == 0 ? std::min(1.0, 1.0 / std::max(norm2(gr), 1e-300)) : 1.0, 1e-4, variant == 1 ? 0.1 : 0.4);
    if (!fin(a) || a <= 0.0) {
      if (since_restart == 0) break;
      for (std::size_t i = 0; i < n; ++i) d[i] = -gr[i];
      since_restart = 0;
      continue;
    }
    for (std::size_t i = 0; i < n; ++i) x[i] += a * d[i];
    g(x, gn);
    for (std::size_t i = 0; i < n; ++i) diff[i] = gn[i] - gr[i];
    double beta;
    const double gg = dot(gr, gr);
    if (variant == 1) beta = dot(gn, gn) / gg;
    else if (variant == 0) beta = std::max(0.0, dot(gn, diff) / gg);
    else {
      const double den = dot(d, diff);
      beta = den == 0.0 ? 0.0 : std::max(0.0, dot(gn, diff) / den);
    }
    ++since_restart;
    if (since_restart >= static_cast<std::int64_t>(n) * 5) beta = 0.0, since_restart = 0;
    for (std::size_t i = 0; i < n; ++i) d[i] = -gn[i] + beta * d[i];
    gr = gn;
    if (!all_finite(x)) break;
  }
  r.x = x, r.fx = f(x);
  return r;
}

// ---------------------------------------------------------------------------------------------------------------
// Derivative free
// ---------------------------------------------------------------------------------------------------------------
// Nelder-Mead simplex (reflection 1, expansion 2, contraction 1/2, shrink 1/2); converges when both the simplex size and the
// spread of function values fall below xtol / ftol.
template <class F>
MinResult nelder_mead_minimize(F&& f, const std::vector<double>& x0, double xtol = 1e-10, double ftol = 1e-10, std::int64_t maxit = 0) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(xtol > 0.0) || !(ftol > 0.0)) return bad(n);
  if (maxit <= 0) maxit = 400 * static_cast<std::int64_t>(n);
  MinResult r;
  std::vector<V> sim(n + 1, x0);
  for (std::size_t k = 0; k < n; ++k) sim[k + 1][k] = x0[k] != 0.0 ? 1.05 * x0[k] : 0.00025;
  std::vector<double> fs(n + 1);
  for (std::size_t i = 0; i <= n; ++i) fs[i] = f(sim[i]);
  r.evaluations = static_cast<std::int64_t>(n) + 1;
  std::vector<std::size_t> idx(n + 1);
  V xbar(n), xr(n), xe(n), xc(n);
  auto resort = [&] {
    std::iota(idx.begin(), idx.end(), std::size_t{0});
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return fs[a] < fs[b]; });
    std::vector<V> s2(n + 1);
    std::vector<double> f2(n + 1);
    for (std::size_t i = 0; i <= n; ++i) s2[i] = sim[idx[i]], f2[i] = fs[idx[i]];
    sim.swap(s2), fs.swap(f2);
  };
  resort();
  std::int64_t it = 0;
  for (; it < maxit; ++it) {
    double dx = 0.0;
    for (std::size_t i = 1; i <= n; ++i)
      for (std::size_t j = 0; j < n; ++j) dx = std::max(dx, std::fabs(sim[i][j] - sim[0][j]));
    if (dx <= xtol && std::fabs(fs[n] - fs[0]) <= ftol) {
      r.converged = true;
      break;
    }
    for (std::size_t j = 0; j < n; ++j) {
      double s = 0.0;
      for (std::size_t i = 0; i < n; ++i) s += sim[i][j];
      xbar[j] = s / static_cast<double>(n);
    }
    for (std::size_t j = 0; j < n; ++j) xr[j] = 2.0 * xbar[j] - sim[n][j];
    const double fr = f(xr);
    ++r.evaluations;
    bool shrink = false;
    if (fr < fs[0]) {
      for (std::size_t j = 0; j < n; ++j) xe[j] = 3.0 * xbar[j] - 2.0 * sim[n][j];
      const double fe = f(xe);
      ++r.evaluations;
      if (fe < fr) sim[n] = xe, fs[n] = fe;
      else sim[n] = xr, fs[n] = fr;
    } else if (fr < fs[n - 1]) {
      sim[n] = xr, fs[n] = fr;
    } else if (fr < fs[n]) {
      for (std::size_t j = 0; j < n; ++j) xc[j] = 1.5 * xbar[j] - 0.5 * sim[n][j];
      const double fc = f(xc);
      ++r.evaluations;
      if (fc <= fr) sim[n] = xc, fs[n] = fc;
      else shrink = true;
    } else {
      for (std::size_t j = 0; j < n; ++j) xc[j] = 0.5 * xbar[j] + 0.5 * sim[n][j];
      const double fc = f(xc);
      ++r.evaluations;
      if (fc < fs[n]) sim[n] = xc, fs[n] = fc;
      else shrink = true;
    }
    if (shrink) {
      for (std::size_t i = 1; i <= n; ++i) {
        for (std::size_t j = 0; j < n; ++j) sim[i][j] = sim[0][j] + 0.5 * (sim[i][j] - sim[0][j]);
        fs[i] = f(sim[i]);
        ++r.evaluations;
      }
    }
    resort();
  }
  r.iterations = it;
  r.x = sim[0], r.fx = fs[0];
  return r;
}

// Powell's conjugate direction method with Brent line minimisation.
template <class F>
MinResult powell_minimize(F&& f, const std::vector<double>& x0, double tol = 1e-10, std::int64_t maxit = 200) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(tol > 0.0)) return bad(n);
  MinResult r;
  std::vector<V> dirs(n, V(n, 0.0));
  for (std::size_t i = 0; i < n; ++i) dirs[i][i] = 1.0;
  V x = x0, xs(n), xe(n), dnew(n);
  double fx = f(x);
  std::int64_t it = 0;
  for (; it < maxit; ++it) {
    xs = x;
    const double fs = fx;
    double biggest = 0.0;
    std::size_t big = 0;
    for (std::size_t i = 0; i < n; ++i) {
      const double fprev = fx;
      double fnew;
      const double t = line_min(f, x, dirs[i], fnew, 1.0);
      for (std::size_t j = 0; j < n; ++j) x[j] += t * dirs[i][j];
      fx = fnew;
      if (fprev - fx > biggest) biggest = fprev - fx, big = i;
    }
    if (2.0 * (fs - fx) <= tol * (std::fabs(fs) + std::fabs(fx)) + 1e-300) {
      r.converged = true;
      break;
    }
    for (std::size_t j = 0; j < n; ++j) xe[j] = 2.0 * x[j] - xs[j], dnew[j] = x[j] - xs[j];
    const double fe = f(xe);
    if (fe < fs) {
      const double t1 = 2.0 * (fs - 2.0 * fx + fe) * (fs - fx - biggest) * (fs - fx - biggest) - biggest * (fs - fe) * (fs - fe);
      if (t1 < 0.0) {
        double fnew;
        const double t = line_min(f, x, dnew, fnew, 1.0);
        for (std::size_t j = 0; j < n; ++j) x[j] += t * dnew[j];
        fx = fnew;
        dirs[big] = dirs[n - 1];
        dirs[n - 1] = dnew;
      }
    }
  }
  r.iterations = it;
  r.x = x, r.fx = fx;
  return r;
}

// Compass (pattern) search: probes +-step along each axis, halves the step when no probe improves.
template <class F>
MinResult coordinate_descent_minimize(F&& f, const std::vector<double>& x0, double step0 = 1.0, double tol = 1e-10, std::int64_t maxit = 100000) {
  using namespace detail::opt;
  const std::size_t n = x0.size();
  if (n == 0 || !all_finite(x0) || !(step0 > 0.0) || !(tol > 0.0)) return bad(n);
  MinResult r;
  V x = x0;
  double fx = f(x), step = step0;
  std::int64_t it = 0;
  for (; it < maxit; ++it) {
    bool improved = false;
    for (std::size_t i = 0; i < n; ++i) {
      for (double sgn : {1.0, -1.0}) {
        const double old = x[i];
        x[i] = old + sgn * step;
        const double ft = f(x);
        if (ft < fx) {
          fx = ft, improved = true;
          break;
        }
        x[i] = old;
      }
    }
    if (!improved) {
      step *= 0.5;
      if (step < tol) {
        r.converged = true;
        break;
      }
    }
  }
  r.iterations = it;
  r.x = x, r.fx = fx;
  return r;
}

// ---------------------------------------------------------------------------------------------------------------
// Global / stochastic (box constrained): lo, hi are the bounds of every coordinate
// ---------------------------------------------------------------------------------------------------------------
namespace detail::opt {
inline bool box_ok(const V& lo, const V& hi) {
  if (lo.empty() || lo.size() != hi.size()) return false;
  for (std::size_t i = 0; i < lo.size(); ++i)
    if (!fin(lo[i]) || !fin(hi[i]) || !(lo[i] < hi[i])) return false;
  return true;
}
}  // namespace detail::opt

// Differential evolution (rand/1/bin). popsize <= 0 selects max(10 n, 20). Stops when the population spread of f is <= tol.
template <class F>
MinResult differential_evolution_minimize(F&& f, const std::vector<double>& lo, const std::vector<double>& hi, std::uint64_t seed,
                                          std::int64_t popsize = 0, std::int64_t maxit = 1000, double fscale = 0.7, double crossover = 0.9,
                                          double tol = 1e-12) {
  using namespace detail::opt;
  if (!box_ok(lo, hi) || !(fscale > 0.0) || !(crossover >= 0.0 && crossover <= 1.0)) return bad(lo.size());
  const std::size_t n = lo.size();
  std::size_t np = popsize > 0 ? static_cast<std::size_t>(popsize) : std::max<std::size_t>(10 * n, 20);
  if (np < 4 || np > 1000000) return bad(n);
  Rng rng(seed);
  MinResult r;
  std::vector<V> pop(np, V(n));
  std::vector<double> fit(np);
  for (std::size_t i = 0; i < np; ++i) {
    for (std::size_t j = 0; j < n; ++j) pop[i][j] = lo[j] + rng.uniform() * (hi[j] - lo[j]);
    fit[i] = f(pop[i]);
  }
  r.evaluations = static_cast<std::int64_t>(np);
  V trial(n);
  std::int64_t gen = 0;
  for (; gen < maxit; ++gen) {
    for (std::size_t i = 0; i < np; ++i) {
      std::size_t a, b, c;
      do a = rng.index(np); while (a == i);
      do b = rng.index(np); while (b == i || b == a);
      do c = rng.index(np); while (c == i || c == a || c == b);
      const std::size_t jr = rng.index(n);
      const double fs = fscale * (0.5 + rng.uniform());  // dithered scale factor in [0.5, 1.5] * fscale
      for (std::size_t j = 0; j < n; ++j) {
        if (rng.uniform() < crossover || j == jr) {
          trial[j] = pop[a][j] + fs * (pop[b][j] - pop[c][j]);
          if (trial[j] < lo[j] || trial[j] > hi[j]) trial[j] = lo[j] + rng.uniform() * (hi[j] - lo[j]);
        } else {
          trial[j] = pop[i][j];
        }
      }
      const double ft = f(trial);
      ++r.evaluations;
      if (ft <= fit[i]) pop[i] = trial, fit[i] = ft;
    }
    double fmin = fit[0], fmax = fit[0];
    for (double v : fit) fmin = std::min(fmin, v), fmax = std::max(fmax, v);
    if (fmax - fmin <= tol * (1.0 + std::fabs(fmin))) {
      r.converged = true;
      ++gen;
      break;
    }
  }
  std::size_t best = 0;
  for (std::size_t i = 1; i < np; ++i)
    if (fit[i] < fit[best]) best = i;
  r.iterations = gen;
  r.x = pop[best], r.fx = fit[best];
  return r;
}

// Particle swarm (inertia w, cognitive c1, social c2); positions clamped to the box.
template <class F>
MinResult particle_swarm_minimize(F&& f, const std::vector<double>& lo, const std::vector<double>& hi, std::uint64_t seed, std::int64_t swarm = 0,
                                  std::int64_t maxit = 500, double w = 0.7298, double c1 = 1.49618, double c2 = 1.49618, double tol = 1e-14) {
  using namespace detail::opt;
  if (!box_ok(lo, hi) || !(w >= 0.0) || !(c1 >= 0.0) || !(c2 >= 0.0)) return bad(lo.size());
  const std::size_t n = lo.size();
  const std::size_t np = swarm > 0 ? static_cast<std::size_t>(swarm) : std::max<std::size_t>(10 * n, 20);
  if (np > 1000000) return bad(n);
  Rng rng(seed);
  MinResult r;
  std::vector<V> pos(np, V(n)), vel(np, V(n)), pbest(np);
  std::vector<double> pf(np);
  V gbest;
  double gf = Inf;
  for (std::size_t i = 0; i < np; ++i) {
    for (std::size_t j = 0; j < n; ++j) {
      pos[i][j] = lo[j] + rng.uniform() * (hi[j] - lo[j]);
      vel[i][j] = (rng.uniform() - 0.5) * (hi[j] - lo[j]);
    }
    pbest[i] = pos[i];
    pf[i] = f(pos[i]);
    if (pf[i] < gf || gbest.empty()) gf = pf[i], gbest = pos[i];
  }
  r.evaluations = static_cast<std::int64_t>(np);
  std::int64_t stall = 0, it = 0;
  for (; it < maxit; ++it) {
    const double before = gf;
    for (std::size_t i = 0; i < np; ++i) {
      for (std::size_t j = 0; j < n; ++j) {
        vel[i][j] = w * vel[i][j] + c1 * rng.uniform() * (pbest[i][j] - pos[i][j]) + c2 * rng.uniform() * (gbest[j] - pos[i][j]);
        pos[i][j] += vel[i][j];
        if (pos[i][j] < lo[j]) pos[i][j] = lo[j], vel[i][j] = 0.0;
        if (pos[i][j] > hi[j]) pos[i][j] = hi[j], vel[i][j] = 0.0;
      }
      const double fv = f(pos[i]);
      ++r.evaluations;
      if (fv < pf[i]) {
        pf[i] = fv, pbest[i] = pos[i];
        if (fv < gf) gf = fv, gbest = pos[i];
      }
    }
    stall = (before - gf <= tol * (1.0 + std::fabs(gf))) ? stall + 1 : 0;
    if (stall >= 60) {
      r.converged = true;
      ++it;
      break;
    }
  }
  r.iterations = it;
  r.x = gbest, r.fx = gf;
  return r;
}

// Simulated annealing with geometric cooling and a final Nelder-Mead polish inside the box. t0 <= 0 estimates the temperature
// scale from the spread of f over 64 random samples.
template <class F>
MinResult anneal_minimize(F&& f, const std::vector<double>& x0, const std::vector<double>& lo, const std::vector<double>& hi, std::uint64_t seed,
                          std::int64_t maxit = 100000, double t0 = 0.0) {
  using namespace detail::opt;
  if (!box_ok(lo, hi) || x0.size() != lo.size() || !all_finite(x0)) return bad(lo.size());
  const std::size_t n = lo.size();
  Rng rng(seed);
  MinResult r;
  V x = x0;
  for (std::size_t j = 0; j < n; ++j) x[j] = std::min(std::max(x[j], lo[j]), hi[j]);
  double fx = f(x);
  if (!(t0 > 0.0)) {
    double s = 0.0, s2 = 0.0;
    V t(n);
    for (int k = 0; k < 64; ++k) {
      for (std::size_t j = 0; j < n; ++j) t[j] = lo[j] + rng.uniform() * (hi[j] - lo[j]);
      const double v = f(t);
      s += v, s2 += v * v;
    }
    const double var = s2 / 64.0 - (s / 64.0) * (s / 64.0);
    t0 = std::sqrt(std::max(var, 1e-16));
  }
  V best = x, cand(n);
  double fbest = fx;
  const double tend = 1e-9 * t0;
  const double cool = std::pow(tend / t0, 1.0 / static_cast<double>(std::max<std::int64_t>(maxit, 1)));
  double temp = t0;
  for (std::int64_t it = 0; it < maxit; ++it) {
    const double frac = std::sqrt(temp / t0);
    cand = x;
    const std::size_t jj = rng.index(n);
    for (std::size_t j = 0; j < n; ++j) {
      if (j != jj && rng.uniform() > 0.5) continue;
      cand[j] += rng.normal() * 0.3 * (hi[j] - lo[j]) * frac;
      if (cand[j] < lo[j]) cand[j] = lo[j] + std::fmod(lo[j] - cand[j], hi[j] - lo[j]);
      if (cand[j] > hi[j]) cand[j] = hi[j] - std::fmod(cand[j] - hi[j], hi[j] - lo[j]);
    }
    const double fc = f(cand);
    ++r.evaluations;
    const double df = fc - fx;
    if (df <= 0.0 || rng.uniform() < std::exp(-df / temp)) {
      x = cand, fx = fc;
      if (fx < fbest) fbest = fx, best = x;
    }
    temp *= cool;
  }
  auto boxed = [&](const V& v) {
    for (std::size_t j = 0; j < n; ++j)
      if (v[j] < lo[j] || v[j] > hi[j]) return Inf;
    return f(v);
  };
  MinResult pol = nelder_mead_minimize(boxed, best, 1e-12, 1e-14, 2000 * static_cast<std::int64_t>(n));
  r.iterations = maxit;
  if (pol.fx <= fbest) r.x = pol.x, r.fx = pol.fx;
  else r.x = best, r.fx = fbest;
  r.converged = true;
  return r;
}

template <class F>
MinResult random_search_minimize(F&& f, const std::vector<double>& lo, const std::vector<double>& hi, std::uint64_t seed, std::int64_t samples = 10000) {
  using namespace detail::opt;
  if (!box_ok(lo, hi) || samples < 1) return bad(lo.size());
  const std::size_t n = lo.size();
  Rng rng(seed);
  MinResult r;
  V t(n);
  r.fx = Inf;
  for (std::int64_t k = 0; k < samples; ++k) {
    for (std::size_t j = 0; j < n; ++j) t[j] = lo[j] + rng.uniform() * (hi[j] - lo[j]);
    const double v = f(t);
    if (v < r.fx) r.fx = v, r.x = t;
  }
  r.iterations = samples, r.evaluations = samples, r.converged = true;
  return r;
}

// Exhaustive grid with `points` samples per axis (including both ends); total evaluations capped at 5e6.
template <class F>
MinResult grid_search_minimize(F&& f, const std::vector<double>& lo, const std::vector<double>& hi, std::int64_t points = 21) {
  using namespace detail::opt;
  if (!box_ok(lo, hi) || points < 2) return bad(lo.size());
  const std::size_t n = lo.size();
  double total = 1.0;
  for (std::size_t j = 0; j < n; ++j) total *= static_cast<double>(points);
  if (total > 5e6) return bad(n);
  MinResult r;
  r.fx = Inf;
  std::vector<std::int64_t> idx(n, 0);
  V t(n);
  const std::int64_t cnt = static_cast<std::int64_t>(total);
  for (std::int64_t k = 0; k < cnt; ++k) {
    for (std::size_t j = 0; j < n; ++j) t[j] = lo[j] + (hi[j] - lo[j]) * static_cast<double>(idx[j]) / static_cast<double>(points - 1);
    const double v = f(t);
    if (v < r.fx) r.fx = v, r.x = t;
    for (std::size_t j = 0; j < n; ++j) {
      if (++idx[j] < points) break;
      idx[j] = 0;
    }
  }
  r.iterations = cnt, r.evaluations = cnt, r.converged = true;
  return r;
}

// ===============================================================================================================
// Catalogued: named test functions and their minimisers
// ===============================================================================================================
namespace detail::opt {

enum NamedId { N_NONE = 0, N_ROSENBROCK, N_SPHERE, N_RASTRIGIN, N_HIMMELBLAU, N_BEALE, N_BOOTH, N_MATYAS, N_ACKLEY, N_GRIEWANK, N_EASOM,
               N_CAMEL, N_LEVI, N_GOLDSTEIN, N_STYBLINSKI, N_SCHWEFEL };

inline int named_id(std::string_view s) {
  std::string t;
  for (char c : s) t.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
  if (t == "rosenbrock" || t == "rosenbrock_nd") return N_ROSENBROCK;
  if (t == "sphere") return N_SPHERE;
  if (t == "rastrigin") return N_RASTRIGIN;
  if (t == "himmelblau") return N_HIMMELBLAU;
  if (t == "beale") return N_BEALE;
  if (t == "booth") return N_BOOTH;
  if (t == "matyas") return N_MATYAS;
  if (t == "ackley") return N_ACKLEY;
  if (t == "griewank") return N_GRIEWANK;
  if (t == "easom") return N_EASOM;
  if (t == "three_hump_camel") return N_CAMEL;
  if (t == "levi") return N_LEVI;
  if (t == "goldstein_price") return N_GOLDSTEIN;
  if (t == "styblinski_tang") return N_STYBLINSKI;
  if (t == "schwefel") return N_SCHWEFEL;
  return N_NONE;
}
// Required dimension: 0 = any n >= 1, -2 = any n >= 2, otherwise exactly that many.
inline int named_dim(int id) {
  switch (id) {
    case N_ROSENBROCK: return -2;
    case N_SPHERE: case N_RASTRIGIN: case N_ACKLEY: case N_GRIEWANK: case N_STYBLINSKI: case N_SCHWEFEL: return 0;
    default: return 2;
  }
}
inline bool named_dim_ok(int id, std::size_t n) {
  const int d = named_dim(id);
  return id != N_NONE && (d == 0 ? n >= 1 : d == -2 ? n >= 2 : n == static_cast<std::size_t>(d));
}

inline double named_value(int id, const V& x) {
  const std::size_t n = x.size();
  double s = 0.0;
  switch (id) {
    case N_ROSENBROCK:
      for (std::size_t i = 0; i + 1 < n; ++i) s += 100.0 * (x[i + 1] - x[i] * x[i]) * (x[i + 1] - x[i] * x[i]) + (1.0 - x[i]) * (1.0 - x[i]);
      return s;
    case N_SPHERE:
      for (double v : x) s += v * v;
      return s;
    case N_RASTRIGIN:
      s = 10.0 * static_cast<double>(n);
      for (double v : x) s += v * v - 10.0 * std::cos(2.0 * kPi * v);
      return s;
    case N_HIMMELBLAU: {
      const double a = x[0] * x[0] + x[1] - 11.0, b = x[0] + x[1] * x[1] - 7.0;
      return a * a + b * b;
    }
    case N_BEALE: {
      const double a = x[0], b = x[1];
      const double t1 = 1.5 - a + a * b, t2 = 2.25 - a + a * b * b, t3 = 2.625 - a + a * b * b * b;
      return t1 * t1 + t2 * t2 + t3 * t3;
    }
    case N_BOOTH: {
      const double a = x[0] + 2.0 * x[1] - 7.0, b = 2.0 * x[0] + x[1] - 5.0;
      return a * a + b * b;
    }
    case N_MATYAS: return 0.26 * (x[0] * x[0] + x[1] * x[1]) - 0.48 * x[0] * x[1];
    case N_ACKLEY: {
      double sq = 0.0, cs = 0.0;
      for (double v : x) sq += v * v, cs += std::cos(2.0 * kPi * v);
      const double dn = static_cast<double>(n);
      return -20.0 * std::exp(-0.2 * std::sqrt(sq / dn)) - std::exp(cs / dn) + 20.0 + 2.718281828459045235;
    }
    case N_GRIEWANK: {
      double p = 1.0;
      for (std::size_t i = 0; i < n; ++i) s += x[i] * x[i] / 4000.0, p *= std::cos(x[i] / std::sqrt(static_cast<double>(i + 1)));
      return 1.0 + s - p;
    }
    case N_EASOM: {
      const double dx = x[0] - kPi, dy = x[1] - kPi;
      return -std::cos(x[0]) * std::cos(x[1]) * std::exp(-(dx * dx + dy * dy));
    }
    case N_CAMEL: {
      const double a = x[0], a2 = a * a;
      return 2.0 * a2 - 1.05 * a2 * a2 + a2 * a2 * a2 / 6.0 + a * x[1] + x[1] * x[1];
    }
    case N_LEVI: {
      const double s3x = std::sin(3.0 * kPi * x[0]), s3y = std::sin(3.0 * kPi * x[1]), s2y = std::sin(2.0 * kPi * x[1]);
      return s3x * s3x + (x[0] - 1.0) * (x[0] - 1.0) * (1.0 + s3y * s3y) + (x[1] - 1.0) * (x[1] - 1.0) * (1.0 + s2y * s2y);
    }
    case N_GOLDSTEIN: {
      const double a = x[0], b = x[1], u = a + b + 1.0, w = 2.0 * a - 3.0 * b;
      const double p = 1.0 + u * u * (19.0 - 14.0 * a + 3.0 * a * a - 14.0 * b + 6.0 * a * b + 3.0 * b * b);
      const double q = 30.0 + w * w * (18.0 - 32.0 * a + 12.0 * a * a + 48.0 * b - 36.0 * a * b + 27.0 * b * b);
      return p * q;
    }
    case N_STYBLINSKI:
      for (double v : x) s += v * v * v * v - 16.0 * v * v + 5.0 * v;
      return 0.5 * s;
    case N_SCHWEFEL:
      for (double v : x) s += v * std::sin(std::sqrt(std::fabs(v)));
      return 418.9828872724339 * static_cast<double>(n) - s;
    default: return NaN;
  }
}

inline void named_grad(int id, const V& x, V& g) {
  const std::size_t n = x.size();
  g.assign(n, 0.0);
  switch (id) {
    case N_ROSENBROCK:
      for (std::size_t i = 0; i < n; ++i) {
        if (i + 1 < n) g[i] += -400.0 * x[i] * (x[i + 1] - x[i] * x[i]) - 2.0 * (1.0 - x[i]);
        if (i > 0) g[i] += 200.0 * (x[i] - x[i - 1] * x[i - 1]);
      }
      return;
    case N_SPHERE:
      for (std::size_t i = 0; i < n; ++i) g[i] = 2.0 * x[i];
      return;
    case N_RASTRIGIN:
      for (std::size_t i = 0; i < n; ++i) g[i] = 2.0 * x[i] + 20.0 * kPi * std::sin(2.0 * kPi * x[i]);
      return;
    case N_HIMMELBLAU: {
      const double a = x[0] * x[0] + x[1] - 11.0, b = x[0] + x[1] * x[1] - 7.0;
      g[0] = 4.0 * x[0] * a + 2.0 * b, g[1] = 2.0 * a + 4.0 * x[1] * b;
      return;
    }
    case N_BEALE: {
      const double a = x[0], b = x[1];
      const double t1 = 1.5 - a + a * b, t2 = 2.25 - a + a * b * b, t3 = 2.625 - a + a * b * b * b;
      g[0] = 2.0 * t1 * (b - 1.0) + 2.0 * t2 * (b * b - 1.0) + 2.0 * t3 * (b * b * b - 1.0);
      g[1] = 2.0 * t1 * a + 2.0 * t2 * 2.0 * a * b + 2.0 * t3 * 3.0 * a * b * b;
      return;
    }
    case N_BOOTH: {
      const double a = x[0] + 2.0 * x[1] - 7.0, b = 2.0 * x[0] + x[1] - 5.0;
      g[0] = 2.0 * a + 4.0 * b, g[1] = 4.0 * a + 2.0 * b;
      return;
    }
    case N_MATYAS:
      g[0] = 0.52 * x[0] - 0.48 * x[1], g[1] = 0.52 * x[1] - 0.48 * x[0];
      return;
    case N_ACKLEY: {
      double sq = 0.0, cs = 0.0;
      for (double v : x) sq += v * v, cs += std::cos(2.0 * kPi * v);
      const double dn = static_cast<double>(n), r = std::sqrt(sq / dn), e2 = std::exp(cs / dn), e1 = std::exp(-0.2 * r);
      for (std::size_t i = 0; i < n; ++i) g[i] = (r > 0.0 ? 4.0 * e1 * x[i] / (dn * r) : 0.0) + 2.0 * kPi / dn * std::sin(2.0 * kPi * x[i]) * e2;
      return;
    }
    case N_GRIEWANK:
      for (std::size_t i = 0; i < n; ++i) {
        const double si = std::sqrt(static_cast<double>(i + 1));
        double p = 1.0;
        for (std::size_t j = 0; j < n; ++j)
          if (j != i) p *= std::cos(x[j] / std::sqrt(static_cast<double>(j + 1)));
        g[i] = x[i] / 2000.0 + std::sin(x[i] / si) / si * p;
      }
      return;
    case N_EASOM: {
      const double dx = x[0] - kPi, dy = x[1] - kPi, e = std::exp(-(dx * dx + dy * dy));
      const double cx = std::cos(x[0]), cy = std::cos(x[1]);
      g[0] = std::sin(x[0]) * cy * e + 2.0 * dx * cx * cy * e;
      g[1] = cx * std::sin(x[1]) * e + 2.0 * dy * cx * cy * e;
      return;
    }
    case N_CAMEL: {
      const double a = x[0], a2 = a * a;
      g[0] = 4.0 * a - 4.2 * a2 * a + a2 * a2 * a + x[1];
      g[1] = a + 2.0 * x[1];
      return;
    }
    case N_LEVI: {
      const double s3y = std::sin(3.0 * kPi * x[1]), s2y = std::sin(2.0 * kPi * x[1]);
      g[0] = 3.0 * kPi * std::sin(6.0 * kPi * x[0]) + 2.0 * (x[0] - 1.0) * (1.0 + s3y * s3y);
      g[1] = (x[0] - 1.0) * (x[0] - 1.0) * 3.0 * kPi * std::sin(6.0 * kPi * x[1]) + 2.0 * (x[1] - 1.0) * (1.0 + s2y * s2y) +
             (x[1] - 1.0) * (x[1] - 1.0) * 2.0 * kPi * std::sin(4.0 * kPi * x[1]);
      return;
    }
    case N_GOLDSTEIN: {
      const double a = x[0], b = x[1], u = a + b + 1.0, w = 2.0 * a - 3.0 * b;
      const double pa = 19.0 - 14.0 * a + 3.0 * a * a - 14.0 * b + 6.0 * a * b + 3.0 * b * b;
      const double qb = 18.0 - 32.0 * a + 12.0 * a * a + 48.0 * b - 36.0 * a * b + 27.0 * b * b;
      const double p = 1.0 + u * u * pa, q = 30.0 + w * w * qb;
      const double dp = 2.0 * u * pa + u * u * (-14.0 + 6.0 * a + 6.0 * b);  // d/da == d/db for p
      const double dqa = 2.0 * w * 2.0 * qb + w * w * (-32.0 + 24.0 * a - 36.0 * b);
      const double dqb = 2.0 * w * (-3.0) * qb + w * w * (48.0 - 36.0 * a + 54.0 * b);
      g[0] = dp * q + p * dqa, g[1] = dp * q + p * dqb;
      return;
    }
    case N_STYBLINSKI:
      for (std::size_t i = 0; i < n; ++i) g[i] = 2.0 * x[i] * x[i] * x[i] - 16.0 * x[i] + 2.5;
      return;
    case N_SCHWEFEL:
      for (std::size_t i = 0; i < n; ++i) {
        const double s = std::sqrt(std::fabs(x[i]));
        g[i] = -(std::sin(s) + 0.5 * s * std::cos(s));
      }
      return;
    default: return;
  }
}

inline V named_optimum(int id, std::size_t n) {
  switch (id) {
    case N_ROSENBROCK: return V(n, 1.0);
    case N_SPHERE: case N_RASTRIGIN: case N_ACKLEY: case N_GRIEWANK: return V(n, 0.0);
    case N_HIMMELBLAU: return {3.0, 2.0};
    case N_BEALE: return {3.0, 0.5};
    case N_BOOTH: return {1.0, 3.0};
    case N_MATYAS: return {0.0, 0.0};
    case N_EASOM: return {kPi, kPi};
    case N_CAMEL: return {0.0, 0.0};
    case N_LEVI: return {1.0, 1.0};
    case N_GOLDSTEIN: return {0.0, -1.0};
    case N_STYBLINSKI: return V(n, -2.903534018185960);
    case N_SCHWEFEL: return V(n, 420.9687462275036);
    default: return {};
  }
}

using NamedResult = std::tuple<std::vector<double>, double, std::int64_t>;
inline NamedResult named_fail(std::size_t n) { return {V(n, NaN), NaN, 0}; }

// Resolve `name` for dimension n and run `body(f, g, id)`; unknown name or wrong dimension gives an all-NaN result.
template <class Body>
NamedResult run_named(std::string_view name, std::size_t n, Body&& body) {
  const int id = named_id(name);
  if (!named_dim_ok(id, n)) return named_fail(n);
  auto f = [id](const V& x) { return named_value(id, x); };
  auto g = [id](const V& x, V& gr) { named_grad(id, x, gr); };
  MinResult r = body(f, g, id);
  return {r.x, r.fx, r.iterations};
}

}  // namespace detail::opt

inline double test_function_value(std::string_view name, std::span<const double> x) {
  const int id = detail::opt::named_id(name);
  if (!detail::opt::named_dim_ok(id, x.size())) return NaN;
  return detail::opt::named_value(id, std::vector<double>(x.begin(), x.end()));
}
inline std::vector<double> test_function_gradient(std::string_view name, std::span<const double> x) {
  const int id = detail::opt::named_id(name);
  if (!detail::opt::named_dim_ok(id, x.size())) return {};
  std::vector<double> g;
  detail::opt::named_grad(id, std::vector<double>(x.begin(), x.end()), g);
  return g;
}
inline std::vector<double> test_function_optimum(std::string_view name, std::int64_t n) {
  const int id = detail::opt::named_id(name);
  if (n < 1 || n > 100000 || !detail::opt::named_dim_ok(id, static_cast<std::size_t>(n))) return {};
  return detail::opt::named_optimum(id, static_cast<std::size_t>(n));
}

inline std::tuple<std::vector<double>, double, std::int64_t> minimize_nelder_mead(std::string_view name, std::span<const double> x0, double tol,
                                                                                    std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto&, int) { return nelder_mead_minimize(f, s, tol, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_powell(std::string_view name, std::span<const double> x0, double tol,
                                                                               std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto&, int) { return powell_minimize(f, s, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_bfgs(std::string_view name, std::span<const double> x0, double tol,
                                                                             std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return bfgs_minimize(f, g, s, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_lbfgs(std::string_view name, std::span<const double> x0, double tol,
                                                                              std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return lbfgs_minimize(f, g, s, 10, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_cg(std::string_view name, std::span<const double> x0, double tol,
                                                                           std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return cg_minimize(f, g, s, 0, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_newton(std::string_view name, std::span<const double> x0, double tol,
                                                                               std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return newton_minimize(f, g, s, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_gradient_descent(std::string_view name, std::span<const double> x0, double tol,
                                                                                         std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return gradient_descent(f, g, s, tol, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_adam(std::string_view name, std::span<const double> x0, double learning_rate,
                                                                             std::int64_t max_iter) {
  std::vector<double> s(x0.begin(), x0.end());
  return detail::opt::run_named(name, s.size(), [&](auto& f, auto& g, int) { return adam_minimize(f, g, s, learning_rate, 0.9, 0.999, 1e-8, 1e-8, max_iter); });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_de(std::string_view name, std::span<const double> lo, std::span<const double> hi,
                                                                           std::int64_t seed, std::int64_t max_iter) {
  std::vector<double> l(lo.begin(), lo.end()), h(hi.begin(), hi.end());
  return detail::opt::run_named(name, l.size(), [&](auto& f, auto&, int) {
    return differential_evolution_minimize(f, l, h, static_cast<std::uint64_t>(seed), 0, max_iter);
  });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_pso(std::string_view name, std::span<const double> lo, std::span<const double> hi,
                                                                            std::int64_t seed, std::int64_t max_iter) {
  std::vector<double> l(lo.begin(), lo.end()), h(hi.begin(), hi.end());
  return detail::opt::run_named(name, l.size(), [&](auto& f, auto&, int) {
    return particle_swarm_minimize(f, l, h, static_cast<std::uint64_t>(seed), 0, max_iter);
  });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_anneal(std::string_view name, std::span<const double> lo, std::span<const double> hi,
                                                                               std::int64_t seed, std::int64_t max_iter) {
  std::vector<double> l(lo.begin(), lo.end()), h(hi.begin(), hi.end()), x0(l.size());
  for (std::size_t i = 0; i < l.size(); ++i) x0[i] = 0.5 * (l[i] + h[i]);
  return detail::opt::run_named(name, l.size(), [&](auto& f, auto&, int) {
    return anneal_minimize(f, x0, l, h, static_cast<std::uint64_t>(seed), max_iter, 0.0);
  });
}
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_grid(std::string_view name, std::span<const double> lo, std::span<const double> hi,
                                                                             std::int64_t points) {
  std::vector<double> l(lo.begin(), lo.end()), h(hi.begin(), hi.end());
  return detail::opt::run_named(name, l.size(), [&](auto& f, auto&, int) { return grid_search_minimize(f, l, h, points); });
}

// Backtracking (Armijo) step length for a named function along direction d from x.
inline double backtracking_line_search(std::string_view name, std::span<const double> x, std::span<const double> d, double alpha0, double c1, double rho) {
  const int id = detail::opt::named_id(name);
  if (!detail::opt::named_dim_ok(id, x.size()) || d.size() != x.size()) return NaN;
  std::vector<double> xs(x.begin(), x.end()), ds(d.begin(), d.end()), g;
  detail::opt::named_grad(id, xs, g);
  auto f = [id](const std::vector<double>& v) { return detail::opt::named_value(id, v); };
  return armijo_backtracking(f, xs, detail::opt::named_value(id, xs), g, ds, alpha0, c1, rho);
}

// ===============================================================================================================
// Catalogued: quadratic programs, line-search conditions, quasi-Newton updates, sampled-data minima
// ===============================================================================================================
namespace detail::opt {
inline bool spd_args(const Matrix& a, std::span<const double> b) {
  if (a.rows < 1 || a.cols != a.rows || b.size() != static_cast<std::size_t>(a.rows) || a.a.size() != static_cast<std::size_t>(a.rows * a.cols)) return false;
  for (double v : a.a)
    if (!fin(v)) return false;
  for (double v : b)
    if (!fin(v)) return false;
  return a.rows <= 4000;
}
inline V mat_vec(const Matrix& a, const V& x) {
  V y(static_cast<std::size_t>(a.rows), 0.0);
  for (i64 i = 0; i < a.rows; ++i) {
    double s = 0.0;
    for (i64 j = 0; j < a.cols; ++j) s += a(i, j) * x[static_cast<std::size_t>(j)];
    y[static_cast<std::size_t>(i)] = s;
  }
  return y;
}
}  // namespace detail::opt

// Minimiser of 0.5 x'Ax - b'x: x = A^-1 b by Cholesky; all NaN if A is not symmetric positive definite.
inline std::vector<double> minimize_quadratic(const Matrix& a, std::span<const double> b) {
  using namespace detail::opt;
  if (!spd_args(a, b)) return {};
  const std::size_t n = static_cast<std::size_t>(a.rows);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < i; ++j)
      if (std::fabs(a(i, j) - a(j, i)) > 1e-12 * (std::fabs(a(i, j)) + std::fabs(a(j, i)) + 1e-300)) return V(n, NaN);
  V x;
  if (!chol_solve(a.a, V(b.begin(), b.end()), n, x)) return V(n, NaN);
  return x;
}

// Conjugate gradient for A x = b (A SPD). Returns (x, final residual 2-norm, iterations); x all NaN on failure.
inline std::tuple<std::vector<double>, double, std::int64_t> minimize_quadratic_cg(const Matrix& a, std::span<const double> b, double tol,
                                                                                     std::int64_t max_iter) {
  using namespace detail::opt;
  if (!spd_args(a, b) || !(tol > 0.0)) return {V(b.size(), NaN), NaN, 0};
  const std::size_t n = static_cast<std::size_t>(a.rows);
  V x(n, 0.0), r(b.begin(), b.end()), p = r;
  double rs = dot(r, r);
  const double bn = std::sqrt(rs);
  std::int64_t it = 0;
  for (; it < max_iter && std::sqrt(rs) > tol * std::max(bn, 1e-300); ++it) {
    const V ap = mat_vec(a, p);
    const double pap = dot(p, ap);
    if (!(pap > 0.0)) return {V(n, NaN), NaN, it};
    const double alpha = rs / pap;
    for (std::size_t i = 0; i < n; ++i) x[i] += alpha * p[i], r[i] -= alpha * ap[i];
    const double rn = dot(r, r);
    const double beta = rn / rs;
    rs = rn;
    for (std::size_t i = 0; i < n; ++i) p[i] = r[i] + beta * p[i];
  }
  return {x, std::sqrt(rs), it};
}

// `steps` iterations of steepest descent with exact line search on 0.5 x'Ax - b'x starting at x0.
inline std::vector<double> gradient_descent_quadratic(const Matrix& a, std::span<const double> b, std::span<const double> x0, std::int64_t steps) {
  using namespace detail::opt;
  if (!spd_args(a, b) || x0.size() != b.size() || steps < 0 || steps > 100000000) return {};
  V x(x0.begin(), x0.end());
  for (double v : x)
    if (!fin(v)) return V(x.size(), NaN);
  for (std::int64_t k = 0; k < steps; ++k) {
    V g = mat_vec(a, x);
    for (std::size_t i = 0; i < x.size(); ++i) g[i] -= b[i];
    const double gg = dot(g, g);
    if (gg == 0.0) break;
    const double gag = dot(g, mat_vec(a, g));
    if (!(gag > 0.0)) return V(x.size(), NaN);
    const double alpha = gg / gag;
    for (std::size_t i = 0; i < x.size(); ++i) x[i] -= alpha * g[i];
  }
  return x;
}

// One exact steepest-descent step on the quadratic; returns (new x, step length).
inline std::tuple<std::vector<double>, double> steepest_descent_step_quadratic(const Matrix& a, std::span<const double> b, std::span<const double> x) {
  using namespace detail::opt;
  if (!spd_args(a, b) || x.size() != b.size()) return {V(x.size(), NaN), NaN};
  V xv(x.begin(), x.end());
  V g = mat_vec(a, xv);
  for (std::size_t i = 0; i < xv.size(); ++i) g[i] -= b[i];
  const double gg = dot(g, g), gag = dot(g, mat_vec(a, g));
  if (!(gag > 0.0)) return {V(x.size(), gg == 0.0 ? 0.0 : NaN), gg == 0.0 ? 0.0 : NaN};
  const double alpha = gg / gag;
  for (std::size_t i = 0; i < xv.size(); ++i) xv[i] -= alpha * g[i];
  return {xv, alpha};
}

// Newton direction p = -H^-1 g (Cholesky, then LU if H is indefinite); NaN vector if H is singular.
inline std::vector<double> newton_direction(std::span<const double> grad, const Matrix& hessian) {
  using namespace detail::opt;
  if (!spd_args(hessian, grad)) return {};
  const std::size_t n = grad.size();
  V neg(n), p;
  for (std::size_t i = 0; i < n; ++i) neg[i] = -grad[i];
  if (chol_solve(hessian.a, neg, n, p)) return p;
  if (gauss_solve(hessian.a, neg, n, p)) return p;
  return V(n, NaN);
}

// ---- line-search conditions (pure) ----
inline bool armijo_condition(double f0, double f_new, double slope, double step, double c1) { return f_new <= f0 + c1 * step * slope; }
inline bool curvature_condition(double slope0, double slope_new, double c2) { return slope_new >= c2 * slope0; }
inline bool strong_wolfe_conditions(double f0, double f_new, double slope0, double slope_new, double step, double c1, double c2) {
  return f_new <= f0 + c1 * step * slope0 && std::fabs(slope_new) <= c2 * std::fabs(slope0);
}
inline bool goldstein_condition(double f0, double f_new, double slope, double step, double c) {
  return f0 + (1.0 - c) * step * slope <= f_new && f_new <= f0 + c * step * slope;
}

// ---- quasi-Newton updates of the INVERSE Hessian approximation h ----
inline Matrix bfgs_update(const Matrix& h, std::span<const double> s, std::span<const double> y) {
  using namespace detail::opt;
  const i64 n = h.rows;
  if (n < 1 || h.cols != n || s.size() != static_cast<std::size_t>(n) || y.size() != s.size() || h.a.size() != static_cast<std::size_t>(n * n))
    return Matrix{};
  double sy = 0.0;
  for (i64 i = 0; i < n; ++i) sy += s[static_cast<std::size_t>(i)] * y[static_cast<std::size_t>(i)];
  if (!(sy > 0.0) || !fin(sy)) return Matrix::nan_matrix(n, n);
  V hy(static_cast<std::size_t>(n), 0.0);
  double yhy = 0.0;
  for (i64 i = 0; i < n; ++i) {
    double acc = 0.0;
    for (i64 j = 0; j < n; ++j) acc += h(i, j) * y[static_cast<std::size_t>(j)];
    hy[static_cast<std::size_t>(i)] = acc;
    yhy += acc * y[static_cast<std::size_t>(i)];
  }
  Matrix out = h;
  const double c1 = (1.0 + yhy / sy) / sy;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) {
      const auto ui = static_cast<std::size_t>(i), uj = static_cast<std::size_t>(j);
      out(i, j) += c1 * s[ui] * s[uj] - (hy[ui] * s[uj] + s[ui] * hy[uj]) / sy;
    }
  return out;
}

inline Matrix dfp_update(const Matrix& h, std::span<const double> s, std::span<const double> y) {
  using namespace detail::opt;
  const i64 n = h.rows;
  if (n < 1 || h.cols != n || s.size() != static_cast<std::size_t>(n) || y.size() != s.size() || h.a.size() != static_cast<std::size_t>(n * n))
    return Matrix{};
  double sy = 0.0;
  for (i64 i = 0; i < n; ++i) sy += s[static_cast<std::size_t>(i)] * y[static_cast<std::size_t>(i)];
  V hy(static_cast<std::size_t>(n), 0.0);
  double yhy = 0.0;
  for (i64 i = 0; i < n; ++i) {
    double acc = 0.0;
    for (i64 j = 0; j < n; ++j) acc += h(i, j) * y[static_cast<std::size_t>(j)];
    hy[static_cast<std::size_t>(i)] = acc;
    yhy += acc * y[static_cast<std::size_t>(i)];
  }
  if (!(sy > 0.0) || !(yhy > 0.0) || !fin(sy) || !fin(yhy)) return Matrix::nan_matrix(n, n);
  Matrix out = h;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) {
      const auto ui = static_cast<std::size_t>(i), uj = static_cast<std::size_t>(j);
      out(i, j) += s[ui] * s[uj] / sy - hy[ui] * hy[uj] / yhy;
    }
  return out;
}

inline Matrix sr1_update(const Matrix& h, std::span<const double> s, std::span<const double> y) {
  using namespace detail::opt;
  const i64 n = h.rows;
  if (n < 1 || h.cols != n || s.size() != static_cast<std::size_t>(n) || y.size() != s.size() || h.a.size() != static_cast<std::size_t>(n * n))
    return Matrix{};
  V u(static_cast<std::size_t>(n));
  double uy = 0.0, un = 0.0, yn = 0.0;
  for (i64 i = 0; i < n; ++i) {
    double acc = 0.0;
    for (i64 j = 0; j < n; ++j) acc += h(i, j) * y[static_cast<std::size_t>(j)];
    const auto ui = static_cast<std::size_t>(i);
    u[ui] = s[ui] - acc;
    uy += u[ui] * y[ui];
    un += u[ui] * u[ui];
    yn += y[ui] * y[ui];
  }
  if (!(std::fabs(uy) > 1e-8 * std::sqrt(un * yn)) || !fin(uy)) return Matrix::nan_matrix(n, n);
  Matrix out = h;
  for (i64 i = 0; i < n; ++i)
    for (i64 j = 0; j < n; ++j) out(i, j) += u[static_cast<std::size_t>(i)] * u[static_cast<std::size_t>(j)] / uy;
  return out;
}

// ---- sampled data ----
// Vertex of the parabola through three points (x, y); NaN when the points are collinear or share an abscissa.
inline std::tuple<double, double> parabola_vertex(double x1, double y1, double x2, double y2, double x3, double y3) {
  const double den = (x1 - x2) * (x1 - x3) * (x2 - x3);
  if (den == 0.0 || !detail::opt::fin(den)) return {NaN, NaN};
  const double a = (x3 * (y2 - y1) + x2 * (y1 - y3) + x1 * (y3 - y2)) / den;
  const double b = (x3 * x3 * (y1 - y2) + x2 * x2 * (y3 - y1) + x1 * x1 * (y2 - y3)) / den;
  const double c = (x2 * x3 * (x2 - x3) * y1 + x3 * x1 * (x3 - x1) * y2 + x1 * x2 * (x1 - x2) * y3) / den;
  if (a == 0.0 || !detail::opt::fin(a)) return {NaN, NaN};
  return {-b / (2.0 * a), c - b * b / (4.0 * a)};
}

// Minimum of sampled data refined by a parabola through the lowest sample and its two neighbours (x strictly increasing).
inline std::tuple<double, double> parabolic_minimum(std::span<const double> x, std::span<const double> y) {
  const std::size_t n = x.size();
  if (n < 1 || y.size() != n) return {NaN, NaN};
  std::size_t best = 0;
  for (std::size_t i = 0; i < n; ++i) {
    if (!detail::opt::fin(x[i]) || !detail::opt::fin(y[i])) return {NaN, NaN};
    if (i > 0 && !(x[i] > x[i - 1])) return {NaN, NaN};
    if (y[i] < y[best]) best = i;
  }
  if (best == 0 || best + 1 == n) return {x[best], y[best]};
  const auto [vx, vy] = parabola_vertex(x[best - 1], y[best - 1], x[best], y[best], x[best + 1], y[best + 1]);
  if (!detail::opt::fin(vx) || vx < x[best - 1] || vx > x[best + 1] || vy > y[best]) return {x[best], y[best]};
  return {vx, vy};
}

// Index of the minimum / maximum of a unimodal sample by ternary search (O(log n)); -1 for empty or non-finite data.
inline std::int64_t argmin_unimodal(std::span<const double> y) {
  if (y.empty()) return -1;
  for (double v : y)
    if (!detail::opt::fin(v)) return -1;
  std::size_t lo = 0, hi = y.size() - 1;
  while (hi - lo > 2) {
    const std::size_t m1 = lo + (hi - lo) / 3, m2 = hi - (hi - lo) / 3;
    if (y[m1] < y[m2]) hi = m2;
    else if (y[m1] > y[m2]) lo = m1;
    else lo = m1, hi = m2;
  }
  std::size_t best = lo;
  for (std::size_t i = lo; i <= hi; ++i)
    if (y[i] < y[best]) best = i;
  return static_cast<std::int64_t>(best);
}
inline std::int64_t argmax_unimodal(std::span<const double> y) {
  std::vector<double> neg(y.size());
  for (std::size_t i = 0; i < y.size(); ++i) neg[i] = -y[i];
  return argmin_unimodal(neg);
}

// Fractional index at which a monotone sample crosses `target` (linear interpolation); NaN if not bracketed.
inline double bisect_sampled_monotone(std::span<const double> y, double target) {
  const std::size_t n = y.size();
  if (n < 2 || !detail::opt::fin(target)) return NaN;
  for (double v : y)
    if (!detail::opt::fin(v)) return NaN;
  const bool inc = y[n - 1] >= y[0];
  if (y[0] == y[n - 1]) return NaN;
  for (std::size_t i = 1; i < n; ++i)
    if ((y[i] >= y[i - 1]) != inc && y[i] != y[i - 1]) return NaN;  // not monotone
  if (inc ? (target < y[0] || target > y[n - 1]) : (target > y[0] || target < y[n - 1])) return NaN;
  std::size_t lo = 0, hi = n - 1;
  while (hi - lo > 1) {
    const std::size_t m = (lo + hi) / 2;
    if ((y[m] <= target) == inc) lo = m; else hi = m;
  }
  if (y[lo] == y[hi]) return static_cast<double>(lo);
  return static_cast<double>(lo) + (target - y[lo]) / (y[hi] - y[lo]);
}

// ===============================================================================================================
// Linear programming (two-phase dense simplex): optimise c'x subject to A_ub x <= b_ub, A_eq x = b_eq, x >= 0.
// status: 0 optimal, 1 unbounded, 2 infeasible, 3 numerical failure / bad input.
// ===============================================================================================================
namespace detail::lp {

struct Result {
  std::vector<double> x;
  double objective = NaN;
  std::int64_t status = 3;
};

inline Result solve(const std::vector<double>& c, const Matrix& aub, const std::vector<double>& bub, const Matrix& aeq, const std::vector<double>& beq,
                    bool maximize) {
  using std::size_t;
  Result res;
  const size_t n = c.size();
  const size_t m1 = static_cast<size_t>(std::max<i64>(aub.rows, 0)), m2 = static_cast<size_t>(std::max<i64>(aeq.rows, 0));
  res.x.assign(n, NaN);
  if (n == 0 || n > 2000 || m1 + m2 == 0 || m1 + m2 > 2000) return res;
  if ((m1 > 0 && (static_cast<size_t>(aub.cols) != n || bub.size() != m1 || aub.a.size() != m1 * n)) ||
      (m2 > 0 && (static_cast<size_t>(aeq.cols) != n || beq.size() != m2 || aeq.a.size() != m2 * n)))
    return res;
  for (double v : c)
    if (!(v - v == 0.0)) return res;
  for (double v : aub.a)
    if (!(v - v == 0.0)) return res;
  for (double v : aeq.a)
    if (!(v - v == 0.0)) return res;
  for (double v : bub)
    if (!(v - v == 0.0)) return res;
  for (double v : beq)
    if (!(v - v == 0.0)) return res;
  const size_t m = m1 + m2;
  // columns: x (n), slack (m1), artificial (<= m)
  std::vector<int> need_art(m, 0);
  std::vector<double> sign(m, 1.0);
  for (size_t i = 0; i < m; ++i) {
    const double rhs = i < m1 ? bub[i] : beq[i - m1];
    if (rhs < 0.0) sign[i] = -1.0;
    need_art[i] = (i >= m1) || sign[i] < 0.0;
  }
  size_t nart = 0;
  for (size_t i = 0; i < m; ++i) nart += static_cast<size_t>(need_art[i]);
  const size_t ncol = n + m1 + nart, w = ncol + 1;
  std::vector<double> t(m * w, 0.0);
  std::vector<size_t> basis(m);
  size_t ai = 0;
  for (size_t i = 0; i < m; ++i) {
    const double sg = sign[i];
    for (size_t j = 0; j < n; ++j) t[i * w + j] = sg * (i < m1 ? aub(static_cast<i64>(i), static_cast<i64>(j)) : aeq(static_cast<i64>(i - m1), static_cast<i64>(j)));
    if (i < m1) t[i * w + n + i] = sg;  // slack: +1 (or -1 after the sign flip)
    t[i * w + ncol] = sg * (i < m1 ? bub[i] : beq[i - m1]);
    if (need_art[i]) {
      t[i * w + n + m1 + ai] = 1.0;
      basis[i] = n + m1 + ai++;
    } else {
      basis[i] = n + i;
    }
  }
  double scale = 1.0;
  for (double v : t) scale = std::max(scale, std::fabs(v));
  const double eps = 1e-9 * scale;

  auto run = [&](const std::vector<double>& cost, size_t allowed) -> int {  // 0 optimal, 1 unbounded, 3 iteration cap
    std::vector<double> red(ncol);
    int stall = 0;
    for (long it = 0; it < 200000; ++it) {
      for (size_t j = 0; j < allowed; ++j) {
        double s = cost[j];
        for (size_t i = 0; i < m; ++i) s -= cost[basis[i]] * t[i * w + j];
        red[j] = s;
      }
      size_t enter = allowed;
      if (stall > 30) {
        for (size_t j = 0; j < allowed; ++j)
          if (red[j] < -eps) {
            enter = j;
            break;
          }
      } else {
        double best = -eps;
        for (size_t j = 0; j < allowed; ++j)
          if (red[j] < best) best = red[j], enter = j;
      }
      if (enter == allowed) return 0;
      size_t leave = m;
      double best = Inf;
      for (size_t i = 0; i < m; ++i) {
        const double a = t[i * w + enter];
        if (a > eps) {
          const double ratio = t[i * w + ncol] / a;
          if (ratio < best - 1e-12 || (ratio <= best + 1e-12 && leave < m && basis[i] < basis[leave])) best = ratio, leave = i;
        }
      }
      if (leave == m) return 1;
      stall = best <= 1e-12 ? stall + 1 : 0;
      const double piv = t[leave * w + enter];
      for (size_t j = 0; j < w; ++j) t[leave * w + j] /= piv;
      for (size_t i = 0; i < m; ++i) {
        if (i == leave) continue;
        const double f = t[i * w + enter];
        if (f == 0.0) continue;
        for (size_t j = 0; j < w; ++j) t[i * w + j] -= f * t[leave * w + j];
      }
      basis[leave] = enter;
    }
    return 3;
  };

  if (nart > 0) {
    std::vector<double> c1(ncol, 0.0);
    for (size_t j = n + m1; j < ncol; ++j) c1[j] = 1.0;
    const int st = run(c1, ncol);
    if (st == 3) return res;
    double infeas = 0.0;
    for (size_t i = 0; i < m; ++i)
      if (basis[i] >= n + m1) infeas += t[i * w + ncol];
    if (infeas > 1e-7 * std::max(1.0, scale)) {
      res.status = 2;
      return res;
    }
    for (size_t i = 0; i < m; ++i) {
      if (basis[i] < n + m1) continue;
      size_t jn = ncol;
      double best = eps;
      for (size_t j = 0; j < n + m1; ++j)
        if (std::fabs(t[i * w + j]) > best) best = std::fabs(t[i * w + j]), jn = j;
      if (jn == ncol) continue;  // redundant row
      const double piv = t[i * w + jn];
      for (size_t j = 0; j < w; ++j) t[i * w + j] /= piv;
      for (size_t r = 0; r < m; ++r) {
        if (r == i) continue;
        const double f = t[r * w + jn];
        if (f == 0.0) continue;
        for (size_t j = 0; j < w; ++j) t[r * w + j] -= f * t[i * w + j];
      }
      basis[i] = jn;
    }
  }
  std::vector<double> c2(ncol, 0.0);
  for (size_t j = 0; j < n; ++j) c2[j] = maximize ? -c[j] : c[j];
  const int st = run(c2, n + m1);
  if (st == 3) return res;
  if (st == 1) {
    res.status = 1;
    return res;
  }
  std::vector<double> x(n, 0.0);
  for (size_t i = 0; i < m; ++i)
    if (basis[i] < n) x[basis[i]] = std::max(0.0, t[i * w + ncol]);
  double obj = 0.0;
  for (size_t j = 0; j < n; ++j) obj += c[j] * x[j];
  res.x = x, res.objective = obj, res.status = 0;
  return res;
}

}  // namespace detail::lp

inline std::tuple<std::vector<double>, double, std::int64_t> linprog_simplex(std::span<const double> c, const Matrix& a, std::span<const double> b, bool maximize) {
  Matrix none;
  auto r = detail::lp::solve(std::vector<double>(c.begin(), c.end()), a, std::vector<double>(b.begin(), b.end()), none, {}, maximize);
  return {r.x, r.objective, r.status};
}
inline std::tuple<std::vector<double>, double, std::int64_t> linprog_standard_form(std::span<const double> c, const Matrix& a_eq, std::span<const double> b_eq,
                                                                                     bool maximize) {
  Matrix none;
  auto r = detail::lp::solve(std::vector<double>(c.begin(), c.end()), none, {}, a_eq, std::vector<double>(b_eq.begin(), b_eq.end()), maximize);
  return {r.x, r.objective, r.status};
}

// ===============================================================================================================
// Discrete optimisation: dynamic programming, assignment, graph problems
// ===============================================================================================================
namespace detail::dp {
inline bool fin(double x) { return x - x == 0.0; }
inline bool square(const Matrix& m) { return m.rows >= 1 && m.cols == m.rows && m.a.size() == static_cast<std::size_t>(m.rows * m.cols); }
}  // namespace detail::dp

// Hungarian algorithm (Jonker-Volgenant style potentials), O(n^2 m): rows <= cols. Returns the column chosen by each row.
inline std::tuple<std::vector<std::int64_t>, double> assignment_hungarian(const Matrix& cost, bool maximize) {
  using std::size_t;
  const i64 nr = cost.rows, nc = cost.cols;
  if (nr < 1 || nc < nr || nc > 3000 || cost.a.size() != static_cast<size_t>(nr * nc)) return {{}, NaN};
  for (double v : cost.a)
    if (!detail::dp::fin(v)) return {{}, NaN};
  const size_t n = static_cast<size_t>(nr), m = static_cast<size_t>(nc);
  auto a = [&](size_t i, size_t j) { return maximize ? -cost(static_cast<i64>(i - 1), static_cast<i64>(j - 1)) : cost(static_cast<i64>(i - 1), static_cast<i64>(j - 1)); };
  std::vector<double> u(n + 1, 0.0), v(m + 1, 0.0), minv(m + 1);
  std::vector<size_t> p(m + 1, 0), way(m + 1, 0);
  std::vector<char> used(m + 1);
  for (size_t i = 1; i <= n; ++i) {
    p[0] = i;
    size_t j0 = 0;
    std::fill(minv.begin(), minv.end(), Inf);
    std::fill(used.begin(), used.end(), 0);
    do {
      used[j0] = 1;
      const size_t i0 = p[j0];
      double delta = Inf;
      size_t j1 = 0;
      for (size_t j = 1; j <= m; ++j) {
        if (used[j]) continue;
        const double cur = a(i0, j) - u[i0] - v[j];
        if (cur < minv[j]) minv[j] = cur, way[j] = j0;
        if (minv[j] < delta) delta = minv[j], j1 = j;
      }
      for (size_t j = 0; j <= m; ++j) {
        if (used[j]) u[p[j]] += delta, v[j] -= delta;
        else minv[j] -= delta;
      }
      j0 = j1;
    } while (p[j0] != 0);
    do {
      const size_t j1 = way[j0];
      p[j0] = p[j1];
      j0 = j1;
    } while (j0 != 0);
  }
  std::vector<std::int64_t> ans(n, -1);
  for (size_t j = 1; j <= m; ++j)
    if (p[j] != 0) ans[p[j] - 1] = static_cast<std::int64_t>(j - 1);
  double total = 0.0;
  for (size_t i = 0; i < n; ++i) total += cost(static_cast<i64>(i), ans[i]);
  return {ans, total};
}

// 0/1 knapsack: (best value, chosen item indices ascending). Weights are non-negative integers.
inline std::tuple<double, std::vector<std::int64_t>> knapsack_01(std::span<const double> values, std::span<const std::int64_t> weights, std::int64_t capacity) {
  const std::size_t n = values.size();
  if (n == 0 || weights.size() != n || capacity < 0 || static_cast<double>(n) * static_cast<double>(capacity + 1) > 5e7) return {NaN, {}};
  for (std::size_t i = 0; i < n; ++i)
    if (!detail::dp::fin(values[i]) || weights[i] < 0) return {NaN, {}};
  const std::size_t cap = static_cast<std::size_t>(capacity);
  std::vector<double> best(cap + 1, 0.0);
  std::vector<unsigned char> take(n * (cap + 1), 0);
  for (std::size_t i = 0; i < n; ++i) {
    const std::size_t wi = static_cast<std::size_t>(weights[i]);
    for (std::size_t c = cap + 1; c-- > wi;) {
      const double cand = best[c - wi] + values[i];
      if (cand > best[c]) best[c] = cand, take[i * (cap + 1) + c] = 1;
    }
  }
  std::vector<std::int64_t> chosen;
  std::size_t c = cap;
  for (std::size_t i = n; i-- > 0;) {
    if (take[i * (cap + 1) + c]) chosen.push_back(static_cast<std::int64_t>(i)), c -= static_cast<std::size_t>(weights[i]);
  }
  std::reverse(chosen.begin(), chosen.end());
  return {best[cap], chosen};
}

// Unbounded knapsack: unlimited copies of each item, positive integer weights.
inline double unbounded_knapsack(std::span<const double> values, std::span<const std::int64_t> weights, std::int64_t capacity) {
  const std::size_t n = values.size();
  if (n == 0 || weights.size() != n || capacity < 0 || capacity > 100000000) return NaN;
  for (std::size_t i = 0; i < n; ++i)
    if (!detail::dp::fin(values[i]) || weights[i] < 1) return NaN;
  std::vector<double> best(static_cast<std::size_t>(capacity) + 1, 0.0);
  for (std::int64_t c = 1; c <= capacity; ++c)
    for (std::size_t i = 0; i < n; ++i)
      if (weights[i] <= c) best[static_cast<std::size_t>(c)] = std::max(best[static_cast<std::size_t>(c)], best[static_cast<std::size_t>(c - weights[i])] + values[i]);
  return best[static_cast<std::size_t>(capacity)];
}

// Fractional knapsack (items may be split): greedy by value density.
inline double fractional_knapsack(std::span<const double> values, std::span<const double> weights, double capacity) {
  const std::size_t n = values.size();
  if (n == 0 || weights.size() != n || !detail::dp::fin(capacity) || capacity < 0.0) return NaN;
  std::vector<std::size_t> idx(n);
  for (std::size_t i = 0; i < n; ++i) {
    if (!detail::dp::fin(values[i]) || !detail::dp::fin(weights[i]) || weights[i] <= 0.0) return NaN;
    idx[i] = i;
  }
  std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return values[a] * weights[b] > values[b] * weights[a]; });
  double total = 0.0, room = capacity;
  for (std::size_t i : idx) {
    if (room <= 0.0 || values[i] <= 0.0) break;
    const double take = std::min(room, weights[i]);
    total += values[i] * take / weights[i];
    room -= take;
  }
  return total;
}

// Fewest coins summing to amount; -1 when impossible or invalid.
inline std::int64_t coin_change_min(std::span<const std::int64_t> coins, std::int64_t amount) {
  if (amount < 0 || amount > 100000000) return -1;
  for (auto c : coins)
    if (c < 1) return -1;
  const std::int64_t big = std::numeric_limits<std::int64_t>::max();
  std::vector<std::int64_t> best(static_cast<std::size_t>(amount) + 1, big);
  best[0] = 0;
  for (std::int64_t a = 1; a <= amount; ++a)
    for (auto c : coins)
      if (c <= a && best[static_cast<std::size_t>(a - c)] != big) best[static_cast<std::size_t>(a)] = std::min(best[static_cast<std::size_t>(a)], best[static_cast<std::size_t>(a - c)] + 1);
  return best[static_cast<std::size_t>(amount)] == big ? -1 : best[static_cast<std::size_t>(amount)];
}

// Number of combinations (order ignored) of coins summing to amount; -1 on invalid input or overflow.
inline std::int64_t coin_change_ways(std::span<const std::int64_t> coins, std::int64_t amount) {
  if (amount < 0 || amount > 10000000) return -1;
  for (auto c : coins)
    if (c < 1) return -1;
  const std::uint64_t lim = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
  std::vector<std::uint64_t> ways(static_cast<std::size_t>(amount) + 1, 0);
  ways[0] = 1;
  for (auto c : coins)
    for (std::int64_t a = c; a <= amount; ++a) {
      const std::uint64_t add = ways[static_cast<std::size_t>(a - c)];
      if (ways[static_cast<std::size_t>(a)] > lim - add) return -1;
      ways[static_cast<std::size_t>(a)] += add;
    }
  return static_cast<std::int64_t>(ways[static_cast<std::size_t>(amount)]);
}

// Length of the longest strictly increasing subsequence (patience sorting, O(n log n)); NaN entries are skipped.
inline std::int64_t longest_increasing_subsequence_length(std::span<const double> xs) {
  std::vector<double> tails;
  for (double v : xs) {
    if (v != v) continue;
    auto it = std::lower_bound(tails.begin(), tails.end(), v);
    if (it == tails.end()) tails.push_back(v); else *it = v;
  }
  return static_cast<std::int64_t>(tails.size());
}

// Kadane's algorithm: (best sum, first index, last index) of a non-empty contiguous block; (NaN, -1, -1) for empty or NaN input.
inline std::tuple<double, std::int64_t, std::int64_t> max_subarray(std::span<const double> xs) {
  if (xs.empty()) return {NaN, -1, -1};
  for (double v : xs)
    if (!detail::dp::fin(v)) return {NaN, -1, -1};
  double best = xs[0], cur = xs[0];
  std::int64_t bs = 0, be = 0, cs = 0;
  for (std::size_t i = 1; i < xs.size(); ++i) {
    if (cur < 0.0) cur = xs[i], cs = static_cast<std::int64_t>(i);
    else cur += xs[i];
    if (cur > best) best = cur, bs = cs, be = static_cast<std::int64_t>(i);
  }
  return {best, bs, be};
}

inline bool subset_sum(std::span<const std::int64_t> values, std::int64_t target) {
  if (target < 0 || target > 50000000) return false;
  for (auto v : values)
    if (v < 0) return false;
  std::vector<char> reach(static_cast<std::size_t>(target) + 1, 0);
  reach[0] = 1;
  for (auto v : values) {
    if (v > target) continue;
    for (std::int64_t s = target; s >= v; --s)
      if (reach[static_cast<std::size_t>(s - v)]) reach[static_cast<std::size_t>(s)] = 1;
  }
  return reach[static_cast<std::size_t>(target)] != 0;
}

inline bool partition_equal_subsets(std::span<const std::int64_t> values) {
  std::int64_t total = 0;
  for (auto v : values) {
    if (v < 0) return false;
    total += v;
  }
  return total % 2 == 0 && subset_sum(values, total / 2);
}

namespace detail::dp {
inline std::int64_t first_fit(std::vector<double> sizes, double cap) {
  std::vector<double> bins;
  for (double s : sizes) {
    bool placed = false;
    for (double& b : bins)
      if (b + s <= cap + 1e-12 * cap) {
        b += s;
        placed = true;
        break;
      }
    if (!placed) bins.push_back(s);
  }
  return static_cast<std::int64_t>(bins.size());
}
inline bool sizes_ok(std::span<const double> sizes, double cap) {
  if (!fin(cap) || !(cap > 0.0)) return false;
  for (double s : sizes)
    if (!fin(s) || s < 0.0 || s > cap) return false;
  return true;
}
}  // namespace detail::dp

// Bin packing heuristics: number of bins used by first fit / first fit decreasing; -1 for invalid input (item larger than a bin).
inline std::int64_t bin_packing_first_fit(std::span<const double> sizes, double capacity) {
  if (!detail::dp::sizes_ok(sizes, capacity)) return -1;
  return detail::dp::first_fit(std::vector<double>(sizes.begin(), sizes.end()), capacity);
}
inline std::int64_t bin_packing_first_fit_decreasing(std::span<const double> sizes, double capacity) {
  if (!detail::dp::sizes_ok(sizes, capacity)) return -1;
  std::vector<double> s(sizes.begin(), sizes.end());
  std::sort(s.begin(), s.end(), [](double a, double b) { return a > b; });
  return detail::dp::first_fit(std::move(s), capacity);
}

// Minimum scalar multiplications to multiply a chain of matrices with dimensions dims[i] x dims[i+1].
inline double matrix_chain_order(std::span<const double> dims) {
  const std::size_t n = dims.size();
  if (n < 2 || n > 2000) return NaN;
  for (double d : dims)
    if (!detail::dp::fin(d) || d <= 0.0) return NaN;
  const std::size_t k = n - 1;
  std::vector<double> m(k * k, 0.0);
  for (std::size_t len = 2; len <= k; ++len)
    for (std::size_t i = 0; i + len <= k; ++i) {
      const std::size_t j = i + len - 1;
      double best = Inf;
      for (std::size_t s = i; s < j; ++s) best = std::min(best, m[i * k + s] + m[(s + 1) * k + j] + dims[i] * dims[s + 1] * dims[j + 1]);
      m[i * k + j] = best;
    }
  return m[0 * k + (k - 1)];
}

// Rod cutting: prices[i] is the price of a piece of length i+1; best revenue for a rod of length n <= prices.size().
inline double rod_cutting(std::span<const double> prices, std::int64_t n) {
  if (n < 0 || static_cast<std::size_t>(n) > prices.size() || n > 50000000) return NaN;
  for (double p : prices)
    if (!detail::dp::fin(p)) return NaN;
  std::vector<double> best(static_cast<std::size_t>(n) + 1, 0.0);
  for (std::int64_t len = 1; len <= n; ++len)
    for (std::int64_t cut = 1; cut <= len; ++cut)
      best[static_cast<std::size_t>(len)] = std::max(best[static_cast<std::size_t>(len)], prices[static_cast<std::size_t>(cut - 1)] + best[static_cast<std::size_t>(len - cut)]);
  return best[static_cast<std::size_t>(n)];
}

// Number of integer partitions p(n) (order ignored); -1 for n < 0 or n > 400 (overflow of int64 beyond that).
inline std::int64_t count_partitions(std::int64_t n) {
  if (n < 0 || n > 400) return -1;
  std::vector<std::uint64_t> p(static_cast<std::size_t>(n) + 1, 0);
  p[0] = 1;
  for (std::int64_t k = 1; k <= n; ++k)
    for (std::int64_t s = k; s <= n; ++s) p[static_cast<std::size_t>(s)] += p[static_cast<std::size_t>(s - k)];
  return static_cast<std::int64_t>(p[static_cast<std::size_t>(n)]);
}

// Minimum-cost monotone path (right/down) through a grid of non-negative or negative costs.
inline double min_path_sum_grid(const Matrix& grid) {
  if (grid.rows < 1 || grid.cols < 1 || grid.a.size() != static_cast<std::size_t>(grid.rows * grid.cols)) return NaN;
  for (double v : grid.a)
    if (!detail::dp::fin(v)) return NaN;
  std::vector<double> d(static_cast<std::size_t>(grid.cols), 0.0);
  for (i64 i = 0; i < grid.rows; ++i)
    for (i64 j = 0; j < grid.cols; ++j) {
      const auto uj = static_cast<std::size_t>(j);
      if (i == 0 && j == 0) d[uj] = grid(0, 0);
      else if (i == 0) d[uj] = d[uj - 1] + grid(i, j);
      else if (j == 0) d[uj] = d[uj] + grid(i, j);
      else d[uj] = std::min(d[uj], d[uj - 1]) + grid(i, j);
    }
  return d[static_cast<std::size_t>(grid.cols - 1)];
}

// ---- graph problems on dense weight matrices (Inf = no edge) ----
namespace detail::dp {
inline bool weights_ok(const Matrix& w, bool allow_inf, bool allow_neg) {
  if (!square(w) || w.rows > 3000) return false;
  for (double v : w.a) {
    if (v != v) return false;
    if (!allow_inf && !fin(v)) return false;
    if (v == -Inf) return false;
    if (!allow_neg && v < 0.0) return false;
  }
  return true;
}
inline double tour_length(const Matrix& d, const std::vector<std::int64_t>& t) {
  double s = 0.0;
  for (std::size_t i = 0; i < t.size(); ++i) s += d(t[i], t[(i + 1) % t.size()]);
  return s;
}
}  // namespace detail::dp

// All-pairs shortest paths (Floyd-Warshall, negative edges allowed); all-NaN matrix if a negative cycle exists.
inline Matrix floyd_warshall(const Matrix& w) {
  if (!detail::dp::weights_ok(w, true, true)) return Matrix{};
  const i64 n = w.rows;
  Matrix d = w;
  for (i64 i = 0; i < n; ++i) d(i, i) = std::min(d(i, i), 0.0);
  for (i64 k = 0; k < n; ++k)
    for (i64 i = 0; i < n; ++i) {
      if (d(i, k) == Inf) continue;
      for (i64 j = 0; j < n; ++j) {
        const double c = d(i, k) + d(k, j);
        if (c < d(i, j)) d(i, j) = c;
      }
    }
  for (i64 i = 0; i < n; ++i)
    if (d(i, i) < 0.0) return Matrix::nan_matrix(n, n);
  return d;
}

// Single-source shortest paths on a dense graph with non-negative weights (O(n^2)); Inf = unreachable.
inline std::vector<double> dijkstra_dense(const Matrix& w, std::int64_t source) {
  if (!detail::dp::weights_ok(w, true, false) || source < 0 || source >= w.rows) return {};
  const std::size_t n = static_cast<std::size_t>(w.rows);
  std::vector<double> dist(n, Inf);
  std::vector<char> done(n, 0);
  dist[static_cast<std::size_t>(source)] = 0.0;
  for (std::size_t it = 0; it < n; ++it) {
    std::size_t u = n;
    for (std::size_t i = 0; i < n; ++i)
      if (!done[i] && (u == n || dist[i] < dist[u])) u = i;
    if (u == n || dist[u] == Inf) break;
    done[u] = 1;
    for (std::size_t v = 0; v < n; ++v) {
      const double c = dist[u] + w(static_cast<i64>(u), static_cast<i64>(v));
      if (!done[v] && c < dist[v]) dist[v] = c;
    }
  }
  return dist;
}

// Prim's algorithm on an undirected graph given by a symmetric weight matrix (Inf = no edge); NaN if disconnected.
inline double minimum_spanning_tree_weight(const Matrix& w) {
  if (!detail::dp::weights_ok(w, true, true)) return NaN;
  const std::size_t n = static_cast<std::size_t>(w.rows);
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < i; ++j)
      if (w(static_cast<i64>(i), static_cast<i64>(j)) != w(static_cast<i64>(j), static_cast<i64>(i))) return NaN;
  std::vector<double> key(n, Inf);
  std::vector<char> in(n, 0);
  key[0] = 0.0;
  double total = 0.0;
  for (std::size_t it = 0; it < n; ++it) {
    std::size_t u = n;
    for (std::size_t i = 0; i < n; ++i)
      if (!in[i] && (u == n || key[i] < key[u])) u = i;
    if (u == n || key[u] == Inf) return NaN;
    in[u] = 1;
    total += key[u];
    for (std::size_t v = 0; v < n; ++v)
      if (!in[v] && w(static_cast<i64>(u), static_cast<i64>(v)) < key[v]) key[v] = w(static_cast<i64>(u), static_cast<i64>(v));
  }
  return total;
}

// Maximum flow by Edmonds-Karp on a dense capacity matrix (capacities >= 0, finite).
inline double max_flow_dense(const Matrix& capacity, std::int64_t source, std::int64_t sink) {
  if (!detail::dp::weights_ok(capacity, false, false) || capacity.rows > 600 || source < 0 || sink < 0 || source >= capacity.rows || sink >= capacity.rows || source == sink)
    return NaN;
  const std::size_t n = static_cast<std::size_t>(capacity.rows);
  Matrix r = capacity;
  double flow = 0.0;
  std::vector<std::int64_t> parent(n);
  for (int guard = 0; guard < 100000000; ++guard) {
    std::fill(parent.begin(), parent.end(), -1);
    parent[static_cast<std::size_t>(source)] = source;
    std::vector<std::size_t> q{static_cast<std::size_t>(source)};
    for (std::size_t h = 0; h < q.size() && parent[static_cast<std::size_t>(sink)] < 0; ++h)
      for (std::size_t v = 0; v < n; ++v)
        if (parent[v] < 0 && r(static_cast<i64>(q[h]), static_cast<i64>(v)) > 0.0) parent[v] = static_cast<std::int64_t>(q[h]), q.push_back(v);
    if (parent[static_cast<std::size_t>(sink)] < 0) break;
    double push = Inf;
    for (std::int64_t v = sink; v != source; v = parent[static_cast<std::size_t>(v)]) push = std::min(push, r(parent[static_cast<std::size_t>(v)], v));
    for (std::int64_t v = sink; v != source; v = parent[static_cast<std::size_t>(v)]) {
      r(parent[static_cast<std::size_t>(v)], v) -= push;
      r(v, parent[static_cast<std::size_t>(v)]) += push;
    }
    flow += push;
  }
  return flow;
}

// Nearest-neighbour tour heuristic on a distance matrix: (tour starting at `start`, closed tour length).
inline std::tuple<std::vector<std::int64_t>, double> tsp_nearest_neighbor(const Matrix& dist, std::int64_t start) {
  if (!detail::dp::weights_ok(dist, false, false) || dist.rows > 2000 || start < 0 || start >= dist.rows) return {{}, NaN};
  const std::size_t n = static_cast<std::size_t>(dist.rows);
  std::vector<char> seen(n, 0);
  std::vector<std::int64_t> tour{start};
  seen[static_cast<std::size_t>(start)] = 1;
  while (tour.size() < n) {
    const std::int64_t cur = tour.back();
    std::int64_t nxt = -1;
    for (std::size_t j = 0; j < n; ++j)
      if (!seen[j] && (nxt < 0 || dist(cur, static_cast<i64>(j)) < dist(cur, nxt))) nxt = static_cast<std::int64_t>(j);
    seen[static_cast<std::size_t>(nxt)] = 1;
    tour.push_back(nxt);
  }
  return {tour, detail::dp::tour_length(dist, tour)};
}

// 2-opt local search starting from the nearest-neighbour tour: (tour starting at `start`, closed tour length).
inline std::tuple<std::vector<std::int64_t>, double> tsp_two_opt(const Matrix& dist, std::int64_t start) {
  auto [tour, len] = tsp_nearest_neighbor(dist, start);
  if (tour.empty()) return {{}, NaN};
  const std::size_t n = tour.size();
  bool improved = true;
  for (int pass = 0; improved && pass < 10000; ++pass) {
    improved = false;
    for (std::size_t i = 1; i + 1 < n; ++i)
      for (std::size_t j = i + 1; j < n; ++j) {
        const std::int64_t a = tour[i - 1], b = tour[i], c = tour[j], d = tour[(j + 1) % n];
        const double delta = dist(a, c) + dist(b, d) - dist(a, b) - dist(c, d);
        if (delta < -1e-12) {
          std::reverse(tour.begin() + static_cast<std::ptrdiff_t>(i), tour.begin() + static_cast<std::ptrdiff_t>(j) + 1);
          improved = true;
        }
      }
  }
  return {tour, detail::dp::tour_length(dist, tour)};
}

// Exact travelling salesman by Held-Karp dynamic programming (n <= 16): (optimal tour starting at city 0, length).
inline std::tuple<std::vector<std::int64_t>, double> tsp_held_karp(const Matrix& dist) {
  if (!detail::dp::weights_ok(dist, false, false) || dist.rows > 16) return {{}, NaN};
  const std::size_t n = static_cast<std::size_t>(dist.rows);
  if (n == 1) return {{0}, 0.0};
  const std::size_t m = n - 1, full = std::size_t(1) << m;
  std::vector<double> dp(full * m, Inf);
  std::vector<signed char> par(full * m, -1);
  for (std::size_t j = 0; j < m; ++j) dp[(std::size_t(1) << j) * m + j] = dist(0, static_cast<i64>(j + 1));
  for (std::size_t mask = 1; mask < full; ++mask)
    for (std::size_t j = 0; j < m; ++j) {
      if (!(mask >> j & 1) || dp[mask * m + j] == Inf) continue;
      for (std::size_t k = 0; k < m; ++k) {
        if (mask >> k & 1) continue;
        const std::size_t nm = mask | (std::size_t(1) << k);
        const double c = dp[mask * m + j] + dist(static_cast<i64>(j + 1), static_cast<i64>(k + 1));
        if (c < dp[nm * m + k]) dp[nm * m + k] = c, par[nm * m + k] = static_cast<signed char>(j);
      }
    }
  double best = Inf;
  std::size_t last = 0;
  for (std::size_t j = 0; j < m; ++j) {
    const double c = dp[(full - 1) * m + j] + dist(static_cast<i64>(j + 1), 0);
    if (c < best) best = c, last = j;
  }
  std::vector<std::int64_t> tour;
  std::size_t mask = full - 1;
  for (std::size_t j = last;;) {
    tour.push_back(static_cast<std::int64_t>(j + 1));
    const signed char p = par[mask * m + j];
    mask &= ~(std::size_t(1) << j);
    if (p < 0) break;
    j = static_cast<std::size_t>(p);
  }
  tour.push_back(0);
  std::reverse(tour.begin(), tour.end());
  return {tour, best};
}

}  // namespace scrub::math
