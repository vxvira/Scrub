// Scrub math: robust location/scale estimators, robust shape measures and outlier detection.
// Series aggregates skip NaN; invalid input returns NaN or an empty series.
#pragma once
#include "stats_desc.hpp"

namespace scrub::math::stats {

inline constexpr f64 mad_to_sigma = 1.4826022185056018;  // 1 / Phi^-1(0.75): MAD -> sigma for normal data
inline constexpr f64 iqr_to_sigma = 1.3489795003921634;  // 2 * Phi^-1(0.75): IQR -> sigma for normal data
inline constexpr f64 z75 = 0.6744897501960817;           // Phi^-1(0.75)

namespace detail {

inline f64 mad_raw(Span v, f64 med) {
  Vec d(v.size());
  for (std::size_t i = 0; i < v.size(); ++i) d[i] = std::fabs(v[i] - med);
  return median_v(d);
}

// Number of Walsh sums s_i + s_j (i <= j) that are <= t2, for ascending s.
inline i64 walsh_count_le(const Vec& s, f64 t2) {
  const i64 n = static_cast<i64>(s.size());
  i64 cnt = 0, j = n - 1;
  for (i64 i = 0; i < n; ++i) {
    while (j >= 0 && s[static_cast<std::size_t>(i)] + s[static_cast<std::size_t>(j)] > t2) --j;
    if (j < i) break;
    cnt += j - i + 1;
  }
  return cnt;
}
// k-th smallest Walsh sum (1-based) by bisection over doubles; exact because sums are doubles.
inline f64 walsh_kth_sum(const Vec& s, i64 k) {
  f64 lo = std::nextafter(2.0 * s.front(), -Inf), hi = 2.0 * s.back();
  for (int it = 0; it < 2200; ++it) {
    const f64 mid = lo * 0.5 + hi * 0.5;
    if (!(mid > lo) || !(mid < hi)) break;
    (walsh_count_le(s, mid) >= k ? hi : lo) = mid;
  }
  return hi;
}

// Indices (into the original series) of the non-NaN values, ascending by value (stable).
inline std::vector<std::size_t> order_valid(Span x) {
  std::vector<std::size_t> idx;
  idx.reserve(x.size());
  for (std::size_t i = 0; i < x.size(); ++i)
    if (x[i] == x[i]) idx.push_back(i);
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return x[a] < x[b]; });
  return idx;
}

inline std::vector<i64> flags_where(Span x, f64 lo, f64 hi) {
  std::vector<i64> f(x.size(), 0);
  for (std::size_t i = 0; i < x.size(); ++i) f[i] = (x[i] < lo || x[i] > hi) ? 1 : 0;  // NaN compares false
  return f;
}

}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------
// Robust location and scale
// ---------------------------------------------------------------------------------------------------------------

inline f64 median_abs_deviation(Span xs, f64 scale) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  return scale * detail::mad_raw(c.v, detail::median_v(c.v));
}
inline f64 robust_stdev(Span xs) { return median_abs_deviation(xs, mad_to_sigma); }
inline f64 iqr_scale(Span xs) { return iqr(xs, 7) / iqr_to_sigma; }

inline f64 biweight_location(Span xs, f64 c) {
  detail::Clean cl(xs);
  if (cl.v.empty() || !(c > 0.0)) return NaN;
  const f64 m = detail::median_v(cl.v), mad = detail::mad_raw(cl.v, m);
  if (mad == 0.0) return m;
  detail::KSum num, den;
  for (f64 x : cl.v) {
    const f64 u = (x - m) / (c * mad);
    if (std::fabs(u) < 1.0) {
      const f64 w = (1.0 - u * u) * (1.0 - u * u);
      num.add((x - m) * w);
      den.add(w);
    }
  }
  return m + num.get() / den.get();
}
inline f64 biweight_midvariance(Span xs, f64 c) {
  detail::Clean cl(xs);
  if (cl.v.empty() || !(c > 0.0)) return NaN;
  const f64 m = detail::median_v(cl.v), mad = detail::mad_raw(cl.v, m);
  if (mad == 0.0) return 0.0;
  detail::KSum num, den;
  for (f64 x : cl.v) {
    const f64 d = x - m, u = d / (c * mad);
    if (std::fabs(u) < 1.0) {
      const f64 q = 1.0 - u * u;
      num.add(d * d * q * q * q * q);
      den.add(q * (1.0 - 5.0 * u * u));
    }
  }
  const f64 dd = den.get();
  return static_cast<f64>(cl.v.size()) * num.get() / (dd * dd);
}
inline f64 biweight_scale(Span xs, f64 c) { return std::sqrt(biweight_midvariance(xs, c)); }

inline f64 huber_location(Span xs, f64 k) {
  detail::Clean cl(xs);
  if (cl.v.empty() || !(k > 0.0)) return NaN;
  f64 mu = detail::median_v(cl.v);
  const f64 s = mad_to_sigma * detail::mad_raw(cl.v, mu);
  if (!(s > 0.0)) return mu;
  for (int it = 0; it < 500; ++it) {
    detail::KSum num, den;
    for (f64 x : cl.v) {
      const f64 r = std::fabs(x - mu) / s;
      const f64 w = r <= k ? 1.0 : k / r;
      num.add(w * x);
      den.add(w);
    }
    const f64 nm = num.get() / den.get();
    const bool done = std::fabs(nm - mu) <= 1e-14 * s;
    mu = nm;
    if (done) break;
  }
  return mu;
}
inline f64 trimean(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  return (detail::quantile_sorted(s, 0.25, 7) + 2.0 * detail::quantile_sorted(s, 0.5, 7) + detail::quantile_sorted(s, 0.75, 7)) / 4.0;
}
inline f64 midhinge(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  return (detail::quantile_sorted(s, 0.25, 7) + detail::quantile_sorted(s, 0.75, 7)) / 2.0;
}
inline f64 gastwirth(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  return 0.3 * detail::quantile_sorted(s, 1.0 / 3.0, 7) + 0.4 * detail::quantile_sorted(s, 0.5, 7) +
         0.3 * detail::quantile_sorted(s, 2.0 / 3.0, 7);
}
// Median of all pairwise (Walsh) averages (x_i + x_j) / 2, i <= j.
inline f64 hodges_lehmer(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  const i64 n = static_cast<i64>(s.size());
  const i64 total = n * (n + 1) / 2;
  if (total % 2 == 1) return 0.5 * detail::walsh_kth_sum(s, (total + 1) / 2);
  return 0.25 * (detail::walsh_kth_sum(s, total / 2) + detail::walsh_kth_sum(s, total / 2 + 1));
}
inline f64 median_of_means(Span xs, i64 blocks) {
  detail::Clean c(xs);
  const i64 n = static_cast<i64>(c.v.size());
  if (n == 0 || blocks < 1 || blocks > n) return NaN;
  Vec means;
  means.reserve(static_cast<std::size_t>(blocks));
  i64 pos = 0;
  for (i64 b = 0; b < blocks; ++b) {  // blocks of size n/blocks, the first n%blocks one larger
    const i64 len = n / blocks + (b < n % blocks ? 1 : 0);
    means.push_back(detail::mean_v(c.v.subspan(static_cast<std::size_t>(pos), static_cast<std::size_t>(len))));
    pos += len;
  }
  return detail::median_v(means);
}
// Asymmetric least-squares location: tau = 0.5 gives the mean. Exact piecewise-linear solution.
inline f64 expectile(Span xs, f64 tau) {
  detail::Clean c(xs);
  if (c.v.empty() || !(tau > 0.0 && tau < 1.0)) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  const std::size_t n = s.size();
  f64 total = 0.0;
  for (f64 d : s) total += d;
  f64 lo_sum = 0.0;
  for (std::size_t m = 0; m <= n; ++m) {  // m values below t, n-m above
    const f64 hi_sum = total - lo_sum;
    const f64 t = (tau * hi_sum + (1.0 - tau) * lo_sum) / (tau * static_cast<f64>(n - m) + (1.0 - tau) * static_cast<f64>(m));
    const bool above_lo = (m == 0) || t >= s[m - 1];
    const bool below_hi = (m == n) || t <= s[m];
    if (above_lo && below_hi) return t;
    if (m < n) lo_sum += s[m];
  }
  return NaN;
}

// Robust shape
inline f64 bowley_skewness(Span xs) {
  const Vec q = quantiles(xs, Vec{0.25, 0.5, 0.75}, 7);
  return q.empty() ? NaN : (q[2] + q[0] - 2.0 * q[1]) / (q[2] - q[0]);
}
inline f64 kelly_skewness(Span xs) {
  const Vec q = quantiles(xs, Vec{0.1, 0.5, 0.9}, 7);
  return q.empty() ? NaN : (q[2] + q[0] - 2.0 * q[1]) / (q[2] - q[0]);
}
inline f64 moors_kurtosis(Span xs) {
  Vec p;
  for (int i = 1; i <= 7; ++i) p.push_back(i / 8.0);
  const Vec e = quantiles(xs, p, 7);
  return e.empty() ? NaN : ((e[6] - e[4]) + (e[2] - e[0])) / (e[5] - e[1]);
}
inline f64 pearson_median_skewness(Span xs) {
  detail::Clean c(xs);
  if (c.v.size() < 2) return NaN;
  return 3.0 * (detail::mean_v(c.v) - detail::median_v(c.v)) / std::sqrt(detail::var_v(c.v, 1.0));
}
inline f64 medcouple(Span xs) {
  detail::Clean c(xs);
  Vec y = detail::sorted_copy(c.v);
  if (y.size() < 2) return NaN;
  constexpr std::size_t cap = 8000;  // O(n^2) memory: larger inputs use an evenly spaced subsample of order statistics
  if (y.size() > cap) {
    Vec t(cap);
    for (std::size_t i = 0; i < cap; ++i) t[i] = y[i * (y.size() - 1) / (cap - 1)];
    y.swap(t);
  }
  const std::size_t n = y.size();
  const f64 mf = (n % 2 == 0) ? (y[n / 2 - 1] + y[n / 2]) / 2.0 : y[(n - 1) / 2];
  Vec lower, upper;
  for (f64 d : y) {
    const f64 z = d - mf;
    if (z <= 0.0) lower.push_back(z);
    if (z >= 0.0) upper.push_back(z);
  }
  std::size_t ties = 0;
  for (f64 z : lower) ties += (z == 0.0);
  Vec h;
  h.reserve(upper.size() * lower.size());
  for (std::size_t a = 0; a < upper.size(); ++a)
    for (std::size_t b = 0; b < lower.size(); ++b) {
      f64 v;
      if (a < ties && b >= lower.size() - ties) {
        const long d = static_cast<long>(a) + static_cast<long>(b - (lower.size() - ties)) - static_cast<long>(ties - 1);
        v = d > 0 ? 1.0 : (d < 0 ? -1.0 : 0.0);
      } else {
        const f64 den = upper[a] - lower[b];
        v = (upper[a] == 0.0 && lower[b] == 0.0) ? 0.0 : (upper[a] + lower[b]) / den;
      }
      h.push_back(v);
    }
  return detail::median_v(h);
}

inline f64 percentile_range(Span xs, f64 lower, f64 upper) {
  const Vec q = quantiles(xs, Vec{lower / 100.0, upper / 100.0}, 7);
  return q.empty() ? NaN : q[1] - q[0];
}
inline f64 interdecile_range(Span xs) { return percentile_range(xs, 10.0, 90.0); }

// ---------------------------------------------------------------------------------------------------------------
// Series-to-series cleaning
// ---------------------------------------------------------------------------------------------------------------

inline Vec winsorize(Span xs, f64 proportion) {
  detail::Clean c(xs);
  if (!(proportion >= 0.0 && proportion < 0.5) || c.v.empty()) return {};
  const Vec s = detail::sorted_copy(c.v);
  const std::size_t k = static_cast<std::size_t>(proportion * static_cast<f64>(s.size()));
  const f64 lo = s[k], hi = s[s.size() - k - 1];
  Vec out(xs.begin(), xs.end());
  for (f64& d : out)
    if (d == d) d = std::min(std::max(d, lo), hi);
  return out;
}
inline Vec clip_to_percentiles(Span xs, f64 lower, f64 upper) {
  if (!(lower >= 0.0 && upper <= 100.0 && lower <= upper)) return {};
  const Vec q = quantiles(xs, Vec{lower / 100.0, upper / 100.0}, 7);
  if (q.empty()) return {};
  Vec out(xs.begin(), xs.end());
  for (f64& d : out)
    if (d == d) d = std::min(std::max(d, q[0]), q[1]);
  return out;
}
inline Vec trim_values(Span xs, f64 proportion) {
  if (!(proportion >= 0.0 && proportion < 0.5)) return {};
  const auto idx = detail::order_valid(xs);
  const std::size_t k = static_cast<std::size_t>(proportion * static_cast<f64>(idx.size()));
  if (idx.empty() || 2 * k >= idx.size()) return {};
  std::vector<char> drop(xs.size(), 0);
  for (std::size_t i = 0; i < k; ++i) drop[idx[i]] = drop[idx[idx.size() - 1 - i]] = 1;
  Vec out;
  for (std::size_t i = 0; i < xs.size(); ++i)
    if (xs[i] == xs[i] && !drop[i]) out.push_back(xs[i]);
  return out;
}

// ---------------------------------------------------------------------------------------------------------------
// Outliers
// ---------------------------------------------------------------------------------------------------------------

inline std::tuple<f64, f64> tukey_fences(Span xs, f64 k) {
  const Vec q = quantiles(xs, Vec{0.25, 0.75}, 7);
  if (q.empty() || !(k >= 0.0)) return {NaN, NaN};
  const f64 r = q[1] - q[0];
  return {q[0] - k * r, q[1] + k * r};
}
inline std::vector<i64> iqr_outlier_flags(Span xs, f64 k) {
  const auto [lo, hi] = tukey_fences(xs, k);
  if (lo != lo) return {};
  return detail::flags_where(xs, lo, hi);
}
inline i64 iqr_outlier_count(Span xs, f64 k) {
  i64 n = 0;
  for (i64 f : iqr_outlier_flags(xs, k)) n += f;
  return n;
}
inline Vec remove_outliers_iqr(Span xs, f64 k) {
  const auto [lo, hi] = tukey_fences(xs, k);
  if (lo != lo) return {};
  Vec out;
  for (f64 d : xs)
    if (d >= lo && d <= hi) out.push_back(d);
  return out;
}
inline std::vector<i64> zscore_outlier_flags(Span xs, f64 threshold) {
  detail::Clean c(xs);
  if (c.v.size() < 2 || !(threshold >= 0.0)) return {};
  const f64 m = detail::mean_v(c.v), s = std::sqrt(detail::var_v(c.v, 1.0));
  if (detail::negligible(s, m)) return std::vector<i64>(xs.size(), 0);
  std::vector<i64> f(xs.size(), 0);
  for (std::size_t i = 0; i < xs.size(); ++i) f[i] = (std::fabs(xs[i] - m) / s > threshold) ? 1 : 0;
  return f;
}
inline Vec remove_outliers_zscore(Span xs, f64 threshold) {
  const auto f = zscore_outlier_flags(xs, threshold);
  Vec out;
  for (std::size_t i = 0; i < f.size(); ++i)
    if (xs[i] == xs[i] && !f[i]) out.push_back(xs[i]);
  return out;
}
// Iglewicz-Hoaglin modified z-score 0.6745 (x - median) / MAD; falls back to 1.253314 * meanAD when MAD is 0.
inline Vec modified_zscore(Span xs) {
  detail::Clean c(xs);
  if (c.v.empty()) return {};
  const f64 med = detail::median_v(c.v), mad = detail::mad_raw(c.v, med);
  f64 scale;
  if (mad > 0.0) {
    scale = mad / z75;
  } else {
    detail::KSum k;
    for (f64 d : c.v) k.add(std::fabs(d - med));
    scale = 1.2533141373155001 * k.get() / static_cast<f64>(c.v.size());
  }
  Vec out(xs.size());
  for (std::size_t i = 0; i < xs.size(); ++i) out[i] = scale > 0.0 ? (xs[i] - med) / scale : (xs[i] == med ? 0.0 : NaN);
  return out;
}
inline std::vector<i64> modified_zscore_flags(Span xs, f64 threshold) {
  const Vec z = modified_zscore(xs);
  if (z.empty()) return {};
  std::vector<i64> f(z.size(), 0);
  for (std::size_t i = 0; i < z.size(); ++i) f[i] = (std::fabs(z[i]) > threshold) ? 1 : 0;
  return f;
}
namespace detail {
// Centered window [i-k, i+k] clipped at the ends; NaN excluded. Returns (median, MAD) of the window.
inline std::pair<f64, f64> window_med_mad(Span x, std::size_t i, std::size_t k) {
  const std::size_t lo = i > k ? i - k : 0, hi = std::min(x.size(), i + k + 1);
  Vec w;
  for (std::size_t j = lo; j < hi; ++j)
    if (x[j] == x[j]) w.push_back(x[j]);
  if (w.empty()) return {NaN, NaN};
  const f64 m = median_v(w);
  return {m, mad_raw(w, m)};
}
}  // namespace detail
inline std::vector<i64> hampel_flags(Span xs, i64 half_window, f64 nsigma) {
  if (half_window < 1 || !(nsigma >= 0.0)) return {};
  std::vector<i64> f(xs.size(), 0);
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (xs[i] != xs[i]) continue;
    const auto [m, mad] = detail::window_med_mad(xs, i, static_cast<std::size_t>(half_window));
    f[i] = std::fabs(xs[i] - m) > nsigma * mad_to_sigma * mad ? 1 : 0;
  }
  return f;
}
inline Vec hampel_filter(Span xs, i64 half_window, f64 nsigma) {
  if (half_window < 1 || !(nsigma >= 0.0)) return {};
  Vec out(xs.begin(), xs.end());
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (xs[i] != xs[i]) continue;
    const auto [m, mad] = detail::window_med_mad(xs, i, static_cast<std::size_t>(half_window));
    if (std::fabs(xs[i] - m) > nsigma * mad_to_sigma * mad) out[i] = m;
  }
  return out;
}
inline f64 grubbs_statistic(Span xs) {
  detail::Clean c(xs);
  if (c.v.size() < 3) return NaN;
  const f64 m = detail::mean_v(c.v), s = std::sqrt(detail::var_v(c.v, 1.0));
  if (detail::negligible(s, m)) return NaN;
  f64 mx = 0.0;
  for (f64 d : c.v) mx = std::max(mx, std::fabs(d - m));
  return mx / s;
}
inline f64 dixon_q(Span xs) {
  detail::Clean c(xs);
  if (c.v.size() < 3) return NaN;
  const Vec s = detail::sorted_copy(c.v);
  const f64 range = s.back() - s.front();
  if (!(range > 0.0)) return NaN;
  const std::size_t n = s.size();
  return std::max((s[1] - s[0]) / range, (s[n - 1] - s[n - 2]) / range);
}

}  // namespace scrub::math::stats
