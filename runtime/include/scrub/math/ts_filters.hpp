// Time-series building blocks: autocovariance / autocorrelation / partial autocorrelation (Levinson-Durbin), cross-correlation,
// differencing and lag helpers, linear filters (convolution, recursive, Savitzky-Golay, Whittaker-Eilers smoother) and a rolling
// mean-reversion half-life stream.
//
// Conventions (namespace scrub::math::ts)
//  * A series may have NaN / infinite values at its beginning and end: they are ignored by the estimators below (the statistics use
//    the remaining stretch). A non-finite value inside that stretch makes the estimators return NaN (no silent imputation).
//  * Row-aligned outputs (difference, shift, filters, smoothers) have the length of the input; rows that cannot be computed are NaN.
//  * Invalid arguments (negative number of lags, non-positive window, unknown method) give NaN-filled output of the natural shape;
//    a shape error (size mismatch between two series) gives an empty result.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "regression.hpp"
#include "streams.hpp"

namespace scrub::math::ts {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;

namespace detail {
namespace la = ::scrub::math::detail::la;
using ::scrub::math::reg::detail::fin;

// the stretch [lo, hi) between the first and the last finite value; ok = false when it holds a non-finite value
struct Seg {
  bool ok = false;
  std::size_t lo = 0, hi = 0;
  std::size_t size() const { return hi - lo; }
};
inline Seg segment(Span x) {
  Seg s;
  std::size_t lo = 0, hi = x.size();
  while (lo < hi && !fin(x[lo])) ++lo;
  while (hi > lo && !fin(x[hi - 1])) --hi;
  s.lo = lo;
  s.hi = hi;
  s.ok = hi > lo;
  for (std::size_t i = lo; i < hi && s.ok; ++i) s.ok = fin(x[i]);
  return s;
}
inline Vec nans(i64 n) { return Vec(static_cast<std::size_t>(n < 0 ? 0 : n), NaN); }

// copy of the segment / scatter a segment-aligned vector back into a NaN-padded series of length total / mean
inline Vec seg_vec(Span x, const Seg& s) { return Vec(x.begin() + static_cast<std::ptrdiff_t>(s.lo), x.begin() + static_cast<std::ptrdiff_t>(s.hi)); }
inline Vec put_seg(i64 total, const Seg& s, const Vec& v) {
  Vec out(static_cast<std::size_t>(total), NaN);
  for (std::size_t i = 0; i < v.size(); ++i) out[s.lo + i] = v[i];
  return out;
}
inline f64 mean_of(const Vec& v) {
  f64 m = 0.0;
  for (const f64 e : v) m += e;
  return m / static_cast<f64>(v.size());
}

// demeaned copy of the segment
inline Vec centred(Span x, const Seg& s, bool demean) {
  Vec v(x.begin() + static_cast<std::ptrdiff_t>(s.lo), x.begin() + static_cast<std::ptrdiff_t>(s.hi));
  if (demean) {
    f64 m = 0.0;
    for (const f64 e : v) m += e;
    m /= static_cast<f64>(v.size());
    for (auto& e : v) e -= m;
  }
  return v;
}

// autocovariances of an already centred vector at lags 0..nlags (lags >= n are NaN)
inline Vec acov_of(const Vec& v, i64 nlags, bool adjusted) {
  const i64 n = static_cast<i64>(v.size());
  Vec out(static_cast<std::size_t>(nlags + 1), NaN);
  for (i64 k = 0; k <= nlags && k < n; ++k) {
    f64 s = 0.0;
    for (i64 t = k; t < n; ++t) s += v[static_cast<std::size_t>(t)] * v[static_cast<std::size_t>(t - k)];
    out[static_cast<std::size_t>(k)] = s / static_cast<f64>(adjusted ? n - k : n);
  }
  return out;
}

// Levinson-Durbin recursion on autocovariances s[0..order]: pacf[k] = phi_kk, sig[k] = innovation variance of the AR(k) fit,
// phi_last = coefficients of the AR(order) fit. NaN from the step where the innovation variance is not positive.
struct LD {
  Vec pacf, sig, phi_last;
};
inline LD levinson(const f64* s, i64 order) {
  LD r;
  r.pacf.assign(static_cast<std::size_t>(order + 1), NaN);
  r.sig.assign(static_cast<std::size_t>(order + 1), NaN);
  r.phi_last.assign(static_cast<std::size_t>(order), NaN);
  r.pacf[0] = 1.0;
  r.sig[0] = s[0];
  if (order < 1 || !(s[0] > 0.0)) return r;
  std::vector<Vec> phi(static_cast<std::size_t>(order + 1), Vec(static_cast<std::size_t>(order + 1), 0.0));
  phi[1][1] = s[1] / s[0];
  r.pacf[1] = phi[1][1];
  r.sig[1] = s[0] - phi[1][1] * s[1];
  for (i64 k = 2; k <= order; ++k) {
    if (!(r.sig[static_cast<std::size_t>(k - 1)] > 0.0)) return r;
    f64 acc = s[k];
    for (i64 j = 1; j < k; ++j) acc -= phi[static_cast<std::size_t>(j)][static_cast<std::size_t>(k - 1)] * s[k - j];
    const f64 pk = acc / r.sig[static_cast<std::size_t>(k - 1)];
    phi[static_cast<std::size_t>(k)][static_cast<std::size_t>(k)] = pk;
    for (i64 j = 1; j < k; ++j)
      phi[static_cast<std::size_t>(j)][static_cast<std::size_t>(k)] =
          phi[static_cast<std::size_t>(j)][static_cast<std::size_t>(k - 1)] - pk * phi[static_cast<std::size_t>(k - j)][static_cast<std::size_t>(k - 1)];
    r.pacf[static_cast<std::size_t>(k)] = pk;
    r.sig[static_cast<std::size_t>(k)] = r.sig[static_cast<std::size_t>(k - 1)] * (1.0 - pk * pk);
  }
  if (order >= 1 && fin(r.sig[static_cast<std::size_t>(order)]))
    for (i64 j = 1; j <= order; ++j) r.phi_last[static_cast<std::size_t>(j - 1)] = phi[static_cast<std::size_t>(j)][static_cast<std::size_t>(order)];
  return r;
}

}  // namespace detail

// ===============================================================================================================
// Autocovariance, autocorrelation, partial autocorrelation
// ===============================================================================================================
// lags 0..nlags (nlags + 1 values); biased (divide by n, default) or adjusted (divide by n - k). Lags >= n are NaN.
inline Vec acovf(Span x, i64 nlags, bool adjusted = false, bool demean = true) {
  if (nlags < 0) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(nlags + 1);
  return detail::acov_of(detail::centred(x, s, demean), nlags, adjusted);
}
inline Vec acf(Span x, i64 nlags, bool adjusted = false) {
  if (nlags < 0) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(nlags + 1);
  Vec a = detail::acov_of(detail::centred(x, s, true), nlags, adjusted);
  const f64 a0 = a[0];
  if (!(a0 > 0.0)) return detail::nans(nlags + 1);
  for (auto& v : a) v /= a0;
  return a;
}
// partial autocorrelations at lags 0..nlags by Levinson-Durbin. method "ywm" (default; also "ldb", "mle", "biased"): biased
// autocovariances, guaranteed |pacf| < 1; "yw" (also "ywa", "ld", "adjusted"): adjusted autocovariances (statsmodels pacf methods).
inline Vec pacf(Span x, i64 nlags, std::string_view method = "ywm") {
  if (nlags < 0) return Vec{};
  bool adjusted;
  if (detail::la::ieq(method, "ywm") || detail::la::ieq(method, "ldb") || detail::la::ieq(method, "mle") || detail::la::ieq(method, "biased")) {
    adjusted = false;
  } else if (detail::la::ieq(method, "yw") || detail::la::ieq(method, "ywa") || detail::la::ieq(method, "ld") || detail::la::ieq(method, "adjusted")) {
    adjusted = true;
  } else {
    return detail::nans(nlags + 1);
  }
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(nlags + 1);
  const i64 n = static_cast<i64>(s.size());
  if (nlags >= n) {
    Vec out = detail::nans(nlags + 1);
    if (n >= 2) {
      const Vec p = pacf(x, n - 1, method);
      for (std::size_t i = 0; i < p.size(); ++i) out[i] = p[i];
    }
    return out;
  }
  const Vec a = detail::acov_of(detail::centred(x, s, true), nlags, adjusted);
  if (!(a[0] > 0.0)) return detail::nans(nlags + 1);
  return detail::levinson(a.data(), nlags).pacf;
}
// Bartlett standard errors of the sample autocorrelations at lags 0..nlags: 0, 1/sqrt(n), sqrt((1 + 2 sum_{j<k} r_j^2) / n)
inline Vec acf_std_errors(Span x, i64 nlags) {
  if (nlags < 0) return Vec{};
  const auto s = detail::segment(x);
  if (!s.ok) return detail::nans(nlags + 1);
  const f64 n = static_cast<f64>(s.size());
  const Vec r = acf(x, nlags, false);
  Vec out(static_cast<std::size_t>(nlags + 1), NaN);
  out[0] = 0.0;
  f64 cum = 0.0;
  for (i64 k = 1; k <= nlags; ++k) {
    if (k >= 2) cum += r[static_cast<std::size_t>(k - 1)] * r[static_cast<std::size_t>(k - 1)];
    out[static_cast<std::size_t>(k)] = std::sqrt((1.0 + 2.0 * cum) / n);
  }
  return out;
}
// AR coefficients phi_1..phi_p of the order-p Levinson-Durbin fit to autocovariances acov[0..p]
inline Vec levinson_durbin_ar(Span acov, i64 order) {
  if (order < 1) return Vec{};
  if (static_cast<i64>(acov.size()) < order + 1) return detail::nans(order);
  for (i64 i = 0; i <= order; ++i)
    if (!detail::fin(acov[static_cast<std::size_t>(i)])) return detail::nans(order);
  return detail::levinson(acov.data(), order).phi_last;
}
// innovation variance of that fit
inline f64 levinson_durbin_sigma2(Span acov, i64 order) {
  if (order < 1 || static_cast<i64>(acov.size()) < order + 1) return NaN;
  for (i64 i = 0; i <= order; ++i)
    if (!detail::fin(acov[static_cast<std::size_t>(i)])) return NaN;
  return detail::levinson(acov.data(), order).sig[static_cast<std::size_t>(order)];
}

// ===============================================================================================================
// Cross-correlation
// ===============================================================================================================
namespace detail {
// common contiguous stretch where both series are finite; ok = false when it contains a gap
inline Seg common_segment(Span x, Span y) {
  Seg s;
  std::size_t lo = 0, hi = x.size();
  while (lo < hi && !(fin(x[lo]) && fin(y[lo]))) ++lo;
  while (hi > lo && !(fin(x[hi - 1]) && fin(y[hi - 1]))) --hi;
  s.lo = lo;
  s.hi = hi;
  s.ok = hi > lo;
  for (std::size_t i = lo; i < hi && s.ok; ++i) s.ok = fin(x[i]) && fin(y[i]);
  return s;
}
// corr-style cross covariance sum_t x[t + k] y[t] / d / (sd_x sd_y) with population standard deviations
inline Vec ccf_of(const Vec& xo, const Vec& yo, i64 nlags, bool adjusted) {
  const i64 n = static_cast<i64>(xo.size());
  f64 sx = 0.0, sy = 0.0;
  for (i64 i = 0; i < n; ++i) {
    sx += xo[static_cast<std::size_t>(i)] * xo[static_cast<std::size_t>(i)];
    sy += yo[static_cast<std::size_t>(i)] * yo[static_cast<std::size_t>(i)];
  }
  const f64 den = std::sqrt(sx / static_cast<f64>(n)) * std::sqrt(sy / static_cast<f64>(n));
  Vec out(static_cast<std::size_t>(nlags + 1), NaN);
  if (!(den > 0.0)) return out;
  for (i64 k = 0; k <= nlags && k < n; ++k) {
    f64 s = 0.0;
    for (i64 t = 0; t + k < n; ++t) s += xo[static_cast<std::size_t>(t + k)] * yo[static_cast<std::size_t>(t)];
    out[static_cast<std::size_t>(k)] = s / static_cast<f64>(adjusted ? n - k : n) / den;
  }
  return out;
}
inline Vec sub_centred(Span v, const Seg& s) {
  Vec o(v.begin() + static_cast<std::ptrdiff_t>(s.lo), v.begin() + static_cast<std::ptrdiff_t>(s.hi));
  f64 m = 0.0;
  for (const f64 e : o) m += e;
  m /= static_cast<f64>(o.size());
  for (auto& e : o) e -= m;
  return o;
}
}  // namespace detail

// cross-correlation at lags 0..nlags: corr(x[t + k], y[t]) (statsmodels ccf; adjusted divides by n - k, else by n)
inline Vec ccf(Span x, Span y, i64 nlags, bool adjusted = true) {
  if (x.size() != y.size() || nlags < 0) return Vec{};
  const auto s = detail::common_segment(x, y);
  if (!s.ok) return detail::nans(nlags + 1);
  return detail::ccf_of(detail::sub_centred(x, s), detail::sub_centred(y, s), nlags, adjusted);
}
// lags -max_lag..max_lag (2 max_lag + 1 values); a positive lag k pairs x[t + k] with y[t], i.e. x leads y by k when k < 0
inline Vec ccf_two_sided(Span x, Span y, i64 max_lag, bool adjusted = true) {
  if (x.size() != y.size() || max_lag < 0) return Vec{};
  const auto s = detail::common_segment(x, y);
  Vec out = detail::nans(2 * max_lag + 1);
  if (!s.ok) return out;
  const Vec xo = detail::sub_centred(x, s), yo = detail::sub_centred(y, s);
  const Vec pos = detail::ccf_of(xo, yo, max_lag, adjusted), neg = detail::ccf_of(yo, xo, max_lag, adjusted);
  for (i64 k = 0; k <= max_lag; ++k) {
    out[static_cast<std::size_t>(max_lag + k)] = pos[static_cast<std::size_t>(k)];
    out[static_cast<std::size_t>(max_lag - k)] = neg[static_cast<std::size_t>(k)];
  }
  return out;
}

// ===============================================================================================================
// Differencing and lags
// ===============================================================================================================
// (1 - B^lag)^order x: out[t] = NaN for the first lag * order rows; a NaN input spoils the rows that use it
inline Vec difference(Span x, i64 lag = 1, i64 order = 1) {
  const i64 n = static_cast<i64>(x.size());
  if (lag < 1 || order < 1) return detail::nans(n);
  Vec cur(x.begin(), x.end());
  for (i64 o = 0; o < order; ++o) {
    Vec nxt(static_cast<std::size_t>(n), NaN);
    for (i64 t = lag; t < n; ++t) nxt[static_cast<std::size_t>(t)] = cur[static_cast<std::size_t>(t)] - cur[static_cast<std::size_t>(t - lag)];
    // the first `lag` rows of each pass are unavailable and stay NaN, which then feed the next pass
    cur = std::move(nxt);
  }
  for (auto& v : cur)
    if (!detail::fin(v)) v = NaN;
  return cur;
}
inline Vec seasonal_difference(Span x, i64 period, i64 order = 1) { return difference(x, period, order); }
// invert one lag-difference: x[t] = d[t - lag] + x[t - lag] starting from the first `lag` levels (returns lag + len(d) values)
inline Vec undifference(Span d, Span initial, i64 lag = 1) {
  if (lag < 1 || static_cast<i64>(initial.size()) != lag) return Vec{};
  Vec out(initial.begin(), initial.end());
  for (std::size_t i = 0; i < d.size(); ++i) out.push_back(d[i] + out[out.size() - static_cast<std::size_t>(lag)]);
  return out;
}
// out[t] = x[t - k]; k > 0 delays (lag), k < 0 advances (lead); vacated rows are NaN
inline Vec shift_series(Span x, i64 k) {
  const i64 n = static_cast<i64>(x.size());
  Vec out(static_cast<std::size_t>(n), NaN);
  for (i64 t = 0; t < n; ++t) {
    const i64 s = t - k;
    if (s >= 0 && s < n) out[static_cast<std::size_t>(t)] = x[static_cast<std::size_t>(s)];
  }
  return out;
}
// n x maxlag matrix whose column j - 1 holds x lagged by j (NaN where unavailable); include_current prepends the lag 0 column
inline Matrix lag_matrix(Span x, i64 maxlag, bool include_current = false) {
  const i64 n = static_cast<i64>(x.size());
  if (maxlag < 0 || (maxlag < 1 && !include_current) || n < 1) return Matrix{};
  const i64 c0 = include_current ? 0 : 1;
  Matrix m(n, maxlag - c0 + 1, NaN);
  for (i64 j = c0; j <= maxlag; ++j)
    for (i64 t = j; t < n; ++t) m(t, j - c0) = x[static_cast<std::size_t>(t - j)];
  return m;
}

// ===============================================================================================================
// Linear filters
// ===============================================================================================================
// sides = 2: y[t] = sum_j f[j] x[t + m - j] with m = ceil(k/2) - 1 (a centred window; the filter taps are listed from the lead
//            side), NaN at both ends; sides = 1: y[t] = sum_j f[j] x[t - j] (trailing), NaN for the first k - 1 rows (statsmodels
//            convolution_filter)
inline Vec convolution_filter(Span x, Span filt, i64 sides = 2) {
  const i64 n = static_cast<i64>(x.size()), k = static_cast<i64>(filt.size());
  if ((sides != 1 && sides != 2) || k < 1) return detail::nans(n);
  Vec out(static_cast<std::size_t>(n), NaN);
  const i64 head = sides == 1 ? k - 1 : (k + 1) / 2 - 1;
  for (i64 i = 0; i + k <= n; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < k; ++j) s += filt[static_cast<std::size_t>(j)] * x[static_cast<std::size_t>(i + k - 1 - j)];
    out[static_cast<std::size_t>(head + i)] = s;
  }
  return out;
}
// y[t] = x[t] + sum_i a[i] y[t - i] with zero initial conditions; a NaN input makes every later output NaN
inline Vec recursive_filter(Span x, Span ar) {
  const i64 n = static_cast<i64>(x.size()), p = static_cast<i64>(ar.size());
  Vec y(static_cast<std::size_t>(n), 0.0);
  for (i64 t = 0; t < n; ++t) {
    f64 s = x[static_cast<std::size_t>(t)];
    for (i64 i = 1; i <= p && i <= t; ++i) s += ar[static_cast<std::size_t>(i - 1)] * y[static_cast<std::size_t>(t - i)];
    y[static_cast<std::size_t>(t)] = s;
  }
  return y;
}
// same with initial values init = [y[-1], y[-2], ..., y[-p]] (init must have as many values as ar)
inline Vec recursive_filter_init(Span x, Span ar, Span init) {
  const i64 n = static_cast<i64>(x.size()), p = static_cast<i64>(ar.size());
  if (init.size() != ar.size()) return Vec{};
  Vec y(static_cast<std::size_t>(n), 0.0);
  for (i64 t = 0; t < n; ++t) {
    f64 s = x[static_cast<std::size_t>(t)];
    for (i64 i = 1; i <= p; ++i) {
      const f64 prev = (t - i >= 0) ? y[static_cast<std::size_t>(t - i)] : init[static_cast<std::size_t>(i - t - 1)];
      s += ar[static_cast<std::size_t>(i - 1)] * prev;
    }
    y[static_cast<std::size_t>(t)] = s;
  }
  return y;
}

// Savitzky-Golay: least-squares polynomial of degree polyorder over each window of `window` (odd) points; value of its deriv-th
// derivative at the centre divided by delta^deriv. The first and last window / 2 rows use the polynomial fitted to the first
// resp. last window (scipy mode = "interp"). Needs polyorder < window <= number of values; otherwise NaN.
inline Vec savgol_filter(Span x, i64 window, i64 polyorder, i64 deriv = 0, f64 delta = 1.0) {
  const i64 nx = static_cast<i64>(x.size());
  Vec out = detail::nans(nx);
  const auto sg = detail::segment(x);
  if (window < 1 || window % 2 == 0 || polyorder < 0 || polyorder >= window || deriv < 0 || !(delta > 0.0) || !sg.ok) return out;
  const i64 n = static_cast<i64>(sg.size());
  if (window > n) return out;
  const i64 h = window / 2, p = polyorder + 1;
  const f64 hs = h > 0 ? static_cast<f64>(h) : 1.0;
  Matrix V(window, p, 1.0);
  for (i64 j = 0; j < window; ++j) {
    const f64 s = static_cast<f64>(j - h) / hs;
    f64 pw = 1.0;
    for (i64 k = 0; k < p; ++k) {
      V(j, k) = pw;
      pw *= s;
    }
  }
  // d-th derivative (in the scaled variable s) of sum_k b_k s^k at s0: sum_k b_k k!/(k-d)! s0^(k-d)
  auto dval = [&](const Vec& b, f64 s0) {
    if (deriv >= p) return 0.0;
    f64 acc = 0.0;
    for (i64 k = deriv; k < p; ++k) {
      f64 ff = 1.0;
      for (i64 q = 0; q < deriv; ++q) ff *= static_cast<f64>(k - q);
      acc += b[static_cast<std::size_t>(k)] * ff * std::pow(s0, static_cast<f64>(k - deriv));
    }
    return acc / (std::pow(hs, static_cast<f64>(deriv)) * std::pow(delta, static_cast<f64>(deriv)));
  };
  const f64* xs = x.data() + sg.lo;
  // interior: convolution weights c_j = row `deriv` of the pseudo-inverse of V (solve for every unit vector)
  Vec c(static_cast<std::size_t>(window), 0.0);
  {
    Vec e(static_cast<std::size_t>(window), 0.0);
    for (i64 j = 0; j < window; ++j) {
      std::fill(e.begin(), e.end(), 0.0);
      e[static_cast<std::size_t>(j)] = 1.0;
      const auto q = ::scrub::math::reg::detail::qr_solve(V, Span(e));
      if (!q.ok) return out;
      c[static_cast<std::size_t>(j)] = dval(q.beta, 0.0);
    }
  }
  for (i64 i = h; i + h < n; ++i) {
    f64 s = 0.0;
    for (i64 j = 0; j < window; ++j) s += c[static_cast<std::size_t>(j)] * xs[i - h + j];
    out[sg.lo + static_cast<std::size_t>(i)] = s;
  }
  if (h > 0) {
    const Vec yl(xs, xs + window), yr(xs + (n - window), xs + n);
    const auto ql = ::scrub::math::reg::detail::qr_solve(V, Span(yl));
    const auto qr = ::scrub::math::reg::detail::qr_solve(V, Span(yr));
    if (!ql.ok || !qr.ok) return detail::nans(nx);
    for (i64 i = 0; i < h; ++i) {
      out[sg.lo + static_cast<std::size_t>(i)] = dval(ql.beta, static_cast<f64>(i - h) / hs);
      out[sg.lo + static_cast<std::size_t>(n - 1 - i)] = dval(qr.beta, static_cast<f64>(h - i) / hs);
    }
  }
  return out;
}

// Whittaker-Eilers smoother: z minimising sum w_i (y_i - z_i)^2 + lambda sum (Delta^order z)^2 with w_i = 1 at finite values
// and 0 at interior gaps (which are interpolated); leading / trailing non-finite values stay NaN. Solved with a banded Cholesky
// factorisation in O(n order^2). order 1..4, lambda >= 0.
inline Vec whittaker_smooth(Span y, f64 lambda, i64 order = 2) {
  const i64 nx = static_cast<i64>(y.size());
  Vec out = detail::nans(nx);
  if (!(lambda >= 0.0) || order < 1 || order > 4) return out;
  std::size_t lo = 0, hi = y.size();
  while (lo < hi && !detail::fin(y[lo])) ++lo;
  while (hi > lo && !detail::fin(y[hi - 1])) --hi;
  const i64 n = static_cast<i64>(hi - lo);
  if (n < order + 1) return out;
  const i64 d = order;
  // binomial difference coefficients c_j = (-1)^(d-j) C(d, j)
  f64 cf[5] = {0, 0, 0, 0, 0};
  {
    f64 bin = 1.0;
    for (i64 j = 0; j <= d; ++j) {
      cf[j] = ((d - j) % 2 ? -1.0 : 1.0) * bin;
      bin = bin * static_cast<f64>(d - j) / static_cast<f64>(j + 1);
    }
  }
  // lower band of A = W + lambda D'D: band[i][k] = A(i, i - k)
  std::vector<std::array<f64, 5>> band(static_cast<std::size_t>(n), std::array<f64, 5>{0, 0, 0, 0, 0});
  Vec rhs(static_cast<std::size_t>(n), 0.0);
  for (i64 i = 0; i < n; ++i) {
    const f64 v = y[lo + static_cast<std::size_t>(i)];
    if (detail::fin(v)) {
      band[static_cast<std::size_t>(i)][0] += 1.0;
      rhs[static_cast<std::size_t>(i)] = v;
    }
  }
  for (i64 r = 0; r + d < n; ++r)
    for (i64 a = 0; a <= d; ++a)
      for (i64 b = a; b <= d; ++b) band[static_cast<std::size_t>(r + b)][static_cast<std::size_t>(b - a)] += lambda * cf[a] * cf[b];
  // banded Cholesky A = L L' (L stored in the same layout)
  for (i64 i = 0; i < n; ++i) {
    for (i64 j = std::max<i64>(0, i - d); j <= i; ++j) {
      f64 s = band[static_cast<std::size_t>(i)][static_cast<std::size_t>(i - j)];
      for (i64 k = std::max<i64>(std::max<i64>(0, i - d), j - d); k < j; ++k)
        s -= band[static_cast<std::size_t>(i)][static_cast<std::size_t>(i - k)] * band[static_cast<std::size_t>(j)][static_cast<std::size_t>(j - k)];
      if (j < i) {
        band[static_cast<std::size_t>(i)][static_cast<std::size_t>(i - j)] = s / band[static_cast<std::size_t>(j)][0];
      } else {
        if (!(s > 0.0)) return out;
        band[static_cast<std::size_t>(i)][0] = std::sqrt(s);
      }
    }
  }
  Vec z(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) {
    f64 s = rhs[static_cast<std::size_t>(i)];
    for (i64 k = std::max<i64>(0, i - d); k < i; ++k) s -= band[static_cast<std::size_t>(i)][static_cast<std::size_t>(i - k)] * z[static_cast<std::size_t>(k)];
    z[static_cast<std::size_t>(i)] = s / band[static_cast<std::size_t>(i)][0];
  }
  for (i64 i = n - 1; i >= 0; --i) {
    f64 s = z[static_cast<std::size_t>(i)];
    for (i64 k = i + 1; k <= std::min<i64>(n - 1, i + d); ++k) s -= band[static_cast<std::size_t>(k)][static_cast<std::size_t>(k - i)] * z[static_cast<std::size_t>(k)];
    z[static_cast<std::size_t>(i)] = s / band[static_cast<std::size_t>(i)][0];
  }
  for (i64 i = 0; i < n; ++i) out[lo + static_cast<std::size_t>(i)] = z[static_cast<std::size_t>(i)];
  return out;
}

}  // namespace scrub::math::ts

// ===============================================================================================================
// Stream: rolling half-life of mean reversion
// ===============================================================================================================
namespace scrub::math {

// Rolling Ornstein-Uhlenbeck / AR(1) half-life: over the last n changes regress dx_t = x_t - x_{t-1} on x_{t-1} (with intercept),
// b = slope, phi = 1 + b, half-life = -ln 2 / ln(phi) in rows. NaN unless 0 < phi < 1 (no mean reversion or oscillation).
// A NaN input spoils the windows that use it (the pair for that row and the next); the window holds n changes (n + 1 rows).
class RollingHalfLife {
 public:
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingHalfLife(std::int64_t n) : n_(n), bad_(n < 3) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    if (has_prev_ && prev_ == prev_ && x == x) {
      w_.push(prev_, x - prev_);
    } else {
      w_.push(NaN, NaN);
    }
    prev_ = x;
    has_prev_ = true;
    if (!w_.valid() || w_.flat_x()) return NaN;
    const double b = w_.sxy() / w_.sxx();
    const double phi = 1.0 + b;
    if (!(phi > 0.0 && phi < 1.0)) return NaN;
    return -std::log(2.0) / std::log(phi);
  }
  void reset() {
    w_.clear();
    has_prev_ = false;
    prev_ = NaN;
  }
  std::int64_t memory_rows() const { return n_ + 1; }

 private:
  std::int64_t n_;
  bool bad_;
  bool has_prev_ = false;
  double prev_ = NaN;
  sx::Win2 w_;
};

}  // namespace scrub::math
