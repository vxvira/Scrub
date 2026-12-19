// Scrub math: whole-series descriptive statistics, inequality measures and information entropy.
// Series aggregates skip NaN; two-series functions use pairwise-complete observations; invalid input returns NaN.
#pragma once
#include "../core.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <span>
#include <string_view>
#include <tuple>
#include <vector>

namespace scrub::math::stats {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;

namespace detail {

// NaN-free view of a series. Views the input when it holds no NaN, otherwise owns a filtered copy.
struct Clean {
  Vec buf;
  Span v;
  explicit Clean(Span x) {
    std::size_t i = 0;
    for (; i < x.size(); ++i)
      if (x[i] != x[i]) break;
    if (i == x.size()) {
      v = x;
      return;
    }
    buf.reserve(x.size());
    for (f64 d : x)
      if (d == d) buf.push_back(d);
    v = Span(buf);
  }
  Clean(const Clean&) = delete;
  Clean& operator=(const Clean&) = delete;
};

// Pairwise-complete view of two equally long series (ok == false when the lengths differ).
struct Pairs {
  Vec ab, bb;
  Span a, b;
  bool ok = true;
  Pairs(Span x, Span y) {
    if (x.size() != y.size()) {
      ok = false;
      return;
    }
    const std::size_t n = x.size();
    std::size_t i = 0;
    for (; i < n; ++i)
      if (x[i] != x[i] || y[i] != y[i]) break;
    if (i == n) {
      a = x;
      b = y;
      return;
    }
    ab.reserve(n);
    bb.reserve(n);
    for (i = 0; i < n; ++i)
      if (x[i] == x[i] && y[i] == y[i]) {
        ab.push_back(x[i]);
        bb.push_back(y[i]);
      }
    a = Span(ab);
    b = Span(bb);
  }
  Pairs(const Pairs&) = delete;
  Pairs& operator=(const Pairs&) = delete;
};

// Neumaier compensated accumulator; falls back to the plain sum when Inf/NaN make the correction meaningless.
struct KSum {
  f64 s = 0.0, c = 0.0;
  void add(f64 v) {
    const f64 t = s + v;
    c += (std::fabs(s) >= std::fabs(v)) ? (s - t) + v : (v - t) + s;
    s = t;
  }
  f64 get() const {
    const f64 r = s + c;
    return r == r ? r : s;
  }
};

inline f64 ksum(Span v) {
  KSum k;
  for (f64 d : v) k.add(d);
  return k.get();
}
inline f64 mean_v(Span v) { return v.empty() ? NaN : ksum(v) / static_cast<f64>(v.size()); }

// Sum of squared deviations about m (corrected two-pass).
inline f64 ssd_v(Span v, f64 m) {
  KSum s2, s1;
  for (f64 x : v) {
    const f64 d = x - m;
    s2.add(d * d);
    s1.add(d);
  }
  return s2.get() - s1.get() * s1.get() / static_cast<f64>(v.size());
}
inline f64 var_v(Span v, f64 ddof) {
  const f64 n = static_cast<f64>(v.size());
  if (v.empty() || n <= ddof) return NaN;
  const f64 r = ssd_v(v, mean_v(v)) / (n - ddof);
  return r < 0.0 ? 0.0 : r;
}
// True when a spread is indistinguishable from rounding noise around the mean (constant data).
inline bool negligible(f64 spread, f64 center) {
  return !(spread > std::numeric_limits<f64>::epsilon() * std::fabs(center));
}
inline Vec sorted_copy(Span v) {
  Vec s(v.begin(), v.end());
  std::sort(s.begin(), s.end());
  return s;
}
inline f64 lerp(f64 a, f64 b, f64 t) { return t < 0.5 ? a + (b - a) * t : b - (b - a) * (1.0 - t); }

// Hyndman-Fan quantile types 1..9 on an ascending, NaN-free series.
inline f64 quantile_sorted(Span s, f64 p, int method) {
  const i64 n = static_cast<i64>(s.size());
  if (n == 0 || !(p >= 0.0 && p <= 1.0) || method < 1 || method > 9) return NaN;
  auto at = [&](i64 j) { return s[static_cast<std::size_t>(std::clamp<i64>(j, 1, n)) - 1]; };  // 1-based, clamped
  const f64 np = static_cast<f64>(n) * p;
  if (method == 1) {
    const f64 j = std::floor(np);
    return np > j ? at(static_cast<i64>(j) + 1) : at(static_cast<i64>(j));
  }
  if (method == 2) {
    const f64 j = std::floor(np);
    const i64 ji = static_cast<i64>(j);
    return np > j ? at(ji + 1) : 0.5 * (at(ji) + at(ji + 1));
  }
  if (method == 3) {
    const f64 j = std::floor(np - 0.5);
    const i64 ji = static_cast<i64>(j);
    const bool exact = (np - 0.5 == j);
    return (exact && ji % 2 == 0) ? at(ji) : at(ji + 1);
  }
  f64 h;  // 1-based fractional position
  switch (method) {
    case 4: h = np; break;
    case 5: h = np + 0.5; break;
    case 6: h = np + p; break;
    case 7: h = static_cast<f64>(n - 1) * p + 1.0; break;
    case 8: h = np + (p + 1.0) / 3.0; break;
    default: h = np + p / 4.0 + 0.375; break;
  }
  const f64 j = std::floor(h);
  if (j < 1.0) return at(1);
  if (j >= static_cast<f64>(n)) return at(n);
  const i64 ji = static_cast<i64>(j);
  return lerp(at(ji), at(ji + 1), h - j);
}

inline f64 median_v(Span v) {
  const std::size_t n = v.size();
  if (n == 0) return NaN;
  Vec w(v.begin(), v.end());
  const std::size_t m = n / 2;
  std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(m), w.end());
  const f64 hi = w[m];
  if (n % 2 == 1) return hi;
  const f64 lo = *std::max_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(m));
  return lo + (hi - lo) * 0.5;
}

inline f64 log_base(f64 base) { return (base > 0.0 && base != 1.0) ? std::log(base) : NaN; }

// Equal-width histogram over [lo, hi] (last bin closed), numpy.histogram conventions.
inline std::vector<i64> hist_counts(Span v, i64 bins, f64 lo, f64 hi) {
  std::vector<i64> c(bins > 0 ? static_cast<std::size_t>(bins) : 0, 0);
  if (bins <= 0 || !(lo <= hi) || !std::isfinite(lo) || !std::isfinite(hi)) return {};
  if (lo == hi) {
    lo -= 0.5;
    hi += 0.5;
  }
  const f64 step = (hi - lo) / static_cast<f64>(bins);
  auto edge = [&](i64 i) { return i == bins ? hi : static_cast<f64>(i) * step + lo; };
  const f64 norm = static_cast<f64>(bins) / (hi - lo);
  for (f64 x : v) {
    if (!(x >= lo && x <= hi)) continue;
    i64 i = static_cast<i64>((x - lo) * norm);
    if (i >= bins) i = bins - 1;
    if (i > 0 && x < edge(i)) --i;
    else if (i < bins - 1 && x >= edge(i + 1)) ++i;
    ++c[static_cast<std::size_t>(i)];
  }
  return c;
}

// Shannon entropy of non-negative counts in units of ln(base); NaN on negative or all-zero input.
inline f64 entropy_counts(const f64* c, std::size_t n, f64 base) {
  f64 tot = 0.0;
  for (std::size_t i = 0; i < n; ++i) {
    if (!(c[i] >= 0.0)) return NaN;
    tot += c[i];
  }
  if (!(tot > 0.0) || !std::isfinite(tot)) return NaN;
  KSum h;
  for (std::size_t i = 0; i < n; ++i)
    if (c[i] > 0.0) {
      const f64 p = c[i] / tot;
      h.add(-p * std::log(p));
    }
  return h.get() / log_base(base);
}
inline f64 entropy_counts(Span c, f64 base) { return entropy_counts(c.data(), c.size(), base); }

// Probability vectors for the divergence family: pairwise-complete, non-negative, normalised.
struct Probs {
  Vec p, q;
  bool ok = false;
  Probs(Span a, Span b) {
    Pairs pr(a, b);
    if (!pr.ok || pr.a.empty()) return;
    f64 sa = 0.0, sb = 0.0;
    for (std::size_t i = 0; i < pr.a.size(); ++i) {
      if (!(pr.a[i] >= 0.0) || !(pr.b[i] >= 0.0)) return;
      sa += pr.a[i];
      sb += pr.b[i];
    }
    if (!(sa > 0.0) || !(sb > 0.0)) return;
    p.reserve(pr.a.size());
    q.reserve(pr.a.size());
    for (std::size_t i = 0; i < pr.a.size(); ++i) {
      p.push_back(pr.a[i] / sa);
      q.push_back(pr.b[i] / sb);
    }
    ok = true;
  }
};

inline f64 kl_nats(const Vec& p, const Vec& q) {
  KSum k;
  for (std::size_t i = 0; i < p.size(); ++i) {
    if (p[i] <= 0.0) continue;
    if (q[i] <= 0.0) return Inf;
    k.add(p[i] * std::log(p[i] / q[i]));
  }
  return k.get();
}

// Cumulative Lorenz points (n+1 entries) of a non-negative ascending series; empty when invalid.
inline Vec lorenz_cum(Span sorted) {
  const std::size_t n = sorted.size();
  if (n == 0 || sorted[0] < 0.0) return {};
  Vec cum(n + 1, 0.0);
  KSum k;
  for (std::size_t i = 0; i < n; ++i) {
    k.add(sorted[i]);
    cum[i + 1] = k.get();
  }
  const f64 tot = cum[n];
  if (!(tot > 0.0) || !std::isfinite(tot)) return {};
  for (std::size_t i = 1; i <= n; ++i) cum[i] /= tot;
  cum[n] = 1.0;
  return cum;
}
inline f64 lorenz_at(const Vec& cum, f64 frac) {
  const f64 pos = frac * static_cast<f64>(cum.size() - 1);
  const std::size_t i = static_cast<std::size_t>(std::floor(pos));
  if (i + 1 >= cum.size()) return cum.back();
  return cum[i] + (pos - static_cast<f64>(i)) * (cum[i + 1] - cum[i]);
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------
// Sums, counts, location
// ---------------------------------------------------------------------------------------------------------------

inline f64 sum(Span xs) {
  detail::Clean c(xs);
  return detail::ksum(c.v);
}
inline f64 product(Span xs) {
  detail::Clean c(xs);
  f64 p = 1.0;
  for (f64 d : c.v) p *= d;
  return p;
}
inline i64 count_valid(Span xs) {
  i64 n = 0;
  for (f64 d : xs) n += (d == d);
  return n;
}
inline i64 count_missing(Span xs) { return static_cast<i64>(xs.size()) - count_valid(xs); }
inline i64 count_unique(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return 0;
  const Vec s = detail::sorted_copy(c.v);
  i64 u = 1;
  for (std::size_t i = 1; i < s.size(); ++i) u += (s[i] != s[i - 1]);
  return u;
}
inline f64 mean(Span xs) {
  detail::Clean c(xs);
  return detail::mean_v(c.v);
}
inline f64 median(Span xs) {
  detail::Clean c(xs);
  return detail::median_v(c.v);
}
inline f64 median_low(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  Vec w(c.v.begin(), c.v.end());
  const std::size_t k = (w.size() - 1) / 2;
  std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(k), w.end());
  return w[k];
}
inline f64 median_high(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  Vec w(c.v.begin(), c.v.end());
  const std::size_t k = w.size() / 2;
  std::nth_element(w.begin(), w.begin() + static_cast<std::ptrdiff_t>(k), w.end());
  return w[k];
}

// Longest runs of equal values in an ascending series: returns (frequency, modes ascending).
inline Vec multimode(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return {};
  const Vec s = detail::sorted_copy(c.v);
  std::size_t best = 0;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t j = i;
    while (j < s.size() && s[j] == s[i]) ++j;
    best = std::max(best, j - i);
    i = j;
  }
  Vec out;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t j = i;
    while (j < s.size() && s[j] == s[i]) ++j;
    if (j - i == best) out.push_back(s[i]);
    i = j;
  }
  return out;
}
inline f64 mode(Span xs) {
  const Vec m = multimode(xs);
  return m.empty() ? NaN : m.front();
}
inline i64 mode_count(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return 0;
  const Vec s = detail::sorted_copy(c.v);
  std::size_t best = 0;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t j = i;
    while (j < s.size() && s[j] == s[i]) ++j;
    best = std::max(best, j - i);
    i = j;
  }
  return static_cast<i64>(best);
}
inline f64 series_min(Span xs) {
  detail::Clean c(xs);
  return c.v.empty() ? NaN : *std::min_element(c.v.begin(), c.v.end());
}
inline f64 series_max(Span xs) {
  detail::Clean c(xs);
  return c.v.empty() ? NaN : *std::max_element(c.v.begin(), c.v.end());
}
inline f64 value_range(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  return *mm.second - *mm.first;
}
inline f64 midrange(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  return *mm.first + (*mm.second - *mm.first) * 0.5;
}

// ---------------------------------------------------------------------------------------------------------------
// Spread and shape
// ---------------------------------------------------------------------------------------------------------------

inline f64 variance(Span xs) {
  detail::Clean c(xs);
  return detail::var_v(c.v, 1.0);
}
inline f64 variance_pop(Span xs) {
  detail::Clean c(xs);
  return detail::var_v(c.v, 0.0);
}
inline f64 stdev(Span xs) { return std::sqrt(variance(xs)); }
inline f64 stdev_pop(Span xs) { return std::sqrt(variance_pop(xs)); }
inline f64 sem(Span xs) {
  detail::Clean c(xs);
  return std::sqrt(detail::var_v(c.v, 1.0) / static_cast<f64>(c.v.size()));
}
inline f64 sum_of_squares(Span xs) {
  detail::Clean c(xs);
  detail::KSum k;
  for (f64 d : c.v) k.add(d * d);
  return k.get();
}
inline f64 mean_square(Span xs) {
  detail::Clean c(xs);
  return c.v.empty() ? NaN : sum_of_squares(c.v) / static_cast<f64>(c.v.size());
}
inline f64 sum_squared_deviations(Span xs) {
  detail::Clean c(xs);
  return c.v.empty() ? NaN : detail::ssd_v(c.v, detail::mean_v(c.v));
}
inline f64 sum_abs(Span xs) {
  detail::Clean c(xs);
  detail::KSum k;
  for (f64 d : c.v) k.add(std::fabs(d));
  return k.get();
}

namespace detail {
// k-th biased central moment (1/n) sum (x-m)^k.
inline f64 cmoment(Span v, f64 m, int k) {
  KSum s;
  for (f64 x : v) s.add(std::pow(x - m, k));
  return s.get() / static_cast<f64>(v.size());
}
}  // namespace detail

inline f64 central_moment(Span xs, i64 k) {
  detail::Clean c(xs);
  if (c.v.empty() || k < 0) return NaN;
  if (k == 0) return 1.0;
  if (k == 1) return 0.0;
  return detail::cmoment(c.v, detail::mean_v(c.v), static_cast<int>(k));
}
inline f64 raw_moment(Span xs, i64 k) {
  detail::Clean c(xs);
  if (c.v.empty() || k < 0) return NaN;
  detail::KSum s;
  for (f64 x : c.v) s.add(std::pow(x, static_cast<int>(k)));
  return s.get() / static_cast<f64>(c.v.size());
}
inline f64 standardized_moment(Span xs, i64 k) {
  detail::Clean c(xs);
  if (c.v.empty() || k < 0) return NaN;
  const f64 m = detail::mean_v(c.v);
  const f64 m2 = detail::cmoment(c.v, m, 2);
  if (detail::negligible(std::sqrt(m2), m)) return NaN;
  return detail::cmoment(c.v, m, static_cast<int>(k)) / std::pow(m2, 0.5 * static_cast<f64>(k));
}
inline f64 skewness_biased(Span xs) {
  detail::Clean c(xs);
  if (c.v.size() < 2) return NaN;
  const f64 m = detail::mean_v(c.v), m2 = detail::cmoment(c.v, m, 2);
  if (detail::negligible(std::sqrt(m2), m)) return NaN;
  return detail::cmoment(c.v, m, 3) / std::pow(m2, 1.5);
}
inline f64 skewness(Span xs) {
  detail::Clean c(xs);
  const f64 n = static_cast<f64>(c.v.size());
  if (n < 3) return NaN;
  return skewness_biased(c.v) * std::sqrt(n * (n - 1.0)) / (n - 2.0);
}
// Excess kurtosis, biased moment estimator g2 = m4 / m2^2 - 3.
inline f64 kurtosis_biased(Span xs) {
  detail::Clean c(xs);
  if (c.v.size() < 2) return NaN;
  const f64 m = detail::mean_v(c.v), m2 = detail::cmoment(c.v, m, 2);
  if (detail::negligible(std::sqrt(m2), m)) return NaN;
  return detail::cmoment(c.v, m, 4) / (m2 * m2) - 3.0;
}
inline f64 kurtosis_pearson(Span xs) { return kurtosis_biased(xs) + 3.0; }
inline f64 kurtosis(Span xs) {
  detail::Clean c(xs);
  const f64 n = static_cast<f64>(c.v.size());
  if (n < 4) return NaN;
  return (n - 1.0) / ((n - 2.0) * (n - 3.0)) * ((n + 1.0) * kurtosis_biased(c.v) + 6.0);
}

// ---------------------------------------------------------------------------------------------------------------
// Other means
// ---------------------------------------------------------------------------------------------------------------

inline f64 geometric_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  detail::KSum k;
  for (f64 d : c.v) k.add(std::log(d));
  return std::exp(k.get() / static_cast<f64>(c.v.size()));
}
inline f64 geometric_stdev(Span xs) {
  detail::Clean c(xs);
  Vec l;
  l.reserve(c.v.size());
  for (f64 d : c.v) l.push_back(std::log(d));
  return std::exp(std::sqrt(detail::var_v(l, 1.0)));
}
inline f64 harmonic_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  detail::KSum k;
  for (f64 d : c.v) {
    if (d < 0.0) return NaN;
    if (d == 0.0) return 0.0;
    k.add(1.0 / d);
  }
  return static_cast<f64>(c.v.size()) / k.get();
}
inline f64 quadratic_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  f64 mx = 0.0;
  for (f64 d : c.v) mx = std::max(mx, std::fabs(d));
  if (mx == 0.0 || !std::isfinite(mx)) return mx;
  detail::KSum k;
  for (f64 d : c.v) k.add((d / mx) * (d / mx));
  return mx * std::sqrt(k.get() / static_cast<f64>(c.v.size()));
}
inline f64 cubic_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  detail::KSum k;
  for (f64 d : c.v) k.add(d * d * d);
  return std::cbrt(k.get() / static_cast<f64>(c.v.size()));
}
inline f64 power_mean(Span xs, f64 p) {
  detail::Clean c(xs);
  if (c.v.empty() || p != p) return NaN;
  if (p == 0.0) return geometric_mean(c.v);
  if (std::isinf(p)) return p > 0 ? series_max(c.v) : series_min(c.v);
  detail::KSum k;
  for (f64 d : c.v) k.add(std::pow(d, p));
  return std::pow(k.get() / static_cast<f64>(c.v.size()), 1.0 / p);
}
inline f64 contraharmonic_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  return sum_of_squares(c.v) / detail::ksum(c.v);
}
inline f64 lehmer_mean(Span xs, f64 p) {
  detail::Clean c(xs);
  if (c.v.empty() || p != p) return NaN;
  detail::KSum a, b;
  for (f64 d : c.v) {
    a.add(std::pow(d, p));
    b.add(std::pow(d, p - 1.0));
  }
  return a.get() / b.get();
}

// ---------------------------------------------------------------------------------------------------------------
// Weighted statistics (reliability weights; pairs with a NaN value or weight are dropped)
// ---------------------------------------------------------------------------------------------------------------

namespace detail {
struct Weighted {
  detail::Pairs pr;
  f64 w1 = 0.0, w2 = 0.0, mean = NaN;
  bool ok = false;
  Weighted(Span x, Span w) : pr(x, w) {
    if (!pr.ok || pr.a.empty()) return;
    KSum s1, s2, sx;
    for (std::size_t i = 0; i < pr.a.size(); ++i) {
      const f64 wi = pr.b[i];
      if (!(wi >= 0.0) || !std::isfinite(wi)) return;
      s1.add(wi);
      s2.add(wi * wi);
      sx.add(wi * pr.a[i]);
    }
    w1 = s1.get();
    w2 = s2.get();
    if (!(w1 > 0.0)) return;
    mean = sx.get() / w1;
    ok = true;
  }
  f64 ssd() const {
    KSum s;
    for (std::size_t i = 0; i < pr.a.size(); ++i) s.add(pr.b[i] * (pr.a[i] - mean) * (pr.a[i] - mean));
    return s.get();
  }
};
}  // namespace detail

inline f64 weighted_mean(Span xs, Span ws) {
  detail::Weighted w(xs, ws);
  return w.ok ? w.mean : NaN;
}
inline f64 weighted_variance(Span xs, Span ws, bool unbiased) {
  detail::Weighted w(xs, ws);
  if (!w.ok) return NaN;
  const f64 den = unbiased ? w.w1 - w.w2 / w.w1 : w.w1;
  return den > 0.0 ? w.ssd() / den : NaN;
}
inline f64 weighted_stdev(Span xs, Span ws, bool unbiased) { return std::sqrt(weighted_variance(xs, ws, unbiased)); }
inline f64 weighted_quantile(Span xs, Span ws, f64 q) {
  detail::Weighted w(xs, ws);
  if (!w.ok || !(q >= 0.0 && q <= 1.0)) return NaN;
  std::vector<std::size_t> idx(w.pr.a.size());
  std::iota(idx.begin(), idx.end(), std::size_t{0});
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t i, std::size_t j) { return w.pr.a[i] < w.pr.a[j]; });
  f64 cum = 0.0;
  for (std::size_t k : idx) {
    cum += w.pr.b[k];
    if (cum / w.w1 >= q) return w.pr.a[k];
  }
  return w.pr.a[idx.back()];
}
inline f64 weighted_median(Span xs, Span ws) { return weighted_quantile(xs, ws, 0.5); }

// ---------------------------------------------------------------------------------------------------------------
// Trimmed, winsorized and truncated estimators
// ---------------------------------------------------------------------------------------------------------------

namespace detail {
// Ascending copy with k values removed from each end (k = floor(p*n)); empty when p is outside [0, 0.5).
inline Vec trimmed_sorted(Span v, f64 p) {
  if (!(p >= 0.0 && p < 0.5) || v.empty()) return {};
  Vec s = sorted_copy(v);
  const std::size_t k = static_cast<std::size_t>(p * static_cast<f64>(s.size()));
  if (2 * k >= s.size()) return {};
  return Vec(s.begin() + static_cast<std::ptrdiff_t>(k), s.end() - static_cast<std::ptrdiff_t>(k));
}
inline Vec winsorized_sorted(Span v, f64 p) {
  if (!(p >= 0.0 && p < 0.5) || v.empty()) return {};
  Vec s = sorted_copy(v);
  const std::size_t k = static_cast<std::size_t>(p * static_cast<f64>(s.size()));
  if (k > 0) {
    const f64 lo = s[k], hi = s[s.size() - k - 1];
    for (std::size_t i = 0; i < k; ++i) {
      s[i] = lo;
      s[s.size() - 1 - i] = hi;
    }
  }
  return s;
}
inline Vec truncated_values(Span v, f64 lo, f64 hi) {
  Vec o;
  for (f64 d : v)
    if (d >= lo && d <= hi) o.push_back(d);
  return o;
}
}  // namespace detail

inline f64 trimmed_mean(Span xs, f64 proportion) {
  detail::Clean c(xs);
  return detail::mean_v(detail::trimmed_sorted(c.v, proportion));
}
inline f64 trimmed_variance(Span xs, f64 proportion) {
  detail::Clean c(xs);
  return detail::var_v(detail::trimmed_sorted(c.v, proportion), 1.0);
}
inline f64 trimmed_stdev(Span xs, f64 proportion) { return std::sqrt(trimmed_variance(xs, proportion)); }
inline f64 winsorized_mean(Span xs, f64 proportion) {
  detail::Clean c(xs);
  return detail::mean_v(detail::winsorized_sorted(c.v, proportion));
}
inline f64 winsorized_variance(Span xs, f64 proportion) {
  detail::Clean c(xs);
  return detail::var_v(detail::winsorized_sorted(c.v, proportion), 1.0);
}
inline f64 winsorized_stdev(Span xs, f64 proportion) { return std::sqrt(winsorized_variance(xs, proportion)); }
inline f64 truncated_mean(Span xs, f64 lower, f64 upper) {
  detail::Clean c(xs);
  return detail::mean_v(detail::truncated_values(c.v, lower, upper));
}
inline f64 truncated_variance(Span xs, f64 lower, f64 upper) {
  detail::Clean c(xs);
  return detail::var_v(detail::truncated_values(c.v, lower, upper), 1.0);
}
inline f64 truncated_stdev(Span xs, f64 lower, f64 upper) { return std::sqrt(truncated_variance(xs, lower, upper)); }

// ---------------------------------------------------------------------------------------------------------------
// Quantiles
// ---------------------------------------------------------------------------------------------------------------

inline f64 quantile(Span xs, f64 q, i64 method) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  return detail::quantile_sorted(detail::sorted_copy(c.v), q, static_cast<int>(method));
}
inline f64 percentile(Span xs, f64 p, i64 method) { return quantile(xs, p / 100.0, method); }
inline Vec quantiles(Span xs, Span qs, i64 method) {
  detail::Clean c(xs);
  if (c.v.empty()) return {};
  const Vec s = detail::sorted_copy(c.v);
  Vec out;
  out.reserve(qs.size());
  for (f64 q : qs) out.push_back(detail::quantile_sorted(s, q, static_cast<int>(method)));
  return out;
}
inline Vec percentiles(Span xs, Span ps, i64 method) {
  Vec q(ps.begin(), ps.end());
  for (f64& d : q) d /= 100.0;
  return quantiles(xs, q, method);
}
inline std::tuple<f64, f64, f64> quartiles(Span xs, i64 method) {
  const Vec q = quantiles(xs, Vec{0.25, 0.5, 0.75}, method);
  if (q.empty()) return {NaN, NaN, NaN};
  return {q[0], q[1], q[2]};
}
inline std::tuple<f64, f64, f64, f64, f64> five_number_summary(Span xs, i64 method) {
  detail::Clean c(xs);
  if (c.v.empty()) return {NaN, NaN, NaN, NaN, NaN};
  const Vec s = detail::sorted_copy(c.v);
  const int m = static_cast<int>(method);
  return {s.front(), detail::quantile_sorted(s, 0.25, m), detail::quantile_sorted(s, 0.5, m),
          detail::quantile_sorted(s, 0.75, m), s.back()};
}
inline Vec deciles(Span xs, i64 method) {
  Vec q;
  for (int i = 1; i <= 9; ++i) q.push_back(i / 10.0);
  return quantiles(xs, q, method);
}
inline Vec quintiles(Span xs, i64 method) { return quantiles(xs, Vec{0.2, 0.4, 0.6, 0.8}, method); }
inline f64 iqr(Span xs, i64 method) {
  const Vec q = quantiles(xs, Vec{0.25, 0.75}, method);
  return q.empty() ? NaN : q[1] - q[0];
}
inline f64 interquartile_mean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  const f64 lo = detail::quantile_sorted(s, 0.25, 7), hi = detail::quantile_sorted(s, 0.75, 7);
  return detail::mean_v(detail::truncated_values(s, lo, hi));
}
inline f64 quartile_coefficient_of_dispersion(Span xs) {
  const Vec q = quantiles(xs, Vec{0.25, 0.75}, 7);
  return q.empty() ? NaN : (q[1] - q[0]) / (q[1] + q[0]);
}

// ---------------------------------------------------------------------------------------------------------------
// Relative spread, absolute deviations, standard errors
// ---------------------------------------------------------------------------------------------------------------

inline f64 coefficient_of_variation(Span xs, i64 ddof) {
  detail::Clean c(xs);
  return std::sqrt(detail::var_v(c.v, static_cast<f64>(ddof))) / detail::mean_v(c.v);
}
inline f64 index_of_dispersion(Span xs) {
  detail::Clean c(xs);
  return detail::var_v(c.v, 1.0) / detail::mean_v(c.v);
}
inline f64 mean_absolute_deviation(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const f64 m = detail::mean_v(c.v);
  detail::KSum k;
  for (f64 d : c.v) k.add(std::fabs(d - m));
  return k.get() / static_cast<f64>(c.v.size());
}
inline f64 mean_deviation_from_median(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const f64 m = detail::median_v(c.v);
  detail::KSum k;
  for (f64 d : c.v) k.add(std::fabs(d - m));
  return k.get() / static_cast<f64>(c.v.size());
}
inline f64 se_proportion(f64 p, i64 n) { return (n > 0 && p >= 0.0 && p <= 1.0) ? std::sqrt(p * (1.0 - p) / static_cast<f64>(n)) : NaN; }
inline f64 se_stdev(f64 s, i64 n) { return n > 1 ? s / std::sqrt(2.0 * static_cast<f64>(n - 1)) : NaN; }
inline f64 se_skewness(i64 n) {
  const f64 m = static_cast<f64>(n);
  return n > 2 ? std::sqrt(6.0 * m * (m - 1.0) / ((m - 2.0) * (m + 1.0) * (m + 3.0))) : NaN;
}
inline f64 se_kurtosis(i64 n) {
  const f64 m = static_cast<f64>(n);
  return n > 3 ? 2.0 * se_skewness(n) * std::sqrt((m * m - 1.0) / ((m - 3.0) * (m + 5.0))) : NaN;
}
inline f64 se_correlation(f64 r, i64 n) { return (n > 2 && std::fabs(r) <= 1.0) ? std::sqrt((1.0 - r * r) / static_cast<f64>(n - 2)) : NaN; }
inline f64 se_median(Span xs) {
  detail::Clean c(xs);
  return std::sqrt(detail::var_v(c.v, 1.0) / static_cast<f64>(c.v.size()) * 1.5707963267948966);
}
inline std::tuple<i64, f64, f64, f64, f64, f64, f64, f64> summary_stats(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return {0, NaN, NaN, NaN, NaN, NaN, NaN, NaN};
  const Vec s = detail::sorted_copy(c.v);
  return {static_cast<i64>(s.size()),
          detail::mean_v(s),
          std::sqrt(detail::var_v(s, 1.0)),
          s.front(),
          detail::quantile_sorted(s, 0.25, 7),
          detail::quantile_sorted(s, 0.5, 7),
          detail::quantile_sorted(s, 0.75, 7),
          s.back()};
}

// L-moments from the unbiased probability-weighted moments b0..b3.
inline f64 l_moment(Span xs, i64 r) {
  detail::Clean c(xs);
  const i64 n = static_cast<i64>(c.v.size());
  if (r < 1 || r > 4 || n < r) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  f64 b[4] = {0, 0, 0, 0};
  for (int k = 0; k < r; ++k) {
    detail::KSum acc;
    for (i64 j = k + 1; j <= n; ++j) {
      f64 w = 1.0;
      for (int m = 1; m <= k; ++m) w *= static_cast<f64>(j - m) / static_cast<f64>(n - m);
      acc.add(w * s[static_cast<std::size_t>(j - 1)]);
    }
    b[k] = acc.get() / static_cast<f64>(n);
  }
  switch (r) {
    case 1: return b[0];
    case 2: return 2 * b[1] - b[0];
    case 3: return 6 * b[2] - 6 * b[1] + b[0];
    default: return 20 * b[3] - 30 * b[2] + 12 * b[1] - b[0];
  }
}
inline f64 l_skewness(Span xs) { return l_moment(xs, 3) / l_moment(xs, 2); }
inline f64 l_kurtosis(Span xs) { return l_moment(xs, 4) / l_moment(xs, 2); }

// ---------------------------------------------------------------------------------------------------------------
// Entropy and divergences
// ---------------------------------------------------------------------------------------------------------------

inline f64 entropy(Span counts, f64 base) {
  detail::Clean c(counts);
  return detail::entropy_counts(c.v, base);
}
inline f64 entropy_samples(Span xs, i64 bins, f64 base) {
  detail::Clean c(xs);
  if (c.v.empty() || bins < 1) return NaN;
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  const std::vector<i64> h = detail::hist_counts(c.v, bins, *mm.first, *mm.second);
  if (h.empty()) return NaN;
  Vec cnt(h.begin(), h.end());
  return detail::entropy_counts(cnt, base);
}
inline f64 entropy_values(Span xs, f64 base) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  Vec cnt;
  for (std::size_t i = 0; i < s.size();) {
    std::size_t j = i;
    while (j < s.size() && s[j] == s[i]) ++j;
    cnt.push_back(static_cast<f64>(j - i));
    i = j;
  }
  return detail::entropy_counts(cnt, base);
}
inline f64 kl_divergence(Span p, Span q, f64 base) {
  detail::Probs pr(p, q);
  if (!pr.ok) return NaN;
  return detail::kl_nats(pr.p, pr.q) / detail::log_base(base);
}
inline f64 cross_entropy(Span p, Span q, f64 base) {
  detail::Probs pr(p, q);
  if (!pr.ok) return NaN;
  detail::KSum k;
  for (std::size_t i = 0; i < pr.p.size(); ++i) {
    if (pr.p[i] <= 0.0) continue;
    if (pr.q[i] <= 0.0) return Inf;
    k.add(-pr.p[i] * std::log(pr.q[i]));
  }
  return k.get() / detail::log_base(base);
}
inline f64 js_divergence(Span p, Span q, f64 base) {
  detail::Probs pr(p, q);
  if (!pr.ok) return NaN;
  Vec m(pr.p.size());
  for (std::size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (pr.p[i] + pr.q[i]);
  return 0.5 * (detail::kl_nats(pr.p, m) + detail::kl_nats(pr.q, m)) / detail::log_base(base);
}
inline f64 renyi_entropy(Span counts, f64 alpha, f64 base) {
  detail::Clean c(counts);
  f64 tot = 0.0;
  for (f64 d : c.v) {
    if (!(d >= 0.0)) return NaN;
    tot += d;
  }
  if (!(tot > 0.0) || !(alpha >= 0.0)) return NaN;
  if (alpha == 1.0) return detail::entropy_counts(c.v, base);
  const f64 lb = detail::log_base(base);
  if (alpha == 0.0) {
    f64 k = 0;
    for (f64 d : c.v) k += (d > 0.0);
    return std::log(k) / lb;
  }
  if (std::isinf(alpha)) return -std::log(*std::max_element(c.v.begin(), c.v.end()) / tot) / lb;
  detail::KSum k;
  for (f64 d : c.v)
    if (d > 0.0) k.add(std::pow(d / tot, alpha));
  return std::log(k.get()) / (1.0 - alpha) / lb;
}

// ---------------------------------------------------------------------------------------------------------------
// Inequality and concentration (non-negative data)
// ---------------------------------------------------------------------------------------------------------------

inline f64 gini(Span xs, bool corrected) {
  detail::Clean c(xs);
  const std::size_t n = c.v.size();
  if (n == 0) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  if (s[0] < 0.0) return NaN;
  detail::KSum num, tot;
  for (std::size_t i = 0; i < n; ++i) {
    num.add((2.0 * static_cast<f64>(i + 1) - static_cast<f64>(n) - 1.0) * s[i]);
    tot.add(s[i]);
  }
  if (!(tot.get() > 0.0)) return NaN;
  const f64 g = num.get() / (static_cast<f64>(n) * tot.get());
  return corrected ? (n > 1 ? g * static_cast<f64>(n) / static_cast<f64>(n - 1) : NaN) : g;
}
inline f64 gini_mean_difference(Span xs) {
  detail::Clean c(xs);
  const std::size_t n = c.v.size();
  if (n < 2) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  detail::KSum k;
  for (std::size_t i = 0; i < n; ++i) k.add((2.0 * static_cast<f64>(i + 1) - static_cast<f64>(n) - 1.0) * s[i]);
  return 2.0 * k.get() / (static_cast<f64>(n) * static_cast<f64>(n - 1));
}
inline f64 theil_t(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const f64 m = detail::mean_v(c.v);
  if (!(m > 0.0)) return NaN;
  detail::KSum k;
  for (f64 d : c.v) {
    if (d < 0.0) return NaN;
    if (d > 0.0) k.add(d / m * std::log(d / m));
  }
  return k.get() / static_cast<f64>(c.v.size());
}
inline f64 theil_l(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const f64 m = detail::mean_v(c.v);
  detail::KSum k;
  for (f64 d : c.v) {
    if (!(d > 0.0)) return NaN;
    k.add(std::log(m / d));
  }
  return k.get() / static_cast<f64>(c.v.size());
}
inline f64 atkinson(Span xs, f64 epsilon) {
  detail::Clean c(xs);
  if (c.v.empty() || !(epsilon >= 0.0)) return NaN;
  const f64 m = detail::mean_v(c.v);
  if (!(m > 0.0)) return NaN;
  for (f64 d : c.v)
    if (d < 0.0) return NaN;
  if (epsilon == 1.0) return 1.0 - geometric_mean(c.v) / m;
  detail::KSum k;
  const f64 e = 1.0 - epsilon;
  for (f64 d : c.v) k.add(std::pow(d, e));
  return 1.0 - std::pow(k.get() / static_cast<f64>(c.v.size()), 1.0 / e) / m;
}
inline Vec lorenz_curve(Span xs) {
  detail::Clean c(xs);
  return detail::lorenz_cum(detail::sorted_copy(c.v));
}
inline f64 concentration_ratio(Span xs, i64 k) {
  detail::Clean c(xs);
  if (c.v.empty() || k < 1) return NaN;
  Vec s = detail::sorted_copy(c.v);
  if (s[0] < 0.0) return NaN;
  const std::size_t kk = std::min<std::size_t>(static_cast<std::size_t>(k), s.size());
  const f64 tot = detail::ksum(s);
  if (!(tot > 0.0)) return NaN;
  return detail::ksum(Span(s).subspan(s.size() - kk)) / tot;
}
inline f64 herfindahl_index(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  for (f64 d : c.v)
    if (d < 0.0) return NaN;
  const f64 tot = detail::ksum(c.v);
  if (!(tot > 0.0)) return NaN;
  return sum_of_squares(c.v) / (tot * tot);
}
inline f64 hoover_index(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  for (f64 d : c.v)
    if (d < 0.0) return NaN;
  const f64 tot = detail::ksum(c.v);
  if (!(tot > 0.0)) return NaN;
  const f64 eq = 1.0 / static_cast<f64>(c.v.size());
  detail::KSum k;
  for (f64 d : c.v) k.add(std::fabs(d / tot - eq));
  return 0.5 * k.get();
}
inline f64 palma_ratio(Span xs) {
  const Vec cum = lorenz_curve(xs);
  if (cum.empty()) return NaN;
  return (1.0 - detail::lorenz_at(cum, 0.9)) / detail::lorenz_at(cum, 0.4);
}
inline f64 quintile_share_ratio(Span xs) {
  const Vec cum = lorenz_curve(xs);
  if (cum.empty()) return NaN;
  return (1.0 - detail::lorenz_at(cum, 0.8)) / detail::lorenz_at(cum, 0.2);
}

}  // namespace scrub::math::stats
