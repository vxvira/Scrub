// Scrub math: interest rates, curves and cash-flow maths (finance/rates).
// Conventions
//   * Rates are decimals (0.05 = 5 %), times are in years. A compounding argument `m` is the number of compounding periods
//     per year; m = 0 means continuous compounding. Day-count conventions are not handled here: use year_fraction
//     (calendar.hpp) to turn dates into year fractions first.
//   * Invalid input (NaN, a domain error such as 1 + r/m <= 0, mismatched series lengths) returns NaN, or an empty vector
//     for series results. A NaN cash flow makes NPV / IRR style results NaN (they do not skip the entry, because that would
//     silently move the timing of the other cash flows).
//   * Spreadsheet-style annuity functions (annuity_pv ... annuity_cumprinc) follow the Excel sign convention: cash paid out
//     is negative, so annuity_pmt of a positive loan balance is negative. The loan_* helpers use positive numbers.
//   * IRR style solvers scan a grid of rates for sign changes of the NPV, polish every bracket with Brent's method and return
//     the root closest to `guess`; NaN when the cash flows have no sign change or no root exists above -99.99 %.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "interpolation.hpp"
#include "linalg_decomp.hpp"
#include "numerical_roots.hpp"

namespace scrub::math::fin {

namespace detail_rates {
template <class... A>
inline bool anynan(A... a) {
  return ((a != a) || ...);
}
inline bool fin(f64 x) { return x - x == 0.0; }
// growth factor over t years of a rate quoted with m compounding periods per year (m = 0: continuous); NaN if invalid
inline f64 growth(f64 r, f64 t, f64 m) {
  if (anynan(r, t, m) || !(m >= 0.0) || !fin(m)) return NaN;
  if (m == 0.0) return std::exp(r * t);
  const f64 b = 1.0 + r / m;
  if (!(b > 0.0)) return NaN;
  return std::pow(b, m * t);
}
inline f64 dfac(f64 r, f64 t, f64 m) {
  const f64 g = growth(r, t, m);
  return g == g ? 1.0 / g : NaN;
}
// rate that produces growth factor g over t years with compounding m
inline f64 rate_from_growth(f64 g, f64 t, f64 m) {
  if (anynan(g, t, m) || !(g > 0.0) || !(t > 0.0) || !(m >= 0.0) || !fin(m)) return NaN;
  if (m == 0.0) return std::log(g) / t;
  return m * (std::pow(g, 1.0 / (m * t)) - 1.0);
}
inline bool increasing(std::span<const double> x) {
  for (std::size_t i = 0; i < x.size(); ++i) {
    if (!fin(x[i])) return false;
    if (i && !(x[i] > x[i - 1])) return false;
  }
  return !x.empty();
}
// NPV-like function value with rate r: sum cf_k (1+r)^-k; NaN if any entry is NaN
inline f64 npv0(std::span<const double> cf, f64 r) {
  if (!(r > -1.0)) return NaN;
  f64 s = 0.0, d = 1.0;
  const f64 v = 1.0 / (1.0 + r);
  for (double c : cf) {
    s += c * d;
    d *= v;
  }
  return s;
}
// all rates in (-0.9999, 1e3) where f changes sign, each polished with Brent; the root nearest to guess wins
template <class F>
inline f64 nearest_root(F&& f, f64 guess) {
  // grid in x = ln(1 + r): dense around ordinary rates
  const f64 lo = std::log(1e-4), hi = std::log(1001.0);
  const int N = 1200;
  f64 best = NaN, bestd = Inf;
  f64 xprev = lo, rprev = std::exp(lo) - 1.0, fprev = f(rprev);
  if (fprev == 0.0) { best = rprev; bestd = std::fabs(rprev - guess); }
  for (int i = 1; i <= N; ++i) {
    const f64 x = lo + (hi - lo) * i / N, r = std::exp(x) - 1.0, fr = f(r);
    if (fr == 0.0) {
      const f64 d = std::fabs(r - guess);
      if (d < bestd) { bestd = d; best = r; }
    } else if (fprev == fprev && fr == fr && ((fprev < 0.0) != (fr < 0.0)) && fprev != 0.0) {
      const f64 root = brent_root(f, rprev, r, 1e-15, 200);
      if (root == root) {
        const f64 d = std::fabs(root - guess);
        if (d < bestd) { bestd = d; best = root; }
      }
    }
    xprev = x; rprev = r; fprev = fr;
  }
  (void)xprev;
  return best;
}
inline bool has_both_signs(std::span<const double> cf) {
  bool pos = false, neg = false;
  for (double c : cf) {
    if (c != c) return false;
    pos |= c > 0.0;
    neg |= c < 0.0;
  }
  return pos && neg;
}
// Excel-style annuity helpers (end-of-period payments when type = 0, beginning when type = 1)
inline f64 ann_fv_factor(f64 r, f64 n, f64 type) {  // ((1+r)^n - 1)/r with (1 + r*type) factor
  if (r == 0.0) return n * 1.0;
  return std::expm1(n * std::log1p(r)) / r * (1.0 + r * type);
}
inline bool type_ok(f64 type) { return type == 0.0 || type == 1.0; }
}  // namespace detail_rates

// ---------------------------------------------------------------------------------------------------------------
// Conversions and discounting
// ---------------------------------------------------------------------------------------------------------------
inline f64 rate_convert(f64 rate, f64 from_m, f64 to_m) {
  using namespace detail_rates;
  if (anynan(rate, from_m, to_m) || !(from_m >= 0.0) || !(to_m >= 0.0)) return NaN;
  const f64 g = growth(rate, 1.0, from_m);
  if (g != g) return NaN;
  if (from_m == to_m) return rate;
  return rate_from_growth(g, 1.0, to_m);
}
inline f64 effective_to_nominal(f64 effective, f64 m) { return rate_convert(effective, 1.0, m); }
inline f64 continuous_to_effective(f64 rate) { return rate_convert(rate, 0.0, 1.0); }
inline f64 effective_to_continuous(f64 effective) { return rate_convert(effective, 1.0, 0.0); }
inline f64 simple_to_compound_rate(f64 simple_rate, f64 t, f64 m) {
  using namespace detail_rates;
  if (anynan(simple_rate, t, m) || !(t > 0.0)) return NaN;
  return rate_from_growth(1.0 + simple_rate * t, t, m);
}
inline f64 compound_to_simple_rate(f64 rate, f64 t, f64 m) {
  using namespace detail_rates;
  if (anynan(rate, t, m) || !(t > 0.0)) return NaN;
  const f64 g = growth(rate, t, m);
  return (g - 1.0) / t;
}
inline f64 discount_factor(f64 rate, f64 t, f64 m = 1.0) {
  using namespace detail_rates;
  if (!(t >= 0.0)) return NaN;
  return dfac(rate, t, m);
}
inline f64 discount_factor_simple(f64 rate, f64 t) {
  using namespace detail_rates;
  if (anynan(rate, t) || !(t >= 0.0)) return NaN;
  const f64 d = 1.0 + rate * t;
  return d > 0.0 ? 1.0 / d : NaN;
}
inline f64 zero_rate_from_discount_factor(f64 df, f64 t, f64 m = 0.0) {
  if (!(df > 0.0)) return NaN;
  return detail_rates::rate_from_growth(1.0 / df, t, m);
}
inline f64 forward_rate_from_df(f64 t1, f64 df1, f64 t2, f64 df2, f64 m = 0.0) {
  using namespace detail_rates;
  if (anynan(t1, df1, t2, df2) || !(t1 >= 0.0) || !(t2 > t1) || !(df1 > 0.0) || !(df2 > 0.0)) return NaN;
  return rate_from_growth(df1 / df2, t2 - t1, m);
}
inline f64 forward_rate_from_zero(f64 t1, f64 r1, f64 t2, f64 r2, f64 m = 0.0) {
  using namespace detail_rates;
  if (anynan(t1, r1, t2, r2, m) || !(t1 >= 0.0) || !(t2 > t1)) return NaN;
  if (m == 0.0) return (r2 * t2 - r1 * t1) / (t2 - t1);
  return forward_rate_from_df(t1, dfac(r1, t1, m), t2, dfac(r2, t2, m), m);
}
inline f64 fra_rate(f64 t1, f64 r1, f64 t2, f64 r2) {
  using namespace detail_rates;
  if (anynan(t1, r1, t2, r2) || !(t1 >= 0.0) || !(t2 > t1)) return NaN;
  const f64 a = 1.0 + r1 * t1, b = 1.0 + r2 * t2;
  if (!(a > 0.0) || !(b > 0.0)) return NaN;
  return (b / a - 1.0) / (t2 - t1);
}
inline f64 fra_value(f64 notional, f64 contract_rate, f64 forward_rate, f64 tau, f64 df_end) {
  using namespace detail_rates;
  if (anynan(notional, contract_rate, forward_rate, tau, df_end) || !(tau > 0.0)) return NaN;
  return notional * tau * (forward_rate - contract_rate) * df_end;
}

// ---------------------------------------------------------------------------------------------------------------
// Curves: bootstrapping, conversion and interpolation
// ---------------------------------------------------------------------------------------------------------------
inline Vec bootstrap_discount_factors(std::span<const double> par_yields, std::int64_t freq = 1) {
  const std::size_t n = par_yields.size();
  if (n == 0 || freq < 1) return {};
  const f64 f = static_cast<f64>(freq);
  Vec d(n, NaN);
  f64 sum = 0.0;
  for (std::size_t k = 0; k < n; ++k) {
    const f64 c = par_yields[k] / f;
    if (!(1.0 + c > 0.0)) return Vec(n, NaN);  // also catches NaN
    const f64 dk = (1.0 - c * sum) / (1.0 + c);
    d[k] = dk;
    sum += dk;
  }
  return d;
}
inline Vec bootstrap_zero_rates(std::span<const double> par_yields, std::int64_t freq = 1, f64 m = 0.0) {
  Vec d = bootstrap_discount_factors(par_yields, freq);
  for (std::size_t k = 0; k < d.size(); ++k) d[k] = zero_rate_from_discount_factor(d[k], static_cast<f64>(k + 1) / static_cast<f64>(freq), m);
  return d;
}
inline Vec discount_factors_from_zeros(std::span<const double> times, std::span<const double> zeros, f64 m = 0.0) {
  if (times.size() != zeros.size()) return {};
  Vec o(times.size());
  for (std::size_t i = 0; i < o.size(); ++i) o[i] = discount_factor(zeros[i], times[i], m);
  return o;
}
inline Vec zero_rates_from_discount_factors(std::span<const double> times, std::span<const double> dfs, f64 m = 0.0) {
  if (times.size() != dfs.size()) return {};
  Vec o(times.size());
  for (std::size_t i = 0; i < o.size(); ++i) o[i] = zero_rate_from_discount_factor(dfs[i], times[i], m);
  return o;
}
inline Vec forward_rates_from_discount_factors(std::span<const double> times, std::span<const double> dfs, f64 m = 0.0) {
  if (times.size() != dfs.size() || times.empty()) return {};
  Vec o(times.size(), NaN);
  if (!detail_rates::increasing(times) || !(times[0] > 0.0)) return o;
  o[0] = zero_rate_from_discount_factor(dfs[0], times[0], m);
  for (std::size_t i = 1; i < o.size(); ++i) o[i] = forward_rate_from_df(times[i - 1], dfs[i - 1], times[i], dfs[i], m);
  return o;
}
inline Vec forward_rates_from_zeros(std::span<const double> times, std::span<const double> zeros, f64 m = 0.0) {
  if (times.size() != zeros.size() || times.empty()) return {};
  Vec d = discount_factors_from_zeros(times, zeros, m);
  return forward_rates_from_discount_factors(times, d, m);
}
// method: 0 linear in the zero rate, 1 linear in ln(discount factor) (zero rates continuously compounded),
// 2 natural cubic spline in the zero rate, 3 monotone PCHIP in the zero rate. Flat zero rate outside the pillars.
inline f64 zero_rate_interp(std::span<const double> times, std::span<const double> rates, f64 t, std::int64_t method = 0) {
  using namespace detail_rates;
  const std::size_t n = times.size();
  if (n == 0 || rates.size() != n || t != t || !(t >= 0.0) || method < 0 || method > 3) return NaN;
  if (!increasing(times)) return NaN;
  for (double r : rates)
    if (!fin(r)) return NaN;
  if (t <= times[0]) return rates[0];
  if (t >= times[n - 1]) return rates[n - 1];
  switch (method) {
    case 0: return interp_linear_at(times, rates, t, 1);
    case 1: {
      const std::size_t j = static_cast<std::size_t>(std::upper_bound(times.begin(), times.end(), t) - times.begin());
      const f64 t0 = times[j - 1], t1 = times[j];
      const f64 a = t0 * rates[j - 1], b = t1 * rates[j];
      return (a + (b - a) * (t - t0) / (t1 - t0)) / t;
    }
    case 2: return spline_at(times, rates, t, 0, 1);
    default: return pchip_at(times, rates, t, 1);
  }
}

// ---------------------------------------------------------------------------------------------------------------
// Nelson-Siegel and Svensson
// ---------------------------------------------------------------------------------------------------------------
namespace detail_rates {
inline f64 ns_l1(f64 x) { return x == 0.0 ? 1.0 : -std::expm1(-x) / x; }  // (1 - e^-x)/x
}
inline f64 nelson_siegel_rate(f64 t, f64 beta0, f64 beta1, f64 beta2, f64 tau) {
  using namespace detail_rates;
  if (anynan(t, beta0, beta1, beta2, tau) || !(t >= 0.0) || !(tau > 0.0)) return NaN;
  const f64 x = t / tau, l1 = ns_l1(x);
  return beta0 + beta1 * l1 + beta2 * (l1 - std::exp(-x));
}
inline f64 nelson_siegel_forward(f64 t, f64 beta0, f64 beta1, f64 beta2, f64 tau) {
  using namespace detail_rates;
  if (anynan(t, beta0, beta1, beta2, tau) || !(t >= 0.0) || !(tau > 0.0)) return NaN;
  const f64 x = t / tau, e = std::exp(-x);
  return beta0 + beta1 * e + beta2 * x * e;
}
inline std::tuple<f64, f64, f64> nelson_siegel_loadings(f64 t, f64 tau) {
  using namespace detail_rates;
  if (anynan(t, tau) || !(t >= 0.0) || !(tau > 0.0)) return {NaN, NaN, NaN};
  const f64 x = t / tau, l1 = ns_l1(x);
  return {1.0, l1, l1 - std::exp(-x)};
}
inline f64 svensson_rate(f64 t, f64 beta0, f64 beta1, f64 beta2, f64 beta3, f64 tau1, f64 tau2) {
  using namespace detail_rates;
  if (anynan(t, beta0, beta1, beta2, beta3, tau1, tau2) || !(t >= 0.0) || !(tau1 > 0.0) || !(tau2 > 0.0)) return NaN;
  const f64 x1 = t / tau1, x2 = t / tau2, l1 = ns_l1(x1), l2 = ns_l1(x2);
  return beta0 + beta1 * l1 + beta2 * (l1 - std::exp(-x1)) + beta3 * (l2 - std::exp(-x2));
}
inline std::tuple<f64, f64, f64, f64> svensson_loadings(f64 t, f64 tau1, f64 tau2) {
  using namespace detail_rates;
  if (anynan(t, tau1, tau2) || !(t >= 0.0) || !(tau1 > 0.0) || !(tau2 > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 x1 = t / tau1, x2 = t / tau2, l1 = ns_l1(x1), l2 = ns_l1(x2);
  return {1.0, l1, l1 - std::exp(-x1), l2 - std::exp(-x2)};
}
// ordinary least squares for (beta0, beta1, beta2) at a given tau
inline std::tuple<f64, f64, f64> nelson_siegel_fit(std::span<const double> times, std::span<const double> rates, f64 tau) {
  using namespace detail_rates;
  const std::size_t n = times.size();
  if (n < 3 || rates.size() != n || !(tau > 0.0) || !fin(tau)) return {NaN, NaN, NaN};
  Matrix a(static_cast<i64>(n), 3, 0.0);
  for (std::size_t i = 0; i < n; ++i) {
    if (!fin(times[i]) || !(times[i] >= 0.0) || !fin(rates[i])) return {NaN, NaN, NaN};
    const f64 x = times[i] / tau, l1 = ns_l1(x);
    a(static_cast<i64>(i), 0) = 1.0;
    a(static_cast<i64>(i), 1) = l1;
    a(static_cast<i64>(i), 2) = l1 - std::exp(-x);
  }
  Vec b = lstsq(a, rates);
  if (b.size() != 3) return {NaN, NaN, NaN};
  return {b[0], b[1], b[2]};
}

// ---------------------------------------------------------------------------------------------------------------
// Present value, IRR and payback
// ---------------------------------------------------------------------------------------------------------------
inline f64 npv(f64 rate, std::span<const double> cashflows) {
  if (cashflows.empty() || rate != rate) return NaN;
  return detail_rates::npv0(cashflows, rate);
}
inline f64 npv_excel(f64 rate, std::span<const double> cashflows) {
  const f64 v = npv(rate, cashflows);
  return v / (1.0 + rate);
}
inline f64 pv_at_times(std::span<const double> cashflows, std::span<const double> times, f64 rate, f64 m = 1.0) {
  if (cashflows.empty() || cashflows.size() != times.size()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < cashflows.size(); ++i) s += cashflows[i] * discount_factor(rate, times[i], m);
  return s;
}
inline f64 xnpv(f64 rate, std::span<const double> cashflows, std::span<const double> days) {
  using namespace detail_rates;
  if (cashflows.empty() || cashflows.size() != days.size() || rate != rate || !(rate > -1.0)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < cashflows.size(); ++i) {
    const f64 t = (days[i] - days[0]) / 365.0;
    if (!fin(t)) return NaN;
    s += cashflows[i] * std::pow(1.0 + rate, -t);
  }
  return s;
}
inline f64 irr(std::span<const double> cashflows, f64 guess = 0.1) {
  using namespace detail_rates;
  if (!has_both_signs(cashflows) || guess != guess) return NaN;
  return nearest_root([&](f64 r) { return npv0(cashflows, r); }, guess);
}
inline f64 xirr(std::span<const double> cashflows, std::span<const double> days, f64 guess = 0.1) {
  using namespace detail_rates;
  if (cashflows.size() != days.size() || !has_both_signs(cashflows) || guess != guess) return NaN;
  for (double d : days)
    if (!fin(d)) return NaN;
  return nearest_root(
      [&](f64 r) {
        f64 s = 0.0;
        for (std::size_t i = 0; i < cashflows.size(); ++i) s += cashflows[i] * std::pow(1.0 + r, -(days[i] - days[0]) / 365.0);
        return s;
      },
      guess);
}
inline f64 mirr(std::span<const double> cashflows, f64 finance_rate, f64 reinvest_rate) {
  using namespace detail_rates;
  const std::size_t n = cashflows.size();
  if (n < 2 || !has_both_signs(cashflows) || anynan(finance_rate, reinvest_rate) || !(finance_rate > -1.0) || !(reinvest_rate > -1.0)) return NaN;
  f64 fvpos = 0.0, pvneg = 0.0;
  for (std::size_t k = 0; k < n; ++k) {
    if (cashflows[k] > 0.0) fvpos += cashflows[k] * std::pow(1.0 + reinvest_rate, static_cast<f64>(n - 1 - k));
    else if (cashflows[k] < 0.0) pvneg += cashflows[k] * std::pow(1.0 + finance_rate, -static_cast<f64>(k));
  }
  return std::pow(fvpos / -pvneg, 1.0 / static_cast<f64>(n - 1)) - 1.0;
}
inline f64 payback_period(std::span<const double> cashflows) {
  if (cashflows.empty()) return NaN;
  for (double c : cashflows)
    if (c != c) return NaN;
  f64 cum = 0.0;
  for (std::size_t k = 0; k < cashflows.size(); ++k) {
    const f64 c = cashflows[k];
    const f64 prev = cum;
    cum += c;
    if (cum >= 0.0) return k == 0 ? 0.0 : static_cast<f64>(k - 1) + (-prev) / c;
  }
  return NaN;
}
inline f64 discounted_payback_period(std::span<const double> cashflows, f64 rate) {
  if (cashflows.empty() || rate != rate || !(rate > -1.0)) return NaN;
  for (double c : cashflows)
    if (c != c) return NaN;
  f64 cum = 0.0, d = 1.0;
  for (std::size_t k = 0; k < cashflows.size(); ++k) {
    const f64 c = cashflows[k] * d;
    const f64 prev = cum;
    cum += c;
    if (cum >= 0.0) return k == 0 ? 0.0 : static_cast<f64>(k - 1) + (-prev) / c;
    d /= 1.0 + rate;
  }
  return NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Spreadsheet-style annuities (Excel sign convention) and loans
// ---------------------------------------------------------------------------------------------------------------
inline f64 annuity_factor(f64 rate, f64 n, f64 type = 0.0) {
  using namespace detail_rates;
  if (anynan(rate, n, type) || !type_ok(type) || !(rate > -1.0)) return NaN;
  if (rate == 0.0) return n;
  return -std::expm1(-n * std::log1p(rate)) / rate * (1.0 + rate * type);
}
inline f64 annuity_fv(f64 rate, f64 nper, f64 pmt, f64 pv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (anynan(rate, nper, pmt, pv, type) || !type_ok(type) || !(rate > -1.0)) return NaN;
  if (rate == 0.0) return -(pv + pmt * nper);
  const f64 g = std::exp(nper * std::log1p(rate));
  return -(pv * g + pmt * ann_fv_factor(rate, nper, type));
}
inline f64 annuity_pv(f64 rate, f64 nper, f64 pmt, f64 fv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (anynan(rate, nper, pmt, fv, type) || !type_ok(type) || !(rate > -1.0)) return NaN;
  if (rate == 0.0) return -(fv + pmt * nper);
  const f64 g = std::exp(nper * std::log1p(rate));
  return -(fv + pmt * ann_fv_factor(rate, nper, type)) / g;
}
inline f64 annuity_pmt(f64 rate, f64 nper, f64 pv, f64 fv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (anynan(rate, nper, pv, fv, type) || !type_ok(type) || !(rate > -1.0) || nper == 0.0) return NaN;
  if (rate == 0.0) return -(pv + fv) / nper;
  const f64 g = std::exp(nper * std::log1p(rate));
  return -(fv + pv * g) / ann_fv_factor(rate, nper, type);
}
inline f64 annuity_nper(f64 rate, f64 pmt, f64 pv, f64 fv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (anynan(rate, pmt, pv, fv, type) || !type_ok(type) || !(rate > -1.0)) return NaN;
  if (rate == 0.0) {
    const f64 n0 = pmt == 0.0 ? NaN : -(pv + fv) / pmt;
    return n0 >= 0.0 ? n0 : NaN;
  }
  const f64 a = pmt * (1.0 + rate * type) - fv * rate, b = pmt * (1.0 + rate * type) + pv * rate;
  if (!(a / b > 0.0)) return NaN;
  const f64 n = std::log(a / b) / std::log1p(rate);
  return n >= 0.0 ? n : NaN;
}
inline f64 annuity_rate(f64 nper, f64 pmt, f64 pv, f64 fv = 0.0, f64 type = 0.0, f64 guess = 0.1) {
  using namespace detail_rates;
  if (anynan(nper, pmt, pv, fv, type, guess) || !type_ok(type) || !(nper > 0.0)) return NaN;
  auto g = [&](f64 r) {
    if (r == 0.0) return pv + pmt * nper + fv;
    return pv * std::exp(nper * std::log1p(r)) + pmt * ann_fv_factor(r, nper, type) + fv;
  };
  return nearest_root(g, guess);
}
namespace detail_rates {
// Excel-signed interest and principal part of payment `per` (1-based), by the balance recursion
inline bool split_ok(f64 rate, f64 per, f64 nper, f64 pv, f64 fv, f64 type) {
  return !anynan(rate, per, nper, pv, fv, type) && type_ok(type) && rate > -1.0 && per >= 1.0 && per <= nper && nper > 0.0;
}
// outstanding balance (positive for positive pv) after payment j has been made, j = 0 .. n; Excel pmt sign
inline f64 balance_after(f64 rate, f64 j, f64 pmt, f64 pv, f64 type) {
  if (type == 0.0) {
    if (rate == 0.0) return pv + pmt * j;
    const f64 g = std::exp(j * std::log1p(rate));
    return pv * g + pmt * std::expm1(j * std::log1p(rate)) / rate;
  }
  if (j == 0.0) return pv;
  // payments at the start of each period: x_1 = pv + pmt, x_k = x_{k-1}(1+r) + pmt
  if (rate == 0.0) return pv + pmt * j;
  const f64 g = std::exp((j - 1.0) * std::log1p(rate));
  return (pv + pmt) * g + pmt * std::expm1((j - 1.0) * std::log1p(rate)) / rate;
}
inline f64 interest_part(f64 rate, f64 per, f64 pmt, f64 pv, f64 type) {  // positive interest included in payment `per`
  if (type == 0.0) return rate * balance_after(rate, per - 1.0, pmt, pv, 0.0);
  if (per == 1.0) return 0.0;
  return rate * balance_after(rate, per - 1.0, pmt, pv, 1.0);
}
}  // namespace detail_rates
inline f64 annuity_ipmt(f64 rate, f64 per, f64 nper, f64 pv, f64 fv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (!split_ok(rate, per, nper, pv, fv, type)) return NaN;
  const f64 pmt = annuity_pmt(rate, nper, pv, fv, type);
  return -interest_part(rate, per, pmt, pv, type);
}
inline f64 annuity_ppmt(f64 rate, f64 per, f64 nper, f64 pv, f64 fv = 0.0, f64 type = 0.0) {
  using namespace detail_rates;
  if (!split_ok(rate, per, nper, pv, fv, type)) return NaN;
  const f64 pmt = annuity_pmt(rate, nper, pv, fv, type);
  return pmt + interest_part(rate, per, pmt, pv, type);
}
inline f64 annuity_cumipmt(f64 rate, f64 nper, f64 pv, std::int64_t start, std::int64_t end, f64 type = 0.0) {
  using namespace detail_rates;
  if (!split_ok(rate, 1.0, nper, pv, 0.0, type) || start < 1 || end < start || static_cast<f64>(end) > nper) return NaN;
  const f64 pmt = annuity_pmt(rate, nper, pv, 0.0, type);
  f64 s = 0.0;
  for (std::int64_t k = start; k <= end; ++k) s += interest_part(rate, static_cast<f64>(k), pmt, pv, type);
  return -s;
}
inline f64 annuity_cumprinc(f64 rate, f64 nper, f64 pv, std::int64_t start, std::int64_t end, f64 type = 0.0) {
  using namespace detail_rates;
  if (!split_ok(rate, 1.0, nper, pv, 0.0, type) || start < 1 || end < start || static_cast<f64>(end) > nper) return NaN;
  const f64 pmt = annuity_pmt(rate, nper, pv, 0.0, type);
  f64 s = 0.0;
  for (std::int64_t k = start; k <= end; ++k) s += pmt + interest_part(rate, static_cast<f64>(k), pmt, pv, type);
  return s;
}
// positive-number loan helpers (end-of-period payments, rate per period)
inline f64 loan_payment(f64 principal, f64 rate, f64 nper) {
  using namespace detail_rates;
  if (anynan(principal, rate, nper) || !(rate > -1.0) || !(nper > 0.0)) return NaN;
  if (rate == 0.0) return principal / nper;
  return principal * rate / -std::expm1(-nper * std::log1p(rate));
}
inline f64 loan_balance(f64 principal, f64 rate, f64 nper, f64 k) {
  using namespace detail_rates;
  const f64 pmt = loan_payment(principal, rate, nper);
  if (pmt != pmt || k != k || !(k >= 0.0) || !(k <= nper)) return NaN;
  return balance_after(rate, k, -pmt, principal, 0.0);
}
inline f64 loan_principal_paid(f64 principal, f64 rate, f64 nper, f64 k) { return principal - loan_balance(principal, rate, nper, k); }
inline f64 loan_interest_paid(f64 principal, f64 rate, f64 nper, f64 k) {
  const f64 b = loan_balance(principal, rate, nper, k);
  return k * loan_payment(principal, rate, nper) - (principal - b);
}
inline f64 loan_total_interest(f64 principal, f64 rate, f64 nper) { return nper * loan_payment(principal, rate, nper) - principal; }
inline f64 loan_payoff_periods(f64 principal, f64 rate, f64 payment) {
  using namespace detail_rates;
  if (anynan(principal, rate, payment) || !(principal > 0.0) || !(payment > 0.0) || !(rate > -1.0)) return NaN;
  if (rate == 0.0) return principal / payment;
  const f64 x = 1.0 - principal * rate / payment;
  if (!(x > 0.0)) return NaN;
  return -std::log(x) / std::log1p(rate);
}
inline Matrix amortization_schedule(f64 principal, f64 rate, std::int64_t nper) {
  using namespace detail_rates;
  if (nper < 1 || nper > 100000) return Matrix{};
  if (anynan(principal, rate) || !(rate > -1.0)) return Matrix::nan_matrix(nper, 5);
  const f64 pmt = loan_payment(principal, rate, static_cast<f64>(nper));
  Matrix m(nper, 5, 0.0);
  f64 bal = principal;
  for (i64 k = 0; k < nper; ++k) {
    const f64 interest = bal * rate, princ = pmt - interest;
    bal -= princ;
    if (k == nper - 1 && std::fabs(bal) < 1e-9 * std::max(1.0, std::fabs(principal))) bal = 0.0;
    m(k, 0) = static_cast<f64>(k + 1);
    m(k, 1) = pmt;
    m(k, 2) = interest;
    m(k, 3) = princ;
    m(k, 4) = bal;
  }
  return m;
}

// ---------------------------------------------------------------------------------------------------------------
// Single-curve swaps (discount factors at payment dates 1..n, spot start with df(0) = 1)
// ---------------------------------------------------------------------------------------------------------------
inline f64 swap_annuity(std::span<const double> dfs, f64 tau = 1.0) {
  if (dfs.empty() || !(tau > 0.0)) return NaN;
  f64 s = 0.0;
  for (double d : dfs) s += d;
  return tau * s;
}
inline f64 swap_par_rate(std::span<const double> dfs, f64 tau = 1.0) {
  const f64 a = swap_annuity(dfs, tau);
  if (a != a) return NaN;
  return (1.0 - dfs.back()) / a;
}
inline f64 forward_swap_rate(std::span<const double> dfs, std::int64_t start, f64 tau = 1.0) {
  const std::int64_t n = static_cast<std::int64_t>(dfs.size());
  if (n == 0 || start < 0 || start >= n || !(tau > 0.0)) return NaN;
  const f64 d0 = start == 0 ? 1.0 : dfs[static_cast<std::size_t>(start - 1)];
  f64 s = 0.0;
  for (std::int64_t i = start; i < n; ++i) s += dfs[static_cast<std::size_t>(i)];
  return (d0 - dfs[static_cast<std::size_t>(n - 1)]) / (tau * s);
}
inline f64 swap_value(f64 notional, f64 fixed_rate, std::span<const double> dfs, f64 tau = 1.0, bool payer = true) {
  const f64 a = swap_annuity(dfs, tau);
  if (a != a || notional != notional || fixed_rate != fixed_rate) return NaN;  // empty dfs or bad tau gives NaN a
  const f64 v = notional * ((1.0 - dfs.back()) - fixed_rate * a);
  return payer ? v : -v;
}

// ---------------------------------------------------------------------------------------------------------------
// Inflation and doubling-time helpers
// ---------------------------------------------------------------------------------------------------------------
inline f64 fisher_nominal_rate(f64 real_rate, f64 inflation) { return (1.0 + real_rate) * (1.0 + inflation) - 1.0; }
inline f64 breakeven_inflation(f64 nominal_rate, f64 real_rate) { return (1.0 + nominal_rate) / (1.0 + real_rate) - 1.0; }
inline f64 inflation_rate_from_index(f64 index_start, f64 index_end, f64 years) {
  if (!(index_start > 0.0) || !(index_end > 0.0) || !(years > 0.0)) return NaN;
  return std::pow(index_end / index_start, 1.0 / years) - 1.0;
}
inline f64 inflation_adjusted_value(f64 amount, f64 inflation, f64 years) {
  if (years != years || !(inflation > -1.0)) return NaN;
  return amount / std::pow(1.0 + inflation, years);
}
inline f64 inflated_value(f64 amount, f64 inflation, f64 years) {
  if (years != years || !(inflation > -1.0)) return NaN;
  return amount * std::pow(1.0 + inflation, years);
}
inline f64 doubling_time_continuous(f64 rate) { return rate > 0.0 ? 0.69314718055994530942 / rate : NaN; }
inline f64 rule_of_n(f64 rate_percent, f64 n = 72.0) { return rate_percent > 0.0 && n > 0.0 ? n / rate_percent : NaN; }
inline f64 rule_of_72_em(f64 rate_percent) { return rate_percent > 0.0 ? (72.0 + (rate_percent - 8.0) / 3.0) / rate_percent : NaN; }

}  // namespace scrub::math::fin
