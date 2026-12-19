// Polynomial toolkit: evaluation, fitting, arithmetic, calculus, roots, root counting, orthogonal polynomial families,
// basis conversions, Pade approximants, Bezier/Bernstein helpers.
//
// Conventions
//  * A polynomial is a series of coefficients, HIGHEST degree first (numpy.polyfit / numpy.polyval convention):
//    {2, 0, -1} is 2x^2 - 1. Leading zeros are allowed; functions that return a polynomial strip them (the zero polynomial is {0})
//    unless the description says the length is fixed.
//  * Coefficients of orthogonal-basis SERIES (Chebyshev, Legendre, Hermite, Laguerre) and Taylor coefficient lists are LOWEST
//    order first: {c0, c1, c2} means c0 P0 + c1 P1 + c2 P2 (numpy.polynomial convention).
//  * No exceptions. Empty input, size mismatches and domain errors give an empty vector / NaN; ill-posed numerics give NaN.
//
// Callable-template API for the future compiler (not catalogued; they need a callback): none in this header. Everything here
// works on coefficient series.
#pragma once
#include "../core.hpp"
#include "linalg_decomp.hpp"

#include <numeric>

namespace scrub::math {

namespace detail::poly {

using f64 = double;
using i64 = std::int64_t;

inline constexpr std::size_t kMaxLen = 4'000'000;   // sanity bound for results grown by multiplication / composition
inline constexpr i64 kMaxOrder = 1000;              // bound on orthogonal-family degree for coefficient tables

inline bool pfinite(Span p) {
  for (f64 v : p) if (!is_finite(v)) return false;
  return true;
}

// Index of the first non-zero coefficient (p.size() when all are zero).
inline std::size_t plead(Span p) {
  std::size_t i = 0;
  while (i < p.size() && p[i] == 0.0) ++i;
  return i;
}

// Canonical form: leading exact zeros removed, one coefficient kept ({0} is the zero polynomial). Empty stays empty.
inline Vec pnorm(Vec v) {
  if (v.empty()) return v;
  std::size_t i = plead(v);
  if (i >= v.size()) return Vec{0.0};
  if (i) v.erase(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(i));
  return v;
}

// View without leading zeros (a single zero for the zero polynomial). Requires p non-empty.
inline Span ptrim(Span p) {
  std::size_t i = plead(p);
  if (i >= p.size()) return p.subspan(p.size() - 1);
  return p.subspan(i);
}

inline bool pzero(Span p) { return plead(p) >= p.size(); }

inline f64 phorner(Span p, f64 x) {
  f64 r = 0.0;
  for (f64 c : p) r = r * x + c;
  return r;
}

// ---- tiny complex helpers (avoid <complex> for compile time) ----
struct PCx {
  f64 re = 0.0, im = 0.0;
};
inline PCx operator+(PCx a, PCx b) { return {a.re + b.re, a.im + b.im}; }
inline PCx operator-(PCx a, PCx b) { return {a.re - b.re, a.im - b.im}; }
inline PCx operator*(PCx a, PCx b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
inline f64 pcabs(PCx a) { return std::hypot(a.re, a.im); }
inline PCx operator/(PCx a, PCx b) {
  if (std::fabs(b.re) >= std::fabs(b.im)) {
    f64 r = b.im / b.re, d = b.re + b.im * r;
    return {(a.re + a.im * r) / d, (a.im - a.re * r) / d};
  }
  f64 r = b.re / b.im, d = b.re * r + b.im;
  return {(a.re * r + a.im) / d, (a.im * r - a.re) / d};
}
// p(z) and p'(z) in one Horner sweep
inline PCx phorner_c(Span p, PCx z, PCx* deriv = nullptr) {
  PCx r{0.0, 0.0}, d{0.0, 0.0};
  for (f64 c : p) {
    d = d * z + r;
    r = r * z + PCx{c, 0.0};
  }
  if (deriv) *deriv = d;
  return r;
}

// Long division a / b (leading zeros are ptrim first). False when b is the zero polynomial.
// r has length max(deg b, 1) before trimming and is returned with leading zeros stripped.
inline bool pdivmod(Span a_in, Span b_in, Vec& q, Vec& r) {
  if (a_in.empty() || b_in.empty() || pzero(b_in)) return false;
  Span a = ptrim(a_in), b = ptrim(b_in);
  if (a.size() < b.size()) {
    q = Vec{0.0};
    r = pnorm(Vec(a.begin(), a.end()));
    return true;
  }
  std::size_t nq = a.size() - b.size() + 1;
  Vec u(a.begin(), a.end());
  q.assign(nq, 0.0);
  for (std::size_t i = 0; i < nq; ++i) {
    f64 c = u[i] / b[0];
    q[i] = c;
    for (std::size_t j = 1; j < b.size(); ++j) u[i + j] -= c * b[j];
    u[i] = 0.0;
  }
  r = pnorm(Vec(u.begin() + static_cast<std::ptrdiff_t>(nq), u.end()));
  if (r.empty()) r = Vec{0.0};
  return true;
}

inline Vec pderiv(Span p) {
  Span t = ptrim(p);
  std::size_t n = t.size();
  if (n <= 1) return Vec{0.0};
  Vec d(n - 1);
  for (std::size_t i = 0; i + 1 < n; ++i) d[i] = t[i] * static_cast<f64>(n - 1 - i);
  return pnorm(std::move(d));
}

inline Vec pmul(Span a, Span b) {
  if (a.empty() || b.empty()) return {};
  Vec r(a.size() + b.size() - 1, 0.0);
  for (std::size_t i = 0; i < a.size(); ++i) {
    f64 ai = a[i];
    for (std::size_t j = 0; j < b.size(); ++j) r[i + j] += ai * b[j];
  }
  return r;
}

inline f64 pmaxabs(Span p) {
  f64 m = 0.0;
  for (f64 v : p) m = std::fmax(m, std::fabs(v));
  return m;
}

// ---- dense LU determinant (row-major n x n, destroyed) ----
inline f64 pdet_lu(std::vector<f64>& a, std::size_t n) {
  f64 det = 1.0;
  for (std::size_t k = 0; k < n; ++k) {
    std::size_t piv = k;
    f64 big = std::fabs(a[k * n + k]);
    for (std::size_t i = k + 1; i < n; ++i)
      if (std::fabs(a[i * n + k]) > big) big = std::fabs(a[i * n + k]), piv = i;
    if (big == 0.0) return 0.0;
    if (piv != k) {
      for (std::size_t j = 0; j < n; ++j) std::swap(a[k * n + j], a[piv * n + j]);
      det = -det;
    }
    det *= a[k * n + k];
    for (std::size_t i = k + 1; i < n; ++i) {
      f64 f = a[i * n + k] / a[k * n + k];
      if (f == 0.0) continue;
      for (std::size_t j = k + 1; j < n; ++j) a[i * n + j] -= f * a[k * n + j];
    }
  }
  return det;
}

// Gaussian elimination with partial pivoting; false when singular. a is n x n row-major, b length n; solution in b.
inline bool psolve(std::vector<f64>& a, std::vector<f64>& b, std::size_t n) {
  for (std::size_t k = 0; k < n; ++k) {
    std::size_t piv = k;
    f64 big = std::fabs(a[k * n + k]);
    for (std::size_t i = k + 1; i < n; ++i)
      if (std::fabs(a[i * n + k]) > big) big = std::fabs(a[i * n + k]), piv = i;
    if (!(big > 0.0) || !is_finite(big)) return false;
    if (piv != k) {
      for (std::size_t j = 0; j < n; ++j) std::swap(a[k * n + j], a[piv * n + j]);
      std::swap(b[k], b[piv]);
    }
    for (std::size_t i = k + 1; i < n; ++i) {
      f64 f = a[i * n + k] / a[k * n + k];
      if (f == 0.0) continue;
      for (std::size_t j = k; j < n; ++j) a[i * n + j] -= f * a[k * n + j];
      b[i] -= f * b[k];
    }
  }
  for (std::size_t kk = n; kk-- > 0;) {
    f64 s = b[kk];
    for (std::size_t j = kk + 1; j < n; ++j) s -= a[kk * n + j] * b[j];
    b[kk] = s / a[kk * n + kk];
  }
  return true;
}

// ---- Householder least squares ----
struct PLsOut {
  bool ok = false;
  Vec coef;               // unscaled coefficients, same column order as the design matrix
  Vec scale;              // column norms that were divided out
  std::vector<f64> R;     // m x m upper-triangular factor of the SCALED design matrix (row-major)
};

// Solves min ||A c - b|| for the n x m row-major A (n >= m). Columns are scaled to unit norm first (as numpy.polyfit does);
// `ridge` > 0 appends sqrt(ridge) * I rows on the scaled columns (except the last one when skip_last). Rank deficiency => ok=false.
inline PLsOut pls_scaled(std::vector<f64> A, i64 n, i64 m, std::vector<f64> b, f64 ridge = 0.0, bool skip_last = false) {
  PLsOut o;
  if (n < m || m < 1) return o;
  std::size_t N = static_cast<std::size_t>(n), M = static_cast<std::size_t>(m);
  o.scale.assign(M, 0.0);
  for (std::size_t i = 0; i < N; ++i)
    for (std::size_t j = 0; j < M; ++j) o.scale[j] += A[i * M + j] * A[i * M + j];
  for (std::size_t j = 0; j < M; ++j) {
    o.scale[j] = std::sqrt(o.scale[j]);
    if (!(o.scale[j] > 0.0) || !is_finite(o.scale[j])) return o;
  }
  for (std::size_t i = 0; i < N; ++i)
    for (std::size_t j = 0; j < M; ++j) A[i * M + j] /= o.scale[j];
  std::size_t rows = N;
  if (ridge > 0.0) {
    f64 s = std::sqrt(ridge);
    std::size_t cnt = skip_last ? M - 1 : M;
    A.resize((N + cnt) * M, 0.0);
    b.resize(N + cnt, 0.0);
    for (std::size_t j = 0; j < cnt; ++j) A[(N + j) * M + j] = s;
    rows = N + cnt;
  }
  std::vector<f64> R(M * M, 0.0);
  for (std::size_t k = 0; k < M; ++k) {
    f64 nrm2 = 0.0;
    for (std::size_t i = k; i < rows; ++i) nrm2 += A[i * M + k] * A[i * M + k];
    f64 nrm = std::sqrt(nrm2);
    if (!(nrm > 0.0) || !is_finite(nrm)) return o;
    f64 akk = A[k * M + k];
    f64 alpha = akk > 0.0 ? -nrm : nrm;
    f64 v0 = akk - alpha;
    f64 vn2 = v0 * v0;
    for (std::size_t i = k + 1; i < rows; ++i) vn2 += A[i * M + k] * A[i * M + k];
    if (vn2 > 0.0) {
      for (std::size_t j = k + 1; j < M; ++j) {
        f64 s = v0 * A[k * M + j];
        for (std::size_t i = k + 1; i < rows; ++i) s += A[i * M + k] * A[i * M + j];
        f64 f = 2.0 * s / vn2;
        A[k * M + j] -= f * v0;
        for (std::size_t i = k + 1; i < rows; ++i) A[i * M + j] -= f * A[i * M + k];
      }
      f64 s = v0 * b[k];
      for (std::size_t i = k + 1; i < rows; ++i) s += A[i * M + k] * b[i];
      f64 f = 2.0 * s / vn2;
      b[k] -= f * v0;
      for (std::size_t i = k + 1; i < rows; ++i) b[i] -= f * A[i * M + k];
    }
    R[k * M + k] = alpha;
    for (std::size_t j = k + 1; j < M; ++j) R[k * M + j] = A[k * M + j];
  }
  f64 tol = static_cast<f64>(n) * 2.220446049250313e-16;
  for (std::size_t k = 0; k < M; ++k)
    if (!(std::fabs(R[k * M + k]) > tol)) return o;
  Vec c(M, 0.0);
  for (std::size_t kk = M; kk-- > 0;) {
    f64 s = b[kk];
    for (std::size_t j = kk + 1; j < M; ++j) s -= R[kk * M + j] * c[j];
    c[kk] = s / R[kk * M + kk];
  }
  o.coef.resize(M);
  for (std::size_t j = 0; j < M; ++j) o.coef[j] = c[j] / o.scale[j];
  o.R = std::move(R);
  o.ok = true;
  for (f64 v : o.coef) if (!is_finite(v)) o.ok = false;
  return o;
}

// Vandermonde-based polynomial fit; w (optional, may be empty) multiplies the residuals like numpy.polyfit's w.
inline PLsOut pfit(Span x, Span y, Span w, i64 degree, f64 ridge = 0.0) {
  PLsOut bad;
  i64 n = static_cast<i64>(x.size());
  if (x.size() != y.size() || degree < 0 || degree > 500 || n < degree + 1) return bad;
  if (!w.empty() && w.size() != x.size()) return bad;
  if (!(ridge >= 0.0) || !is_finite(ridge)) return bad;
  if (!pfinite(x) || !pfinite(y) || !pfinite(w)) return bad;
  i64 m = degree + 1;
  if (static_cast<double>(n) * static_cast<double>(m) > 2.0e7) return bad;
  std::vector<f64> A(static_cast<std::size_t>(n * m)), b(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) {
    f64 wi = w.empty() ? 1.0 : w[static_cast<std::size_t>(i)];
    f64 pw = 1.0;
    for (i64 j = m - 1; j >= 0; --j) {
      A[static_cast<std::size_t>(i * m + j)] = pw * wi;
      pw *= x[static_cast<std::size_t>(i)];
    }
    b[static_cast<std::size_t>(i)] = y[static_cast<std::size_t>(i)] * wi;
  }
  return pls_scaled(std::move(A), n, m, std::move(b), ridge, true);
}

inline f64 prss(Span p, Span x, Span y) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < x.size(); ++i) {
    f64 r = y[i] - phorner(p, x[i]);
    s += r * r;
  }
  return s;
}

inline f64 ptss(Span y) {
  f64 mean = 0.0;
  for (f64 v : y) mean += v;
  mean /= static_cast<f64>(y.size());
  f64 s = 0.0;
  for (f64 v : y) s += (v - mean) * (v - mean);
  return s;
}

// ---- orthogonal families: P_{k+1} = (A_k x + B_k) P_k - C_k P_{k-1}, P_0 = 1, P_1 = A_0 x + B_0 ----
enum class PFam { ChebT, ChebU, Legendre, HermiteP, HermiteE, Laguerre };

inline void pfam_rec(PFam f, i64 k, f64& A, f64& B, f64& C) {
  f64 kk = static_cast<f64>(k);
  B = 0.0;
  switch (f) {
    case PFam::ChebT: A = k == 0 ? 1.0 : 2.0; C = k == 0 ? 0.0 : 1.0; break;
    case PFam::ChebU: A = 2.0; C = k == 0 ? 0.0 : 1.0; break;
    case PFam::Legendre: A = (2.0 * kk + 1.0) / (kk + 1.0); C = kk / (kk + 1.0); break;
    case PFam::HermiteP: A = 2.0; C = 2.0 * kk; break;
    case PFam::HermiteE: A = 1.0; C = kk; break;
    case PFam::Laguerre: A = -1.0 / (kk + 1.0); B = (2.0 * kk + 1.0) / (kk + 1.0); C = kk / (kk + 1.0); break;
  }
}

inline f64 pfam_value(PFam f, i64 n, f64 x) {
  if (n < 0) return NaN;
  f64 pm = 1.0;
  if (n == 0) return pm;
  f64 A, B, C;
  pfam_rec(f, 0, A, B, C);
  f64 p = A * x + B;
  for (i64 k = 1; k < n; ++k) {
    pfam_rec(f, k, A, B, C);
    f64 pn = (A * x + B) * p - C * pm;
    pm = p;
    p = pn;
  }
  return p;
}

// Clenshaw evaluation of sum c_k P_k(x), c lowest order first.
inline f64 pclenshaw(PFam f, Span c, f64 x) {
  if (c.empty()) return NaN;
  f64 b1 = 0.0, b2 = 0.0;
  for (std::size_t kk = c.size(); kk-- > 0;) {
    f64 A, B, C;
    pfam_rec(f, static_cast<i64>(kk), A, B, C);
    f64 C1, A1, B1;
    pfam_rec(f, static_cast<i64>(kk) + 1, A1, B1, C1);
    f64 b0 = c[kk] + (A * x + B) * b1 - C1 * b2;
    b2 = b1;
    b1 = b0;
  }
  return b1;
}

// Ascending-power coefficient tables P_0..P_n (each of length k+1).
inline std::vector<Vec> pfam_tables(PFam f, i64 n) {
  std::vector<Vec> t(static_cast<std::size_t>(n) + 1);
  t[0] = Vec{1.0};
  if (n == 0) return t;
  f64 A, B, C;
  pfam_rec(f, 0, A, B, C);
  t[1] = Vec{B, A};
  for (i64 k = 1; k < n; ++k) {
    pfam_rec(f, k, A, B, C);
    const Vec& p = t[static_cast<std::size_t>(k)];
    const Vec& pm = t[static_cast<std::size_t>(k) - 1];
    Vec& q = t[static_cast<std::size_t>(k) + 1];
    q.assign(static_cast<std::size_t>(k) + 2, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i) {
      q[i] += B * p[i];
      q[i + 1] += A * p[i];
    }
    for (std::size_t i = 0; i < pm.size(); ++i) q[i] -= C * pm[i];
  }
  return t;
}

inline Vec pfam_coeffs(PFam f, i64 n) {
  if (n < 0 || n > kMaxOrder) return {};
  auto t = pfam_tables(f, n);
  Vec r(t.back().rbegin(), t.back().rend());
  return r;
}

// series sum c_k P_k as a highest-first monomial polynomial
inline Vec pfam_to_poly(PFam f, Span c) {
  if (c.empty() || c.size() > static_cast<std::size_t>(kMaxOrder)) return {};
  if (!pfinite(c)) return Vec(c.size(), NaN);
  auto t = pfam_tables(f, static_cast<i64>(c.size()) - 1);
  Vec asc(c.size(), 0.0);
  for (std::size_t k = 0; k < c.size(); ++k)
    for (std::size_t i = 0; i < t[k].size(); ++i) asc[i] += c[k] * t[k][i];
  Vec hi(asc.rbegin(), asc.rend());
  return pnorm(std::move(hi));
}

// monomial polynomial (highest first) as a series sum c_k P_k, c lowest first, length deg+1
inline Vec pfam_from_poly(PFam f, Span p) {
  if (p.empty()) return {};
  Span t = ptrim(p);
  if (t.size() > static_cast<std::size_t>(kMaxOrder)) return {};
  if (!pfinite(t)) return Vec(t.size(), NaN);
  std::size_t n = t.size() - 1;
  auto tab = pfam_tables(f, static_cast<i64>(n));
  Vec r(t.rbegin(), t.rend());  // ascending
  Vec c(n + 1, 0.0);
  for (std::size_t kk = n + 1; kk-- > 0;) {
    f64 ck = r[kk] / tab[kk][kk];
    c[kk] = ck;
    for (std::size_t i = 0; i <= kk; ++i) r[i] -= ck * tab[kk][i];
  }
  return c;
}

// ---- Sturm machinery ----
inline int psign_var(const std::vector<f64>& v) {
  int cnt = 0, last = 0;
  for (f64 x : v) {
    int s = x > 0 ? 1 : (x < 0 ? -1 : 0);
    if (s == 0) continue;
    if (last != 0 && s != last) ++cnt;
    last = s;
  }
  return cnt;
}

// scale by a power of two so that max |coef| is in [1, 2): exact in floating point, so exact roots keep evaluating to exactly 0
inline void pscale2(Vec& v) {
  f64 m = pmaxabs(v);
  if (!(m > 0.0) || !is_finite(m)) return;
  int e = std::ilogb(m);
  for (f64& x : v) x = std::ldexp(x, -e);
}

inline std::vector<Vec> psturm_chain(Span p) {
  std::vector<Vec> ch;
  Span t = ptrim(p);
  Vec p0(t.begin(), t.end());
  pscale2(p0);
  Vec p1 = pderiv(p0);
  if (pzero(p1)) return ch;
  pscale2(p1);
  ch.push_back(p0);
  ch.push_back(p1);
  while (ch.back().size() > 1) {
    Vec q, r;
    if (!pdivmod(ch[ch.size() - 2], ch.back(), q, r)) break;
    // drop numerically-zero leading terms (everything is scaled to max |coef| in [1, 2))
    std::size_t i = 0;
    while (i < r.size() && std::fabs(r[i]) <= 1e-12) ++i;
    if (i >= r.size()) break;
    r.erase(r.begin(), r.begin() + static_cast<std::ptrdiff_t>(i));
    for (f64& v : r) v = -v;
    pscale2(r);
    ch.push_back(std::move(r));
  }
  return ch;
}

inline int psturm_sign(const Vec& q, f64 x) {
  f64 v;
  if (std::isinf(x)) {
    f64 lead = q[0];
    bool odd = (q.size() - 1) % 2 == 1;
    v = (x < 0 && odd) ? -lead : lead;
  } else {
    v = phorner(q, x);
  }
  return v > 0 ? 1 : (v < 0 ? -1 : 0);
}

inline int psturm_var(const std::vector<Vec>& ch, f64 x) {
  std::vector<f64> sg;
  sg.reserve(ch.size());
  for (const Vec& q : ch) sg.push_back(static_cast<f64>(psturm_sign(q, x)));
  return psign_var(sg);
}

// ---- complex roots ----
inline void psort_roots(Vec& re, Vec& im) {
  std::size_t n = re.size();
  std::vector<std::size_t> idx(n);
  std::iota(idx.begin(), idx.end(), std::size_t{0});
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) {
    if (re[a] != re[b]) return re[a] < re[b];
    return im[a] < im[b];
  });
  Vec r2(n), i2(n);
  for (std::size_t k = 0; k < n; ++k) r2[k] = re[idx[k]], i2[k] = im[idx[k]];
  re = std::move(r2);
  im = std::move(i2);
}

inline f64 pbinom(i64 n, i64 k) {
  if (k < 0 || k > n) return 0.0;
  k = std::min(k, n - k);
  f64 r = 1.0;
  for (i64 i = 1; i <= k; ++i) r = r * static_cast<f64>(n - k + i) / static_cast<f64>(i);
  return r < 1e15 ? std::round(r) : r;
}

}  // namespace detail::poly

// ============================================================================================================
// Evaluation
// ============================================================================================================

inline double polyval(std::span<const double> p, double x) {
  if (p.empty()) return NaN;
  return detail::poly::phorner(p, x);
}

inline std::vector<double> polyval_many(std::span<const double> p, std::span<const double> xs) {
  if (p.empty()) return {};
  Vec r(xs.size());
  for (std::size_t i = 0; i < xs.size(); ++i) r[i] = detail::poly::phorner(p, xs[i]);
  return r;
}

inline std::tuple<double, double> polyval_complex(std::span<const double> p, double re, double im) {
  if (p.empty()) return {NaN, NaN};
  auto v = detail::poly::phorner_c(p, detail::poly::PCx{re, im});
  return {v.re, v.im};
}

// [p(x), p'(x), ..., p^(k)(x)] by repeated synthetic division (Taylor coefficients times factorials).
inline std::vector<double> polyval_derivs(std::span<const double> p, double x, std::int64_t k) {
  if (p.empty() || k < 0 || k > 100000) return {};
  std::size_t n = p.size();
  Vec a(p.begin(), p.end());
  Vec out(static_cast<std::size_t>(k) + 1, 0.0);
  f64 fact = 1.0;
  for (std::size_t j = 0; j <= static_cast<std::size_t>(k); ++j) {
    if (j >= n) break;
    std::size_t len = n - j;
    for (std::size_t i = 1; i < len; ++i) a[i] += x * a[i - 1];
    if (j > 0) fact *= static_cast<f64>(j);
    out[j] = a[len - 1] * fact;
  }
  return out;
}

// Synthetic-division table: b_0 = a_0, b_i = a_i + x b_{i-1}. The first n entries are the quotient of p by (x - x0),
// the last entry is the remainder p(x0).
inline std::vector<double> horner_steps(std::span<const double> p, double x) {
  if (p.empty()) return {};
  Vec b(p.begin(), p.end());
  for (std::size_t i = 1; i < b.size(); ++i) b[i] += x * b[i - 1];
  return b;
}

inline scrub::Matrix polyvalm(std::span<const double> p, const scrub::Matrix& a) {
  if (p.empty() || a.rows != a.cols || a.rows < 1 || a.a.size() != static_cast<std::size_t>(a.rows * a.cols) || a.rows > 2000)
    return Matrix{};
  std::size_t n = static_cast<std::size_t>(a.rows);
  Matrix r(a.rows, a.cols, 0.0);
  Matrix t(a.rows, a.cols, 0.0);
  for (f64 c : p) {
    // r = r * A + c I
    std::fill(t.a.begin(), t.a.end(), 0.0);
    for (std::size_t i = 0; i < n; ++i)
      for (std::size_t k = 0; k < n; ++k) {
        f64 rik = r.a[i * n + k];
        if (rik == 0.0) continue;
        for (std::size_t j = 0; j < n; ++j) t.a[i * n + j] += rik * a.a[k * n + j];
      }
    for (std::size_t i = 0; i < n; ++i) t.a[i * n + i] += c;
    std::swap(r.a, t.a);
  }
  return r;
}

// ============================================================================================================
// Fitting and regression diagnostics
// ============================================================================================================

inline std::vector<double> polyfit(std::span<const double> x, std::span<const double> y, std::int64_t degree) {
  auto o = detail::poly::pfit(x, y, {}, degree);
  return o.ok ? o.coef : Vec{};
}

inline std::vector<double> polyfit_weighted(std::span<const double> x, std::span<const double> y, std::span<const double> w,
                                            std::int64_t degree) {
  if (w.size() != x.size()) return {};
  auto o = detail::poly::pfit(x, y, w, degree);
  return o.ok ? o.coef : Vec{};
}

inline std::vector<double> polyfit_ridge(std::span<const double> x, std::span<const double> y, std::int64_t degree, double penalty) {
  auto o = detail::poly::pfit(x, y, {}, degree, penalty);
  return o.ok ? o.coef : Vec{};
}

inline std::tuple<std::vector<double>, double, double> polyfit_with_stats(std::span<const double> x, std::span<const double> y,
                                                                           std::int64_t degree) {
  auto o = detail::poly::pfit(x, y, {}, degree);
  if (!o.ok) return {Vec{}, NaN, NaN};
  f64 rss = detail::poly::prss(o.coef, x, y), tss = detail::poly::ptss(y);
  f64 r2 = tss > 0.0 ? 1.0 - rss / tss : NaN;
  return {o.coef, r2, std::sqrt(rss / static_cast<f64>(x.size()))};
}

// (r2, adjusted r2, residual standard error, F statistic) of a degree-d polynomial fit
inline std::tuple<double, double, double, double> poly_regression_stats(std::span<const double> x, std::span<const double> y,
                                                                         std::int64_t degree) {
  auto o = detail::poly::pfit(x, y, {}, degree);
  f64 n = static_cast<f64>(x.size()), m = static_cast<f64>(degree + 1);
  if (!o.ok || n <= m) return {NaN, NaN, NaN, NaN};
  f64 rss = detail::poly::prss(o.coef, x, y), tss = detail::poly::ptss(y);
  f64 r2 = tss > 0.0 ? 1.0 - rss / tss : NaN;
  f64 adj = 1.0 - (1.0 - r2) * (n - 1.0) / (n - m);
  f64 rse = std::sqrt(rss / (n - m));
  f64 f = degree >= 1 && tss > 0.0 ? ((tss - rss) / (m - 1.0)) / (rss / (n - m)) : NaN;
  return {r2, adj, rse, f};
}

// standard errors of the polynomial coefficients (highest degree first), sqrt(s^2 (X^T X)^-1_jj)
inline std::vector<double> poly_coeff_errors(std::span<const double> x, std::span<const double> y, std::int64_t degree) {
  auto o = detail::poly::pfit(x, y, {}, degree);
  std::size_t n = x.size(), m = static_cast<std::size_t>(degree + 1);
  if (!o.ok || n <= m) return {};
  f64 s2 = detail::poly::prss(o.coef, x, y) / static_cast<f64>(n - m);
  // inverse of the upper-triangular R by back substitution, then diag(R^-1 R^-T)
  std::vector<f64> Ri(m * m, 0.0);
  for (std::size_t col = 0; col < m; ++col) {
    for (std::size_t i = col + 1; i-- > 0;) {
      f64 s = (i == col) ? 1.0 : 0.0;
      for (std::size_t j = i + 1; j <= col; ++j) s -= o.R[i * m + j] * Ri[j * m + col];
      Ri[i * m + col] = s / o.R[i * m + i];
    }
  }
  Vec se(m);
  for (std::size_t j = 0; j < m; ++j) {
    f64 d = 0.0;
    for (std::size_t k = j; k < m; ++k) d += Ri[j * m + k] * Ri[j * m + k];
    se[j] = std::sqrt(s2 * d) / o.scale[j];
  }
  return se;
}

inline std::vector<double> poly_residuals(std::span<const double> x, std::span<const double> y, std::span<const double> p) {
  if (x.size() != y.size() || p.empty()) return {};
  Vec r(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) r[i] = y[i] - detail::poly::phorner(p, x[i]);
  return r;
}

inline double poly_r2(std::span<const double> x, std::span<const double> y, std::span<const double> p) {
  if (x.size() != y.size() || x.empty() || p.empty()) return NaN;
  f64 rss = detail::poly::prss(p, x, y), tss = detail::poly::ptss(y);
  return tss > 0.0 ? 1.0 - rss / tss : NaN;
}

// Interpolating polynomial through all points (degree n-1) from Newton divided differences, expanded to monomials.
inline std::vector<double> polyfit_exact(std::span<const double> x, std::span<const double> y) {
  std::size_t n = x.size();
  if (n == 0 || y.size() != n || n > 5000 || !detail::poly::pfinite(x) || !detail::poly::pfinite(y)) return {};
  Vec c(y.begin(), y.end());
  for (std::size_t j = 1; j < n; ++j)
    for (std::size_t i = n - 1; i >= j; --i) {
      f64 dx = x[i] - x[i - j];
      if (dx == 0.0) return Vec(n, NaN);
      c[i] = (c[i] - c[i - 1]) / dx;
    }
  Vec p{c[n - 1]};
  for (std::size_t k = n - 1; k-- > 0;) {
    // p = p * (x - x_k) + c_k
    Vec q(p.size() + 1, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i) {
      q[i] += p[i];
      q[i + 1] -= p[i] * x[k];
    }
    q.back() += c[k];
    p = std::move(q);
  }
  return p;
}

// Chebyshev-basis least squares: x is mapped from [min x, max x] to [-1, 1]; returns the Chebyshev series coefficients
// (lowest order first) of the degree-d fit. Evaluate with chebyshev_eval_domain.
inline std::vector<double> polyfit_chebyshev(std::span<const double> x, std::span<const double> y, std::int64_t degree) {
  using namespace detail::poly;
  i64 n = static_cast<i64>(x.size());
  if (x.size() != y.size() || degree < 0 || degree > 500 || n < degree + 1 || !pfinite(x) || !pfinite(y)) return {};
  f64 lo = *std::min_element(x.begin(), x.end()), hi = *std::max_element(x.begin(), x.end());
  if (!(hi > lo)) return {};
  i64 m = degree + 1;
  if (static_cast<f64>(n) * static_cast<f64>(m) > 2.0e7) return {};
  std::vector<f64> A(static_cast<std::size_t>(n * m)), b(y.begin(), y.end());
  for (i64 i = 0; i < n; ++i) {
    f64 t = (2.0 * x[static_cast<std::size_t>(i)] - (lo + hi)) / (hi - lo);
    f64 pm = 1.0, p = t;
    A[static_cast<std::size_t>(i * m)] = 1.0;
    if (m > 1) A[static_cast<std::size_t>(i * m + 1)] = t;
    for (i64 j = 2; j < m; ++j) {
      f64 pn = 2.0 * t * p - pm;
      pm = p;
      p = pn;
      A[static_cast<std::size_t>(i * m + j)] = pn;
    }
  }
  auto o = pls_scaled(std::move(A), n, m, std::move(b));
  return o.ok ? o.coef : Vec{};
}

// Degree 0..max_degree chosen by the corrected Akaike criterion; returns (degree, coefficients, AICc).
inline std::tuple<std::int64_t, std::vector<double>, double> polyfit_best_degree(std::span<const double> x, std::span<const double> y,
                                                                                  std::int64_t max_degree) {
  using namespace detail::poly;
  std::int64_t n = static_cast<std::int64_t>(x.size());
  if (x.size() != y.size() || max_degree < 0 || n < 4 || !pfinite(x) || !pfinite(y)) return {-1, Vec{}, NaN};
  f64 floor_rss = static_cast<f64>(n) * std::pow(1e-12 * std::fmax(1.0, std::sqrt(ptss(y) / static_cast<f64>(n))), 2);
  std::int64_t best_d = -1;
  Vec best_c;
  f64 best_aic = Inf;
  for (std::int64_t d = 0; d <= max_degree; ++d) {
    f64 k = static_cast<f64>(d) + 2.0;  // coefficients + variance
    if (static_cast<f64>(n) - k - 1.0 <= 0.0) break;
    auto o = pfit(x, y, {}, d);
    if (!o.ok) break;
    f64 rss = std::fmax(prss(o.coef, x, y), floor_rss);
    f64 nn = static_cast<f64>(n);
    f64 aic = nn * std::log(rss / nn) + 2.0 * k + 2.0 * k * (k + 1.0) / (nn - k - 1.0);
    if (aic < best_aic - 1e-12) best_aic = aic, best_d = d, best_c = o.coef;
  }
  if (best_d < 0) return {-1, Vec{}, NaN};
  return {best_d, best_c, best_aic};
}

// ============================================================================================================
// Arithmetic
// ============================================================================================================

inline std::vector<double> polyadd(std::span<const double> a, std::span<const double> b) {
  if (a.empty() || b.empty()) return {};
  std::size_t n = std::max(a.size(), b.size());
  Vec r(n, 0.0);
  for (std::size_t i = 0; i < a.size(); ++i) r[n - a.size() + i] += a[i];
  for (std::size_t i = 0; i < b.size(); ++i) r[n - b.size() + i] += b[i];
  return detail::poly::pnorm(std::move(r));
}

inline std::vector<double> polysub(std::span<const double> a, std::span<const double> b) {
  if (a.empty() || b.empty()) return {};
  std::size_t n = std::max(a.size(), b.size());
  Vec r(n, 0.0);
  for (std::size_t i = 0; i < a.size(); ++i) r[n - a.size() + i] += a[i];
  for (std::size_t i = 0; i < b.size(); ++i) r[n - b.size() + i] -= b[i];
  return detail::poly::pnorm(std::move(r));
}

inline std::vector<double> polymul(std::span<const double> a, std::span<const double> b) {
  if (a.empty() || b.empty()) return {};
  if (a.size() + b.size() > detail::poly::kMaxLen) return {};
  return detail::poly::pnorm(detail::poly::pmul(a, b));
}

inline std::tuple<std::vector<double>, std::vector<double>> polydiv(std::span<const double> a, std::span<const double> b) {
  Vec q, r;
  if (!detail::poly::pdivmod(a, b, q, r)) return {Vec{}, Vec{}};
  return {detail::poly::pnorm(std::move(q)), std::move(r)};
}

inline std::vector<double> polyquot(std::span<const double> a, std::span<const double> b) {
  Vec q, r;
  if (!detail::poly::pdivmod(a, b, q, r)) return {};
  return detail::poly::pnorm(std::move(q));
}

inline std::vector<double> polyrem(std::span<const double> a, std::span<const double> b) {
  Vec q, r;
  if (!detail::poly::pdivmod(a, b, q, r)) return {};
  return r;
}

inline std::vector<double> polypow(std::span<const double> p, std::int64_t n) {
  using namespace detail::poly;
  if (p.empty() || n < 0) return {};
  Span t = ptrim(p);
  if (static_cast<f64>(n) * static_cast<f64>(t.size() - 1) + 1.0 > static_cast<f64>(kMaxLen)) return {};
  Vec result{1.0}, base(t.begin(), t.end());
  while (n > 0) {
    if (n & 1) result = pmul(result, base);
    n >>= 1;
    if (n > 0) base = pmul(base, base);
  }
  return pnorm(std::move(result));
}

// p(q(x)) by Horner in polynomial arithmetic
inline std::vector<double> polycompose(std::span<const double> p, std::span<const double> q) {
  using namespace detail::poly;
  if (p.empty() || q.empty()) return {};
  Span pt = ptrim(p), qt = ptrim(q);
  if (static_cast<f64>(pt.size() - 1) * static_cast<f64>(qt.size() - 1) + 1.0 > static_cast<f64>(kMaxLen)) return {};
  Vec r{pt[0]};
  for (std::size_t i = 1; i < pt.size(); ++i) {
    r = pmul(r, qt);
    r.back() += pt[i];
  }
  return pnorm(std::move(r));
}

// coefficients of p(x + c) (Taylor shift), same length as p
inline std::vector<double> polyshift(std::span<const double> p, double c) {
  if (p.empty()) return {};
  std::size_t n = p.size();
  Vec a(p.begin(), p.end());
  Vec out(n);
  for (std::size_t j = 0; j < n; ++j) {
    std::size_t len = n - j;
    for (std::size_t i = 1; i < len; ++i) a[i] += c * a[i - 1];
    out[n - 1 - j] = a[len - 1];
  }
  return out;
}

// coefficients of p(a x)
inline std::vector<double> polyscale(std::span<const double> p, double a) {
  if (p.empty()) return {};
  Vec r(p.begin(), p.end());
  f64 f = 1.0;
  for (std::size_t i = r.size(); i-- > 0;) {
    r[i] *= f;
    f *= a;
  }
  return r;
}

inline std::vector<double> polyreverse(std::span<const double> p) { return Vec(p.rbegin(), p.rend()); }

inline std::vector<double> polytrim(std::span<const double> p, double tol) {
  if (p.empty()) return {};
  if (!(tol >= 0.0)) return Vec(p.size(), NaN);
  std::size_t i = 0;
  while (i + 1 < p.size() && std::fabs(p[i]) <= tol) ++i;
  return Vec(p.begin() + static_cast<std::ptrdiff_t>(i), p.end());
}

inline std::int64_t polydegree(std::span<const double> p) {
  if (p.empty()) return -1;
  std::size_t i = detail::poly::plead(p);
  if (i >= p.size()) return -1;
  return static_cast<std::int64_t>(p.size() - 1 - i);
}

inline std::vector<double> polymonic(std::span<const double> p) {
  if (p.empty()) return {};
  Span t = detail::poly::ptrim(p);
  if (t[0] == 0.0) return Vec{0.0};
  Vec r(t.begin(), t.end());
  f64 l = r[0];
  for (f64& v : r) v /= l;
  r[0] = 1.0;
  return r;
}

inline bool poly_is_monic(std::span<const double> p, double tol) {
  if (p.empty() || !(tol >= 0.0)) return false;
  Span t = detail::poly::ptrim(p);
  return std::fabs(t[0] - 1.0) <= tol;
}

// ============================================================================================================
// Calculus
// ============================================================================================================

inline std::vector<double> polyder(std::span<const double> p, std::int64_t order) {
  if (p.empty() || order < 0) return {};
  Vec r(detail::poly::ptrim(p).begin(), detail::poly::ptrim(p).end());
  for (std::int64_t k = 0; k < order; ++k) {
    r = detail::poly::pderiv(r);
    if (r.size() == 1 && r[0] == 0.0) break;
  }
  return r;
}

inline std::vector<double> polyint(std::span<const double> p, double constant) {
  if (p.empty()) return {};
  Span t = detail::poly::ptrim(p);
  std::size_t n = t.size();
  Vec r(n + 1);
  for (std::size_t i = 0; i < n; ++i) r[i] = t[i] / static_cast<f64>(n - i);
  r[n] = constant;
  return detail::poly::pnorm(std::move(r));
}

inline std::vector<double> polyint_repeated(std::span<const double> p, std::int64_t order) {
  if (p.empty() || order < 0 || order > 100000) return {};
  Vec r(detail::poly::ptrim(p).begin(), detail::poly::ptrim(p).end());
  for (std::int64_t k = 0; k < order; ++k) r = polyint(r, 0.0);
  return r;
}

inline double polyint_definite(std::span<const double> p, double lo, double hi) {
  if (p.empty()) return NaN;
  Vec q = polyint(p, 0.0);
  return detail::poly::phorner(q, hi) - detail::poly::phorner(q, lo);
}

// ============================================================================================================
// Roots and root counting
// ============================================================================================================

inline std::vector<double> poly_from_roots(std::span<const double> roots) {
  Vec p{1.0};
  for (f64 r : roots) {
    Vec q(p.size() + 1, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i) {
      q[i] += p[i];
      q[i + 1] -= p[i] * r;
    }
    p = std::move(q);
  }
  return p;
}

// Real coefficient polynomial from complex roots; roots must come in conjugate pairs (else all-NaN).
inline std::vector<double> poly_from_complex_roots(std::span<const double> re, std::span<const double> im) {
  using namespace detail::poly;
  if (re.size() != im.size()) return {};
  std::size_t n = re.size();
  std::vector<PCx> p{PCx{1.0, 0.0}};
  for (std::size_t k = 0; k < n; ++k) {
    std::vector<PCx> q(p.size() + 1, PCx{});
    PCx r{re[k], im[k]};
    for (std::size_t i = 0; i < p.size(); ++i) {
      q[i] = q[i] + p[i];
      q[i + 1] = q[i + 1] - p[i] * r;
    }
    p = std::move(q);
  }
  Vec out(p.size());
  f64 mag = 1.0, imag = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) {
    out[i] = p[i].re;
    mag = std::fmax(mag, std::fabs(p[i].re));
    imag = std::fmax(imag, std::fabs(p[i].im));
  }
  if (!(imag <= 1e-8 * mag)) return Vec(p.size(), NaN);
  return out;
}

// All roots (real parts, imaginary parts) sorted by real part then imaginary part. Roots at zero are split off exactly, degree 1 and 2
// use closed forms, higher degrees use the eigenvalues of the (scaled) companion matrix followed by Newton polishing.
inline std::tuple<std::vector<double>, std::vector<double>> polyroots(std::span<const double> p_in) {
  using namespace detail::poly;
  if (p_in.empty() || !pfinite(p_in) || pzero(p_in)) return {Vec{}, Vec{}};
  Span t = ptrim(p_in);
  std::size_t n = t.size() - 1;
  if (n == 0) return {Vec{}, Vec{}};
  std::size_t z = 0;  // trailing zeros = roots at 0
  while (z < n && t[t.size() - 1 - z] == 0.0) ++z;
  Vec q(t.begin(), t.end() - static_cast<std::ptrdiff_t>(z));
  std::size_t m = q.size() - 1;
  Vec re, im;
  if (m == 1) {
    re.push_back(-q[1] / q[0]);
    im.push_back(0.0);
  } else if (m == 2) {
    f64 a = q[0], b = q[1], c = q[2];
    f64 disc = b * b - 4.0 * a * c;
    if (disc >= 0.0) {
      f64 sq = std::sqrt(disc);
      f64 qq = -0.5 * (b + (b >= 0.0 ? sq : -sq));
      f64 x1 = qq / a, x2 = qq != 0.0 ? c / qq : 0.0;
      re = {x1, x2};
      im = {0.0, 0.0};
    } else {
      f64 rr = -b / (2.0 * a), ii = std::sqrt(-disc) / (2.0 * std::fabs(a));
      re = {rr, rr};
      im = {-ii, ii};
    }
  } else if (m >= 3) {
    if (m > 2000) return {Vec{}, Vec{}};
    // scale x = s y so that the geometric mean of the root moduli is 1
    f64 s = std::pow(std::fabs(q[m] / q[0]), 1.0 / static_cast<f64>(m));
    if (!(s > 0.0) || !is_finite(s)) s = 1.0;
    Matrix C(static_cast<i64>(m), static_cast<i64>(m), 0.0);
    f64 sp = 1.0;
    for (std::size_t k = 1; k <= m; ++k) {
      sp *= s;
      C(0, static_cast<i64>(k) - 1) = -(q[k] / q[0]) / sp;
    }
    for (std::size_t i = 1; i < m; ++i) C(static_cast<i64>(i), static_cast<i64>(i) - 1) = 1.0;
    auto [er, ei] = eigenvalues(C);
    if (er.size() != m || ei.size() != m) return {Vec(m, NaN), Vec(m, NaN)};
    re.resize(m);
    im.resize(m);
    for (std::size_t k = 0; k < m; ++k) re[k] = er[k] * s, im[k] = ei[k] * s;
    // Newton polish on the original polynomial: representatives are the real roots and the upper-half-plane roots
    std::size_t npos = 0, nneg = 0;
    for (std::size_t k = 0; k < m; ++k) npos += im[k] > 0.0, nneg += im[k] < 0.0;
    bool paired = npos == nneg;
    for (std::size_t k = 0; k < m; ++k) {
      if (paired && im[k] < 0.0) continue;
      PCx zc{re[k], im[k]};
      bool real_root = im[k] == 0.0;
      for (int it = 0; it < 6; ++it) {
        PCx d;
        PCx pv = phorner_c(q, zc, &d);
        f64 dm = pcabs(d);
        if (!(dm > 0.0)) break;
        PCx step = pv / d;
        if (real_root) step.im = 0.0;
        PCx zn = zc - step;
        PCx pn = phorner_c(q, zn);
        if (!(pcabs(pn) < pcabs(pv)) || !is_finite(zn.re) || !is_finite(zn.im)) break;
        zc = zn;
        if (pcabs(step) <= 1e-16 * pcabs(zc)) break;
      }
      re[k] = zc.re;
      im[k] = zc.im;
    }
    if (paired) {
      // rebuild the lower half plane as exact conjugates of the upper half plane
      std::vector<std::size_t> neg;
      for (std::size_t k = 0; k < m; ++k) if (im[k] < 0.0) neg.push_back(k);
      std::vector<std::size_t> pos;
      for (std::size_t k = 0; k < m; ++k) if (im[k] > 0.0) pos.push_back(k);
      // re-pair by nearest conjugate: neg[j] gets conj of the closest unused positive root
      std::vector<bool> used(pos.size(), false);
      for (std::size_t kn : neg) {
        std::size_t best = 0;
        f64 bd = Inf;
        for (std::size_t j = 0; j < pos.size(); ++j) {
          if (used[j]) continue;
          f64 d = std::hypot(re[pos[j]] - re[kn], im[pos[j]] + im[kn]);
          if (d < bd) bd = d, best = j;
        }
        used[best] = true;
        re[kn] = re[pos[best]];
        im[kn] = -im[pos[best]];
      }
    }
  }
  for (std::size_t k = 0; k < z; ++k) re.push_back(0.0), im.push_back(0.0);
  psort_roots(re, im);
  return {std::move(re), std::move(im)};
}

// Real roots only (|imag| <= tol * max(1, |re|)), ascending; nearly-double roots computed as a tiny conjugate pair are kept twice.
inline std::vector<double> polyroots_real(std::span<const double> p, double tol) {
  if (!(tol >= 0.0)) return {};
  auto [re, im] = polyroots(p);
  Vec out;
  for (std::size_t k = 0; k < re.size(); ++k)
    if (std::fabs(im[k]) <= tol * std::fmax(1.0, std::fabs(re[k]))) out.push_back(re[k]);
  std::sort(out.begin(), out.end());
  return out;
}

// Euclidean gcd with relative tolerance; the result is monic. gcd(0, 0) = {0}.
inline std::vector<double> polygcd(std::span<const double> a_in, std::span<const double> b_in, double tol) {
  using namespace detail::poly;
  if (a_in.empty() || b_in.empty() || !(tol >= 0.0) || !pfinite(a_in) || !pfinite(b_in)) return {};
  auto prep = [&](Span s) {
    Span t = ptrim(s);
    Vec v(t.begin(), t.end());
    f64 m = pmaxabs(v);
    if (m > 0.0) for (f64& x : v) x /= m;
    return v;
  };
  Vec a = prep(a_in), b = prep(b_in);
  if (pzero(a) && pzero(b)) return Vec{0.0};
  if (pzero(a)) return polymonic(b);
  while (!pzero(b)) {
    Vec q, r;
    if (!pdivmod(a, b, q, r)) break;
    std::size_t i = 0;
    while (i < r.size() && std::fabs(r[i]) <= tol) ++i;
    Vec rt(r.begin() + static_cast<std::ptrdiff_t>(i), r.end());
    a = std::move(b);
    if (rt.empty()) { b = Vec{0.0}; break; }
    f64 m = pmaxabs(rt);
    for (f64& x : rt) x /= m;
    b = std::move(rt);
  }
  return polymonic(a);
}

inline std::vector<double> polylcm(std::span<const double> a, std::span<const double> b) {
  if (a.empty() || b.empty()) return {};
  if (detail::poly::pzero(a) || detail::poly::pzero(b)) return Vec{0.0};
  Vec g = polygcd(a, b, 1e-10);
  if (g.empty()) return {};
  Vec q = polyquot(b, g);
  if (q.empty()) return {};
  return polymonic(detail::poly::pmul(detail::poly::ptrim(a), q));
}

// p / gcd(p, p'): same distinct roots, all simple
inline std::vector<double> poly_squarefree(std::span<const double> p, double tol) {
  if (p.empty() || !(tol >= 0.0)) return {};
  Vec d = detail::poly::pderiv(p);
  Vec g = polygcd(p, d, tol);
  if (g.empty() || g.size() <= 1) return detail::poly::pnorm(Vec(p.begin(), p.end()));
  return polyquot(p, g);
}

// quotient of p by (x - root); constants give {0}
inline std::vector<double> poly_deflate(std::span<const double> p, double root) {
  if (p.empty()) return {};
  if (p.size() == 1) return Vec{0.0};
  Vec b = horner_steps(p, root);
  b.pop_back();
  return b;
}

inline double poly_resultant(std::span<const double> a_in, std::span<const double> b_in) {
  using namespace detail::poly;
  if (a_in.empty() || b_in.empty() || !pfinite(a_in) || !pfinite(b_in)) return NaN;
  if (pzero(a_in) || pzero(b_in)) return 0.0;
  Span a = ptrim(a_in), b = ptrim(b_in);
  std::size_t m = a.size() - 1, n = b.size() - 1, N = m + n;
  if (N == 0) return 1.0;
  if (N > 400) return NaN;
  std::vector<f64> S(N * N, 0.0);
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < a.size(); ++j) S[i * N + i + j] = a[j];
  for (std::size_t i = 0; i < m; ++i)
    for (std::size_t j = 0; j < b.size(); ++j) S[(n + i) * N + i + j] = b[j];
  return pdet_lu(S, N);
}

// disc = (-1)^(n(n-1)/2) / a_n * Res(p, p'); equals b^2 - 4ac for a quadratic
inline double poly_discriminant(std::span<const double> p_in) {
  using namespace detail::poly;
  if (p_in.empty() || !pfinite(p_in) || pzero(p_in)) return NaN;
  Span p = ptrim(p_in);
  std::size_t n = p.size() - 1;
  if (n == 0) return NaN;
  if (n == 1) return 1.0;
  Vec d = pderiv(p);
  f64 res = poly_resultant(p, d);
  f64 sgn = ((n * (n - 1) / 2) % 2 == 0) ? 1.0 : -1.0;
  return sgn * res / p[0];
}

// Number of distinct real roots in (lo, hi] by Sturm's theorem; +-inf endpoints allowed. -1 for invalid input.
inline std::int64_t sturm_count(std::span<const double> p, double lo, double hi) {
  using namespace detail::poly;
  if (p.empty() || !pfinite(p) || pzero(p) || is_nan(lo) || is_nan(hi) || lo > hi) return -1;
  if (lo == hi) return 0;
  Span t = ptrim(p);
  if (t.size() == 1) return 0;
  auto ch = psturm_chain(t);
  if (ch.empty()) return -1;
  return psturm_var(ch, lo) - psturm_var(ch, hi);
}

inline std::int64_t count_real_roots(std::span<const double> p) { return sturm_count(p, -Inf, Inf); }

inline double root_bound_cauchy(std::span<const double> p) {
  if (p.empty() || !detail::poly::pfinite(p) || detail::poly::pzero(p)) return NaN;
  Span t = detail::poly::ptrim(p);
  if (t.size() < 2) return NaN;
  f64 m = 0.0;
  for (std::size_t i = 1; i < t.size(); ++i) m = std::fmax(m, std::fabs(t[i] / t[0]));
  return 1.0 + m;
}

inline double root_bound_lagrange(std::span<const double> p) {
  if (p.empty() || !detail::poly::pfinite(p) || detail::poly::pzero(p)) return NaN;
  Span t = detail::poly::ptrim(p);
  if (t.size() < 2) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 1; i < t.size(); ++i) s += std::fabs(t[i] / t[0]);
  return std::fmax(1.0, s);
}

inline double root_bound_fujiwara(std::span<const double> p) {
  if (p.empty() || !detail::poly::pfinite(p) || detail::poly::pzero(p)) return NaN;
  Span t = detail::poly::ptrim(p);
  std::size_t n = t.size() - 1;
  if (n < 1) return NaN;
  f64 m = 0.0;
  for (std::size_t k = 1; k <= n; ++k) {
    f64 a = std::fabs(t[k] / t[0]);
    if (k == n) a *= 0.5;
    m = std::fmax(m, std::pow(a, 1.0 / static_cast<f64>(k)));
  }
  return 2.0 * m;
}

// Sign changes in the coefficient sequence (zeros skipped): upper bound for the number of positive (or negative) real roots.
inline std::int64_t descartes_sign_changes(std::span<const double> p, bool positive) {
  if (p.empty() || !detail::poly::pfinite(p)) return -1;
  std::vector<f64> v(p.begin(), p.end());
  if (!positive) {
    std::size_t n = v.size();
    for (std::size_t i = 0; i < n; ++i)
      if ((n - 1 - i) % 2 == 1) v[i] = -v[i];
  }
  return detail::poly::psign_var(v);
}

// real critical points: real roots of p' ascending
inline std::vector<double> poly_critical_points(std::span<const double> p, double tol) {
  if (p.empty()) return {};
  Vec d = detail::poly::pderiv(p);
  if (d.size() < 2) return {};
  return polyroots_real(d, tol);
}

// elementary symmetric functions e_1..e_n of the roots (Vieta): e_k = (-1)^k a_{n-k} / a_n
inline std::vector<double> vieta_symmetric_functions(std::span<const double> p) {
  if (p.empty() || !detail::poly::pfinite(p) || detail::poly::pzero(p)) return {};
  Span t = detail::poly::ptrim(p);
  Vec e;
  for (std::size_t k = 1; k < t.size(); ++k) e.push_back(((k % 2) ? -1.0 : 1.0) * t[k] / t[0]);
  return e;
}

// power sums s_k = sum of root^k for k = 1..count by Newton's identities (no root finding)
inline std::vector<double> root_power_sums(std::span<const double> p, std::int64_t count) {
  if (count < 0 || count > 10000) return {};
  Vec e = vieta_symmetric_functions(p);
  if (e.empty()) return {};
  std::size_t n = e.size();
  Vec s(static_cast<std::size_t>(count), 0.0);
  for (std::size_t k = 1; k <= static_cast<std::size_t>(count); ++k) {
    f64 acc = 0.0;
    for (std::size_t i = 1; i < k && i <= n; ++i) acc += ((i % 2) ? 1.0 : -1.0) * e[i - 1] * s[k - i - 1];
    if (k <= n) acc += ((k % 2) ? 1.0 : -1.0) * static_cast<f64>(k) * e[k - 1];
    s[k - 1] = acc;
  }
  return s;
}

// ============================================================================================================
// Orthogonal polynomial families
// ============================================================================================================

inline double chebyshev_t(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::ChebT, n, x); }
inline double chebyshev_u(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::ChebU, n, x); }
inline double legendre_poly(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::Legendre, n, x); }
inline double hermite_phys(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::HermiteP, n, x); }
inline double hermite_prob(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::HermiteE, n, x); }
inline double laguerre_poly(std::int64_t n, double x) { return detail::poly::pfam_value(detail::poly::PFam::Laguerre, n, x); }

// Jacobi P_n^(alpha,beta)(x), alpha, beta > -1
inline double jacobi_poly(std::int64_t n, double alpha, double beta, double x) {
  if (n < 0 || !(alpha > -1.0) || !(beta > -1.0) || !is_finite(alpha) || !is_finite(beta)) return NaN;
  f64 pm = 1.0;
  if (n == 0) return pm;
  f64 p = (alpha + 1.0) + (alpha + beta + 2.0) * (x - 1.0) / 2.0;
  for (std::int64_t k = 1; k < n; ++k) {
    f64 kk = static_cast<f64>(k), s = 2.0 * kk + alpha + beta;
    f64 a1 = 2.0 * (kk + 1.0) * (kk + alpha + beta + 1.0) * s;
    f64 a2 = (s + 1.0) * (alpha * alpha - beta * beta);
    f64 a3 = s * (s + 1.0) * (s + 2.0);
    f64 a4 = 2.0 * (kk + alpha) * (kk + beta) * (s + 2.0);
    f64 pn = ((a2 + a3 * x) * p - a4 * pm) / a1;
    pm = p;
    p = pn;
  }
  return p;
}

// Gegenbauer (ultraspherical) C_n^(alpha)(x), alpha > -1/2, alpha != 0
inline double gegenbauer_poly(std::int64_t n, double alpha, double x) {
  if (n < 0 || !(alpha > -0.5) || alpha == 0.0 || !is_finite(alpha)) return NaN;
  f64 pm = 1.0;
  if (n == 0) return pm;
  f64 p = 2.0 * alpha * x;
  for (std::int64_t k = 2; k <= n; ++k) {
    f64 kk = static_cast<f64>(k);
    f64 pn = (2.0 * (kk + alpha - 1.0) * x * p - (kk + 2.0 * alpha - 2.0) * pm) / kk;
    pm = p;
    p = pn;
  }
  return p;
}

inline std::vector<double> chebyshev_t_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::ChebT, n); }
inline std::vector<double> chebyshev_u_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::ChebU, n); }
inline std::vector<double> legendre_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::Legendre, n); }
inline std::vector<double> hermite_phys_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::HermiteP, n); }
inline std::vector<double> hermite_prob_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::HermiteE, n); }
inline std::vector<double> laguerre_coeffs(std::int64_t n) { return detail::poly::pfam_coeffs(detail::poly::PFam::Laguerre, n); }

// Series evaluation (coefficients lowest order first) by Clenshaw's recurrence
inline double chebyshev_series_eval(std::span<const double> c, double x) { return detail::poly::pclenshaw(detail::poly::PFam::ChebT, c, x); }
inline double legendre_series_eval(std::span<const double> c, double x) { return detail::poly::pclenshaw(detail::poly::PFam::Legendre, c, x); }
inline double hermite_series_eval(std::span<const double> c, double x) { return detail::poly::pclenshaw(detail::poly::PFam::HermiteP, c, x); }
inline double hermite_prob_series_eval(std::span<const double> c, double x) { return detail::poly::pclenshaw(detail::poly::PFam::HermiteE, c, x); }
inline double laguerre_series_eval(std::span<const double> c, double x) { return detail::poly::pclenshaw(detail::poly::PFam::Laguerre, c, x); }

// Chebyshev series on the interval [lo, hi] (x is mapped to [-1, 1])
inline double chebyshev_eval_domain(std::span<const double> c, double x, double lo, double hi) {
  if (!(hi > lo)) return NaN;
  return chebyshev_series_eval(c, (2.0 * x - (lo + hi)) / (hi - lo));
}

// Conversions: monomial (highest first) <-> orthogonal series (lowest order first)
inline std::vector<double> poly_to_chebyshev(std::span<const double> p) { return detail::poly::pfam_from_poly(detail::poly::PFam::ChebT, p); }
inline std::vector<double> chebyshev_to_poly(std::span<const double> c) { return detail::poly::pfam_to_poly(detail::poly::PFam::ChebT, c); }
inline std::vector<double> poly_to_legendre(std::span<const double> p) { return detail::poly::pfam_from_poly(detail::poly::PFam::Legendre, p); }
inline std::vector<double> legendre_to_poly(std::span<const double> c) { return detail::poly::pfam_to_poly(detail::poly::PFam::Legendre, c); }
inline std::vector<double> poly_to_hermite(std::span<const double> p) { return detail::poly::pfam_from_poly(detail::poly::PFam::HermiteP, p); }
inline std::vector<double> hermite_to_poly(std::span<const double> c) { return detail::poly::pfam_to_poly(detail::poly::PFam::HermiteP, c); }
inline std::vector<double> poly_to_hermite_prob(std::span<const double> p) { return detail::poly::pfam_from_poly(detail::poly::PFam::HermiteE, p); }
inline std::vector<double> hermite_prob_to_poly(std::span<const double> c) { return detail::poly::pfam_to_poly(detail::poly::PFam::HermiteE, c); }
inline std::vector<double> poly_to_laguerre(std::span<const double> p) { return detail::poly::pfam_from_poly(detail::poly::PFam::Laguerre, p); }
inline std::vector<double> laguerre_to_poly(std::span<const double> c) { return detail::poly::pfam_to_poly(detail::poly::PFam::Laguerre, c); }

// Chebyshev coefficients (lowest first) of the interpolant through values at the N Chebyshev nodes cos(pi (k + 1/2) / N), k = 0..N-1
inline std::vector<double> chebyshev_coefficients(std::span<const double> values) {
  std::size_t N = values.size();
  if (N == 0 || N > 20000) return {};
  Vec c(N, 0.0);
  const f64 pi = 3.14159265358979323846;
  for (std::size_t j = 0; j < N; ++j) {
    f64 s = 0.0;
    for (std::size_t k = 0; k < N; ++k)
      s += values[k] * std::cos(pi * static_cast<f64>(j) * (static_cast<f64>(k) + 0.5) / static_cast<f64>(N));
    c[j] = 2.0 * s / static_cast<f64>(N);
  }
  c[0] *= 0.5;
  return c;
}

inline std::vector<double> chebyshev_derivative(std::span<const double> c_in) {
  if (c_in.empty()) return {};
  std::size_t n = c_in.size();
  if (n == 1) return Vec{0.0};
  Vec c(c_in.begin(), c_in.end());
  Vec der(n - 1, 0.0);
  std::size_t m = n - 1;  // number of pderiv coefficients
  for (std::size_t j = m; j > 2; --j) {
    der[j - 1] = static_cast<f64>(2 * j) * c[j];
    c[j - 2] += (static_cast<f64>(j) * c[j]) / static_cast<f64>(j - 2);
  }
  if (m > 1) der[1] = 4.0 * c[2];
  der[0] = c[1];
  return der;
}

// Antiderivative with value `constant` at x = lbnd
inline std::vector<double> chebyshev_integrate(std::span<const double> c, double lbnd, double constant) {
  if (c.empty()) return {};
  std::size_t n = c.size();
  Vec t(n + 1, 0.0);
  t[1] = c[0];
  if (n > 1) t[2] = c[1] / 4.0;
  for (std::size_t j = 2; j < n; ++j) {
    t[j + 1] = c[j] / static_cast<f64>(2 * (j + 1));
    t[j - 1] -= c[j] / static_cast<f64>(2 * (j - 1));
  }
  t[0] += constant - chebyshev_series_eval(t, lbnd);
  return t;
}

// ============================================================================================================
// Approximation helpers
// ============================================================================================================

// Pade [m/n] approximant from Taylor coefficients (lowest order first, at least m + n + 1 of them).
// Returns (numerator, denominator) as highest-first polynomials with denominator constant term 1.
inline std::tuple<std::vector<double>, std::vector<double>> pade_approximant(std::span<const double> taylor, std::int64_t m, std::int64_t n) {
  using namespace detail::poly;
  if (m < 0 || n < 0 || m > 200 || n > 200 || taylor.size() < static_cast<std::size_t>(m + n + 1) || !pfinite(taylor))
    return {Vec{}, Vec{}};
  auto a = [&](i64 i) { return i < 0 ? 0.0 : taylor[static_cast<std::size_t>(i)]; };
  std::size_t nn = static_cast<std::size_t>(n);
  Vec q(nn + 1, 0.0);
  q[0] = 1.0;
  if (nn > 0) {
    std::vector<f64> A(nn * nn), b(nn);
    for (i64 r = 0; r < n; ++r) {
      i64 k = m + 1 + r;
      b[static_cast<std::size_t>(r)] = -a(k);
      for (i64 j = 1; j <= n; ++j) A[static_cast<std::size_t>(r) * nn + static_cast<std::size_t>(j - 1)] = a(k - j);
    }
    if (!psolve(A, b, nn)) return {Vec(static_cast<std::size_t>(m + 1), NaN), Vec(nn + 1, NaN)};
    for (std::size_t j = 0; j < nn; ++j) q[j + 1] = b[j];
  }
  Vec num(static_cast<std::size_t>(m) + 1, 0.0);
  for (i64 k = 0; k <= m; ++k) {
    f64 s = 0.0;
    for (i64 j = 0; j <= std::min(k, n); ++j) s += q[static_cast<std::size_t>(j)] * a(k - j);
    num[static_cast<std::size_t>(k)] = s;
  }
  return {Vec(num.rbegin(), num.rend()), Vec(q.rbegin(), q.rend())};
}

// First n Maclaurin coefficients (constant term first) of a named function; empty for unknown names.
inline std::vector<double> taylor_series_coeffs(std::string_view kind, std::int64_t n) {
  if (n < 0 || n > 5000) return {};
  std::size_t N = static_cast<std::size_t>(n);
  Vec c(N, 0.0);
  auto series_div = [&](const Vec& num, const Vec& den) {  // power series num / den, den[0] != 0
    Vec r(N, 0.0);
    for (std::size_t k = 0; k < N; ++k) {
      f64 s = num[k];
      for (std::size_t j = 1; j <= k; ++j) s -= den[j] * r[k - j];
      r[k] = s / den[0];
    }
    return r;
  };
  if (kind == "exp" || kind == "expm1") {
    f64 t = 1.0;
    for (std::size_t k = 0; k < N; ++k) {
      if (k > 0) t /= static_cast<f64>(k);
      c[k] = t;
    }
    if (kind == "expm1" && N > 0) c[0] = 0.0;
  } else if (kind == "sin" || kind == "sinh" || kind == "cos" || kind == "cosh") {
    bool is_sin = kind[1] == 'i', hyper = kind.back() == 'h';
    f64 t = 1.0;
    for (std::size_t k = 0; k < N; ++k) {
      if (k > 0) t /= static_cast<f64>(k);
      bool odd = k % 2 == 1;
      if (odd == is_sin) {
        f64 sgn = 1.0;
        if (!hyper) sgn = ((k / 2) % 2 == 0) ? 1.0 : -1.0;
        c[k] = sgn * t;
      }
    }
  } else if (kind == "tan" || kind == "tanh") {
    Vec s = taylor_series_coeffs(kind == "tan" ? "sin" : "sinh", n), co = taylor_series_coeffs(kind == "tan" ? "cos" : "cosh", n);
    if (N == 0) return {};
    c = series_div(s, co);
  } else if (kind == "atan" || kind == "atanh") {
    for (std::size_t k = 1; k < N; k += 2) {
      f64 sgn = (kind == "atan" && ((k - 1) / 2) % 2 == 1) ? -1.0 : 1.0;
      c[k] = sgn / static_cast<f64>(k);
    }
  } else if (kind == "asin") {
    f64 t = 1.0;  // binom(2k,k)/4^k
    for (std::size_t k = 0; 2 * k + 1 < N; ++k) {
      if (k > 0) t *= static_cast<f64>(2 * k - 1) / static_cast<f64>(2 * k);
      c[2 * k + 1] = t / static_cast<f64>(2 * k + 1);
    }
  } else if (kind == "log1p") {
    for (std::size_t k = 1; k < N; ++k) c[k] = ((k % 2) ? 1.0 : -1.0) / static_cast<f64>(k);
  } else if (kind == "geometric") {
    std::fill(c.begin(), c.end(), 1.0);
  } else if (kind == "sqrt1p") {
    f64 t = 1.0;
    for (std::size_t k = 0; k < N; ++k) {
      if (k > 0) t *= (0.5 - static_cast<f64>(k) + 1.0) / static_cast<f64>(k);
      c[k] = t;
    }
  } else {
    return {};
  }
  return c;
}

// Row i holds the coefficients (highest first) of the Lagrange basis polynomial L_i for the given nodes.
inline scrub::Matrix lagrange_basis_polys(std::span<const double> nodes) {
  using namespace detail::poly;
  std::size_t n = nodes.size();
  if (n == 0 || n > 500) return Matrix{};
  if (!pfinite(nodes)) return Matrix::nan_matrix(static_cast<i64>(n), static_cast<i64>(n));
  Matrix m(static_cast<i64>(n), static_cast<i64>(n), 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    Vec p{1.0};
    f64 den = 1.0;
    for (std::size_t j = 0; j < n; ++j) {
      if (j == i) continue;
      Vec q(p.size() + 1, 0.0);
      for (std::size_t k = 0; k < p.size(); ++k) {
        q[k] += p[k];
        q[k + 1] -= p[k] * nodes[j];
      }
      p = std::move(q);
      den *= nodes[i] - nodes[j];
    }
    if (den == 0.0) return Matrix::nan_matrix(static_cast<i64>(n), static_cast<i64>(n));
    for (std::size_t k = 0; k < n; ++k) m(static_cast<i64>(i), static_cast<i64>(k)) = p[k] / den;
  }
  return m;
}

// Newton form c_0 + c_1 (x - x_0) + c_2 (x - x_0)(x - x_1) + ... expanded to a monomial polynomial (needs len(c) - 1 nodes)
inline std::vector<double> newton_form_to_poly(std::span<const double> nodes, std::span<const double> c) {
  if (c.empty() || nodes.size() + 1 < c.size() || c.size() > 5000) return {};
  Vec p{c.back()};
  for (std::size_t k = c.size() - 1; k-- > 0;) {
    Vec q(p.size() + 1, 0.0);
    for (std::size_t i = 0; i < p.size(); ++i) {
      q[i] += p[i];
      q[i + 1] -= p[i] * nodes[k];
    }
    q.back() += c[k];
    p = std::move(q);
  }
  return detail::poly::pnorm(std::move(p));
}

// Bernstein basis polynomial b_{i,n}(t) = C(n,i) t^i (1-t)^(n-i); zero for i outside 0..n, NaN for n < 0
inline double bernstein_basis(std::int64_t n, std::int64_t i, double t) {
  if (n < 0) return NaN;
  if (i < 0 || i > n) return 0.0;
  return detail::poly::pbinom(n, i) * std::pow(t, static_cast<f64>(i)) * std::pow(1.0 - t, static_cast<f64>(n - i));
}

// Value at t of the Bezier curve with the given control values (de Casteljau)
inline double bezier_eval(std::span<const double> control, double t) {
  if (control.empty()) return NaN;
  Vec b(control.begin(), control.end());
  for (std::size_t r = 1; r < b.size(); ++r)
    for (std::size_t i = 0; i + r < b.size(); ++i) b[i] = (1.0 - t) * b[i] + t * b[i + 1];
  return b[0];
}

// Power-basis polynomial (highest first, variable t) of a Bernstein/Bezier form with the given control values
inline std::vector<double> bernstein_to_poly(std::span<const double> control) {
  using detail::poly::pbinom;
  std::size_t n1 = control.size();
  if (n1 == 0 || n1 > 500) return {};
  i64 n = static_cast<i64>(n1) - 1;
  Vec asc(n1, 0.0);
  for (i64 j = 0; j <= n; ++j) {
    f64 s = 0.0;
    for (i64 i = 0; i <= j; ++i) s += (((j - i) % 2) ? -1.0 : 1.0) * pbinom(j, i) * control[static_cast<std::size_t>(i)];
    asc[static_cast<std::size_t>(j)] = pbinom(n, j) * s;
  }
  return Vec(asc.rbegin(), asc.rend());
}

// Bernstein (Bezier control) values on [0, 1] of a monomial polynomial of degree n = len(p) - 1
inline std::vector<double> poly_to_bernstein(std::span<const double> p) {
  using detail::poly::pbinom;
  std::size_t n1 = p.size();
  if (n1 == 0 || n1 > 500) return {};
  i64 n = static_cast<i64>(n1) - 1;
  Vec b(n1, 0.0);
  for (i64 i = 0; i <= n; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j <= i; ++j) s += pbinom(i, j) / pbinom(n, j) * p[static_cast<std::size_t>(n - j)];
    b[static_cast<std::size_t>(i)] = s;
  }
  return b;
}

}  // namespace scrub::math
