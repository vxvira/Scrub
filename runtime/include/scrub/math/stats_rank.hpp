// Scrub math: ranks, percentile ranks, binning, empirical CDF and rank-based normal scores.
// Missing values (NaN) are excluded from ranking and keep a NaN (or 0 / -1 for integer outputs) in their slot.
#pragma once
#include "stats_desc.hpp"

#include <string>

namespace scrub::math::stats {

namespace detail {

// Standard normal quantile: Abramowitz-Stegun 26.2.23 start refined by Halley steps on erfc (full double accuracy).
inline f64 norm_ppf(f64 p) {
  if (!(p > 0.0 && p < 1.0)) return p == 0.0 ? -Inf : (p == 1.0 ? Inf : NaN);
  const bool upper = p > 0.5;
  const f64 q = upper ? 1.0 - p : p;
  const f64 t = std::sqrt(-2.0 * std::log(q));
  f64 x = -(t - (2.515517 + 0.802853 * t + 0.010328 * t * t) / (1.0 + 1.432788 * t + 0.189269 * t * t + 0.001308 * t * t * t));
  if (q >= 1e-300)
    for (int i = 0; i < 4; ++i) {
      const f64 e = 0.5 * std::erfc(-x / 1.4142135623730951) - q;
      const f64 u = e * 2.5066282746310002 * std::exp(0.5 * x * x);
      x -= u / (1.0 + 0.5 * x * u);
    }
  return upper ? -x : x;
}

enum class RankMethod { Average, Min, Max, Dense, Ordinal };

// Ranks (1-based) of the non-NaN entries; NaN entries stay NaN.
inline Vec rank_impl(Span x, RankMethod m, bool descending) {
  Vec out(x.size(), NaN);
  std::vector<std::size_t> idx;
  idx.reserve(x.size());
  for (std::size_t i = 0; i < x.size(); ++i)
    if (x[i] == x[i]) idx.push_back(i);
  if (descending)
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return x[a] > x[b]; });
  else
    std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return x[a] < x[b]; });
  f64 dense = 0.0;
  for (std::size_t i = 0; i < idx.size();) {
    std::size_t j = i;
    while (j < idx.size() && x[idx[j]] == x[idx[i]]) ++j;
    dense += 1.0;
    for (std::size_t k = i; k < j; ++k) {
      switch (m) {
        case RankMethod::Average: out[idx[k]] = 0.5 * static_cast<f64>(i + 1 + j); break;
        case RankMethod::Min: out[idx[k]] = static_cast<f64>(i + 1); break;
        case RankMethod::Max: out[idx[k]] = static_cast<f64>(j); break;
        case RankMethod::Dense: out[idx[k]] = dense; break;
        case RankMethod::Ordinal: out[idx[k]] = static_cast<f64>(k + 1); break;
      }
    }
    i = j;
  }
  return out;
}

inline bool parse_method(std::string_view s, RankMethod& m) {
  if (s == "average") m = RankMethod::Average;
  else if (s == "min") m = RankMethod::Min;
  else if (s == "max") m = RankMethod::Max;
  else if (s == "dense") m = RankMethod::Dense;
  else if (s == "ordinal") m = RankMethod::Ordinal;
  else return false;
  return true;
}

// Equal-width edges (numpy.histogram_bin_edges): bins+1 values over [lo, hi].
inline Vec linear_edges(f64 lo, f64 hi, i64 bins) {
  if (lo == hi) {
    lo -= 0.5;
    hi += 0.5;
  }
  Vec e(static_cast<std::size_t>(bins) + 1);
  const f64 step = (hi - lo) / static_cast<f64>(bins);
  for (i64 i = 0; i < bins; ++i) e[static_cast<std::size_t>(i)] = static_cast<f64>(i) * step + lo;
  e[static_cast<std::size_t>(bins)] = hi;
  return e;
}
// Bin of x: number of interior edges <= x (left-closed bins, last bin closed). -1 for NaN.
inline i64 bin_of(const Vec& edges, f64 x) {
  if (x != x) return -1;
  return static_cast<i64>(std::upper_bound(edges.begin() + 1, edges.end() - 1, x) - (edges.begin() + 1));
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------
// Ranks
// ---------------------------------------------------------------------------------------------------------------

inline Vec rank(Span xs, std::string_view method, bool descending) {
  detail::RankMethod m;
  if (!detail::parse_method(method, m)) return {};
  return detail::rank_impl(xs, m, descending);
}
inline Vec rank_average(Span xs) { return detail::rank_impl(xs, detail::RankMethod::Average, false); }
inline Vec rank_min(Span xs) { return detail::rank_impl(xs, detail::RankMethod::Min, false); }
inline Vec rank_max(Span xs) { return detail::rank_impl(xs, detail::RankMethod::Max, false); }
inline Vec rank_dense(Span xs) { return detail::rank_impl(xs, detail::RankMethod::Dense, false); }
inline Vec rank_ordinal(Span xs) { return detail::rank_impl(xs, detail::RankMethod::Ordinal, false); }

inline Vec percent_rank(Span xs) {
  Vec r = detail::rank_impl(xs, detail::RankMethod::Min, false);
  const f64 n = static_cast<f64>(count_valid(xs));
  for (f64& d : r)
    if (d == d) d = n > 1.0 ? (d - 1.0) / (n - 1.0) : 0.0;
  return r;
}
inline Vec cume_dist(Span xs) {
  Vec r = detail::rank_impl(xs, detail::RankMethod::Max, false);
  const f64 n = static_cast<f64>(count_valid(xs));
  for (f64& d : r) d /= n;
  return r;
}
inline f64 ecdf(Span xs, f64 x) {
  detail::Clean c(xs);
  if (c.v.empty() || x != x) return NaN;
  i64 k = 0;
  for (f64 d : c.v) k += (d <= x);
  return static_cast<f64>(k) / static_cast<f64>(c.v.size());
}
namespace detail {
inline f64 pct_from_counts(f64 left, f64 right, f64 n, std::string_view kind) {
  if (kind == "rank") return (left + right + (left < right ? 1.0 : 0.0)) * (50.0 / n);
  if (kind == "weak") return right / n * 100.0;
  if (kind == "strict") return left / n * 100.0;
  if (kind == "mean") return (left + right) * (50.0 / n);
  return NaN;
}
}  // namespace detail
inline f64 percentile_rank(Span xs, f64 x, std::string_view kind) {
  detail::Clean c(xs);
  if (c.v.empty() || x != x) return NaN;
  f64 left = 0, right = 0;
  for (f64 d : c.v) {
    left += (d < x);
    right += (d <= x);
  }
  return detail::pct_from_counts(left, right, static_cast<f64>(c.v.size()), kind);
}
inline Vec percentile_ranks(Span xs, std::string_view kind) {
  detail::Clean c(xs);
  const f64 n = static_cast<f64>(c.v.size());
  if (c.v.empty() || detail::pct_from_counts(0, 0, 1, kind) != detail::pct_from_counts(0, 0, 1, kind)) return {};
  const Vec s = detail::sorted_copy(c.v);
  Vec out(xs.size(), NaN);
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (xs[i] != xs[i]) continue;
    const f64 left = static_cast<f64>(std::lower_bound(s.begin(), s.end(), xs[i]) - s.begin());
    const f64 right = static_cast<f64>(std::upper_bound(s.begin(), s.end(), xs[i]) - s.begin());
    out[i] = detail::pct_from_counts(left, right, n, kind);
  }
  return out;
}
inline i64 count_duplicates(Span xs) { return count_valid(xs) - count_unique(xs); }

// ---------------------------------------------------------------------------------------------------------------
// Rank-based scores
// ---------------------------------------------------------------------------------------------------------------

inline Vec rank_uniform(Span xs) {
  Vec r = rank_average(xs);
  const f64 n = static_cast<f64>(count_valid(xs));
  for (f64& d : r) d = (d - 0.5) / n;
  return r;
}
// Blom normal scores Phi^-1((r - 3/8) / (n + 1/4)).
inline Vec rank_gauss(Span xs) {
  Vec r = rank_average(xs);
  const f64 n = static_cast<f64>(count_valid(xs));
  for (f64& d : r)
    if (d == d) d = detail::norm_ppf((d - 0.375) / (n + 0.25));
  return r;
}
// Van der Waerden scores Phi^-1(r / (n + 1)).
inline Vec van_der_waerden_scores(Span xs) {
  Vec r = rank_average(xs);
  const f64 n = static_cast<f64>(count_valid(xs));
  for (f64& d : r)
    if (d == d) d = detail::norm_ppf(d / (n + 1.0));
  return r;
}

// ---------------------------------------------------------------------------------------------------------------
// Binning
// ---------------------------------------------------------------------------------------------------------------

inline std::vector<i64> ntile(Span xs, i64 tiles) {
  if (tiles < 1) return {};
  const Vec ord = detail::rank_impl(xs, detail::RankMethod::Ordinal, false);
  const i64 n = count_valid(xs);
  if (n == 0) return {};
  const i64 base = n / tiles, extra = n % tiles;
  std::vector<i64> out(xs.size(), 0);
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (ord[i] != ord[i]) continue;
    const i64 r = static_cast<i64>(ord[i]) - 1;
    out[i] = r < extra * (base + 1) ? r / (base + 1) + 1 : extra + (r - extra * (base + 1)) / base + 1;
  }
  return out;
}
inline std::vector<i64> quantile_bins(Span xs, i64 bins) {
  detail::Clean c(xs);
  if (c.v.empty() || bins < 1) return {};
  const Vec s = detail::sorted_copy(c.v);
  Vec edges;
  edges.push_back(s.front());
  for (i64 i = 1; i < bins; ++i) edges.push_back(detail::quantile_sorted(s, static_cast<f64>(i) / static_cast<f64>(bins), 7));
  edges.push_back(s.back());
  std::vector<i64> out(xs.size());
  for (std::size_t i = 0; i < xs.size(); ++i) out[i] = detail::bin_of(edges, xs[i]);
  return out;
}
inline std::vector<i64> equal_width_bins(Span xs, i64 bins) {
  detail::Clean c(xs);
  if (c.v.empty() || bins < 1) return {};
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  if (!std::isfinite(*mm.first) || !std::isfinite(*mm.second)) return {};
  const Vec edges = detail::linear_edges(*mm.first, *mm.second, bins);
  std::vector<i64> out(xs.size());
  for (std::size_t i = 0; i < xs.size(); ++i) out[i] = detail::bin_of(edges, xs[i]);
  return out;
}
inline std::vector<i64> bin_counts(Span xs, i64 bins) {
  detail::Clean c(xs);
  if (c.v.empty() || bins < 1) return {};
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  return detail::hist_counts(c.v, bins, *mm.first, *mm.second);
}
inline Vec bin_edges(Span xs, i64 bins) {
  detail::Clean c(xs);
  if (c.v.empty() || bins < 1) return {};
  const auto mm = std::minmax_element(c.v.begin(), c.v.end());
  if (!std::isfinite(*mm.first) || !std::isfinite(*mm.second)) return {};
  return detail::linear_edges(*mm.first, *mm.second, bins);
}

}  // namespace scrub::math::stats
