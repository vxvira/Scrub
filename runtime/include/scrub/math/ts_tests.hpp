// Time-series tests: unit roots and stationarity (ADF with MacKinnon p-values, KPSS), long memory (Hurst R/S and DFA), variance
// ratio, residual diagnostics (ARCH-LM, Breusch-Godfrey), Granger causality, Engle-Granger cointegration, CUSUM, Chow break test and
// outlier tests (Grubbs, generalized ESD).
//
// Conventions (namespace scrub::math::ts)
//  * Series: leading and trailing NaN are ignored; a NaN inside a series gives NaN results. Two-series tests use the common
//    stretch where both are finite.
//  * Regression codes follow MacKinnon / statsmodels: "n" (no deterministic terms, alias "nc"), "c" constant, "ct" constant and linear
//    trend, "ctt" constant, linear and quadratic trend.
//  * All p-values are asymptotic (MacKinnon response surfaces for ADF / Engle-Granger, the Kwiatkowski et al. table for KPSS).
//  * Tuples are all doubles (lag and observation counts included).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

#include "dist_continuous.hpp"
#include "regression.hpp"
#include "ts_filters.hpp"

namespace scrub::math::ts {

namespace tdetail {

using ::scrub::math::ts::detail::fin;
namespace fit = ::scrub::math::reg::detail;

inline std::size_t U(i64 i) { return static_cast<std::size_t>(i); }

// ---- MacKinnon (1994) p-value polynomials and MacKinnon (2010) critical-value surfaces (statsmodels.tsa.adfvalues) ----
struct MkP { double tau_max[6], tau_min[6], tau_star[6]; double small[6][3]; double large[6][4]; };
inline const MkP& mk_p(int reg) {
  static const MkP t0 = {{Inf, 1.51, 0.86, 0.88, 1.05, 1.24}, {-19.04, -19.62, -21.21, -23.25, -21.63, -25.74}, {-1.04, -1.53, -2.68, -3.09, -3.07, -3.77},
    {{0.6344, 1.2378, 0.032496000000000004}, {1.9129, 1.3857, 0.035322}, {2.7648, 1.4502, 0.034186}, {3.4336, 1.4835, 0.0319}, {4.0999, 1.5533, 0.0359}, {4.5388, 1.5344, 0.029807}},
    {{0.4797, 0.9355700000000001, -0.06999, 0.033066}, {1.5578, 0.8558, -0.20830000000000004, -0.033549}, {2.2268, 0.68093, -0.32362, -0.054447999999999996}, {2.7654, 0.64502, -0.30811000000000005, -0.044946}, {3.2684, 0.6805100000000001, -0.26778, -0.034971999999999996}, {3.7268, 0.7167, -0.23648, -0.028288000000000004}}};
  static const MkP t1 = {{2.74, 0.92, 0.55, 0.61, 0.79, 1.0}, {-18.83, -18.86, -23.48, -28.07, -25.96, -23.27}, {-1.61, -2.62, -3.13, -3.47, -3.78, -3.93},
    {{2.1659, 1.4412, 0.038269000000000004}, {2.92, 1.5012, 0.039796}, {3.4699, 1.4856, 0.03164}, {3.9673, 1.4777, 0.026315}, {4.5509, 1.5338, 0.029545}, {5.1399, 1.6036, 0.034445}},
    {{1.7339, 0.9320200000000001, -0.12745, -0.010368}, {2.1945, 0.64695, -0.29198, -0.042377000000000005}, {2.5893, 0.45168, -0.36529, -0.050074}, {3.0387, 0.45452000000000004, -0.33666, -0.041921}, {3.5049, 0.5209800000000001, -0.29158, -0.033468}, {3.9489, 0.58933, -0.25359, -0.02721}}};
  static const MkP t2 = {{0.7, 0.63, 0.71, 0.93, 1.19, 1.42}, {-16.18, -21.15, -25.37, -26.63, -26.53, -26.18}, {-2.89, -3.19, -3.5, -3.65, -3.8, -4.36},
    {{3.2512, 1.6047, 0.049588}, {3.6646, 1.5419, 0.036448}, {4.0983, 1.5173, 0.029897999999999997}, {4.5844, 1.5338, 0.028796}, {5.0722, 1.5634, 0.029472}, {5.53, 1.5914, 0.030392000000000002}},
    {{2.5261, 0.6165400000000001, -0.37956, -0.060285000000000005}, {2.85, 0.5272, -0.36622, -0.051695000000000005}, {3.221, 0.5255, -0.32685000000000003, -0.041501}, {3.652, 0.59758, -0.27483, -0.032081}, {4.0712, 0.6642800000000001, -0.23464000000000002, -0.02546}, {4.4735, 0.71757, -0.20681, -0.021196000000000003}}};
  static const MkP t3 = {{0.54, 0.79, 1.08, 1.43, 3.49, 1.92}, {-17.17, -21.1, -24.33, -24.03, -24.33, -28.22}, {-3.21, -3.51, -3.81, -3.83, -4.12, -4.63},
    {{4.0003, 1.658, 0.048288000000000005}, {4.3534, 1.6016, 0.037947}, {4.7343, 1.5768, 0.032396}, {5.214, 1.6077, 0.033449}, {5.6481, 1.6274, 0.033455}, {5.9296, 1.5929, 0.028222999999999998}},
    {{3.0778, 0.49529, -0.4147700000000001, -0.059359}, {3.4713, 0.5967, -0.32507, -0.042286000000000004}, {3.8637, 0.67852, -0.26286000000000004, -0.031381}, {4.2736, 0.7619900000000001, -0.21534, -0.024026000000000002}, {4.6679, 0.8261799999999999, -0.18220000000000003, -0.019147}, {5.0009, 0.83735, -0.16994, -0.016928000000000002}}};
  static const MkP* const all[4] = {&t0, &t1, &t2, &t3};
  return *all[reg];
}
// critical values 1% / 5% / 10%: c0 + c1 / n + c2 / n^2 + c3 / n^3; rows = number of series N (1.. rows)
inline const double* mk_crit_0() {
  static const double c[1][3][4] = {{{-2.56574, -2.2358, -3.627, 0.0}, {-1.941, -0.2686, -3.365, 31.223}, {-1.61682, 0.2656, -2.714, 25.364}}};
  return &c[0][0][0];
}
inline const double* mk_crit_1() {
  static const double c[12][3][4] = {{{-3.43035, -6.5393, -16.786, -79.433}, {-2.86154, -2.8903, -4.234, -40.04}, {-2.56677, -1.5384, -2.809, 0.0}}, {{-3.89644, -10.9519, -33.527, 0.0}, {-3.33613, -6.1101, -6.823, 0.0}, {-3.04445, -4.2412, -2.72, 0.0}}, {{-4.29374, -14.4354, -33.195, 47.433}, {-3.74066, -8.5632, -10.852, 27.982}, {-3.45218, -6.2143, -3.718, 0.0}}, {{-4.64332, -18.1031, -37.972, 0.0}, {-4.096, -11.2349, -11.175, 0.0}, {-3.8102, -8.3931, -4.137, 0.0}}, {{-4.95756, -21.8883, -45.142, 0.0}, {-4.41519, -14.0405, -12.575, 0.0}, {-4.13157, -10.7417, -3.784, 0.0}}, {{-5.24568, -25.6688, -57.737, 88.639}, {-4.70693, -16.9178, -17.492, 60.007}, {-4.42501, -13.1875, -5.104, 27.877}}, {{-5.51233, -29.576, -69.398, 164.295}, {-4.97684, -19.9021, -22.045, 110.761}, {-4.69648, -15.7315, -5.104, 27.877}}, {{-5.76202, -33.5258, -82.189, 256.289}, {-5.22924, -23.0023, -24.646, 144.479}, {-4.95007, -18.3959, -7.344, 94.872}}, {{-5.99742, -37.6572, -87.365, 248.316}, {-5.46697, -26.2057, -26.627, 176.382}, {-5.18897, -21.1377, -9.484, 172.704}}, {{-6.22103, -41.7154, -102.68, 389.33}, {-5.69244, -29.4521, -30.994, 251.016}, {-5.41533, -24.0006, -7.514, 163.049}}, {{-6.43377, -46.0084, -106.809, 352.752}, {-5.90714, -32.8336, -30.275, 249.994}, {-5.63086, -26.9693, -4.083, 151.427}}, {{-6.6379, -50.2095, -124.156, 579.622}, {-6.11279, -36.2681, -32.505, 314.802}, {-5.83724, -29.9864, -2.686, 184.116}}};
  return &c[0][0][0];
}
inline const double* mk_crit_2() {
  static const double c[12][3][4] = {{{-3.95877, -9.0531, -28.428, -134.155}, {-3.41049, -4.3904, -9.036, -45.374}, {-3.12705, -2.5856, -3.925, -22.38}}, {{-4.32762, -15.4387, -35.679, 0.0}, {-3.78057, -9.5106, -12.074, 0.0}, {-3.49631, -7.0815, -7.538, 21.892}}, {{-4.66305, -18.7688, -49.793, 104.244}, {-4.1189, -11.8922, -19.031, 77.332}, {-3.83511, -9.0723, -8.504, 35.403}}, {{-4.9694, -22.4694, -52.599, 51.314}, {-4.42871, -14.5876, -18.228, 39.647}, {-4.14633, -11.25, -9.873, 54.109}}, {{-5.25276, -26.2183, -59.631, 50.646}, {-4.71537, -17.3569, -22.66, 91.359}, {-4.43422, -13.6078, -10.238, 76.781}}, {{-5.51727, -29.976, -75.222, 202.253}, {-4.98228, -20.305, -25.224, 132.03}, {-4.70233, -16.1253, -9.836, 94.272}}, {{-5.76537, -33.9165, -84.312, 245.394}, {-5.23299, -23.3328, -28.955, 182.342}, {-4.95405, -18.7352, -10.168, 120.575}}, {{-6.00003, -37.8892, -96.428, 335.92}, {-5.46971, -26.4771, -31.034, 220.165}, {-5.19183, -21.4328, -10.726, 157.955}}, {{-6.22288, -41.9496, -109.881, 466.068}, {-5.69447, -29.7152, -33.784, 273.002}, {-5.41738, -24.2882, -8.584, 169.891}}, {{-6.43551, -46.1151, -120.814, 566.823}, {-5.90887, -33.0251, -37.208, 346.189}, {-5.63255, -27.2042, -6.792, 177.666}}, {{-6.63894, -50.4287, -128.997, 642.781}, {-6.11404, -36.461, -36.246, 348.554}, {-5.8385, -30.1995, -5.163, 210.338}}, {{-6.83488, -54.7119, -139.8, 736.376}, {-6.31127, -39.9676, -37.021, 406.051}, {-6.0365, -33.2381, -6.606, 317.776}}};
  return &c[0][0][0];
}
inline const double* mk_crit_3() {
  static const double c[12][3][4] = {{{-4.37113, -11.5882, -35.819, -334.047}, {-3.83239, -5.9057, -12.49, -118.284}, {-3.55326, -3.6596, -5.293, -63.559}}, {{-4.69276, -20.2284, -64.919, 88.884}, {-4.15387, -13.3114, -28.402, 72.741}, {-3.87346, -10.4637, -17.408, 66.313}}, {{-4.99071, -23.5873, -76.924, 184.782}, {-4.45311, -15.7732, -32.316, 122.705}, {-4.1728, -12.4909, -17.912, 83.285}}, {{-5.2678, -27.2836, -78.971, 137.871}, {-4.73244, -18.4833, -31.875, 111.817}, {-4.45268, -14.7199, -17.969, 101.92}}, {{-5.52826, -30.9051, -92.49, 248.096}, {-4.99491, -21.236, -37.685, 194.208}, {-4.71587, -17.082, -18.631, 136.672}}, {{-5.77379, -34.701, -105.937, 393.991}, {-5.24217, -24.2177, -39.153, 232.528}, {-4.96397, -19.6064, -18.858, 174.919}}, {{-6.00609, -38.7383, -108.605, 365.208}, {-5.47664, -27.3005, -39.498, 246.918}, {-5.19921, -22.2617, -17.91, 208.494}}, {{-6.22758, -42.7154, -119.622, 421.395}, {-5.69983, -30.4365, -44.3, 345.48}, {-5.4232, -24.9686, -19.688, 274.462}}, {{-6.43933, -46.7581, -136.691, 651.38}, {-5.91298, -33.7584, -42.686, 346.629}, {-5.63704, -27.8965, -13.88, 236.975}}, {{-6.64235, -50.9783, -145.462, 752.228}, {-6.11753, -37.056, -48.719, 473.905}, {-5.84215, -30.8119, -14.938, 316.006}}, {{-6.83743, -55.2861, -152.651, 792.577}, {-6.31396, -40.5507, -46.771, 487.185}, {-6.03921, -33.895, -9.122, 285.164}}, {{-7.02582, -59.6037, -166.368, 989.879}, {-6.50353, -44.0797, -47.242, 543.889}, {-6.22941, -36.9673, -10.868, 418.414}}};
  return &c[0][0][0];
}
inline int mk_crit_rows(int reg) { return reg == 0 ? 1 : 12; }

inline int reg_id(std::string_view s) {
  if (detail::la::ieq(s, "n") || detail::la::ieq(s, "nc")) return 0;
  if (detail::la::ieq(s, "c")) return 1;
  if (detail::la::ieq(s, "ct")) return 2;
  if (detail::la::ieq(s, "ctt")) return 3;
  return -1;
}
inline i64 ntrend_of(int reg) { return reg <= 0 ? 0 : reg; }

// MacKinnon (1994) approximate p-value of a unit-root / cointegration t statistic with N series
inline f64 mackinnonp(f64 stat, int reg, i64 N) {
  if (reg < 0 || N < 1 || N > 6 || stat != stat) return NaN;
  const MkP& t = mk_p(reg);
  const std::size_t k = U(N - 1);
  if (stat > t.tau_max[k]) return 1.0;
  if (stat < t.tau_min[k]) return 0.0;
  f64 v;
  if (stat <= t.tau_star[k]) {
    v = t.small[k][2];
    v = v * stat + t.small[k][1];
    v = v * stat + t.small[k][0];
  } else {
    v = t.large[k][3];
    v = v * stat + t.large[k][2];
    v = v * stat + t.large[k][1];
    v = v * stat + t.large[k][0];
  }
  return dist::normcdf(v);
}
// MacKinnon (2010) critical values at 1%, 5%, 10% for sample size nobs (Inf allowed: asymptotic)
inline std::array<f64, 3> mackinnoncrit(i64 N, int reg, f64 nobs) {
  std::array<f64, 3> out{NaN, NaN, NaN};
  if (reg < 0 || N < 1 || N > mk_crit_rows(reg) || !(nobs > 0.0)) return out;
  const double* c = reg == 0 ? mk_crit_0() : reg == 1 ? mk_crit_1() : reg == 2 ? mk_crit_2() : mk_crit_3();
  for (int l = 0; l < 3; ++l) {
    const double* q = c + (N - 1) * 12 + l * 4;
    if (std::isinf(nobs)) {
      out[static_cast<std::size_t>(l)] = q[0];
    } else {
      const f64 x = 1.0 / nobs;
      out[static_cast<std::size_t>(l)] = q[0] + x * (q[1] + x * (q[2] + x * q[3]));
    }
  }
  return out;
}

// least squares on explicit columns (no implicit constant): rss, t-values and the number of columns
struct SmallFit {
  bool ok = false;
  f64 ssr = NaN;
  Vec t;
  i64 n = 0, k = 0;
};
inline SmallFit small_fit(const std::vector<Vec>& cols, std::size_t ncol, const Vec& y) {
  SmallFit r;
  const i64 n = static_cast<i64>(y.size());
  if (ncol == 0 || n <= static_cast<i64>(ncol)) return r;
  Matrix X(n, static_cast<i64>(ncol), 0.0);
  for (std::size_t j = 0; j < ncol; ++j)
    for (i64 i = 0; i < n; ++i) X(i, static_cast<i64>(j)) = cols[j][U(i)];
  const auto f = fit::fit_ols(X, Span(y), false);
  if (!f.ok() || f.n != n) return r;
  r.ok = true;
  r.ssr = f.rss;
  r.n = n;
  r.k = static_cast<i64>(ncol);
  const f64 s2 = f.rss / static_cast<f64>(n - static_cast<i64>(ncol));
  r.t.resize(ncol);
  for (std::size_t j = 0; j < ncol; ++j) r.t[j] = f.beta[j] / std::sqrt(s2 * f.xtxi(static_cast<i64>(j), static_cast<i64>(j)));
  return r;
}

struct AdfOut {
  bool ok = false;
  f64 stat = NaN;
  i64 used = 0, nobs = 0;
};
// autolag: 0 none (use maxlag), 1 aic, 2 bic, 3 t-stat; statsmodels adfuller semantics
inline AdfOut adf_core(const Vec& x, i64 maxlag_in, int reg, int autolag) {
  AdfOut out;
  const i64 n = static_cast<i64>(x.size());
  if (reg < 0 || n < 4) return out;
  bool constant = true;
  for (const f64 v : x) constant = constant && v == x[0];
  if (constant) return out;
  const i64 nt = ntrend_of(reg);
  i64 maxlag;
  if (maxlag_in < 0) {
    maxlag = static_cast<i64>(std::ceil(12.0 * std::pow(static_cast<f64>(n) / 100.0, 0.25)));
    maxlag = std::min(n / 2 - nt - 1, maxlag);
    if (maxlag < 0) return out;
  } else {
    if (maxlag_in > n / 2 - nt - 1) return out;
    maxlag = maxlag_in;
  }
  const i64 N = n - 1;
  Vec d(U(N));
  for (i64 i = 0; i < N; ++i) d[U(i)] = x[U(i + 1)] - x[U(i)];
  // columns [trend terms..., level, lagged differences...] for rows t = L..N-1
  auto build = [&](i64 L, std::vector<Vec>& cols, Vec& y) {
    const i64 R = N - L;
    cols.assign(U(nt + 1 + L), Vec(U(std::max<i64>(R, 0))));
    y.assign(U(std::max<i64>(R, 0)), 0.0);
    for (i64 r = 0; r < R; ++r) {
      const i64 t = L + r;
      y[U(r)] = d[U(t)];
      std::size_t c = 0;
      const f64 tt = static_cast<f64>(r + 1);
      if (nt >= 1) cols[c++][U(r)] = 1.0;
      if (nt >= 2) cols[c++][U(r)] = tt;
      if (nt >= 3) cols[c++][U(r)] = tt * tt;
      cols[c++][U(r)] = x[U(t)];
      for (i64 j = 1; j <= L; ++j) cols[c++][U(r)] = d[U(t - j)];
    }
    return R;
  };
  i64 used = maxlag;
  if (autolag != 0) {
    std::vector<Vec> cols;
    Vec y;
    if (build(maxlag, cols, y) < 1) return out;
    const std::size_t start = U(nt + 1);
    f64 best = Inf;
    i64 bestl = 0;
    if (autolag == 3) {
      bestl = maxlag;
      for (i64 l = maxlag; l >= 0; --l) {
        const auto f = small_fit(cols, start + U(l), y);
        if (!f.ok) return out;
        bestl = l;
        if (std::fabs(f.t.back()) >= 1.6448536269514722) break;
      }
    } else {
      for (i64 l = 0; l <= maxlag; ++l) {
        const auto f = small_fit(cols, start + U(l), y);
        if (!f.ok) return out;
        const f64 nn = static_cast<f64>(f.n), k = static_cast<f64>(f.k);
        const f64 m2ll = nn * (std::log(2.0 * 3.14159265358979323846) + std::log(f.ssr / nn) + 1.0);
        const f64 ic = autolag == 1 ? m2ll + 2.0 * k : m2ll + std::log(nn) * k;
        if (ic < best) {
          best = ic;
          bestl = l;
        }
      }
    }
    used = bestl;
  }
  std::vector<Vec> cols;
  Vec y;
  const i64 R = build(used, cols, y);
  if (R < 1) return out;
  const auto f = small_fit(cols, cols.size(), y);
  if (!f.ok) return out;
  out.ok = true;
  out.stat = f.t[U(nt)];
  out.used = used;
  out.nobs = R;
  return out;
}

inline int autolag_id(std::string_view s) {
  if (detail::la::ieq(s, "none") || detail::la::ieq(s, "fixed")) return 0;
  if (detail::la::ieq(s, "aic")) return 1;
  if (detail::la::ieq(s, "bic")) return 2;
  if (detail::la::ieq(s, "t-stat") || detail::la::ieq(s, "tstat") || detail::la::ieq(s, "t")) return 3;
  return -1;
}

inline f64 kolmogorov_sf(f64 x) {
  if (!(x > 0.0)) return 1.0;
  if (x < 1.0) {
    f64 s = 0.0;
    for (int k = 1; k <= 60; ++k) {
      const f64 a = (2.0 * k - 1.0) * 3.14159265358979323846;
      const f64 e = std::exp(-a * a / (8.0 * x * x));
      s += e;
      if (e < 1e-300) break;
    }
    return std::clamp(1.0 - std::sqrt(2.0 * 3.14159265358979323846) / x * s, 0.0, 1.0);
  }
  f64 s = 0.0;
  for (int k = 1; k <= 100; ++k) {
    const f64 e = std::exp(-2.0 * static_cast<f64>(k) * k * x * x);
    s += (k % 2 ? 1.0 : -1.0) * e;
    if (e < 1e-300) break;
  }
  return std::clamp(2.0 * s, 0.0, 1.0);
}

inline f64 slope_of(const Vec& xs, const Vec& ys) {
  const f64 n = static_cast<f64>(xs.size());
  f64 mx = 0.0, my = 0.0;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    mx += xs[i];
    my += ys[i];
  }
  mx /= n;
  my /= n;
  f64 sxx = 0.0, sxy = 0.0;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    sxx += (xs[i] - mx) * (xs[i] - mx);
    sxy += (xs[i] - mx) * (ys[i] - my);
  }
  return sxx > 0.0 ? sxy / sxx : NaN;
}
// window sizes floor(min_window 2^(i/4)) up to n / 2, repeats removed
inline std::vector<i64> scale_sizes(i64 n, i64 min_window) {
  std::vector<i64> w;
  for (int i = 0;; ++i) {
    const i64 s = static_cast<i64>(std::floor(static_cast<f64>(min_window) * std::pow(2.0, static_cast<f64>(i) / 4.0)));
    if (s > n / 2) break;
    if (w.empty() || s > w.back()) w.push_back(s);
    if (i > 400) break;
  }
  return w;
}

// OLS of y on the columns of X (explicit constant if wanted) returning residual ssr; false on failure
inline bool ssr_of(const Matrix& X, const Vec& y, bool intercept, f64& ssr, i64& k, i64& n) {
  const auto f = fit::fit_ols(X, Span(y), intercept);
  if (!f.ok() || f.n != static_cast<i64>(y.size())) return false;
  ssr = f.rss;
  k = f.k;
  n = f.n;
  return true;
}

}  // namespace tdetail

// ===============================================================================================================
// Unit roots and stationarity
// ===============================================================================================================

// MacKinnon (1994) approximate p-value of a Dickey-Fuller type t statistic; n_series = 1 for ADF, 2..6 for Engle-Granger
inline f64 mackinnon_pvalue(f64 stat, std::string_view regression = "c", i64 n_series = 1) {
  return tdetail::mackinnonp(stat, tdetail::reg_id(regression), n_series);
}
// MacKinnon (2010) critical values (1%, 5%, 10%) for a sample of nobs observations (pass Inf for the asymptotic values)
inline std::tuple<f64, f64, f64> mackinnon_critical_values(f64 nobs, std::string_view regression = "c", i64 n_series = 1) {
  const auto c = tdetail::mackinnoncrit(n_series, tdetail::reg_id(regression), nobs);
  return {c[0], c[1], c[2]};
}
// Augmented Dickey-Fuller test (H0: unit root): regress dx_t on x_{t-1}, lagged dx and the deterministic terms; the statistic is the t value of
// x_{t-1}. max_lag < 0 uses Schwert's rule min(n/2 - ntrend - 1, ceil(12 (n/100)^(1/4))); autolag "aic", "bic", "t-stat" picks the lag in
// 0..max_lag, "none" uses max_lag itself. Returns (statistic, p_value, used_lag, nobs).
inline std::tuple<f64, f64, f64, f64> adf_test(Span x, i64 max_lag = -1, std::string_view regression = "c", std::string_view autolag = "aic") {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const int reg = tdetail::reg_id(regression), al = tdetail::autolag_id(autolag);
  const auto s = detail::segment(x);
  if (reg < 0 || al < 0 || !s.ok) return bad;
  const auto r = tdetail::adf_core(detail::seg_vec(x, s), max_lag, reg, al);
  if (!r.ok) return bad;
  return {r.stat, tdetail::mackinnonp(r.stat, reg, 1), static_cast<f64>(r.used), static_cast<f64>(r.nobs)};
}
// KPSS test (H0: stationary around a constant "c" or a linear trend "ct"): eta = sum S_t^2 / (n^2 s^2(l)) with a Bartlett long-run variance.
// lags >= 0 is used as given, -1 selects it automatically (Hobijn, Franses and Ooms 1998), -2 uses ceil(12 (n/100)^(1/4)).
// p-value by linear interpolation of the 10%, 5%, 2.5%, 1% critical values (clamped to 0.10 / 0.01 outside). Returns (statistic, p_value, lags).
inline std::tuple<f64, f64, f64> kpss_test(Span x, std::string_view regression = "c", i64 lags = -1) {
  const std::tuple<f64, f64, f64> bad{NaN, NaN, NaN};
  const auto s = detail::segment(x);
  int reg;
  if (detail::la::ieq(regression, "c")) reg = 0;
  else if (detail::la::ieq(regression, "ct")) reg = 1;
  else return bad;
  if (!s.ok) return bad;
  const Vec v = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(v.size());
  if (n < 3) return bad;
  Vec e(v.size());
  if (reg == 0) {
    const f64 m = detail::mean_of(v);
    for (std::size_t i = 0; i < v.size(); ++i) e[i] = v[i] - m;
  } else {
    // residuals of the regression on a constant and t = 1..n
    Matrix X(n, 1);
    for (i64 i = 0; i < n; ++i) X(i, 0) = static_cast<f64>(i + 1);
    const auto f = tdetail::fit::fit_ols(X, Span(v), true);
    if (!f.ok() || f.n != n) return bad;
    e = f.resid;
  }
  const f64 nn = static_cast<f64>(n);
  auto lagprod = [&](i64 i) {
    f64 p = 0.0;
    for (i64 t = i; t < n; ++t) p += e[tdetail::U(t)] * e[tdetail::U(t - i)];
    return p;
  };
  i64 L;
  if (lags == -2) {
    L = std::min<i64>(static_cast<i64>(std::ceil(12.0 * std::pow(nn / 100.0, 0.25))), n - 1);
  } else if (lags == -1) {
    const i64 cov = static_cast<i64>(std::pow(nn, 2.0 / 9.0));
    f64 s0 = 0.0, s1 = 0.0;
    for (i64 t = 0; t < n; ++t) s0 += e[tdetail::U(t)] * e[tdetail::U(t)];
    s0 /= nn;
    for (i64 i = 1; i <= cov; ++i) {
      const f64 pr = lagprod(i) / (nn / 2.0);
      s0 += pr;
      s1 += static_cast<f64>(i) * pr;
    }
    const f64 sh = s1 / s0;
    const f64 gamma = 1.1447 * std::pow(sh * sh, 1.0 / 3.0);
    L = std::min<i64>(static_cast<i64>(gamma * std::pow(nn, 1.0 / 3.0)), n - 1);
  } else if (lags >= 0 && lags < n) {
    L = lags;
  } else {
    return bad;
  }
  f64 sum2 = 0.0, cum = 0.0;
  for (i64 t = 0; t < n; ++t) {
    cum += e[tdetail::U(t)];
    sum2 += cum * cum;
  }
  const f64 eta = sum2 / (nn * nn);
  f64 sh = 0.0;
  for (i64 t = 0; t < n; ++t) sh += e[tdetail::U(t)] * e[tdetail::U(t)];
  for (i64 i = 1; i <= L; ++i) sh += 2.0 * lagprod(i) * (1.0 - static_cast<f64>(i) / (static_cast<f64>(L) + 1.0));
  sh /= nn;
  const f64 stat = eta / sh;
  static const f64 crit_c[4] = {0.347, 0.463, 0.574, 0.739}, crit_ct[4] = {0.119, 0.146, 0.176, 0.216}, pv[4] = {0.10, 0.05, 0.025, 0.01};
  const f64* crit = reg == 0 ? crit_c : crit_ct;
  f64 p;
  if (!(stat == stat)) p = NaN;
  else if (stat <= crit[0]) p = pv[0];
  else if (stat >= crit[3]) p = pv[3];
  else {
    int j = 0;
    while (stat > crit[j + 1]) ++j;
    p = pv[j] + (stat - crit[j]) / (crit[j + 1] - crit[j]) * (pv[j + 1] - pv[j]);
  }
  return {stat, p, static_cast<f64>(L)};
}

// ===============================================================================================================
// Long memory
// ===============================================================================================================

// Hurst exponent by rescaled-range analysis of a series of increments (returns): mean R/S over non-overlapping blocks of each window size
// w = floor(min_window 2^(i/4)) <= n/2; H is the slope of log(R/S) on log(w). R is the range of the cumulative deviations from the block mean and S
// the population standard deviation of the block. About 0.5 for white noise (biased upward by roughly 0.05 to 0.1 on short samples).
inline f64 hurst_rs(Span x, i64 min_window = 8) {
  const auto s = detail::segment(x);
  if (!s.ok || min_window < 4) return NaN;
  const Vec v = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(v.size());
  const auto sizes = tdetail::scale_sizes(n, min_window);
  Vec lw, lr;
  for (const i64 w : sizes) {
    f64 acc = 0.0;
    i64 cnt = 0;
    for (i64 b = 0; b + w <= n; b += w) {
      f64 m = 0.0;
      for (i64 i = 0; i < w; ++i) m += v[tdetail::U(b + i)];
      m /= static_cast<f64>(w);
      f64 cum = 0.0, mx = -Inf, mn = Inf, ss = 0.0;
      for (i64 i = 0; i < w; ++i) {
        const f64 d = v[tdetail::U(b + i)] - m;
        cum += d;
        mx = std::max(mx, cum);
        mn = std::min(mn, cum);
        ss += d * d;
      }
      const f64 sd = std::sqrt(ss / static_cast<f64>(w));
      if (sd > 0.0) {
        acc += (mx - mn) / sd;
        ++cnt;
      }
    }
    if (cnt > 0 && acc > 0.0) {
      lw.push_back(std::log(static_cast<f64>(w)));
      lr.push_back(std::log(acc / static_cast<f64>(cnt)));
    }
  }
  if (lw.size() < 3) return NaN;
  return tdetail::slope_of(lw, lr);
}
// Detrended fluctuation analysis exponent (DFA-1) of a series of increments: the profile is the cumulative sum of x - mean, each non-overlapping block of
// w = floor(min_window 2^(i/4)) <= n/2 values is detrended by a straight line, F(w) is the root mean square residual over all blocks and alpha is the slope of
// log F on log w. About 0.5 for white noise, above 0.5 for persistent and below for anti-persistent increments.
inline f64 hurst_dfa(Span x, i64 min_window = 8) {
  const auto s = detail::segment(x);
  if (!s.ok || min_window < 4) return NaN;
  const Vec v = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(v.size());
  const f64 m = detail::mean_of(v);
  Vec prof(v.size());
  f64 cum = 0.0;
  for (std::size_t i = 0; i < v.size(); ++i) {
    cum += v[i] - m;
    prof[i] = cum;
  }
  const auto sizes = tdetail::scale_sizes(n, min_window);
  Vec lw, lf;
  for (const i64 w : sizes) {
    f64 tot = 0.0;
    i64 blocks = 0;
    const f64 wf = static_cast<f64>(w), tm = (wf - 1.0) / 2.0;
    f64 stt = 0.0;
    for (i64 i = 0; i < w; ++i) stt += (static_cast<f64>(i) - tm) * (static_cast<f64>(i) - tm);
    for (i64 b = 0; b + w <= n; b += w) {
      f64 ym = 0.0;
      for (i64 i = 0; i < w; ++i) ym += prof[tdetail::U(b + i)];
      ym /= wf;
      f64 sty = 0.0;
      for (i64 i = 0; i < w; ++i) sty += (static_cast<f64>(i) - tm) * (prof[tdetail::U(b + i)] - ym);
      const f64 sl = sty / stt;
      for (i64 i = 0; i < w; ++i) {
        const f64 r = prof[tdetail::U(b + i)] - ym - sl * (static_cast<f64>(i) - tm);
        tot += r * r;
      }
      ++blocks;
    }
    if (blocks > 0 && tot > 0.0) {
      lw.push_back(std::log(wf));
      lf.push_back(0.5 * std::log(tot / (static_cast<f64>(blocks) * wf)));
    }
  }
  if (lw.size() < 3) return NaN;
  return tdetail::slope_of(lw, lf);
}
// Lo-MacKinlay (1988) variance ratio of a price (usually log price) series at horizon q >= 2: VR(q) = sigma_c^2(q) / sigma_a^2 with the unbiased
// overlapping estimators. Returns (vr, z, z_robust, p_value): z under homoskedastic increments, z_robust (heteroskedasticity-consistent) and the
// two-sided normal p-value of z_robust. VR > 1 indicates positive serial correlation of returns (trending), VR < 1 mean reversion.
inline std::tuple<f64, f64, f64, f64> variance_ratio_test(Span x, i64 q) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto s = detail::segment(x);
  if (!s.ok || q < 2) return bad;
  const Vec p = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(p.size()) - 1;  // number of one-period returns
  if (n < q + 1 || n < 4) return bad;
  const f64 nn = static_cast<f64>(n), qq = static_cast<f64>(q);
  const f64 mu = (p[tdetail::U(n)] - p[0]) / nn;
  f64 sa = 0.0;
  for (i64 k = 1; k <= n; ++k) {
    const f64 d = p[tdetail::U(k)] - p[tdetail::U(k - 1)] - mu;
    sa += d * d;
  }
  sa /= nn - 1.0;
  const f64 m = qq * (nn - qq + 1.0) * (1.0 - qq / nn);
  f64 sc = 0.0;
  for (i64 k = q; k <= n; ++k) {
    const f64 d = p[tdetail::U(k)] - p[tdetail::U(k - q)] - qq * mu;
    sc += d * d;
  }
  sc /= m;
  if (!(sa > 0.0)) return bad;
  const f64 vr = sc / sa;
  const f64 phi = 2.0 * (2.0 * qq - 1.0) * (qq - 1.0) / (3.0 * qq * nn);
  Vec d2(static_cast<std::size_t>(n) + 1, 0.0);
  f64 den = 0.0;
  for (i64 k = 1; k <= n; ++k) {
    const f64 d = p[tdetail::U(k)] - p[tdetail::U(k - 1)] - mu;
    d2[tdetail::U(k)] = d * d;
    den += d * d;
  }
  den *= den;
  f64 theta = 0.0;
  for (i64 j = 1; j <= q - 1; ++j) {
    f64 num = 0.0;
    for (i64 k = j + 1; k <= n; ++k) num += d2[tdetail::U(k)] * d2[tdetail::U(k - j)];
    const f64 w = 2.0 * (qq - static_cast<f64>(j)) / qq;
    theta += w * w * (num / den);
  }
  const f64 z = (vr - 1.0) / std::sqrt(phi), zr = (vr - 1.0) / std::sqrt(theta);
  return {vr, z, zr, 2.0 * dist::normsf(std::fabs(zr))};
}

// ===============================================================================================================
// Residual diagnostics and causality
// ===============================================================================================================

// Engle's ARCH-LM test for autoregressive conditional heteroskedasticity in residuals: regress e_t^2 on a constant and its first `lags` lags;
// LM = (n - lags) R^2 ~ chi2(lags) and the F statistic of the regression. Returns (lm, lm_p_value, f, f_p_value). Matches statsmodels het_arch.
inline std::tuple<f64, f64, f64, f64> arch_lm_test(Span resid, i64 lags) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  const auto s = detail::segment(resid);
  if (!s.ok || lags < 1) return bad;
  const Vec e = detail::seg_vec(resid, s);
  const i64 n = static_cast<i64>(e.size());
  const i64 R = n - lags;
  if (R <= lags + 1) return bad;
  Vec y(tdetail::U(R));
  Matrix X(R, lags);
  for (i64 r = 0; r < R; ++r) {
    const i64 t = lags + r;
    y[tdetail::U(r)] = e[tdetail::U(t)] * e[tdetail::U(t)];
    for (i64 j = 1; j <= lags; ++j) X(r, j - 1) = e[tdetail::U(t - j)] * e[tdetail::U(t - j)];
  }
  const auto f = tdetail::fit::fit_ols(X, Span(y), true);
  if (!f.ok() || f.n != R || !(f.tss > 0.0)) return bad;
  const f64 r2 = 1.0 - f.rss / f.tss;
  const f64 lm = static_cast<f64>(R) * r2;
  const f64 fv = (r2 / static_cast<f64>(lags)) / ((1.0 - r2) / static_cast<f64>(R - lags - 1));
  return {lm, dist::chi2sf(lm, static_cast<f64>(lags)), fv, dist::fsf(fv, static_cast<f64>(lags), static_cast<f64>(R - lags - 1))};
}
// Breusch-Godfrey LM test for serial correlation up to order `lags` in the residuals of the OLS regression of y on x: the residuals are regressed on x
// and their own lags (presample lags set to 0); LM = n R^2 ~ chi2(lags), plus the F test of the lag terms. Returns (lm, lm_p_value, f, f_p_value).
// Rows with a non-finite value are dropped first. Matches statsmodels acorr_breusch_godfrey (a constant is added to the auxiliary regression
// when the model has none).
inline std::tuple<f64, f64, f64, f64> breusch_godfrey_test(const Matrix& x, Span y, i64 lags, bool intercept = true) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  if (lags < 1) return bad;
  const auto f0 = tdetail::fit::fit_ols(x, y, intercept);
  if (!f0.ok()) return bad;
  const i64 n = f0.n;
  const Vec& e = f0.resid;
  const i64 p = x.cols, kc = (intercept ? 1 : 0);
  const i64 kbase = p + 1;  // x columns plus a constant (added when the model lacks one)
  const i64 kfull = kbase + lags;
  if (n <= kfull) return bad;
  Matrix Xr(n, kbase), Xf(n, kfull);
  for (i64 r = 0; r < n; ++r) {
    for (i64 j = 0; j < p; ++j) Xr(r, j) = Xf(r, j) = f0.X(r, j + kc);  // f0.X holds [constant, x...] when intercept
    Xr(r, p) = Xf(r, p) = 1.0;
    for (i64 j = 1; j <= lags; ++j) Xf(r, p + j) = (r - j >= 0) ? e[tdetail::U(r - j)] : 0.0;
  }
  f64 ssr_u, ssr_r;
  i64 ku, kr, nn;
  if (!tdetail::ssr_of(Xf, e, false, ssr_u, ku, nn) || !tdetail::ssr_of(Xr, e, false, ssr_r, kr, nn)) return bad;
  f64 m = 0.0;
  for (const f64 v : e) m += v;
  m /= static_cast<f64>(n);
  f64 tss = 0.0;
  for (const f64 v : e) tss += (v - m) * (v - m);
  if (!(tss > 0.0)) return bad;
  const f64 lm = static_cast<f64>(n) * (1.0 - ssr_u / tss);
  const f64 dfd = static_cast<f64>(n - kfull);
  const f64 fv = ((ssr_r - ssr_u) / static_cast<f64>(lags)) / (ssr_u / dfd);
  return {lm, dist::chi2sf(lm, static_cast<f64>(lags)), fv, dist::fsf(fv, static_cast<f64>(lags), dfd)};
}
// Granger causality F test that x helps predict y: compare y_t on a constant and y_{t-1..t-lags} with the same regression plus x_{t-1..t-lags}
// (rows t = lags..n-1). Returns (f, f_p_value, chi2, chi2_p_value) for the sum-of-squares F and chi2 forms of statsmodels grangercausalitytests.
inline std::tuple<f64, f64, f64, f64> granger_causality_test(Span y, Span x, i64 lags) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  if (y.size() != x.size() || lags < 1) return bad;
  const auto s = detail::common_segment(y, x);
  if (!s.ok) return bad;
  const Vec yy = detail::seg_vec(y, s), xx = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(yy.size());
  const i64 R = n - lags;
  if (R <= 2 * lags + 1) return bad;
  Matrix Xo(R, lags), Xj(R, 2 * lags);
  Vec t(tdetail::U(R));
  for (i64 r = 0; r < R; ++r) {
    const i64 k = lags + r;
    t[tdetail::U(r)] = yy[tdetail::U(k)];
    for (i64 j = 1; j <= lags; ++j) {
      Xo(r, j - 1) = Xj(r, j - 1) = yy[tdetail::U(k - j)];
      Xj(r, lags + j - 1) = xx[tdetail::U(k - j)];
    }
  }
  f64 ssr_r, ssr_u;
  i64 kr, ku, nn;
  if (!tdetail::ssr_of(Xo, t, true, ssr_r, kr, nn) || !tdetail::ssr_of(Xj, t, true, ssr_u, ku, nn)) return bad;
  const f64 dfd = static_cast<f64>(R - ku), L = static_cast<f64>(lags);
  const f64 fv = (ssr_r - ssr_u) / ssr_u / L * dfd;
  const f64 c2 = static_cast<f64>(R) * (ssr_r - ssr_u) / ssr_u;
  return {fv, dist::fsf(fv, L, dfd), c2, dist::chi2sf(c2, L)};
}
// Engle-Granger two-step cointegration test of y on one regressor x: OLS of y on x and the deterministic terms of `regression`, then an ADF test of
// the residuals without deterministic terms; the p-value uses the MacKinnon cointegration surface for two series. H0: no cointegration. max_lag and
// autolag as in adf_test. Returns (statistic, p_value, used_lag); a (nearly) perfect fit gives (-inf, 0, NaN). Matches statsmodels coint.
inline std::tuple<f64, f64, f64> engle_granger_test(Span y, Span x, std::string_view regression = "c", i64 max_lag = -1, std::string_view autolag = "aic") {
  const std::tuple<f64, f64, f64> bad{NaN, NaN, NaN};
  const int reg = tdetail::reg_id(regression), al = tdetail::autolag_id(autolag);
  if (y.size() != x.size() || reg < 0 || al < 0) return bad;
  const auto s = detail::common_segment(y, x);
  if (!s.ok) return bad;
  const Vec yy = detail::seg_vec(y, s), xx = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(yy.size());
  const i64 nt = tdetail::ntrend_of(reg);
  Matrix X(n, 1 + nt);
  for (i64 i = 0; i < n; ++i) {
    X(i, 0) = xx[tdetail::U(i)];
    const f64 t = static_cast<f64>(i + 1);
    if (nt >= 1) X(i, 1) = 1.0;
    if (nt >= 2) X(i, 2) = t;
    if (nt >= 3) X(i, 3) = t * t;
  }
  const auto f = tdetail::fit::fit_ols(X, Span(yy), false);
  if (!f.ok() || f.n != n) return bad;
  f64 tss = 0.0;
  if (nt >= 1) {
    const f64 m = detail::mean_of(yy);
    for (const f64 v : yy) tss += (v - m) * (v - m);
  } else {
    for (const f64 v : yy) tss += v * v;
  }
  if (!(tss > 0.0)) return bad;
  if (1.0 - f.rss / tss >= 1.0 - 100.0 * 1.4901161193847656e-8) return {-Inf, 0.0, NaN};
  const auto r = tdetail::adf_core(f.resid, max_lag, 0, al);
  if (!r.ok) return bad;
  return {r.stat, tdetail::mackinnonp(r.stat, reg, 2), static_cast<f64>(r.used)};
}

// ===============================================================================================================
// Structural change
// ===============================================================================================================

// CUSUM test of parameter stability on regression residuals (Ploberger-Kramer OLS-CUSUM): the maximum absolute cumulative residual sum scaled by
// sqrt(sum e^2), referred to the supremum of a Brownian bridge (Kolmogorov distribution). ddof > 0 rescales the variance by n / (n - ddof). Returns
// (statistic, p_value). Matches statsmodels breaks_cusumolsresid; critical values 1.22 / 1.36 / 1.63 at 10% / 5% / 1%.
inline std::tuple<f64, f64> cusum_ols_test(Span resid, i64 ddof = 0) {
  const auto s = detail::segment(resid);
  if (!s.ok || ddof < 0 || static_cast<i64>(s.size()) <= ddof) return {NaN, NaN};
  const Vec e = detail::seg_vec(resid, s);
  const f64 n = static_cast<f64>(e.size());
  f64 ss = 0.0;
  for (const f64 v : e) ss += v * v;
  if (ddof > 0) ss = ss / (n - static_cast<f64>(ddof)) * n;
  if (!(ss > 0.0)) return {NaN, NaN};
  f64 cum = 0.0, mx = 0.0;
  for (const f64 v : e) {
    cum += v;
    mx = std::max(mx, std::fabs(cum));
  }
  const f64 b = mx / std::sqrt(ss);
  return {b, tdetail::kolmogorov_sf(b)};
}
// One-sided tabular (Page) CUSUM for detecting shifts in the mean: upper_t = max(0, upper_{t-1} + x_t - target - k) and
// lower_t = max(0, lower_{t-1} - (x_t - target) - k). An alarm is raised when either exceeds the decision threshold h (typically 4 to 5 sigma). A NaN input
// resets nothing and gives NaN for that row.
inline std::tuple<Vec, Vec> cusum_filter(Span x, f64 target, f64 k) {
  const std::size_t n = x.size();
  Vec up(n, NaN), lo(n, NaN);
  if (!detail::fin(target) || !(k >= 0.0)) return {up, lo};
  f64 u = 0.0, l = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    if (!detail::fin(x[i])) continue;
    u = std::max(0.0, u + x[i] - target - k);
    l = std::max(0.0, l - (x[i] - target) - k);
    up[i] = u;
    lo[i] = l;
  }
  return {up, lo};
}
// Chow test for a structural break at row `split` (rows before it form the first regime): F = ((S - S1 - S2) / k) / ((S1 + S2) / (n - 2k)) with S the
// pooled and S1, S2 the regime residual sums of squares and k the number of coefficients. Rows with a non-finite value are dropped first (the split
// still refers to the original row numbers). Returns (f, p_value, df1, df2).
inline std::tuple<f64, f64, f64, f64> chow_test(const Matrix& x, Span y, i64 split, bool intercept = true) {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  if (x.rows != static_cast<i64>(y.size()) || split < 1 || split >= x.rows || x.cols < 1) return bad;
  std::vector<i64> r1, r2;
  for (i64 i = 0; i < x.rows; ++i) {
    bool ok = detail::fin(y[tdetail::U(i)]);
    for (i64 j = 0; j < x.cols && ok; ++j) ok = detail::fin(x(i, j));
    if (ok) (i < split ? r1 : r2).push_back(i);
  }
  const i64 k = x.cols + (intercept ? 1 : 0);
  const i64 n1 = static_cast<i64>(r1.size()), n2 = static_cast<i64>(r2.size());
  if (n1 <= k || n2 <= k) return bad;
  auto ssr_rows = [&](const std::vector<i64>& a, const std::vector<i64>* b, f64& ssr) {
    const i64 m = static_cast<i64>(a.size() + (b ? b->size() : 0));
    Matrix X(m, x.cols);
    Vec yy(tdetail::U(m));
    i64 r = 0;
    for (const auto* g : {&a, b}) {
      if (!g) continue;
      for (const i64 i : *g) {
        for (i64 j = 0; j < x.cols; ++j) X(r, j) = x(i, j);
        yy[tdetail::U(r)] = y[tdetail::U(i)];
        ++r;
      }
    }
    i64 kk, nn;
    return tdetail::ssr_of(X, yy, intercept, ssr, kk, nn);
  };
  f64 sp, s1, s2;
  if (!ssr_rows(r1, &r2, sp) || !ssr_rows(r1, nullptr, s1) || !ssr_rows(r2, nullptr, s2)) return bad;
  const f64 df1 = static_cast<f64>(k), df2 = static_cast<f64>(n1 + n2 - 2 * k);
  const f64 fv = ((sp - s1 - s2) / df1) / ((s1 + s2) / df2);
  return {fv, dist::fsf(fv, df1, df2), df1, df2};
}

// ===============================================================================================================
// Outliers
// ===============================================================================================================

// Grubbs test for a single outlier in a normal sample: G = max |x - mean| / sd (sample sd, n - 1) for side "two-sided", (max - mean) / sd for "max",
// (mean - min) / sd for "min". Returns (g, critical_value, p_value, index): the critical value at level alpha from the t distribution (NIST), the
// p-value (capped at 1) and the 0-based position of the most extreme value. Needs n >= 3. Reject normality of the extreme value when g > critical_value.
inline std::tuple<f64, f64, f64, f64> grubbs_outlier_test(Span x, f64 alpha = 0.05, std::string_view side = "two-sided") {
  const std::tuple<f64, f64, f64, f64> bad{NaN, NaN, NaN, NaN};
  int sd_;
  if (detail::la::ieq(side, "two-sided") || detail::la::ieq(side, "two_sided") || detail::la::ieq(side, "both")) sd_ = 0;
  else if (detail::la::ieq(side, "max")) sd_ = 1;
  else if (detail::la::ieq(side, "min")) sd_ = 2;
  else return bad;
  const auto s = detail::segment(x);
  if (!s.ok || !(alpha > 0.0 && alpha < 1.0)) return bad;
  const Vec v = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(v.size());
  if (n < 3) return bad;
  const f64 m = detail::mean_of(v);
  f64 ss = 0.0;
  for (const f64 e : v) ss += (e - m) * (e - m);
  const f64 sd = std::sqrt(ss / static_cast<f64>(n - 1));
  if (!(sd > 0.0)) return bad;
  f64 best = -Inf;
  i64 bi = 0;
  for (i64 i = 0; i < n; ++i) {
    const f64 dv = sd_ == 0 ? std::fabs(v[tdetail::U(i)] - m) : sd_ == 1 ? v[tdetail::U(i)] - m : m - v[tdetail::U(i)];
    if (dv > best) {
      best = dv;
      bi = i;
    }
  }
  const f64 g = best / sd, nn = static_cast<f64>(n);
  const f64 a = sd_ == 0 ? alpha / (2.0 * nn) : alpha / nn;
  const f64 tc = dist::tppf(1.0 - a, nn - 2.0);
  const f64 gc = (nn - 1.0) / std::sqrt(nn) * std::sqrt(tc * tc / (nn - 2.0 + tc * tc));
  f64 p;
  const f64 den = (nn - 1.0) * (nn - 1.0) - nn * g * g;
  if (den <= 0.0) {
    p = 0.0;
  } else {
    const f64 tg = std::sqrt(nn * (nn - 2.0) * g * g / den);
    p = std::min(1.0, (sd_ == 0 ? 2.0 : 1.0) * nn * dist::tsurv(tg, nn - 2.0));
  }
  return {g, gc, p, static_cast<f64>(bi)};
}
// Rosner's generalized ESD test: the number of outliers (0..max_outliers) in an approximately normal sample. Removes the point farthest from the mean
// one at a time and compares R_i = max |x - mean| / sd with lambda_i = (n-i) t / sqrt((n-i-1+t^2)(n-i+1)), t = t quantile at 1 - alpha / (2 (n-i+1)) with
// n-i-1 degrees of freedom; the count is the largest i with R_i > lambda_i.
inline f64 esd_outlier_count(Span x, i64 max_outliers, f64 alpha = 0.05) {
  const auto s = detail::segment(x);
  if (!s.ok || max_outliers < 1 || !(alpha > 0.0 && alpha < 1.0)) return NaN;
  Vec v = detail::seg_vec(x, s);
  const i64 n = static_cast<i64>(v.size());
  if (n < 3 || max_outliers > n - 2) return NaN;
  i64 count = 0;
  for (i64 i = 1; i <= max_outliers; ++i) {
    const i64 m = static_cast<i64>(v.size());
    const f64 mean = detail::mean_of(v);
    f64 ss = 0.0;
    for (const f64 e : v) ss += (e - mean) * (e - mean);
    const f64 sd = std::sqrt(ss / static_cast<f64>(m - 1));
    if (!(sd > 0.0)) break;
    f64 best = -1.0;
    std::size_t bi = 0;
    for (std::size_t j = 0; j < v.size(); ++j)
      if (std::fabs(v[j] - mean) > best) {
        best = std::fabs(v[j] - mean);
        bi = j;
      }
    const f64 R = best / sd;
    const f64 df = static_cast<f64>(n - i - 1);
    const f64 pq = 1.0 - alpha / (2.0 * static_cast<f64>(n - i + 1));
    const f64 t = dist::tppf(pq, df);
    const f64 lam = static_cast<f64>(n - i) * t / std::sqrt((df + t * t) * static_cast<f64>(n - i + 1));
    if (R > lam) count = i;
    v.erase(v.begin() + static_cast<std::ptrdiff_t>(bi));
  }
  return static_cast<f64>(count);
}

}  // namespace scrub::math::ts
