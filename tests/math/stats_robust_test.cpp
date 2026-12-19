// Generated from the catalog definitions; expected values come from numpy/scipy/sklearn/statsmodels.
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/stats_robust.hpp>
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

TEST(median_abs_deviation_0) {
  chk("median_abs_deviation#0", scrub::math::stats::median_abs_deviation(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 1.0), 1.0, 1e-10);
  chk("median_abs_deviation#0 with NaN rows", scrub::math::stats::median_abs_deviation(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}, 1.0), 1.0, 1e-10);
  chk("median_abs_deviation#1", scrub::math::stats::median_abs_deviation(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 1.4826), 3.1134599999999995, 1e-10);
  chk("median_abs_deviation empty", scrub::math::stats::median_abs_deviation(Vec{}, 1.0), NaN, 0);
}
TEST(robust_stdev_0) {
  chk("robust_stdev#0", scrub::math::stats::robust_stdev(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 29.65204437011204, 1e-10);
  chk("robust_stdev#0 with NaN rows", scrub::math::stats::robust_stdev(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 29.65204437011204, 1e-10);
  chk("robust_stdev empty", scrub::math::stats::robust_stdev(Vec{}), NaN, 0);
}
TEST(iqr_scale_0) {
  chk("iqr_scale#0", scrub::math::stats::iqr_scale(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 40.58623573159085, 1e-10);
  chk("iqr_scale#0 with NaN rows", scrub::math::stats::iqr_scale(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 40.58623573159085, 1e-10);
  chk("iqr_scale empty", scrub::math::stats::iqr_scale(Vec{}), NaN, 0);
}
TEST(biweight_location_0) {
  chk("biweight_location#0", scrub::math::stats::biweight_location(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 6.0), 35.769636086294405, 1e-10);
  chk("biweight_location#0 with NaN rows", scrub::math::stats::biweight_location(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 6.0), 35.769636086294405, 1e-10);
  chk("biweight_location#1", scrub::math::stats::biweight_location(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 6.0), 4.943434261403034, 1e-10);
  chk("biweight_location#2", scrub::math::stats::biweight_location(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 4.0), 11.671317193270415, 1e-10);
  chk("biweight_location empty", scrub::math::stats::biweight_location(Vec{}, 6.0), NaN, 0);
}
TEST(biweight_midvariance_0) {
  chk("biweight_midvariance#0", scrub::math::stats::biweight_midvariance(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 9.0), 1147.25449525114, 1e-10);
  chk("biweight_midvariance#0 with NaN rows", scrub::math::stats::biweight_midvariance(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 9.0), 1147.25449525114, 1e-10);
  chk("biweight_midvariance#1", scrub::math::stats::biweight_midvariance(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 9.0), 5.921269027737433, 1e-10);
  chk("biweight_midvariance#2", scrub::math::stats::biweight_midvariance(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 6.0), 1.5266207318498717, 1e-10);
  chk("biweight_midvariance empty", scrub::math::stats::biweight_midvariance(Vec{}, 9.0), NaN, 0);
}
TEST(biweight_scale_0) {
  chk("biweight_scale#0", scrub::math::stats::biweight_scale(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 9.0), 33.871145467065915, 1e-10);
  chk("biweight_scale#0 with NaN rows", scrub::math::stats::biweight_scale(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 9.0), 33.871145467065915, 1e-10);
  chk("biweight_scale#1", scrub::math::stats::biweight_scale(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 9.0), 1.2036681487623087, 1e-10);
  chk("biweight_scale empty", scrub::math::stats::biweight_scale(Vec{}, 9.0), NaN, 0);
}
TEST(huber_location_0) {
  chk("huber_location#0", scrub::math::stats::huber_location(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1.5), 11.545454545454545, 1e-10);
  chk("huber_location#0 with NaN rows", scrub::math::stats::huber_location(Vec{NaN, 10.0, 12.0, 11.0, 13.0, 12.0, 95.0, NaN, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0, NaN}, 1.5), 11.545454545454545, 1e-10);
  chk("huber_location#1", scrub::math::stats::huber_location(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 1.5), 4.95, 1e-10);
  chk("huber_location#2", scrub::math::stats::huber_location(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 1.0), 40.27944758719087, 1e-10);
  chk("huber_location empty", scrub::math::stats::huber_location(Vec{}, 1.5), NaN, 0);
}
TEST(trimean_0) {
  chk("trimean#0", scrub::math::stats::trimean(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 40.9375, 1e-10);
  chk("trimean#0 with NaN rows", scrub::math::stats::trimean(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 40.9375, 1e-10);
  chk("trimean empty", scrub::math::stats::trimean(Vec{}), NaN, 0);
}
TEST(midhinge_0) {
  chk("midhinge#0", scrub::math::stats::midhinge(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 46.375, 1e-10);
  chk("midhinge#0 with NaN rows", scrub::math::stats::midhinge(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 46.375, 1e-10);
  chk("midhinge empty", scrub::math::stats::midhinge(Vec{}), NaN, 0);
}
TEST(gastwirth_0) {
  chk("gastwirth#0", scrub::math::stats::gastwirth(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 37.3, 1e-10);
  chk("gastwirth#0 with NaN rows", scrub::math::stats::gastwirth(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 37.3, 1e-10);
  chk("gastwirth empty", scrub::math::stats::gastwirth(Vec{}), NaN, 0);
}
TEST(hodges_lehmer_0) {
  chk("hodges_lehmer#0", scrub::math::stats::hodges_lehmer(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), 4.925, 1e-10);
  chk("hodges_lehmer#0 with NaN rows", scrub::math::stats::hodges_lehmer(Vec{NaN, 3.1, 4.7, 2.2, 8.9, NaN, 5.5, 6.1, 1.8, 7.3, NaN}), 4.925, 1e-10);
  chk("hodges_lehmer#1", scrub::math::stats::hodges_lehmer(Vec{1.0, 2.0, 2.0, 2.0, 3.0, 5.0, 9.0}), 2.75, 1e-10);
  chk("hodges_lehmer#2", scrub::math::stats::hodges_lehmer(Vec{-0.005, 0.447, -1.559, 1.144, -2.027, 1.4, -0.051, -0.501, -0.93, -0.601, 1.288, -1.64, 0.284, 1.726, 1.149, 0.843, -0.311, 0.335, 0.76, 0.853, 0.211, -2.741, 0.344, -2.491, -0.042, 0.202, -1.2, 0.64, 2.95, 0.401, 1.655, 0.227, 1.083, -1.681, 0.299, -0.163, -0.032, 2.785, -1.062, 1.554, 0.734, -1.375, 4.06, -0.371, 1.984, -1.126, 0.352, 0.616, -5.133, -0.24, 0.984, 0.787, -0.139, 0.086, -1.095, 0.85, 0.267, 0.609, -0.9, -8.088}), 0.13974999999999999, 1e-10);
  chk("hodges_lehmer#3", scrub::math::stats::hodges_lehmer(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 3.0, 1e-10);
  chk("hodges_lehmer#4", scrub::math::stats::hodges_lehmer(Vec{5.0}), 5.0, 1e-10);
  chk("hodges_lehmer#5", scrub::math::stats::hodges_lehmer(Vec{1.0, 4.0}), 2.5, 1e-10);
  chk("hodges_lehmer empty", scrub::math::stats::hodges_lehmer(Vec{}), NaN, 0);
}
TEST(median_of_means_0) {
  chk("median_of_means#0", scrub::math::stats::median_of_means(Vec{-0.005, 0.447, -1.559, 1.144, -2.027, 1.4, -0.051, -0.501, -0.93, -0.601, 1.288, -1.64, 0.284, 1.726, 1.149, 0.843, -0.311, 0.335, 0.76, 0.853, 0.211, -2.741, 0.344, -2.491, -0.042, 0.202, -1.2, 0.64, 2.95, 0.401, 1.655, 0.227, 1.083, -1.681, 0.299, -0.163, -0.032, 2.785, -1.062, 1.554, 0.734, -1.375, 4.06, -0.371, 1.984, -1.126, 0.352, 0.616, -5.133, -0.24, 0.984, 0.787, -0.139, 0.086, -1.095, 0.85, 0.267, 0.609, -0.9, -8.088}, 5), 0.08016666666666661, 1e-10);
  chk("median_of_means#0 with NaN rows", scrub::math::stats::median_of_means(Vec{NaN, -0.005, 0.447, -1.559, 1.144, -2.027, 1.4, -0.051, -0.501, -0.93, -0.601, 1.288, -1.64, 0.284, 1.726, 1.149, 0.843, -0.311, 0.335, 0.76, 0.853, 0.211, -2.741, 0.344, -2.491, -0.042, 0.202, -1.2, 0.64, 2.95, 0.401, NaN, 1.655, 0.227, 1.083, -1.681, 0.299, -0.163, -0.032, 2.785, -1.062, 1.554, 0.734, -1.375, 4.06, -0.371, 1.984, -1.126, 0.352, 0.616, -5.133, -0.24, 0.984, 0.787, -0.139, 0.086, -1.095, 0.85, 0.267, 0.609, -0.9, -8.088, NaN}, 5), 0.08016666666666661, 1e-10);
  chk("median_of_means#1", scrub::math::stats::median_of_means(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 3), 4.55, 1e-10);
  chk("median_of_means#2", scrub::math::stats::median_of_means(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 8), 5.1, 1e-10);
  chk("median_of_means empty", scrub::math::stats::median_of_means(Vec{}, 5), NaN, 0);
}
TEST(expectile_0) {
  chk("expectile#0", scrub::math::stats::expectile(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.9), 171.83333333333334, 1e-10);
  chk("expectile#0 with NaN rows", scrub::math::stats::expectile(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 0.9), 171.83333333333334, 1e-10);
  chk("expectile#1", scrub::math::stats::expectile(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.5), 69.3, 1e-10);
  chk("expectile#2", scrub::math::stats::expectile(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}, 0.1), 2.9833333333333334, 1e-10);
  chk("expectile#3", scrub::math::stats::expectile(Vec{1.0, 2.0, 2.0, 2.0, 3.0, 5.0, 9.0}, 0.7), 4.413793103448276, 1e-10);
  chk("expectile empty", scrub::math::stats::expectile(Vec{}, 0.9), NaN, 0);
}
TEST(bowley_skewness_0) {
  chk("bowley_skewness#0", scrub::math::stats::bowley_skewness(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.3972602739726027, 1e-10);
  chk("bowley_skewness#0 with NaN rows", scrub::math::stats::bowley_skewness(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.3972602739726027, 1e-10);
  chk("bowley_skewness empty", scrub::math::stats::bowley_skewness(Vec{}), NaN, 0);
}
TEST(kelly_skewness_0) {
  chk("kelly_skewness#0", scrub::math::stats::kelly_skewness(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 0.662611516626115, 1e-10);
  chk("kelly_skewness#0 with NaN rows", scrub::math::stats::kelly_skewness(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 0.662611516626115, 1e-10);
  chk("kelly_skewness empty", scrub::math::stats::kelly_skewness(Vec{}), NaN, 0);
}
TEST(moors_kurtosis_0) {
  chk("moors_kurtosis#0", scrub::math::stats::moors_kurtosis(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 1.3675799086757991, 1e-10);
  chk("moors_kurtosis#0 with NaN rows", scrub::math::stats::moors_kurtosis(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 1.3675799086757991, 1e-10);
  chk("moors_kurtosis empty", scrub::math::stats::moors_kurtosis(Vec{}), NaN, 0);
}
TEST(pearson_median_skewness_0) {
  chk("pearson_median_skewness#0", scrub::math::stats::pearson_median_skewness(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 0.8790856155316322, 1e-10);
  chk("pearson_median_skewness#0 with NaN rows", scrub::math::stats::pearson_median_skewness(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 0.8790856155316322, 1e-10);
  chk("pearson_median_skewness empty", scrub::math::stats::pearson_median_skewness(Vec{}), NaN, 0);
}
TEST(medcouple_0) {
  chk("medcouple#0", scrub::math::stats::medcouple(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}), 0.0, 1e-10);
  chk("medcouple#0 with NaN rows", scrub::math::stats::medcouple(Vec{NaN, 1.0, 2.0, 2.0, 3.0, 3.0, NaN, 3.0, 4.0, 4.0, 5.0, 12.0, NaN}), 0.0, 1e-10);
  chk("medcouple#1", scrub::math::stats::medcouple(Vec{1.0, 2.0, 2.0, 2.0, 3.0, 5.0, 9.0}), 0.875, 1e-10);
  chk("medcouple#2", scrub::math::stats::medcouple(Vec{3.1, 4.7, 2.2, 8.9, 5.5, 6.1, 1.8, 7.3}), -0.06862745098039154, 1e-10);
  chk("medcouple#3", scrub::math::stats::medcouple(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}), -0.3333333333333333, 1e-10);
  chk("medcouple empty", scrub::math::stats::medcouple(Vec{}), NaN, 0);
}
TEST(percentile_range_0) {
  chk("percentile_range#0", scrub::math::stats::percentile_range(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 10.0, 90.0), 123.29999999999994, 1e-10);
  chk("percentile_range#0 with NaN rows", scrub::math::stats::percentile_range(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}, 10.0, 90.0), 123.29999999999994, 1e-10);
  chk("percentile_range empty", scrub::math::stats::percentile_range(Vec{}, 10.0, 90.0), NaN, 0);
}
TEST(interdecile_range_0) {
  chk("interdecile_range#0", scrub::math::stats::interdecile_range(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}), 123.29999999999994, 1e-10);
  chk("interdecile_range#0 with NaN rows", scrub::math::stats::interdecile_range(Vec{NaN, 12.0, 15.0, 18.0, 22.0, 30.0, NaN, 41.0, 55.0, 80.0, 120.0, 300.0, NaN}), 123.29999999999994, 1e-10);
  chk("interdecile_range empty", scrub::math::stats::interdecile_range(Vec{}), NaN, 0);
}
TEST(winsorize_0) {
  chk_vec("winsorize#0", scrub::math::stats::winsorize(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), Vec{2.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 4.0, 4.0}, 1e-10);
  chk_vec("winsorize#1", scrub::math::stats::winsorize(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 0.1), Vec{15.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 120.0}, 1e-10);
  chk_vec("winsorize#2", scrub::math::stats::winsorize(Vec{1.0, NaN, 5.0, 3.0, 9.0, 2.0}, 0.2), Vec{2.0, NaN, 5.0, 3.0, 5.0, 2.0}, 1e-10);
  CHECK((scrub::math::stats::winsorize(Vec{}, 0.2)).empty());
}
TEST(clip_to_percentiles_0) {
  chk_vec("clip_to_percentiles#0", scrub::math::stats::clip_to_percentiles(Vec{12.0, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 300.0}, 10.0, 90.0), Vec{14.7, 15.0, 18.0, 22.0, 30.0, 41.0, 55.0, 80.0, 120.0, 137.99999999999994}, 1e-10);
  chk_vec("clip_to_percentiles#1", scrub::math::stats::clip_to_percentiles(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 5.0, 95.0), Vec{10.0, 12.0, 11.0, 13.0, 12.0, 45.79999999999988, 11.0, 12.0, 10.0, 13.0, 12.0, -9.999999999999996, 11.0}, 1e-10);
  CHECK((scrub::math::stats::clip_to_percentiles(Vec{}, 10.0, 90.0)).empty());
}
TEST(trim_values_0) {
  chk_vec("trim_values#0", scrub::math::stats::trim_values(Vec{1.0, 2.0, 2.0, 3.0, 3.0, 3.0, 4.0, 4.0, 5.0, 12.0}, 0.2), Vec{2.0, 3.0, 3.0, 3.0, 4.0, 4.0}, 1e-10);
  chk_vec("trim_values#1", scrub::math::stats::trim_values(Vec{5.0, 1.0, 4.0, 2.0, 3.0, 9.0}, 0.2), Vec{5.0, 4.0, 2.0, 3.0}, 1e-10);
  CHECK((scrub::math::stats::trim_values(Vec{}, 0.2)).empty());
}
TEST(tukey_fences_0) {
  { auto r_ = scrub::math::stats::tukey_fences(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1.5);
    chk("tukey_fences#0.0", std::get<0>(r_), 9.5, 1e-10);
    chk("tukey_fences#0.1", std::get<1>(r_), 13.5, 1e-10);
  }
  { auto r_ = scrub::math::stats::tukey_fences(Vec{NaN, 10.0, 12.0, 11.0, 13.0, 12.0, 95.0, NaN, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0, NaN}, 1.5);
    chk("tukey_fences#0 with NaN rows.0", std::get<0>(r_), 9.5, 1e-10);
    chk("tukey_fences#0 with NaN rows.1", std::get<1>(r_), 13.5, 1e-10);
  }
  { auto r_ = scrub::math::stats::tukey_fences(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 3.0);
    chk("tukey_fences#1.0", std::get<0>(r_), 8.0, 1e-10);
    chk("tukey_fences#1.1", std::get<1>(r_), 15.0, 1e-10);
  }
  { auto r_ = scrub::math::stats::tukey_fences(Vec{}, 1.5); chk("tukey_fences empty.0", std::get<0>(r_), NaN, 0); }
}
TEST(iqr_outlier_flags_0) {
  chk_ints("iqr_outlier_flags#0", scrub::math::stats::iqr_outlier_flags(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1.5), std::vector<std::int64_t>{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0});
  chk_ints("iqr_outlier_flags#1", scrub::math::stats::iqr_outlier_flags(Vec{1.0, 2.0, 3.0, NaN, 100.0}, 1.5), std::vector<std::int64_t>{0, 0, 0, 0, 1});
  CHECK((scrub::math::stats::iqr_outlier_flags(Vec{}, 1.5)).empty());
}
TEST(iqr_outlier_count_0) {
  chk_i("iqr_outlier_count#0", scrub::math::stats::iqr_outlier_count(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1.5), 2);
  chk_i("iqr_outlier_count#0 with NaN rows", scrub::math::stats::iqr_outlier_count(Vec{NaN, 10.0, 12.0, 11.0, 13.0, 12.0, 95.0, NaN, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0, NaN}, 1.5), 2);
  chk_i("iqr_outlier_count empty", static_cast<std::int64_t>(scrub::math::stats::iqr_outlier_count(Vec{}, 1.5)), 0);
}
TEST(remove_outliers_iqr_0) {
  chk_vec("remove_outliers_iqr#0", scrub::math::stats::remove_outliers_iqr(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1.5), Vec{10.0, 12.0, 11.0, 13.0, 12.0, 11.0, 12.0, 10.0, 13.0, 12.0, 11.0}, 1e-10);
  CHECK((scrub::math::stats::remove_outliers_iqr(Vec{}, 1.5)).empty());
}
TEST(zscore_outlier_flags_0) {
  chk_ints("zscore_outlier_flags#0", scrub::math::stats::zscore_outlier_flags(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 2.0), std::vector<std::int64_t>{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0});
  chk_ints("zscore_outlier_flags#1", scrub::math::stats::zscore_outlier_flags(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 3.0), std::vector<std::int64_t>{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK((scrub::math::stats::zscore_outlier_flags(Vec{}, 2.0)).empty());
}
TEST(remove_outliers_zscore_0) {
  chk_vec("remove_outliers_zscore#0", scrub::math::stats::remove_outliers_zscore(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 2.0), Vec{10.0, 12.0, 11.0, 13.0, 12.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 1e-10);
  CHECK((scrub::math::stats::remove_outliers_zscore(Vec{}, 2.0)).empty());
}
TEST(modified_zscore_0) {
  chk_vec("modified_zscore#0", scrub::math::stats::modified_zscore(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}), Vec{-1.3489795003921634, 0.0, -0.6744897501960817, 0.6744897501960817, 0.0, 55.982649266274784, -0.6744897501960817, 0.0, -1.3489795003921634, 0.6744897501960817, 0.0, -35.07346701019625, -0.6744897501960817}, 1e-10);
  CHECK((scrub::math::stats::modified_zscore(Vec{})).empty());
}
TEST(modified_zscore_flags_0) {
  chk_ints("modified_zscore_flags#0", scrub::math::stats::modified_zscore_flags(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}, 3.5), std::vector<std::int64_t>{0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0});
  CHECK((scrub::math::stats::modified_zscore_flags(Vec{}, 3.5)).empty());
}
TEST(hampel_flags_0) {
  chk_ints("hampel_flags#0", scrub::math::stats::hampel_flags(Vec{1.0, 1.1, 0.9, 1.0, 15.0, 1.0, 1.2, 0.8, 1.0, 1.0, -9.0, 1.0, 1.1}, 3, 3.0), std::vector<std::int64_t>{0, 0, 0, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0});
  chk_ints("hampel_flags#1", scrub::math::stats::hampel_flags(Vec{1.0, 1.1, 0.9, 1.0, 15.0, 1.0, 1.2, 0.8, 1.0, 1.0, -9.0, 1.0, 1.1}, 2, 2.0), std::vector<std::int64_t>{0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0});
  CHECK((scrub::math::stats::hampel_flags(Vec{}, 3, 3.0)).empty());
}
TEST(hampel_filter_0) {
  chk_vec("hampel_filter#0", scrub::math::stats::hampel_filter(Vec{1.0, 1.1, 0.9, 1.0, 15.0, 1.0, 1.2, 0.8, 1.0, 1.0, -9.0, 1.0, 1.1}, 3, 3.0), Vec{1.0, 1.1, 0.9, 1.0, 1.0, 1.0, 1.0, 0.8, 1.0, 1.0, 1.0, 1.0, 1.1}, 1e-10);
  chk_vec("hampel_filter#1", scrub::math::stats::hampel_filter(Vec{1.0, 1.1, 0.9, 1.0, 15.0, 1.0, 1.2, 0.8, 1.0, 1.0, -9.0, 1.0, 1.1}, 2, 2.0), Vec{1.0, 1.1, 0.9, 1.0, 1.0, 1.0, 1.2, 1.0, 1.0, 1.0, 1.0, 1.0, 1.1}, 1e-10);
  CHECK((scrub::math::stats::hampel_filter(Vec{}, 3, 3.0)).empty());
}
TEST(grubbs_statistic_0) {
  chk("grubbs_statistic#0", scrub::math::stats::grubbs_statistic(Vec{10.0, 12.0, 11.0, 13.0, 12.0, 95.0, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0}), 2.8706683654056375, 1e-10);
  chk("grubbs_statistic#0 with NaN rows", scrub::math::stats::grubbs_statistic(Vec{NaN, 10.0, 12.0, 11.0, 13.0, 12.0, 95.0, NaN, 11.0, 12.0, 10.0, 13.0, 12.0, -40.0, 11.0, NaN}), 2.8706683654056375, 1e-10);
  chk("grubbs_statistic empty", scrub::math::stats::grubbs_statistic(Vec{}), NaN, 0);
}
TEST(dixon_q_0) {
  chk("dixon_q#0", scrub::math::stats::dixon_q(Vec{2.1, 2.3, 2.2, 2.4, 9.8}), 0.9610389610389609, 1e-10);
  chk("dixon_q#0 with NaN rows", scrub::math::stats::dixon_q(Vec{NaN, 2.1, 2.3, NaN, 2.2, 2.4, 9.8, NaN}), 0.9610389610389609, 1e-10);
  chk("dixon_q empty", scrub::math::stats::dixon_q(Vec{}), NaN, 0);
}

TEST(robust_hand_checked) {
  using namespace scrub::math::stats;
  // series-returning cleaners keep NaN positions
  Vec w = winsorize(Vec{1, NaN, 5, 3, 9, 2}, 0.2);
  CHECK(w.size() == 6 && std::isnan(w[1]));
  chk_vec("winsorize nan", Vec{w[0], w[2], w[3], w[4], w[5]}, Vec{2, 5, 3, 5, 2}, 0);
  CHECK(winsorize(Vec{1, 2, 3}, 0.5).empty());
  CHECK(trim_values(Vec{1, 2}, 0.5).empty());
  Vec cl = clip_to_percentiles(Vec{NaN, 1, 2, 3, 4, 100}, 0, 80);
  CHECK(cl.size() == 6 && std::isnan(cl[0]));
  CHECK_NEAR(cl[5], 23.2, 1e-14);
  CHECK(clip_to_percentiles(Vec{1, 2, 3}, 90, 10).empty());
  // flags never mark NaN; constant data has no z-score outliers
  auto f = iqr_outlier_flags(Vec{1, 2, 3, NaN, 100}, 1.5);
  CHECK(f.size() == 5 && f[3] == 0 && f[4] == 1 && f[0] == 0);
  auto z = zscore_outlier_flags(Vec{4, 4, 4, 4}, 3.0);
  CHECK(z.size() == 4 && z[0] == 0);
  CHECK(zscore_outlier_flags(Vec{1}, 3.0).empty());
  auto mz = modified_zscore(Vec{1, 1, 1, 1, 5});
  CHECK(std::isnan(mz[0]) == false);
  CHECK(modified_zscore_flags(Vec{1, 1, 1, 1, 5}, 3.5)[4] == 1);
  CHECK(modified_zscore(Vec{}).empty());
  CHECK(hampel_flags(Vec{1, 2, 3}, 0, 3.0).empty());
  auto hf = hampel_flags(Vec{1, 1, 1, 1, 5, 1, 1}, 2, 3.0);
  CHECK(hf[4] == 1 && hf[0] == 0);
  chk_vec("hampel_filter", hampel_filter(Vec{1, 1, 1, 1, 5, 1, 1}, 2, 3.0), Vec{1, 1, 1, 1, 1, 1, 1}, 0);
  // scalar edge cases
  CHECK_NAN(median_abs_deviation(Vec{}, 1.0));
  CHECK_NEAR(median_abs_deviation(Vec{1, 1, 1, 7}, 1.0), 0.0, 0);
  CHECK_NEAR(biweight_location(Vec{4, 4, 4, 9}, 6.0), 4.0, 0);
  CHECK_NEAR(biweight_midvariance(Vec{4, 4, 4, 9}, 9.0), 0.0, 0);
  CHECK_NAN(biweight_location(Vec{1, 2, 3}, 0.0));
  CHECK_NEAR(huber_location(Vec{5, 5, 5, 5, 100}, 1.5), 5.0, 1e-12);
  CHECK_NAN(huber_location(Vec{1, 2, 3}, 0.0));
  CHECK_NAN(expectile(Vec{1, 2, 3}, 0.0));
  CHECK_NAN(expectile(Vec{1, 2, 3}, 1.0));
  CHECK_NEAR(expectile(Vec{1, 2, 3, 4}, 0.5), 2.5, 1e-14);
  CHECK_NAN(median_of_means(Vec{1, 2, 3}, 0));
  CHECK_NAN(median_of_means(Vec{1, 2, 3}, 4));
  CHECK_NAN(hodges_lehmer(Vec{NaN}));
  CHECK_NEAR(hodges_lehmer(Vec{7, 7, 7}), 7.0, 0);
  CHECK_NAN(grubbs_statistic(Vec{1, 2}));
  CHECK_NAN(grubbs_statistic(Vec{3, 3, 3, 3}));
  CHECK_NAN(dixon_q(Vec{1, 1, 1}));
  CHECK_NAN(dixon_q(Vec{1, 2}));
  CHECK_NAN(percentile_range(Vec{1, 2, 3}, -5, 50));
  CHECK_NAN(percentile_range(Vec{1, 2, 3}, 50, 120));
  CHECK_NAN(medcouple(Vec{1}));
  CHECK_NEAR(medcouple(Vec{1, 2, 3, 4, 5}), 0.0, 0);
  // subsampling path of medcouple stays close to the exact value on smooth data
  Vec big;
  for (int i = 0; i < 9000; ++i) big.push_back(std::exp(i / 3000.0));
  Vec sub;
  for (int i = 0; i < 8000; ++i) sub.push_back(std::exp((i * 8999LL / 7999) / 3000.0));
  CHECK_NEAR(medcouple(big), medcouple(sub), 1e-9);
}

