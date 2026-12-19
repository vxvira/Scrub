// Scrub math: rank-based and distribution-free hypothesis tests plus normality tests. Every test returns a tuple
// (statistic, p-value, ...) and takes `alternative` as text where one-sided versions exist ("two-sided" default,
// "less", "greater"). Series inputs skip NaN. Invalid input (too few observations, unknown option text) gives NaN.
// Rank tests: Mann-Whitney U, Wilcoxon signed-rank, sign test, Kruskal-Wallis, Friedman, runs test.
// Distribution tests: Kolmogorov-Smirnov (one-sample against a normal, uniform or exponential; two-sample) with exact
// p-values, Shapiro-Wilk, Anderson-Darling and Jarque-Bera, D'Agostino-Pearson normality tests.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <span>
#include <string_view>
#include <tuple>
#include "tests_parametric.hpp"

namespace scrub::math::tests {

namespace impl {
// average ranks (1-based) of v; `ties` receives the size of every tie group larger than 1
inline Vec avg_ranks(const Vec& v, std::vector<f64>* ties = nullptr) {
  const std::size_t n = v.size();
  std::vector<std::size_t> idx(n);
  std::iota(idx.begin(), idx.end(), 0);
  std::sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return v[a] < v[b]; });
  Vec r(n);
  for (std::size_t i = 0; i < n;) {
    std::size_t j = i;
    while (j + 1 < n && v[idx[j + 1]] == v[idx[i]]) ++j;
    const f64 rank = 0.5 * (static_cast<f64>(i) + static_cast<f64>(j)) + 1.0;
    for (std::size_t k = i; k <= j; ++k) r[idx[k]] = rank;
    if (ties && j > i) ties->push_back(static_cast<f64>(j - i + 1));
    i = j + 1;
  }
  return r;
}
inline f64 tie_sum(const std::vector<f64>& t) {  // sum of t^3 - t
  f64 s = 0.0;
  for (f64 v : t) s += v * v * v - v;
  return s;
}
inline int pick_method(std::string_view m) { return m == "auto" ? 0 : (m == "exact" ? 1 : (m == "asymptotic" ? 2 : 3)); }

// null distribution of the Mann-Whitney U statistic: counts[u], u = 0..n1*n2 (no ties)
inline Vec mwu_counts(i64 n1, i64 n2) {
  const std::size_t len = static_cast<std::size_t>(n1 * n2 + n1 + 2);
  Vec a(len, 0.0);
  a[0] = 1.0;
  i64 deg = 0;
  for (i64 i = 1; i <= n1; ++i) {
    const i64 m = n2 + i;
    const i64 nd = deg + m;
    for (i64 k = nd; k >= m; --k) a[static_cast<std::size_t>(k)] -= a[static_cast<std::size_t>(k - m)];
    deg = i * n2;
    for (i64 k = i; k <= deg; ++k) a[static_cast<std::size_t>(k)] += a[static_cast<std::size_t>(k - i)];
    for (i64 k = deg + 1; k <= nd; ++k) a[static_cast<std::size_t>(k)] = 0.0;
  }
  a.resize(static_cast<std::size_t>(n1 * n2 + 1));
  return a;
}
// null distribution of the Wilcoxon signed-rank statistic W+: counts[s], s = 0..n(n+1)/2
inline Vec wsr_counts(i64 n) {
  const i64 top = n * (n + 1) / 2;
  Vec c(static_cast<std::size_t>(top + 1), 0.0);
  c[0] = 1.0;
  for (i64 r = 1; r <= n; ++r)
    for (i64 s = top; s >= r; --s) c[static_cast<std::size_t>(s)] += c[static_cast<std::size_t>(s - r)];
  return c;
}
inline Res2 finish_alt(f64 stat, f64 p_one, int alt) {
  return {stat, alt == 0 ? std::min(1.0, 2.0 * p_one) : std::min(1.0, p_one)};
}
}  // namespace impl

// ---------------------------------------------------------------------------------------------------------
// Mann-Whitney U (Wilcoxon rank-sum): returns (U of the first sample, p)
// ---------------------------------------------------------------------------------------------------------
inline Res2 mannwhitney_u(Span a, Span b, std::string_view alternative = "two-sided", std::string_view method = "auto", bool use_continuity = true) {
  const int alt = di::parse_alt(alternative), meth = impl::pick_method(method);
  const Vec x = impl::clean(a), y = impl::clean(b);
  if (alt == 2 || meth == 3 || x.empty() || y.empty()) return impl::nan2();
  const f64 n1 = static_cast<f64>(x.size()), n2 = static_cast<f64>(y.size()), n = n1 + n2;
  Vec all(x);
  all.insert(all.end(), y.begin(), y.end());
  std::vector<f64> ties;
  const Vec r = impl::avg_ranks(all, &ties);
  f64 r1 = 0.0;
  for (std::size_t i = 0; i < x.size(); ++i) r1 += r[i];
  const f64 u1 = r1 - n1 * (n1 + 1.0) / 2.0, u2 = n1 * n2 - u1;
  const f64 u = alt == 1 ? u1 : (alt == -1 ? u2 : std::max(u1, u2));
  const bool exact = meth == 1 || (meth == 0 && !(n1 > 8 && n2 > 8) && ties.empty());
  f64 p;
  if (exact) {
    if (x.size() + y.size() > 1000) return impl::nan2();
    const Vec c = impl::mwu_counts(static_cast<i64>(std::min(x.size(), y.size())), static_cast<i64>(std::max(x.size(), y.size())));
    f64 total = 0.0;
    for (f64 v : c) total += v;
    const std::size_t k = static_cast<std::size_t>(std::floor(u + 1e-9));  // P(U >= k)
    f64 s = 0.0;
    if (static_cast<f64>(k) > 0.5 * n1 * n2) {
      for (std::size_t j = k; j < c.size(); ++j) s += c[j];
      p = s / total;
    } else {
      for (std::size_t j = 0; j < k && j < c.size(); ++j) s += c[j];
      p = 1.0 - s / total;
    }
  } else {
    const f64 s = std::sqrt(n1 * n2 / 12.0 * ((n + 1.0) - impl::tie_sum(ties) / (n * (n - 1.0))));
    const f64 z = (u - n1 * n2 / 2.0 - (use_continuity ? 0.5 : 0.0)) / s;
    p = di::ndtr_sf(z);
  }
  return {u1, std::min(1.0, alt == 0 ? 2.0 * p : p)};
}

// ---------------------------------------------------------------------------------------------------------
// Wilcoxon signed-rank test (zeros are dropped): returns (statistic, p); statistic is min(W+, W-) two-sided, else W+
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline Res2 wilcoxon_core(const Vec& d_all, int alt, int meth, bool correction) {
  Vec d;
  f64 n_zero = 0.0;
  for (f64 v : d_all) {
    if (v == 0.0) n_zero += 1.0;
    else d.push_back(v);
  }
  const f64 n = static_cast<f64>(d.size()), n_tot = static_cast<f64>(d_all.size());
  if (d.empty()) return nan2();
  Vec ab(d.size());
  for (std::size_t i = 0; i < d.size(); ++i) ab[i] = std::fabs(d[i]);
  std::vector<f64> ties;
  const Vec r = avg_ranks(ab, &ties);
  f64 rp = 0.0, rm = 0.0;
  for (std::size_t i = 0; i < d.size(); ++i) (d[i] > 0.0 ? rp : rm) += r[i];
  const bool has_ties = !ties.empty();
  if (meth == 0) meth = n_tot > 50.0 ? 2 : ((has_ties || n_zero > 0.0) ? (n_tot <= 13.0 ? 4 : 2) : 1);
  const f64 stat = alt == 0 ? std::min(rp, rm) : rp;
  f64 p;
  if (meth == 1) {  // exact distribution of W+ for n untied nonzero values (statistic rounded conservatively when it is not an integer)
    if (n > 500.0) return nan2();
    const Vec c = wsr_counts(static_cast<i64>(n));
    const f64 total = std::ldexp(1.0, static_cast<int>(std::min(n, 1000.0)));
    auto cdf = [&](f64 k) { f64 s = 0.0; for (std::size_t j = 0; j < c.size() && static_cast<f64>(j) <= k; ++j) s += c[j]; return s / total; };
    auto sf = [&](f64 k) { f64 s = 0.0; for (std::size_t j = static_cast<std::size_t>(std::max(k, 0.0)); j < c.size(); ++j) s += c[j]; return s / total; };
    const f64 lo = cdf(std::ceil(rp)), hi = sf(std::floor(rp));
    p = alt == -1 ? lo : (alt == 1 ? hi : std::min(1.0, 2.0 * std::min(lo, hi)));
  } else if (meth == 4) {  // exact permutation distribution of W+ given the tied ranks (sign flips of the nonzero values)
    std::vector<f64> dist{1.0};  // indexed by 2 * rank sum
    for (f64 rk : r) {
      const std::size_t w = static_cast<std::size_t>(std::llround(2.0 * rk));
      std::vector<f64> nd(dist.size() + w, 0.0);
      for (std::size_t s = 0; s < dist.size(); ++s) { nd[s] += dist[s]; nd[s + w] += dist[s]; }
      dist.swap(nd);
    }
    f64 total = 0.0;
    for (f64 v : dist) total += v;
    const f64 obs = 2.0 * rp, gam = std::fabs(obs) * 2.2e-14;
    f64 lo = 0.0, hi = 0.0;
    for (std::size_t s = 0; s < dist.size(); ++s) {
      if (static_cast<f64>(s) <= obs + gam) lo += dist[s];
      if (static_cast<f64>(s) >= obs - gam) hi += dist[s];
    }
    lo /= total;
    hi /= total;
    p = alt == -1 ? lo : (alt == 1 ? hi : std::min(1.0, 2.0 * std::min(lo, hi)));
  } else {
    const f64 se = std::sqrt((n * (n + 1.0) * (2.0 * n + 1.0) - tie_sum(ties) / 2.0) / 24.0);
    f64 z = (rp - n * (n + 1.0) * 0.25) / se;
    if (correction) z -= (alt == 0 ? (z > 0.0 ? 1.0 : (z < 0.0 ? -1.0 : 0.0)) : (alt == 1 ? 1.0 : -1.0)) * 0.5 / se;
    p = alt == 1 ? di::ndtr_sf(z) : (alt == -1 ? di::ndtr(z) : std::min(1.0, 2.0 * di::ndtr_sf(std::fabs(z))));
  }
  return {stat, p};
}
}  // namespace impl
inline Res2 wilcoxon_signed_rank(Span a, Span b, std::string_view alternative = "two-sided", std::string_view method = "auto", bool correction = false) {
  const int alt = di::parse_alt(alternative), meth = impl::pick_method(method);
  if (alt == 2 || meth == 3 || a.size() != b.size()) return impl::nan2();
  Vec d;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!is_nan(a[i]) && !is_nan(b[i])) d.push_back(a[i] - b[i]);
  return impl::wilcoxon_core(d, alt, meth, correction);
}
inline Res2 wilcoxon_1samp(Span xs, f64 mu = 0.0, std::string_view alternative = "two-sided", std::string_view method = "auto", bool correction = false) {
  const int alt = di::parse_alt(alternative), meth = impl::pick_method(method);
  if (alt == 2 || meth == 3 || is_nan(mu)) return impl::nan2();
  Vec d = impl::clean(xs);
  for (f64& v : d) v -= mu;
  return impl::wilcoxon_core(d, alt, meth, correction);
}

// sign test: (number of values above the median value, exact binomial p-value); values equal to it are dropped
inline Res2 sign_test(Span xs, f64 median = 0.0, std::string_view alternative = "two-sided") {
  if (is_nan(median) || di::parse_alt(alternative) == 2) return impl::nan2();
  i64 pos = 0, neg = 0;
  for (f64 v : xs) {
    if (is_nan(v)) continue;
    if (v > median) ++pos;
    else if (v < median) ++neg;
  }
  if (pos + neg == 0) return impl::nan2();
  return {static_cast<f64>(pos), std::get<1>(binom_test(pos, pos + neg, 0.5, alternative))};
}
inline Res2 sign_test_paired(Span a, Span b, std::string_view alternative = "two-sided") {
  if (a.size() != b.size()) return impl::nan2();
  Vec d;
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!is_nan(a[i]) && !is_nan(b[i])) d.push_back(a[i] - b[i]);
  return sign_test(d, 0.0, alternative);
}

// ---------------------------------------------------------------------------------------------------------
// Kruskal-Wallis and Friedman
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline Res3 kruskal_core(const std::vector<Vec>& g) {
  if (!groups_ok(g, 1)) return nan3();
  Vec all;
  for (const Vec& v : g) all.insert(all.end(), v.begin(), v.end());
  const f64 n = static_cast<f64>(all.size());
  if (n < 2.0) return nan3();
  std::vector<f64> ties;
  const Vec r = avg_ranks(all, &ties);
  f64 h = 0.0;
  std::size_t pos = 0;
  for (const Vec& v : g) {
    f64 rs = 0.0;
    for (std::size_t i = 0; i < v.size(); ++i) rs += r[pos + i];
    pos += v.size();
    h += rs * rs / static_cast<f64>(v.size());
  }
  h = 12.0 / (n * (n + 1.0)) * h - 3.0 * (n + 1.0);
  const f64 c = 1.0 - tie_sum(ties) / (n * n * n - n);
  if (!(c > 0.0)) return nan3();
  h /= c;
  const f64 df = static_cast<f64>(g.size()) - 1.0;
  return {h, dist::chi2sf(h, df), df};
}
}  // namespace impl
inline Res3 kruskal_wallis(Span values, std::span<const i64> groups) { return impl::kruskal_core(impl::split_labels(values, groups)); }
inline Res3 kruskal_wallis_cols(const Matrix& data) { return impl::kruskal_core(impl::split_cols(data)); }
// Friedman test: rows are blocks (subjects), columns are treatments; needs at least 3 columns and no NaN
inline Res3 friedman_test(const Matrix& data) {
  const i64 n = data.rows, k = data.cols;
  if (n < 2 || k < 3) return impl::nan3();
  for (f64 v : data.a)
    if (!std::isfinite(v)) return impl::nan3();
  Vec colsum(static_cast<std::size_t>(k), 0.0);
  f64 ties = 0.0;
  for (i64 r = 0; r < n; ++r) {
    Vec row(static_cast<std::size_t>(k));
    for (i64 c = 0; c < k; ++c) row[static_cast<std::size_t>(c)] = data(r, c);
    std::vector<f64> t;
    const Vec rk = impl::avg_ranks(row, &t);
    ties += impl::tie_sum(t);
    for (i64 c = 0; c < k; ++c) colsum[static_cast<std::size_t>(c)] += rk[static_cast<std::size_t>(c)];
  }
  const f64 nn = static_cast<f64>(n), kk = static_cast<f64>(k);
  f64 ssbn = 0.0;
  for (f64 s : colsum) ssbn += s * s;
  const f64 c = 1.0 - ties / (kk * (kk * kk - 1.0) * nn);
  if (!(c > 0.0)) return impl::nan3();
  const f64 chi = (12.0 / (kk * nn * (kk + 1.0)) * ssbn - 3.0 * nn * (kk + 1.0)) / c;
  return {chi, dist::chi2sf(chi, kk - 1.0), kk - 1.0};
}

// Wald-Wolfowitz runs test of randomness about a cutoff (runs_test: the median). Values >= cutoff count as "above".
// Returns (z, p, number of runs); below 50 observations the deviation from the mean run count is reduced by 0.5 (SAS convention).
inline Res3 runs_test_cutoff(Span xs, f64 cutoff) {
  Vec x = impl::clean(xs);
  if (x.size() < 2) return impl::nan3();
  if (is_nan(cutoff)) return impl::nan3();
  f64 n1 = 0.0, n0 = 0.0, runs = 1.0;
  bool prev = x[0] >= cutoff;
  for (std::size_t i = 0; i < x.size(); ++i) {
    const bool cur = x[i] >= cutoff;
    (cur ? n1 : n0) += 1.0;
    if (i > 0 && cur != prev) runs += 1.0;
    prev = cur;
  }
  if (n0 < 1.0 || n1 < 1.0) return impl::nan3();
  const f64 n = n0 + n1, mu = 2.0 * n0 * n1 / n + 1.0, var = 2.0 * n0 * n1 * (2.0 * n0 * n1 - n) / (n * n * (n - 1.0));
  const f64 dev = runs - mu;
  const f64 num = n >= 50.0 ? dev : (dev > 0.5 ? dev - 0.5 : (dev < -0.5 ? dev + 0.5 : 0.0));
  const f64 z = num / std::sqrt(var);
  return {z, 2.0 * di::ndtr_sf(std::fabs(z)), runs};
}
// the same test about the sample median
inline Res3 runs_test(Span xs) {
  Vec x = impl::clean(xs);
  if (x.size() < 2) return impl::nan3();
  std::sort(x.begin(), x.end());
  return runs_test_cutoff(xs, impl::median_sorted(x));
}

// ---------------------------------------------------------------------------------------------------------
// Kolmogorov-Smirnov distributions
// ---------------------------------------------------------------------------------------------------------
namespace impl {
// P(D+_n >= d): one-sided Smirnov survival function (Birnbaum-Tingey sum, all terms positive)
inline f64 smirnov_sf(i64 n, f64 d) {
  if (n < 1 || is_nan(d)) return NaN;
  if (d <= 0.0) return 1.0;
  if (d >= 1.0) return 0.0;
  const f64 nn = static_cast<f64>(n);
  const i64 jmax = static_cast<i64>(std::floor(nn * (1.0 - d)));
  f64 s = 0.0;
  for (i64 j = 0; j <= jmax; ++j) {
    const f64 jj = static_cast<f64>(j), a = d + jj / nn, b = 1.0 - a;
    if (!(b > 0.0)) continue;
    s += std::exp(log_binomial_coefficient(nn, jj) + (jj - 1.0) * std::log(a) + (nn - jj) * std::log(b));
  }
  return std::min(1.0, d * s);
}
// Durbin matrix algorithm (Marsaglia-Tsang-Wang): P(D_n < d), cost O(m^3 log n) with m = 2 ceil(nd) - 1
inline f64 kolmogn_dmtw(i64 n, f64 d) {
  const f64 nd = static_cast<f64>(n) * d;
  if (nd <= 0.5) return 0.0;
  const i64 k = static_cast<i64>(std::ceil(nd)), m = 2 * k - 1;
  const f64 h = static_cast<f64>(k) - nd;
  const std::size_t M = static_cast<std::size_t>(m);
  std::vector<f64> v(M), w(M), H(M * M, 0.0);
  f64 fac = 1.0;
  for (i64 j = 1; j <= m; ++j) {
    v[static_cast<std::size_t>(j - 1)] = 1.0 - std::pow(h, static_cast<f64>(j));
    w[static_cast<std::size_t>(j - 1)] = fac;
    fac /= static_cast<f64>(j);
    v[static_cast<std::size_t>(j - 1)] *= fac;
  }
  v[M - 1] = (1.0 + std::pow(std::max(2.0 * h - 1.0, 0.0), static_cast<f64>(m)) - 2.0 * std::pow(h, static_cast<f64>(m))) * fac;
  for (std::size_t i = 1; i < M; ++i)
    for (std::size_t r = i - 1; r < M; ++r) H[r * M + i] = w[r - (i - 1)];
  for (std::size_t r = 0; r < M; ++r) H[r * M] = v[r];
  for (std::size_t c = 0; c < M; ++c) H[(M - 1) * M + c] = v[M - 1 - c];
  auto mul = [&](const std::vector<f64>& A, const std::vector<f64>& B) {
    std::vector<f64> C(M * M, 0.0);
    for (std::size_t i = 0; i < M; ++i)
      for (std::size_t l = 0; l < M; ++l) {
        const f64 a = A[i * M + l];
        if (a == 0.0) continue;
        for (std::size_t j = 0; j < M; ++j) C[i * M + j] += a * B[l * M + j];
      }
    return C;
  };
  std::vector<f64> P(M * M, 0.0);
  for (std::size_t i = 0; i < M; ++i) P[i * M + i] = 1.0;
  i64 nn = n;
  int expnt = 0, hexp = 0;
  const f64 ep128 = std::ldexp(1.0, 128), em128 = std::ldexp(1.0, -128);
  while (nn > 0) {
    if (nn % 2) { P = mul(P, H); expnt += hexp; }
    H = mul(H, H);
    hexp *= 2;
    if (std::fabs(H[(M / 2) * M + M / 2]) > ep128) {
      for (f64& x : H) x *= em128;
      hexp += 128;
    }
    nn /= 2;
  }
  f64 p = P[static_cast<std::size_t>(k - 1) * M + static_cast<std::size_t>(k - 1)];
  for (i64 i = 1; i <= n; ++i) {
    p = static_cast<f64>(i) * p / static_cast<f64>(n);
    if (std::fabs(p) < em128) { p *= ep128; expnt -= 128; }
  }
  return std::ldexp(p, expnt);
}
// Pelz-Good asymptotic series for P(D_n <= x), accurate for large n
inline f64 kolmogn_pelz_good(i64 n, f64 x) {
  if (x <= 0.0) return 0.0;
  if (x >= 1.0) return 1.0;
  const f64 pi = 3.14159265358979323846, pi2 = pi * pi, pi4 = pi2 * pi2, pi6 = pi4 * pi2, sqrt2pi = std::sqrt(2.0 * pi), sqrt3 = std::sqrt(3.0);
  const f64 z = std::sqrt(static_cast<f64>(n)) * x, z2 = z * z, z3 = z2 * z, z4 = z2 * z2, z6 = z4 * z2;
  const f64 qlog = -pi2 / 8.0 / z2;
  if (qlog < -708.0) return 0.0;
  f64 q = std::exp(qlog);
  const f64 k1a = -z2, k1b = pi2 / 4.0, k2a = 6.0 * z6 + 2.0 * z4, k2b = (2.0 * z4 - 5.0 * z2) * pi2 / 4.0, k2c = pi4 * (1.0 - 2.0 * z2) / 16.0;
  const f64 k3d = pi6 * (5.0 - 30.0 * z2) / 64.0, k3c = pi4 * (-60.0 * z2 + 212.0 * z4) / 16.0, k3b = pi2 * (135.0 * z4 - 96.0 * z6) / 4.0, k3a = -30.0 * z6 - 90.0 * std::pow(z, 8.0);
  f64 K[4] = {0.0, 0.0, 0.0, 0.0};
  const i64 maxk = static_cast<i64>(std::ceil(16.0 * z / pi));
  for (i64 k = maxk; k >= 1; --k) {
    const f64 mm = static_cast<f64>(2 * k - 1), m2 = mm * mm, m4 = m2 * m2, m6 = m4 * m2, qp = std::pow(q, 8.0 * static_cast<f64>(k));
    const f64 co[4] = {1.0, k1a + k1b * m2, k2a + k2b * m2 + k2c * m4, k3a + k3b * m2 + k3c * m4 + k3d * m6};
    for (int i = 0; i < 4; ++i) K[i] = K[i] * qp + co[i];
  }
  const f64 den[4] = {z, 6.0 * z4, 72.0 * std::pow(z, 7.0), 6480.0 * std::pow(z, 10.0)};
  for (int i = 0; i < 4; ++i) K[i] = K[i] * q * sqrt2pi / den[i];
  q = std::exp(-pi2 / 2.0 / z2);
  f64 k2e = 0.0, k3e = 0.0;
  for (i64 k = maxk; k >= 1; --k) {
    const f64 kk = static_cast<f64>(k * k), qp = std::pow(q, kk), kp = pi * static_cast<f64>(k);
    k2e += kk * qp;
    k3e += (sqrt3 * z + kp) * (sqrt3 * z - kp) * kk * qp;
  }
  K[2] += k2e * pi2 * sqrt2pi / (-36.0 * z3);
  K[3] += k3e * pi2 * sqrt2pi / (216.0 * z6);
  const f64 sn = std::sqrt(static_cast<f64>(n));
  return K[0] + K[1] / sn + K[2] / static_cast<f64>(n) + K[3] / (sn * static_cast<f64>(n));
}
}  // namespace impl

// P(D_n >= d): two-sided Kolmogorov-Smirnov survival function for sample size n (exact; Simard-L'Ecuyer regime choices)
inline f64 kstwo_sf(f64 d, i64 n) {
  if (n < 1 || is_nan(d)) return NaN;
  if (d >= 1.0) return 0.0;
  if (d <= 0.0) return 1.0;
  const f64 nn = static_cast<f64>(n), t = nn * d;
  if (t <= 1.0) {  // Ruben-Gambino
    if (t <= 0.5) return 1.0;
    f64 prob = 1.0;
    for (i64 i = 1; i <= n; ++i) prob *= static_cast<f64>(i) / nn * (2.0 * t - 1.0);
    return std::clamp(1.0 - prob, 0.0, 1.0);
  }
  if (t >= nn - 1.0) return std::clamp(2.0 * std::pow(1.0 - d, nn), 0.0, 1.0);
  if (d >= 0.5) return std::clamp(2.0 * impl::smirnov_sf(n, d), 0.0, 1.0);
  const f64 nx2 = t * d;
  const i64 k = static_cast<i64>(std::ceil(t));
  if (n <= 140) {
    if (nx2 <= 4.0 && k <= 100) return std::clamp(1.0 - impl::kolmogn_dmtw(n, d), 0.0, 1.0);
    return std::clamp(2.0 * impl::smirnov_sf(n, d), 0.0, 1.0);
  }
  if (nx2 >= 370.0) return 0.0;
  if (nx2 >= 2.2) return std::clamp(2.0 * impl::smirnov_sf(n, d), 0.0, 1.0);
  if (n <= 100000 && nn * std::pow(d, 1.5) <= 1.4 && k <= 100) return std::clamp(1.0 - impl::kolmogn_dmtw(n, d), 0.0, 1.0);
  return std::clamp(1.0 - impl::kolmogn_pelz_good(n, d), 0.0, 1.0);
}
// P(D+_n >= d): one-sided exact survival function
inline f64 ksone_sf(f64 d, i64 n) { return impl::smirnov_sf(n, d); }
// survival function of the limiting Kolmogorov distribution: P(sqrt(n) D_n >= x) as n grows
inline f64 kolmogorov_sf(f64 x) {
  if (is_nan(x)) return NaN;
  if (x <= 0.0) return 1.0;
  const f64 pi = 3.14159265358979323846;
  if (x < 1.0) {
    f64 s = 0.0;
    for (int k = 1; k < 60; ++k) {
      const f64 e = std::exp(-static_cast<f64>((2 * k - 1) * (2 * k - 1)) * pi * pi / (8.0 * x * x));
      s += e;
      if (e < 1e-18 * s) break;
    }
    return std::clamp(1.0 - std::sqrt(2.0 * pi) / x * s, 0.0, 1.0);
  }
  f64 s = 0.0;
  for (int k = 1; k < 100; ++k) {
    const f64 e = std::exp(-2.0 * static_cast<f64>(k * k) * x * x);
    s += (k % 2 ? 1.0 : -1.0) * e;
    if (e < 1e-18 * std::fabs(s)) break;
  }
  return std::clamp(2.0 * s, 0.0, 1.0);
}

namespace impl {
template <class F>
inline Res2 ks_1samp_core(Span xs, F cdf, std::string_view alternative, std::string_view method) {
  const int alt = di::parse_alt(alternative), meth = pick_method(method);
  Vec x = clean(xs);
  if (alt == 2 || meth == 3 || x.empty()) return nan2();
  std::sort(x.begin(), x.end());
  const std::size_t n = x.size();
  const f64 nn = static_cast<f64>(n);
  f64 dp = -Inf, dm = -Inf;
  for (std::size_t i = 0; i < n; ++i) {
    const f64 f = cdf(x[i]);
    dp = std::max(dp, static_cast<f64>(i + 1) / nn - f);
    dm = std::max(dm, f - static_cast<f64>(i) / nn);
  }
  dp = std::max(dp, 0.0);
  dm = std::max(dm, 0.0);
  if (alt == 1) return {dp, ksone_sf(dp, static_cast<i64>(n))};
  if (alt == -1) return {dm, ksone_sf(dm, static_cast<i64>(n))};
  const f64 d = std::max(dp, dm);
  const bool exact = meth == 1 || (meth == 0 && n <= 10000);
  return {d, exact ? kstwo_sf(d, static_cast<i64>(n)) : kolmogorov_sf(d * std::sqrt(nn))};
}
}  // namespace impl
// one-sample Kolmogorov-Smirnov test against a fully specified normal, uniform(lo, hi) or exponential(scale) distribution
inline Res2 ks_norm_test(Span xs, f64 mu = 0.0, f64 sigma = 1.0, std::string_view alternative = "two-sided", std::string_view method = "auto") {
  if (!(sigma > 0.0) || is_nan(mu)) return impl::nan2();
  return impl::ks_1samp_core(xs, [&](f64 v) { return dist::normcdf(v, mu, sigma); }, alternative, method);
}
inline Res2 ks_uniform_test(Span xs, f64 lo = 0.0, f64 hi = 1.0, std::string_view alternative = "two-sided", std::string_view method = "auto") {
  if (!(hi > lo)) return impl::nan2();
  return impl::ks_1samp_core(xs, [&](f64 v) { return std::clamp((v - lo) / (hi - lo), 0.0, 1.0); }, alternative, method);
}
inline Res2 ks_expon_test(Span xs, f64 scale = 1.0, std::string_view alternative = "two-sided", std::string_view method = "auto") {
  if (!(scale > 0.0)) return impl::nan2();
  return impl::ks_1samp_core(xs, [&](f64 v) { return v <= 0.0 ? 0.0 : -std::expm1(-v / scale); }, alternative, method);
}
// two-sample Kolmogorov-Smirnov test: (D, p); exact lattice-path p-value unless both samples exceed 10000 (method "auto")
inline Res2 ks_2samp_test(Span a, Span b, std::string_view alternative = "two-sided", std::string_view method = "auto") {
  const int alt = di::parse_alt(alternative), meth = impl::pick_method(method);
  Vec x = impl::clean(a), y = impl::clean(b);
  if (alt == 2 || meth == 3 || x.empty() || y.empty()) return impl::nan2();
  std::sort(x.begin(), x.end());
  std::sort(y.begin(), y.end());
  const i64 m = static_cast<i64>(x.size()), n = static_cast<i64>(y.size());
  f64 dmax = 0.0, dmin = 0.0;
  std::size_t i = 0, j = 0;
  while (i < x.size() || j < y.size()) {
    const f64 v = i < x.size() ? (j < y.size() ? std::min(x[i], y[j]) : x[i]) : y[j];
    while (i < x.size() && x[i] <= v) ++i;
    while (j < y.size() && y[j] <= v) ++j;
    const f64 diff = static_cast<f64>(i) / static_cast<f64>(m) - static_cast<f64>(j) / static_cast<f64>(n);
    dmax = std::max(dmax, diff);
    dmin = std::max(dmin, -diff);
  }
  f64 d = alt == -1 ? dmin : (alt == 1 ? dmax : std::max(dmin, dmax));
  const i64 g = std::gcd(m, n);
  const f64 lcm = static_cast<f64>(m / g) * static_cast<f64>(n);
  bool exact = meth == 1 || (meth == 0 && std::max(m, n) <= 10000);
  if (meth == 1 && lcm >= 2147483647.0) exact = false;
  if (exact) {
    const i64 h = static_cast<i64>(std::llround(d * lcm));
    d = static_cast<f64>(h) / lcm;
    if (h == 0) return {d, 1.0};
    const i64 lim = h * g;  // exit when i*n - j*m >= lim (greater), j*m - i*n >= lim (less), |.| >= lim (two-sided)
    std::vector<f64> e(static_cast<std::size_t>(n + 1), 1.0), cur(static_cast<std::size_t>(n + 1), 1.0);
    for (i64 ii = 0; ii <= m; ++ii) {
      for (i64 jj = 0; jj <= n; ++jj) {
        const i64 s = ii * n - jj * m;
        const bool out = alt == 1 ? s >= lim : (alt == -1 ? -s >= lim : std::llabs(s) >= lim);
        f64 val;
        if (out) val = 1.0;
        else if (ii == 0 && jj == 0) val = 0.0;
        else {
          const f64 tot = static_cast<f64>(ii + jj);
          val = (ii > 0 ? static_cast<f64>(ii) / tot * e[static_cast<std::size_t>(jj)] : 0.0) + (jj > 0 ? static_cast<f64>(jj) / tot * cur[static_cast<std::size_t>(jj - 1)] : 0.0);
        }
        cur[static_cast<std::size_t>(jj)] = val;
      }
      e.swap(cur);
    }
    return {d, std::clamp(e[static_cast<std::size_t>(n)], 0.0, 1.0)};
  }
  const f64 big = static_cast<f64>(std::max(m, n)), small = static_cast<f64>(std::min(m, n)), en = big * small / (big + small);
  if (alt == 0) return {d, kstwo_sf(d, static_cast<i64>(std::llround(en)))};
  const f64 z = std::sqrt(en) * d;
  return {d, std::clamp(std::exp(-2.0 * z * z - 2.0 * z * (big + 2.0 * small) / std::sqrt(big * small * (big + small)) / 3.0), 0.0, 1.0)};
}

// ---------------------------------------------------------------------------------------------------------
// normality tests
// ---------------------------------------------------------------------------------------------------------
namespace impl {
inline f64 poly(const f64* c, int nord, f64 x) {  // c[0] + c[1] x + ... (Royston's poly)
  f64 r = c[0];
  if (nord > 1) {
    f64 p = x * c[nord - 1];
    for (int j = nord - 2; j > 0; --j) p = (p + c[j]) * x;
    r += p;
  }
  return r;
}
inline bool moments(const Vec& x, f64& m, f64& s2b, f64& skew, f64& kurt) {  // biased central moments
  const f64 n = static_cast<f64>(x.size());
  f64 s = 0.0;
  for (f64 v : x) s += v;
  m = s / n;
  f64 m2 = 0.0, m3 = 0.0, m4 = 0.0;
  for (f64 v : x) { const f64 d = v - m; m2 += d * d; m3 += d * d * d; m4 += d * d * d * d; }
  m2 /= n; m3 /= n; m4 /= n;
  s2b = m2;
  if (!(m2 > 0.0)) return false;
  skew = m3 / std::pow(m2, 1.5);
  kurt = m4 / (m2 * m2);
  return true;
}
}  // namespace impl

// Shapiro-Wilk test of normality (Royston 1995, algorithm AS R94): (W, p); needs 3 <= n and a non-constant sample
inline Res2 shapiro_wilk(Span xs) {
  Vec x = impl::clean(xs);
  const std::size_t nn = x.size();
  if (nn < 3) return impl::nan2();
  std::sort(x.begin(), x.end());
  const f64 range = x.back() - x.front(), an = static_cast<f64>(nn);
  if (!(range >= 1e-19)) return impl::nan2();
  const std::size_t h = nn / 2;
  static const f64 g[2] = {-2.273, 0.459};
  static const f64 c1[6] = {0.0, 0.221157, -0.147981, -2.07119, 4.434685, -2.706056};
  static const f64 c2[6] = {0.0, 0.042981, -0.293762, -1.752461, 5.682633, -3.582633};
  static const f64 c3[4] = {0.544, -0.39978, 0.025054, -6.714e-4};
  static const f64 c4[4] = {1.3822, -0.77857, 0.062767, -0.0020322};
  static const f64 c5[4] = {-1.5861, -0.31082, -0.083751, 0.0038915};
  static const f64 c6[3] = {-0.4803, -0.082676, 0.0030302};
  Vec a(h + 1, 0.0), m(h + 1, 0.0);  // 1-based
  if (nn == 3) {
    a[1] = std::sqrt(0.5);
  } else {
    const f64 an25 = an + 0.25;
    f64 summ2 = 0.0;
    for (std::size_t i = 1; i <= h; ++i) {
      m[i] = dist::normppf((static_cast<f64>(i) - 0.375) / an25);
      summ2 += m[i] * m[i];
    }
    summ2 *= 2.0;
    const f64 ssumm2 = std::sqrt(summ2), rsn = 1.0 / std::sqrt(an);
    const f64 a1 = impl::poly(c1, 6, rsn) - m[1] / ssumm2;
    std::size_t i1;
    f64 fac;
    if (nn > 5) {
      i1 = 3;
      const f64 a2 = -m[2] / ssumm2 + impl::poly(c2, 6, rsn);
      fac = std::sqrt((summ2 - 2.0 * m[1] * m[1] - 2.0 * m[2] * m[2]) / (1.0 - 2.0 * a1 * a1 - 2.0 * a2 * a2));
      a[2] = a2;
    } else {
      i1 = 2;
      fac = std::sqrt((summ2 - 2.0 * m[1] * m[1]) / (1.0 - 2.0 * a1 * a1));
    }
    a[1] = a1;
    for (std::size_t i = i1; i <= h; ++i) a[i] = -m[i] / fac;
  }
  // full antisymmetric coefficient vector, data scaled by the range
  Vec coef(nn, 0.0);
  for (std::size_t i = 0; i < h; ++i) { coef[i] = -a[i + 1]; coef[nn - 1 - i] = a[i + 1]; }
  f64 sx = 0.0, sa = 0.0;
  for (std::size_t i = 0; i < nn; ++i) { sx += x[i] / range; sa += coef[i]; }
  sx /= an;
  sa /= an;
  f64 ssa = 0.0, ssx = 0.0, sax = 0.0;
  for (std::size_t i = 0; i < nn; ++i) {
    const f64 asa = coef[i] - sa, xsx = x[i] / range - sx;
    ssa += asa * asa;
    ssx += xsx * xsx;
    sax += asa * xsx;
  }
  const f64 ssassx = std::sqrt(ssa * ssx);
  const f64 w1 = (ssassx - sax) * (ssassx + sax) / (ssa * ssx), w = 1.0 - w1;
  if (nn == 3) {
    const f64 pi6 = 1.90985931710274, stqr = 1.04719755119660;
    return {w, std::max(0.0, pi6 * (std::asin(std::sqrt(w)) - stqr))};
  }
  f64 y = std::log(w1), mm, s;
  const f64 lx = std::log(an);
  if (nn <= 11) {
    const f64 gamma = impl::poly(g, 2, an);
    if (y >= gamma) return {w, 1e-99};
    y = -std::log(gamma - y);
    mm = impl::poly(c3, 4, an);
    s = std::exp(impl::poly(c4, 4, an));
  } else {
    mm = impl::poly(c5, 4, lx);
    s = std::exp(impl::poly(c6, 3, lx));
  }
  return {w, dist::normsf(y, mm, s)};
}

// Anderson-Darling normality test with estimated mean and variance: (A^2, adjusted A^2, p) using the D'Agostino-Stephens p-value formulas; n >= 8
inline Res3 anderson_darling_norm(Span xs) {
  Vec x = impl::clean(xs);
  const std::size_t n = x.size();
  if (n < 8) return impl::nan3();
  f64 mean, var;
  impl::mean_var(x, mean, var);
  if (!(var > 0.0)) return impl::nan3();
  std::sort(x.begin(), x.end());
  const f64 sd = std::sqrt(var), nn = static_cast<f64>(n);
  f64 s = 0.0;
  for (std::size_t i = 0; i < n; ++i)
    s += static_cast<f64>(2 * (i + 1) - 1) * (dist::normlogcdf((x[i] - mean) / sd) + dist::normlogcdf(-(x[n - 1 - i] - mean) / sd));
  const f64 a2 = -nn - s / nn, a2a = a2 * (1.0 + 0.75 / nn + 2.25 / (nn * nn));
  f64 p;
  if (a2a >= 0.6) p = std::exp(1.2937 - 5.709 * a2a + 0.0186 * a2a * a2a);
  else if (a2a >= 0.34) p = std::exp(0.9177 - 4.279 * a2a - 1.38 * a2a * a2a);
  else if (a2a > 0.2) p = 1.0 - std::exp(-8.318 + 42.796 * a2a - 59.938 * a2a * a2a);
  else p = 1.0 - std::exp(-13.436 + 101.14 * a2a - 223.73 * a2a * a2a);
  return {a2, a2a, std::clamp(p, 0.0, 1.0)};
}

// Jarque-Bera test of normality from sample skewness and kurtosis: (JB, p)
inline Res2 jarque_bera(Span xs) {
  const Vec x = impl::clean(xs);
  f64 m, m2, sk, ku;
  if (x.size() < 2 || !impl::moments(x, m, m2, sk, ku)) return impl::nan2();
  const f64 jb = static_cast<f64>(x.size()) / 6.0 * (sk * sk + (ku - 3.0) * (ku - 3.0) / 4.0);
  return {jb, dist::chi2sf(jb, 2.0)};
}

// D'Agostino-Pearson omnibus normality test (skewness and kurtosis tests combined): (K^2, p); n >= 8
inline Res2 dagostino_pearson(Span xs) {
  const Vec x = impl::clean(xs);
  f64 m, m2, sk, ku;
  if (x.size() < 8 || !impl::moments(x, m, m2, sk, ku)) return impl::nan2();
  const f64 n = static_cast<f64>(x.size());
  const f64 y = sk * std::sqrt((n + 1.0) * (n + 3.0) / (6.0 * (n - 2.0)));
  const f64 beta2 = 3.0 * (n * n + 27.0 * n - 70.0) * (n + 1.0) * (n + 3.0) / ((n - 2.0) * (n + 5.0) * (n + 7.0) * (n + 9.0));
  const f64 w2 = -1.0 + std::sqrt(2.0 * (beta2 - 1.0)), delta = 1.0 / std::sqrt(0.5 * std::log(w2)), alpha = std::sqrt(2.0 / (w2 - 1.0));
  const f64 yy = y == 0.0 ? 1.0 : y, z1 = delta * std::asinh(yy / alpha);
  const f64 e = 3.0 * (n - 1.0) / (n + 1.0), varb2 = 24.0 * n * (n - 2.0) * (n - 3.0) / ((n + 1.0) * (n + 1.0) * (n + 3.0) * (n + 5.0));
  const f64 xk = (ku - e) / std::sqrt(varb2);
  const f64 sqrtbeta1 = 6.0 * (n * n - 5.0 * n + 2.0) / ((n + 7.0) * (n + 9.0)) * std::sqrt(6.0 * (n + 3.0) * (n + 5.0) / (n * (n - 2.0) * (n - 3.0)));
  const f64 A = 6.0 + 8.0 / sqrtbeta1 * (2.0 / sqrtbeta1 + std::sqrt(1.0 + 4.0 / (sqrtbeta1 * sqrtbeta1)));
  const f64 term1 = 1.0 - 2.0 / (9.0 * A), denom = 1.0 + xk * std::sqrt(2.0 / (A - 4.0));
  const f64 term2 = denom == 0.0 ? NaN : (denom < 0.0 ? -1.0 : 1.0) * std::cbrt((1.0 - 2.0 / A) / std::fabs(denom));
  const f64 z2 = (term1 - term2) / std::sqrt(2.0 / (9.0 * A));
  const f64 k2 = z1 * z1 + z2 * z2;
  return {k2, dist::chi2sf(k2, 2.0)};
}

}  // namespace scrub::math::tests
