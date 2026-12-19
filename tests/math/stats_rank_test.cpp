// Generated from the catalog definitions; expected values come from numpy/scipy/sklearn/statsmodels.
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/stats_rank.hpp>
#include "check.hpp"

using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Vec;

namespace {
[[maybe_unused]] bool close_to(double a, double e, double tol) {
  if (std::isnan(a) && std::isnan(e)) return true;
  if (std::isinf(a) || std::isinf(e)) return a == e;
  const double d = std::fabs(a - e);
  return d <= 1e-12 || d <= tol * std::fmax(std::fabs(a), std::fabs(e));
}
[[maybe_unused]] void chk(const char* label, double a, double e, double tol) {
  ++scrub_test::checks();
  if (!close_to(a, e, tol)) {
    ++scrub_test::failures();
    std::printf("  %s: got %.17g expected %.17g (tol %g)\n", label, a, e, tol);
  }
}
[[maybe_unused]] void chk_vec(const char* label, const std::vector<double>& a, const std::vector<double>& e, double tol) {
  ++scrub_test::checks();
  if (a.size() != e.size()) {
    ++scrub_test::failures();
    std::printf("  %s: size %zu expected %zu\n", label, a.size(), e.size());
    return;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!close_to(a[i], e[i], tol)) {
      ++scrub_test::failures();
      std::printf("  %s[%zu]: got %.17g expected %.17g (tol %g)\n", label, i, a[i], e[i], tol);
      return;
    }
}
[[maybe_unused]] void chk_ints(const char* label, const std::vector<std::int64_t>& a, const std::vector<std::int64_t>& e) {
  ++scrub_test::checks();
  if (a != e) {
    ++scrub_test::failures();
    std::printf("  %s: integer vectors differ (sizes %zu vs %zu)\n", label, a.size(), e.size());
  }
}
[[maybe_unused]] void chk_i(const char* label, std::int64_t a, std::int64_t e) {
  ++scrub_test::checks();
  if (a != e) {
    ++scrub_test::failures();
    std::printf("  %s: got %lld expected %lld\n", label, static_cast<long long>(a), static_cast<long long>(e));
  }
}
[[maybe_unused]] void chk_mat(const char* label, const Matrix& m, long r, long c, const std::vector<double>& e, double tol) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) {
    ++scrub_test::failures();
    std::printf("  %s: shape %lldx%lld expected %ldx%ld\n", label, static_cast<long long>(m.rows), static_cast<long long>(m.cols), r, c);
    return;
  }
  for (std::size_t i = 0; i < e.size(); ++i)
    if (!close_to(m.a[i], e[i], tol)) {
      ++scrub_test::failures();
      std::printf("  %s[%zu]: got %.17g expected %.17g (tol %g)\n", label, i, m.a[i], e[i], tol);
      return;
    }
}
[[maybe_unused]] Matrix mk(long r, long c, std::initializer_list<double> v) {
  Matrix m(r, c, 0.0);
  std::size_t i = 0;
  for (double d : v) m.a[i++] = d;
  return m;
}
[[maybe_unused]] bool all_nan(const std::vector<double>& v) {
  for (double d : v) if (!std::isnan(d)) return false;
  return true;
}
[[maybe_unused]] bool invalid_mat(const Matrix& m) { return m.empty() || all_nan(m.a); }
}  // namespace

TEST(rank_0) {
  chk_vec("rank#0", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "average", false), Vec{1.0, 2.5, 2.5, 4.0, 6.0, 6.0, 6.0, 8.0}, 1e-10);
  chk_vec("rank#1", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "average", false), Vec{1.0, 2.5, 2.5, 4.0, 6.0, 6.0, 6.0, 8.0}, 1e-10);
  chk_vec("rank#2", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "average", true), Vec{8.0, 6.5, 6.5, 5.0, 3.0, 3.0, 3.0, 1.0}, 1e-10);
  chk_vec("rank#3", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "min", false), Vec{1.0, 2.0, 2.0, 4.0, 5.0, 5.0, 5.0, 8.0}, 1e-10);
  chk_vec("rank#4", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "min", true), Vec{8.0, 6.0, 6.0, 5.0, 2.0, 2.0, 2.0, 1.0}, 1e-10);
  chk_vec("rank#5", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "max", false), Vec{1.0, 3.0, 3.0, 4.0, 7.0, 7.0, 7.0, 8.0}, 1e-10);
  chk_vec("rank#6", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "max", true), Vec{8.0, 7.0, 7.0, 5.0, 4.0, 4.0, 4.0, 1.0}, 1e-10);
  chk_vec("rank#7", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "dense", false), Vec{1.0, 2.0, 2.0, 3.0, 4.0, 4.0, 4.0, 5.0}, 1e-10);
  chk_vec("rank#8", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "dense", true), Vec{5.0, 4.0, 4.0, 3.0, 2.0, 2.0, 2.0, 1.0}, 1e-10);
  chk_vec("rank#9", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "ordinal", false), Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0}, 1e-10);
  chk_vec("rank#10", scrub::math::stats::rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "ordinal", true), Vec{8.0, 6.0, 7.0, 5.0, 2.0, 3.0, 4.0, 1.0}, 1e-10);
  CHECK((scrub::math::stats::rank(Vec{}, "average", false)).empty());
}
TEST(rank_average_0) {
  chk_vec("rank_average#0", scrub::math::stats::rank_average(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{1.0, 2.5, 2.5, 4.0, 6.0, 6.0, 6.0, 8.0}, 1e-10);
  CHECK((scrub::math::stats::rank_average(Vec{})).empty());
}
TEST(rank_min_0) {
  chk_vec("rank_min#0", scrub::math::stats::rank_min(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{1.0, 2.0, 2.0, 4.0, 5.0, 5.0, 5.0, 8.0}, 1e-10);
  CHECK((scrub::math::stats::rank_min(Vec{})).empty());
}
TEST(rank_max_0) {
  chk_vec("rank_max#0", scrub::math::stats::rank_max(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{1.0, 3.0, 3.0, 4.0, 7.0, 7.0, 7.0, 8.0}, 1e-10);
  CHECK((scrub::math::stats::rank_max(Vec{})).empty());
}
TEST(rank_dense_0) {
  chk_vec("rank_dense#0", scrub::math::stats::rank_dense(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{1.0, 2.0, 2.0, 3.0, 4.0, 4.0, 4.0, 5.0}, 1e-10);
  CHECK((scrub::math::stats::rank_dense(Vec{})).empty());
}
TEST(rank_ordinal_0) {
  chk_vec("rank_ordinal#0", scrub::math::stats::rank_ordinal(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0}, 1e-10);
  CHECK((scrub::math::stats::rank_ordinal(Vec{})).empty());
}
TEST(percent_rank_0) {
  chk_vec("percent_rank#0", scrub::math::stats::percent_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{0.0, 0.14285714285714285, 0.14285714285714285, 0.42857142857142855, 0.5714285714285714, 0.5714285714285714, 0.5714285714285714, 1.0}, 1e-10);
  CHECK((scrub::math::stats::percent_rank(Vec{})).empty());
}
TEST(cume_dist_0) {
  chk_vec("cume_dist#0", scrub::math::stats::cume_dist(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), Vec{0.125, 0.375, 0.375, 0.5, 0.875, 0.875, 0.875, 1.0}, 1e-10);
  CHECK((scrub::math::stats::cume_dist(Vec{})).empty());
}
TEST(ecdf_0) {
  chk("ecdf#0", scrub::math::stats::ecdf(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 35.0), 0.5, 1e-10);
  chk("ecdf#0 with NaN rows", scrub::math::stats::ecdf(Vec{NaN, 10.0, 20.0, 20.0, 30.0, NaN, 40.0, 40.0, 40.0, 50.0, NaN}, 35.0), 0.5, 1e-10);
  chk("ecdf#1", scrub::math::stats::ecdf(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 5.0), 0.0, 1e-10);
  chk("ecdf#2", scrub::math::stats::ecdf(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 50.0), 1.0, 1e-10);
  chk("ecdf#3", scrub::math::stats::ecdf(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 20.0), 0.375, 1e-10);
  chk("ecdf empty", scrub::math::stats::ecdf(Vec{}, 35.0), NaN, 0);
}
TEST(percentile_rank_0) {
  chk("percentile_rank#0", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 30.0, "rank"), 50.0, 1e-10);
  chk("percentile_rank#0 with NaN rows", scrub::math::stats::percentile_rank(Vec{NaN, 10.0, 20.0, 20.0, 30.0, NaN, 40.0, 40.0, 40.0, 50.0, NaN}, 30.0, "rank"), 50.0, 1e-10);
  chk("percentile_rank#1", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 40.0, "rank"), 75.0, 1e-10);
  chk("percentile_rank#2", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 40.0, "weak"), 87.5, 1e-10);
  chk("percentile_rank#3", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 40.0, "strict"), 50.0, 1e-10);
  chk("percentile_rank#4", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 40.0, "mean"), 68.75, 1e-10);
  chk("percentile_rank#5", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 5.0, "rank"), 0.0, 1e-10);
  chk("percentile_rank#6", scrub::math::stats::percentile_rank(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 99.0, "weak"), 100.0, 1e-10);
  chk("percentile_rank empty", scrub::math::stats::percentile_rank(Vec{}, 30.0, "rank"), NaN, 0);
}
TEST(percentile_ranks_0) {
  chk_vec("percentile_ranks#0", scrub::math::stats::percentile_ranks(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "rank"), Vec{12.5, 31.25, 31.25, 50.0, 75.0, 75.0, 75.0, 100.0}, 1e-10);
  chk_vec("percentile_ranks#1", scrub::math::stats::percentile_ranks(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "weak"), Vec{12.5, 37.5, 37.5, 50.0, 87.5, 87.5, 87.5, 100.0}, 1e-10);
  chk_vec("percentile_ranks#2", scrub::math::stats::percentile_ranks(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "strict"), Vec{0.0, 12.5, 12.5, 37.5, 50.0, 50.0, 50.0, 87.5}, 1e-10);
  chk_vec("percentile_ranks#3", scrub::math::stats::percentile_ranks(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, "mean"), Vec{6.25, 25.0, 25.0, 43.75, 68.75, 68.75, 68.75, 93.75}, 1e-10);
  CHECK((scrub::math::stats::percentile_ranks(Vec{}, "rank")).empty());
}
TEST(count_duplicates_0) {
  chk_i("count_duplicates#0", scrub::math::stats::count_duplicates(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}), 3);
  chk_i("count_duplicates#0 with NaN rows", scrub::math::stats::count_duplicates(Vec{NaN, 10.0, 20.0, 20.0, 30.0, NaN, 40.0, 40.0, 40.0, 50.0, NaN}), 3);
  chk_i("count_duplicates empty", static_cast<std::int64_t>(scrub::math::stats::count_duplicates(Vec{})), 0);
}
TEST(rank_uniform_0) {
  chk_vec("rank_uniform#0", scrub::math::stats::rank_uniform(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), Vec{0.3125, 0.4375, 0.1875, 0.9375, 0.5625, 0.6875, 0.0625, 0.8125}, 1e-10);
  CHECK((scrub::math::stats::rank_uniform(Vec{})).empty());
}
TEST(rank_gauss_0) {
  chk_vec("rank_gauss#0", scrub::math::stats::rank_gauss(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), Vec{-0.4727891209922674, -0.15250597424624437, -0.8524950342746941, 1.4342001596863792, 0.15250597424624424, 0.4727891209922672, -1.4342001596863792, 0.8524950342746939}, 1e-10);
  CHECK((scrub::math::stats::rank_gauss(Vec{})).empty());
}
TEST(van_der_waerden_scores_0) {
  chk_vec("van_der_waerden_scores#0", scrub::math::stats::van_der_waerden_scores(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), Vec{-0.43072729929545756, -0.13971029888186212, -0.7647096737863871, 1.2206403488473496, 0.13971029888186212, 0.43072729929545744, -1.22064034884735, 0.7647096737863871}, 1e-10);
  CHECK((scrub::math::stats::van_der_waerden_scores(Vec{})).empty());
}
TEST(ntile_0) {
  chk_ints("ntile#0", scrub::math::stats::ntile(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), std::vector<std::int64_t>{1, 1, 1, 2, 2, 2, 3, 3, 4, 4});
  chk_ints("ntile#1", scrub::math::stats::ntile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 3), std::vector<std::int64_t>{1, 2, 1, 3, 2, 2, 1, 3});
  chk_ints("ntile#2", scrub::math::stats::ntile(Vec{5.0, 1.0, 4.0}, 5), std::vector<std::int64_t>{3, 1, 2});
  CHECK((scrub::math::stats::ntile(Vec{}, 4)).empty());
}
TEST(quantile_bins_0) {
  chk_ints("quantile_bins#0", scrub::math::stats::quantile_bins(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), std::vector<std::int64_t>{0, 0, 0, 1, 1, 2, 2, 3, 3, 3});
  chk_ints("quantile_bins#1", scrub::math::stats::quantile_bins(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 3), std::vector<std::int64_t>{0, 1, 0, 2, 1, 2, 0, 2});
  chk_ints("quantile_bins#2", scrub::math::stats::quantile_bins(Vec{10.0, 20.0, 20.0, 30.0, 40.0, 40.0, 40.0, 50.0}, 4), std::vector<std::int64_t>{0, 1, 1, 1, 3, 3, 3, 3});
  CHECK((scrub::math::stats::quantile_bins(Vec{}, 4)).empty());
}
TEST(equal_width_bins_0) {
  chk_ints("equal_width_bins#0", scrub::math::stats::equal_width_bins(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), std::vector<std::int64_t>{0, 0, 0, 0, 0, 0, 0, 0, 1, 3});
  chk_ints("equal_width_bins#1", scrub::math::stats::equal_width_bins(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 5), std::vector<std::int64_t>{0, 2, 0, 4, 2, 3, 0, 3});
  chk_ints("equal_width_bins#2", scrub::math::stats::equal_width_bins(Vec{3.0, 3.0, 3.0}, 3), std::vector<std::int64_t>{1, 1, 1});
  CHECK((scrub::math::stats::equal_width_bins(Vec{}, 4)).empty());
}
TEST(bin_counts_0) {
  chk_ints("bin_counts#0", scrub::math::stats::bin_counts(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), std::vector<std::int64_t>{8, 1, 0, 1});
  chk_ints("bin_counts#0 with NaN rows", scrub::math::stats::bin_counts(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 4), std::vector<std::int64_t>{8, 1, 0, 1});
  chk_ints("bin_counts#1", scrub::math::stats::bin_counts(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 5), std::vector<std::int64_t>{3, 0, 2, 2, 1});
  chk_ints("bin_counts#2", scrub::math::stats::bin_counts(Vec{3.0, 3.0, 3.0}, 3), std::vector<std::int64_t>{0, 3, 0});
  CHECK((scrub::math::stats::bin_counts(Vec{}, 4)).empty());
}
TEST(bin_edges_0) {
  chk_vec("bin_edges#0", scrub::math::stats::bin_edges(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), Vec{12.0, 84.0, 156.0, 228.0, 300.0}, 1e-10);
  chk_vec("bin_edges#0 with NaN rows", scrub::math::stats::bin_edges(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 4), Vec{12.0, 84.0, 156.0, 228.0, 300.0}, 1e-10);
  chk_vec("bin_edges#1", scrub::math::stats::bin_edges(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 5), Vec{1.8, 3.22, 4.640000000000001, 6.0600000000000005, 7.48, 8.9}, 1e-10);
  chk_vec("bin_edges#2", scrub::math::stats::bin_edges(Vec{3.0, 3.0, 3.0}, 2), Vec{2.5, 3.0, 3.5}, 1e-10);
  CHECK((scrub::math::stats::bin_edges(Vec{}, 4)).empty());
}

TEST(rank_hand_checked) {
  using namespace scrub::math::stats;
  // NaN keeps its slot and is not ranked
  Vec r = rank_average(Vec{3, NaN, 1, 2});
  CHECK(r.size() == 4 && std::isnan(r[1]) && r[0] == 3.0 && r[2] == 1.0 && r[3] == 2.0);
  Vec p = percent_rank(Vec{5, NaN, 7, 6});
  CHECK(std::isnan(p[1]) && p[0] == 0.0 && p[2] == 1.0 && p[3] == 0.5);
  CHECK(rank(Vec{1, 2}, "bogus", false).empty());
  CHECK(rank(Vec{}, "average", false).empty());
  CHECK_NAN(percentile_rank(Vec{1, 2, 3}, 2.0, "bogus"));
  CHECK(percentile_ranks(Vec{1, 2}, "bogus").empty());
  auto nt = ntile(Vec{4, NaN, 1, 3, 2}, 2);
  CHECK(nt.size() == 5 && nt[1] == 0 && nt[2] == 1 && nt[4] == 1 && nt[3] == 2 && nt[0] == 2);
  CHECK(ntile(Vec{1, 2}, 0).empty());
  auto qb = quantile_bins(Vec{1, NaN, 2, 3}, 2);
  CHECK(qb.size() == 4 && qb[1] == -1);
  CHECK(equal_width_bins(Vec{1, 2}, 0).empty());
  CHECK(bin_edges(Vec{1, 2}, 0).empty());
  CHECK(bin_counts(Vec{}, 3).empty());
  CHECK(cume_dist(Vec{2, 1, 2}).size() == 3);
  CHECK_NAN(ecdf(Vec{}, 1.0));
  CHECK_NAN(ecdf(Vec{1, 2}, NaN));
  // rank-based scores are symmetric about 0 and monotone
  Vec g = rank_gauss(Vec{10, 20, 30, 40, 50});
  CHECK_ABS(g[2], 0.0, 1e-15);
  CHECK_NEAR(g[0], -g[4], 1e-14);
  CHECK(g[0] < g[1] && g[1] < g[2]);
  // quantile function accuracy against scipy.special.ndtri
  chk("norm_ppf(1e-300)", scrub::math::stats::detail::norm_ppf(1e-300), -37.0470962993612, 1e-13);
  chk("norm_ppf(1e-100)", scrub::math::stats::detail::norm_ppf(1e-100), -21.273453560965322, 1e-13);
  chk("norm_ppf(1e-10)", scrub::math::stats::detail::norm_ppf(1e-10), -6.361340902404056, 1e-13);
  chk("norm_ppf(1e-05)", scrub::math::stats::detail::norm_ppf(1e-05), -4.264890793922825, 1e-13);
  chk("norm_ppf(0.001)", scrub::math::stats::detail::norm_ppf(0.001), -3.090232306167813, 1e-13);
  chk("norm_ppf(0.025)", scrub::math::stats::detail::norm_ppf(0.025), -1.9599639845400545, 1e-13);
  chk("norm_ppf(0.3)", scrub::math::stats::detail::norm_ppf(0.3), -0.5244005127080409, 1e-13);
  chk("norm_ppf(0.5)", scrub::math::stats::detail::norm_ppf(0.5), 0.0, 1e-13);
  chk("norm_ppf(0.7)", scrub::math::stats::detail::norm_ppf(0.7), 0.5244005127080407, 1e-13);
  chk("norm_ppf(0.975)", scrub::math::stats::detail::norm_ppf(0.975), 1.959963984540054, 1e-13);
  chk("norm_ppf(0.999)", scrub::math::stats::detail::norm_ppf(0.999), 3.090232306167813, 1e-13);
  chk("norm_ppf(0.9999999999)", scrub::math::stats::detail::norm_ppf(0.9999999999), 6.361340889697422, 1e-13);
  chk("norm_ppf(0.999999999999999)", scrub::math::stats::detail::norm_ppf(0.999999999999999), 7.941444487415979, 1e-13);
  CHECK(scrub::math::stats::detail::norm_ppf(0.0) == -Inf);
  CHECK(scrub::math::stats::detail::norm_ppf(1.0) == Inf);
  CHECK_NAN(scrub::math::stats::detail::norm_ppf(1.5));
}

