// Random number generation: xoshiro256** generator, draw methods, the process-wide generator and the
// random-sampling / simulation catalog functions. Everything is reproducible for a given seed.
// No <random>: the generator and all draw algorithms are implemented here and are platform independent
// (bit-identical uniform streams; derived doubles may differ in the last ulp between libm implementations).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>
#include "../core.hpp"
#include "special.hpp"

namespace scrub::math {

namespace detail::rng {

inline constexpr std::int64_t kMaxDraw = 100'000'000;  // 800 MB of doubles; larger requests return an empty series

inline std::uint64_t splitmix64(std::uint64_t& x) {
  std::uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}
inline std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

// Marsaglia-Tsang ziggurat tables (128 layers for the normal, 256 for the exponential), built once.
struct Zig {
  std::uint32_t kn[128];
  double wn[128], fn[128];
  std::uint32_t ke[256];
  double we[256], fe[256];
  Zig() {
    const double m1 = 2147483648.0, m2 = 4294967296.0;
    double dn = 3.442619855899, tn = dn, vn = 9.91256303526217e-3;
    double de = 7.69711747013104972, te = de, ve = 3.949659822581572e-3;
    double q = vn / std::exp(-0.5 * dn * dn);
    kn[0] = static_cast<std::uint32_t>((dn / q) * m1); kn[1] = 0;
    wn[0] = q / m1; wn[127] = dn / m1;
    fn[0] = 1.0; fn[127] = std::exp(-0.5 * dn * dn);
    for (int i = 126; i >= 1; --i) {
      dn = std::sqrt(-2.0 * std::log(vn / dn + std::exp(-0.5 * dn * dn)));
      kn[i + 1] = static_cast<std::uint32_t>((dn / tn) * m1);
      tn = dn;
      fn[i] = std::exp(-0.5 * dn * dn);
      wn[i] = dn / m1;
    }
    q = ve / std::exp(-de);
    ke[0] = static_cast<std::uint32_t>((de / q) * m2); ke[1] = 0;
    we[0] = q / m2; we[255] = de / m2;
    fe[0] = 1.0; fe[255] = std::exp(-de);
    for (int i = 254; i >= 1; --i) {
      de = -std::log(ve / de + std::exp(-de));
      ke[i + 1] = static_cast<std::uint32_t>((de / te) * m2);
      te = de;
      fe[i] = std::exp(-de);
      we[i] = de / m2;
    }
  }
};
inline const Zig& zig() { static const Zig z; return z; }

}  // namespace detail::rng

// xoshiro256** pseudo random generator seeded through splitmix64. Copyable value type: copy it to fork a stream.
struct Rng {
  std::uint64_t s[4];

  explicit Rng(std::uint64_t seed = 0x5C2B2024D15EA5E5ULL) { reseed(seed); }

  void reseed(std::uint64_t seed) {
    std::uint64_t x = seed;
    for (auto& w : s) w = detail::rng::splitmix64(x);
  }

  std::uint64_t next() {
    const std::uint64_t result = detail::rng::rotl(s[1] * 5, 7) * 9;
    const std::uint64_t t = s[1] << 17;
    s[2] ^= s[0]; s[3] ^= s[1]; s[1] ^= s[2]; s[0] ^= s[3];
    s[2] ^= t;
    s[3] = detail::rng::rotl(s[3], 45);
    return result;
  }

  // Uniform on [0, 1) with 53 random bits.
  double uniform() { return static_cast<double>(next() >> 11) * 0x1.0p-53; }
  // Uniform on the open interval (0, 1): safe for log().
  double uniform_open() { return (static_cast<double>(next() >> 12) + 0.5) * 0x1.0p-52; }
  double uniform(double a, double b) { return a + (b - a) * uniform(); }

  // Uniform integer in [lo, hi] (inclusive), unbiased.
  std::int64_t integer(std::int64_t lo, std::int64_t hi) {
    if (hi <= lo) return lo;
    const std::uint64_t range = static_cast<std::uint64_t>(hi) - static_cast<std::uint64_t>(lo);
    if (range == ~0ULL) return static_cast<std::int64_t>(next());
    std::uint64_t mask = range;
    mask |= mask >> 1; mask |= mask >> 2; mask |= mask >> 4; mask |= mask >> 8; mask |= mask >> 16; mask |= mask >> 32;
    std::uint64_t r;
    do { r = next() & mask; } while (r > range);
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(lo) + r);
  }
  std::uint64_t below(std::uint64_t n) {  // uniform in [0, n)
    return n <= 1 ? 0 : static_cast<std::uint64_t>(integer(0, static_cast<std::int64_t>(n - 1)));
  }

  bool bernoulli(double p) { return uniform() < p; }

  // Standard normal by the ziggurat method.
  double normal() {
    const detail::rng::Zig& z = detail::rng::zig();
    for (;;) {
      const std::uint64_t r = next();
      const std::int32_t hz = static_cast<std::int32_t>(r >> 32);
      const unsigned iz = static_cast<unsigned>(r & 127);
      const std::int64_t ahz = hz < 0 ? -static_cast<std::int64_t>(hz) : static_cast<std::int64_t>(hz);
      if (ahz < static_cast<std::int64_t>(z.kn[iz])) return hz * z.wn[iz];
      const double x = hz * z.wn[iz];
      if (iz == 0) {
        double xx, yy;
        do { xx = -std::log(uniform_open()) * 0.2904764; yy = -std::log(uniform_open()); } while (yy + yy < xx * xx);
        return hz > 0 ? 3.442620 + xx : -3.442620 - xx;
      }
      if (z.fn[iz] + uniform() * (z.fn[iz - 1] - z.fn[iz]) < std::exp(-0.5 * x * x)) return x;
    }
  }
  double normal(double mu, double sigma) { return mu + sigma * normal(); }

  // Standard exponential (rate 1) by the ziggurat method.
  double exponential() {
    const detail::rng::Zig& z = detail::rng::zig();
    for (;;) {
      const std::uint64_t r = next();
      const std::uint32_t jz = static_cast<std::uint32_t>(r >> 32);
      const unsigned iz = static_cast<unsigned>(r & 255);
      if (jz < z.ke[iz]) return jz * z.we[iz];
      if (iz == 0) return 7.69711747013104972 - std::log(uniform_open());
      const double x = jz * z.we[iz];
      if (z.fe[iz] + uniform() * (z.fe[iz - 1] - z.fe[iz]) < std::exp(-x)) return x;
    }
  }
  double exponential(double rate) { return exponential() / rate; }

  // Gamma(shape, 1) by Marsaglia-Tsang; shape < 1 uses the boost U^(1/shape).
  double gamma(double shape) {
    if (!(shape > 0.0)) return NaN;
    if (shape < 1.0) return gamma(shape + 1.0) * std::pow(uniform_open(), 1.0 / shape);
    if (shape == 1.0) return exponential();
    const double d = shape - 1.0 / 3.0, c = 1.0 / std::sqrt(9.0 * d);
    for (;;) {
      double x, v;
      do { x = normal(); v = 1.0 + c * x; } while (v <= 0.0);
      v = v * v * v;
      const double u = uniform_open();
      if (u < 1.0 - 0.0331 * (x * x) * (x * x)) return d * v;
      if (std::log(u) < 0.5 * x * x + d * (1.0 - v + std::log(v))) return d * v;
    }
  }
  double gamma(double shape, double scale) { return gamma(shape) * scale; }
  // ln of a Gamma(shape, 1) draw, stable for tiny shapes where the draw itself underflows.
  double log_gamma_draw(double shape) {
    if (shape >= 1.0) return std::log(gamma(shape));
    return std::log(gamma(shape + 1.0)) + std::log(uniform_open()) / shape;
  }

  double beta(double a, double b) {
    if (!(a > 0.0) || !(b > 0.0)) return NaN;
    if (a >= 1.0 && b >= 1.0) { const double x = gamma(a), y = gamma(b); return x / (x + y); }
    const double la = log_gamma_draw(a), lb = log_gamma_draw(b);
    return 1.0 / (1.0 + std::exp(lb - la));
  }
  double chi2(double df) { return 2.0 * gamma(0.5 * df); }
  double student_t(double df) { return normal() / std::sqrt(chi2(df) / df); }
  double f_dist(double d1, double d2) { return (chi2(d1) / d1) / (chi2(d2) / d2); }

  std::int64_t poisson(double mean) {
    if (!(mean >= 0.0) || !std::isfinite(mean)) return -1;
    if (mean == 0.0) return 0;
    if (mean < 10.0) {  // multiplication method
      const double L = std::exp(-mean);
      std::int64_t k = 0;
      double p = uniform();
      while (p > L) { ++k; p *= uniform(); }
      return k;
    }
    // PTRS transformed rejection (Hormann 1993)
    const double slam = std::sqrt(mean), loglam = std::log(mean);
    const double b = 0.931 + 2.53 * slam, a = -0.059 + 0.02483 * b;
    const double inv_alpha = 1.1239 + 1.1328 / (b - 3.4), vr = 0.9277 - 3.6224 / (b - 2.0);
    for (;;) {
      const double U = uniform() - 0.5, V = uniform_open();
      const double us = 0.5 - std::fabs(U);
      const double kf = std::floor((2.0 * a / us + b) * U + mean + 0.43);
      if (us >= 0.07 && V <= vr) return static_cast<std::int64_t>(kf);
      if (kf < 0.0 || (us < 0.013 && V > us)) continue;
      if (std::log(V) + std::log(inv_alpha) - std::log(a / (us * us) + b) <= -mean + kf * loglam - log_gamma(kf + 1.0))
        return static_cast<std::int64_t>(kf);
    }
  }

  std::int64_t binomial(std::int64_t n, double p) {
    if (n < 0 || !(p >= 0.0 && p <= 1.0)) return -1;
    if (n == 0 || p == 0.0) return 0;
    if (p == 1.0) return n;
    if (p > 0.5) return n - binomial(n, 1.0 - p);
    const double q = 1.0 - p;
    if (static_cast<double>(n) * p < 10.0) {  // inversion by waiting times
      const double s = p / q, a = static_cast<double>(n + 1) * s;
      double r = std::pow(q, static_cast<double>(n));
      double u = uniform();
      std::int64_t x = 0;
      while (u > r) {
        u -= r; ++x;
        if (x > n) return n;
        r *= (a / static_cast<double>(x) - s);
      }
      return x;
    }
    // BTRS (Hormann 1993)
    const double nd = static_cast<double>(n);
    const double spq = std::sqrt(nd * p * q);
    const double b = 1.15 + 2.53 * spq, a = -0.0873 + 0.0248 * b + 0.01 * p, c = nd * p + 0.5;
    const double vr = 0.92 - 4.2 / b, alpha = (2.83 + 5.1 / b) * spq, lpq = std::log(p / q);
    const double m = std::floor((nd + 1.0) * p);
    const double h = log_gamma(m + 1.0) + log_gamma(nd - m + 1.0);
    for (;;) {
      const double u = uniform() - 0.5;
      double v = uniform_open();
      const double us = 0.5 - std::fabs(u);
      const double k = std::floor((2.0 * a / us + b) * u + c);
      if (k < 0.0 || k > nd) continue;
      if (us >= 0.07 && v <= vr) return static_cast<std::int64_t>(k);
      v = std::log(v * alpha / (a / (us * us) + b));
      if (v <= h - log_gamma(k + 1.0) - log_gamma(nd - k + 1.0) + (k - m) * lpq) return static_cast<std::int64_t>(k);
    }
  }

  // Geometric on {1, 2, ...} (number of trials up to the first success).
  std::int64_t geometric(double p) {
    if (!(p > 0.0 && p <= 1.0)) return -1;
    if (p == 1.0) return 1;
    return static_cast<std::int64_t>(std::floor(std::log(uniform_open()) / std::log1p(-p))) + 1;
  }
  // Failures before the r-th success.
  std::int64_t negative_binomial(double r, double p) {
    if (!(r > 0.0) || !(p > 0.0 && p <= 1.0)) return -1;
    if (p == 1.0) return 0;
    return poisson(gamma(r) * (1.0 - p) / p);
  }
  // Successes in n draws without replacement from a population of N with K successes (inversion from the mode side).
  std::int64_t hypergeometric(std::int64_t N, std::int64_t K, std::int64_t n) {
    if (N < 0 || K < 0 || K > N || n < 0 || n > N) return -1;
    const std::int64_t lo = std::max<std::int64_t>(0, n - (N - K)), hi = std::min(n, K);
    if (lo == hi) return lo;
    const double lp0 = log_gamma(static_cast<double>(K) + 1.0) - log_gamma(static_cast<double>(lo) + 1.0) - log_gamma(static_cast<double>(K - lo) + 1.0) +
                       log_gamma(static_cast<double>(N - K) + 1.0) - log_gamma(static_cast<double>(n - lo) + 1.0) - log_gamma(static_cast<double>(N - K - n + lo) + 1.0) -
                       (log_gamma(static_cast<double>(N) + 1.0) - log_gamma(static_cast<double>(n) + 1.0) - log_gamma(static_cast<double>(N - n) + 1.0));
    double pk = std::exp(lp0), u = uniform();
    for (std::int64_t k = lo; k < hi; ++k) {
      if (u < pk) return k;
      u -= pk;
      pk *= (static_cast<double>(K - k) * static_cast<double>(n - k)) / (static_cast<double>(k + 1) * static_cast<double>(N - K - n + k + 1));
    }
    return hi;
  }
};

// The process-wide generator used by every catalog function that draws random numbers.
inline Rng& global_rng() {
  static Rng g;
  return g;
}

// ---------------------------------------------------------------------------------------------------------
// Catalog functions: seeding and scalar draws
// ---------------------------------------------------------------------------------------------------------
inline std::int64_t seed(std::int64_t n) {
  global_rng().reseed(static_cast<std::uint64_t>(n));
  return n;
}
inline double random() { return global_rng().uniform(); }
inline std::int64_t random_int(std::int64_t lo, std::int64_t hi) { return hi < lo ? 0 : global_rng().integer(lo, hi); }
inline double random_normal() { return global_rng().normal(); }
inline double random_uniform(double a, double b) { return global_rng().uniform(a, b); }
inline double random_exponential(double rate) { return rate > 0.0 ? global_rng().exponential(rate) : NaN; }
inline bool random_bool(double p) { return global_rng().bernoulli(p); }
inline double random_pick(std::span<const double> xs) {
  if (xs.empty()) return NaN;
  return xs[static_cast<std::size_t>(global_rng().below(xs.size()))];
}
inline double random_pick_weighted(std::span<const double> xs, std::span<const double> weights) {
  if (xs.empty() || xs.size() != weights.size()) return NaN;
  double total = 0.0;
  for (double w : weights) { if (!(w >= 0.0)) return NaN; total += w; }
  if (!(total > 0.0)) return NaN;
  const double u = global_rng().uniform() * total;
  double c = 0.0;
  for (std::size_t i = 0; i < xs.size(); ++i) { c += weights[i]; if (u < c) return xs[i]; }
  return xs.back();
}

// ---------------------------------------------------------------------------------------------------------
// Series of draws
// ---------------------------------------------------------------------------------------------------------
inline std::vector<double> random_uniforms(std::int64_t n, double a, double b) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  for (std::int64_t i = 0; i < n; ++i) out.push_back(g.uniform(a, b));
  return out;
}
inline std::vector<double> random_normals(std::int64_t n, double mu, double sigma) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  for (std::int64_t i = 0; i < n; ++i) out.push_back(g.normal(mu, sigma));
  return out;
}
inline std::vector<std::int64_t> random_ints(std::int64_t n, std::int64_t lo, std::int64_t hi) {
  std::vector<std::int64_t> out;
  if (n < 0 || n > detail::rng::kMaxDraw || hi < lo) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  for (std::int64_t i = 0; i < n; ++i) out.push_back(g.integer(lo, hi));
  return out;
}

// Random permutation of 0 .. n-1.
inline std::vector<std::int64_t> permutation(std::int64_t n) {
  std::vector<std::int64_t> out;
  if (n < 0 || n > detail::rng::kMaxDraw) return out;
  out.resize(static_cast<std::size_t>(n));
  for (std::int64_t i = 0; i < n; ++i) out[static_cast<std::size_t>(i)] = i;
  Rng& g = global_rng();
  for (std::int64_t i = n - 1; i > 0; --i) std::swap(out[static_cast<std::size_t>(i)], out[static_cast<std::size_t>(g.integer(0, i))]);
  return out;
}
inline std::vector<double> shuffle(std::span<const double> xs) {
  std::vector<double> out(xs.begin(), xs.end());
  Rng& g = global_rng();
  for (std::size_t i = out.size(); i > 1; --i) std::swap(out[i - 1], out[static_cast<std::size_t>(g.below(i))]);
  return out;
}
// k distinct elements chosen without replacement (partial Fisher-Yates); empty when k > n.
inline std::vector<double> sample(std::span<const double> xs, std::int64_t k) {
  std::vector<double> out;
  if (k < 0 || static_cast<std::size_t>(k) > xs.size()) return out;
  std::vector<double> pool(xs.begin(), xs.end());
  Rng& g = global_rng();
  const std::size_t n = pool.size();
  for (std::size_t i = 0; i < static_cast<std::size_t>(k); ++i) {
    const std::size_t j = i + static_cast<std::size_t>(g.below(n - i));
    std::swap(pool[i], pool[j]);
  }
  pool.resize(static_cast<std::size_t>(k));
  return pool;
}
inline std::vector<double> sample_with_replacement(std::span<const double> xs, std::int64_t k) {
  std::vector<double> out;
  if (k < 0 || xs.empty() || k > detail::rng::kMaxDraw) return out;
  out.reserve(static_cast<std::size_t>(k));
  Rng& g = global_rng();
  for (std::int64_t i = 0; i < k; ++i) out.push_back(xs[static_cast<std::size_t>(g.below(xs.size()))]);
  return out;
}

namespace detail::rng {
inline std::vector<double> finite_values(std::span<const double> xs) {
  std::vector<double> v;
  v.reserve(xs.size());
  for (double x : xs) if (!is_nan(x)) v.push_back(x);
  return v;
}
inline double stat_of(const std::vector<double>& v, int which) {  // 0 mean, 1 median, 2 stdev, 3 variance, 4 min, 5 max, 6 sum
  const std::size_t n = v.size();
  if (n == 0) return NaN;
  if (which == 1) {
    std::vector<double> t(v);
    std::sort(t.begin(), t.end());
    return (n % 2) ? t[n / 2] : 0.5 * (t[n / 2 - 1] + t[n / 2]);
  }
  if (which == 4) return *std::min_element(v.begin(), v.end());
  if (which == 5) return *std::max_element(v.begin(), v.end());
  double s = 0.0;
  for (double x : v) s += x;
  if (which == 6) return s;
  const double m = s / static_cast<double>(n);
  if (which == 0) return m;
  if (n < 2) return NaN;
  double ss = 0.0;
  for (double x : v) ss += (x - m) * (x - m);
  const double var = ss / static_cast<double>(n - 1);
  return which == 2 ? std::sqrt(var) : var;
}
inline int stat_id(std::string_view s) {
  if (s == "mean" || s == "average" || s == "avg") return 0;
  if (s == "median") return 1;
  if (s == "stdev" || s == "std" || s == "sd") return 2;
  if (s == "variance" || s == "var") return 3;
  if (s == "min") return 4;
  if (s == "max") return 5;
  if (s == "sum") return 6;
  return -1;
}
inline double quantile_sorted(const std::vector<double>& v, double q) {
  const double pos = q * static_cast<double>(v.size() - 1);
  const std::size_t i = static_cast<std::size_t>(std::floor(pos));
  const double f = pos - static_cast<double>(i);
  return i + 1 < v.size() ? v[i] * (1.0 - f) + v[i + 1] * f : v[i];
}
}  // namespace detail::rng

// One bootstrap resample (same size, with replacement) of the non-NaN values.
inline std::vector<double> bootstrap_sample(std::span<const double> xs) {
  const std::vector<double> v = detail::rng::finite_values(xs);
  return sample_with_replacement(v, static_cast<std::int64_t>(v.size()));
}
// Means of n_resamples bootstrap resamples.
inline std::vector<double> bootstrap_means(std::span<const double> xs, std::int64_t n_resamples) {
  std::vector<double> out;
  const std::vector<double> v = detail::rng::finite_values(xs);
  if (v.empty() || n_resamples < 0 || n_resamples > detail::rng::kMaxDraw) return out;
  out.reserve(static_cast<std::size_t>(n_resamples));
  Rng& g = global_rng();
  const std::size_t n = v.size();
  for (std::int64_t r = 0; r < n_resamples; ++r) {
    double s = 0.0;
    for (std::size_t i = 0; i < n; ++i) s += v[static_cast<std::size_t>(g.below(n))];
    out.push_back(s / static_cast<double>(n));
  }
  return out;
}
// Percentile bootstrap confidence interval for a named statistic (mean, median, stdev, variance, min, max, sum).
inline std::tuple<double, double> bootstrap_ci(std::span<const double> xs, std::string_view stat, std::int64_t n_resamples, double level) {
  const int id = detail::rng::stat_id(stat);
  const std::vector<double> v = detail::rng::finite_values(xs);
  if (id < 0 || v.empty() || n_resamples < 2 || n_resamples > 10'000'000 || !(level > 0.0 && level < 1.0)) return {NaN, NaN};
  std::vector<double> stats;
  stats.reserve(static_cast<std::size_t>(n_resamples));
  std::vector<double> buf(v.size());
  Rng& g = global_rng();
  for (std::int64_t r = 0; r < n_resamples; ++r) {
    for (std::size_t i = 0; i < v.size(); ++i) buf[i] = v[static_cast<std::size_t>(g.below(v.size()))];
    const double s = detail::rng::stat_of(buf, id);
    if (!is_nan(s)) stats.push_back(s);
  }
  if (stats.empty()) return {NaN, NaN};
  std::sort(stats.begin(), stats.end());
  const double a = 0.5 * (1.0 - level);
  return {detail::rng::quantile_sorted(stats, a), detail::rng::quantile_sorted(stats, 1.0 - a)};
}

// ---------------------------------------------------------------------------------------------------------
// Stochastic processes and Monte Carlo helpers
// ---------------------------------------------------------------------------------------------------------
// Symmetric +-step walk starting at 0; returns n values (first is 0).
inline std::vector<double> random_walk(std::int64_t n, double step) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  double x = 0.0;
  for (std::int64_t i = 0; i < n; ++i) {
    out.push_back(x);
    x += (g.next() >> 63) ? step : -step;
  }
  return out;
}
// Standard Brownian motion sampled every dt; n values, first is 0.
inline std::vector<double> brownian_motion(std::int64_t n, double dt) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw || !(dt >= 0.0)) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  const double sq = std::sqrt(dt);
  double w = 0.0;
  for (std::int64_t i = 0; i < n; ++i) {
    out.push_back(w);
    w += sq * g.normal();
  }
  return out;
}
// Geometric Brownian motion path with exact log-normal steps; n values, first is s0.
inline std::vector<double> gbm_path(double s0, double mu, double sigma, double dt, std::int64_t n) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw || !(dt >= 0.0) || !(sigma >= 0.0) || !(s0 > 0.0)) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  const double drift = (mu - 0.5 * sigma * sigma) * dt, vol = sigma * std::sqrt(dt);
  double s = s0;
  for (std::int64_t i = 0; i < n; ++i) {
    out.push_back(s);
    s *= std::exp(drift + vol * g.normal());
  }
  return out;
}
// Ornstein-Uhlenbeck process dX = theta (mu - X) dt + sigma dW with the exact transition; n values, first is x0.
inline std::vector<double> ou_process(std::int64_t n, double x0, double theta, double mu, double sigma, double dt) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw || !(theta > 0.0) || !(sigma >= 0.0) || !(dt >= 0.0)) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  const double e = std::exp(-theta * dt), sd = sigma * std::sqrt((1.0 - e * e) / (2.0 * theta));
  double x = x0;
  for (std::int64_t i = 0; i < n; ++i) {
    out.push_back(x);
    x = mu + (x - mu) * e + sd * g.normal();
  }
  return out;
}
// Merton jump diffusion: GBM plus compound Poisson log-normal jumps (intensity lambda per unit time).
inline std::vector<double> jump_diffusion(double s0, double mu, double sigma, double lambda, double jump_mean, double jump_sigma, double dt, std::int64_t n) {
  std::vector<double> out;
  if (n < 0 || n > detail::rng::kMaxDraw || !(dt >= 0.0) || !(sigma >= 0.0) || !(lambda >= 0.0) || !(jump_sigma >= 0.0) || !(s0 > 0.0)) return out;
  out.reserve(static_cast<std::size_t>(n));
  Rng& g = global_rng();
  const double kappa = std::exp(jump_mean + 0.5 * jump_sigma * jump_sigma) - 1.0;
  const double drift = (mu - 0.5 * sigma * sigma - lambda * kappa) * dt, vol = sigma * std::sqrt(dt);
  double s = s0;
  for (std::int64_t i = 0; i < n; ++i) {
    out.push_back(s);
    double lj = 0.0;
    const std::int64_t k = g.poisson(lambda * dt);
    for (std::int64_t j = 0; j < k; ++j) lj += jump_mean + jump_sigma * g.normal();
    s *= std::exp(drift + vol * g.normal() + lj);
  }
  return out;
}
// Arrival times of a homogeneous Poisson process on [0, t_max].
inline std::vector<double> poisson_process(double rate, double t_max) {
  std::vector<double> out;
  if (!(rate > 0.0) || !(t_max >= 0.0) || rate * t_max > 1e7) return out;
  Rng& g = global_rng();
  double t = g.exponential(rate);
  while (t <= t_max) { out.push_back(t); t += g.exponential(rate); }
  return out;
}
// Monte Carlo estimate of pi from n points in the unit square.
inline double monte_carlo_pi(std::int64_t n) {
  if (n <= 0 || n > 4'000'000'000LL) return NaN;
  Rng& g = global_rng();
  std::int64_t hits = 0;
  for (std::int64_t i = 0; i < n; ++i) {
    const double x = g.uniform(), y = g.uniform();
    hits += (x * x + y * y <= 1.0);
  }
  return 4.0 * static_cast<double>(hits) / static_cast<double>(n);
}

// ---------------------------------------------------------------------------------------------------------
// Matrices and low-discrepancy sequences
// ---------------------------------------------------------------------------------------------------------
inline Matrix random_matrix_normal(std::int64_t rows, std::int64_t cols, double mu, double sigma) {
  if (rows < 0 || cols < 0 || rows * cols > detail::rng::kMaxDraw || !(sigma >= 0.0)) return Matrix::nan_matrix(0, 0);
  Matrix m(rows, cols, 0.0);
  Rng& g = global_rng();
  for (auto& v : m.a) v = g.normal(mu, sigma);
  return m;
}
// n x d Latin hypercube sample on [0,1)^d: each column holds one jittered point per stratum.
inline Matrix latin_hypercube(std::int64_t n, std::int64_t d) {
  if (n < 1 || d < 1 || n * d > detail::rng::kMaxDraw) return Matrix::nan_matrix(0, 0);
  Matrix m(n, d, 0.0);
  Rng& g = global_rng();
  std::vector<std::int64_t> perm(static_cast<std::size_t>(n));
  for (std::int64_t j = 0; j < d; ++j) {
    for (std::int64_t i = 0; i < n; ++i) perm[static_cast<std::size_t>(i)] = i;
    for (std::int64_t i = n - 1; i > 0; --i) std::swap(perm[static_cast<std::size_t>(i)], perm[static_cast<std::size_t>(g.integer(0, i))]);
    for (std::int64_t i = 0; i < n; ++i) m(i, j) = (static_cast<double>(perm[static_cast<std::size_t>(i)]) + g.uniform()) / static_cast<double>(n);
  }
  return m;
}
// Radical-inverse (van der Corput) Halton sequence, n points in d <= 20 dimensions, starting at index 0 (the origin).
inline Matrix halton(std::int64_t n, std::int64_t d) {
  static constexpr int primes[20] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71};
  if (n < 1 || d < 1 || d > 20 || n * d > detail::rng::kMaxDraw) return Matrix::nan_matrix(0, 0);
  Matrix m(n, d, 0.0);
  for (std::int64_t j = 0; j < d; ++j) {
    const double base = primes[j];
    for (std::int64_t i = 0; i < n; ++i) {
      double f = 1.0, r = 0.0;
      std::int64_t k = i;
      while (k > 0) { f /= base; r += f * static_cast<double>(k % primes[j]); k /= primes[j]; }
      m(i, j) = r;
    }
  }
  return m;
}
// Sobol sequence (Joe-Kuo direction numbers), n points in d <= 10 dimensions, unscrambled, starting at the origin.
inline Matrix sobol(std::int64_t n, std::int64_t d) {
  struct Dir { int s; unsigned a; unsigned m[5]; };
  static constexpr Dir dirs[9] = {{1, 0, {1, 0, 0, 0, 0}}, {2, 1, {1, 3, 0, 0, 0}}, {3, 1, {1, 3, 1, 0, 0}}, {3, 2, {1, 1, 1, 0, 0}},
                                  {4, 1, {1, 1, 3, 3, 0}}, {4, 4, {1, 3, 5, 13, 0}}, {5, 2, {1, 1, 5, 5, 17}}, {5, 4, {1, 1, 5, 5, 5}},
                                  {5, 7, {1, 1, 7, 11, 19}}};
  if (n < 1 || d < 1 || d > 10 || n > (1LL << 30) || n * d > detail::rng::kMaxDraw) return Matrix::nan_matrix(0, 0);
  constexpr int bits = 32;
  Matrix m(n, d, 0.0);
  for (std::int64_t j = 0; j < d; ++j) {
    std::uint32_t v[bits];
    if (j == 0) {
      for (int i = 0; i < bits; ++i) v[i] = 1u << (bits - 1 - i);
    } else {
      const Dir& dr = dirs[j - 1];
      for (int i = 0; i < dr.s; ++i) v[i] = dr.m[i] << (bits - 1 - i);
      for (int i = dr.s; i < bits; ++i) {
        std::uint32_t x = v[i - dr.s] ^ (v[i - dr.s] >> dr.s);
        for (int k = 1; k < dr.s; ++k) if ((dr.a >> (dr.s - 1 - k)) & 1u) x ^= v[i - k];
        v[i] = x;
      }
    }
    std::uint32_t x = 0;
    for (std::int64_t i = 0; i < n; ++i) {
      m(i, j) = static_cast<double>(x) * 0x1.0p-32;
      std::uint64_t c = 0, t = static_cast<std::uint64_t>(i);
      while (t & 1ULL) { t >>= 1; ++c; }  // index of the lowest zero bit of i (Gray code update)
      if (c < static_cast<std::uint64_t>(bits)) x ^= v[c];
    }
  }
  return m;
}

}  // namespace scrub::math
