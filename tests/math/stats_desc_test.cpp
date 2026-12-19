// Generated from the catalog definitions; expected values come from numpy/scipy/sklearn/statsmodels.
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/stats_desc.hpp>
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

TEST(sum_0) {
  chk("sum#0", scrub::math::stats::sum(Vec{1.5, 2.5, 3.0, 4.0}), 11.0, 1e-10);
  chk("sum#0 with NaN rows", scrub::math::stats::sum(Vec{NaN, 1.5, 2.5, NaN, 3.0, 4.0, NaN}), 11.0, 1e-10);
  chk("sum empty", scrub::math::stats::sum(Vec{}), 0.0, 0);
}
TEST(product_0) {
  chk("product#0", scrub::math::stats::product(Vec{1.5, 2.0, 4.0, 0.5}), 6.0, 1e-10);
  chk("product#0 with NaN rows", scrub::math::stats::product(Vec{NaN, 1.5, 2.0, NaN, 4.0, 0.5, NaN}), 6.0, 1e-10);
  chk("product empty", scrub::math::stats::product(Vec{}), 1.0, 0);
}
TEST(count_valid_0) {
  chk_i("count_valid#0", scrub::math::stats::count_valid(Vec{1.0, NaN, 3.0, 4.0, NaN}), 3);
  chk_i("count_valid empty", static_cast<std::int64_t>(scrub::math::stats::count_valid(Vec{})), 0);
}
TEST(count_missing_0) {
  chk_i("count_missing#0", scrub::math::stats::count_missing(Vec{1.0, NaN, 3.0, 4.0, NaN}), 2);
  chk_i("count_missing empty", static_cast<std::int64_t>(scrub::math::stats::count_missing(Vec{})), 0);
}
TEST(count_unique_0) {
  chk_i("count_unique#0", scrub::math::stats::count_unique(Vec{3.0, 1.0, 3.0, 2.0, 2.0, 3.0}), 3);
  chk_i("count_unique empty", static_cast<std::int64_t>(scrub::math::stats::count_unique(Vec{})), 0);
}
TEST(mean_0) {
  chk("mean#0", scrub::math::stats::mean(Vec{2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 5.0, 1e-10);
  chk("mean#0 with NaN rows", scrub::math::stats::mean(Vec{NaN, 2.0, 4.0, 4.0, 4.0, NaN, 5.0, 5.0, 7.0, 9.0, NaN}), 5.0, 1e-10);
  chk("mean empty", scrub::math::stats::mean(Vec{}), NaN, 0);
}
TEST(median_0) {
  chk("median#0", scrub::math::stats::median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 5.1, 1e-10);
  chk("median#0 with NaN rows", scrub::math::stats::median(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 5.1, 1e-10);
  chk("median empty", scrub::math::stats::median(Vec{}), NaN, 0);
}
TEST(median_low_0) {
  chk("median_low#0", scrub::math::stats::median_low(Vec{1.0, 3.0, 5.0, 7.0}), 3.0, 1e-10);
  chk("median_low#0 with NaN rows", scrub::math::stats::median_low(Vec{NaN, 1.0, 3.0, NaN, 5.0, 7.0, NaN}), 3.0, 1e-10);
  chk("median_low empty", scrub::math::stats::median_low(Vec{}), NaN, 0);
}
TEST(median_high_0) {
  chk("median_high#0", scrub::math::stats::median_high(Vec{1.0, 3.0, 5.0, 7.0}), 5.0, 1e-10);
  chk("median_high#0 with NaN rows", scrub::math::stats::median_high(Vec{NaN, 1.0, 3.0, NaN, 5.0, 7.0, NaN}), 5.0, 1e-10);
  chk("median_high empty", scrub::math::stats::median_high(Vec{}), NaN, 0);
}
TEST(mode_0) {
  chk("mode#0", scrub::math::stats::mode(Vec{1.0, 3.0, 3.0, 5.0, 5.0, 7.0}), 3.0, 1e-10);
  chk("mode#0 with NaN rows", scrub::math::stats::mode(Vec{NaN, 1.0, 3.0, 3.0, NaN, 5.0, 5.0, 7.0, NaN}), 3.0, 1e-10);
  chk("mode empty", scrub::math::stats::mode(Vec{}), NaN, 0);
}
TEST(multimode_0) {
  chk_vec("multimode#0", scrub::math::stats::multimode(Vec{1.0, 3.0, 3.0, 5.0, 5.0, 7.0}), Vec{3.0, 5.0}, 1e-10);
  chk_vec("multimode#0 with NaN rows", scrub::math::stats::multimode(Vec{NaN, 1.0, 3.0, 3.0, NaN, 5.0, 5.0, 7.0, NaN}), Vec{3.0, 5.0}, 1e-10);
  CHECK((scrub::math::stats::multimode(Vec{})).empty());
}
TEST(mode_count_0) {
  chk_i("mode_count#0", scrub::math::stats::mode_count(Vec{1.0, 3.0, 3.0, 5.0, 5.0, 5.0, 7.0}), 3);
  chk_i("mode_count#0 with NaN rows", scrub::math::stats::mode_count(Vec{NaN, 1.0, 3.0, 3.0, NaN, 5.0, 5.0, 5.0, 7.0, NaN}), 3);
  chk_i("mode_count empty", static_cast<std::int64_t>(scrub::math::stats::mode_count(Vec{})), 0);
}
TEST(min_0) {
  chk("min#0", scrub::math::stats::series_min(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 1.8, 1e-10);
  chk("min#0 with NaN rows", scrub::math::stats::series_min(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 1.8, 1e-10);
  chk("min empty", scrub::math::stats::series_min(Vec{}), NaN, 0);
}
TEST(max_0) {
  chk("max#0", scrub::math::stats::series_max(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 8.9, 1e-10);
  chk("max#0 with NaN rows", scrub::math::stats::series_max(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 8.9, 1e-10);
  chk("max empty", scrub::math::stats::series_max(Vec{}), NaN, 0);
}
TEST(value_range_0) {
  chk("value_range#0", scrub::math::stats::value_range(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 7.1000000000000005, 1e-10);
  chk("value_range#0 with NaN rows", scrub::math::stats::value_range(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 7.1000000000000005, 1e-10);
  chk("value_range empty", scrub::math::stats::value_range(Vec{}), NaN, 0);
}
TEST(midrange_0) {
  chk("midrange#0", scrub::math::stats::midrange(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 5.3500000000000005, 1e-10);
  chk("midrange#0 with NaN rows", scrub::math::stats::midrange(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 5.3500000000000005, 1e-10);
  chk("midrange empty", scrub::math::stats::midrange(Vec{}), NaN, 0);
}
TEST(variance_0) {
  chk("variance#0", scrub::math::stats::variance(Vec{2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 4.571428571428571, 1e-10);
  chk("variance#0 with NaN rows", scrub::math::stats::variance(Vec{NaN, 2.0, 4.0, 4.0, 4.0, NaN, 5.0, 5.0, 7.0, 9.0, NaN}), 4.571428571428571, 1e-10);
  chk("variance empty", scrub::math::stats::variance(Vec{}), NaN, 0);
}
TEST(variance_pop_0) {
  chk("variance_pop#0", scrub::math::stats::variance_pop(Vec{2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 4.0, 1e-10);
  chk("variance_pop#0 with NaN rows", scrub::math::stats::variance_pop(Vec{NaN, 2.0, 4.0, 4.0, 4.0, NaN, 5.0, 5.0, 7.0, 9.0, NaN}), 4.0, 1e-10);
  chk("variance_pop empty", scrub::math::stats::variance_pop(Vec{}), NaN, 0);
}
TEST(stdev_0) {
  chk("stdev#0", scrub::math::stats::stdev(Vec{2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 2.138089935299395, 1e-10);
  chk("stdev#0 with NaN rows", scrub::math::stats::stdev(Vec{NaN, 2.0, 4.0, 4.0, 4.0, NaN, 5.0, 5.0, 7.0, 9.0, NaN}), 2.138089935299395, 1e-10);
  chk("stdev empty", scrub::math::stats::stdev(Vec{}), NaN, 0);
}
TEST(stdev_pop_0) {
  chk("stdev_pop#0", scrub::math::stats::stdev_pop(Vec{2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0}), 2.0, 1e-10);
  chk("stdev_pop#0 with NaN rows", scrub::math::stats::stdev_pop(Vec{NaN, 2.0, 4.0, 4.0, 4.0, NaN, 5.0, 5.0, 7.0, 9.0, NaN}), 2.0, 1e-10);
  chk("stdev_pop empty", scrub::math::stats::stdev_pop(Vec{}), NaN, 0);
}
TEST(sem_0) {
  chk("sem#0", scrub::math::stats::sem(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 0.8835803787512971, 1e-10);
  chk("sem#0 with NaN rows", scrub::math::stats::sem(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 0.8835803787512971, 1e-10);
  chk("sem empty", scrub::math::stats::sem(Vec{}), NaN, 0);
}
TEST(coefficient_of_variation_0) {
  chk("coefficient_of_variation#0", scrub::math::stats::coefficient_of_variation(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 1), 0.5048773151825618, 1e-10);
  chk("coefficient_of_variation#0 with NaN rows", scrub::math::stats::coefficient_of_variation(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}, 1), 0.5048773151825618, 1e-10);
  chk("coefficient_of_variation#1", scrub::math::stats::coefficient_of_variation(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0), 0.4722694839418569, 1e-10);
  chk("coefficient_of_variation empty", scrub::math::stats::coefficient_of_variation(Vec{}, 1), NaN, 0);
}
TEST(index_of_dispersion_0) {
  chk("index_of_dispersion#0", scrub::math::stats::index_of_dispersion(Vec{2.0, 3.0, 5.0, 4.0, 8.0, 6.0, 3.0}), 0.9677419354838711, 1e-10);
  chk("index_of_dispersion#0 with NaN rows", scrub::math::stats::index_of_dispersion(Vec{NaN, 2.0, 3.0, 5.0, NaN, 4.0, 8.0, 6.0, 3.0, NaN}), 0.9677419354838711, 1e-10);
  chk("index_of_dispersion empty", scrub::math::stats::index_of_dispersion(Vec{}), NaN, 0);
}
TEST(quartile_coefficient_of_dispersion_0) {
  chk("quartile_coefficient_of_dispersion#0", scrub::math::stats::quartile_coefficient_of_dispersion(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}), 0.4090909090909091, 1e-10);
  chk("quartile_coefficient_of_dispersion#0 with NaN rows", scrub::math::stats::quartile_coefficient_of_dispersion(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}), 0.4090909090909091, 1e-10);
  chk("quartile_coefficient_of_dispersion empty", scrub::math::stats::quartile_coefficient_of_dispersion(Vec{}), NaN, 0);
}
TEST(mean_square_0) {
  chk("mean_square#0", scrub::math::stats::mean_square(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 29.9675, 1e-10);
  chk("mean_square#0 with NaN rows", scrub::math::stats::mean_square(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 29.9675, 1e-10);
  chk("mean_square empty", scrub::math::stats::mean_square(Vec{}), NaN, 0);
}
TEST(sum_of_squares_0) {
  chk("sum_of_squares#0", scrub::math::stats::sum_of_squares(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 239.74, 1e-10);
  chk("sum_of_squares#0 with NaN rows", scrub::math::stats::sum_of_squares(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 239.74, 1e-10);
  chk("sum_of_squares empty", scrub::math::stats::sum_of_squares(Vec{}), 0.0, 0);
}
TEST(sum_squared_deviations_0) {
  chk("sum_squared_deviations#0", scrub::math::stats::sum_squared_deviations(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 43.72, 1e-10);
  chk("sum_squared_deviations#0 with NaN rows", scrub::math::stats::sum_squared_deviations(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 43.72, 1e-10);
  chk("sum_squared_deviations empty", scrub::math::stats::sum_squared_deviations(Vec{}), NaN, 0);
}
TEST(sum_abs_0) {
  chk("sum_abs#0", scrub::math::stats::sum_abs(Vec{1.5, -2.0, 3.0, -0.5}), 7.0, 1e-10);
  chk("sum_abs#0 with NaN rows", scrub::math::stats::sum_abs(Vec{NaN, 1.5, -2.0, NaN, 3.0, -0.5, NaN}), 7.0, 1e-10);
  chk("sum_abs empty", scrub::math::stats::sum_abs(Vec{}), 0.0, 0);
}
TEST(mean_absolute_deviation_0) {
  chk("mean_absolute_deviation#0", scrub::math::stats::mean_absolute_deviation(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 2.0, 1e-10);
  chk("mean_absolute_deviation#0 with NaN rows", scrub::math::stats::mean_absolute_deviation(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 2.0, 1e-10);
  chk("mean_absolute_deviation empty", scrub::math::stats::mean_absolute_deviation(Vec{}), NaN, 0);
}
TEST(mean_deviation_from_median_0) {
  chk("mean_deviation_from_median#0", scrub::math::stats::mean_deviation_from_median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 2.0, 1e-10);
  chk("mean_deviation_from_median#0 with NaN rows", scrub::math::stats::mean_deviation_from_median(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 2.0, 1e-10);
  chk("mean_deviation_from_median empty", scrub::math::stats::mean_deviation_from_median(Vec{}), NaN, 0);
}
TEST(skewness_0) {
  chk("skewness#0", scrub::math::stats::skewness(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 2.360795292593783, 1e-10);
  chk("skewness#0 with NaN rows", scrub::math::stats::skewness(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 2.360795292593783, 1e-10);
  chk("skewness empty", scrub::math::stats::skewness(Vec{}), NaN, 0);
}
TEST(skewness_biased_0) {
  chk("skewness_biased#0", scrub::math::stats::skewness_biased(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 1.9907973903999978, 1e-10);
  chk("skewness_biased#0 with NaN rows", scrub::math::stats::skewness_biased(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 1.9907973903999978, 1e-10);
  chk("skewness_biased empty", scrub::math::stats::skewness_biased(Vec{}), NaN, 0);
}
TEST(kurtosis_0) {
  chk("kurtosis#0", scrub::math::stats::kurtosis(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 6.464290619542899, 1e-10);
  chk("kurtosis#0 with NaN rows", scrub::math::stats::kurtosis(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 6.464290619542899, 1e-10);
  chk("kurtosis empty", scrub::math::stats::kurtosis(Vec{}), NaN, 0);
}
TEST(kurtosis_biased_0) {
  chk("kurtosis_biased#0", scrub::math::stats::kurtosis_biased(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 3.1111138858020446, 1e-10);
  chk("kurtosis_biased#0 with NaN rows", scrub::math::stats::kurtosis_biased(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 3.1111138858020446, 1e-10);
  chk("kurtosis_biased empty", scrub::math::stats::kurtosis_biased(Vec{}), NaN, 0);
}
TEST(kurtosis_pearson_0) {
  chk("kurtosis_pearson#0", scrub::math::stats::kurtosis_pearson(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 6.111113885802045, 1e-10);
  chk("kurtosis_pearson#0 with NaN rows", scrub::math::stats::kurtosis_pearson(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 6.111113885802045, 1e-10);
  chk("kurtosis_pearson empty", scrub::math::stats::kurtosis_pearson(Vec{}), NaN, 0);
}
TEST(central_moment_0) {
  chk("central_moment#0", scrub::math::stats::central_moment(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 3), 49.24799999999999, 1e-10);
  chk("central_moment#0 with NaN rows", scrub::math::stats::central_moment(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 3), 49.24799999999999, 1e-10);
  chk("central_moment#1", scrub::math::stats::central_moment(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 4), 440.48969999999997, 1e-10);
  chk("central_moment#2", scrub::math::stats::central_moment(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 2), 8.49, 1e-10);
  chk("central_moment empty", scrub::math::stats::central_moment(Vec{}, 3), NaN, 0);
}
TEST(raw_moment_0) {
  chk("raw_moment#0", scrub::math::stats::raw_moment(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 3), 204.67950000000002, 1e-10);
  chk("raw_moment#0 with NaN rows", scrub::math::stats::raw_moment(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}, 3), 204.67950000000002, 1e-10);
  chk("raw_moment#1", scrub::math::stats::raw_moment(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 1), 4.95, 1e-10);
  chk("raw_moment empty", scrub::math::stats::raw_moment(Vec{}, 3), NaN, 0);
}
TEST(standardized_moment_0) {
  chk("standardized_moment#0", scrub::math::stats::standardized_moment(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 4), 6.111113885802045, 1e-10);
  chk("standardized_moment#0 with NaN rows", scrub::math::stats::standardized_moment(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 4), 6.111113885802045, 1e-10);
  chk("standardized_moment#1", scrub::math::stats::standardized_moment(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 3), 1.9907973903999978, 1e-10);
  chk("standardized_moment empty", scrub::math::stats::standardized_moment(Vec{}, 4), NaN, 0);
}
TEST(l_moment_0) {
  chk("l_moment#0", scrub::math::stats::l_moment(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 2), 41.633333333333326, 1e-10);
  chk("l_moment#0 with NaN rows", scrub::math::stats::l_moment(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 2), 41.633333333333326, 1e-10);
  chk("l_moment#1", scrub::math::stats::l_moment(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 1), 69.3, 1e-10);
  chk("l_moment#2", scrub::math::stats::l_moment(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 3), 25.48333333333335, 1e-10);
  chk("l_moment#3", scrub::math::stats::l_moment(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 4), 17.383333333333155, 1e-10);
  chk("l_moment empty", scrub::math::stats::l_moment(Vec{}, 2), NaN, 0);
}
TEST(l_skewness_0) {
  chk("l_skewness#0", scrub::math::stats::l_skewness(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.6120896717373904, 1e-10);
  chk("l_skewness#0 with NaN rows", scrub::math::stats::l_skewness(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.6120896717373904, 1e-10);
  chk("l_skewness empty", scrub::math::stats::l_skewness(Vec{}), NaN, 0);
}
TEST(l_kurtosis_0) {
  chk("l_kurtosis#0", scrub::math::stats::l_kurtosis(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.41753402722177324, 1e-10);
  chk("l_kurtosis#0 with NaN rows", scrub::math::stats::l_kurtosis(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.41753402722177324, 1e-10);
  chk("l_kurtosis empty", scrub::math::stats::l_kurtosis(Vec{}), NaN, 0);
}
TEST(geometric_mean_0) {
  chk("geometric_mean#0", scrub::math::stats::geometric_mean(Vec{1.0, 2.0, 4.0, 8.0, 16.0}), 3.999999999999999, 1e-10);
  chk("geometric_mean#0 with NaN rows", scrub::math::stats::geometric_mean(Vec{NaN, 1.0, 2.0, NaN, 4.0, 8.0, 16.0, NaN}), 3.999999999999999, 1e-10);
  chk("geometric_mean empty", scrub::math::stats::geometric_mean(Vec{}), NaN, 0);
}
TEST(geometric_stdev_0) {
  chk("geometric_stdev#0", scrub::math::stats::geometric_stdev(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 1.7770244946721219, 1e-10);
  chk("geometric_stdev#0 with NaN rows", scrub::math::stats::geometric_stdev(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 1.7770244946721219, 1e-10);
  chk("geometric_stdev empty", scrub::math::stats::geometric_stdev(Vec{}), NaN, 0);
}
TEST(harmonic_mean_0) {
  chk("harmonic_mean#0", scrub::math::stats::harmonic_mean(Vec{1.0, 2.0, 4.0}), 1.7142857142857142, 1e-10);
  chk("harmonic_mean#0 with NaN rows", scrub::math::stats::harmonic_mean(Vec{NaN, 1.0, NaN, 2.0, 4.0, NaN}), 1.7142857142857142, 1e-10);
  chk("harmonic_mean empty", scrub::math::stats::harmonic_mean(Vec{}), NaN, 0);
}
TEST(quadratic_mean_0) {
  chk("quadratic_mean#0", scrub::math::stats::quadratic_mean(Vec{3.0, -4.0, 12.0}), 7.505553499465135, 1e-10);
  chk("quadratic_mean#0 with NaN rows", scrub::math::stats::quadratic_mean(Vec{NaN, 3.0, NaN, -4.0, 12.0, NaN}), 7.505553499465135, 1e-10);
  chk("quadratic_mean empty", scrub::math::stats::quadratic_mean(Vec{}), NaN, 0);
}
TEST(cubic_mean_0) {
  chk("cubic_mean#0", scrub::math::stats::cubic_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 5.8932941142579995, 1e-10);
  chk("cubic_mean#0 with NaN rows", scrub::math::stats::cubic_mean(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 5.8932941142579995, 1e-10);
  chk("cubic_mean empty", scrub::math::stats::cubic_mean(Vec{}), NaN, 0);
}
TEST(power_mean_0) {
  chk("power_mean#0", scrub::math::stats::power_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 3.0), 5.893294114257999, 1e-10);
  chk("power_mean#0 with NaN rows", scrub::math::stats::power_mean(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}, 3.0), 5.893294114257999, 1e-10);
  chk("power_mean#1", scrub::math::stats::power_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, -1.5), 3.4765223087320876, 1e-10);
  chk("power_mean#2", scrub::math::stats::power_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.5), 4.6513948921083195, 1e-10);
  chk("power_mean empty", scrub::math::stats::power_mean(Vec{}, 3.0), NaN, 0);
}
TEST(contraharmonic_mean_0) {
  chk("contraharmonic_mean#0", scrub::math::stats::contraharmonic_mean(Vec{1.0, 2.0, 3.0, 4.0}), 3.0, 1e-10);
  chk("contraharmonic_mean#0 with NaN rows", scrub::math::stats::contraharmonic_mean(Vec{NaN, 1.0, 2.0, NaN, 3.0, 4.0, NaN}), 3.0, 1e-10);
  chk("contraharmonic_mean empty", scrub::math::stats::contraharmonic_mean(Vec{}), NaN, 0);
}
TEST(lehmer_mean_0) {
  chk("lehmer_mean#0", scrub::math::stats::lehmer_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 2.5), 6.482176096928901, 1e-10);
  chk("lehmer_mean#0 with NaN rows", scrub::math::stats::lehmer_mean(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}, 2.5), 6.482176096928901, 1e-10);
  chk("lehmer_mean empty", scrub::math::stats::lehmer_mean(Vec{}, 2.5), NaN, 0);
}
TEST(weighted_mean_0) {
  chk("weighted_mean#0", scrub::math::stats::weighted_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}), 4.353846153846154, 1e-10);
  chk("weighted_mean#0 with NaN rows", scrub::math::stats::weighted_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3, NaN, 3.1}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0, 1.0, NaN}), 4.353846153846154, 1e-10);
  chk("weighted_mean empty", scrub::math::stats::weighted_mean(Vec{}, Vec{}), NaN, 0);
  chk("weighted_mean length mismatch", scrub::math::stats::weighted_mean(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}), NaN, 0);
}
TEST(weighted_variance_0) {
  chk("weighted_variance#0", scrub::math::stats::weighted_variance(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, true), 5.91611111111111, 1e-10);
  chk("weighted_variance#0 with NaN rows", scrub::math::stats::weighted_variance(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3, NaN, 3.1}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0, 1.0, NaN}, true), 5.91611111111111, 1e-10);
  chk("weighted_variance#1", scrub::math::stats::weighted_variance(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, false), 5.040946745562129, 1e-10);
  chk("weighted_variance empty", scrub::math::stats::weighted_variance(Vec{}, Vec{}, true), NaN, 0);
  chk("weighted_variance length mismatch", scrub::math::stats::weighted_variance(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, true), NaN, 0);
}
TEST(weighted_stdev_0) {
  chk("weighted_stdev#0", scrub::math::stats::weighted_stdev(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, true), 2.4323057190885997, 1e-10);
  chk("weighted_stdev#0 with NaN rows", scrub::math::stats::weighted_stdev(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3, NaN, 3.1}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0, 1.0, NaN}, true), 2.4323057190885997, 1e-10);
  chk("weighted_stdev empty", scrub::math::stats::weighted_stdev(Vec{}, Vec{}, true), NaN, 0);
  chk("weighted_stdev length mismatch", scrub::math::stats::weighted_stdev(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, true), NaN, 0);
}
TEST(weighted_quantile_0) {
  chk("weighted_quantile#0", scrub::math::stats::weighted_quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, 0.3), 2.2, 1e-10);
  chk("weighted_quantile#0 with NaN rows", scrub::math::stats::weighted_quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3, NaN, 3.1}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0, 1.0, NaN}, 0.3), 2.2, 1e-10);
  chk("weighted_quantile#1", scrub::math::stats::weighted_quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, 0.9), 7.3, 1e-10);
  chk("weighted_quantile#2", scrub::math::stats::weighted_quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, 0.0), 1.8, 1e-10);
  chk("weighted_quantile empty", scrub::math::stats::weighted_quantile(Vec{}, Vec{}, 0.3), NaN, 0);
  chk("weighted_quantile length mismatch", scrub::math::stats::weighted_quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}, 0.3), NaN, 0);
}
TEST(weighted_median_0) {
  chk("weighted_median#0", scrub::math::stats::weighted_median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}), 4.7, 1e-10);
  chk("weighted_median#0 with NaN rows", scrub::math::stats::weighted_median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3, NaN, 3.1}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0, 1.0, NaN}), 4.7, 1e-10);
  chk("weighted_median empty", scrub::math::stats::weighted_median(Vec{}, Vec{}), NaN, 0);
  chk("weighted_median length mismatch", scrub::math::stats::weighted_median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8}, Vec{1.0, 2.0, 3.0, 1.0, 1.0, 2.0, 2.0, 1.0}), NaN, 0);
}
TEST(trimmed_mean_0) {
  chk("trimmed_mean#0", scrub::math::stats::trimmed_mean(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 3.1666666666666665, 1e-10);
  chk("trimmed_mean#0 with NaN rows", scrub::math::stats::trimmed_mean(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 3.1666666666666665, 1e-10);
  chk("trimmed_mean#1", scrub::math::stats::trimmed_mean(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.1), 47.625, 1e-10);
  chk("trimmed_mean empty", scrub::math::stats::trimmed_mean(Vec{}, 0.2), NaN, 0);
}
TEST(trimmed_variance_0) {
  chk("trimmed_variance#0", scrub::math::stats::trimmed_variance(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 0.5666666666666667, 1e-10);
  chk("trimmed_variance#0 with NaN rows", scrub::math::stats::trimmed_variance(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 0.5666666666666667, 1e-10);
  chk("trimmed_variance empty", scrub::math::stats::trimmed_variance(Vec{}, 0.2), NaN, 0);
}
TEST(trimmed_stdev_0) {
  chk("trimmed_stdev#0", scrub::math::stats::trimmed_stdev(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 0.752772652709081, 1e-10);
  chk("trimmed_stdev#0 with NaN rows", scrub::math::stats::trimmed_stdev(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 0.752772652709081, 1e-10);
  chk("trimmed_stdev empty", scrub::math::stats::trimmed_stdev(Vec{}, 0.2), NaN, 0);
}
TEST(winsorized_mean_0) {
  chk("winsorized_mean#0", scrub::math::stats::winsorized_mean(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 3.1, 1e-10);
  chk("winsorized_mean#0 with NaN rows", scrub::math::stats::winsorized_mean(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 3.1, 1e-10);
  chk("winsorized_mean#1", scrub::math::stats::winsorized_mean(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.1), 51.6, 1e-10);
  chk("winsorized_mean empty", scrub::math::stats::winsorized_mean(Vec{}, 0.2), NaN, 0);
}
TEST(winsorized_variance_0) {
  chk("winsorized_variance#0", scrub::math::stats::winsorized_variance(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 0.7666666666666666, 1e-10);
  chk("winsorized_variance#0 with NaN rows", scrub::math::stats::winsorized_variance(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 0.7666666666666666, 1e-10);
  chk("winsorized_variance empty", scrub::math::stats::winsorized_variance(Vec{}, 0.2), NaN, 0);
}
TEST(winsorized_stdev_0) {
  chk("winsorized_stdev#0", scrub::math::stats::winsorized_stdev(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), 0.8755950357709131, 1e-10);
  chk("winsorized_stdev#0 with NaN rows", scrub::math::stats::winsorized_stdev(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 0.2), 0.8755950357709131, 1e-10);
  chk("winsorized_stdev empty", scrub::math::stats::winsorized_stdev(Vec{}, 0.2), NaN, 0);
}
TEST(truncated_mean_0) {
  chk("truncated_mean#0", scrub::math::stats::truncated_mean(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 2.0, 6.0), 3.25, 1e-10);
  chk("truncated_mean#0 with NaN rows", scrub::math::stats::truncated_mean(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 2.0, 6.0), 3.25, 1e-10);
  chk("truncated_mean empty", scrub::math::stats::truncated_mean(Vec{}, 2.0, 6.0), NaN, 0);
}
TEST(truncated_variance_0) {
  chk("truncated_variance#0", scrub::math::stats::truncated_variance(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 2.0, 6.0), 1.0714285714285714, 1e-10);
  chk("truncated_variance#0 with NaN rows", scrub::math::stats::truncated_variance(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 2.0, 6.0), 1.0714285714285714, 1e-10);
  chk("truncated_variance empty", scrub::math::stats::truncated_variance(Vec{}, 2.0, 6.0), NaN, 0);
}
TEST(truncated_stdev_0) {
  chk("truncated_stdev#0", scrub::math::stats::truncated_stdev(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 2.0, 6.0), 1.0350983390135313, 1e-10);
  chk("truncated_stdev#0 with NaN rows", scrub::math::stats::truncated_stdev(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 2.0, 6.0), 1.0350983390135313, 1e-10);
  chk("truncated_stdev empty", scrub::math::stats::truncated_stdev(Vec{}, 2.0, 6.0), NaN, 0);
}
TEST(interquartile_mean_0) {
  chk("interquartile_mean#0", scrub::math::stats::interquartile_mean(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 37.0, 1e-10);
  chk("interquartile_mean#0 with NaN rows", scrub::math::stats::interquartile_mean(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 37.0, 1e-10);
  chk("interquartile_mean empty", scrub::math::stats::interquartile_mean(Vec{}), NaN, 0);
}
TEST(quantile_0) {
  chk("quantile#0", scrub::math::stats::quantile(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 0.25, 7), 3.25, 1e-10);
  chk("quantile#0 with NaN rows", scrub::math::stats::quantile(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 0.25, 7), 3.25, 1e-10);
  chk("quantile#1", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 1), 1.8, 1e-10);
  chk("quantile#2", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 2), 1.8, 1e-10);
  chk("quantile#3", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 3), 1.8, 1e-10);
  chk("quantile#4", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 4), 1.8, 1e-10);
  chk("quantile#5", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 5), 1.9200000000000002, 1e-10);
  chk("quantile#6", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 6), 1.8, 1e-10);
  chk("quantile#7", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 7), 2.08, 1e-10);
  chk("quantile#8", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 8), 1.8666666666666667, 1e-10);
  chk("quantile#9", scrub::math::stats::quantile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1, 9), 1.8800000000000001, 1e-10);
  chk("quantile#10", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 1), 3.0, 1e-10);
  chk("quantile#11", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 2), 3.0, 1e-10);
  chk("quantile#12", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 3), 3.0, 1e-10);
  chk("quantile#13", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 4), 3.0, 1e-10);
  chk("quantile#14", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 5), 3.0, 1e-10);
  chk("quantile#15", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 6), 3.0, 1e-10);
  chk("quantile#16", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 7), 3.0, 1e-10);
  chk("quantile#17", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 8), 3.0, 1e-10);
  chk("quantile#18", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.5, 9), 3.0, 1e-10);
  chk("quantile#19", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.333, 4), 2.33, 1e-10);
  chk("quantile#20", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 1.0, 7), 12.0, 1e-10);
  chk("quantile#21", scrub::math::stats::quantile(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.0, 6), 1.0, 1e-10);
  chk("quantile empty", scrub::math::stats::quantile(Vec{}, 0.25, 7), NaN, 0);
}
TEST(percentile_0) {
  chk("percentile#0", scrub::math::stats::percentile(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 90.0, 7), 9.1, 1e-10);
  chk("percentile#0 with NaN rows", scrub::math::stats::percentile(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 90.0, 7), 9.1, 1e-10);
  chk("percentile#1", scrub::math::stats::percentile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 33.0, 6), 3.0730000000000004, 1e-10);
  chk("percentile empty", scrub::math::stats::percentile(Vec{}, 90.0, 7), NaN, 0);
}
TEST(quantiles_0) {
  chk_vec("quantiles#0", scrub::math::stats::quantiles(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, Vec{0.1, 0.5, 0.9}, 7), Vec{1.9, 5.5, 9.1}, 1e-10);
  chk_vec("quantiles#0 with NaN rows", scrub::math::stats::quantiles(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, Vec{0.1, 0.5, 0.9}, 7), Vec{1.9, 5.5, 9.1}, 1e-10);
  chk_vec("quantiles#1", scrub::math::stats::quantiles(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, Vec{0.0, 0.25, 1.0}, 5), Vec{1.8, 2.6500000000000004, 8.9}, 1e-10);
  CHECK((scrub::math::stats::quantiles(Vec{}, Vec{}, 7)).empty());
}
TEST(percentiles_0) {
  chk_vec("percentiles#0", scrub::math::stats::percentiles(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, Vec{10.0, 50.0, 90.0}, 7), Vec{1.9, 5.5, 9.1}, 1e-10);
  chk_vec("percentiles#0 with NaN rows", scrub::math::stats::percentiles(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, Vec{10.0, 50.0, 90.0}, 7), Vec{1.9, 5.5, 9.1}, 1e-10);
  CHECK((scrub::math::stats::percentiles(Vec{}, Vec{}, 7)).empty());
}
TEST(quartiles_0) {
  { auto r_ = scrub::math::stats::quartiles(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 7);
    chk("quartiles#0.0", std::get<0>(r_), 3.25, 1e-10);
    chk("quartiles#0.1", std::get<1>(r_), 5.5, 1e-10);
    chk("quartiles#0.2", std::get<2>(r_), 7.75, 1e-10);
  }
  { auto r_ = scrub::math::stats::quartiles(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 7);
    chk("quartiles#0 with NaN rows.0", std::get<0>(r_), 3.25, 1e-10);
    chk("quartiles#0 with NaN rows.1", std::get<1>(r_), 5.5, 1e-10);
    chk("quartiles#0 with NaN rows.2", std::get<2>(r_), 7.75, 1e-10);
  }
  { auto r_ = scrub::math::stats::quartiles(Vec{}, 7); chk("quartiles empty.0", std::get<0>(r_), NaN, 0); }
}
TEST(five_number_summary_0) {
  { auto r_ = scrub::math::stats::five_number_summary(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 7);
    chk("five_number_summary#0.0", std::get<0>(r_), 1.0, 1e-10);
    chk("five_number_summary#0.1", std::get<1>(r_), 3.25, 1e-10);
    chk("five_number_summary#0.2", std::get<2>(r_), 5.5, 1e-10);
    chk("five_number_summary#0.3", std::get<3>(r_), 7.75, 1e-10);
    chk("five_number_summary#0.4", std::get<4>(r_), 10.0, 1e-10);
  }
  { auto r_ = scrub::math::stats::five_number_summary(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 7);
    chk("five_number_summary#0 with NaN rows.0", std::get<0>(r_), 1.0, 1e-10);
    chk("five_number_summary#0 with NaN rows.1", std::get<1>(r_), 3.25, 1e-10);
    chk("five_number_summary#0 with NaN rows.2", std::get<2>(r_), 5.5, 1e-10);
    chk("five_number_summary#0 with NaN rows.3", std::get<3>(r_), 7.75, 1e-10);
    chk("five_number_summary#0 with NaN rows.4", std::get<4>(r_), 10.0, 1e-10);
  }
  { auto r_ = scrub::math::stats::five_number_summary(Vec{}, 7); chk("five_number_summary empty.0", std::get<0>(r_), NaN, 0); }
}
TEST(summary_stats_0) {
  { auto r_ = scrub::math::stats::summary_stats(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3});
    chk_i("summary_stats#0.0", std::get<0>(r_), 8);
    chk("summary_stats#0.1", std::get<1>(r_), 4.95, 1e-10);
    chk("summary_stats#0.2", std::get<2>(r_), 2.499142710153681, 1e-10);
    chk("summary_stats#0.3", std::get<3>(r_), 1.8, 1e-10);
    chk("summary_stats#0.4", std::get<4>(r_), 2.875, 1e-10);
    chk("summary_stats#0.5", std::get<5>(r_), 5.1, 1e-10);
    chk("summary_stats#0.6", std::get<6>(r_), 6.3999999999999995, 1e-10);
    chk("summary_stats#0.7", std::get<7>(r_), 8.9, 1e-10);
  }
  { auto r_ = scrub::math::stats::summary_stats(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN});
    chk_i("summary_stats#0 with NaN rows.0", std::get<0>(r_), 8);
    chk("summary_stats#0 with NaN rows.1", std::get<1>(r_), 4.95, 1e-10);
    chk("summary_stats#0 with NaN rows.2", std::get<2>(r_), 2.499142710153681, 1e-10);
    chk("summary_stats#0 with NaN rows.3", std::get<3>(r_), 1.8, 1e-10);
    chk("summary_stats#0 with NaN rows.4", std::get<4>(r_), 2.875, 1e-10);
    chk("summary_stats#0 with NaN rows.5", std::get<5>(r_), 5.1, 1e-10);
    chk("summary_stats#0 with NaN rows.6", std::get<6>(r_), 6.3999999999999995, 1e-10);
    chk("summary_stats#0 with NaN rows.7", std::get<7>(r_), 8.9, 1e-10);
  }
  { auto r_ = scrub::math::stats::summary_stats(Vec{}); chk("summary_stats empty.1", std::get<1>(r_), NaN, 0); }
}
TEST(deciles_0) {
  chk_vec("deciles#0", scrub::math::stats::deciles(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 7), Vec{1.9, 2.8, 3.6999999999999997, 4.6, 5.5, 6.3999999999999995, 7.3, 8.2, 9.1}, 1e-10);
  chk_vec("deciles#0 with NaN rows", scrub::math::stats::deciles(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 7), Vec{1.9, 2.8, 3.6999999999999997, 4.6, 5.5, 6.3999999999999995, 7.3, 8.2, 9.1}, 1e-10);
  CHECK((scrub::math::stats::deciles(Vec{}, 7)).empty());
}
TEST(quintiles_0) {
  chk_vec("quintiles#0", scrub::math::stats::quintiles(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 7), Vec{2.8, 4.6, 6.3999999999999995, 8.2}, 1e-10);
  chk_vec("quintiles#0 with NaN rows", scrub::math::stats::quintiles(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 7), Vec{2.8, 4.6, 6.3999999999999995, 8.2}, 1e-10);
  CHECK((scrub::math::stats::quintiles(Vec{}, 7)).empty());
}
TEST(iqr_0) {
  chk("iqr#0", scrub::math::stats::iqr(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0}, 7), 4.5, 1e-10);
  chk("iqr#0 with NaN rows", scrub::math::stats::iqr(Vec{NaN, 1.0, 2.0, 3.0, 4.0, 5.0, NaN, 6.0, 7.0, 8.0, 9.0, 10.0, NaN}, 7), 4.5, 1e-10);
  chk("iqr empty", scrub::math::stats::iqr(Vec{}, 7), NaN, 0);
}
TEST(se_proportion_0) {
  chk("se_proportion#0", scrub::math::stats::se_proportion(0.4, 100), 0.04898979485566356, 1e-10);
  chk("se_proportion nan", scrub::math::stats::se_proportion(NaN, 100), NaN, 0);
}
TEST(se_stdev_0) {
  chk("se_stdev#0", scrub::math::stats::se_stdev(2.5, 30), 0.32826608214930636, 1e-10);
  chk("se_stdev nan", scrub::math::stats::se_stdev(NaN, 30), NaN, 0);
}
TEST(se_skewness_0) {
  chk("se_skewness#0", scrub::math::stats::se_skewness(50), 0.33660070854935886, 1e-10);
}
TEST(se_kurtosis_0) {
  chk("se_kurtosis#0", scrub::math::stats::se_kurtosis(50), 0.661908374514148, 1e-10);
}
TEST(se_correlation_0) {
  chk("se_correlation#0", scrub::math::stats::se_correlation(0.6, 25), 0.1668115312456598, 1e-10);
  chk("se_correlation nan", scrub::math::stats::se_correlation(NaN, 25), NaN, 0);
}
TEST(se_median_0) {
  chk("se_median#0", scrub::math::stats::se_median(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 1.1074037801435848, 1e-10);
  chk("se_median#0 with NaN rows", scrub::math::stats::se_median(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 1.1074037801435848, 1e-10);
  chk("se_median empty", scrub::math::stats::se_median(Vec{}), NaN, 0);
}
TEST(entropy_0) {
  chk("entropy#0", scrub::math::stats::entropy(Vec{10.0, 20.0, 30.0, 40.0}, 2.0), 1.8464393446710157, 1e-10);
  chk("entropy#0 with NaN rows", scrub::math::stats::entropy(Vec{NaN, 10.0, 20.0, NaN, 30.0, 40.0, NaN}, 2.0), 1.8464393446710157, 1e-10);
  chk("entropy#1", scrub::math::stats::entropy(Vec{1.0, 0.0, 1.0, 0.0, 2.0}, 2.718281828459045), 1.0397207708399179, 1e-10);
  chk("entropy empty", scrub::math::stats::entropy(Vec{}, 2.0), NaN, 0);
}
TEST(entropy_samples_0) {
  chk("entropy_samples#0", scrub::math::stats::entropy_samples(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 4, 2.0), 1.9056390622295665, 1e-10);
  chk("entropy_samples#0 with NaN rows", scrub::math::stats::entropy_samples(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}, 4, 2.0), 1.9056390622295665, 1e-10);
  chk("entropy_samples#1", scrub::math::stats::entropy_samples(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 5, 2.718281828459045), 0.8979457248567797, 1e-10);
  chk("entropy_samples empty", scrub::math::stats::entropy_samples(Vec{}, 4, 2.0), NaN, 0);
}
TEST(entropy_values_0) {
  chk("entropy_values#0", scrub::math::stats::entropy_values(Vec{1.0, 1.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0}, 2.0), 1.9056390622295665, 1e-10);
  chk("entropy_values#0 with NaN rows", scrub::math::stats::entropy_values(Vec{NaN, 1.0, 1.0, 2.0, 3.0, NaN, 3.0, 3.0, 4.0, 4.0, NaN}, 2.0), 1.9056390622295665, 1e-10);
  chk("entropy_values empty", scrub::math::stats::entropy_values(Vec{}, 2.0), NaN, 0);
}
TEST(kl_divergence_0) {
  chk("kl_divergence#0", scrub::math::stats::kl_divergence(Vec{0.5, 0.3, 0.2}, Vec{0.4, 0.4, 0.2}, 2.0), 0.036452797660027986, 1e-10);
  chk("kl_divergence#0 with NaN rows", scrub::math::stats::kl_divergence(Vec{0.5, 0.3, 0.2, NaN, 0.5}, Vec{0.4, 0.4, 0.2, 0.4, NaN}, 2.0), 0.036452797660027986, 1e-10);
  chk("kl_divergence empty", scrub::math::stats::kl_divergence(Vec{}, Vec{}, 2.0), NaN, 0);
  chk("kl_divergence length mismatch", scrub::math::stats::kl_divergence(Vec{0.5, 0.3}, Vec{0.4, 0.4, 0.2}, 2.0), NaN, 0);
}
TEST(cross_entropy_0) {
  chk("cross_entropy#0", scrub::math::stats::cross_entropy(Vec{0.5, 0.3, 0.2}, Vec{0.4, 0.4, 0.2}, 2.0), 1.5219280948873626, 1e-10);
  chk("cross_entropy#0 with NaN rows", scrub::math::stats::cross_entropy(Vec{0.5, 0.3, 0.2, NaN, 0.5}, Vec{0.4, 0.4, 0.2, 0.4, NaN}, 2.0), 1.5219280948873626, 1e-10);
  chk("cross_entropy empty", scrub::math::stats::cross_entropy(Vec{}, Vec{}, 2.0), NaN, 0);
  chk("cross_entropy length mismatch", scrub::math::stats::cross_entropy(Vec{0.5, 0.3}, Vec{0.4, 0.4, 0.2}, 2.0), NaN, 0);
}
TEST(js_divergence_0) {
  chk("js_divergence#0", scrub::math::stats::js_divergence(Vec{0.5, 0.3, 0.2}, Vec{0.4, 0.4, 0.2}, 2.0), 0.009185925460812067, 1e-10);
  chk("js_divergence#0 with NaN rows", scrub::math::stats::js_divergence(Vec{0.5, 0.3, 0.2, NaN, 0.5}, Vec{0.4, 0.4, 0.2, 0.4, NaN}, 2.0), 0.009185925460812067, 1e-10);
  chk("js_divergence empty", scrub::math::stats::js_divergence(Vec{}, Vec{}, 2.0), NaN, 0);
  chk("js_divergence length mismatch", scrub::math::stats::js_divergence(Vec{0.5, 0.3}, Vec{0.4, 0.4, 0.2}, 2.0), NaN, 0);
}
TEST(renyi_entropy_0) {
  chk("renyi_entropy#0", scrub::math::stats::renyi_entropy(Vec{10.0, 20.0, 30.0, 40.0}, 2.0, 2.0), 1.736965594166206, 1e-10);
  chk("renyi_entropy#0 with NaN rows", scrub::math::stats::renyi_entropy(Vec{NaN, 10.0, 20.0, NaN, 30.0, 40.0, NaN}, 2.0, 2.0), 1.736965594166206, 1e-10);
  chk("renyi_entropy#1", scrub::math::stats::renyi_entropy(Vec{10.0, 20.0, 30.0, 40.0}, 0.5, 2.0), 1.9174915512429902, 1e-10);
  chk("renyi_entropy#2", scrub::math::stats::renyi_entropy(Vec{10.0, 20.0, 30.0, 40.0}, 1.0, 2.0), 1.8464393446710157, 1e-10);
  chk("renyi_entropy#3", scrub::math::stats::renyi_entropy(Vec{10.0, 20.0, 30.0, 40.0}, 0.0, 2.0), 2.0, 1e-10);
  chk("renyi_entropy#4", scrub::math::stats::renyi_entropy(Vec{10.0, 20.0, 30.0, 40.0}, Inf, 2.0), 1.3219280948873622, 1e-10);
  chk("renyi_entropy empty", scrub::math::stats::renyi_entropy(Vec{}, 2.0, 2.0), NaN, 0);
}
TEST(gini_0) {
  chk("gini#0", scrub::math::stats::gini(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, false), 0.5406926406926407, 1e-10);
  chk("gini#0 with NaN rows", scrub::math::stats::gini(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, false), 0.5406926406926407, 1e-10);
  chk("gini#1", scrub::math::stats::gini(Vec{0.0, 0.0, 0.0, 10.0}, true), 1.0, 1e-10);
  chk("gini empty", scrub::math::stats::gini(Vec{}, false), NaN, 0);
}
TEST(gini_mean_difference_0) {
  chk("gini_mean_difference#0", scrub::math::stats::gini_mean_difference(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 3.0357142857142856, 1e-10);
  chk("gini_mean_difference#0 with NaN rows", scrub::math::stats::gini_mean_difference(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 3.0357142857142856, 1e-10);
  chk("gini_mean_difference empty", scrub::math::stats::gini_mean_difference(Vec{}), NaN, 0);
}
TEST(theil_t_0) {
  chk("theil_t#0", scrub::math::stats::theil_t(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.5254235528332141, 1e-10);
  chk("theil_t#0 with NaN rows", scrub::math::stats::theil_t(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.5254235528332141, 1e-10);
  chk("theil_t empty", scrub::math::stats::theil_t(Vec{}), NaN, 0);
}
TEST(theil_l_0) {
  chk("theil_l#0", scrub::math::stats::theil_l(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.5214674514102822, 1e-10);
  chk("theil_l#0 with NaN rows", scrub::math::stats::theil_l(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.5214674514102822, 1e-10);
  chk("theil_l empty", scrub::math::stats::theil_l(Vec{}), NaN, 0);
}
TEST(atkinson_0) {
  chk("atkinson#0", scrub::math::stats::atkinson(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.5), 0.23552809912562211, 1e-10);
  chk("atkinson#0 with NaN rows", scrub::math::stats::atkinson(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 0.5), 0.23552809912562211, 1e-10);
  chk("atkinson#1", scrub::math::stats::atkinson(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 1.0), 0.4063512422350394, 1e-10);
  chk("atkinson#2", scrub::math::stats::atkinson(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 2.0), 0.5889846894290621, 1e-10);
  chk("atkinson empty", scrub::math::stats::atkinson(Vec{}, 0.5), NaN, 0);
}
TEST(lorenz_curve_0) {
  chk_vec("lorenz_curve#0", scrub::math::stats::lorenz_curve(Vec{1.0, 2.0, 3.0, 4.0}), Vec{0.0, 0.1, 0.3, 0.6, 1.0}, 1e-10);
  chk_vec("lorenz_curve#0 with NaN rows", scrub::math::stats::lorenz_curve(Vec{NaN, 1.0, 2.0, NaN, 3.0, 4.0, NaN}), Vec{0.0, 0.1, 0.3, 0.6, 1.0}, 1e-10);
  CHECK((scrub::math::stats::lorenz_curve(Vec{})).empty());
}
TEST(concentration_ratio_0) {
  chk("concentration_ratio#0", scrub::math::stats::concentration_ratio(Vec{40.0, 25.0, 15.0, 10.0, 5.0, 3.0, 2.0}, 3), 0.8, 1e-10);
  chk("concentration_ratio#0 with NaN rows", scrub::math::stats::concentration_ratio(Vec{NaN, 40.0, 25.0, 15.0, NaN, 10.0, 5.0, 3.0, 2.0, NaN}, 3), 0.8, 1e-10);
  chk("concentration_ratio#1", scrub::math::stats::concentration_ratio(Vec{1.0, 2.0, 3.0}, 10), 1.0, 1e-10);
  chk("concentration_ratio empty", scrub::math::stats::concentration_ratio(Vec{}, 3), NaN, 0);
}
TEST(herfindahl_index_0) {
  chk("herfindahl_index#0", scrub::math::stats::herfindahl_index(Vec{40.0, 25.0, 15.0, 10.0, 5.0, 3.0, 2.0}), 0.25880000000000003, 1e-10);
  chk("herfindahl_index#0 with NaN rows", scrub::math::stats::herfindahl_index(Vec{NaN, 40.0, 25.0, 15.0, NaN, 10.0, 5.0, 3.0, 2.0, NaN}), 0.25880000000000003, 1e-10);
  chk("herfindahl_index empty", scrub::math::stats::herfindahl_index(Vec{}), NaN, 0);
}
TEST(hoover_index_0) {
  chk("hoover_index#0", scrub::math::stats::hoover_index(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.42150072150072154, 1e-10);
  chk("hoover_index#0 with NaN rows", scrub::math::stats::hoover_index(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.42150072150072154, 1e-10);
  chk("hoover_index empty", scrub::math::stats::hoover_index(Vec{}), NaN, 0);
}
TEST(palma_ratio_0) {
  chk("palma_ratio#0", scrub::math::stats::palma_ratio(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 4.477611940298507, 1e-10);
  chk("palma_ratio#0 with NaN rows", scrub::math::stats::palma_ratio(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 4.477611940298507, 1e-10);
  chk("palma_ratio empty", scrub::math::stats::palma_ratio(Vec{}), NaN, 0);
}
TEST(quintile_share_ratio_0) {
  chk("quintile_share_ratio#0", scrub::math::stats::quintile_share_ratio(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 15.555555555555557, 1e-10);
  chk("quintile_share_ratio#0 with NaN rows", scrub::math::stats::quintile_share_ratio(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 15.555555555555557, 1e-10);
  chk("quintile_share_ratio empty", scrub::math::stats::quintile_share_ratio(Vec{}), NaN, 0);
}

TEST(desc_hand_checked_edges) {
  using namespace scrub::math::stats;
  // invalid quantile arguments
  CHECK_NAN(quantile(Vec{1, 2, 3}, 1.5, 7));
  CHECK_NAN(quantile(Vec{1, 2, 3}, -0.1, 7));
  CHECK_NAN(quantile(Vec{1, 2, 3}, 0.5, 0));
  CHECK_NAN(quantile(Vec{1, 2, 3}, 0.5, 10));
  CHECK_NAN(quantile(Vec{1, 2, 3}, NaN, 7));
  // hand-computed Hyndman-Fan values for {10,20,30,40} at p = 0.5, p = 0.25
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 0.25, 1), 10.0, 1e-15);
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 0.5, 1), 20.0, 1e-15);
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 0.5, 2), 25.0, 1e-15);
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 0.25, 6), 12.5, 1e-15);
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 0.0, 9), 10.0, 1e-15);
  CHECK_NEAR(quantile(Vec{10, 20, 30, 40}, 1.0, 5), 40.0, 1e-15);
  // undefined shape statistics
  CHECK_NAN(skewness(Vec{5, 5, 5, 5}));
  CHECK_NAN(kurtosis(Vec{5, 5, 5, 5, 5}));
  CHECK_NAN(skewness(Vec{1, 2}));
  CHECK_NAN(kurtosis(Vec{1, 2, 3}));
  CHECK_NAN(skewness_biased(Vec{0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1}));
  CHECK_NAN(stdev(Vec{3}));
  CHECK(variance_pop(Vec{3}) == 0.0);
  // means of degenerate data
  CHECK(harmonic_mean(Vec{1, 0, 3}) == 0.0);
  CHECK_NAN(harmonic_mean(Vec{1, -2}));
  CHECK(geometric_mean(Vec{2, 0, 8}) == 0.0);
  CHECK_NAN(geometric_mean(Vec{2, -1}));
  CHECK_NEAR(quadratic_mean(Vec{1e200, 1e200}), 1e200, 1e-14);
  CHECK_NEAR(power_mean(Vec{1, 2, 4}, 0.0), 2.0, 1e-14);
  CHECK_NEAR(power_mean(Vec{1, 2, 4}, Inf), 4.0, 0);
  CHECK_NEAR(power_mean(Vec{1, 2, 4}, -Inf), 1.0, 0);
  CHECK_NAN(trimmed_mean(Vec{1, 2, 3}, 0.5));
  CHECK_NAN(trimmed_mean(Vec{1, 2, 3}, -0.1));
  CHECK_NAN(winsorized_mean(Vec{1, 2, 3}, 0.6));
  CHECK_NAN(truncated_mean(Vec{1, 2, 3}, 5.0, 9.0));
  // numerical robustness: compensated summation and shift-invariant variance
  Vec tenth(1000000, 0.1);
  CHECK_NEAR(mean(tenth), 0.1, 1e-15);
  CHECK_NEAR(sum(tenth), 100000.0, 1e-15);
  CHECK_NEAR(variance(Vec{1e9 + 4, 1e9 + 7, 1e9 + 13, 1e9 + 16}), 30.0, 1e-9);
  CHECK(mean(Vec{1.0, Inf}) == Inf);
  CHECK_NAN(sum(Vec{Inf, -Inf}));
  CHECK(sum(Vec{Inf, 1.0, NaN}) == Inf);
  // weights
  CHECK_NAN(weighted_mean(Vec{1, 2, 3}, Vec{1, -1, 1}));
  CHECK_NAN(weighted_mean(Vec{1, 2, 3}, Vec{0, 0, 0}));
  CHECK_NAN(weighted_mean(Vec{1, 2, 3}, Vec{1, 1}));
  CHECK_NEAR(weighted_mean(Vec{1, 2, 3}, Vec{0, 0, 5}), 3.0, 0);
  CHECK_NAN(weighted_variance(Vec{1, 2}, Vec{1, 0}, true));
  CHECK_NEAR(weighted_median(Vec{1, 2, 3}, Vec{1, 1, 1}), 2.0, 0);
  // modes
  chk_vec("multimode", multimode(Vec{3, 1, 3, 1, 2}), Vec{1, 3}, 0);
  CHECK(mode(Vec{3, 1, 3, 1, 2}) == 1.0);
  CHECK(mode_count(Vec{3, 1, 3, 1, 2}) == 2);
  CHECK(median_low(Vec{1, 2, 3}) == 2.0 && median_high(Vec{1, 2, 3}) == 2.0);
  CHECK(count_unique(Vec{1, NaN, 1, 2, NaN}) == 2);
  // information measures
  CHECK_NAN(entropy(Vec{1, -1}, 2.0));
  CHECK_NAN(entropy(Vec{0, 0}, 2.0));
  CHECK_NAN(entropy(Vec{1, 2}, 1.0));
  CHECK_NEAR(entropy(Vec{5}, 2.0), 0.0, 0);
  CHECK_NEAR(entropy(Vec{1, 1, 1, 1}, 2.0), 2.0, 1e-15);
  CHECK(kl_divergence(Vec{0.5, 0.5}, Vec{1.0, 0.0}, 2.0) == Inf);
  CHECK_NEAR(kl_divergence(Vec{0.0, 1.0}, Vec{0.5, 0.5}, 2.0), 1.0, 1e-15);
  CHECK_NEAR(js_divergence(Vec{1, 0}, Vec{0, 1}, 2.0), 1.0, 1e-15);
  CHECK_NEAR(entropy_samples(Vec{2, 2, 2}, 4, 2.0), 0.0, 0);
  CHECK_NAN(entropy_samples(Vec{1, 2, 3}, 0, 2.0));
  // inequality
  CHECK_NEAR(gini(Vec{5, 5, 5}, false), 0.0, 1e-15);
  CHECK_NAN(gini(Vec{-1, 2}, false));
  CHECK_NEAR(gini(Vec{0, 0, 0, 10}, true), 1.0, 1e-15);
  CHECK_NEAR(theil_t(Vec{0, 0, 0, 10}), std::log(4.0), 1e-14);
  CHECK_NAN(theil_l(Vec{0, 1, 2}));
  CHECK_ABS(atkinson(Vec{3, 3, 3}, 0.5), 0.0, 1e-15);
  CHECK_NAN(atkinson(Vec{1, 2}, -1.0));
  CHECK(lorenz_curve(Vec{-1, 2}).empty());
  CHECK_NEAR(concentration_ratio(Vec{1, 2, 3}, 10), 1.0, 1e-15);
  CHECK_NEAR(herfindahl_index(Vec{1, 1, 1, 1}), 0.25, 1e-15);
  CHECK_NEAR(hoover_index(Vec{1, 1, 1, 1}), 0.0, 1e-15);
  CHECK_NEAR(se_proportion(0.5, 100), 0.05, 1e-15);
  CHECK_NAN(se_proportion(1.5, 100));
  CHECK_NAN(se_stdev(2.0, 1));
  CHECK_NAN(se_skewness(2));
  CHECK_NAN(se_kurtosis(3));
  CHECK_NAN(l_moment(Vec{1, 2, 3}, 5));
  CHECK_NAN(l_moment(Vec{1, 2, 3}, 4));
}

