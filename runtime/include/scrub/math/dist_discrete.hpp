// Scrub math: discrete probability distributions: binomial, Poisson, geometric, negative binomial, hypergeometric,
// discrete uniform, Bernoulli and beta-binomial (pmf / logpmf / cdf / sf / ppf / moments).
// The count k is a float so that non-integers are handled like scipy: pmf is 0 off the integers, cdf/sf use floor(k).
// ppf(p) is the smallest integer k with cdf(k) >= p; p = 0 returns the point just below the support (as scipy does).
// NaN input or invalid parameters give NaN. Probabilities use Loader's saddle-point pmf and the incomplete gamma/beta
// functions, so they stay accurate (about 1e-14 relative) in both tails and for huge n.
#pragma once
#include "dist_continuous.hpp"

namespace scrub::math::dist {

namespace impl {
inline bool is_int(f64 k) { return k == std::floor(k); }
inline bool prob_ok(f64 p) { return p >= 0.0 && p <= 1.0; }
inline bool count_ok(i64 n) { return n >= 0; }
// smallest integer k in [lo, hi] (hi may be +Inf) with cdf(k) >= p; p in (0,1]. guess is a starting point.
template <class C>
inline f64 discrete_ppf(C cdf, f64 p, f64 lo, f64 hi, f64 guess) {
  f64 b = std::isfinite(guess) ? std::round(guess) : lo;
  if (b < lo) b = lo;
  if (b > hi) b = hi;
  f64 a;
  if (cdf(b) >= p) {
    f64 step = 1.0;
    a = b - step;
    while (a >= lo && cdf(a) >= p) { b = a; step *= 2.0; a = b - step; }
    if (a < lo - 1.0) a = lo - 1.0;
  } else {
    f64 step = 1.0;
    a = b;
    b = a + step;
    for (int i = 0; i < 1100; ++i) {
      if (b >= hi) { b = hi; break; }
      if (cdf(b) >= p) break;
      a = b;
      step *= 2.0;
      b = a + step;
    }
    if (std::isinf(b)) return Inf;
  }
  while (b - a > 1.0) {
    const f64 m = std::floor(0.5 * (a + b));
    if (cdf(m) >= p) b = m; else a = m;
  }
  return b;
}
inline f64 cf_guess(f64 p, f64 mean, f64 sd, f64 skew) {
  const f64 z = sp::ndtri(p);
  return mean + sd * (z + (z * z - 1.0) * skew / 6.0);
}
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// Binomial(n, p)
// ---------------------------------------------------------------------------------------------------------
inline f64 binomlogpmf(f64 k, i64 n, f64 p) {
  if (is_nan(k) || !impl::count_ok(n) || !impl::prob_ok(p)) return NaN;
  if (!impl::is_int(k) || k < 0.0 || k > static_cast<f64>(n)) return -Inf;
  return impl::ldbinom_raw(k, static_cast<f64>(n), p, 1.0 - p);
}
inline f64 binompmf(f64 k, i64 n, f64 p) {
  if (is_nan(k) || !impl::count_ok(n) || !impl::prob_ok(p)) return NaN;
  if (!impl::is_int(k) || k < 0.0 || k > static_cast<f64>(n)) return 0.0;
  return std::exp(impl::ldbinom_raw(k, static_cast<f64>(n), p, 1.0 - p));
}
inline f64 binomcdf(f64 k, i64 n, f64 p) {
  if (is_nan(k) || !impl::count_ok(n) || !impl::prob_ok(p)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 0.0;
  if (k >= static_cast<f64>(n)) return 1.0;
  if (p == 0.0) return 1.0;
  if (p == 1.0) return 0.0;
  return beta_inc_c(k + 1.0, static_cast<f64>(n) - k, p);
}
inline f64 binomsf(f64 k, i64 n, f64 p) {
  if (is_nan(k) || !impl::count_ok(n) || !impl::prob_ok(p)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 1.0;
  if (k >= static_cast<f64>(n)) return 0.0;
  if (p == 0.0) return 0.0;
  if (p == 1.0) return 1.0;
  return beta_inc(k + 1.0, static_cast<f64>(n) - k, p);
}
inline f64 binomppf(f64 q, i64 n, f64 p) {
  if (!impl::unit_p(q) || !impl::count_ok(n) || !impl::prob_ok(p)) return NaN;
  if (q == 0.0) return -1.0;
  if (q == 1.0 || p == 1.0) return static_cast<f64>(n);
  if (p == 0.0) return 0.0;
  const f64 nn = static_cast<f64>(n), v = nn * p * (1.0 - p);
  return impl::discrete_ppf([&](f64 k) { return binomcdf(k, n, p); }, q, 0.0, nn, impl::cf_guess(q, nn * p, std::sqrt(v), (1.0 - 2.0 * p) / std::sqrt(v)));
}
inline impl::Stats4 binomstats(i64 n, f64 p) {
  if (!impl::count_ok(n) || !impl::prob_ok(p)) return {NaN, NaN, NaN, NaN};
  const f64 nn = static_cast<f64>(n), v = nn * p * (1.0 - p);
  if (v == 0.0) return {nn * p, 0.0, NaN, NaN};
  return {nn * p, v, (1.0 - 2.0 * p) / std::sqrt(v), (1.0 - 6.0 * p * (1.0 - p)) / v};
}

// ---------------------------------------------------------------------------------------------------------
// Poisson(lambda)
// ---------------------------------------------------------------------------------------------------------
inline f64 poissonlogpmf(f64 k, f64 lam) {
  if (is_nan(k) || !(lam >= 0.0)) return NaN;
  if (!impl::is_int(k) || k < 0.0) return -Inf;
  return impl::ldpois_raw(k, lam);
}
inline f64 poissonpmf(f64 k, f64 lam) {
  if (is_nan(k) || !(lam >= 0.0)) return NaN;
  if (!impl::is_int(k) || k < 0.0) return 0.0;
  return std::exp(impl::ldpois_raw(k, lam));
}
inline f64 poissoncdf(f64 k, f64 lam) {
  if (is_nan(k) || !(lam >= 0.0)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 0.0;
  if (lam == 0.0 || std::isinf(k)) return 1.0;
  return gamma_q(k + 1.0, lam);
}
inline f64 poissonsf(f64 k, f64 lam) {
  if (is_nan(k) || !(lam >= 0.0)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 1.0;
  if (lam == 0.0 || std::isinf(k)) return 0.0;
  return gamma_p(k + 1.0, lam);
}
inline f64 poissonppf(f64 q, f64 lam) {
  if (!impl::unit_p(q) || !(lam >= 0.0)) return NaN;
  if (q == 0.0) return -1.0;
  if (q == 1.0) return Inf;
  if (lam == 0.0) return 0.0;
  return impl::discrete_ppf([&](f64 k) { return poissoncdf(k, lam); }, q, 0.0, Inf, impl::cf_guess(q, lam, std::sqrt(lam), 1.0 / std::sqrt(lam)));
}
inline impl::Stats4 poissonstats(f64 lam) {
  if (!(lam > 0.0)) return {NaN, NaN, NaN, NaN};
  return {lam, lam, 1.0 / std::sqrt(lam), 1.0 / lam};
}

// ---------------------------------------------------------------------------------------------------------
// Geometric(p): trials until the first success, k = 1, 2, ...
// ---------------------------------------------------------------------------------------------------------
inline f64 geomlogpmf(f64 k, f64 p) {
  if (is_nan(k) || !(p > 0.0 && p <= 1.0)) return NaN;
  if (!impl::is_int(k) || k < 1.0) return -Inf;
  if (p == 1.0) return k == 1.0 ? 0.0 : -Inf;
  return std::log(p) + (k - 1.0) * std::log1p(-p);
}
inline f64 geompmf(f64 k, f64 p) {
  if (is_nan(k) || !(p > 0.0 && p <= 1.0)) return NaN;
  if (!impl::is_int(k) || k < 1.0) return 0.0;
  if (p == 1.0) return k == 1.0 ? 1.0 : 0.0;
  return p * std::exp((k - 1.0) * std::log1p(-p));
}
inline f64 geomcdf(f64 k, f64 p) {
  if (is_nan(k) || !(p > 0.0 && p <= 1.0)) return NaN;
  k = std::floor(k);
  if (k < 1.0) return 0.0;
  if (p == 1.0) return 1.0;
  return -std::expm1(k * std::log1p(-p));
}
inline f64 geomsf(f64 k, f64 p) {
  if (is_nan(k) || !(p > 0.0 && p <= 1.0)) return NaN;
  k = std::floor(k);
  if (k < 1.0) return 1.0;
  if (p == 1.0) return 0.0;
  return std::exp(k * std::log1p(-p));
}
inline f64 geomppf(f64 q, f64 p) {
  if (!impl::unit_p(q) || !(p > 0.0 && p <= 1.0)) return NaN;
  if (q == 0.0) return 0.0;
  if (q == 1.0) return p == 1.0 ? 1.0 : Inf;
  if (p == 1.0) return 1.0;
  f64 k = std::max(1.0, std::ceil(std::log1p(-q) / std::log1p(-p)));
  while (k > 1.0 && geomcdf(k - 1.0, p) >= q) k -= 1.0;
  while (geomcdf(k, p) < q) k += 1.0;
  return k;
}
inline impl::Stats4 geomstats(f64 p) {
  if (!(p > 0.0 && p <= 1.0)) return {NaN, NaN, NaN, NaN};
  return {1.0 / p, (1.0 - p) / (p * p), (2.0 - p) / std::sqrt(1.0 - p), 6.0 + p * p / (1.0 - p)};
}

// ---------------------------------------------------------------------------------------------------------
// Negative binomial(r, p): failures before the r-th success, k = 0, 1, ...  (r may be non-integer)
// ---------------------------------------------------------------------------------------------------------
inline f64 nbinomlogpmf(f64 k, f64 r, f64 p) {
  if (is_nan(k) || !(r > 0.0) || !(p > 0.0 && p <= 1.0)) return NaN;
  if (!impl::is_int(k) || k < 0.0) return -Inf;
  if (p == 1.0) return k == 0.0 ? 0.0 : -Inf;
  return std::log(r / (r + k)) + impl::ldbinom_raw(r, r + k, p, 1.0 - p);
}
inline f64 nbinompmf(f64 k, f64 r, f64 p) {
  const f64 l = nbinomlogpmf(k, r, p);
  return is_nan(l) ? NaN : std::exp(l);
}
inline f64 nbinomcdf(f64 k, f64 r, f64 p) {
  if (is_nan(k) || !(r > 0.0) || !(p > 0.0 && p <= 1.0)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 0.0;
  if (p == 1.0 || std::isinf(k)) return 1.0;
  return beta_inc(r, k + 1.0, p);
}
inline f64 nbinomsf(f64 k, f64 r, f64 p) {
  if (is_nan(k) || !(r > 0.0) || !(p > 0.0 && p <= 1.0)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 1.0;
  if (p == 1.0 || std::isinf(k)) return 0.0;
  return beta_inc_c(r, k + 1.0, p);
}
inline f64 nbinomppf(f64 q, f64 r, f64 p) {
  if (!impl::unit_p(q) || !(r > 0.0) || !(p > 0.0 && p <= 1.0)) return NaN;
  if (q == 0.0) return -1.0;
  if (q == 1.0) return p == 1.0 ? 0.0 : Inf;
  if (p == 1.0) return 0.0;
  const f64 m = r * (1.0 - p) / p, v = m / p;
  return impl::discrete_ppf([&](f64 k) { return nbinomcdf(k, r, p); }, q, 0.0, Inf, impl::cf_guess(q, m, std::sqrt(v), (2.0 - p) / std::sqrt(r * (1.0 - p))));
}
inline impl::Stats4 nbinomstats(f64 r, f64 p) {
  if (!(r > 0.0) || !(p > 0.0 && p <= 1.0)) return {NaN, NaN, NaN, NaN};
  const f64 q = 1.0 - p;
  return {r * q / p, r * q / (p * p), (2.0 - p) / std::sqrt(r * q), 6.0 / r + p * p / (r * q)};
}

// ---------------------------------------------------------------------------------------------------------
// Hypergeometric(total N, successes K, draws n)
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline bool hyper_ok(i64 N, i64 K, i64 n) { return N >= 0 && K >= 0 && K <= N && n >= 0 && n <= N; }
inline f64 hyper_lo(i64 N, i64 K, i64 n) { return static_cast<f64>(std::max<i64>(0, n - (N - K))); }
inline f64 hyper_hi(i64 K, i64 n) { return static_cast<f64>(std::min(n, K)); }
inline f64 hyper_logpmf(f64 k, i64 N, i64 K, i64 n) {  // k integer within the support
  const f64 Nf = static_cast<f64>(N), Kf = static_cast<f64>(K), nf = static_cast<f64>(n);
  const f64 p = nf / Nf, q = (Nf - nf) / Nf;
  return ldbinom_raw(k, Kf, p, q) + ldbinom_raw(nf - k, Nf - Kf, p, q) - ldbinom_raw(nf, Nf, p, q);
}
// lower = sum_{j<=k} pmf, upper = sum_{j>k} pmf, each by walking away from k with the pmf ratio recurrence
inline void hyper_tails(f64 k, i64 N, i64 K, i64 n, f64& lower, f64& upper) {
  const f64 Nf = static_cast<f64>(N), Kf = static_cast<f64>(K), nf = static_cast<f64>(n);
  const f64 lo = hyper_lo(N, K, n), hi = hyper_hi(K, n), mean = nf * Kf / Nf;
  if (k >= hi) { lower = 1.0; upper = 0.0; return; }
  if (k < lo) { lower = 0.0; upper = 1.0; return; }
  if (k <= mean) {
    f64 t = std::exp(hyper_logpmf(k, N, K, n)), s = t;
    for (f64 j = k; j > lo; j -= 1.0) {
      t *= j * (Nf - Kf - nf + j) / ((Kf - j + 1.0) * (nf - j + 1.0));
      s += t;
      if (t < 1e-18 * s) break;
    }
    lower = std::min(1.0, s);
    upper = 1.0 - lower;
  } else {
    f64 t = std::exp(hyper_logpmf(k + 1.0, N, K, n)), s = t;
    for (f64 j = k + 1.0; j < hi; j += 1.0) {
      t *= (Kf - j) * (nf - j) / ((j + 1.0) * (Nf - Kf - nf + j + 1.0));
      s += t;
      if (t < 1e-18 * s) break;
    }
    upper = std::min(1.0, s);
    lower = 1.0 - upper;
  }
}
}  // namespace impl
inline f64 hypergeomlogpmf(f64 k, i64 total, i64 successes, i64 draws) {
  if (is_nan(k) || !impl::hyper_ok(total, successes, draws)) return NaN;
  if (!impl::is_int(k) || k < impl::hyper_lo(total, successes, draws) || k > impl::hyper_hi(successes, draws)) return -Inf;
  return impl::hyper_logpmf(k, total, successes, draws);
}
inline f64 hypergeompmf(f64 k, i64 total, i64 successes, i64 draws) {
  const f64 l = hypergeomlogpmf(k, total, successes, draws);
  return is_nan(l) ? NaN : std::exp(l);
}
inline f64 hypergeomcdf(f64 k, i64 total, i64 successes, i64 draws) {
  if (is_nan(k) || !impl::hyper_ok(total, successes, draws)) return NaN;
  f64 lo, up;
  impl::hyper_tails(std::floor(k), total, successes, draws, lo, up);
  return lo;
}
inline f64 hypergeomsf(f64 k, i64 total, i64 successes, i64 draws) {
  if (is_nan(k) || !impl::hyper_ok(total, successes, draws)) return NaN;
  f64 lo, up;
  impl::hyper_tails(std::floor(k), total, successes, draws, lo, up);
  return up;
}
inline f64 hypergeomppf(f64 q, i64 total, i64 successes, i64 draws) {
  if (!impl::unit_p(q) || !impl::hyper_ok(total, successes, draws)) return NaN;
  const f64 lo = impl::hyper_lo(total, successes, draws), hi = impl::hyper_hi(successes, draws);
  if (q == 0.0) return lo - 1.0;
  if (q == 1.0) return hi;
  const f64 N = static_cast<f64>(total), K = static_cast<f64>(successes), n = static_cast<f64>(draws);
  const f64 mean = n * K / N, v = n * (K / N) * (1.0 - K / N) * (N - n) / std::max(N - 1.0, 1.0);
  return impl::discrete_ppf([&](f64 k) { return hypergeomcdf(k, total, successes, draws); }, q, lo, hi, impl::cf_guess(q, mean, std::sqrt(v), 0.0));
}
inline impl::Stats4 hypergeomstats(i64 total, i64 successes, i64 draws) {
  if (!impl::hyper_ok(total, successes, draws)) return {NaN, NaN, NaN, NaN};
  const f64 N = static_cast<f64>(total), K = static_cast<f64>(successes), n = static_cast<f64>(draws);
  const f64 mean = n * K / N, var = n * (K / N) * (1.0 - K / N) * (N - n) / (N - 1.0);
  const f64 skew = (N - 2.0 * K) * std::sqrt(N - 1.0) * (N - 2.0 * n) / (std::sqrt(n * K * (N - K) * (N - n)) * (N - 2.0));
  const f64 kurt = ((N - 1.0) * N * N * (N * (N + 1.0) - 6.0 * K * (N - K) - 6.0 * n * (N - n)) + 6.0 * n * K * (N - K) * (N - n) * (5.0 * N - 6.0)) /
                   (n * K * (N - K) * (N - n) * (N - 2.0) * (N - 3.0));
  return {mean, var, skew, kurt};
}

// ---------------------------------------------------------------------------------------------------------
// Discrete uniform on the integers lo..hi (inclusive) and Bernoulli(p)
// ---------------------------------------------------------------------------------------------------------
inline f64 dunifpmf(f64 k, i64 lo, i64 hi) {
  if (is_nan(k) || hi < lo) return NaN;
  if (!impl::is_int(k) || k < static_cast<f64>(lo) || k > static_cast<f64>(hi)) return 0.0;
  return 1.0 / static_cast<f64>(hi - lo + 1);
}
inline f64 dunifcdf(f64 k, i64 lo, i64 hi) {
  if (is_nan(k) || hi < lo) return NaN;
  k = std::floor(k);
  if (k < static_cast<f64>(lo)) return 0.0;
  if (k >= static_cast<f64>(hi)) return 1.0;
  return (k - static_cast<f64>(lo) + 1.0) / static_cast<f64>(hi - lo + 1);
}
inline f64 dunifsf(f64 k, i64 lo, i64 hi) {
  if (is_nan(k) || hi < lo) return NaN;
  k = std::floor(k);
  if (k < static_cast<f64>(lo)) return 1.0;
  if (k >= static_cast<f64>(hi)) return 0.0;
  return (static_cast<f64>(hi) - k) / static_cast<f64>(hi - lo + 1);
}
inline f64 dunifppf(f64 q, i64 lo, i64 hi) {
  if (!impl::unit_p(q) || hi < lo) return NaN;
  if (q == 0.0) return static_cast<f64>(lo) - 1.0;
  const f64 n = static_cast<f64>(hi - lo + 1);
  f64 k = std::ceil(q * n) + static_cast<f64>(lo) - 1.0;
  if (k > static_cast<f64>(lo) && dunifcdf(k - 1.0, lo, hi) >= q) k -= 1.0;
  return std::min(k, static_cast<f64>(hi));
}
inline impl::Stats4 dunifstats(i64 lo, i64 hi) {
  if (hi < lo) return {NaN, NaN, NaN, NaN};
  const f64 n = static_cast<f64>(hi - lo + 1), n2 = n * n;
  return {0.5 * static_cast<f64>(lo + hi), (n2 - 1.0) / 12.0, 0.0, n > 1.0 ? -6.0 * (n2 + 1.0) / (5.0 * (n2 - 1.0)) : NaN};
}

inline f64 bernoullipmf(f64 k, f64 p) {
  if (is_nan(k) || !impl::prob_ok(p)) return NaN;
  return k == 0.0 ? 1.0 - p : (k == 1.0 ? p : 0.0);
}
inline f64 bernoullicdf(f64 k, f64 p) {
  if (is_nan(k) || !impl::prob_ok(p)) return NaN;
  return k < 0.0 ? 0.0 : (k < 1.0 ? 1.0 - p : 1.0);
}
inline f64 bernoullisf(f64 k, f64 p) {
  if (is_nan(k) || !impl::prob_ok(p)) return NaN;
  return k < 0.0 ? 1.0 : (k < 1.0 ? p : 0.0);
}
inline f64 bernoullippf(f64 q, f64 p) {
  if (!impl::unit_p(q) || !impl::prob_ok(p)) return NaN;
  return q == 0.0 ? -1.0 : (q <= 1.0 - p ? 0.0 : 1.0);
}
inline impl::Stats4 bernoullistats(f64 p) {
  if (!impl::prob_ok(p)) return {NaN, NaN, NaN, NaN};
  const f64 v = p * (1.0 - p);
  if (v == 0.0) return {p, 0.0, NaN, NaN};
  return {p, v, (1.0 - 2.0 * p) / std::sqrt(v), (1.0 - 6.0 * v) / v};
}

// ---------------------------------------------------------------------------------------------------------
// Beta-binomial(n, a, b)
// ---------------------------------------------------------------------------------------------------------
inline f64 betabinompmf(f64 k, i64 n, f64 a, f64 b) {
  if (is_nan(k) || !impl::count_ok(n) || !(a > 0.0) || !(b > 0.0)) return NaN;
  if (!impl::is_int(k) || k < 0.0 || k > static_cast<f64>(n)) return 0.0;
  const f64 nn = static_cast<f64>(n);
  return std::exp(log_binomial_coefficient(nn, k) + log_beta(k + a, nn - k + b) - log_beta(a, b));
}
inline f64 betabinomcdf(f64 k, i64 n, f64 a, f64 b) {
  if (is_nan(k) || !impl::count_ok(n) || !(a > 0.0) || !(b > 0.0)) return NaN;
  k = std::floor(k);
  if (k < 0.0) return 0.0;
  if (k >= static_cast<f64>(n)) return 1.0;
  const f64 nn = static_cast<f64>(n);
  f64 t = std::exp(log_beta(a, nn + b) - log_beta(a, b)), s = t;  // pmf(0)
  for (f64 j = 0.0; j < k; j += 1.0) {
    t *= (nn - j) * (j + a) / ((j + 1.0) * (nn - j - 1.0 + b));
    s += t;
  }
  return std::min(1.0, s);
}
inline impl::Stats4 betabinomstats(i64 n, f64 a, f64 b) {
  if (!impl::count_ok(n) || !(a > 0.0) || !(b > 0.0)) return {NaN, NaN, NaN, NaN};
  const f64 nn = static_cast<f64>(n), s = a + b;
  const f64 mean = nn * a / s, var = nn * a * b * (s + nn) / (s * s * (s + 1.0));
  const f64 skew = (s + 2.0 * nn) * (b - a) / (s + 2.0) * std::sqrt((1.0 + s) / (nn * a * b * (nn + s)));
  const f64 kurt = (s * s * (1.0 + s)) / (nn * a * b * (s + 2.0) * (s + 3.0) * (s + nn)) *
                   (s * (s - 1.0 + 6.0 * nn) + 3.0 * a * b * (nn - 2.0) + 6.0 * nn * nn - 3.0 * a * b * nn * (6.0 - nn) / s -
                    18.0 * a * b * nn * nn / (s * s)) - 3.0;
  return {mean, var, skew, kurt};
}

}  // namespace scrub::math::dist
