// Scrub math: parametric hypothesis tests. Every test returns a tuple (statistic, p-value, ...) and takes
// `alternative` as text: "two-sided" (default), "less" or "greater". Series inputs skip NaN values (paired tests
// drop a pair when either value is NaN). Invalid input (too few observations, bad parameters, unknown alternative)
// gives NaN in every slot. Tests of means: t (one-sample, pooled, Welch, paired, from summary statistics), z;
// counts: chi-square goodness of fit and independence, Fisher exact, binomial, proportion z, McNemar;
// variances: F, chi-square, Levene, Bartlett; means of many groups: one-way ANOVA; autocorrelation: Ljung-Box, Box-Pierce.
#pragma once
#include <algorithm>
#include <map>
#include <span>
#include <string_view>
#include <tuple>
#include "dist_continuous.hpp"
#include "dist_discrete.hpp"

namespace scrub::math::tests {

using scrub::f64;
using scrub::i64;
using scrub::Inf;
using scrub::is_nan;
using scrub::Matrix;
using scrub::NaN;
using scrub::Span;
using scrub::Vec;
namespace di = ::scrub::math::dist::impl;

using Res2 = std::tuple<f64, f64>;
using Res3 = std::tuple<f64, f64, f64>;
using Res4 = std::tuple<f64, f64, f64, f64>;

namespace impl {
inline constexpr Res2 nan2() { return {NaN, NaN}; }
inline constexpr Res3 nan3() { return {NaN, NaN, NaN}; }
inline constexpr Res4 nan4() { return {NaN, NaN, NaN, NaN}; }

inline Vec clean(Span x) {
  Vec v;
  v.reserve(x.size());
  for (f64 a : x)
    if (!is_nan(a)) v.push_back(a);
  return v;
}
// mean and unbiased variance (NaN when n < 2); two passes with a compensation step
inline void mean_var(const Vec& v, f64& m, f64& s2) {
  const f64 n = static_cast<f64>(v.size());
  f64 s = 0.0;
  for (f64 a : v) s += a;
  m = s / n;
  f64 c = 0.0;
  for (f64 a : v) c += a - m;
  m += c / n;
  f64 ss = 0.0;
  for (f64 a : v) ss += (a - m) * (a - m);
  s2 = v.size() > 1 ? ss / (n - 1.0) : NaN;
}
inline Res3 t_result(f64 diff, f64 se, f64 df, std::string_view alt) {
  if (di::parse_alt(alt) == 2 || is_nan(diff) || is_nan(se) || !(df >= 1.0)) return nan3();
  const f64 t = diff / se;
  return {t, dist::t_pvalue(t, df, alt), df};
}
inline Res2 z_result(f64 z, std::string_view alt) {
  if (di::parse_alt(alt) == 2 || is_nan(z)) return nan2();
  return {z, dist::z_pvalue(z, alt)};
}
// both tails combined for a statistic with a cdf: p = min(1, 2 min(cdf, sf)) (the usual two-sided convention for F and chi-square)
inline f64 two_tail(f64 cdf, f64 sf) { return std::min(1.0, 2.0 * std::min(cdf, sf)); }

inline std::vector<Vec> split_labels(Span v, std::span<const i64> g) {
  std::map<i64, Vec> m;
  if (v.size() != g.size()) return {};
  for (std::size_t i = 0; i < v.size(); ++i)
    if (!is_nan(v[i])) m[g[i]].push_back(v[i]);
    else m[g[i]];
  std::vector<Vec> out;
  for (auto& kv : m) out.push_back(std::move(kv.second));
  return out;
}
inline std::vector<Vec> split_cols(const Matrix& m) {
  std::vector<Vec> out;
  if (m.rows < 1 || m.cols < 1) return out;
  for (i64 c = 0; c < m.cols; ++c) {
    Vec v;
    for (i64 r = 0; r < m.rows; ++r)
      if (!is_nan(m(r, c))) v.push_back(m(r, c));
    out.push_back(std::move(v));
  }
  return out;
}
inline bool groups_ok(const std::vector<Vec>& g, std::size_t min_n) {
  if (g.size() < 2) return false;
  for (const Vec& v : g)
    if (v.size() < min_n) return false;
  return true;
}

inline Res4 anova_core(const std::vector<Vec>& g) {
  if (!groups_ok(g, 1)) return nan4();
  f64 n = 0.0, total = 0.0;
  for (const Vec& v : g)
    for (f64 a : v) { n += 1.0; total += a; }
  const f64 k = static_cast<f64>(g.size());
  if (!(n > k)) return nan4();
  const f64 grand = total / n;
  f64 ssb = 0.0, ssw = 0.0;
  for (const Vec& v : g) {
    f64 m, s2;
    mean_var(v, m, s2);
    ssb += static_cast<f64>(v.size()) * (m - grand) * (m - grand);
    for (f64 a : v) ssw += (a - m) * (a - m);
  }
  const f64 df1 = k - 1.0, df2 = n - k;
  const f64 f = (ssb / df1) / (ssw / df2);
  return {f, dist::fsf(f, df1, df2), df1, df2};
}
inline f64 median_sorted(const Vec& s) {
  const std::size_t n = s.size();
  return n % 2 ? s[n / 2] : 0.5 * (s[n / 2 - 1] + s[n / 2]);
}
inline Res4 levene_core(const std::vector<Vec>& g, std::string_view center) {
  int mode;
  if (center == "median") mode = 0;
  else if (center == "mean") mode = 1;
  else if (center == "trimmed") mode = 2;
  else return nan4();
  if (!groups_ok(g, 2)) return nan4();
  std::vector<Vec> z;
  f64 n = 0.0;
  for (const Vec& v : g) {
    f64 c;
    Vec s = v;
    std::sort(s.begin(), s.end());
    if (mode == 0) c = median_sorted(s);
    else if (mode == 1) { f64 s2; mean_var(v, c, s2); }
    else {
      const std::size_t cut = static_cast<std::size_t>(0.05 * static_cast<f64>(s.size()));
      f64 sum = 0.0;
      for (std::size_t i = cut; i < s.size() - cut; ++i) sum += s[i];
      c = sum / static_cast<f64>(s.size() - 2 * cut);
    }
    Vec d(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) d[i] = std::fabs(v[i] - c);
    n += static_cast<f64>(v.size());
    z.push_back(std::move(d));
  }
  const f64 k = static_cast<f64>(g.size());
  if (!(n > k)) return nan4();
  return anova_core(z);
}
inline Res3 bartlett_core(const std::vector<Vec>& g) {
  if (!groups_ok(g, 2)) return nan3();
  const f64 k = static_cast<f64>(g.size());
  f64 n = 0.0, sum_df_ln = 0.0, sp_num = 0.0, inv = 0.0;
  for (const Vec& v : g) {
    f64 m, s2;
    mean_var(v, m, s2);
    const f64 d = static_cast<f64>(v.size()) - 1.0;
    n += static_cast<f64>(v.size());
    sp_num += d * s2;
    sum_df_ln += d * std::log(s2);
    inv += 1.0 / d;
  }
  const f64 sp2 = sp_num / (n - k);
  const f64 t = ((n - k) * std::log(sp2) - sum_df_ln) / (1.0 + (inv - 1.0 / (n - k)) / (3.0 * (k - 1.0)));
  return {t, dist::chi2sf(t, k - 1.0), k - 1.0};
}
// sample autocorrelations rho_1..rho_h
inline bool acf(const Vec& x, i64 h, Vec& rho) {
  const i64 n = static_cast<i64>(x.size());
  if (h < 1 || n <= h + 0 || n < 2) return false;
  f64 m, s2;
  mean_var(x, m, s2);
  f64 c0 = 0.0;
  for (f64 a : x) c0 += (a - m) * (a - m);
  if (!(c0 > 0.0)) return false;
  rho.assign(static_cast<std::size_t>(h), 0.0);
  for (i64 k = 1; k <= h; ++k) {
    f64 s = 0.0;
    for (i64 t = 0; t + k < n; ++t) s += (x[static_cast<std::size_t>(t)] - m) * (x[static_cast<std::size_t>(t + k)] - m);
    rho[static_cast<std::size_t>(k - 1)] = s / c0;
  }
  return true;
}
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// t tests
// ---------------------------------------------------------------------------------------------------------
inline Res3 ttest_1samp(Span xs, f64 mu = 0.0, std::string_view alternative = "two-sided") {
  const Vec v = impl::clean(xs);
  if (v.size() < 2 || is_nan(mu)) return impl::nan3();
  f64 m, s2;
  impl::mean_var(v, m, s2);
  const f64 n = static_cast<f64>(v.size());
  return impl::t_result(m - mu, std::sqrt(s2 / n), n - 1.0, alternative);
}
inline Res3 ttest_ind(Span a, Span b, std::string_view alternative = "two-sided") {
  const Vec x = impl::clean(a), y = impl::clean(b);
  if (x.size() < 1 || y.size() < 1 || x.size() + y.size() < 3) return impl::nan3();
  f64 m1, v1, m2, v2;
  impl::mean_var(x, m1, v1);
  impl::mean_var(y, m2, v2);
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size());
  const f64 df = n1 + n2 - 2.0;
  const f64 sp2 = ((n1 > 1.0 ? (n1 - 1.0) * v1 : 0.0) + (n2 > 1.0 ? (n2 - 1.0) * v2 : 0.0)) / df;
  return impl::t_result(m1 - m2, std::sqrt(sp2 * (1.0 / n1 + 1.0 / n2)), df, alternative);
}
inline Res3 ttest_welch(Span a, Span b, std::string_view alternative = "two-sided") {
  const Vec x = impl::clean(a), y = impl::clean(b);
  if (x.size() < 2 || y.size() < 2) return impl::nan3();
  f64 m1, v1, m2, v2;
  impl::mean_var(x, m1, v1);
  impl::mean_var(y, m2, v2);
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size());
  const f64 q1 = v1 / n1, q2 = v2 / n2;
  const f64 df = (q1 + q2) * (q1 + q2) / (q1 * q1 / (n1 - 1.0) + q2 * q2 / (n2 - 1.0));
  return impl::t_result(m1 - m2, std::sqrt(q1 + q2), df, alternative);
}
inline Res3 ttest_paired(Span a, Span b, std::string_view alternative = "two-sided") {
  if (a.size() != b.size()) return impl::nan3();
  Vec d;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!is_nan(a[i]) && !is_nan(b[i])) d.push_back(a[i] - b[i]);
  if (d.size() < 2) return impl::nan3();
  f64 m, s2;
  impl::mean_var(d, m, s2);
  const f64 n = static_cast<f64>(d.size());
  return impl::t_result(m, std::sqrt(s2 / n), n - 1.0, alternative);
}
inline Res3 ttest_1samp_stats(f64 mean, f64 sd, i64 n, f64 mu = 0.0, std::string_view alternative = "two-sided") {
  if (n < 2 || !(sd >= 0.0) || is_nan(mean) || is_nan(mu)) return impl::nan3();
  const f64 nn = static_cast<f64>(n);
  return impl::t_result(mean - mu, sd / std::sqrt(nn), nn - 1.0, alternative);
}
inline Res3 ttest_ind_stats(f64 mean1, f64 sd1, i64 n1, f64 mean2, f64 sd2, i64 n2, std::string_view alternative = "two-sided") {
  if (n1 < 1 || n2 < 1 || n1 + n2 < 3 || !(sd1 >= 0.0) || !(sd2 >= 0.0) || is_nan(mean1) || is_nan(mean2)) return impl::nan3();
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2), df = a + b - 2.0;
  const f64 sp2 = ((a - 1.0) * sd1 * sd1 + (b - 1.0) * sd2 * sd2) / df;
  return impl::t_result(mean1 - mean2, std::sqrt(sp2 * (1.0 / a + 1.0 / b)), df, alternative);
}
inline Res3 ttest_welch_stats(f64 mean1, f64 sd1, i64 n1, f64 mean2, f64 sd2, i64 n2, std::string_view alternative = "two-sided") {
  if (n1 < 2 || n2 < 2 || !(sd1 >= 0.0) || !(sd2 >= 0.0) || is_nan(mean1) || is_nan(mean2)) return impl::nan3();
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2);
  const f64 q1 = sd1 * sd1 / a, q2 = sd2 * sd2 / b;
  const f64 df = (q1 + q2) * (q1 + q2) / (q1 * q1 / (a - 1.0) + q2 * q2 / (b - 1.0));
  return impl::t_result(mean1 - mean2, std::sqrt(q1 + q2), df, alternative);
}

// ---------------------------------------------------------------------------------------------------------
// z tests (known standard deviations)
// ---------------------------------------------------------------------------------------------------------
inline Res2 ztest_1samp(Span xs, f64 mu, f64 sigma, std::string_view alternative = "two-sided") {
  const Vec v = impl::clean(xs);
  if (v.empty() || !(sigma > 0.0) || is_nan(mu)) return impl::nan2();
  f64 m, s2;
  impl::mean_var(v, m, s2);
  return impl::z_result((m - mu) / (sigma / std::sqrt(static_cast<f64>(v.size()))), alternative);
}
inline Res2 ztest_2samp(Span a, Span b, f64 sigma1, f64 sigma2, std::string_view alternative = "two-sided") {
  const Vec x = impl::clean(a), y = impl::clean(b);
  if (x.empty() || y.empty() || !(sigma1 > 0.0) || !(sigma2 > 0.0)) return impl::nan2();
  f64 m1, v1, m2, v2;
  impl::mean_var(x, m1, v1);
  impl::mean_var(y, m2, v2);
  return impl::z_result((m1 - m2) / std::sqrt(sigma1 * sigma1 / static_cast<f64>(x.size()) + sigma2 * sigma2 / static_cast<f64>(y.size())), alternative);
}
inline Res2 ztest_mean(f64 mean, f64 sigma, i64 n, f64 mu = 0.0, std::string_view alternative = "two-sided") {
  if (n < 1 || !(sigma > 0.0) || is_nan(mean) || is_nan(mu)) return impl::nan2();
  return impl::z_result((mean - mu) / (sigma / std::sqrt(static_cast<f64>(n))), alternative);
}

// ---------------------------------------------------------------------------------------------------------
// proportions and counts
// ---------------------------------------------------------------------------------------------------------
inline Res2 prop_ztest_1samp(i64 successes, i64 n, f64 p0, std::string_view alternative = "two-sided") {
  if (n < 1 || successes < 0 || successes > n || !(p0 > 0.0 && p0 < 1.0)) return impl::nan2();
  const f64 nn = static_cast<f64>(n);
  return impl::z_result((static_cast<f64>(successes) / nn - p0) / std::sqrt(p0 * (1.0 - p0) / nn), alternative);
}
inline Res2 prop_ztest_2samp(i64 x1, i64 n1, i64 x2, i64 n2, std::string_view alternative = "two-sided", bool pooled = true) {
  if (n1 < 1 || n2 < 1 || x1 < 0 || x1 > n1 || x2 < 0 || x2 > n2) return impl::nan2();
  const f64 a = static_cast<f64>(n1), b = static_cast<f64>(n2), p1 = static_cast<f64>(x1) / a, p2 = static_cast<f64>(x2) / b;
  f64 var;
  if (pooled) {
    const f64 pp = static_cast<f64>(x1 + x2) / (a + b);
    var = pp * (1.0 - pp) * (1.0 / a + 1.0 / b);
  } else {
    var = p1 * (1.0 - p1) / a + p2 * (1.0 - p2) / b;
  }
  return impl::z_result((p1 - p2) / std::sqrt(var), alternative);
}

// exact binomial test of k successes in n trials against success probability p: (proportion k/n, p-value)
inline Res2 binom_test(i64 k, i64 n, f64 p = 0.5, std::string_view alternative = "two-sided") {
  const int alt = di::parse_alt(alternative);
  if (n < 1 || k < 0 || k > n || !(p >= 0.0 && p <= 1.0) || alt == 2) return impl::nan2();
  const f64 kk = static_cast<f64>(k), nn = static_cast<f64>(n), prop = kk / nn;
  using dist::binomcdf;
  using dist::binompmf;
  using dist::binomsf;
  if (alt == -1) return {prop, binomcdf(kk, n, p)};
  if (alt == 1) return {prop, binomsf(kk - 1.0, n, p)};
  if (p == 0.0) return {prop, k == 0 ? 1.0 : 0.0};
  if (p == 1.0) return {prop, k == n ? 1.0 : 0.0};
  const f64 d = binompmf(kk, n, p) * (1.0 + 1e-7), mean = nn * p;
  if (kk == mean) return {prop, 1.0};
  f64 pv;
  if (kk < mean) {  // the upper tail starts at the smallest j >= ceil(mean) whose pmf is <= d (pmf decreases there)
    i64 lo = static_cast<i64>(std::ceil(mean)), hi = n + 1;
    while (lo < hi) {
      const i64 mid = lo + (hi - lo) / 2;
      if (mid > n || binompmf(static_cast<f64>(mid), n, p) <= d) hi = mid; else lo = mid + 1;
    }
    pv = binomcdf(kk, n, p) + (lo <= n ? binomsf(static_cast<f64>(lo) - 1.0, n, p) : 0.0);
  } else {  // the lower tail ends at the largest j <= floor(mean) whose pmf is <= d (pmf increases there)
    i64 lo = -1, hi = static_cast<i64>(std::floor(mean));
    while (lo < hi) {
      const i64 mid = lo + (hi - lo + 1) / 2;
      if (mid >= 0 && binompmf(static_cast<f64>(mid), n, p) <= d) lo = mid; else hi = mid - 1;
    }
    pv = (lo >= 0 ? binomcdf(static_cast<f64>(lo), n, p) : 0.0) + binomsf(kk - 1.0, n, p);
  }
  return {prop, std::min(1.0, pv)};
}

// Fisher exact test on the 2x2 table [[a, b], [c, d]]: (sample odds ratio a*d/(b*c), p-value)
inline Res2 fisher_exact(i64 a, i64 b, i64 c, i64 d, std::string_view alternative = "two-sided") {
  const int alt = di::parse_alt(alternative);
  if (a < 0 || b < 0 || c < 0 || d < 0 || alt == 2) return impl::nan2();
  const f64 odds = (b > 0 && c > 0) ? static_cast<f64>(a) * static_cast<f64>(d) / (static_cast<f64>(b) * static_cast<f64>(c)) : Inf;
  const i64 r1 = a + b, r2 = c + d, c1 = a + c, c2 = b + d, N = a + b + c + d;
  if (r1 == 0 || r2 == 0 || c1 == 0 || c2 == 0) return {NaN, 1.0};
  using dist::hypergeomcdf;
  using dist::hypergeompmf;
  using dist::hypergeomsf;
  const f64 x = static_cast<f64>(a);
  if (alt == -1) return {odds, hypergeomcdf(x, N, r1, c1)};
  if (alt == 1) return {odds, hypergeomsf(x - 1.0, N, r1, c1)};
  const i64 lo = std::max<i64>(0, c1 - r2), hi = std::min(c1, r1);
  const f64 cut = hypergeompmf(x, N, r1, c1) * (1.0 + 1e-7);
  f64 s = 0.0;
  for (i64 k = lo; k <= hi; ++k) {
    const f64 p = hypergeompmf(static_cast<f64>(k), N, r1, c1);
    if (p <= cut) s += p;
  }
  return {odds, std::min(1.0, s)};
}
inline Res2 fisher_exact_table(const Matrix& t, std::string_view alternative = "two-sided") {
  if (t.rows != 2 || t.cols != 2) return impl::nan2();
  for (f64 v : t.a)
    if (!(v >= 0.0) || v != std::floor(v) || v > 9.0e15) return impl::nan2();
  return fisher_exact(static_cast<i64>(t(0, 0)), static_cast<i64>(t(0, 1)), static_cast<i64>(t(1, 0)), static_cast<i64>(t(1, 1)), alternative);
}

// McNemar test for paired binary data: b and c are the two discordant cell counts
inline Res2 mcnemar_test(i64 b, i64 c, bool exact = false) {
  if (b < 0 || c < 0) return impl::nan2();
  const f64 bb = static_cast<f64>(b), cc = static_cast<f64>(c), n = bb + cc;
  if (exact) {
    if (b + c == 0) return {0.0, 1.0};
    const f64 m = std::min(bb, cc);
    return {m, std::min(1.0, 2.0 * dist::binomcdf(m, b + c, 0.5))};
  }
  if (!(n > 0.0)) return impl::nan2();
  const f64 d = std::max(0.0, std::fabs(bb - cc) - 1.0), chi = d * d / n;
  return {chi, dist::chi2sf(chi, 1.0)};
}

// ---------------------------------------------------------------------------------------------------------
// chi-square tests
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline Res3 gof(const Vec& o, const Vec& e, i64 ddof) {
  const f64 df = static_cast<f64>(static_cast<i64>(o.size()) - 1 - ddof);
  if (o.size() < 2 || o.size() != e.size() || ddof < 0 || !(df >= 1.0)) return nan3();
  f64 so = 0.0, se = 0.0;
  for (std::size_t i = 0; i < o.size(); ++i) {
    if (!(o[i] >= 0.0) || !(e[i] > 0.0) || !std::isfinite(o[i]) || !std::isfinite(e[i])) return nan3();
    so += o[i];
    se += e[i];
  }
  if (std::fabs(so - se) > 1e-8 * std::max(so, se)) return nan3();
  f64 chi = 0.0;
  for (std::size_t i = 0; i < o.size(); ++i) chi += (o[i] - e[i]) * (o[i] - e[i]) / e[i];
  return {chi, dist::chi2sf(chi, df), df};
}
inline bool table_ok(const Matrix& t) {
  if (t.rows < 2 || t.cols < 2) return false;
  for (f64 v : t.a)
    if (!(v >= 0.0) || !std::isfinite(v)) return false;
  return true;
}
}  // namespace impl

inline Res3 chisq_gof(Span observed, Span expected, i64 ddof = 0) {
  return impl::gof(Vec(observed.begin(), observed.end()), Vec(expected.begin(), expected.end()), ddof);
}
inline Res3 chisq_gof_uniform(Span observed, i64 ddof = 0) {
  f64 s = 0.0;
  for (f64 v : observed) s += v;
  const Vec o(observed.begin(), observed.end());
  return impl::gof(o, Vec(o.size(), s / static_cast<f64>(o.size())), ddof);
}
inline Res3 chisq_gof_probs(Span observed, Span probs, i64 ddof = 0) {
  if (observed.size() != probs.size()) return impl::nan3();
  f64 s = 0.0, ps = 0.0;
  for (f64 v : observed) s += v;
  for (f64 v : probs) ps += v;
  if (std::fabs(ps - 1.0) > 1e-9) return impl::nan3();
  Vec e(probs.size());
  for (std::size_t i = 0; i < e.size(); ++i) e[i] = s * probs[i];
  return impl::gof(Vec(observed.begin(), observed.end()), e, ddof);
}
// expected counts under independence: row total * column total / grand total
inline Matrix chisq_expected(const Matrix& table) {
  if (!impl::table_ok(table)) return Matrix::nan_matrix(std::max<i64>(table.rows, 0), std::max<i64>(table.cols, 0));
  Vec rs(static_cast<std::size_t>(table.rows), 0.0), cs(static_cast<std::size_t>(table.cols), 0.0);
  f64 n = 0.0;
  for (i64 r = 0; r < table.rows; ++r)
    for (i64 c = 0; c < table.cols; ++c) {
      rs[static_cast<std::size_t>(r)] += table(r, c);
      cs[static_cast<std::size_t>(c)] += table(r, c);
      n += table(r, c);
    }
  Matrix e(table.rows, table.cols, 0.0);
  for (i64 r = 0; r < table.rows; ++r)
    for (i64 c = 0; c < table.cols; ++c) e(r, c) = rs[static_cast<std::size_t>(r)] * cs[static_cast<std::size_t>(c)] / n;
  return e;
}
// chi-square test of independence on a contingency table; Yates continuity correction only applies to 2x2 tables
inline Res3 chisq_independence(const Matrix& table, bool correction = true) {
  const Matrix e = chisq_expected(table);
  if (!impl::table_ok(table) || e.a.empty()) return impl::nan3();
  const f64 df = static_cast<f64>((table.rows - 1) * (table.cols - 1));
  const bool yates = correction && df == 1.0;
  f64 chi = 0.0;
  for (i64 r = 0; r < table.rows; ++r)
    for (i64 c = 0; c < table.cols; ++c) {
      const f64 ex = e(r, c);
      if (!(ex > 0.0)) return impl::nan3();
      f64 o = table(r, c);
      if (yates) {
        const f64 diff = ex - o;
        o += std::min(0.5, std::fabs(diff)) * (diff > 0.0 ? 1.0 : (diff < 0.0 ? -1.0 : 0.0));
      }
      chi += (o - ex) * (o - ex) / ex;
    }
  return {chi, dist::chi2sf(chi, df), df};
}

// ---------------------------------------------------------------------------------------------------------
// variance tests
// ---------------------------------------------------------------------------------------------------------
// F test that var(a) / var(b) equals ratio: (F, p, df1, df2)
inline Res4 var_test(Span a, Span b, f64 ratio = 1.0, std::string_view alternative = "two-sided") {
  const int alt = di::parse_alt(alternative);
  const Vec x = impl::clean(a), y = impl::clean(b);
  if (x.size() < 2 || y.size() < 2 || !(ratio > 0.0) || alt == 2) return impl::nan4();
  f64 m1, v1, m2, v2;
  impl::mean_var(x, m1, v1);
  impl::mean_var(y, m2, v2);
  const f64 d1 = static_cast<f64>(x.size()) - 1.0, d2 = static_cast<f64>(y.size()) - 1.0;
  const f64 f = v1 / v2 / ratio;
  const f64 cdf = dist::fcdf(f, d1, d2), sf = dist::fsf(f, d1, d2);
  const f64 p = alt == 1 ? sf : (alt == -1 ? cdf : impl::two_tail(cdf, sf));
  return {f, p, d1, d2};
}
// chi-square test that the population variance equals sigma2: (chi2, p, df)
inline Res3 chisq_var_test(Span xs, f64 sigma2, std::string_view alternative = "two-sided") {
  const int alt = di::parse_alt(alternative);
  const Vec x = impl::clean(xs);
  if (x.size() < 2 || !(sigma2 > 0.0) || alt == 2) return impl::nan3();
  f64 m, s2;
  impl::mean_var(x, m, s2);
  const f64 df = static_cast<f64>(x.size()) - 1.0, chi = df * s2 / sigma2;
  const f64 cdf = dist::chi2cdf(chi, df), sf = dist::chi2sf(chi, df);
  return {chi, alt == 1 ? sf : (alt == -1 ? cdf : impl::two_tail(cdf, sf)), df};
}
inline Res3 bartlett(Span values, std::span<const i64> groups) { return impl::bartlett_core(impl::split_labels(values, groups)); }
inline Res3 bartlett_cols(const Matrix& data) { return impl::bartlett_core(impl::split_cols(data)); }
// Levene / Brown-Forsythe test of equal variances; center is "median" (default, Brown-Forsythe), "mean" or "trimmed" (5 percent)
inline Res4 levene(Span values, std::span<const i64> groups, std::string_view center = "median") { return impl::levene_core(impl::split_labels(values, groups), center); }
inline Res4 levene_cols(const Matrix& data, std::string_view center = "median") { return impl::levene_core(impl::split_cols(data), center); }

// ---------------------------------------------------------------------------------------------------------
// one-way ANOVA: (F, p, df between, df within)
// ---------------------------------------------------------------------------------------------------------
inline Res4 anova_oneway(Span values, std::span<const i64> groups) { return impl::anova_core(impl::split_labels(values, groups)); }
inline Res4 anova_oneway_cols(const Matrix& data) { return impl::anova_core(impl::split_cols(data)); }

// ---------------------------------------------------------------------------------------------------------
// autocorrelation tests: (Q, p) with lags autocorrelations; ddof is the number of fitted ARMA parameters
// ---------------------------------------------------------------------------------------------------------
inline Res2 ljung_box(Span xs, i64 lags, i64 ddof = 0) {
  const Vec x = impl::clean(xs);
  Vec rho;
  if (ddof < 0 || lags <= ddof || !impl::acf(x, lags, rho)) return impl::nan2();
  const f64 n = static_cast<f64>(x.size());
  f64 q = 0.0;
  for (std::size_t k = 0; k < rho.size(); ++k) q += rho[k] * rho[k] / (n - static_cast<f64>(k + 1));
  q *= n * (n + 2.0);
  return {q, dist::chi2sf(q, static_cast<f64>(lags - ddof))};
}
inline Res2 box_pierce(Span xs, i64 lags, i64 ddof = 0) {
  const Vec x = impl::clean(xs);
  Vec rho;
  if (ddof < 0 || lags <= ddof || !impl::acf(x, lags, rho)) return impl::nan2();
  f64 q = 0.0;
  for (f64 r : rho) q += r * r;
  q *= static_cast<f64>(x.size());
  return {q, dist::chi2sf(q, static_cast<f64>(lags - ddof))};
}

}  // namespace scrub::math::tests
