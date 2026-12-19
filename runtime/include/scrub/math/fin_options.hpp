// Scrub math: option pricing, Greeks and implied volatility (finance/options).
// Conventions (every function states them again in its catalog description)
//   * Arguments follow (spot, strike, t, r, sigma, q = 0, is_call = true): t is the time to expiry in YEARS, r the continuously
//     compounded risk-free rate, q the continuous dividend yield (or foreign rate), sigma the annual lognormal volatility
//     (0.2 = 20 %). Prices are per unit of the underlying.
//   * vega is per 1.00 of volatility (divide by 100 for "per volatility point"); rho and the dividend rho are per 1.00 of rate
//     (divide by 100 for per 1 %); theta is per YEAR of calendar time, d(price)/d(t_calendar) = -d(price)/d(t_expiry), usually
//     negative (bs_theta_per_day divides by 365); charm = d(delta)/d(t_calendar), color = d(gamma)/d(t_calendar).
//   * Degenerate inputs (t = 0 or sigma = 0): the price is the intrinsic value of the discounted forward, max(S e^{-qt} - K e^{-rt}, 0)
//     for a call; delta is the step function (half of e^{-qt} exactly at the money forward); theta, rho and the dividend rho are the
//     sigma -> 0 limits of the derivatives (non-zero only when the option is in the money); every other Greek is 0.
//   * NaN for invalid input: non-finite values, spot <= 0, strike <= 0, t < 0, sigma < 0. Implied volatilities are NaN when the
//     price violates the no-arbitrage bounds (no solution).
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "dist_continuous.hpp"
#include "dist_multivariate.hpp"
#include "numerical_integrate.hpp"
#include "numerical_roots.hpp"

namespace scrub::math::fin {

namespace detail_opt {
constexpr f64 kInvSqrt2Pi = 0.39894228040143267794;
inline bool isf(f64 x) { return std::isfinite(x); }
inline f64 N(f64 x) { return dist::normcdf(x); }
inline f64 npdf(f64 x) { return kInvSqrt2Pi * std::exp(-0.5 * x * x); }
inline f64 payoff(f64 s, f64 k, bool call) { return call ? std::max(s - k, 0.0) : std::max(k - s, 0.0); }

struct Core {
  bool ok = false, degen = true;
  f64 s = NaN, k = NaN, t = NaN, r = NaN, v = NaN, q = NaN;
  f64 sq = 0.0, dfr = 1.0, dfq = 1.0, d1 = NaN, d2 = NaN;
  f64 fwd() const { return s * dfq; }   // spot discounted at the dividend yield
  f64 kd() const { return k * dfr; }    // discounted strike
  bool itm(bool call) const { return call ? fwd() > kd() : fwd() < kd(); }
  bool atm() const { return fwd() == kd(); }
};
inline Core make(f64 s, f64 k, f64 t, f64 r, f64 v, f64 q) {
  Core c;
  c.s = s; c.k = k; c.t = t; c.r = r; c.v = v; c.q = q;
  c.ok = isf(s) && isf(k) && isf(t) && isf(r) && isf(v) && isf(q) && s > 0.0 && k > 0.0 && t >= 0.0 && v >= 0.0;
  if (!c.ok) return c;
  c.dfr = std::exp(-r * t);
  c.dfq = std::exp(-q * t);
  c.degen = !(t > 0.0 && v > 0.0);
  if (!c.degen) {
    c.sq = std::sqrt(t);
    const f64 sv = v * c.sq;
    c.d1 = (std::log(s / k) + (r - q + 0.5 * v * v) * t) / sv;
    c.d2 = c.d1 - sv;
  }
  return c;
}
inline f64 price_core(const Core& c, bool call) {
  if (!c.ok) return NaN;
  if (c.degen) return call ? std::max(c.fwd() - c.kd(), 0.0) : std::max(c.kd() - c.fwd(), 0.0);
  if (call) return c.fwd() * N(c.d1) - c.kd() * N(c.d2);
  return c.kd() * N(-c.d2) - c.fwd() * N(-c.d1);
}
// weight of the in-the-money branch for degenerate derivatives: 1 in the money, 0.5 at the money, 0 out of the money
inline f64 step(const Core& c, bool call) { return c.itm(call) ? 1.0 : (c.atm() ? 0.5 : 0.0); }
}  // namespace detail_opt

// ---------------------------------------------------------------------------------------------------------------
// Black-Scholes-Merton
// ---------------------------------------------------------------------------------------------------------------
inline f64 bs_d1(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  const auto c = detail_opt::make(spot, strike, t, r, sigma, q);
  return c.ok ? c.d1 : NaN;
}
inline f64 bs_d2(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  const auto c = detail_opt::make(spot, strike, t, r, sigma, q);
  return c.ok ? c.d2 : NaN;
}
inline f64 bs_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  return detail_opt::price_core(detail_opt::make(spot, strike, t, r, sigma, q), is_call);
}
inline f64 bs_call(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) { return bs_price(spot, strike, t, r, sigma, q, true); }
inline f64 bs_put(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) { return bs_price(spot, strike, t, r, sigma, q, false); }

inline f64 bs_delta(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return (is_call ? c.dfq : -c.dfq) * step(c, is_call);
  return is_call ? c.dfq * N(c.d1) : -c.dfq * N(-c.d1);
}
inline f64 bs_gamma(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  return c.dfq * npdf(c.d1) / (c.s * c.v * c.sq);
}
inline f64 bs_vega(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  return c.fwd() * npdf(c.d1) * c.sq;
}
inline f64 bs_theta(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) {
    const f64 lim = is_call ? q * c.fwd() - r * c.kd() : -q * c.fwd() + r * c.kd();
    return lim * step(c, is_call);
  }
  const f64 decay = -c.fwd() * npdf(c.d1) * c.v / (2.0 * c.sq);
  if (is_call) return decay - r * c.kd() * N(c.d2) + q * c.fwd() * N(c.d1);
  return decay + r * c.kd() * N(-c.d2) - q * c.fwd() * N(-c.d1);
}
inline f64 bs_theta_per_day(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  return bs_theta(spot, strike, t, r, sigma, q, is_call) / 365.0;
}
inline f64 bs_rho(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return (is_call ? 1.0 : -1.0) * c.k * t * c.dfr * step(c, is_call);
  return is_call ? c.k * t * c.dfr * N(c.d2) : -c.k * t * c.dfr * N(-c.d2);
}
inline f64 bs_dividend_rho(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return (is_call ? -1.0 : 1.0) * t * c.fwd() * step(c, is_call);
  return is_call ? -t * c.fwd() * N(c.d1) : t * c.fwd() * N(-c.d1);
}
inline f64 bs_vanna(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  return -c.dfq * npdf(c.d1) * c.d2 / c.v;
}
inline f64 bs_volga(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  return c.fwd() * npdf(c.d1) * c.sq * c.d1 * c.d2 / c.v;
}
inline f64 bs_charm(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  const f64 b = r - q, sv = c.v * c.sq;
  const f64 x = (2.0 * b * t - c.d2 * sv) / (2.0 * t * sv);
  const f64 core = -c.dfq * npdf(c.d1) * x;
  return is_call ? q * c.dfq * N(c.d1) + core : -q * c.dfq * N(-c.d1) + core;
}
inline f64 bs_speed(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  const f64 g = c.dfq * npdf(c.d1) / (c.s * c.v * c.sq);
  return -g / c.s * (c.d1 / (c.v * c.sq) + 1.0);
}
inline f64 bs_zomma(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  const f64 g = c.dfq * npdf(c.d1) / (c.s * c.v * c.sq);
  return g * (c.d1 * c.d2 - 1.0) / c.v;
}
inline f64 bs_color(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  const f64 b = r - q, sv = c.v * c.sq;
  const f64 g = c.dfq * npdf(c.d1) / (c.s * sv);
  const f64 x = (2.0 * b * t - c.d2 * sv) / (2.0 * t * sv);
  return g * (q + 1.0 / (2.0 * t) + c.d1 * x);
}
inline f64 bs_ultima(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  const f64 vega = c.fwd() * npdf(c.d1) * c.sq;
  return -vega / (c.v * c.v) * (c.d1 * c.d2 * (1.0 - c.d1 * c.d2) + c.d1 * c.d1 + c.d2 * c.d2);
}
inline f64 bs_dual_delta(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return (is_call ? -c.dfr : c.dfr) * step(c, is_call);
  return is_call ? -c.dfr * N(c.d2) : c.dfr * N(-c.d2);
}
inline f64 bs_dual_gamma(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return 0.0;
  return c.dfr * npdf(c.d2) / (c.k * c.v * c.sq);
}
inline std::tuple<f64, f64, f64, f64, f64, f64> bs_greeks(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  return {bs_price(spot, strike, t, r, sigma, q, is_call), bs_delta(spot, strike, t, r, sigma, q, is_call), bs_gamma(spot, strike, t, r, sigma, q),
          bs_vega(spot, strike, t, r, sigma, q), bs_theta(spot, strike, t, r, sigma, q, is_call), bs_rho(spot, strike, t, r, sigma, q, is_call)};
}

// ---------------------------------------------------------------------------------------------------------------
// Implied volatility
// ---------------------------------------------------------------------------------------------------------------
inline f64 bs_implied_vol(f64 price, f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, 0.2, q);
  if (!c.ok || !isf(price) || !(t > 0.0)) return NaN;
  const f64 fw = c.fwd(), kd = c.kd();
  const f64 lo = is_call ? std::max(fw - kd, 0.0) : std::max(kd - fw, 0.0);
  const f64 hi = is_call ? fw : kd;
  if (!(price > lo) || !(price < hi)) return NaN;
  auto g = [&](f64 v) { return price_core(make(spot, strike, t, r, v, q), is_call) - price; };
  f64 a = 1e-12, b = 4.0;
  if (!(g(a) < 0.0)) return NaN;
  while (g(b) < 0.0) {
    b *= 2.0;
    if (b > 1e4) return NaN;
  }
  return brent_root(g, a, b, 1e-15, 300);
}
inline Vec bs_implied_vol_series(std::span<const double> prices, std::span<const double> strikes, f64 spot, f64 t, f64 r, f64 q = 0.0, bool is_call = true) {
  if (prices.size() != strikes.size()) return {};
  Vec o(prices.size());
  for (std::size_t i = 0; i < o.size(); ++i) o[i] = bs_implied_vol(prices[i], spot, strikes[i], t, r, q, is_call);
  return o;
}
inline f64 iv_brenner_subrahmanyam(f64 price, f64 spot, f64 t) {
  if (!detail_opt::isf(price) || !detail_opt::isf(spot) || !detail_opt::isf(t) || !(spot > 0.0) || !(t > 0.0) || price < 0.0) return NaN;
  return std::sqrt(2.0 * 3.14159265358979323846 / t) * price / spot;
}
inline f64 iv_corrado_miller(f64 price, f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, 0.2, q);
  if (!c.ok || !isf(price) || !(t > 0.0) || price < 0.0) return NaN;
  const f64 s = c.fwd(), x = c.kd();
  const f64 call = is_call ? price : price + s - x;  // put-call parity
  const f64 m = call - 0.5 * (s - x);
  const f64 rad = m * m - (s - x) * (s - x) / 3.14159265358979323846;
  if (!(rad >= 0.0)) return NaN;
  return std::sqrt(2.0 * 3.14159265358979323846) / (s + x) * (m + std::sqrt(rad)) / c.sq;
}

// ---------------------------------------------------------------------------------------------------------------
// Black-76 (options on forwards / futures), Bachelier (normal model), Garman-Kohlhagen (FX)
// ---------------------------------------------------------------------------------------------------------------
inline f64 black76_price(f64 forward, f64 strike, f64 t, f64 r, f64 sigma, bool is_call = true) { return bs_price(forward, strike, t, r, sigma, r, is_call); }
inline f64 black76_delta(f64 forward, f64 strike, f64 t, f64 r, f64 sigma, bool is_call = true) { return bs_delta(forward, strike, t, r, sigma, r, is_call); }
inline f64 black76_gamma(f64 forward, f64 strike, f64 t, f64 r, f64 sigma) { return bs_gamma(forward, strike, t, r, sigma, r); }
inline f64 black76_vega(f64 forward, f64 strike, f64 t, f64 r, f64 sigma) { return bs_vega(forward, strike, t, r, sigma, r); }
inline f64 black76_theta(f64 forward, f64 strike, f64 t, f64 r, f64 sigma, bool is_call = true) { return bs_theta(forward, strike, t, r, sigma, r, is_call); }
inline f64 black76_rho(f64 forward, f64 strike, f64 t, f64 r, f64 sigma, bool is_call = true) {
  const f64 p = black76_price(forward, strike, t, r, sigma, is_call);
  return -t * p;
}
inline f64 black76_implied_vol(f64 price, f64 forward, f64 strike, f64 t, f64 r, bool is_call = true) { return bs_implied_vol(price, forward, strike, t, r, r, is_call); }

namespace detail_opt {
inline bool bach_ok(f64 f, f64 k, f64 t, f64 s, f64 r) { return isf(f) && isf(k) && isf(t) && isf(s) && isf(r) && t >= 0.0 && s >= 0.0; }
}
inline f64 bachelier_price(f64 forward, f64 strike, f64 t, f64 sigma, f64 r = 0.0, bool is_call = true) {
  using namespace detail_opt;
  if (!bach_ok(forward, strike, t, sigma, r)) return NaN;
  const f64 df = std::exp(-r * t);
  if (!(t > 0.0 && sigma > 0.0)) return df * (is_call ? std::max(forward - strike, 0.0) : std::max(strike - forward, 0.0));
  const f64 sv = sigma * std::sqrt(t), d = (forward - strike) / sv;
  if (is_call) return df * ((forward - strike) * N(d) + sv * npdf(d));
  return df * ((strike - forward) * N(-d) + sv * npdf(d));
}
inline f64 bachelier_delta(f64 forward, f64 strike, f64 t, f64 sigma, f64 r = 0.0, bool is_call = true) {
  using namespace detail_opt;
  if (!bach_ok(forward, strike, t, sigma, r)) return NaN;
  const f64 df = std::exp(-r * t);
  if (!(t > 0.0 && sigma > 0.0)) {
    const f64 w = forward > strike ? 1.0 : (forward == strike ? 0.5 : 0.0);
    const f64 wp = forward < strike ? 1.0 : (forward == strike ? 0.5 : 0.0);
    return is_call ? df * w : -df * wp;
  }
  const f64 d = (forward - strike) / (sigma * std::sqrt(t));
  return is_call ? df * N(d) : -df * N(-d);
}
inline f64 bachelier_gamma(f64 forward, f64 strike, f64 t, f64 sigma, f64 r = 0.0) {
  using namespace detail_opt;
  if (!bach_ok(forward, strike, t, sigma, r)) return NaN;
  if (!(t > 0.0 && sigma > 0.0)) return 0.0;
  const f64 sv = sigma * std::sqrt(t);
  return std::exp(-r * t) * npdf((forward - strike) / sv) / sv;
}
inline f64 bachelier_vega(f64 forward, f64 strike, f64 t, f64 sigma, f64 r = 0.0) {
  using namespace detail_opt;
  if (!bach_ok(forward, strike, t, sigma, r)) return NaN;
  if (!(t > 0.0 && sigma > 0.0)) return 0.0;
  return std::exp(-r * t) * std::sqrt(t) * npdf((forward - strike) / (sigma * std::sqrt(t)));
}
inline f64 bachelier_implied_vol(f64 price, f64 forward, f64 strike, f64 t, f64 r = 0.0, bool is_call = true) {
  using namespace detail_opt;
  if (!bach_ok(forward, strike, t, 0.0, r) || !isf(price) || !(t > 0.0)) return NaN;
  const f64 df = std::exp(-r * t);
  const f64 lo = df * (is_call ? std::max(forward - strike, 0.0) : std::max(strike - forward, 0.0));
  if (!(price > lo)) return NaN;
  const f64 scale = std::fabs(forward) + std::fabs(strike) + 1e-4;
  auto g = [&](f64 v) { return bachelier_price(forward, strike, t, v, r, is_call) - price; };
  f64 a = 1e-14 * scale;
  if (!(g(a) < 0.0)) return NaN;
  f64 b = std::max(4.0 * price / (df * std::sqrt(t)), 1e-6 * scale);
  int it = 0;
  while (g(b) < 0.0) {
    b *= 2.0;
    if (++it > 200) return NaN;
  }
  return brent_root(g, a, b, 1e-16 * scale, 300);
}
inline f64 gk_price(f64 spot, f64 strike, f64 t, f64 r_domestic, f64 r_foreign, f64 sigma, bool is_call = true) { return bs_price(spot, strike, t, r_domestic, sigma, r_foreign, is_call); }
inline f64 gk_delta(f64 spot, f64 strike, f64 t, f64 r_domestic, f64 r_foreign, f64 sigma, bool is_call = true) { return bs_delta(spot, strike, t, r_domestic, sigma, r_foreign, is_call); }
inline f64 forward_price(f64 spot, f64 t, f64 r, f64 q = 0.0) {
  if (!detail_opt::isf(spot) || !detail_opt::isf(t) || !detail_opt::isf(r) || !detail_opt::isf(q) || !(spot > 0.0) || t < 0.0) return NaN;
  return spot * std::exp((r - q) * t);
}

// ---------------------------------------------------------------------------------------------------------------
// Lattices: Cox-Ross-Rubinstein, Jarrow-Rudd, Leisen-Reimer and a trinomial tree
// ---------------------------------------------------------------------------------------------------------------
namespace detail_opt {
// generic recombining binomial lattice; node (i, j) (j ups after i steps) has price spot u^j d^(i-j)
inline f64 binom_tree(f64 spot, f64 strike, f64 u, f64 d, f64 p, f64 disc, std::int64_t n, bool call, bool american) {
  Vec pu(static_cast<std::size_t>(n) + 1), pd(static_cast<std::size_t>(n) + 1), v(static_cast<std::size_t>(n) + 1);
  for (std::int64_t j = 0; j <= n; ++j) {
    pu[static_cast<std::size_t>(j)] = std::pow(u, static_cast<f64>(j));
    pd[static_cast<std::size_t>(j)] = std::pow(d, static_cast<f64>(j));
  }
  for (std::int64_t j = 0; j <= n; ++j) v[static_cast<std::size_t>(j)] = payoff(spot * pu[static_cast<std::size_t>(j)] * pd[static_cast<std::size_t>(n - j)], strike, call);
  for (std::int64_t i = n - 1; i >= 0; --i) {
    for (std::int64_t j = 0; j <= i; ++j) {
      const auto jj = static_cast<std::size_t>(j);
      f64 x = disc * (p * v[jj + 1] + (1.0 - p) * v[jj]);
      if (american) x = std::max(x, payoff(spot * pu[jj] * pd[static_cast<std::size_t>(i - j)], strike, call));
      v[jj] = x;
    }
  }
  return v[0];
}
inline f64 pp_inv(f64 z, f64 n) {  // Peizer-Pratt inversion (method 2) used by Leisen-Reimer
  const f64 a = z / (n + 1.0 / 3.0 + 0.1 / (n + 1.0));
  const f64 s = 0.5 * std::sqrt(1.0 - std::exp(-a * a * (n + 1.0 / 6.0)));
  return z >= 0.0 ? 0.5 + s : 0.5 - s;
}
}  // namespace detail_opt

inline f64 crr_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, std::int64_t steps = 200, bool is_call = true, bool american = false) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || steps < 1 || steps > 10000) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const f64 dt = t / static_cast<f64>(steps), u = std::exp(sigma * std::sqrt(dt)), d = 1.0 / u;
  const f64 p = (std::exp((r - q) * dt) - d) / (u - d);
  if (!(p >= 0.0 && p <= 1.0)) return NaN;
  return binom_tree(spot, strike, u, d, p, std::exp(-r * dt), steps, is_call, american);
}
inline f64 jarrow_rudd_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, std::int64_t steps = 200, bool is_call = true, bool american = false) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || steps < 1 || steps > 10000) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const f64 dt = t / static_cast<f64>(steps), drift = (r - q - 0.5 * sigma * sigma) * dt, sd = sigma * std::sqrt(dt);
  return binom_tree(spot, strike, std::exp(drift + sd), std::exp(drift - sd), 0.5, std::exp(-r * dt), steps, is_call, american);
}
inline f64 leisen_reimer_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, std::int64_t steps = 201, bool is_call = true, bool american = false) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || steps < 1 || steps > 9999) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const std::int64_t n = (steps % 2 == 0) ? steps + 1 : steps;  // odd number of steps
  const f64 dt = t / static_cast<f64>(n), a = std::exp((r - q) * dt);
  const f64 p = pp_inv(c.d2, static_cast<f64>(n)), pp = pp_inv(c.d1, static_cast<f64>(n));
  const f64 u = a * pp / p, d = (a - p * u) / (1.0 - p);
  if (!(p > 0.0 && p < 1.0 && u > d && d > 0.0)) return NaN;
  return binom_tree(spot, strike, u, d, p, std::exp(-r * dt), n, is_call, american);
}
inline f64 trinomial_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, std::int64_t steps = 100, bool is_call = true, bool american = false) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || steps < 1 || steps > 5000) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const std::int64_t n = steps;
  const f64 dt = t / static_cast<f64>(n), lam = std::sqrt(3.0), u = std::exp(lam * sigma * std::sqrt(dt));
  const f64 nu = (r - q - 0.5 * sigma * sigma) * std::sqrt(dt) / (2.0 * lam * sigma);
  const f64 pu = 0.5 / (lam * lam) + nu, pd = 0.5 / (lam * lam) - nu, pm = 1.0 - 1.0 / (lam * lam);
  if (!(pu >= 0.0 && pd >= 0.0 && pm >= 0.0)) return NaN;
  const f64 disc = std::exp(-r * dt);
  const std::size_t w = static_cast<std::size_t>(2 * n + 1);
  Vec pw(w), v(w), nv(w);
  for (std::size_t m = 0; m < w; ++m) pw[m] = spot * std::pow(u, static_cast<f64>(static_cast<std::int64_t>(m) - n));
  for (std::size_t m = 0; m < w; ++m) v[m] = payoff(pw[m], strike, is_call);
  for (std::int64_t i = n - 1; i >= 0; --i) {
    for (std::int64_t m = n - i; m <= n + i; ++m) {
      const auto mm = static_cast<std::size_t>(m);
      f64 x = disc * (pu * v[mm + 1] + pm * v[mm] + pd * v[mm - 1]);
      if (american) x = std::max(x, payoff(pw[mm], strike, is_call));
      nv[mm] = x;
    }
    for (std::int64_t m = n - i; m <= n + i; ++m) v[static_cast<std::size_t>(m)] = nv[static_cast<std::size_t>(m)];
  }
  return v[static_cast<std::size_t>(n)];
}

// ---------------------------------------------------------------------------------------------------------------
// American approximations: Barone-Adesi-Whaley and Bjerksund-Stensland 2002
// ---------------------------------------------------------------------------------------------------------------
inline f64 barone_adesi_whaley_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const f64 euro = price_core(c, is_call);
  const f64 b = r - q;
  if (is_call && q <= 0.0 && r >= 0.0) return euro;   // no early exercise
  if (!is_call && r <= 0.0 && q >= 0.0) return euro;
  if (!(r > 0.0)) return NaN;
  const f64 v2 = sigma * sigma, M = 2.0 * r / v2, Nn = 2.0 * b / v2, K0 = 1.0 - std::exp(-r * t);
  const f64 disc = std::sqrt((Nn - 1.0) * (Nn - 1.0) + 4.0 * M / K0);
  const f64 q2 = 0.5 * (-(Nn - 1.0) + disc), q1 = 0.5 * (-(Nn - 1.0) - disc);
  const f64 eqt = std::exp((b - r) * t);  // = e^{-qt}
  auto euro_at = [&](f64 s_) { return price_core(make(s_, strike, t, r, sigma, q), is_call); };
  auto d1_at = [&](f64 s_) { return (std::log(s_ / strike) + (b + 0.5 * v2) * t) / (sigma * std::sqrt(t)); };
  if (is_call) {
    auto g = [&](f64 s_) { return s_ - strike - euro_at(s_) - (1.0 - eqt * N(d1_at(s_))) * s_ / q2; };
    f64 hi = strike;
    int it = 0;
    while (g(hi) < 0.0) {
      hi *= 2.0;
      if (++it > 60) return NaN;
    }
    const f64 sc = brent_root(g, strike, hi, 1e-13 * strike, 300);
    if (!(sc == sc)) return NaN;
    if (spot >= sc) return spot - strike;
    const f64 a2 = sc / q2 * (1.0 - eqt * N(d1_at(sc)));
    return euro + a2 * std::pow(spot / sc, q2);
  }
  auto g = [&](f64 s_) { return strike - s_ - euro_at(s_) + (1.0 - eqt * N(-d1_at(s_))) * s_ / q1; };
  const f64 lo = 1e-10 * strike;
  const f64 sc = brent_root(g, lo, strike, 1e-13 * strike, 300);
  if (!(sc == sc)) return NaN;
  if (spot <= sc) return strike - spot;
  const f64 a1 = -sc / q1 * (1.0 - eqt * N(-d1_at(sc)));
  return euro + a1 * std::pow(spot / sc, q1);
}

namespace detail_opt {
// Bjerksund-Stensland building blocks
inline f64 bs_phi(f64 s, f64 t, f64 gam, f64 h, f64 i, f64 r, f64 b, f64 v) {
  const f64 v2 = v * v, lam = (-r + gam * b + 0.5 * gam * (gam - 1.0) * v2);
  const f64 kap = 2.0 * b / v2 + (2.0 * gam - 1.0), st = v * std::sqrt(t);
  const f64 d = -(std::log(s / h) + (b + (gam - 0.5) * v2) * t) / st;
  return std::exp(lam * t) * std::pow(s, gam) * (N(d) - std::pow(i / s, kap) * N(d - 2.0 * std::log(i / s) / st));
}
inline f64 bs_psi(f64 s, f64 t2, f64 gam, f64 h, f64 i2, f64 i1, f64 t1, f64 r, f64 b, f64 v) {
  const f64 v2 = v * v, vt1 = v * std::sqrt(t1), vt2 = v * std::sqrt(t2);
  const f64 bg = b + (gam - 0.5) * v2;
  const f64 e1 = (std::log(s / i1) + bg * t1) / vt1, e2 = (std::log(i2 * i2 / (s * i1)) + bg * t1) / vt1;
  const f64 e3 = (std::log(s / i1) - bg * t1) / vt1, e4 = (std::log(i2 * i2 / (s * i1)) - bg * t1) / vt1;
  const f64 f1 = (std::log(s / h) + bg * t2) / vt2, f2 = (std::log(i2 * i2 / (s * h)) + bg * t2) / vt2;
  const f64 f3 = (std::log(i1 * i1 / (s * h)) + bg * t2) / vt2, f4 = (std::log(s * i1 * i1 / (h * i2 * i2)) + bg * t2) / vt2;
  const f64 rho = std::sqrt(t1 / t2);
  const f64 lam = -r + gam * b + 0.5 * gam * (gam - 1.0) * v2, kap = 2.0 * b / v2 + (2.0 * gam - 1.0);
  return std::exp(lam * t2) * std::pow(s, gam) *
         (dist::bvnormcdf(-e1, -f1, rho) - std::pow(i2 / s, kap) * dist::bvnormcdf(-e2, -f2, rho) - std::pow(i1 / s, kap) * dist::bvnormcdf(-e3, -f3, -rho) +
          std::pow(i1 / i2, kap) * dist::bvnormcdf(-e4, -f4, -rho));
}
inline f64 bs2002_call(f64 s, f64 k, f64 t, f64 r, f64 b, f64 v) {
  if (b >= r) {  // no early exercise: European call
    const f64 st = v * std::sqrt(t), d1 = (std::log(s / k) + (b + 0.5 * v * v) * t) / st;
    return s * std::exp((b - r) * t) * N(d1) - k * std::exp(-r * t) * N(d1 - st);
  }
  const f64 v2 = v * v;
  const f64 beta = (0.5 - b / v2) + std::sqrt((b / v2 - 0.5) * (b / v2 - 0.5) + 2.0 * r / v2);
  if (!(beta > 1.0)) return NaN;
  const f64 binf = beta / (beta - 1.0) * k, b0 = std::max(k, r / (r - b) * k);
  const f64 t1 = 0.5 * (std::sqrt(5.0) - 1.0) * t;
  auto trig = [&](f64 tt) {
    const f64 h = -(b * tt + 2.0 * v * std::sqrt(tt)) * k * k / ((binf - b0) * b0);
    return b0 + (binf - b0) * (1.0 - std::exp(h));
  };
  const f64 i1 = trig(t1), i2 = trig(t);
  if (s >= i2) return s - k;
  const f64 a1 = (i1 - k) * std::pow(i1, -beta), a2 = (i2 - k) * std::pow(i2, -beta);
  return a2 * std::pow(s, beta) - a2 * bs_phi(s, t1, beta, i2, i2, r, b, v) + bs_phi(s, t1, 1.0, i2, i2, r, b, v) - bs_phi(s, t1, 1.0, i1, i2, r, b, v) -
         k * bs_phi(s, t1, 0.0, i2, i2, r, b, v) + k * bs_phi(s, t1, 0.0, i1, i2, r, b, v) + a1 * bs_phi(s, t1, beta, i1, i2, r, b, v) -
         a1 * bs_psi(s, t, beta, i1, i2, i1, t1, r, b, v) + bs_psi(s, t, 1.0, i1, i2, i1, t1, r, b, v) - bs_psi(s, t, 1.0, k, i2, i1, t1, r, b, v) -
         k * bs_psi(s, t, 0.0, i1, i2, i1, t1, r, b, v) + k * bs_psi(s, t, 0.0, k, i2, i1, t1, r, b, v);
}
}  // namespace detail_opt

inline f64 bjerksund_stensland_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (!(sigma > 0.0)) return NaN;
  const f64 b = r - q;
  // put = call with (S, K, r, b) -> (K, S, r - b, -b)  (McDonald-Schroder symmetry)
  const f64 v = is_call ? bs2002_call(spot, strike, t, r, b, sigma) : bs2002_call(strike, spot, t, r - b, -b, sigma);
  return v;
}

// ---------------------------------------------------------------------------------------------------------------
// Put-call parity, forwards, moneyness, bounds, strikes from deltas, smile helpers
// ---------------------------------------------------------------------------------------------------------------
inline f64 put_call_parity_put(f64 call, f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0) {
  using namespace detail_opt;
  if (!isf(call) || !isf(spot) || !isf(strike) || !isf(t) || !isf(r) || !isf(q) || t < 0.0) return NaN;
  return call - spot * std::exp(-q * t) + strike * std::exp(-r * t);
}
inline f64 put_call_parity_call(f64 put, f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0) {
  using namespace detail_opt;
  if (!isf(put) || !isf(spot) || !isf(strike) || !isf(t) || !isf(r) || !isf(q) || t < 0.0) return NaN;
  return put + spot * std::exp(-q * t) - strike * std::exp(-r * t);
}
inline f64 put_call_parity_gap(f64 call, f64 put, f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0) {
  const f64 p = put_call_parity_put(call, spot, strike, t, r, q);
  return p - put;
}
inline f64 implied_forward_from_parity(f64 call, f64 put, f64 strike, f64 t, f64 r) {
  using namespace detail_opt;
  if (!isf(call) || !isf(put) || !isf(strike) || !isf(t) || !isf(r) || t < 0.0) return NaN;
  return strike + std::exp(r * t) * (call - put);
}
inline std::tuple<f64, f64> option_price_bounds(f64 spot, f64 strike, f64 t, f64 r, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, 0.0, q);
  if (!c.ok) return {NaN, NaN};
  if (is_call) return {std::max(c.fwd() - c.kd(), 0.0), c.fwd()};
  return {std::max(c.kd() - c.fwd(), 0.0), c.kd()};
}
inline f64 moneyness(f64 spot, f64 strike) {
  if (!detail_opt::isf(spot) || !detail_opt::isf(strike) || !(spot > 0.0) || !(strike > 0.0)) return NaN;
  return spot / strike;
}
inline f64 log_moneyness(f64 spot, f64 strike, f64 t = 0.0, f64 r = 0.0, f64 q = 0.0) {
  const f64 f = forward_price(spot, t, r, q);
  if (!(f > 0.0) || !detail_opt::isf(strike) || !(strike > 0.0)) return NaN;
  return std::log(f / strike);
}
inline f64 standardized_moneyness(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  if (!(t > 0.0) || !(sigma > 0.0) || !detail_opt::isf(sigma) || !detail_opt::isf(t)) return NaN;
  return log_moneyness(spot, strike, t, r, q) / (sigma * std::sqrt(t));
}
inline f64 atm_dns_strike(f64 forward, f64 sigma, f64 t) {
  using namespace detail_opt;
  if (!isf(forward) || !isf(sigma) || !isf(t) || !(forward > 0.0) || sigma < 0.0 || t < 0.0) return NaN;
  return forward * std::exp(0.5 * sigma * sigma * t);
}
inline f64 strike_from_delta(f64 delta, f64 spot, f64 t, f64 r, f64 sigma, f64 q = 0.0) {
  using namespace detail_opt;
  const auto c = make(spot, 1.0, t, r, sigma, q);
  if (!c.ok || !isf(delta) || !(t > 0.0) || !(sigma > 0.0) || delta == 0.0 || std::fabs(delta) >= c.dfq) return NaN;
  const f64 d1 = delta > 0.0 ? dist::normppf(delta / c.dfq) : -dist::normppf(-delta / c.dfq);
  return spot * std::exp(-d1 * sigma * c.sq + (r - q + 0.5 * sigma * sigma) * t);
}
inline f64 strike_from_forward_delta(f64 delta, f64 forward, f64 t, f64 sigma) {
  using namespace detail_opt;
  if (!isf(delta) || !isf(forward) || !isf(t) || !isf(sigma) || !(forward > 0.0) || !(t > 0.0) || !(sigma > 0.0) || delta == 0.0 || std::fabs(delta) >= 1.0) return NaN;
  const f64 d1 = delta > 0.0 ? dist::normppf(delta) : -dist::normppf(-delta);
  return forward * std::exp(-d1 * sigma * std::sqrt(t) + 0.5 * sigma * sigma * t);
}
inline f64 risk_reversal(f64 call_vol, f64 put_vol) { return call_vol - put_vol; }
inline f64 butterfly_strangle(f64 call_vol, f64 put_vol, f64 atm_vol) { return 0.5 * (call_vol + put_vol) - atm_vol; }
inline std::tuple<f64, f64> vols_from_rr_bf(f64 atm_vol, f64 risk_reversal, f64 butterfly) {
  return {atm_vol + butterfly + 0.5 * risk_reversal, atm_vol + butterfly - 0.5 * risk_reversal};  // (call vol, put vol)
}

// ---------------------------------------------------------------------------------------------------------------
// Digital options
// ---------------------------------------------------------------------------------------------------------------
inline f64 digital_cash_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true, f64 payout = 1.0) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || !isf(payout)) return NaN;
  if (c.degen) return payout * c.dfr * step(c, is_call);
  return payout * c.dfr * (is_call ? N(c.d2) : N(-c.d2));
}
inline f64 digital_asset_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok) return NaN;
  if (c.degen) return c.fwd() * step(c, is_call);
  return c.fwd() * (is_call ? N(c.d1) : N(-c.d1));
}

// ---------------------------------------------------------------------------------------------------------------
// Exotics with closed forms: barriers (Reiner-Rubinstein, no rebate), geometric Asians, floating-strike lookbacks, exchange and spread options
// ---------------------------------------------------------------------------------------------------------------
inline f64 barrier_price(f64 spot, f64 strike, f64 barrier, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true, bool is_up = false, bool is_in = false) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || !isf(barrier) || !(barrier > 0.0) || !(sigma > 0.0)) return NaN;
  const f64 vanilla = price_core(c, is_call);
  const bool hit = is_up ? spot >= barrier : spot <= barrier;
  if (hit) return is_in ? vanilla : 0.0;
  if (!(t > 0.0)) return is_in ? 0.0 : vanilla;
  const f64 K = strike, H = barrier, S = spot, b = r - q, v2 = sigma * sigma, sv = sigma * c.sq;
  const f64 mu = (b - 0.5 * v2) / v2;
  const f64 phi = is_call ? 1.0 : -1.0, eta = is_up ? -1.0 : 1.0;
  const f64 x1 = std::log(S / K) / sv + (1.0 + mu) * sv, x2 = std::log(S / H) / sv + (1.0 + mu) * sv;
  const f64 y1 = std::log(H * H / (S * K)) / sv + (1.0 + mu) * sv, y2 = std::log(H / S) / sv + (1.0 + mu) * sv;
  const f64 fs = S * std::exp((b - r) * t), fk = K * std::exp(-r * t);
  const f64 hs1 = std::pow(H / S, 2.0 * (mu + 1.0)), hs0 = std::pow(H / S, 2.0 * mu);
  const f64 A = phi * fs * N(phi * x1) - phi * fk * N(phi * x1 - phi * sv);
  const f64 B = phi * fs * N(phi * x2) - phi * fk * N(phi * x2 - phi * sv);
  const f64 C = phi * fs * hs1 * N(eta * y1) - phi * fk * hs0 * N(eta * y1 - eta * sv);
  const f64 D = phi * fs * hs1 * N(eta * y2) - phi * fk * hs0 * N(eta * y2 - eta * sv);
  f64 res;
  if (!is_in) {
    if (is_call) res = !is_up ? (K > H ? A - C : B - D) : (K > H ? 0.0 : A - B + C - D);
    else res = !is_up ? (K > H ? A - B + C - D : 0.0) : (K > H ? B - D : A - C);
  } else {
    if (is_call) res = !is_up ? (K > H ? C : A - B + D) : (K > H ? A : B - C + D);
    else res = !is_up ? (K > H ? B - C + D : A) : (K > H ? A - B + D : C);
  }
  return std::max(res, 0.0);
}

inline f64 asian_geometric_price(f64 spot, f64 strike, f64 t, f64 r, f64 sigma, f64 q = 0.0, std::int64_t fixings = 0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, sigma, q);
  if (!c.ok || fixings < 0 || fixings > 100000000) return NaN;
  const f64 drift = r - q - 0.5 * sigma * sigma;
  f64 m, v;
  if (fixings == 0) {  // continuous monitoring
    m = std::log(spot) + 0.5 * drift * t;
    v = sigma * sigma * t / 3.0;
  } else {
    const f64 n = static_cast<f64>(fixings);
    m = std::log(spot) + drift * t * (n + 1.0) / (2.0 * n);
    v = sigma * sigma * t * (n + 1.0) * (2.0 * n + 1.0) / (6.0 * n * n);
  }
  const f64 df = c.dfr, lk = std::log(strike);
  if (!(v > 0.0)) return df * payoff(std::exp(m), strike, is_call);
  const f64 sd = std::sqrt(v), d2 = (m - lk) / sd, d1 = d2 + sd;
  const f64 mean = std::exp(m + 0.5 * v);
  if (is_call) return df * (mean * N(d1) - strike * N(d2));
  return df * (strike * N(-d2) - mean * N(-d1));
}

namespace detail_opt {
inline f64 lookback_raw(f64 s, f64 x, f64 t, f64 r, f64 b, f64 v, bool call) {
  const f64 v2 = v * v, sq = std::sqrt(t), sv = v * sq;
  const f64 a1 = (std::log(s / x) + (b + 0.5 * v2) * t) / sv;
  const f64 a2 = a1 - sv;
  const f64 coef = s * std::exp(-r * t) * v2 / (2.0 * b);
  const f64 pw = std::pow(s / x, -2.0 * b / v2);
  if (call)
    return s * std::exp((b - r) * t) * N(a1) - x * std::exp(-r * t) * N(a2) + coef * (pw * N(-a1 + 2.0 * b * sq / v) - std::exp(b * t) * N(-a1));
  return x * std::exp(-r * t) * N(-a2) - s * std::exp((b - r) * t) * N(-a1) + coef * (-pw * N(a1 - 2.0 * b * sq / v) + std::exp(b * t) * N(a1));
}
}  // namespace detail_opt
inline f64 lookback_floating_price(f64 spot, f64 extremum, f64 t, f64 r, f64 sigma, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, extremum, t, r, sigma, q);
  if (!c.ok || !(sigma > 0.0)) return NaN;
  if (is_call ? extremum > spot : extremum < spot) return NaN;  // running minimum <= spot <= running maximum
  if (t == 0.0) return is_call ? spot - extremum : extremum - spot;
  const f64 b = r - q;
  if (std::fabs(b) >= 0.005) return lookback_raw(spot, extremum, t, r, b, sigma, is_call);
  // b -> 0 is a removable singularity: interpolate the smooth function from six nodes away from it
  const f64 nodes[6] = {-0.03, -0.02, -0.01, 0.01, 0.02, 0.03};
  f64 val[6], res = 0.0;
  for (int i = 0; i < 6; ++i) val[i] = lookback_raw(spot, extremum, t, r, nodes[i], sigma, is_call);
  for (int i = 0; i < 6; ++i) {
    f64 w = val[i];
    for (int j = 0; j < 6; ++j)
      if (j != i) w *= (b - nodes[j]) / (nodes[i] - nodes[j]);
    res += w;
  }
  return res;
}

inline f64 margrabe_price(f64 spot1, f64 spot2, f64 t, f64 sigma1, f64 sigma2, f64 rho, f64 q1 = 0.0, f64 q2 = 0.0) {
  using namespace detail_opt;
  if (!isf(spot1) || !isf(spot2) || !isf(t) || !isf(sigma1) || !isf(sigma2) || !isf(rho) || !isf(q1) || !isf(q2) || !(spot1 > 0.0) || !(spot2 > 0.0) || t < 0.0 ||
      sigma1 < 0.0 || sigma2 < 0.0 || rho < -1.0 || rho > 1.0)
    return NaN;
  const f64 s2 = sigma1 * sigma1 + sigma2 * sigma2 - 2.0 * rho * sigma1 * sigma2;
  const f64 a = spot1 * std::exp(-q1 * t), bb = spot2 * std::exp(-q2 * t);
  if (!(t > 0.0 && s2 > 1e-300)) return std::max(a - bb, 0.0);
  const f64 sv = std::sqrt(s2 * t), d1 = (std::log(a / bb) + 0.5 * s2 * t) / sv;
  return a * N(d1) - bb * N(d1 - sv);
}
inline f64 kirk_spread_price(f64 forward1, f64 forward2, f64 strike, f64 t, f64 r, f64 sigma1, f64 sigma2, f64 rho, bool is_call = true) {
  using namespace detail_opt;
  if (!isf(forward1) || !isf(forward2) || !isf(strike) || !isf(t) || !isf(r) || !isf(sigma1) || !isf(sigma2) || !isf(rho) || !(forward1 > 0.0) || !(forward2 > 0.0) ||
      strike < 0.0 || t < 0.0 || sigma1 < 0.0 || sigma2 < 0.0 || rho < -1.0 || rho > 1.0)
    return NaN;
  const f64 df = std::exp(-r * t), x = forward2 + strike;
  const f64 w = forward2 / x;
  const f64 s2 = sigma1 * sigma1 - 2.0 * rho * sigma1 * sigma2 * w + sigma2 * sigma2 * w * w;
  f64 call;
  if (!(t > 0.0 && s2 > 1e-300)) {
    call = df * std::max(forward1 - x, 0.0);
  } else {
    const f64 sv = std::sqrt(s2 * t), d1 = (std::log(forward1 / x) + 0.5 * s2 * t) / sv;
    call = df * (forward1 * N(d1) - x * N(d1 - sv));
  }
  return is_call ? call : call - df * (forward1 - forward2 - strike);
}

// ---------------------------------------------------------------------------------------------------------------
// American-style early exercise premium helpers are not provided; SABR and variance swaps
// ---------------------------------------------------------------------------------------------------------------
inline f64 sabr_vol(f64 forward, f64 strike, f64 t, f64 alpha, f64 beta, f64 rho, f64 nu) {
  using namespace detail_opt;
  if (!isf(forward) || !isf(strike) || !isf(t) || !isf(alpha) || !isf(beta) || !isf(rho) || !isf(nu) || !(forward > 0.0) || !(strike > 0.0) || t < 0.0 || !(alpha > 0.0) ||
      beta < 0.0 || beta > 1.0 || !(rho > -1.0 && rho < 1.0) || nu < 0.0)
    return NaN;
  const f64 omb = 1.0 - beta, lfk = std::log(forward / strike), fk = forward * strike, fkb = std::pow(fk, 0.5 * omb), l2 = lfk * lfk;
  const f64 den = fkb * (1.0 + omb * omb / 24.0 * l2 + omb * omb * omb * omb / 1920.0 * l2 * l2);
  const f64 z = nu / alpha * fkb * lfk;
  f64 zx;
  if (std::fabs(z) < 1e-4) {
    zx = 1.0 - 0.5 * rho * z + (2.0 - 3.0 * rho * rho) / 12.0 * z * z;
  } else {
    const f64 x = std::log((std::sqrt(1.0 - 2.0 * rho * z + z * z) + z - rho) / (1.0 - rho));
    zx = z / x;
  }
  const f64 corr = 1.0 + (omb * omb / 24.0 * alpha * alpha / std::pow(fk, omb) + 0.25 * rho * beta * nu * alpha / fkb + (2.0 - 3.0 * rho * rho) / 24.0 * nu * nu) * t;
  return alpha / den * zx * corr;
}
inline f64 sabr_alpha_from_atm_vol(f64 atm_vol, f64 forward, f64 t, f64 beta, f64 rho, f64 nu) {
  using namespace detail_opt;
  if (!isf(atm_vol) || !isf(forward) || !isf(t) || !isf(beta) || !isf(rho) || !isf(nu) || !(atm_vol > 0.0) || !(forward > 0.0) || t < 0.0 || beta < 0.0 || beta > 1.0 ||
      !(rho > -1.0 && rho < 1.0) || nu < 0.0)
    return NaN;
  auto g = [&](f64 a) { return sabr_vol(forward, forward, t, a, beta, rho, nu) - atm_vol; };
  const f64 a0 = atm_vol * std::pow(forward, 1.0 - beta);
  // smallest positive root: scan geometrically upward from a small multiple of the zeroth-order guess
  f64 lo = a0 * 1e-3, glo = g(lo);
  if (glo > 0.0) return NaN;
  for (int i = 0; i < 400; ++i) {
    const f64 hi = lo * 1.03;
    const f64 ghi = g(hi);
    if (ghi >= 0.0) return brent_root(g, lo, hi, 1e-16 * a0, 200);
    lo = hi;
  }
  return NaN;
}

// CBOE-style variance strip: strikes ascending, otm_prices[i] = put price below the forward strike K0 (the largest strike <= forward),
// call price above it, and the average of the put and call at K0.
inline f64 variance_swap_fair_variance(std::span<const double> strikes, std::span<const double> otm_prices, f64 forward, f64 t, f64 r) {
  using namespace detail_opt;
  const std::size_t n = strikes.size();
  if (n < 3 || otm_prices.size() != n || !isf(forward) || !isf(t) || !isf(r) || !(t > 0.0) || !(forward > 0.0)) return NaN;
  for (std::size_t i = 0; i < n; ++i) {
    if (!isf(strikes[i]) || !isf(otm_prices[i]) || !(strikes[i] > 0.0) || otm_prices[i] < 0.0) return NaN;
    if (i > 0 && !(strikes[i] > strikes[i - 1])) return NaN;
  }
  if (!(strikes[0] <= forward)) return NaN;
  std::size_t i0 = 0;
  for (std::size_t i = 0; i < n; ++i)
    if (strikes[i] <= forward) i0 = i;
  const f64 k0 = strikes[i0];
  f64 sum = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    const f64 dk = i == 0 ? strikes[1] - strikes[0] : (i == n - 1 ? strikes[n - 1] - strikes[n - 2] : 0.5 * (strikes[i + 1] - strikes[i - 1]));
    sum += dk / (strikes[i] * strikes[i]) * otm_prices[i];
  }
  const f64 e = forward / k0 - 1.0;
  return 2.0 / t * std::exp(r * t) * sum - e * e / t;
}
inline f64 variance_swap_fair_strike(std::span<const double> strikes, std::span<const double> otm_prices, f64 forward, f64 t, f64 r) {
  const f64 v = variance_swap_fair_variance(strikes, otm_prices, forward, t, r);
  return v >= 0.0 ? std::sqrt(v) : NaN;
}


// ---------------------------------------------------------------------------------------------------------------
// Heston stochastic-volatility model (semi-analytic, Lewis single-integral form with the "little trap" characteristic function)
// ---------------------------------------------------------------------------------------------------------------
namespace detail_opt {
using cplx = std::complex<f64>;
inline cplx clog1p(cplx x) {  // log(1 + x), accurate for small |x|
  if (std::abs(x) < 0.1) {
    cplx term = x, sum = 0.0;
    for (int n = 1; n <= 24; ++n) {
      sum += ((n % 2) ? 1.0 : -1.0) * term / static_cast<f64>(n);
      term *= x;
    }
    return sum;
  }
  return std::log(1.0 + x);
}
// E[exp(i z X_T)] for X_T = ln(S_T / F_T) (mean-corrected log price), evaluated at z = u - i/2
inline cplx heston_cf_half(f64 u, f64 T, f64 v0, f64 kappa, f64 theta, f64 xi, f64 rho) {
  const cplx z(u, -0.5), I(0.0, 1.0);
  const cplx iz = I * z, q2 = iz + z * z;  // q2 = u^2 + 1/4 (real)
  const cplx kp = kappa - rho * xi * iz;
  const cplx d = std::sqrt(kp * kp + xi * xi * q2);
  const cplx den = (kp.real() >= 0.0) ? kp + d : xi * xi * q2 / (d - kp);
  const cplx g = -xi * xi * q2 / (den * den);
  const cplx emd = std::exp(-d * T);
  const cplx D = -q2 / den * (1.0 - emd) / (1.0 - g * emd);
  const cplx C = kappa * theta * (-q2 * T / den - (2.0 / (xi * xi)) * (clog1p(-g * emd) - clog1p(-g)));
  return std::exp(C + D * v0);
}
}  // namespace detail_opt

inline f64 heston_price(f64 spot, f64 strike, f64 t, f64 r, f64 v0, f64 kappa, f64 theta, f64 xi, f64 rho, f64 q = 0.0, bool is_call = true) {
  using namespace detail_opt;
  const auto c = make(spot, strike, t, r, 0.0, q);
  if (!c.ok || !isf(v0) || !isf(kappa) || !isf(theta) || !isf(xi) || !isf(rho) || v0 < 0.0 || !(kappa > 0.0) || theta < 0.0 || xi < 0.0 || rho < -1.0 || rho > 1.0) return NaN;
  if (t == 0.0) return payoff(spot, strike, is_call);
  if (xi < 1e-8) {  // deterministic variance: Black-Scholes with the average variance
    const f64 w = theta * t + (v0 - theta) * (1.0 - std::exp(-kappa * t)) / kappa;
    return bs_price(spot, strike, t, r, std::sqrt(std::max(w, 0.0) / t), q, is_call);
  }
  const f64 F = spot * std::exp((r - q) * t), x = std::log(F / strike);
  auto f = [&](f64 u) { return (std::exp(cplx(0.0, u * x)) * heston_cf_half(u, t, v0, kappa, theta, xi, rho)).real() / (u * u + 0.25); };
  f64 total = quad(f, 0.0, 1.0, 1e-15, 1e-13, 400).value, a = 1.0;
  int quiet = 0;
  while (a < 1048576.0) {
    const f64 piece = quad(f, a, 2.0 * a, 1e-15, 1e-13, 400).value;
    if (!(piece == piece)) return NaN;
    total += piece;
    quiet = (std::fabs(piece) < 1e-16 * (1.0 + std::fabs(total))) ? quiet + 1 : 0;
    if (quiet >= 2) break;
    a *= 2.0;
  }
  const f64 call = c.dfr * (F - std::sqrt(F * strike) / 3.14159265358979323846 * total);
  const f64 price = is_call ? call : call - c.dfr * (F - strike);
  return std::max(price, 0.0);
}

}  // namespace scrub::math::fin
