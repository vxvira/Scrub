// Distances, similarity kernels, time-series alignment (DTW, Frechet, LCSS, EDR), pairwise matrices, k-nearest-neighbours and kernel density estimates.
//
// Conventions (namespace scrub::math::ml)
//  * Vector distances take two series of the same length; an empty input, different lengths or any NaN gives NaN.
//  * Matrices hold one observation per row; the distance between row i and row j uses the same formulas as the vector functions.
//  * Probability distances (hellinger, total variation, bhattacharyya, chi-square) take probability vectors: they are not normalised here and
//    negative entries give NaN.
//  * Ties in nearest-neighbour searches are resolved in favour of the smaller row index; classification ties in favour of the smaller label.
//  * No exceptions, IO or global state; bad arguments give NaN, an empty series / matrix, or int_invalid for integers.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "bits.hpp"

namespace scrub::math::ml {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;

namespace detail {
inline bool pair_ok(Span a, Span b) {
  if (a.empty() || a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (a[i] != a[i] || b[i] != b[i]) return false;
  return true;
}
inline bool clean(Span a) {
  for (const f64 v : a)
    if (v != v) return false;
  return true;
}
inline f64 sq_euclid(Span a, Span b) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
  return s;
}
inline f64 manhattan(Span a, Span b) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += std::fabs(a[i] - b[i]);
  return s;
}
inline f64 chebyshev(Span a, Span b) {
  f64 m = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) m = std::max(m, std::fabs(a[i] - b[i]));
  return m;
}
inline f64 minkowski(Span a, Span b, f64 p) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) s += std::pow(std::fabs(a[i] - b[i]), p);
  return std::pow(s, 1.0 / p);
}
inline f64 canberra(Span a, Span b) {
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const f64 den = std::fabs(a[i]) + std::fabs(b[i]);
    if (den != 0.0) s += std::fabs(a[i] - b[i]) / den;
  }
  return s;
}
inline f64 braycurtis(Span a, Span b) {
  f64 num = 0.0, den = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    num += std::fabs(a[i] - b[i]);
    den += std::fabs(a[i] + b[i]);
  }
  return den == 0.0 ? NaN : num / den;
}
inline f64 clip02(f64 v) { return v < 0.0 ? 0.0 : (v > 2.0 ? 2.0 : v); }
inline f64 cosine(Span a, Span b) {
  f64 ab = 0.0, aa = 0.0, bb = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    ab += a[i] * b[i];
    aa += a[i] * a[i];
    bb += b[i] * b[i];
  }
  if (aa == 0.0 || bb == 0.0) return NaN;
  return clip02(1.0 - ab / std::sqrt(aa * bb));
}
inline f64 correlation(Span a, Span b) {
  const f64 n = static_cast<f64>(a.size());
  f64 ma = 0.0, mb = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    ma += a[i];
    mb += b[i];
  }
  ma /= n;
  mb /= n;
  f64 ab = 0.0, aa = 0.0, bb = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    ab += (a[i] - ma) * (b[i] - mb);
    aa += (a[i] - ma) * (a[i] - ma);
    bb += (b[i] - mb) * (b[i] - mb);
  }
  if (aa == 0.0 || bb == 0.0) return NaN;
  return clip02(1.0 - ab / std::sqrt(aa * bb));
}
inline f64 hamming(Span a, Span b) {
  f64 c = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) c += a[i] != b[i] ? 1.0 : 0.0;
  return c / static_cast<f64>(a.size());
}
inline void tf_counts(Span a, Span b, f64& tt, f64& tf, f64& ft) {
  tt = tf = ft = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const bool x = a[i] != 0.0, y = b[i] != 0.0;
    if (x && y) tt += 1.0;
    else if (x) tf += 1.0;
    else if (y) ft += 1.0;
  }
}
inline f64 jaccard(Span a, Span b) {
  f64 tt, tf, ft;
  tf_counts(a, b, tt, tf, ft);
  const f64 den = tt + tf + ft;
  return den == 0.0 ? 0.0 : (tf + ft) / den;
}
inline f64 dice(Span a, Span b) {
  f64 tt, tf, ft;
  tf_counts(a, b, tt, tf, ft);
  const f64 den = 2.0 * tt + tf + ft;
  return den == 0.0 ? NaN : (tf + ft) / den;
}
// metric code: 0 euclidean, 1 sqeuclidean, 2 cityblock, 3 chebyshev, 4 minkowski, 5 canberra, 6 braycurtis, 7 cosine, 8 correlation, 9 hamming, 10 jaccard, 11 dice
inline int metric_code(std::string_view s) {
  std::string k;
  for (const char c : s) k.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  if (k == "euclidean" || k == "l2") return 0;
  if (k == "sqeuclidean" || k == "squared_euclidean") return 1;
  if (k == "cityblock" || k == "manhattan" || k == "l1") return 2;
  if (k == "chebyshev" || k == "linf") return 3;
  if (k == "minkowski") return 4;
  if (k == "canberra") return 5;
  if (k == "braycurtis") return 6;
  if (k == "cosine") return 7;
  if (k == "correlation") return 8;
  if (k == "hamming") return 9;
  if (k == "jaccard") return 10;
  if (k == "dice") return 11;
  return -1;
}
inline f64 by_code(int code, Span a, Span b, f64 p) {
  switch (code) {
    case 0: return std::sqrt(sq_euclid(a, b));
    case 1: return sq_euclid(a, b);
    case 2: return manhattan(a, b);
    case 3: return chebyshev(a, b);
    case 4: return minkowski(a, b, p);
    case 5: return canberra(a, b);
    case 6: return braycurtis(a, b);
    case 7: return cosine(a, b);
    case 8: return correlation(a, b);
    case 9: return hamming(a, b);
    case 10: return jaccard(a, b);
    default: return dice(a, b);
  }
}
inline Span row_of(const Matrix& m, i64 r) { return Span(m.a.data() + static_cast<std::size_t>(r * m.cols), static_cast<std::size_t>(m.cols)); }
inline bool matrix_ok(const Matrix& m) {
  if (m.rows < 1 || m.cols < 1 || m.a.size() != static_cast<std::size_t>(m.rows * m.cols)) return false;
  return clean(Span(m.a.data(), m.a.size()));
}
inline bool probs_ok(Span p, Span q) {
  if (!pair_ok(p, q)) return false;
  for (std::size_t i = 0; i < p.size(); ++i)
    if (p[i] < 0.0 || q[i] < 0.0) return false;
  return true;
}
}  // namespace detail

// ===============================================================================================================
// Vector distances
// ===============================================================================================================
inline f64 sq_euclidean(Span a, Span b) { return detail::pair_ok(a, b) ? detail::sq_euclid(a, b) : NaN; }
inline f64 manhattan_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::manhattan(a, b) : NaN; }
inline f64 chebyshev_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::chebyshev(a, b) : NaN; }
// (sum |a - b|^p)^(1/p), p > 0 finite (a metric only for p >= 1)
inline f64 minkowski_distance(Span a, Span b, f64 p) {
  if (!detail::pair_ok(a, b) || !(p > 0.0) || !scrub::is_finite(p)) return NaN;
  return detail::minkowski(a, b, p);
}
// sum |a - b| / (|a| + |b|); terms with a zero denominator count as 0
inline f64 canberra_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::canberra(a, b) : NaN; }
// sum |a - b| / sum |a + b|; NaN when the denominator is 0
inline f64 braycurtis_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::braycurtis(a, b) : NaN; }
// 1 - cos(angle), clipped to [0, 2]; NaN if either vector is all zeros
inline f64 cosine_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::cosine(a, b) : NaN; }
// 1 - Pearson correlation, clipped to [0, 2]; NaN if either vector is constant
inline f64 correlation_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::correlation(a, b) : NaN; }
// Jaccard distance of the nonzero patterns: (TF + FT) / (TT + TF + FT); 0 when both are all zeros
inline f64 jaccard_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::jaccard(a, b) : NaN; }
// Dice distance of the nonzero patterns: (TF + FT) / (2 TT + TF + FT); NaN when both are all zeros
inline f64 dice_distance(Span a, Span b) { return detail::pair_ok(a, b) ? detail::dice(a, b) : NaN; }
// fraction of positions where the values differ
inline f64 hamming_fraction(Span a, Span b) { return detail::pair_ok(a, b) ? detail::hamming(a, b) : NaN; }
// standardised Euclidean sqrt(sum (a - b)^2 / var), var > 0 per component
inline f64 seuclidean_distance(Span a, Span b, Span var) {
  if (!detail::pair_ok(a, b) || var.size() != a.size()) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) {
    if (!(var[i] > 0.0) || !scrub::is_finite(var[i])) return NaN;
    s += (a[i] - b[i]) * (a[i] - b[i]) / var[i];
  }
  return std::sqrt(s);
}

namespace detail {
// integral of |F - G|^p over the real line for two empirical distributions (equal weights), then the p-th root
inline f64 cdf_distance(Span u, Span v, int p) {
  Vec a(u.begin(), u.end()), b(v.begin(), v.end());
  std::sort(a.begin(), a.end());
  std::sort(b.begin(), b.end());
  Vec all(a);
  all.insert(all.end(), b.begin(), b.end());
  std::sort(all.begin(), all.end());
  f64 acc = 0.0;
  for (std::size_t i = 0; i + 1 < all.size(); ++i) {
    const f64 dx = all[i + 1] - all[i];
    if (dx == 0.0) continue;
    const f64 fu = static_cast<f64>(std::upper_bound(a.begin(), a.end(), all[i]) - a.begin()) / static_cast<f64>(a.size());
    const f64 fv = static_cast<f64>(std::upper_bound(b.begin(), b.end(), all[i]) - b.begin()) / static_cast<f64>(b.size());
    acc += (p == 1 ? std::fabs(fu - fv) : (fu - fv) * (fu - fv)) * dx;
  }
  return p == 1 ? acc : std::sqrt(acc);
}
}  // namespace detail

// 1-D Wasserstein (earth mover's) distance between two samples (any sizes): the integral of |F_u - F_v|
inline f64 wasserstein_1d(Span u, Span v) {
  if (u.empty() || v.empty() || !detail::clean(u) || !detail::clean(v)) return NaN;
  return detail::cdf_distance(u, v, 1);
}
// energy distance between two samples: sqrt(2) * sqrt(integral of (F_u - F_v)^2)
inline f64 energy_distance(Span u, Span v) {
  if (u.empty() || v.empty() || !detail::clean(u) || !detail::clean(v)) return NaN;
  return std::sqrt(2.0) * detail::cdf_distance(u, v, 2);
}
// sqrt(0.5 sum (sqrt p - sqrt q)^2) for probability vectors
inline f64 hellinger_distance(Span p, Span q) {
  if (!detail::probs_ok(p, q)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) s += (std::sqrt(p[i]) - std::sqrt(q[i])) * (std::sqrt(p[i]) - std::sqrt(q[i]));
  return std::sqrt(0.5 * s);
}
// 0.5 sum |p - q| for probability vectors
inline f64 total_variation_distance(Span p, Span q) {
  if (!detail::probs_ok(p, q)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) s += std::fabs(p[i] - q[i]);
  return 0.5 * s;
}
// -ln sum sqrt(p q) for probability vectors (infinite for disjoint supports)
inline f64 bhattacharyya_distance(Span p, Span q) {
  if (!detail::probs_ok(p, q)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i) s += std::sqrt(p[i] * q[i]);
  return s <= 0.0 ? Inf : -std::log(s);
}
// 0.5 sum (p - q)^2 / (p + q) for non-negative histograms; empty bins (p + q = 0) are skipped
inline f64 chi_square_distance(Span p, Span q) {
  if (!detail::probs_ok(p, q)) return NaN;
  f64 s = 0.0;
  for (std::size_t i = 0; i < p.size(); ++i)
    if (p[i] + q[i] > 0.0) s += (p[i] - q[i]) * (p[i] - q[i]) / (p[i] + q[i]);
  return 0.5 * s;
}

// ===============================================================================================================
// Time-series alignment
// ===============================================================================================================
namespace detail {
// accumulated-cost matrix (n + 1) x (m + 1) with Sakoe-Chiba band half-width w (w < 0: unconstrained; the band is widened to |n - m|)
inline std::vector<f64> dtw_matrix(Span a, Span b, i64 window) {
  const i64 n = static_cast<i64>(a.size()), m = static_cast<i64>(b.size());
  const i64 w = window < 0 ? std::max(n, m) : std::max(window, n > m ? n - m : m - n);
  std::vector<f64> D(static_cast<std::size_t>((n + 1) * (m + 1)), Inf);
  auto at = [&](i64 i, i64 j) -> f64& { return D[static_cast<std::size_t>(i * (m + 1) + j)]; };
  at(0, 0) = 0.0;
  for (i64 i = 1; i <= n; ++i)
    for (i64 j = std::max<i64>(1, i - w); j <= std::min(m, i + w); ++j)
      at(i, j) = std::fabs(a[static_cast<std::size_t>(i - 1)] - b[static_cast<std::size_t>(j - 1)]) + std::min({at(i - 1, j - 1), at(i - 1, j), at(i, j - 1)});
  return D;
}
}  // namespace detail

// dynamic time warping distance with |a_i - b_j| local cost (sum along the optimal warping path); window = Sakoe-Chiba band half-width in
// samples (-1: unconstrained; always at least |len(a) - len(b)|). The series may have different lengths.
inline f64 dtw_distance(Span a, Span b, i64 window = -1) {
  if (a.empty() || b.empty() || !detail::clean(a) || !detail::clean(b)) return NaN;
  const auto D = detail::dtw_matrix(a, b, window);
  return D.back();
}
// optimal DTW path as (indices into a, indices into b), from (0, 0) to (n - 1, m - 1); ties prefer the diagonal step, then the step in a
inline std::tuple<std::vector<std::int64_t>, std::vector<std::int64_t>> dtw_path(Span a, Span b, i64 window = -1) {
  if (a.empty() || b.empty() || !detail::clean(a) || !detail::clean(b)) return {};
  const auto D = detail::dtw_matrix(a, b, window);
  const i64 m = static_cast<i64>(b.size());
  auto at = [&](i64 i, i64 j) { return D[static_cast<std::size_t>(i * (m + 1) + j)]; };
  i64 i = static_cast<i64>(a.size()), j = m;
  std::vector<std::int64_t> pi, pj;
  while (i > 0 && j > 0) {
    pi.push_back(i - 1);
    pj.push_back(j - 1);
    const f64 diag = at(i - 1, j - 1), up = at(i - 1, j), left = at(i, j - 1);
    if (diag <= up && diag <= left) { --i; --j; }
    else if (up <= left) --i;
    else --j;
  }
  std::reverse(pi.begin(), pi.end());
  std::reverse(pj.begin(), pj.end());
  return {pi, pj};
}
// discrete Frechet distance between two 1-D curves (the "dog leash" with |a_i - b_j| distances)
inline f64 discrete_frechet(Span a, Span b) {
  if (a.empty() || b.empty() || !detail::clean(a) || !detail::clean(b)) return NaN;
  const std::size_t n = a.size(), m = b.size();
  std::vector<f64> c(n * m);
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = 0; j < m; ++j) {
      const f64 d = std::fabs(a[i] - b[j]);
      if (i == 0 && j == 0) c[0] = d;
      else if (i == 0) c[j] = std::max(c[j - 1], d);
      else if (j == 0) c[i * m] = std::max(c[(i - 1) * m], d);
      else c[i * m + j] = std::max(std::min({c[(i - 1) * m + j], c[(i - 1) * m + j - 1], c[i * m + j - 1]}), d);
    }
  return c.back();
}
// length of the longest common subsequence where a_i matches b_j when |a_i - b_j| <= eps
inline std::int64_t lcss_length(Span a, Span b, f64 eps) {
  if (a.empty() || b.empty() || !detail::clean(a) || !detail::clean(b) || !(eps >= 0.0)) return scrub::math::int_invalid;
  const std::size_t n = a.size(), m = b.size();
  std::vector<std::int64_t> L((n + 1) * (m + 1), 0);
  for (std::size_t i = 1; i <= n; ++i)
    for (std::size_t j = 1; j <= m; ++j)
      L[i * (m + 1) + j] = std::fabs(a[i - 1] - b[j - 1]) <= eps ? L[(i - 1) * (m + 1) + j - 1] + 1 : std::max(L[(i - 1) * (m + 1) + j], L[i * (m + 1) + j - 1]);
  return L.back();
}
// edit distance on real sequences (EDR): insert / delete cost 1, substitution cost 0 when |a_i - b_j| <= eps else 1
inline std::int64_t edr_distance(Span a, Span b, f64 eps) {
  if (!detail::clean(a) || !detail::clean(b) || !(eps >= 0.0)) return scrub::math::int_invalid;
  const std::size_t n = a.size(), m = b.size();
  std::vector<std::int64_t> E((n + 1) * (m + 1), 0);
  for (std::size_t i = 0; i <= n; ++i) E[i * (m + 1)] = static_cast<std::int64_t>(i);
  for (std::size_t j = 0; j <= m; ++j) E[j] = static_cast<std::int64_t>(j);
  for (std::size_t i = 1; i <= n; ++i)
    for (std::size_t j = 1; j <= m; ++j) {
      const std::int64_t sub = E[(i - 1) * (m + 1) + j - 1] + (std::fabs(a[i - 1] - b[j - 1]) <= eps ? 0 : 1);
      E[i * (m + 1) + j] = std::min({sub, E[(i - 1) * (m + 1) + j] + 1, E[i * (m + 1) + j - 1] + 1});
    }
  return E.back();
}

// ===============================================================================================================
// Pairwise distances, nearest neighbours
// ===============================================================================================================
// condensed distance vector of the rows of m (scipy pdist order: (0,1), (0,2), ..., (1,2), ...). metric: euclidean, sqeuclidean, cityblock
// (manhattan), chebyshev, minkowski (uses p), canberra, braycurtis, cosine, correlation, hamming, jaccard, dice. Unknown metric: empty series.
inline Vec pdist(const Matrix& m, std::string_view metric = "euclidean", f64 p = 2.0) {
  const int code = detail::metric_code(metric);
  if (code < 0 || !detail::matrix_ok(m) || (code == 4 && !(p > 0.0 && scrub::is_finite(p)))) return Vec{};
  Vec out;
  out.reserve(static_cast<std::size_t>(m.rows * (m.rows - 1) / 2));
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = i + 1; j < m.rows; ++j) out.push_back(detail::by_code(code, detail::row_of(m, i), detail::row_of(m, j), p));
  return out;
}
// full distance matrix between the rows of a and the rows of b (same number of columns)
inline Matrix cdist(const Matrix& a, const Matrix& b, std::string_view metric = "euclidean", f64 p = 2.0) {
  const int code = detail::metric_code(metric);
  if (code < 0 || !detail::matrix_ok(a) || !detail::matrix_ok(b) || a.cols != b.cols || (code == 4 && !(p > 0.0 && scrub::is_finite(p)))) return Matrix{};
  Matrix out(a.rows, b.rows, 0.0);
  for (i64 i = 0; i < a.rows; ++i)
    for (i64 j = 0; j < b.rows; ++j) out(i, j) = detail::by_code(code, detail::row_of(a, i), detail::row_of(b, j), p);
  return out;
}
// condensed distance vector -> full symmetric matrix with a zero diagonal (scipy squareform); the length must be n (n - 1) / 2
inline Matrix squareform(Span d) {
  const std::size_t L = d.size();
  std::size_t n = 1;
  while (n * (n - 1) / 2 < L) ++n;
  if (L == 0 || n * (n - 1) / 2 != L) return Matrix{};
  Matrix out(static_cast<i64>(n), static_cast<i64>(n), 0.0);
  std::size_t k = 0;
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = i + 1; j < n; ++j) {
      out(static_cast<i64>(i), static_cast<i64>(j)) = d[k];
      out(static_cast<i64>(j), static_cast<i64>(i)) = d[k];
      ++k;
    }
  return out;
}

namespace detail {
// row indices sorted by distance to query (ties by index)
inline std::vector<std::int64_t> ranked(Span q, const Matrix& data, std::string_view metric, f64 p) {
  const int code = metric_code(metric);
  if (code < 0 || !matrix_ok(data) || static_cast<i64>(q.size()) != data.cols || !clean(q) || (code == 4 && !(p > 0.0 && scrub::is_finite(p)))) return {};
  Vec d(static_cast<std::size_t>(data.rows));
  for (i64 i = 0; i < data.rows; ++i) {
    d[static_cast<std::size_t>(i)] = by_code(code, q, row_of(data, i), p);
    if (d[static_cast<std::size_t>(i)] != d[static_cast<std::size_t>(i)]) return {};
  }
  std::vector<std::int64_t> idx(static_cast<std::size_t>(data.rows));
  for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = static_cast<std::int64_t>(i);
  std::stable_sort(idx.begin(), idx.end(), [&](std::int64_t x, std::int64_t y) { return d[static_cast<std::size_t>(x)] < d[static_cast<std::size_t>(y)]; });
  return idx;
}
}  // namespace detail

// row index of the nearest row of data to the query point (ties: smaller index); int_invalid on bad input
inline std::int64_t nearest_neighbor(Span query, const Matrix& data, std::string_view metric = "euclidean") {
  const auto r = detail::ranked(query, data, metric, 2.0);
  return r.empty() ? scrub::math::int_invalid : r[0];
}
// indices of the k nearest rows of data, nearest first (k is capped at the number of rows)
inline std::vector<std::int64_t> knn_indices(Span query, const Matrix& data, i64 k, std::string_view metric = "euclidean") {
  auto r = detail::ranked(query, data, metric, 2.0);
  if (k < 1 || r.empty()) return {};
  if (static_cast<i64>(r.size()) > k) r.resize(static_cast<std::size_t>(k));
  return r;
}
// majority label among the k nearest rows (ties: smaller label); labels has one entry per row of data
inline std::int64_t knn_classify(Span query, const Matrix& data, std::span<const std::int64_t> labels, i64 k, std::string_view metric = "euclidean") {
  if (static_cast<i64>(labels.size()) != data.rows) return scrub::math::int_invalid;
  const auto r = knn_indices(query, data, k, metric);
  if (r.empty()) return scrub::math::int_invalid;
  std::vector<std::int64_t> lab;
  for (const auto i : r) lab.push_back(labels[static_cast<std::size_t>(i)]);
  std::sort(lab.begin(), lab.end());
  std::int64_t best = lab[0];
  std::size_t best_n = 0, run = 0;
  for (std::size_t i = 0; i < lab.size(); ++i) {
    run = (i > 0 && lab[i] == lab[i - 1]) ? run + 1 : 1;
    if (run > best_n) { best_n = run; best = lab[i]; }
  }
  return best;
}
// mean of y over the k nearest rows
inline f64 knn_regress(Span query, const Matrix& data, Span y, i64 k, std::string_view metric = "euclidean") {
  if (static_cast<i64>(y.size()) != data.rows || !detail::clean(y)) return NaN;
  const auto r = knn_indices(query, data, k, metric);
  if (r.empty()) return NaN;
  f64 s = 0.0;
  for (const auto i : r) s += y[static_cast<std::size_t>(i)];
  return s / static_cast<f64>(r.size());
}

// ===============================================================================================================
// Kernels
// ===============================================================================================================
// exp(-gamma |a - b|^2)
inline f64 rbf_kernel(Span a, Span b, f64 gamma) {
  if (!detail::pair_ok(a, b) || !(gamma >= 0.0)) return NaN;
  return std::exp(-gamma * detail::sq_euclid(a, b));
}
// exp(-gamma |a - b|_1)
inline f64 laplacian_kernel(Span a, Span b, f64 gamma) {
  if (!detail::pair_ok(a, b) || !(gamma >= 0.0)) return NaN;
  return std::exp(-gamma * detail::manhattan(a, b));
}
// (gamma a.b + coef0)^degree
inline f64 polynomial_kernel(Span a, Span b, f64 degree, f64 gamma, f64 coef0) {
  if (!detail::pair_ok(a, b) || !(degree >= 0.0)) return NaN;
  f64 ab = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) ab += a[i] * b[i];
  return std::pow(gamma * ab + coef0, degree);
}
// tanh(gamma a.b + coef0)
inline f64 sigmoid_kernel(Span a, Span b, f64 gamma, f64 coef0) {
  if (!detail::pair_ok(a, b)) return NaN;
  f64 ab = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i) ab += a[i] * b[i];
  return std::tanh(gamma * ab + coef0);
}
// Gram matrix of the rows of m: kernel "linear", "rbf", "laplacian", "polynomial" or "sigmoid" (gamma <= 0 uses 1 / number of columns like sklearn)
inline Matrix kernel_matrix(const Matrix& m, std::string_view kernel, f64 gamma = 0.0, f64 degree = 3.0, f64 coef0 = 1.0) {
  if (!detail::matrix_ok(m)) return Matrix{};
  std::string k;
  for (const char c : kernel) k.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  if (k != "linear" && k != "rbf" && k != "laplacian" && k != "polynomial" && k != "sigmoid") return Matrix{};
  if (!(gamma > 0.0)) gamma = 1.0 / static_cast<f64>(m.cols);
  Matrix out(m.rows, m.rows, 0.0);
  for (i64 i = 0; i < m.rows; ++i)
    for (i64 j = 0; j < m.rows; ++j) {
      const Span a = detail::row_of(m, i), b = detail::row_of(m, j);
      f64 v;
      if (k == "linear") {
        v = 0.0;
        for (std::size_t t = 0; t < a.size(); ++t) v += a[t] * b[t];
      } else if (k == "rbf") v = rbf_kernel(a, b, gamma);
      else if (k == "laplacian") v = laplacian_kernel(a, b, gamma);
      else if (k == "polynomial") v = polynomial_kernel(a, b, degree, gamma, coef0);
      else v = sigmoid_kernel(a, b, gamma, coef0);
      out(i, j) = v;
    }
  return out;
}

// ===============================================================================================================
// Kernel density estimation (1-D)
// ===============================================================================================================
// density of a sample at the grid points: (1 / (n h)) sum K((x - x_i) / h). kernel: gaussian, tophat, epanechnikov, exponential, linear, cosine
// (all integrate to 1, as in scikit-learn). bandwidth h > 0.
inline Vec kde_pdf(Span data, Span grid, f64 bandwidth, std::string_view kernel = "gaussian") {
  if (data.empty() || !(bandwidth > 0.0) || !scrub::is_finite(bandwidth) || !detail::clean(data)) return Vec{};
  std::string k;
  for (const char c : kernel) k.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  int code;
  if (k == "gaussian") code = 0;
  else if (k == "tophat") code = 1;
  else if (k == "epanechnikov") code = 2;
  else if (k == "exponential") code = 3;
  else if (k == "linear") code = 4;
  else if (k == "cosine") code = 5;
  else return Vec{};
  const f64 pi = 3.14159265358979323846;
  Vec out(grid.size());
  for (std::size_t g = 0; g < grid.size(); ++g) {
    f64 s = 0.0;
    for (const f64 xi : data) {
      const f64 u = std::fabs(grid[g] - xi) / bandwidth;
      switch (code) {
        case 0: s += std::exp(-0.5 * u * u) / std::sqrt(2.0 * pi); break;
        case 1: s += u < 1.0 ? 0.5 : 0.0; break;
        case 2: s += u < 1.0 ? 0.75 * (1.0 - u * u) : 0.0; break;
        case 3: s += 0.5 * std::exp(-u); break;
        case 4: s += u < 1.0 ? 1.0 - u : 0.0; break;
        default: s += u < 1.0 ? (pi / 4.0) * std::cos(pi * u / 2.0) : 0.0; break;
      }
    }
    out[g] = s / (static_cast<f64>(data.size()) * bandwidth);
  }
  return out;
}

}  // namespace scrub::math::ml
