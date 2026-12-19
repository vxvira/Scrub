// Time-series decomposition and state-space smoothing: classical (moving-average) seasonal decomposition, STL, seasonal indices /
// adjustment / strength, polynomial detrending, the Hodrick-Prescott, Baxter-King and Christiano-Fitzgerald filters, and Kalman
// filtering / smoothing / forecasting / maximum-likelihood fitting of the local level and local linear trend models (with two
// online streams).
//
// Conventions (namespace scrub::math::ts, see ts_filters.hpp for the series rules)
//  * Row-aligned outputs have the length of the input. Leading and trailing NaN of the input stay NaN in every output; the phase of a
//    seasonal pattern starts at the first finite value. A NaN inside the series gives NaN, except for the functions documented to
//    handle gaps (detrend, hp_filter and the Kalman functions treat interior NaN as a missing observation).
//  * Invalid arguments (period < 2, series shorter than two periods, unknown model name, negative variance) give NaN output of the
//    natural shape.
//  * State-space models start from an exactly diffuse prior on the d initial states (d = 1 for the local level model, 2 for the local
//    linear trend model; Koopman's exact initial filter and smoother), so results do not depend on the scale of the data. The
//    log-likelihood is the exact diffuse one (Durbin & Koopman 2012, eq. 7.2.x; the same value as statsmodels with exact diffuse
//    initialisation): a diffuse row (one of the first d informative observations) contributes -(ln 2 pi + ln F_inf) / 2 only.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "numerical_optimize.hpp"
#include "regression.hpp"
#include "streams.hpp"
#include "ts_filters.hpp"

namespace scrub::math::ts {

namespace detail {

constexpr f64 kPi = 3.14159265358979323846;

inline bool isnanv(f64 v) { return v != v; }

// the stretch [lo, hi) between the first and the last non-NaN value; ok = false when the series is all NaN or holds an infinity
inline Seg trim_ends(Span x) {
  Seg s;
  std::size_t lo = 0, hi = x.size();
  while (lo < hi && isnanv(x[lo])) ++lo;
  while (hi > lo && isnanv(x[hi - 1])) --hi;
  s.lo = lo;
  s.hi = hi;
  s.ok = hi > lo;
  for (std::size_t i = lo; i < hi && s.ok; ++i)
    if (std::isinf(x[i])) s.ok = false;
  return s;
}

inline int model_id(std::string_view m) {
  if (la::ieq(m, "additive") || la::ieq(m, "add")) return 0;
  if (la::ieq(m, "multiplicative") || la::ieq(m, "mul") || la::ieq(m, "mult")) return 1;
  return -1;
}

inline f64 var_pop(const Vec& v) {
  const f64 m = mean_of(v);
  f64 s = 0.0;
  for (const f64 e : v) s += (e - m) * (e - m);
  return s / static_cast<f64>(v.size());
}

// variance of v below 1e-24 of its squared mean (a constant series up to rounding)
inline bool numerically_constant(const Vec& v) {
  const f64 m = mean_of(v);
  return var_pop(v) <= 1e-24 * (m * m + var_pop(v));
}

// ------------------------------------------------------------------------------------------------ classical decomposition
struct Classic {
  bool ok = false;
  Vec trend, seasonal, resid, indices;
};

// least-squares line through the points (t0 + i, y[i]) -> slope, intercept
inline void line_fit(const f64* y, i64 t0, i64 m, f64& slope, f64& icpt) {
  f64 st = 0.0, sy = 0.0;
  for (i64 i = 0; i < m; ++i) {
    st += static_cast<f64>(t0 + i);
    sy += y[i];
  }
  const f64 mt = st / static_cast<f64>(m), my = sy / static_cast<f64>(m);
  f64 sxx = 0.0, sxy = 0.0;
  for (i64 i = 0; i < m; ++i) {
    const f64 dt = static_cast<f64>(t0 + i) - mt;
    sxx += dt * dt;
    sxy += dt * (y[i] - my);
  }
  slope = sxx > 0.0 ? sxy / sxx : 0.0;
  icpt = my - slope * mt;
}

inline Classic classical(const Vec& v, i64 period, int model, bool extrapolate) {
  Classic r;
  const i64 n = static_cast<i64>(v.size());
  if (period < 2 || n < 2 * period || model < 0) return r;
  if (model == 1)
    for (const f64 e : v)
      if (!(e > 0.0)) return r;
  Vec trend(static_cast<std::size_t>(n), NaN);
  const i64 half = period / 2;
  if (period % 2 == 0) {
    for (i64 t = half; t + half < n; ++t) {
      f64 s = 0.5 * v[static_cast<std::size_t>(t - half)] + 0.5 * v[static_cast<std::size_t>(t + half)];
      for (i64 j = t - half + 1; j <= t + half - 1; ++j) s += v[static_cast<std::size_t>(j)];
      trend[static_cast<std::size_t>(t)] = s / static_cast<f64>(period);
    }
  } else {
    for (i64 t = half; t + half < n; ++t) {
      f64 s = 0.0;
      for (i64 j = t - half; j <= t + half; ++j) s += v[static_cast<std::size_t>(j)];
      trend[static_cast<std::size_t>(t)] = s / static_cast<f64>(period);
    }
  }
  if (extrapolate) {
    const i64 front = half, back = n - 1 - half;
    const i64 np = period;
    const i64 front_last = std::min(front + np, back + 1);  // fit points [front, front_last)
    f64 k, c;
    line_fit(trend.data() + front, front, front_last - front, k, c);
    for (i64 t = 0; t < front; ++t) trend[static_cast<std::size_t>(t)] = k * static_cast<f64>(t) + c;
    const i64 back_first = std::max(front, back - np + 1);  // fit points [back_first, back]
    line_fit(trend.data() + back_first, back_first, back - back_first + 1, k, c);
    for (i64 t = back + 1; t < n; ++t) trend[static_cast<std::size_t>(t)] = k * static_cast<f64>(t) + c;
  }
  // phase means of the detrended series (NaN trend rows skipped)
  Vec det(static_cast<std::size_t>(n), NaN);
  for (i64 t = 0; t < n; ++t) {
    const f64 tr = trend[static_cast<std::size_t>(t)];
    if (isnanv(tr)) continue;
    det[static_cast<std::size_t>(t)] = model == 1 ? v[static_cast<std::size_t>(t)] / tr : v[static_cast<std::size_t>(t)] - tr;
  }
  Vec avg(static_cast<std::size_t>(period), 0.0);
  for (i64 p = 0; p < period; ++p) {
    f64 s = 0.0;
    i64 c = 0;
    for (i64 t = p; t < n; t += period)
      if (!isnanv(det[static_cast<std::size_t>(t)])) {
        s += det[static_cast<std::size_t>(t)];
        ++c;
      }
    if (c == 0) return r;
    avg[static_cast<std::size_t>(p)] = s / static_cast<f64>(c);
  }
  const f64 m = mean_of(avg);
  for (auto& e : avg) e = model == 1 ? e / m : e - m;
  r.seasonal.resize(static_cast<std::size_t>(n));
  r.resid.resize(static_cast<std::size_t>(n));
  for (i64 t = 0; t < n; ++t) {
    const f64 s = avg[static_cast<std::size_t>(t % period)];
    r.seasonal[static_cast<std::size_t>(t)] = s;
    const f64 xv = v[static_cast<std::size_t>(t)], tr = trend[static_cast<std::size_t>(t)];
    r.resid[static_cast<std::size_t>(t)] = model == 1 ? xv / s / tr : xv - tr - s;
  }
  r.trend = std::move(trend);
  r.indices = std::move(avg);
  r.ok = true;
  return r;
}

// ------------------------------------------------------------------------------------------------ STL (Cleveland et al. 1990)
namespace stl {

inline f64 cube(f64 x) { return x * x * x; }

// local (degree 0 or 1) tricube-weighted fit evaluated at position xs (1-based) from the window [nleft, nright]; NaN when all weights are 0
inline f64 est(const f64* y, i64 n, i64 len, i64 deg, i64 xs, i64 nleft, i64 nright, f64* w, bool userw, const f64* rw) {
  const f64 range = static_cast<f64>(n) - 1.0;
  f64 h = static_cast<f64>(std::max(xs - nleft, nright - xs));
  if (len > n) h += static_cast<f64>((len - n) / 2);
  const f64 h9 = 0.999 * h, h1 = 0.001 * h;
  f64 a = 0.0;
  for (i64 j = nleft; j <= nright; ++j) {
    f64& wj = w[j - 1];
    wj = 0.0;
    const f64 r = std::fabs(static_cast<f64>(j - xs));
    if (r <= h9) {
      wj = r <= h1 ? 1.0 : cube(1.0 - cube(r / h));
      if (userw) wj *= rw[j - 1];
      a += wj;
    }
  }
  if (a <= 0.0) return NaN;
  for (i64 j = nleft; j <= nright; ++j) w[j - 1] /= a;
  if (h > 0.0 && deg > 0) {
    f64 aa = 0.0;
    for (i64 j = nleft; j <= nright; ++j) aa += w[j - 1] * static_cast<f64>(j);
    f64 b = static_cast<f64>(xs) - aa;
    f64 c = 0.0;
    for (i64 j = nleft; j <= nright; ++j) c += w[j - 1] * (static_cast<f64>(j) - aa) * (static_cast<f64>(j) - aa);
    if (std::sqrt(c) > 0.001 * range) {
      b /= c;
      for (i64 j = nleft; j <= nright; ++j) w[j - 1] *= (b * (static_cast<f64>(j) - aa) + 1.0);
    }
  }
  f64 ys = 0.0;
  for (i64 j = nleft; j <= nright; ++j) ys += w[j - 1] * y[j - 1];
  return ys;
}

// loess smooth of y[0..n) with window `len` at every point (jump 1)
inline void ess(const f64* y, i64 n, i64 len, i64 deg, bool userw, const f64* rw, f64* ys, f64* w) {
  if (n < 2) {
    ys[0] = y[0];
    return;
  }
  if (len >= n) {
    for (i64 i = 0; i < n; ++i) {
      const f64 v = est(y, n, len, deg, i + 1, 1, n, w, userw, rw);
      ys[i] = isnanv(v) ? y[i] : v;
    }
    return;
  }
  const i64 nsh = (len + 2) / 2;
  i64 nleft = 1, nright = len;
  for (i64 i = 0; i < n; ++i) {
    if (i + 1 > nsh && nright != n) {
      ++nleft;
      ++nright;
    }
    const f64 v = est(y, n, len, deg, i + 1, nleft, nright, w, userw, rw);
    ys[i] = isnanv(v) ? y[i] : v;
  }
}

// moving average of length len: ave[0 .. n - len]
inline void ma(const f64* x, i64 n, i64 len, f64* ave) {
  const i64 newn = n - len + 1;
  const f64 flen = static_cast<f64>(len);
  f64 v = 0.0;
  for (i64 i = 0; i < len; ++i) v += x[i];
  ave[0] = v / flen;
  i64 k = len, m = 0;
  for (i64 j = 1; j < newn; ++j) {
    v += x[k] - x[m];
    ave[j] = v / flen;
    ++k;
    ++m;
  }
}

struct Work {
  i64 n, np, ns, nt, nl;
  const Vec* y;
  Vec trend, season, rw, w0, w1, w2, w3, w4;
  bool userw = false;
};

// cycle-subseries smoothing: season_ext (length n + 2 np) from the detrended series w.w0
inline void ss(Work& w, f64* season_ext) {
  const i64 n = w.n, np = w.np;
  Vec s1(static_cast<std::size_t>(n + 2 * np)), s2(static_cast<std::size_t>(n + 2 * np)), s3(static_cast<std::size_t>(n + 2 * np)), s4(static_cast<std::size_t>(n + 2 * np));
  for (i64 j = 0; j < np; ++j) {
    const i64 k = (n - (j + 1)) / np + 1;
    for (i64 i = 0; i < k; ++i) s1[static_cast<std::size_t>(i)] = w.w0[static_cast<std::size_t>(i * np + j)];
    if (w.userw)
      for (i64 i = 0; i < k; ++i) s3[static_cast<std::size_t>(i)] = w.rw[static_cast<std::size_t>(i * np + j)];
    ess(s1.data(), k, w.ns, 1, w.userw, s3.data(), s2.data() + 1, s4.data());
    f64 v = est(s1.data(), k, w.ns, 1, 0, 1, std::min(w.ns, k), s4.data(), w.userw, s3.data());
    s2[0] = isnanv(v) ? s2[1] : v;
    v = est(s1.data(), k, w.ns, 1, k + 1, std::max<i64>(1, k - w.ns + 1), k, s4.data(), w.userw, s3.data());
    s2[static_cast<std::size_t>(k + 1)] = isnanv(v) ? s2[static_cast<std::size_t>(k)] : v;
    for (i64 m = 0; m < k + 2; ++m) season_ext[m * np + j] = s2[static_cast<std::size_t>(m)];
  }
}

inline void onestp(Work& w, int inner) {
  const i64 n = w.n, np = w.np;
  const Vec& y = *w.y;
  for (int it = 0; it < inner; ++it) {
    for (i64 i = 0; i < n; ++i) w.w0[static_cast<std::size_t>(i)] = y[static_cast<std::size_t>(i)] - w.trend[static_cast<std::size_t>(i)];
    ss(w, w.w1.data());
    // low-pass filter of the extended cycle-subseries: moving averages np, np, 3, then a loess smooth
    ma(w.w1.data(), n + 2 * np, np, w.w2.data());
    ma(w.w2.data(), n + np + 1, np, w.w0.data());
    ma(w.w0.data(), n + 2, 3, w.w2.data());
    ess(w.w2.data(), n, w.nl, 1, false, nullptr, w.w0.data(), w.w4.data());
    for (i64 i = 0; i < n; ++i) {
      const std::size_t u = static_cast<std::size_t>(i);
      w.season[u] = w.w1[static_cast<std::size_t>(np + i)] - w.w0[u];
      w.w0[u] = y[u] - w.season[u];
    }
    ess(w.w0.data(), n, w.nt, 1, w.userw, w.rw.data(), w.trend.data(), w.w2.data());
  }
}

inline void robustness(Work& w) {
  const i64 n = w.n;
  const Vec& y = *w.y;
  Vec r(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) r[static_cast<std::size_t>(i)] = std::fabs(y[static_cast<std::size_t>(i)] - (w.trend[static_cast<std::size_t>(i)] + w.season[static_cast<std::size_t>(i)]));
  Vec s = r;
  const i64 m0 = n / 2, m1 = n - m0 - 1;
  std::nth_element(s.begin(), s.begin() + m0, s.end());
  const f64 a = s[static_cast<std::size_t>(m0)];
  std::nth_element(s.begin(), s.begin() + m1, s.end());
  const f64 b = s[static_cast<std::size_t>(m1)];
  const f64 cmad = 3.0 * (a + b);
  if (cmad == 0.0) {
    std::fill(w.rw.begin(), w.rw.end(), 1.0);
    return;
  }
  const f64 c9 = 0.999 * cmad, c1 = 0.001 * cmad;
  for (i64 i = 0; i < n; ++i) {
    const f64 v = r[static_cast<std::size_t>(i)];
    w.rw[static_cast<std::size_t>(i)] = v <= c1 ? 1.0 : (v <= c9 ? (1.0 - (v / cmad) * (v / cmad)) * (1.0 - (v / cmad) * (v / cmad)) : 0.0);
  }
}

}  // namespace stl

struct StlOut {
  bool ok = false;
  Vec trend, seasonal, resid;
};

// arguments must be valid (checked by the callers): np >= 2, n >= 2 np, ns / nt / nl odd
inline StlOut stl_run(const Vec& y, i64 np, i64 ns, i64 nt, i64 nl, bool robust) {
  StlOut o;
  const i64 n = static_cast<i64>(y.size());
  stl::Work w;
  w.n = n;
  w.np = np;
  w.ns = ns;
  w.nt = nt;
  w.nl = nl;
  w.y = &y;
  const std::size_t big = static_cast<std::size_t>(n + 2 * np);
  w.trend.assign(static_cast<std::size_t>(n), 0.0);
  w.season.assign(static_cast<std::size_t>(n), 0.0);
  w.rw.assign(static_cast<std::size_t>(n), 1.0);
  w.w0.assign(big, 0.0);
  w.w1.assign(big, 0.0);
  w.w2.assign(big, 0.0);
  w.w3.assign(big, 0.0);
  w.w4.assign(big, 0.0);
  const int inner = robust ? 2 : 5, outer = robust ? 15 : 0;
  int k = 0;
  while (true) {
    stl::onestp(w, inner);
    ++k;
    if (k > outer) break;
    stl::robustness(w);
    w.userw = true;
  }
  o.resid.resize(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) {
    const std::size_t u = static_cast<std::size_t>(i);
    if (!std::isfinite(w.trend[u]) || !std::isfinite(w.season[u])) return o;
    o.resid[u] = y[u] - w.season[u] - w.trend[u];
  }
  o.trend = std::move(w.trend);
  o.seasonal = std::move(w.season);
  o.ok = true;
  return o;
}

// validated STL on a segment; trend / low_pass = 0 pick the default (smallest odd integer >= 1.5 period / (1 - 1.5 / seasonal), smallest odd > period)
inline StlOut stl_checked(const Vec& v, i64 period, i64 seasonal, i64 trend, i64 low_pass, bool robust) {
  StlOut bad;
  const i64 n = static_cast<i64>(v.size());
  if (period < 2 || n < 2 * period || seasonal < 3 || seasonal % 2 == 0) return bad;
  if (trend == 0) {
    trend = static_cast<i64>(std::ceil(1.5 * static_cast<f64>(period) / (1.0 - 1.5 / static_cast<f64>(seasonal))));
    if (trend % 2 == 0) ++trend;
  }
  if (low_pass == 0) {
    low_pass = period + 1;
    if (low_pass % 2 == 0) ++low_pass;
  }
  if (trend < 3 || trend % 2 == 0 || trend <= period || low_pass < 3 || low_pass % 2 == 0 || low_pass <= period) return bad;
  return stl_run(v, period, seasonal, trend, low_pass, robust);
}

// ------------------------------------------------------------------------------------------------ Kalman filter / smoother
// Univariate observation y_t = Z a_t + e_t (var H), a_{t+1} = T a_t + eta_t with d = 1 (local level: Z = 1, T = 1, Q = q0) or d = 2
// (local linear trend: Z = (1, 0), T = [[1, 1], [0, 1]], Q = diag(q0, q1); state = (level, slope)). The d initial states have a
// diffuse (infinite variance) prior, handled exactly (Koopman 1997; Durbin & Koopman 2012, ch. 5): covariances are P_* + kappa P_inf
// with kappa -> infinity, and both parts are propagated. Symmetric 2 x 2 matrices are stored as (p00, p01, p11).
using S2 = std::array<f64, 3>;
using V2 = std::array<f64, 2>;

struct KfRow {
  V2 ap{}, af{}, Ms{}, Mi{};  // predicted / filtered state, P_* Z', P_inf Z'
  S2 Ps{}, Pi{}, Psf{};       // predicted P_*, predicted P_inf, filtered P_*
  f64 v = 0.0, Fs = 0.0, Fi = 0.0;
  bool obs = false, dif = false;  // observed row / diffuse update (F_inf > 0)
};

struct KfFilter {
  int d;
  f64 H, q0, q1;
  V2 a{0.0, 0.0};
  S2 P{0.0, 0.0, 0.0}, Pi;
  int rank;
  f64 loglik = 0.0;
  KfFilter(int d_, f64 H_, f64 q0_, f64 q1_) : d(d_), H(H_), q0(q0_), q1(q1_), Pi{1.0, 0.0, d_ == 2 ? 1.0 : 0.0}, rank(d_) {}

  // measurement update with y (NaN = missing); records the predicted values and the update terms in r and leaves the filtered state
  bool update(f64 y, KfRow& r) {
    r.ap = a;
    r.Ps = P;
    r.Pi = Pi;
    r.obs = !isnanv(y);
    r.dif = false;
    if (!r.obs) {
      r.af = a;
      r.Psf = P;
      return true;
    }
    r.Ms = {P[0], P[1]};
    r.Mi = {Pi[0], Pi[1]};
    r.Fs = P[0] + H;
    r.Fi = Pi[0];
    r.v = y - a[0];
    if (rank > 0 && r.Fi > 1e-8) {
      r.dif = true;
      const f64 fi = r.Fi;
      loglik += -0.5 * (std::log(2.0 * kPi) + std::log(fi));
      a[0] += r.Mi[0] / fi * r.v;
      if (d == 2) a[1] += r.Mi[1] / fi * r.v;
      const f64 g = r.Fs / (fi * fi);
      const f64 Mi0 = r.Mi[0], Mi1 = r.Mi[1], Ms0 = r.Ms[0], Ms1 = r.Ms[1];
      S2 Pn{P[0] + Mi0 * Mi0 * g - 2.0 * Ms0 * Mi0 / fi, P[1] + Mi0 * Mi1 * g - (Ms0 * Mi1 + Mi0 * Ms1) / fi, P[2] + Mi1 * Mi1 * g - 2.0 * Ms1 * Mi1 / fi};
      P = Pn;
      Pi = {Pi[0] - Mi0 * Mi0 / fi, Pi[1] - Mi0 * Mi1 / fi, Pi[2] - Mi1 * Mi1 / fi};
      if (--rank == 0) Pi = {0.0, 0.0, 0.0};
    } else {
      const f64 f = r.Fs;
      if (!(f > 0.0) || !std::isfinite(f)) return false;
      loglik += -0.5 * (std::log(2.0 * kPi) + std::log(f) + r.v * r.v / f);
      a[0] += r.Ms[0] / f * r.v;
      if (d == 2) a[1] += r.Ms[1] / f * r.v;
      // P - M M' / F in cancellation-free form for the entries that touch the observed state
      P = {P[0] * H / f, P[1] * H / f, d == 2 ? P[2] - r.Ms[1] * r.Ms[1] / f : 0.0};
    }
    r.af = a;
    r.Psf = P;
    return std::isfinite(a[0]) && std::isfinite(P[0]);
  }
  void predict() {
    if (d == 1) {
      P[0] += q0;
    } else {
      a = {a[0] + a[1], a[1]};
      P = {P[0] + 2.0 * P[1] + P[2] + q0, P[1] + P[2], P[2] + q1};
      Pi = {Pi[0] + 2.0 * Pi[1] + Pi[2], Pi[1] + Pi[2], Pi[2]};
    }
  }
};

struct Kf {
  bool ok = false;
  int d = 1;
  i64 n = 0;
  f64 H = 0.0, loglik = 0.0;
  std::vector<KfRow> row;
  bool proper = false;  // the diffuse period ended (at least d informative observations)
  V2 a_next{0.0, 0.0};
  S2 P_next{0.0, 0.0, 0.0};
};

inline Kf kf_run(const Vec& y, int d, f64 H, f64 q0, f64 q1, bool store = true) {
  Kf k;
  k.d = d;
  k.H = H;
  k.n = static_cast<i64>(y.size());
  KfFilter f(d, H, q0, q1);
  if (store) k.row.resize(y.size());
  KfRow tmp;
  for (std::size_t t = 0; t < y.size(); ++t) {
    KfRow& r = store ? k.row[t] : tmp;
    if (!f.update(y[t], r)) return k;
    f.predict();
  }
  k.loglik = f.loglik;
  k.proper = f.rank == 0;
  k.a_next = f.a;
  k.P_next = f.P;
  k.ok = std::isfinite(f.loglik);
  return k;
}

using M2 = std::array<f64, 4>;  // row-major 2 x 2
inline M2 mm(const M2& A, const M2& B) {
  return {A[0] * B[0] + A[1] * B[2], A[0] * B[1] + A[1] * B[3], A[2] * B[0] + A[3] * B[2], A[2] * B[1] + A[3] * B[3]};
}
inline M2 mt(const M2& A) { return {A[0], A[2], A[1], A[3]}; }
inline M2 madd(const M2& A, const M2& B) { return {A[0] + B[0], A[1] + B[1], A[2] + B[2], A[3] + B[3]}; }
inline M2 sym(const S2& P) { return {P[0], P[1], P[1], P[2]}; }

// fixed-interval smoother: Durbin-Koopman backward recursion with the exact initial (diffuse) extension, r = r0 + r1 / kappa,
// N = N0 + N1 / kappa + N2 / kappa^2: smoothed state = a + P_* r0 + P_inf r1, covariance P_* - P_* N0 P_* - (P_* N1 P_inf + P_inf N1 P_*)
// - P_inf N2 P_inf. After the diffuse period r1 = 0 and the recursion is the ordinary one.
struct Smooth {
  std::vector<V2> a;
  std::vector<S2> V;
};
inline Smooth kf_smooth(const Kf& k) {
  Smooth s;
  const std::size_t n = static_cast<std::size_t>(k.n);
  s.a.resize(n);
  s.V.resize(n);
  V2 r0{0.0, 0.0}, r1{0.0, 0.0};
  M2 N0{}, N1{}, N2{};
  const M2 T = k.d == 1 ? M2{1.0, 0.0, 0.0, 0.0} : M2{1.0, 1.0, 0.0, 1.0};
  auto tv = [](const M2& A, const V2& x) { return V2{A[0] * x[0] + A[1] * x[1], A[2] * x[0] + A[3] * x[1]}; };
  for (std::size_t t = n; t-- > 0;) {
    const KfRow& w = k.row[t];
    M2 L0 = T, L1{0.0, 0.0, 0.0, 0.0};
    f64 zv0 = 0.0, zv1 = 0.0, zz0 = 0.0, zz1 = 0.0, zz2 = 0.0;  // Z'v/F and Z'Z/F terms (first component only)
    if (w.obs) {
      if (w.dif) {
        const f64 fi = w.Fi;
        // K0 = T M_inf / F_inf, K1 = T (M_* - M_inf F_* / F_inf) / F_inf
        const V2 K0 = tv(T, V2{w.Mi[0] / fi, w.Mi[1] / fi});
        const V2 K1 = tv(T, V2{(w.Ms[0] - w.Mi[0] * w.Fs / fi) / fi, (w.Ms[1] - w.Mi[1] * w.Fs / fi) / fi});
        L0 = {T[0] - K0[0], T[1], T[2] - K0[1], T[3]};
        L1 = {-K1[0], 0.0, -K1[1], 0.0};
        zv1 = w.v / fi;
        zz1 = 1.0 / fi;
        zz2 = -w.Fs / (fi * fi);
      } else {
        const f64 f = w.Fs;
        if (k.d == 1) {
          L0 = {k.H / f, 0.0, 0.0, 0.0};
        } else {
          L0 = {(k.H - w.Ms[1]) / f, 1.0, -w.Ms[1] / f, 1.0};
        }
        zv0 = w.v / f;
        zz0 = 1.0 / f;
      }
    }
    const M2 L0t = mt(L0), L1t = mt(L1);
    const V2 r0n{zv0 + L0t[0] * r0[0] + L0t[1] * r0[1], L0t[2] * r0[0] + L0t[3] * r0[1]};
    const V2 r1n{zv1 + L0t[0] * r1[0] + L0t[1] * r1[1] + L1t[0] * r0[0] + L1t[1] * r0[1], L0t[2] * r1[0] + L0t[3] * r1[1] + L1t[2] * r0[0] + L1t[3] * r0[1]};
    const M2 ZZ0{zz0, 0.0, 0.0, 0.0}, ZZ1{zz1, 0.0, 0.0, 0.0}, ZZ2{zz2, 0.0, 0.0, 0.0};
    const M2 N0n = madd(mm(mm(L0t, N0), L0), ZZ0);
    const M2 N1n = madd(madd(mm(mm(L0t, N1), L0), mm(mm(L1t, N0), L0)), madd(mm(mm(L0t, N0), L1), ZZ1));
    const M2 N2n = madd(madd(mm(mm(L0t, N2), L0), mm(mm(L1t, N1), L0)), madd(madd(mm(mm(L0t, N1), L1), mm(mm(L1t, N0), L1)), ZZ2));
    const M2 Ps = sym(w.Ps), Pi = sym(w.Pi);
    const V2 pr0 = tv(Ps, r0n), pr1 = tv(Pi, r1n);
    s.a[t] = {w.ap[0] + pr0[0] + pr1[0], w.ap[1] + pr0[1] + pr1[1]};
    const M2 A = mm(mm(Ps, N0n), Ps);
    const M2 B = mm(mm(Ps, N1n), Pi);
    const M2 Cm = mm(mm(Pi, N2n), Pi);
    // the covariance is on the filtered side where possible: P_* - P_* N0 P_* - ... (P_* N1 P_inf)' symmetrised
    const M2 Bt = mt(B);
    s.V[t] = {w.Ps[0] - A[0] - (B[0] + Bt[0]) - Cm[0], w.Ps[1] - A[1] - (B[1] + Bt[1]) - Cm[1], w.Ps[2] - A[3] - (B[3] + Bt[3]) - Cm[3]};
    r0 = r0n;
    r1 = r1n;
    N0 = N0n;
    N1 = N1n;
    N2 = N2n;
  }
  return s;
}

// finite-value check of the variances (non-negative, finite)
inline bool var_ok(f64 h, f64 q0, f64 q1) { return std::isfinite(h) && std::isfinite(q0) && std::isfinite(q1) && h >= 0.0 && q0 >= 0.0 && q1 >= 0.0; }

// number of non-NaN values
inline i64 count_obs(const Vec& v) {
  i64 c = 0;
  for (const f64 e : v)
    if (!isnanv(e)) ++c;
  return c;
}

// variance of the first differences of consecutive non-NaN pairs (starting scale of the fits); 0 when there are fewer than 3 pairs
inline f64 diff_var(const Vec& v) {
  f64 s = 0.0, s2 = 0.0;
  i64 c = 0;
  for (std::size_t i = 1; i < v.size(); ++i)
    if (!isnanv(v[i]) && !isnanv(v[i - 1])) {
      const f64 d = v[i] - v[i - 1];
      s += d;
      s2 += d * d;
      ++c;
    }
  if (c < 3) return 0.0;
  const f64 m = s / static_cast<f64>(c);
  return std::max(0.0, s2 / static_cast<f64>(c) - m * m);
}

// maximum-likelihood fit of the variances of a d-state model; returns {h, q0, q1, loglik} or NaN
inline std::array<f64, 4> kf_fit(const Vec& v, int d) {
  const std::array<f64, 4> bad{NaN, NaN, NaN, NaN};
  if (count_obs(v) < 8 + d) return bad;
  const f64 vd = diff_var(v);
  if (!(vd > 0.0)) return bad;
  const f64 lo = std::log(1e-10 * vd);
  auto unpack = [&](const Vec& u, f64& h, f64& q0, f64& q1) {
    h = std::exp(std::max(u[0], lo));
    q0 = std::exp(std::max(u[1], lo));
    q1 = d == 2 ? std::exp(std::max(u[2], lo)) : 0.0;
  };
  auto obj = [&](const Vec& u) {
    f64 h, q0, q1;
    unpack(u, h, q0, q1);
    const Kf k = kf_run(v, d, h, q0, q1, false);
    return k.ok ? -k.loglik : 1e300;
  };
  std::vector<Vec> starts;
  if (d == 1) {
    for (const f64 q : {0.05, 0.5, 5.0}) {
      const f64 h = vd / (2.0 + q);
      starts.push_back({std::log(h), std::log(q * h)});
    }
  } else {
    for (const auto& c : std::vector<std::array<f64, 3>>{{1.0, 0.1, 0.001}, {1.0, 0.01, 0.0001}, {0.3, 1.0, 0.05}}) {
      const f64 sc = vd / (c[0] + c[1] + c[2]);
      starts.push_back({std::log(c[0] * sc), std::log(c[1] * sc), std::log(c[2] * sc)});
    }
  }
  Vec best;
  f64 bestf = Inf;
  for (auto u0 : starts) {
    ::scrub::math::MinResult res;
    for (int rep = 0; rep < 6; ++rep) {
      res = ::scrub::math::nelder_mead_minimize(obj, u0, 1e-11, 1e-14, 4000);
      if (!(res.fx < 1e299)) break;
      u0 = res.x;
    }
    if (res.fx < bestf) {
      bestf = res.fx;
      best = res.x;
    }
  }
  if (!(bestf < 1e299)) return bad;
  f64 h, q0, q1;
  unpack(best, h, q0, q1);
  return {h, q0, q1, -bestf};
}

}  // namespace detail

// ===============================================================================================================
// Classical decomposition, seasonal indices / adjustment / strength, STL
// ===============================================================================================================

// Classical decomposition x = trend + seasonal + resid ("additive") or trend * seasonal * resid ("multiplicative"): the trend is the
// centred moving average over one period (weights 1/period, with half weights at both ends for even periods), seasonal factors are
// the phase means of the detrended series (centred to sum 0, respectively scaled to mean 1), resid is what is left. The trend (and
// resid) is NaN for the first and last period / 2 rows unless extrapolate = true, which fills them by the least-squares line through
// the `period` closest trend values at each end (statsmodels leaves the last trend value out of the trailing fit; this does not).
// Needs period >= 2, at least two full periods and, for the multiplicative model, positive data.
inline std::tuple<Vec, Vec, Vec> seasonal_decompose(Span x, i64 period, std::string_view model = "additive", bool extrapolate = false) {
  const i64 nx = static_cast<i64>(x.size());
  const std::tuple<Vec, Vec, Vec> bad{detail::nans(nx), detail::nans(nx), detail::nans(nx)};
  const auto s = detail::segment(x);
  if (!s.ok) return bad;
  const auto c = detail::classical(detail::seg_vec(x, s), period, detail::model_id(model), extrapolate);
  if (!c.ok) return bad;
  return {detail::put_seg(nx, s, c.trend), detail::put_seg(nx, s, c.seasonal), detail::put_seg(nx, s, c.resid)};
}

// the `period` seasonal factors (index 0 = phase of the first finite value) of the classical decomposition
inline Vec seasonal_indices(Span x, i64 period, std::string_view model = "additive") {
  const auto s = detail::segment(x);
  const Vec bad = detail::nans(period);
  if (!s.ok) return bad;
  const auto c = detail::classical(detail::seg_vec(x, s), period, detail::model_id(model), false);
  return c.ok ? c.indices : bad;
}

// x - seasonal (additive) or x / seasonal (multiplicative) with the classical decomposition's seasonal factors
inline Vec seasonal_adjust(Span x, i64 period, std::string_view model = "additive") {
  const i64 nx = static_cast<i64>(x.size());
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(nx);
  const int m = detail::model_id(model);
  const auto c = detail::classical(detail::seg_vec(x, s), period, m, false);
  if (!c.ok) return detail::nans(nx);
  Vec out(c.seasonal.size());
  for (std::size_t i = 0; i < out.size(); ++i) {
    const f64 xv = x[s.lo + i];
    out[i] = m == 1 ? xv / c.seasonal[i] : xv - c.seasonal[i];
  }
  return detail::put_seg(nx, s, out);
}

// STL: seasonal-trend decomposition by loess with the statsmodels defaults (seasonal / trend / low-pass degree 1, no jumps).
// seasonal: odd length of the seasonal smoother (>= 3, 7 by default; larger = smoother seasonality), trend / low_pass: odd smoother
// lengths larger than the period (0 = default: smallest odd integer >= 1.5 period / (1 - 1.5 / seasonal), respectively the smallest odd
// integer > period). robust = false runs 5 inner passes; robust = true runs 2 inner passes in 15 outer iterations with bisquare
// robustness weights that make outliers end up in resid. Returns (trend, seasonal, resid) with x = trend + seasonal + resid.
inline std::tuple<Vec, Vec, Vec> stl_decompose(Span x, i64 period, i64 seasonal = 7, i64 trend = 0, i64 low_pass = 0, bool robust = false) {
  const i64 nx = static_cast<i64>(x.size());
  const std::tuple<Vec, Vec, Vec> bad{detail::nans(nx), detail::nans(nx), detail::nans(nx)};
  const auto s = detail::segment(x);
  if (!s.ok) return bad;
  const auto o = detail::stl_checked(detail::seg_vec(x, s), period, seasonal, trend, low_pass, robust);
  if (!o.ok) return bad;
  return {detail::put_seg(nx, s, o.trend), detail::put_seg(nx, s, o.seasonal), detail::put_seg(nx, s, o.resid)};
}

// Strength of seasonality 1 - Var(resid) / Var(seasonal + resid), clipped to [0, 1] (Wang, Smith & Hyndman 2006), from an STL fit
inline f64 seasonal_strength(Span x, i64 period, i64 seasonal = 7) {
  const auto s = detail::segment(x);
  if (!s.ok) return NaN;
  const auto o = detail::stl_checked(detail::seg_vec(x, s), period, seasonal, 0, 0, false);
  if (!o.ok) return NaN;
  Vec sr(o.resid.size());
  for (std::size_t i = 0; i < sr.size(); ++i) sr[i] = o.seasonal[i] + o.resid[i];
  const f64 vs = detail::var_pop(sr);
  if (!(vs > 0.0) || detail::numerically_constant(detail::seg_vec(x, s))) return NaN;
  return std::max(0.0, 1.0 - detail::var_pop(o.resid) / vs);
}

// Strength of trend 1 - Var(resid) / Var(trend + resid), clipped to [0, 1], from an STL fit
inline f64 trend_strength(Span x, i64 period, i64 seasonal = 7) {
  const auto s = detail::segment(x);
  if (!s.ok) return NaN;
  const auto o = detail::stl_checked(detail::seg_vec(x, s), period, seasonal, 0, 0, false);
  if (!o.ok) return NaN;
  Vec tr(o.resid.size());
  for (std::size_t i = 0; i < tr.size(); ++i) tr[i] = o.trend[i] + o.resid[i];
  const f64 vt = detail::var_pop(tr);
  if (!(vt > 0.0) || detail::numerically_constant(detail::seg_vec(x, s))) return NaN;
  return std::max(0.0, 1.0 - detail::var_pop(o.resid) / vt);
}

// ===============================================================================================================
// Detrending and band-pass / trend filters
// ===============================================================================================================

// Residuals of x after removing a least-squares polynomial of the row index (degree 0 = mean, 1 = line, ..., up to 8). NaN rows are
// left out of the fit and stay NaN in the result.
inline Vec detrend(Span x, i64 degree = 1) {
  const i64 nx = static_cast<i64>(x.size());
  Vec out = detail::nans(nx);
  if (degree < 0 || degree > 8) return out;
  i64 cnt = 0;
  for (const f64 e : x) {
    if (std::isinf(e)) return out;
    if (!detail::isnanv(e)) ++cnt;
  }
  if (cnt < degree + 2) return out;
  if (degree == 0) {
    f64 m = 0.0;
    for (const f64 e : x)
      if (!detail::isnanv(e)) m += e;
    m /= static_cast<f64>(cnt);
    for (i64 i = 0; i < nx; ++i)
      if (!detail::isnanv(x[static_cast<std::size_t>(i)])) out[static_cast<std::size_t>(i)] = x[static_cast<std::size_t>(i)] - m;
    return out;
  }
  const f64 mid = 0.5 * static_cast<f64>(nx - 1), sc = 0.5 * static_cast<f64>(std::max<i64>(nx - 1, 1));
  Matrix X(nx, degree, 0.0);
  for (i64 i = 0; i < nx; ++i) {
    const f64 z = (static_cast<f64>(i) - mid) / sc;
    f64 p = z;
    for (i64 j = 0; j < degree; ++j) {
      X(i, j) = p;
      p *= z;
    }
  }
  const auto f = ::scrub::math::reg::detail::fit_ols(X, x, true);
  if (!f.ok()) return out;
  for (std::size_t i = 0; i < f.idx.size(); ++i) out[static_cast<std::size_t>(f.idx[i])] = f.resid[i];
  return out;
}

// Hodrick-Prescott filter: trend minimises sum (x - trend)^2 + lambda sum (second difference of trend)^2 (the order-2 Whittaker
// smoother), cycle = x - trend. Common lambda: 1600 quarterly, 6.25 annual, 129600 monthly (Ravn-Uhlig 2002: 1600 (periods per
// quarter)^4). Interior NaN are interpolated in the trend (and stay NaN in the cycle).
inline std::tuple<Vec, Vec> hp_filter(Span x, f64 lambda = 1600.0) {
  Vec tr = whittaker_smooth(x, lambda, 2);
  Vec cy(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) cy[i] = x[i] - tr[i];
  return {std::move(tr), std::move(cy)};
}

// Baxter-King band-pass filter: symmetric moving average with 2k + 1 weights approximating the ideal filter that passes cycles with a
// period between `low` and `high` rows (weights adjusted to sum to zero). The first and last k rows are NaN. Needs 2 <= low < high,
// k >= 1 and more than 2k rows.
inline Vec baxter_king_filter(Span x, f64 low = 6.0, f64 high = 32.0, i64 k = 12) {
  const i64 nx = static_cast<i64>(x.size());
  Vec out = detail::nans(nx);
  if (!(low >= 2.0 && high > low) || !std::isfinite(high) || k < 1) return out;
  const auto s = detail::segment(x);
  if (!s.ok || static_cast<i64>(s.size()) <= 2 * k) return out;
  const f64 w1 = 2.0 * detail::kPi / high, w2 = 2.0 * detail::kPi / low;
  Vec w(static_cast<std::size_t>(2 * k + 1));
  w[static_cast<std::size_t>(k)] = (w2 - w1) / detail::kPi;
  for (i64 j = 1; j <= k; ++j) {
    const f64 b = (std::sin(w2 * static_cast<f64>(j)) - std::sin(w1 * static_cast<f64>(j))) / (detail::kPi * static_cast<f64>(j));
    w[static_cast<std::size_t>(k + j)] = b;
    w[static_cast<std::size_t>(k - j)] = b;
  }
  const f64 m = detail::mean_of(w);
  for (auto& e : w) e -= m;
  const i64 n = static_cast<i64>(s.size());
  for (i64 t = k; t + k < n; ++t) {
    f64 acc = 0.0;
    for (i64 j = -k; j <= k; ++j) acc += w[static_cast<std::size_t>(k + j)] * x[s.lo + static_cast<std::size_t>(t + j)];
    out[s.lo + static_cast<std::size_t>(t)] = acc;
  }
  return out;
}

// Christiano-Fitzgerald asymmetric full-sample band-pass filter (random-walk assumption) for cycles between `low` and `high` rows. With
// drift = true the linear drift (x_last - x_first) / (n - 1) per row is removed before filtering. Returns (cycle, trend = x - cycle);
// every row gets a value (the weights adapt at both ends). Needs 2 <= low < high and at least 3 rows; O(n^2).
inline std::tuple<Vec, Vec> christiano_fitzgerald_filter(Span x, f64 low = 6.0, f64 high = 32.0, bool drift = true) {
  const i64 nx = static_cast<i64>(x.size());
  std::tuple<Vec, Vec> bad{detail::nans(nx), detail::nans(nx)};
  if (!(low >= 2.0 && high > low) || !std::isfinite(high)) return bad;
  const auto s = detail::segment(x);
  if (!s.ok || s.size() < 3) return bad;
  const i64 n = static_cast<i64>(s.size());
  Vec xs = detail::seg_vec(x, s);
  Vec xa = xs;
  if (drift) {
    const f64 slope = (xs.back() - xs.front()) / static_cast<f64>(n - 1);
    for (i64 i = 0; i < n; ++i) xa[static_cast<std::size_t>(i)] -= static_cast<f64>(i) * slope;
  }
  const f64 a = 2.0 * detail::kPi / high, b = 2.0 * detail::kPi / low;
  Vec Bj(static_cast<std::size_t>(n + 1));
  Bj[0] = (b - a) / detail::kPi;
  for (i64 j = 1; j <= n; ++j) Bj[static_cast<std::size_t>(j)] = (std::sin(b * static_cast<f64>(j)) - std::sin(a * static_cast<f64>(j))) / (detail::kPi * static_cast<f64>(j));
  Vec cum(static_cast<std::size_t>(n + 1), 0.0);  // cum[m] = Bj[1] + ... + Bj[m]
  for (i64 j = 1; j <= n; ++j) cum[static_cast<std::size_t>(j)] = cum[static_cast<std::size_t>(j - 1)] + Bj[static_cast<std::size_t>(j)];
  Vec cyc(static_cast<std::size_t>(n));
  const f64 xl = xa[static_cast<std::size_t>(n - 1)], x0 = xa[0];
  for (i64 i = 0; i < n; ++i) {
    const i64 mf = std::max<i64>(0, n - i - 2);  // future terms B_1 .. B_mf on x_{i+1} .. x_{i+mf}
    const i64 mp = std::max<i64>(0, i - 1);      // past terms B_1 .. B_mp on x_{i-1} .. x_{i-mp}
    const f64 sf = cum[static_cast<std::size_t>(mf)], sp = cum[static_cast<std::size_t>(mp)];
    const f64 B = -0.5 * Bj[0] - sf;
    const f64 A = -Bj[0] - sf - sp - B;
    f64 acc = Bj[0] * xa[static_cast<std::size_t>(i)] + B * xl + A * x0;
    for (i64 j = 1; j <= mf; ++j) acc += Bj[static_cast<std::size_t>(j)] * xa[static_cast<std::size_t>(i + j)];
    for (i64 j = 1; j <= mp; ++j) acc += Bj[static_cast<std::size_t>(j)] * xa[static_cast<std::size_t>(i - j)];
    cyc[static_cast<std::size_t>(i)] = acc;
  }
  Vec trd(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) trd[static_cast<std::size_t>(i)] = xs[static_cast<std::size_t>(i)] - cyc[static_cast<std::size_t>(i)];
  return {detail::put_seg(nx, s, cyc), detail::put_seg(nx, s, trd)};
}

// ===============================================================================================================
// Local level and local linear trend (structural time-series) models
// ===============================================================================================================

namespace detail {
// shared driver: run the filter on the trimmed series; ok = false for invalid input
struct KfJob {
  bool ok = false;
  Seg seg;
  Vec v;
  Kf k;
};
inline KfJob kf_job(Span x, int d, f64 h, f64 q0, f64 q1, i64 min_obs = 0) {
  KfJob j;
  if (!var_ok(h, q0, q1)) return j;
  j.seg = trim_ends(x);
  if (!j.seg.ok) return j;
  j.v = seg_vec(x, j.seg);
  if (count_obs(j.v) < std::max<i64>(min_obs, d)) return j;
  j.k = kf_run(j.v, d, h, q0, q1);
  j.ok = j.k.ok && j.k.proper;
  return j;
}
}  // namespace detail

// Local level model y_t = mu_t + e_t (var sigma2_obs), mu_{t+1} = mu_t + eta_t (var sigma2_level). Filtered level mu_{t|t} (uses
// observations up to t) and its variance. NaN rows inside the series are missing observations (the level carries forward, its
// variance grows); leading / trailing NaN rows stay NaN.
inline std::tuple<Vec, Vec> local_level_filter(Span x, f64 sigma2_obs, f64 sigma2_level) {
  const i64 nx = static_cast<i64>(x.size());
  const auto j = detail::kf_job(x, 1, sigma2_obs, sigma2_level, 0.0);
  if (!j.ok) return {detail::nans(nx), detail::nans(nx)};
  Vec a(j.v.size()), p(j.v.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = j.k.row[i].af[0];
    p[i] = j.k.row[i].Psf[0];
  }
  return {detail::put_seg(nx, j.seg, a), detail::put_seg(nx, j.seg, p)};
}

// Fixed-interval smoothed level E[mu_t | all observations] and its variance (missing rows are interpolated)
inline std::tuple<Vec, Vec> local_level_smooth(Span x, f64 sigma2_obs, f64 sigma2_level) {
  const i64 nx = static_cast<i64>(x.size());
  const auto j = detail::kf_job(x, 1, sigma2_obs, sigma2_level, 0.0);
  if (!j.ok) return {detail::nans(nx), detail::nans(nx)};
  const auto s = detail::kf_smooth(j.k);
  Vec a(j.v.size()), p(j.v.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = s.a[i][0];
    p[i] = s.V[i][0];
  }
  return {detail::put_seg(nx, j.seg, a), detail::put_seg(nx, j.seg, p)};
}

// Exact diffuse Gaussian log-likelihood of the local level model (the first observation contributes only its diffuse term)
inline f64 local_level_loglik(Span x, f64 sigma2_obs, f64 sigma2_level) {
  const auto j = detail::kf_job(x, 1, sigma2_obs, sigma2_level, 0.0, 2);
  return j.ok ? j.k.loglik : NaN;
}

// Maximum-likelihood fit: (sigma2_obs, sigma2_level, loglik). The variances are bounded below by 1e-10 of the variance of the first
// differences (a boundary solution, e.g. no level shocks, is reported at that bound). Needs 10 non-NaN values.
inline std::tuple<f64, f64, f64> local_level_fit(Span x) {
  const std::tuple<f64, f64, f64> bad{NaN, NaN, NaN};
  const auto s = detail::trim_ends(x);
  if (!s.ok) return bad;
  const auto r = detail::kf_fit(detail::seg_vec(x, s), 1);
  if (!std::isfinite(r[3])) return bad;
  return {r[0], r[1], r[3]};
}

// Forecasts of y for rows n+1 .. n+steps from the filter state after the last finite value: (mean, variance). The mean is flat at the
// last filtered level, the variance grows linearly.
inline std::tuple<Vec, Vec> local_level_forecast(Span x, f64 sigma2_obs, f64 sigma2_level, i64 steps) {
  if (steps < 1) return {Vec{}, Vec{}};
  const auto j = detail::kf_job(x, 1, sigma2_obs, sigma2_level, 0.0);
  if (!j.ok) return {detail::nans(steps), detail::nans(steps)};
  Vec m(static_cast<std::size_t>(steps)), v(static_cast<std::size_t>(steps));
  f64 a = j.k.a_next[0], p = j.k.P_next[0];
  for (i64 i = 0; i < steps; ++i) {
    m[static_cast<std::size_t>(i)] = a;
    v[static_cast<std::size_t>(i)] = p + sigma2_obs;
    p += sigma2_level;
  }
  return {std::move(m), std::move(v)};
}

// Local linear trend model: y_t = mu_t + e_t, mu_{t+1} = mu_t + beta_t + eta_t, beta_{t+1} = beta_t + zeta_t (variances sigma2_obs,
// sigma2_level, sigma2_slope). Filtered level and slope.
inline std::tuple<Vec, Vec> local_linear_trend_filter(Span x, f64 sigma2_obs, f64 sigma2_level, f64 sigma2_slope) {
  const i64 nx = static_cast<i64>(x.size());
  const auto j = detail::kf_job(x, 2, sigma2_obs, sigma2_level, sigma2_slope);
  if (!j.ok) return {detail::nans(nx), detail::nans(nx)};
  Vec a(j.v.size()), b(j.v.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = j.k.row[i].af[0];
    b[i] = j.k.row[i].af[1];
  }
  return {detail::put_seg(nx, j.seg, a), detail::put_seg(nx, j.seg, b)};
}

// Fixed-interval smoothed level and slope of the local linear trend model
inline std::tuple<Vec, Vec> local_linear_trend_smooth(Span x, f64 sigma2_obs, f64 sigma2_level, f64 sigma2_slope) {
  const i64 nx = static_cast<i64>(x.size());
  const auto j = detail::kf_job(x, 2, sigma2_obs, sigma2_level, sigma2_slope);
  if (!j.ok) return {detail::nans(nx), detail::nans(nx)};
  const auto s = detail::kf_smooth(j.k);
  Vec a(j.v.size()), b(j.v.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    a[i] = s.a[i][0];
    b[i] = s.a[i][1];
  }
  return {detail::put_seg(nx, j.seg, a), detail::put_seg(nx, j.seg, b)};
}

// Exact diffuse Gaussian log-likelihood of the local linear trend model (the first two observations contribute only diffuse terms)
inline f64 local_linear_trend_loglik(Span x, f64 sigma2_obs, f64 sigma2_level, f64 sigma2_slope) {
  const auto j = detail::kf_job(x, 2, sigma2_obs, sigma2_level, sigma2_slope, 3);
  return j.ok ? j.k.loglik : NaN;
}

// Maximum-likelihood fit: (sigma2_obs, sigma2_level, sigma2_slope, loglik); same bounds as local_level_fit. Needs 10 non-NaN values.
inline std::tuple<f64, f64, f64, f64> local_linear_trend_fit(Span x) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto s = detail::trim_ends(x);
  if (!s.ok) return bad;
  const auto r = detail::kf_fit(detail::seg_vec(x, s), 2);
  if (!std::isfinite(r[3])) return bad;
  return {r[0], r[1], r[2], r[3]};
}

// Forecasts of y for rows n+1 .. n+steps: (mean, variance), the mean continues the last filtered slope
inline std::tuple<Vec, Vec> local_linear_trend_forecast(Span x, f64 sigma2_obs, f64 sigma2_level, f64 sigma2_slope, i64 steps) {
  if (steps < 1) return {Vec{}, Vec{}};
  const auto j = detail::kf_job(x, 2, sigma2_obs, sigma2_level, sigma2_slope);
  if (!j.ok) return {detail::nans(steps), detail::nans(steps)};
  Vec m(static_cast<std::size_t>(steps)), v(static_cast<std::size_t>(steps));
  std::array<f64, 2> a = j.k.a_next;
  std::array<f64, 3> P = j.k.P_next;
  for (i64 i = 0; i < steps; ++i) {
    m[static_cast<std::size_t>(i)] = a[0];
    v[static_cast<std::size_t>(i)] = P[0] + sigma2_obs;
    a = {a[0] + a[1], a[1]};
    P = {P[0] + 2.0 * P[1] + P[2] + sigma2_level, P[1] + P[2], P[2] + sigma2_slope};
  }
  return {std::move(m), std::move(v)};
}

}  // namespace scrub::math::ts

// ===============================================================================================================
// Streams: online Kalman filters with given variances
// ===============================================================================================================
namespace scrub::math {

// Online filtered level of the local level model with an exactly diffuse start (the first row returns the first value). Needs
// sigma2_obs, sigma2_level >= 0 and not both 0 (else NaN). A NaN input gives a NaN row and is skipped entirely (no time step is
// taken). Equals ts::local_level_filter on NaN-free data.
class LocalLevelFilter {
 public:
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  LocalLevelFilter(double sigma2_obs, double sigma2_level)
      : h_(sigma2_obs), q_(sigma2_level), ok_(ts::detail::var_ok(sigma2_obs, sigma2_level, 0.0) && sigma2_obs + sigma2_level > 0.0), f_(1, sigma2_obs, sigma2_level, 0.0) {}
  double push(double x) {
    if (!ok_ || x != x) return NaN;
    ts::detail::KfRow r;
    if (!f_.update(x, r)) return NaN;
    const double out = r.af[0];
    f_.predict();
    return out;
  }
  void reset() { f_ = ts::detail::KfFilter(1, h_, q_, 0.0); }

 private:
  double h_, q_;
  bool ok_;
  ts::detail::KfFilter f_;
};

// Online filtered level and slope of the local linear trend model; same start and NaN rules as LocalLevelFilter (the slope is 0 in
// the first row, which carries no information on it). Needs the variances >= 0 with a positive sum.
class LocalLinearTrendFilter {
 public:
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  LocalLinearTrendFilter(double sigma2_obs, double sigma2_level, double sigma2_slope)
      : h_(sigma2_obs), q0_(sigma2_level), q1_(sigma2_slope), ok_(ts::detail::var_ok(sigma2_obs, sigma2_level, sigma2_slope) && sigma2_obs + sigma2_level + sigma2_slope > 0.0),
        f_(2, sigma2_obs, sigma2_level, sigma2_slope) {}
  std::tuple<double, double> push(double x) {
    if (!ok_ || x != x) return {NaN, NaN};
    ts::detail::KfRow r;
    if (!f_.update(x, r)) return {NaN, NaN};
    const std::tuple<double, double> out{r.af[0], r.af[1]};
    f_.predict();
    return out;
  }
  void reset() { f_ = ts::detail::KfFilter(2, h_, q0_, q1_); }

 private:
  double h_, q0_, q1_;
  bool ok_;
  ts::detail::KfFilter f_;
};

}  // namespace scrub::math
