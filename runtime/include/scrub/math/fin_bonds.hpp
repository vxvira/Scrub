// Scrub math: bond pricing, yields, duration / convexity and money-market quotations (finance/bonds).
// Conventions
//   * A bond pays `face * coupon_rate / freq` every 1/freq years and `face` (or an explicit redemption) at maturity. `years` is the
//     time remaining to maturity; when years*freq is not an integer the first coupon comes after the fraction w of a period
//     (w = years*freq - (N-1), N remaining coupons) and the accrued fraction is 1 - w (standard street convention: the yield
//     compounds `freq` times a year and the fractional first period is discounted with a fractional exponent).
//   * bond_price is the clean price (dirty price minus accrued interest); the duration / convexity / DV01 functions work on the dirty
//     (full) price. Yields are decimals per year, compounded `freq` times a year. Durations are in years, convexity in years^2.
//   * DV01 / PV01 is the price decrease for a +1 basis point yield move, as a positive number per `face` of principal.
//   * Money-market and T-bill yields use 360-day (discount, money-market) or 365-day (bond equivalent) years; `days` is the number of
//     days to maturity.
//   * Invalid input (NaN, years <= 0, freq < 1, 1 + y/freq <= 0, mismatched lists) returns NaN or an empty vector.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "fin_rates.hpp"
#include "numerical_roots.hpp"

namespace scrub::math::fin {

namespace detail_bond {
using detail_rates::anynan;
using detail_rates::fin;
struct Sched {
  std::int64_t n = 0;  // remaining coupons
  f64 w = 1.0;         // fraction of a period until the first coupon, in (0, 1]
};
inline bool make_sched(f64 years, f64 freq, Sched& s) {
  if (anynan(years, freq) || !(years > 0.0) || !(freq >= 1.0) || !fin(years) || !fin(freq) || years * freq > 1e6) return false;
  const f64 pf = years * freq;
  f64 nn = std::ceil(pf - 1e-9);
  if (nn < 1.0) nn = 1.0;
  s.n = static_cast<std::int64_t>(nn);
  s.w = std::min(1.0, pf - (nn - 1.0));
  return true;
}
// dirty price with explicit coupon amount and redemption
inline f64 dirty_core(f64 coupon, f64 redemption, f64 y, const Sched& s, f64 f) {
  const f64 base = 1.0 + y / f;
  if (anynan(coupon, redemption, y) || !(base > 0.0)) return NaN;
  const f64 v = 1.0 / base;
  f64 disc = std::pow(v, s.w), pv = 0.0;
  for (std::int64_t k = 1; k <= s.n; ++k) {
    pv += coupon * disc;
    if (k < s.n) disc *= v;
  }
  return pv + redemption * disc;
}
inline f64 dirty_price(f64 face, f64 cr, f64 y, f64 years, f64 freq, f64 redemption) {
  Sched s;
  if (anynan(face, cr) || !make_sched(years, freq, s)) return NaN;
  return dirty_core(face * cr / freq, redemption, y, s, freq);
}
inline f64 accrued(f64 face, f64 cr, f64 years, f64 freq) {
  Sched s;
  if (anynan(face, cr) || !make_sched(years, freq, s)) return NaN;
  return face * cr / freq * (1.0 - s.w);
}
inline f64 clean_price(f64 face, f64 cr, f64 y, f64 years, f64 freq, f64 redemption) {
  return dirty_price(face, cr, y, years, freq, redemption) - accrued(face, cr, years, freq);
}
// solve clean_price(y) = price for y; the clean price falls as y rises
inline f64 solve_yield(f64 price, f64 face, f64 cr, f64 years, f64 freq, f64 redemption) {
  if (anynan(price, face, cr, redemption) || !(price > 0.0) || !fin(price)) return NaN;
  auto g = [&](f64 y) { return clean_price(face, cr, y, years, freq, redemption) - price; };
  f64 lo = -0.999 * freq, hi = 1.0;
  const f64 glo = g(lo);
  if (glo != glo || glo < 0.0) return NaN;
  f64 ghi = g(hi);
  while (ghi > 0.0 && hi < 1e4) {
    hi *= 4.0;
    ghi = g(hi);
  }
  if (ghi != ghi || ghi > 0.0) return NaN;
  return brent_root(g, lo, hi, 1e-15, 300);
}
// cash-flow zero-curve helpers (continuous zero rates, linear interpolation, flat extrapolation)
inline f64 curve_pv(std::span<const double> ct, std::span<const double> cf, std::span<const double> zt, std::span<const double> zr, f64 spread) {
  if (ct.empty() || ct.size() != cf.size()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < ct.size(); ++i) {
    if (!(ct[i] >= 0.0)) return NaN;
    const f64 z = zero_rate_interp(zt, zr, ct[i], 0);
    s += cf[i] * std::exp(-(z + spread) * ct[i]);
  }
  return s;
}
}  // namespace detail_bond

// ---------------------------------------------------------------------------------------------------------------
// Prices and yields
// ---------------------------------------------------------------------------------------------------------------
inline f64 bond_dirty_price(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  return detail_bond::dirty_price(face, coupon_rate, ytm, years, static_cast<f64>(freq), face);
}
inline f64 bond_price(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  return detail_bond::clean_price(face, coupon_rate, ytm, years, static_cast<f64>(freq), face);
}
inline f64 bond_price_redemption(f64 face, f64 coupon_rate, f64 ytm, f64 years, f64 redemption, std::int64_t freq = 2) {
  return detail_bond::clean_price(face, coupon_rate, ytm, years, static_cast<f64>(freq), redemption);
}
inline f64 bond_accrued_interest(f64 face, f64 coupon_rate, f64 years, std::int64_t freq = 2) {
  return detail_bond::accrued(face, coupon_rate, years, static_cast<f64>(freq));
}
inline f64 accrued_interest(f64 face, f64 coupon_rate, f64 days_accrued, f64 days_in_period, std::int64_t freq = 2) {
  using namespace detail_bond;
  if (anynan(face, coupon_rate, days_accrued, days_in_period) || !(days_in_period > 0.0) || !(days_accrued >= 0.0) || freq < 1) return NaN;
  return face * coupon_rate / static_cast<f64>(freq) * days_accrued / days_in_period;
}
inline f64 bond_ytm(f64 price, f64 face, f64 coupon_rate, f64 years, std::int64_t freq = 2) {
  return detail_bond::solve_yield(price, face, coupon_rate, years, static_cast<f64>(freq), face);
}
inline f64 bond_current_yield(f64 price, f64 face, f64 coupon_rate) {
  if (detail_bond::anynan(price, face, coupon_rate) || !(price > 0.0)) return NaN;
  return face * coupon_rate / price;
}
inline f64 bond_ytm_approx(f64 price, f64 face, f64 coupon_rate, f64 years) {
  if (detail_bond::anynan(price, face, coupon_rate, years) || !(years > 0.0) || !(price + face > 0.0)) return NaN;
  return (face * coupon_rate + (face - price) / years) / (0.5 * (face + price));
}
inline f64 zero_coupon_price(f64 face, f64 ytm, f64 years, std::int64_t freq = 2) {
  using namespace detail_bond;
  const f64 f = static_cast<f64>(freq);
  if (anynan(face, ytm, years) || !(years >= 0.0) || !(f >= 1.0) || !(1.0 + ytm / f > 0.0)) return NaN;
  return face * std::pow(1.0 + ytm / f, -f * years);
}
inline f64 zero_coupon_yield(f64 price, f64 face, f64 years, std::int64_t freq = 2) {
  using namespace detail_bond;
  const f64 f = static_cast<f64>(freq);
  if (anynan(price, face, years) || !(years > 0.0) || !(f >= 1.0) || !(price > 0.0) || !(face > 0.0)) return NaN;
  return f * (std::pow(face / price, 1.0 / (f * years)) - 1.0);
}
inline f64 bond_yield_to_call(f64 price, f64 face, f64 coupon_rate, f64 years_to_call, f64 call_price, std::int64_t freq = 2) {
  return detail_bond::solve_yield(price, face, coupon_rate, years_to_call, static_cast<f64>(freq), call_price);
}
inline f64 bond_yield_to_worst(f64 price, f64 face, f64 coupon_rate, f64 years_to_maturity, f64 years_to_call, f64 call_price, std::int64_t freq = 2) {
  const f64 a = bond_ytm(price, face, coupon_rate, years_to_maturity, freq), b = bond_yield_to_call(price, face, coupon_rate, years_to_call, call_price, freq);
  if (a != a || b != b) return NaN;
  return std::min(a, b);
}
// Time/amount schedule: rows of (time in years, cash flow)
inline Matrix bond_cashflows(f64 face, f64 coupon_rate, f64 years, std::int64_t freq = 2) {
  using namespace detail_bond;
  Sched s;
  const f64 f = static_cast<f64>(freq);
  if (anynan(face, coupon_rate) || !make_sched(years, f, s) || s.n > 100000) return Matrix{};
  Matrix m(s.n, 2, 0.0);
  for (std::int64_t k = 0; k < s.n; ++k) {
    m(k, 0) = (s.w + static_cast<f64>(k)) / f;
    m(k, 1) = face * coupon_rate / f + (k == s.n - 1 ? face : 0.0);
  }
  return m;
}

// ---------------------------------------------------------------------------------------------------------------
// Duration, convexity, DV01
// ---------------------------------------------------------------------------------------------------------------
namespace detail_bond {
struct Moments {
  f64 p = NaN, d1 = NaN, d2 = NaN;  // price, sum t_k PV_k, sum t_k(t_k + 1/f) PV_k
};
inline Moments moments(f64 face, f64 cr, f64 y, f64 years, f64 freq) {
  Sched s;
  Moments m;
  if (anynan(face, cr, y) || !make_sched(years, freq, s)) return m;
  const f64 base = 1.0 + y / freq;
  if (!(base > 0.0)) return m;
  const f64 v = 1.0 / base, c = face * cr / freq;
  f64 disc = std::pow(v, s.w), p = 0.0, a = 0.0, b = 0.0;
  for (std::int64_t k = 1; k <= s.n; ++k) {
    const f64 tau = s.w + static_cast<f64>(k - 1);  // in periods
    const f64 cf = c + (k == s.n ? face : 0.0);
    const f64 pv = cf * disc;
    p += pv;
    a += pv * tau / freq;
    b += pv * tau * (tau + 1.0) / (freq * freq);
    disc *= v;
  }
  m.p = p; m.d1 = a; m.d2 = b;
  return m;
}
}  // namespace detail_bond
inline f64 bond_macaulay_duration(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  const auto m = detail_bond::moments(face, coupon_rate, ytm, years, static_cast<f64>(freq));
  return m.d1 / m.p;
}
inline f64 bond_modified_duration(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  const f64 f = static_cast<f64>(freq);
  return bond_macaulay_duration(face, coupon_rate, ytm, years, freq) / (1.0 + ytm / f);
}
inline f64 bond_convexity(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  const f64 f = static_cast<f64>(freq);
  const auto m = detail_bond::moments(face, coupon_rate, ytm, years, f);
  const f64 base = 1.0 + ytm / f;
  return m.d2 / (m.p * base * base);
}
inline f64 bond_dv01(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2) {
  const f64 f = static_cast<f64>(freq);
  const auto m = detail_bond::moments(face, coupon_rate, ytm, years, f);
  return m.d1 / (1.0 + ytm / f) * 1e-4;  // modified duration * dirty price * 1bp
}
inline f64 bond_effective_duration(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2, f64 dy = 0.0001) {
  if (!(dy > 0.0)) return NaN;
  const f64 f = static_cast<f64>(freq);
  const f64 p0 = detail_bond::dirty_price(face, coupon_rate, ytm, years, f, face);
  const f64 pu = detail_bond::dirty_price(face, coupon_rate, ytm + dy, years, f, face), pd = detail_bond::dirty_price(face, coupon_rate, ytm - dy, years, f, face);
  return (pd - pu) / (2.0 * p0 * dy);
}
inline f64 bond_effective_convexity(f64 face, f64 coupon_rate, f64 ytm, f64 years, std::int64_t freq = 2, f64 dy = 0.0001) {
  if (!(dy > 0.0)) return NaN;
  const f64 f = static_cast<f64>(freq);
  const f64 p0 = detail_bond::dirty_price(face, coupon_rate, ytm, years, f, face);
  const f64 pu = detail_bond::dirty_price(face, coupon_rate, ytm + dy, years, f, face), pd = detail_bond::dirty_price(face, coupon_rate, ytm - dy, years, f, face);
  return (pu + pd - 2.0 * p0) / (p0 * dy * dy);
}
inline f64 bond_price_change_pct(f64 modified_duration, f64 convexity, f64 dy) {
  return -modified_duration * dy + 0.5 * convexity * dy * dy;
}
inline f64 bond_price_change_approx(f64 price, f64 modified_duration, f64 convexity, f64 dy) {
  return price * bond_price_change_pct(modified_duration, convexity, dy);
}

// Generic cash-flow versions: times in years, yield compounded `freq` times a year (1 = annual)
namespace detail_bond {
inline Moments cf_moments(std::span<const double> t, std::span<const double> cf, f64 y, f64 freq) {
  Moments m;
  if (t.empty() || t.size() != cf.size() || anynan(y, freq) || !(freq >= 1.0)) return m;
  const f64 base = 1.0 + y / freq;
  if (!(base > 0.0)) return m;
  f64 p = 0.0, a = 0.0, b = 0.0;
  for (std::size_t i = 0; i < t.size(); ++i) {
    if (!(t[i] >= 0.0) || cf[i] != cf[i]) return Moments{};
    const f64 pv = cf[i] * std::pow(base, -freq * t[i]);
    p += pv;
    a += pv * t[i];
    b += pv * t[i] * (t[i] + 1.0 / freq);
  }
  m.p = p; m.d1 = a; m.d2 = b;
  return m;
}
}  // namespace detail_bond
inline f64 cashflow_price(std::span<const double> times, std::span<const double> cashflows, f64 ytm, std::int64_t freq = 1) {
  return detail_bond::cf_moments(times, cashflows, ytm, static_cast<f64>(freq)).p;
}
inline f64 cashflow_macaulay_duration(std::span<const double> times, std::span<const double> cashflows, f64 ytm, std::int64_t freq = 1) {
  const auto m = detail_bond::cf_moments(times, cashflows, ytm, static_cast<f64>(freq));
  return m.d1 / m.p;
}
inline f64 cashflow_modified_duration(std::span<const double> times, std::span<const double> cashflows, f64 ytm, std::int64_t freq = 1) {
  return cashflow_macaulay_duration(times, cashflows, ytm, freq) / (1.0 + ytm / static_cast<f64>(freq));
}
inline f64 cashflow_convexity(std::span<const double> times, std::span<const double> cashflows, f64 ytm, std::int64_t freq = 1) {
  const f64 b = 1.0 + ytm / static_cast<f64>(freq);
  const auto m = detail_bond::cf_moments(times, cashflows, ytm, static_cast<f64>(freq));
  return m.d2 / (m.p * b * b);
}

// ---------------------------------------------------------------------------------------------------------------
// Zero-curve pricing, z-spread, key-rate durations
// ---------------------------------------------------------------------------------------------------------------
inline f64 cashflow_price_zero_curve(std::span<const double> cf_times, std::span<const double> cashflows, std::span<const double> zero_times, std::span<const double> zero_rates, f64 spread = 0.0) {
  if (spread != spread) return NaN;
  return detail_bond::curve_pv(cf_times, cashflows, zero_times, zero_rates, spread);
}
inline f64 bond_z_spread(f64 price, std::span<const double> cf_times, std::span<const double> cashflows, std::span<const double> zero_times, std::span<const double> zero_rates) {
  if (price != price || !(price > 0.0)) return NaN;
  auto g = [&](f64 s) { return detail_bond::curve_pv(cf_times, cashflows, zero_times, zero_rates, s) - price; };
  f64 lo = -0.5, hi = 0.5;
  f64 glo = g(lo), ghi = g(hi);
  if (glo != glo || ghi != ghi) return NaN;
  for (int i = 0; i < 6 && glo * ghi > 0.0; ++i) {
    lo *= 2.0; hi *= 2.0;
    glo = g(lo); ghi = g(hi);
  }
  if (glo * ghi > 0.0) return NaN;
  return brent_root(g, lo, hi, 1e-15, 300);
}
inline f64 key_rate_duration(std::span<const double> cf_times, std::span<const double> cashflows, std::span<const double> key_times, std::span<const double> key_rates, std::int64_t key_index, f64 bump = 0.0001) {
  const std::int64_t n = static_cast<std::int64_t>(key_times.size());
  if (key_index < 0 || key_index >= n || key_rates.size() != key_times.size() || !(bump > 0.0)) return NaN;
  Vec up(key_rates.begin(), key_rates.end()), dn(key_rates.begin(), key_rates.end());
  up[static_cast<std::size_t>(key_index)] += bump;
  dn[static_cast<std::size_t>(key_index)] -= bump;
  const f64 p0 = detail_bond::curve_pv(cf_times, cashflows, key_times, key_rates, 0.0);
  const f64 pu = detail_bond::curve_pv(cf_times, cashflows, key_times, up, 0.0), pd = detail_bond::curve_pv(cf_times, cashflows, key_times, dn, 0.0);
  return (pd - pu) / (2.0 * p0 * bump);
}
inline Vec key_rate_durations(std::span<const double> cf_times, std::span<const double> cashflows, std::span<const double> key_times, std::span<const double> key_rates, f64 bump = 0.0001) {
  if (key_times.empty() || key_rates.size() != key_times.size()) return {};
  Vec o(key_times.size());
  for (std::size_t i = 0; i < o.size(); ++i) o[i] = key_rate_duration(cf_times, cashflows, key_times, key_rates, static_cast<std::int64_t>(i), bump);
  return o;
}

// ---------------------------------------------------------------------------------------------------------------
// Money-market and T-bill quotations
// ---------------------------------------------------------------------------------------------------------------
inline f64 discount_yield(f64 price, f64 face, f64 days) {
  if (detail_bond::anynan(price, face, days) || !(days > 0.0) || !(face > 0.0)) return NaN;
  return (face - price) / face * 360.0 / days;
}
inline f64 tbill_price(f64 discount_yield, f64 face, f64 days) {
  if (detail_bond::anynan(discount_yield, face, days) || !(days >= 0.0)) return NaN;
  return face * (1.0 - discount_yield * days / 360.0);
}
inline f64 money_market_yield(f64 price, f64 face, f64 days) {
  if (detail_bond::anynan(price, face, days) || !(days > 0.0) || !(price > 0.0)) return NaN;
  return (face - price) / price * 360.0 / days;
}
inline f64 bond_equivalent_yield(f64 price, f64 face, f64 days) {
  using namespace detail_bond;
  if (anynan(price, face, days) || !(days > 0.0) || !(price > 0.0) || !(face > 0.0) || days > 366.0) return NaN;
  if (days <= 182.0) return (face - price) / price * 365.0 / days;
  const f64 a = days / 730.0 - 0.25, b = days / 365.0, c = (price - face) / price;
  return (-b + std::sqrt(b * b - 4.0 * a * c)) / (2.0 * a);
}
inline f64 bill_effective_annual_yield(f64 price, f64 face, f64 days) {
  if (detail_bond::anynan(price, face, days) || !(days > 0.0) || !(price > 0.0) || !(face > 0.0)) return NaN;
  return std::pow(face / price, 365.0 / days) - 1.0;
}
inline f64 mmy_to_bey(f64 money_market_yield) { return money_market_yield * 365.0 / 360.0; }
inline f64 bey_to_mmy(f64 bond_equivalent_yield) { return bond_equivalent_yield * 360.0 / 365.0; }

// ---------------------------------------------------------------------------------------------------------------
// Floating-rate notes, immunisation, bootstrapping from bond prices
// ---------------------------------------------------------------------------------------------------------------
inline f64 frn_price(f64 face, f64 index_rate, f64 quoted_margin, f64 discount_margin, f64 years, std::int64_t freq = 2) {
  using namespace detail_bond;
  const f64 f = static_cast<f64>(freq);
  if (anynan(face, index_rate, quoted_margin, discount_margin, years) || !(years > 0.0) || !(f >= 1.0)) return NaN;
  const f64 pf = years * f, nr = std::round(pf);
  if (std::fabs(pf - nr) > 1e-9 || nr < 1.0 || nr > 1e6) return NaN;
  const f64 d = (index_rate + discount_margin) / f;
  if (!(1.0 + d > 0.0)) return NaN;
  const f64 c = face * (index_rate + quoted_margin) / f, v = 1.0 / (1.0 + d);
  f64 disc = 1.0, pv = 0.0;
  const std::int64_t n = static_cast<std::int64_t>(nr);
  for (std::int64_t k = 1; k <= n; ++k) {
    disc *= v;
    pv += c * disc;
  }
  return pv + face * disc;
}
inline f64 frn_discount_margin(f64 price, f64 face, f64 index_rate, f64 quoted_margin, f64 years, std::int64_t freq = 2) {
  if (price != price || !(price > 0.0)) return NaN;
  const f64 f = static_cast<f64>(freq);
  auto g = [&](f64 dm) { return frn_price(face, index_rate, quoted_margin, dm, years, freq) - price; };
  f64 lo = -(index_rate + 0.999 * f), hi = 1.0;
  const f64 glo = g(lo);
  f64 ghi = g(hi);
  if (glo != glo || glo < 0.0) return NaN;
  while (ghi > 0.0 && hi < 1e4) {
    hi *= 4.0;
    ghi = g(hi);
  }
  if (ghi != ghi || ghi > 0.0) return NaN;
  return brent_root(g, lo, hi, 1e-15, 300);
}
inline f64 immunization_weights(f64 liability_duration, f64 duration1, f64 duration2) {
  if (detail_bond::anynan(liability_duration, duration1, duration2) || duration1 == duration2) return NaN;
  return (liability_duration - duration2) / (duration1 - duration2);
}
inline f64 duration_gap(f64 asset_duration, f64 liability_duration, f64 assets, f64 liabilities) {
  if (detail_bond::anynan(asset_duration, liability_duration, assets, liabilities) || !(assets > 0.0)) return NaN;
  return asset_duration - liabilities / assets * liability_duration;
}
inline f64 portfolio_duration(std::span<const double> weights, std::span<const double> durations) {
  if (weights.empty() || weights.size() != durations.size()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < weights.size(); ++i) s += weights[i] * durations[i];
  return s;
}
// discount factors bootstrapped from coupon-bond prices per 100 face; bond k matures at (k+1)/freq years and pays coupon_rates[k]/freq * 100 per period
inline Vec bond_bootstrap_discount_factors(std::span<const double> prices, std::span<const double> coupon_rates, std::int64_t freq = 1) {
  const std::size_t n = prices.size();
  if (n == 0 || coupon_rates.size() != n || freq < 1) return {};
  const f64 f = static_cast<f64>(freq);
  Vec d(n, NaN);
  f64 sum = 0.0;
  for (std::size_t k = 0; k < n; ++k) {
    const f64 c = 100.0 * coupon_rates[k] / f;
    const f64 dk = (prices[k] - c * sum) / (100.0 + c);
    if (dk != dk) return Vec(n, NaN);
    d[k] = dk;
    sum += dk;
  }
  return d;
}
inline Vec spot_rates_from_bond_prices(std::span<const double> prices, std::span<const double> coupon_rates, std::int64_t freq = 1, f64 m = 0.0) {
  Vec d = bond_bootstrap_discount_factors(prices, coupon_rates, freq);
  for (std::size_t k = 0; k < d.size(); ++k) d[k] = zero_rate_from_discount_factor(d[k], static_cast<f64>(k + 1) / static_cast<f64>(freq), m);
  return d;
}
inline Vec forward_rates_from_bond_prices(std::span<const double> prices, std::span<const double> coupon_rates, std::int64_t freq = 1, f64 m = 0.0) {
  Vec d = bond_bootstrap_discount_factors(prices, coupon_rates, freq);
  Vec t(d.size());
  for (std::size_t k = 0; k < t.size(); ++k) t[k] = static_cast<f64>(k + 1) / static_cast<f64>(freq);
  return forward_rates_from_discount_factors(t, d, m);
}

}  // namespace scrub::math::fin
