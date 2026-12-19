// Scrub math: covariance, correlation and association measures, covariance matrices and shrinkage estimators.
// Two-series functions use pairwise-complete observations; unequal lengths and degenerate input give NaN.
#pragma once
#include "stats_rank.hpp"
#include "stats_robust.hpp"

namespace scrub::math::stats {

namespace detail {

struct Moments2 {
  f64 n = 0, mx = NaN, my = NaN, sxx = 0, syy = 0, sxy = 0;
};
// Centred sums of squares and cross products (corrected two-pass).
inline Moments2 moments2(Span a, Span b) {
  Moments2 m;
  m.n = static_cast<f64>(a.size());
  if (a.empty()) return m;
  m.mx = mean_v(a);
  m.my = mean_v(b);
  KSum sxx, syy, sxy, sx, sy;
  for (std::size_t i = 0; i < a.size(); ++i) {
    const f64 dx = a[i] - m.mx, dy = b[i] - m.my;
    sxx.add(dx * dx);
    syy.add(dy * dy);
    sxy.add(dx * dy);
    sx.add(dx);
    sy.add(dy);
  }
  m.sxx = sxx.get() - sx.get() * sx.get() / m.n;
  m.syy = syy.get() - sy.get() * sy.get() / m.n;
  m.sxy = sxy.get() - sx.get() * sy.get() / m.n;
  return m;
}
inline f64 clamp_r(f64 r) { return r > 1.0 ? 1.0 : (r < -1.0 ? -1.0 : r); }
inline f64 pearson_complete(Span a, Span b) {
  if (a.size() < 2) return NaN;
  const Moments2 m = moments2(a, b);
  if (negligible(std::sqrt(m.sxx / m.n), m.mx) || negligible(std::sqrt(m.syy / m.n), m.my)) return NaN;
  return clamp_r(m.sxy / std::sqrt(m.sxx * m.syy));
}
inline f64 pearson_pairs(Span x, Span y) {
  Pairs p(x, y);
  return p.ok ? pearson_complete(p.a, p.b) : NaN;
}

// Merge sort counting strict inversions (i < j, a[i] > a[j]).
inline i64 inversions(Vec& a, Vec& tmp, std::size_t lo, std::size_t hi) {
  if (hi - lo < 2) return 0;
  const std::size_t mid = lo + (hi - lo) / 2;
  i64 cnt = inversions(a, tmp, lo, mid) + inversions(a, tmp, mid, hi);
  std::size_t i = lo, j = mid, k = lo;
  while (i < mid && j < hi) {
    if (a[j] < a[i]) {
      cnt += static_cast<i64>(mid - i);
      tmp[k++] = a[j++];
    } else {
      tmp[k++] = a[i++];
    }
  }
  while (i < mid) tmp[k++] = a[i++];
  while (j < hi) tmp[k++] = a[j++];
  std::copy(tmp.begin() + static_cast<std::ptrdiff_t>(lo), tmp.begin() + static_cast<std::ptrdiff_t>(hi), a.begin() + static_cast<std::ptrdiff_t>(lo));
  return cnt;
}
inline f64 tie_pairs(const Vec& sorted) {
  f64 t = 0;
  for (std::size_t i = 0; i < sorted.size();) {
    std::size_t j = i;
    while (j < sorted.size() && sorted[j] == sorted[i]) ++j;
    t += static_cast<f64>(j - i) * static_cast<f64>(j - i - 1) / 2.0;
    i = j;
  }
  return t;
}
inline i64 distinct_sorted(const Vec& sorted) {
  i64 d = 0;
  for (std::size_t i = 0; i < sorted.size(); ++i) d += (i == 0 || sorted[i] != sorted[i - 1]);
  return d;
}
// Knight's O(n log n) pair counts for Kendall-type statistics.
struct KCounts {
  f64 n0 = 0, n1 = 0, n2 = 0, n3 = 0, s = 0;
  i64 dx = 0, dy = 0, n = 0;
};
inline KCounts kendall_counts(Span x, Span y) {
  KCounts k;
  const std::size_t n = x.size();
  k.n = static_cast<i64>(n);
  k.n0 = static_cast<f64>(n) * static_cast<f64>(n - 1) / 2.0;
  std::vector<std::size_t> idx(n);
  std::iota(idx.begin(), idx.end(), std::size_t{0});
  std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return x[a] < x[b] || (x[a] == x[b] && y[a] < y[b]); });
  Vec xs(n), ys(n);
  for (std::size_t i = 0; i < n; ++i) {
    xs[i] = x[idx[i]];
    ys[i] = y[idx[i]];
  }
  k.n1 = tie_pairs(xs);
  k.dx = distinct_sorted(xs);
  for (std::size_t i = 0; i < n;) {  // joint ties: equal x and equal y (adjacent after the lexicographic sort)
    std::size_t j = i;
    while (j < n && xs[j] == xs[i] && ys[j] == ys[i]) ++j;
    k.n3 += static_cast<f64>(j - i) * static_cast<f64>(j - i - 1) / 2.0;
    i = j;
  }
  Vec tmp(n), yc = ys;
  const i64 nd = inversions(yc, tmp, 0, n);
  Vec ysorted = ys;
  std::sort(ysorted.begin(), ysorted.end());
  k.n2 = tie_pairs(ysorted);
  k.dy = distinct_sorted(ysorted);
  k.s = k.n0 - k.n1 - k.n2 + k.n3 - 2.0 * static_cast<f64>(nd);
  return k;
}

// Three-way pairwise-complete view.
struct Triples {
  Vec ab, bb, cb;
  bool ok = true;
  Triples(Span x, Span y, Span z) {
    if (x.size() != y.size() || x.size() != z.size()) {
      ok = false;
      return;
    }
    for (std::size_t i = 0; i < x.size(); ++i)
      if (x[i] == x[i] && y[i] == y[i] && z[i] == z[i]) {
        ab.push_back(x[i]);
        bb.push_back(y[i]);
        cb.push_back(z[i]);
      }
  }
};

inline Vec column(const Matrix& m, i64 j) {
  Vec c(static_cast<std::size_t>(m.rows));
  for (i64 i = 0; i < m.rows; ++i) c[static_cast<std::size_t>(i)] = m(i, j);
  return c;
}
// Rows of m that contain no NaN, as a new matrix.
inline Matrix complete_rows(const Matrix& m) {
  i64 keep = 0;
  std::vector<char> ok(static_cast<std::size_t>(m.rows), 1);
  for (i64 i = 0; i < m.rows; ++i) {
    for (i64 j = 0; j < m.cols; ++j)
      if (m(i, j) != m(i, j)) ok[static_cast<std::size_t>(i)] = 0;
    keep += ok[static_cast<std::size_t>(i)];
  }
  Matrix o(keep, m.cols, 0.0);
  i64 r = 0;
  for (i64 i = 0; i < m.rows; ++i)
    if (ok[static_cast<std::size_t>(i)]) {
      for (i64 j = 0; j < m.cols; ++j) o(r, j) = m(i, j);
      ++r;
    }
  return o;
}
template <class Fn>
inline Matrix pairwise_matrix(const Matrix& m, Fn fn, f64 diag) {
  if (m.empty()) return Matrix();
  Matrix out(m.cols, m.cols, NaN);
  std::vector<Vec> cols;
  for (i64 j = 0; j < m.cols; ++j) cols.push_back(column(m, j));
  for (i64 i = 0; i < m.cols; ++i)
    for (i64 j = i; j < m.cols; ++j) {
      const f64 v = (i == j && diag == diag) ? diag : fn(Span(cols[static_cast<std::size_t>(i)]), Span(cols[static_cast<std::size_t>(j)]));
      out(i, j) = v;
      out(j, i) = v;
    }
  return out;
}
inline f64 cov_pairs(Span x, Span y, f64 ddof) {
  Pairs p(x, y);
  if (!p.ok || static_cast<f64>(p.a.size()) <= ddof) return NaN;
  const Moments2 m = moments2(p.a, p.b);
  return m.sxy / (m.n - ddof);
}
}  // namespace detail

// ---------------------------------------------------------------------------------------------------------------
// Covariance and correlation of two series
// ---------------------------------------------------------------------------------------------------------------

inline f64 covariance(Span xs, Span ys) { return detail::cov_pairs(xs, ys, 1.0); }
inline f64 covariance_pop(Span xs, Span ys) { return detail::cov_pairs(xs, ys, 0.0); }
inline f64 corr(Span xs, Span ys) { return detail::pearson_pairs(xs, ys); }
inline f64 spearman(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  return detail::pearson_complete(rank_average(p.a), rank_average(p.b));
}
inline f64 kendall_tau_b(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto k = detail::kendall_counts(p.a, p.b);
  const f64 d = std::sqrt((k.n0 - k.n1) * (k.n0 - k.n2));
  return d > 0.0 ? detail::clamp_r(k.s / d) : NaN;
}
inline f64 kendall_tau_a(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto k = detail::kendall_counts(p.a, p.b);
  return k.s / k.n0;
}
inline f64 kendall_tau_c(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto k = detail::kendall_counts(p.a, p.b);
  const f64 m = static_cast<f64>(std::min(k.dx, k.dy));
  if (m < 2) return NaN;
  const f64 n = static_cast<f64>(k.n);
  return 2.0 * k.s / (n * n * (m - 1.0) / m);
}
inline f64 goodman_kruskal_gamma(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto k = detail::kendall_counts(p.a, p.b);
  const f64 d = k.n0 - k.n1 - k.n2 + k.n3;
  return d > 0.0 ? k.s / d : NaN;
}
// Somers' D of ys given xs (xs independent): (concordant - discordant) / pairs not tied in xs.
inline f64 somers_d(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto k = detail::kendall_counts(p.a, p.b);
  const f64 d = k.n0 - k.n1;
  return d > 0.0 ? k.s / d : NaN;
}

namespace detail {
// Distance covariance pieces with O(n) memory: (dCov^2(x,y), dVar^2(x), dVar^2(y)).
inline std::tuple<f64, f64, f64> dist_cov_parts(Span x, Span y) {
  const std::size_t n = x.size();
  Vec rx(n, 0.0), ry(n, 0.0);
  KSum sab, sax, say;
  for (std::size_t i = 0; i < n; ++i)
    for (std::size_t j = i + 1; j < n; ++j) {
      const f64 a = std::fabs(x[i] - x[j]), b = std::fabs(y[i] - y[j]);
      rx[i] += a;
      rx[j] += a;
      ry[i] += b;
      ry[j] += b;
      sab.add(a * b);
      sax.add(a * a);
      say.add(b * b);
    }
  const f64 nn = static_cast<f64>(n);
  KSum cross_ab, cross_aa, cross_bb;
  f64 ta = 0, tb = 0;
  for (std::size_t i = 0; i < n; ++i) {
    cross_ab.add(rx[i] * ry[i]);
    cross_aa.add(rx[i] * rx[i]);
    cross_bb.add(ry[i] * ry[i]);
    ta += rx[i];
    tb += ry[i];
  }
  auto fin = [&](f64 s_xy_half, f64 cross, f64 t1, f64 t2) {
    return (2.0 * s_xy_half - 2.0 / nn * cross + t1 * t2 / (nn * nn)) / (nn * nn);
  };
  return {fin(sab.get(), cross_ab.get(), ta, tb), fin(sax.get(), cross_aa.get(), ta, ta), fin(say.get(), cross_bb.get(), tb, tb)};
}
}  // namespace detail

inline f64 distance_covariance(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const f64 v = std::get<0>(detail::dist_cov_parts(p.a, p.b));
  return std::sqrt(v < 0.0 ? 0.0 : v);
}
inline f64 distance_correlation(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  auto [dc, dx, dy] = detail::dist_cov_parts(p.a, p.b);
  if (!(dx > 0.0) || !(dy > 0.0)) return NaN;
  if (dc < 0.0) dc = 0.0;
  return std::sqrt(dc / std::sqrt(dx * dy));
}
inline f64 biweight_midcorrelation(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  auto a_of = [](Span v, Vec& out) {
    const f64 m = detail::median_v(v), mad = detail::mad_raw(v, m);
    if (!(mad > 0.0)) return false;
    out.resize(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
      const f64 d = v[i] - m, u = d / (9.0 * mad);
      out[i] = std::fabs(u) < 1.0 ? d * (1.0 - u * u) * (1.0 - u * u) : 0.0;
    }
    return true;
  };
  Vec a, b;
  if (!a_of(p.a, a) || !a_of(p.b, b)) return NaN;
  detail::KSum sab, saa, sbb;
  for (std::size_t i = 0; i < a.size(); ++i) {
    sab.add(a[i] * b[i]);
    saa.add(a[i] * a[i]);
    sbb.add(b[i] * b[i]);
  }
  const f64 d = std::sqrt(saa.get() * sbb.get());
  return d > 0.0 ? detail::clamp_r(sab.get() / d) : NaN;
}
inline f64 point_biserial(Span flags, Span values) {
  detail::Pairs p(flags, values);
  if (!p.ok || p.a.size() < 2) return NaN;
  for (f64 d : p.a)
    if (d != 0.0 && d != 1.0) return NaN;
  return detail::pearson_complete(p.a, p.b);
}
inline f64 partial_correlation(Span xs, Span ys, Span zs) {
  detail::Triples t(xs, ys, zs);
  if (!t.ok || t.ab.size() < 3) return NaN;
  const f64 rxy = detail::pearson_complete(t.ab, t.bb), rxz = detail::pearson_complete(t.ab, t.cb), ryz = detail::pearson_complete(t.bb, t.cb);
  const f64 d = std::sqrt((1.0 - rxz * rxz) * (1.0 - ryz * ryz));
  return d > 0.0 ? detail::clamp_r((rxy - rxz * ryz) / d) : NaN;
}
// Correlation of ys with the part of xs not explained by zs.
inline f64 semipartial_correlation(Span xs, Span ys, Span zs) {
  detail::Triples t(xs, ys, zs);
  if (!t.ok || t.ab.size() < 3) return NaN;
  const f64 rxy = detail::pearson_complete(t.ab, t.bb), rxz = detail::pearson_complete(t.ab, t.cb), ryz = detail::pearson_complete(t.bb, t.cb);
  const f64 d = std::sqrt(1.0 - rxz * rxz);
  return d > 0.0 ? detail::clamp_r((rxy - ryz * rxz) / d) : NaN;
}
inline f64 lin_concordance(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const auto m = detail::moments2(p.a, p.b);
  const f64 den = m.sxx + m.syy + m.n * (m.mx - m.my) * (m.mx - m.my);
  return den > 0.0 ? 2.0 * m.sxy / den : NaN;
}
inline f64 fisher_z(f64 r) { return std::atanh(r); }
inline f64 fisher_z_inverse(f64 z) { return std::tanh(z); }
inline f64 adjusted_correlation(f64 r, i64 n) {
  if (n <= 3 || !(std::fabs(r) <= 1.0)) return NaN;
  return r * (1.0 + (1.0 - r * r) / (2.0 * static_cast<f64>(n - 3)));
}
// Rank-biserial correlation 2U/(n1 n2) - 1 between two independent groups (positive: a tends to exceed b).
inline f64 rank_biserial(Span a, Span b) {
  detail::Clean ca(a), cb(b);
  if (ca.v.empty() || cb.v.empty()) return NaN;
  const Vec sb = detail::sorted_copy(cb.v);
  f64 u = 0;
  for (f64 x : ca.v) {
    const auto lo = std::lower_bound(sb.begin(), sb.end(), x), hi = std::upper_bound(sb.begin(), sb.end(), x);
    u += static_cast<f64>(lo - sb.begin()) + 0.5 * static_cast<f64>(hi - lo);
  }
  return 2.0 * u / (static_cast<f64>(ca.v.size()) * static_cast<f64>(sb.size())) - 1.0;
}
inline f64 weighted_covariance(Span xs, Span ys, Span ws) {
  detail::Triples t(xs, ys, ws);
  if (!t.ok || t.ab.size() < 2) return NaN;
  f64 v1 = 0, v2 = 0;
  for (f64 w : t.cb) {
    if (!(w >= 0.0) || !std::isfinite(w)) return NaN;
    v1 += w;
    v2 += w * w;
  }
  if (!(v1 > 0.0)) return NaN;
  f64 mx = 0, my = 0;
  for (std::size_t i = 0; i < t.ab.size(); ++i) {
    mx += t.cb[i] * t.ab[i];
    my += t.cb[i] * t.bb[i];
  }
  mx /= v1;
  my /= v1;
  detail::KSum s;
  for (std::size_t i = 0; i < t.ab.size(); ++i) s.add(t.cb[i] * (t.ab[i] - mx) * (t.bb[i] - my));
  const f64 den = v1 - v2 / v1;
  return den > 0.0 ? s.get() / den : NaN;
}
inline f64 weighted_correlation(Span xs, Span ys, Span ws) {
  const f64 c = weighted_covariance(xs, ys, ws), vx = weighted_covariance(xs, xs, ws), vy = weighted_covariance(ys, ys, ws);
  const f64 d = std::sqrt(vx * vy);
  return d > 0.0 ? detail::clamp_r(c / d) : NaN;
}
inline f64 gaussian_rank_correlation(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  return detail::pearson_complete(van_der_waerden_scores(p.a), van_der_waerden_scores(p.b));
}
inline f64 winsorized_correlation(Span xs, Span ys, f64 proportion) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2 || !(proportion >= 0.0 && proportion < 0.5)) return NaN;
  return detail::pearson_complete(winsorize(p.a, proportion), winsorize(p.b, proportion));
}
inline f64 blomqvist_beta(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 2) return NaN;
  const f64 mx = detail::median_v(p.a), my = detail::median_v(p.b);
  f64 pos = 0, neg = 0;
  for (std::size_t i = 0; i < p.a.size(); ++i) {
    const f64 s = (p.a[i] - mx) * (p.b[i] - my);
    pos += (s > 0.0);
    neg += (s < 0.0);
  }
  return pos + neg > 0.0 ? (pos - neg) / (pos + neg) : NaN;
}
// Chatterjee's xi: asymmetric, 0 for independence and 1 when ys is a function of xs. Ties in xs keep input order.
inline f64 chatterjee_xi(Span xs, Span ys) {
  detail::Pairs p(xs, ys);
  if (!p.ok || p.a.size() < 3) return NaN;
  const std::size_t n = p.a.size();
  std::vector<std::size_t> idx(n);
  std::iota(idx.begin(), idx.end(), std::size_t{0});
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return p.a[a] < p.a[b]; });
  const Vec ysorted = detail::sorted_copy(p.b);
  Vec r(n), l(n);
  for (std::size_t i = 0; i < n; ++i) {
    const f64 y = p.b[idx[i]];
    r[i] = static_cast<f64>(std::upper_bound(ysorted.begin(), ysorted.end(), y) - ysorted.begin());
    l[i] = static_cast<f64>(ysorted.end() - std::lower_bound(ysorted.begin(), ysorted.end(), y));
  }
  detail::KSum num, den;
  for (std::size_t i = 0; i + 1 < n; ++i) num.add(std::fabs(r[i + 1] - r[i]));
  const f64 nn = static_cast<f64>(n);
  for (std::size_t i = 0; i < n; ++i) den.add(l[i] * (nn - l[i]));
  return den.get() > 0.0 ? 1.0 - nn * num.get() / (2.0 * den.get()) : NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Information-based association and 2x2 / contingency measures
// ---------------------------------------------------------------------------------------------------------------

namespace detail {
struct Joint {
  Vec pxy, px, py;
  i64 bins = 0;
  bool ok = false;
  Joint(Span xs, Span ys, i64 b) {
    Pairs p(xs, ys);
    if (!p.ok || p.a.empty() || b < 1) return;
    const auto mx = std::minmax_element(p.a.begin(), p.a.end()), my = std::minmax_element(p.b.begin(), p.b.end());
    if (!std::isfinite(*mx.first) || !std::isfinite(*mx.second) || !std::isfinite(*my.first) || !std::isfinite(*my.second)) return;
    const Vec ex = linear_edges(*mx.first, *mx.second, b), ey = linear_edges(*my.first, *my.second, b);
    bins = b;
    pxy.assign(static_cast<std::size_t>(b * b), 0.0);
    px.assign(static_cast<std::size_t>(b), 0.0);
    py.assign(static_cast<std::size_t>(b), 0.0);
    const f64 n = static_cast<f64>(p.a.size());
    for (std::size_t i = 0; i < p.a.size(); ++i) {
      const i64 u = bin_of(ex, p.a[i]), v = bin_of(ey, p.b[i]);
      pxy[static_cast<std::size_t>(u * b + v)] += 1.0 / n;
      px[static_cast<std::size_t>(u)] += 1.0 / n;
      py[static_cast<std::size_t>(v)] += 1.0 / n;
    }
    ok = true;
  }
  f64 mi_nats() const {
    KSum k;
    for (i64 u = 0; u < bins; ++u)
      for (i64 v = 0; v < bins; ++v) {
        const f64 pj = pxy[static_cast<std::size_t>(u * bins + v)];
        if (pj > 0.0) k.add(pj * std::log(pj / (px[static_cast<std::size_t>(u)] * py[static_cast<std::size_t>(v)])));
      }
    return k.get();
  }
};
inline f64 shannon_nats(const Vec& p) {
  KSum k;
  for (f64 d : p)
    if (d > 0.0) k.add(-d * std::log(d));
  return k.get();
}
// Pearson chi-square statistic of a counts table; NaN on negative entries or an empty margin.
inline f64 chi_square(const Matrix& t, f64& n_out) {
  if (t.empty()) return NaN;
  std::vector<f64> rs(static_cast<std::size_t>(t.rows), 0.0), cs(static_cast<std::size_t>(t.cols), 0.0);
  f64 n = 0;
  for (i64 i = 0; i < t.rows; ++i)
    for (i64 j = 0; j < t.cols; ++j) {
      const f64 v = t(i, j);
      if (!(v >= 0.0) || !std::isfinite(v)) return NaN;
      rs[static_cast<std::size_t>(i)] += v;
      cs[static_cast<std::size_t>(j)] += v;
      n += v;
    }
  for (f64 d : rs)
    if (!(d > 0.0)) return NaN;
  for (f64 d : cs)
    if (!(d > 0.0)) return NaN;
  KSum k;
  for (i64 i = 0; i < t.rows; ++i)
    for (i64 j = 0; j < t.cols; ++j) {
      const f64 e = rs[static_cast<std::size_t>(i)] * cs[static_cast<std::size_t>(j)] / n;
      k.add((t(i, j) - e) * (t(i, j) - e) / e);
    }
  n_out = n;
  return k.get();
}
}  // namespace detail

inline f64 mutual_information(Span xs, Span ys, i64 bins, f64 base) {
  const detail::Joint j(xs, ys, bins);
  return j.ok ? j.mi_nats() / detail::log_base(base) : NaN;
}
inline f64 normalized_mutual_information(Span xs, Span ys, i64 bins) {
  const detail::Joint j(xs, ys, bins);
  if (!j.ok) return NaN;
  const f64 h = 0.5 * (detail::shannon_nats(j.px) + detail::shannon_nats(j.py));
  return h > 0.0 ? j.mi_nats() / h : NaN;
}
inline f64 phi_coefficient(f64 a, f64 b, f64 c, f64 d) {
  const f64 den = std::sqrt((a + b) * (c + d) * (a + c) * (b + d));
  return den > 0.0 ? (a * d - b * c) / den : NaN;
}
inline f64 yule_q(f64 a, f64 b, f64 c, f64 d) {
  const f64 den = a * d + b * c;
  return den > 0.0 ? (a * d - b * c) / den : NaN;
}
inline f64 yule_y(f64 a, f64 b, f64 c, f64 d) {
  const f64 p = std::sqrt(a * d), q = std::sqrt(b * c);
  return p + q > 0.0 ? (p - q) / (p + q) : NaN;
}
inline f64 odds_ratio(f64 a, f64 b, f64 c, f64 d) { return (a * d) / (b * c); }
inline f64 log_odds_ratio(f64 a, f64 b, f64 c, f64 d) { return std::log((a * d) / (b * c)); }
inline f64 cramers_v(const Matrix& table) {
  f64 n = 0;
  const f64 chi = detail::chi_square(table, n);
  const f64 k = static_cast<f64>(std::min(table.rows, table.cols)) - 1.0;
  return (chi == chi && k > 0.0) ? std::sqrt(chi / (n * k)) : NaN;
}
inline f64 cramers_v_corrected(const Matrix& table) {
  f64 n = 0;
  const f64 chi = detail::chi_square(table, n);
  if (!(chi == chi) || n < 2.0) return NaN;
  const f64 r = static_cast<f64>(table.rows), c = static_cast<f64>(table.cols);
  const f64 phi2 = std::max(0.0, chi / n - (r - 1.0) * (c - 1.0) / (n - 1.0));
  const f64 rc = r - (r - 1.0) * (r - 1.0) / (n - 1.0), cc = c - (c - 1.0) * (c - 1.0) / (n - 1.0);
  const f64 k = std::min(rc - 1.0, cc - 1.0);
  return k > 0.0 ? std::sqrt(phi2 / k) : NaN;
}
inline f64 contingency_coefficient(const Matrix& table) {
  f64 n = 0;
  const f64 chi = detail::chi_square(table, n);
  return chi == chi ? std::sqrt(chi / (chi + n)) : NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Matrices
// ---------------------------------------------------------------------------------------------------------------

inline Matrix correlation_matrix(const Matrix& data) { return detail::pairwise_matrix(data, [](Span a, Span b) { return corr(a, b); }, NaN); }
inline Matrix spearman_matrix(const Matrix& data) { return detail::pairwise_matrix(data, [](Span a, Span b) { return spearman(a, b); }, NaN); }
inline Matrix kendall_matrix(const Matrix& data) { return detail::pairwise_matrix(data, [](Span a, Span b) { return kendall_tau_b(a, b); }, NaN); }
inline Matrix covariance_matrix(const Matrix& data, i64 ddof) {
  const f64 dd = static_cast<f64>(ddof);
  return detail::pairwise_matrix(data, [dd](Span a, Span b) { return detail::cov_pairs(a, b, dd); }, NaN);
}
inline Matrix covariance_to_correlation(const Matrix& cov) {
  if (cov.empty() || cov.rows != cov.cols) return Matrix::nan_matrix(cov.rows, cov.cols);
  Matrix r(cov.rows, cov.cols, NaN);
  for (i64 i = 0; i < cov.rows; ++i)
    for (i64 j = 0; j < cov.cols; ++j) {
      const f64 d = std::sqrt(cov(i, i) * cov(j, j));
      r(i, j) = d > 0.0 ? cov(i, j) / d : NaN;
    }
  return r;
}
inline Matrix ewma_covariance_matrix(const Matrix& data, f64 lambda) {
  Matrix x = detail::complete_rows(data);
  if (x.rows < 2 || !(lambda > 0.0 && lambda < 1.0)) return Matrix::nan_matrix(data.cols, data.cols);
  const i64 n = x.rows, p = x.cols;
  Vec w(static_cast<std::size_t>(n));
  f64 tot = 0;
  for (i64 t = 0; t < n; ++t) tot += (w[static_cast<std::size_t>(t)] = std::pow(lambda, static_cast<f64>(n - 1 - t)));
  for (f64& d : w) d /= tot;
  Vec mu(static_cast<std::size_t>(p), 0.0);
  for (i64 t = 0; t < n; ++t)
    for (i64 j = 0; j < p; ++j) mu[static_cast<std::size_t>(j)] += w[static_cast<std::size_t>(t)] * x(t, j);
  Matrix out(p, p, 0.0);
  for (i64 t = 0; t < n; ++t)
    for (i64 i = 0; i < p; ++i)
      for (i64 j = i; j < p; ++j) out(i, j) += w[static_cast<std::size_t>(t)] * (x(t, i) - mu[static_cast<std::size_t>(i)]) * (x(t, j) - mu[static_cast<std::size_t>(j)]);
  for (i64 i = 0; i < p; ++i)
    for (i64 j = 0; j < i; ++j) out(i, j) = out(j, i);
  return out;
}

namespace detail {
// Centred empirical covariance S = X'X / n of the complete rows (ddof 0), plus the sums sklearn's shrinkage formulas need.
struct Shrink {
  Matrix s;
  f64 n = 0, p = 0, sum_r2 = 0;
  bool ok = false;
  explicit Shrink(const Matrix& data) {
    Matrix x = complete_rows(data);
    if (x.rows < 2 || x.cols < 1) return;
    n = static_cast<f64>(x.rows);
    p = static_cast<f64>(x.cols);
    for (i64 j = 0; j < x.cols; ++j) {
      f64 m = 0;
      for (i64 i = 0; i < x.rows; ++i) m += x(i, j);
      m /= n;
      for (i64 i = 0; i < x.rows; ++i) x(i, j) -= m;
    }
    s = Matrix(x.cols, x.cols, 0.0);
    for (i64 i = 0; i < x.rows; ++i) {
      f64 r2 = 0;
      for (i64 a = 0; a < x.cols; ++a) {
        r2 += x(i, a) * x(i, a);
        for (i64 b = a; b < x.cols; ++b) s(a, b) += x(i, a) * x(i, b);
      }
      sum_r2 += r2 * r2;
    }
    for (i64 a = 0; a < x.cols; ++a)
      for (i64 b = a; b < x.cols; ++b) {
        s(a, b) /= n;
        s(b, a) = s(a, b);
      }
    ok = true;
  }
  f64 trace() const {
    f64 t = 0;
    for (i64 i = 0; i < s.rows; ++i) t += s(i, i);
    return t;
  }
  f64 frob2() const {
    f64 t = 0;
    for (f64 d : s.a) t += d * d;
    return t;
  }
  Matrix shrunk(f64 sh) const {
    const f64 mu = trace() / p;
    Matrix o = s;
    for (f64& d : o.a) d *= (1.0 - sh);
    for (i64 i = 0; i < s.rows; ++i) o(i, i) += sh * mu;
    return o;
  }
  f64 lw_shrinkage() const {
    if (s.rows == 1) return 0.0;
    const f64 mu = trace() / p, d2 = frob2();
    const f64 delta = (d2 - 2.0 * mu * trace() + p * mu * mu) / p;
    const f64 beta = std::min((sum_r2 / n - d2) / (p * n), delta);
    return beta == 0.0 ? 0.0 : beta / delta;
  }
  f64 oas_shrinkage() const {
    const f64 alpha = frob2() / (p * p), mu = trace() / p, mu2 = mu * mu;
    const f64 den = (n + 1.0) * (alpha - mu2 / p);
    return den == 0.0 ? 1.0 : std::min((alpha + mu2) / den, 1.0);
  }
};
}  // namespace detail

inline f64 ledoit_wolf_shrinkage(const Matrix& data) {
  const detail::Shrink s(data);
  return s.ok ? s.lw_shrinkage() : NaN;
}
inline Matrix ledoit_wolf_covariance(const Matrix& data) {
  const detail::Shrink s(data);
  return s.ok ? s.shrunk(s.lw_shrinkage()) : Matrix::nan_matrix(data.cols, data.cols);
}
inline f64 oas_shrinkage(const Matrix& data) {
  const detail::Shrink s(data);
  return s.ok ? s.oas_shrinkage() : NaN;
}
inline Matrix oas_covariance(const Matrix& data) {
  const detail::Shrink s(data);
  return s.ok ? s.shrunk(s.oas_shrinkage()) : Matrix::nan_matrix(data.cols, data.cols);
}

// Kendall's W: rows are the ranked items, columns the raters; rows with a missing value are dropped.
inline f64 kendall_w(const Matrix& ratings) {
  const Matrix x = detail::complete_rows(ratings);
  const i64 n = x.rows, m = x.cols;
  if (n < 2 || m < 2) return NaN;
  Vec rsum(static_cast<std::size_t>(n), 0.0);
  f64 ties = 0;
  for (i64 j = 0; j < m; ++j) {
    const Vec col = detail::column(x, j);
    const Vec r = rank_average(col);
    for (i64 i = 0; i < n; ++i) rsum[static_cast<std::size_t>(i)] += r[static_cast<std::size_t>(i)];
    const Vec s = detail::sorted_copy(col);
    for (std::size_t i = 0; i < s.size();) {
      std::size_t k = i;
      while (k < s.size() && s[k] == s[i]) ++k;
      const f64 t = static_cast<f64>(k - i);
      ties += t * t * t - t;
      i = k;
    }
  }
  const f64 mean_r = static_cast<f64>(m) * (static_cast<f64>(n) + 1.0) / 2.0;
  f64 ss = 0;
  for (f64 d : rsum) ss += (d - mean_r) * (d - mean_r);
  const f64 den = static_cast<f64>(m) * static_cast<f64>(m) * (static_cast<f64>(n) * static_cast<f64>(n) * static_cast<f64>(n) - static_cast<f64>(n)) - static_cast<f64>(m) * ties;
  return den > 0.0 ? 12.0 * ss / den : NaN;
}
// Cronbach's alpha: columns are items, rows are respondents; rows with a missing value are dropped.
inline f64 cronbach_alpha(const Matrix& items) {
  const Matrix x = detail::complete_rows(items);
  if (x.rows < 2 || x.cols < 2) return NaN;
  f64 sum_var = 0;
  Vec total(static_cast<std::size_t>(x.rows), 0.0);
  for (i64 j = 0; j < x.cols; ++j) {
    const Vec c = detail::column(x, j);
    sum_var += detail::var_v(c, 1.0);
    for (i64 i = 0; i < x.rows; ++i) total[static_cast<std::size_t>(i)] += c[static_cast<std::size_t>(i)];
  }
  const f64 vt = detail::var_v(total, 1.0);
  const f64 k = static_cast<f64>(x.cols);
  return vt > 0.0 ? k / (k - 1.0) * (1.0 - sum_var / vt) : NaN;
}

}  // namespace scrub::math::stats
