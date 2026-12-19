// Generated from the MATH-1 spec; expected values come from Python (math/numpy/scipy/brute force). Do not hand-edit values.
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include <scrub/core.hpp>
#include <scrub/math/bits.hpp>
#include <scrub/math/elementary.hpp>
#include "check.hpp"

namespace {
using i64 = std::int64_t;
void cv_(const std::vector<double>& a, const std::vector<double>& e, double tol, int line) {
  ++scrub_test::checks();
  bool ok = a.size() == e.size();
  for (std::size_t i = 0; ok && i < a.size(); ++i)
    ok = scrub_test::near(a[i], e[i], tol, std::fabs(e[i]) < 1e-12 ? 1e-12 : 1e-300);
  if (!ok) { ++scrub_test::failures(); std::printf("  line %d: series mismatch (size %zu vs %zu)\n", line, a.size(), e.size()); }
}
template <class T> void ce_(const std::vector<T>& a, const std::vector<T>& e, int line) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: vector mismatch (size %zu vs %zu)\n", line, a.size(), e.size()); }
}
}  // namespace
#define CV(actual, expected, tol) cv_((actual), (expected), (tol), __LINE__)
#define CE(actual, expected) ce_((actual), (expected), __LINE__)
#define CZ(actual, tol) CHECK_ABS((actual), 0.0, (tol))


TEST(abs_1) {
  CHECK_NEAR(scrub::math::abs((-3.5)), 3.5, 1e-12);
  CHECK_NEAR(scrub::math::abs(2.0), 2.0, 1e-12);
  CZ(scrub::math::abs(-0.0), 1e-12);
  CHECK_NEAR(scrub::math::abs((-scrub::Inf)), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::abs(scrub::NaN));
}
TEST(abs_2) {
  CHECK(scrub::math::abs(std::int64_t{-7}) == std::int64_t{7});
  CHECK(scrub::math::abs(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::abs(std::int64_t{12}) == std::int64_t{12});
  CHECK(scrub::math::abs(scrub::math::int_invalid) == scrub::math::int_invalid);
}
TEST(sign_1) {
  CHECK_NEAR(scrub::math::sign((-4.2)), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::sign(7.0), 1.0, 1e-12);
  CZ(scrub::math::sign(0.0), 1e-12);
  CZ(scrub::math::sign(-0.0), 1e-12);
  CHECK_NAN(scrub::math::sign(scrub::NaN));
}
TEST(sign_2) {
  CHECK(scrub::math::sign(std::int64_t{-9}) == std::int64_t{-1});
  CHECK(scrub::math::sign(std::int64_t{0}) == std::int64_t{0});
  CHECK(scrub::math::sign(std::int64_t{3}) == std::int64_t{1});
}
TEST(sqrt) {
  CHECK_NEAR(scrub::math::sqrt(2.0), 1.4142135623730951, 1e-12);
  CHECK_NEAR(scrub::math::sqrt(144.0), 12.0, 1e-12);
  CZ(scrub::math::sqrt(0.0), 1e-12);
  CHECK_NEAR(scrub::math::sqrt(1e-300), 1e-150, 1e-12);
  CHECK_NAN(scrub::math::sqrt((-1.0)));
  CHECK_NEAR(scrub::math::sqrt(scrub::Inf), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::sqrt(scrub::NaN));
}
TEST(cbrt) {
  CHECK_NEAR(scrub::math::cbrt(27.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::cbrt((-8.0)), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::cbrt(2.0), 1.259921049894873, 1e-12);
  CZ(scrub::math::cbrt(0.0), 1e-12);
  CHECK_NEAR(scrub::math::cbrt(1e+300), 1e+100, 1e-12);
  CHECK_NAN(scrub::math::cbrt(scrub::NaN));
}
TEST(nth_root) {
  CHECK_NEAR(scrub::math::nth_root(64.0, std::int64_t{6}), 2.0, 1e-14);
  CHECK_NEAR(scrub::math::nth_root((-243.0), std::int64_t{5}), (-3.0), 1e-14);
  CHECK_NEAR(scrub::math::nth_root(2.0, std::int64_t{4}), 1.189207115002721, 1e-14);
  CHECK_NEAR(scrub::math::nth_root(81.0, std::int64_t{4}), 3.0, 1e-14);
  CHECK_NEAR(scrub::math::nth_root(16.0, std::int64_t{-2}), 0.25, 1e-14);
  CHECK_NAN(scrub::math::nth_root((-16.0), std::int64_t{4}));
  CHECK_NAN(scrub::math::nth_root(5.0, std::int64_t{0}));
  CHECK_NAN(scrub::math::nth_root(scrub::NaN, std::int64_t{6}));
}
TEST(hypot) {
  CHECK_NEAR(scrub::math::hypot(3.0, 4.0), 5.0, 1e-12);
  CHECK_NEAR(scrub::math::hypot(5.0, 12.0), 13.0, 1e-12);
  CHECK_NEAR(scrub::math::hypot(1e+200, 1e+200), 1.414213562373095e+200, 1e-12);
  CHECK_NEAR(scrub::math::hypot((-6.0), 8.0), 10.0, 1e-12);
  CHECK_NAN(scrub::math::hypot(scrub::NaN, 4.0));
}
TEST(hypot3) {
  CHECK_NEAR(scrub::math::hypot3(1.0, 2.0, 2.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::hypot3(2.0, 3.0, 6.0), 7.0, 1e-12);
  CHECK_NEAR(scrub::math::hypot3(1e+200, 1e+200, 1e+200), 1.7320508075688773e+200, 1e-12);
  CHECK_NAN(scrub::math::hypot3(scrub::NaN, 2.0, 2.0));
}
TEST(pow) {
  CHECK_NEAR(scrub::math::pow(2.0, 10.0), 1024.0, 1e-12);
  CHECK_NEAR(scrub::math::pow(9.0, 0.5), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::pow((-2.0), 3.0), (-8.0), 1e-12);
  CHECK_NEAR(scrub::math::pow(2.0, (-2.0)), 0.25, 1e-12);
  CHECK_NEAR(scrub::math::pow(0.0, 0.0), 1.0, 1e-12);
  CHECK_NAN(scrub::math::pow((-8.0), 0.3333333333333333));
  CHECK_NAN(scrub::math::pow(scrub::NaN, 10.0));
}
TEST(int_pow) {
  CHECK(scrub::math::int_pow(std::int64_t{2}, std::int64_t{10}) == std::int64_t{1024});
  CHECK(scrub::math::int_pow(std::int64_t{3}, std::int64_t{20}) == std::int64_t{3486784401});
  CHECK(scrub::math::int_pow(std::int64_t{-2}, std::int64_t{5}) == std::int64_t{-32});
  CHECK(scrub::math::int_pow(std::int64_t{7}, std::int64_t{0}) == std::int64_t{1});
  CHECK(scrub::math::int_pow(std::int64_t{10}, std::int64_t{18}) == std::int64_t{1000000000000000000});
  CHECK(scrub::math::int_pow(std::int64_t{10}, std::int64_t{19}) == scrub::math::int_invalid);
  CHECK(scrub::math::int_pow(std::int64_t{2}, std::int64_t{-1}) == scrub::math::int_invalid);
  CHECK(scrub::math::int_pow(std::int64_t{-1}, std::int64_t{-3}) == std::int64_t{-1});
}
TEST(square_1) {
  CHECK_NEAR(scrub::math::square(1.5), 2.25, 1e-12);
  CHECK_NEAR(scrub::math::square((-4.0)), 16.0, 1e-12);
  CHECK_NEAR(scrub::math::square(1e+154), 1e+308, 1e-12);
  CHECK_NAN(scrub::math::square(scrub::NaN));
}
TEST(square_2) {
  CHECK(scrub::math::square(std::int64_t{12}) == std::int64_t{144});
  CHECK(scrub::math::square(std::int64_t{-9}) == std::int64_t{81});
  CHECK(scrub::math::square(std::int64_t{3037000499}) == std::int64_t{9223372030926249001});
  CHECK(scrub::math::square(std::int64_t{3037000500}) == scrub::math::int_invalid);
}
TEST(cube_1) {
  CHECK_NEAR(scrub::math::cube(3.0), 27.0, 1e-12);
  CHECK_NEAR(scrub::math::cube((-2.5)), (-15.625), 1e-12);
  CHECK_NAN(scrub::math::cube(scrub::NaN));
}
TEST(cube_2) {
  CHECK(scrub::math::cube(std::int64_t{5}) == std::int64_t{125});
  CHECK(scrub::math::cube(std::int64_t{-7}) == std::int64_t{-343});
  CHECK(scrub::math::cube(std::int64_t{2097151}) == std::int64_t{9223358842721533951});
  CHECK(scrub::math::cube(std::int64_t{2097152}) == scrub::math::int_invalid);
}
TEST(reciprocal) {
  CHECK_NEAR(scrub::math::reciprocal(4.0), 0.25, 1e-12);
  CHECK_NEAR(scrub::math::reciprocal((-0.5)), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::reciprocal(0.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::reciprocal(scrub::NaN));
}
TEST(exp) {
  CHECK_NEAR(scrub::math::exp(1.0), 2.718281828459045, 1e-12);
  CHECK_NEAR(scrub::math::exp(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::exp((-2.5)), 0.0820849986238988, 1e-12);
  CHECK_NEAR(scrub::math::exp(10.0), 22026.465794806718, 1e-12);
  CHECK_NEAR(scrub::math::exp(710.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::exp(scrub::NaN));
}
TEST(exp2) {
  CHECK_NEAR(scrub::math::exp2(10.0), 1024.0, 1e-12);
  CHECK_NEAR(scrub::math::exp2(0.5), 1.4142135623730951, 1e-12);
  CHECK_NEAR(scrub::math::exp2((-3.0)), 0.125, 1e-12);
  CHECK_NEAR(scrub::math::exp2(1023.0), 8.98846567431158e+307, 1e-12);
  CHECK_NAN(scrub::math::exp2(scrub::NaN));
}
TEST(exp10) {
  CHECK_NEAR(scrub::math::exp10(3.0), 1000.0, 1e-14);
  CHECK_NEAR(scrub::math::exp10((-2.0)), 0.01, 1e-14);
  CHECK_NEAR(scrub::math::exp10(0.5), 3.1622776601683795, 1e-14);
  CHECK_NEAR(scrub::math::exp10(22.0), 1e+22, 1e-14);
  CHECK_NAN(scrub::math::exp10(scrub::NaN));
}
TEST(expm1) {
  CHECK_NEAR(scrub::math::expm1(1e-10), 1.00000000005e-10, 1e-12);
  CHECK_NEAR(scrub::math::expm1(1.0), 1.718281828459045, 1e-12);
  CHECK_NEAR(scrub::math::expm1((-1e-05)), (-9.999950000166668e-06), 1e-12);
  CHECK_NEAR(scrub::math::expm1(20.0), 485165194.4097903, 1e-12);
  CHECK_NAN(scrub::math::expm1(scrub::NaN));
}
TEST(log) {
  CHECK_NEAR(scrub::math::log(2.718281828459045), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::log(10.0), 2.302585092994046, 1e-12);
  CHECK_NEAR(scrub::math::log(1e-300), (-690.7755278982137), 1e-12);
  CHECK_NEAR(scrub::math::log(0.0), (-scrub::Inf), 1e-12);
  CHECK_NAN(scrub::math::log((-1.0)));
  CHECK_NAN(scrub::math::log(scrub::NaN));
}
TEST(log2) {
  CHECK_NEAR(scrub::math::log2(1024.0), 10.0, 1e-12);
  CHECK_NEAR(scrub::math::log2(10.0), 3.321928094887362, 1e-12);
  CHECK_NEAR(scrub::math::log2(0.125), (-3.0), 1e-12);
  CHECK_NEAR(scrub::math::log2(0.0), (-scrub::Inf), 1e-12);
  CHECK_NAN(scrub::math::log2(scrub::NaN));
}
TEST(log10) {
  CHECK_NEAR(scrub::math::log10(1000.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::log10(2.0), 0.3010299956639812, 1e-12);
  CHECK_NEAR(scrub::math::log10(1e-05), (-5.0), 1e-12);
  CHECK_NEAR(scrub::math::log10(0.0), (-scrub::Inf), 1e-12);
  CHECK_NAN(scrub::math::log10(scrub::NaN));
}
TEST(log1p) {
  CHECK_NEAR(scrub::math::log1p(1e-10), 9.999999999500001e-11, 1e-12);
  CHECK_NEAR(scrub::math::log1p(1.0), 0.6931471805599453, 1e-12);
  CHECK_NEAR(scrub::math::log1p((-0.5)), (-0.6931471805599453), 1e-12);
  CHECK_NEAR(scrub::math::log1p((-1.0)), (-scrub::Inf), 1e-12);
  CHECK_NAN(scrub::math::log1p(scrub::NaN));
}
TEST(log_base) {
  CHECK_NEAR(scrub::math::log_base(8.0, 2.0), 3.0, 1e-13);
  CHECK_NEAR(scrub::math::log_base(1000.0, 10.0), 2.9999999999999996, 1e-13);
  CHECK_NEAR(scrub::math::log_base(81.0, 3.0), 4.0, 1e-13);
  CHECK_NEAR(scrub::math::log_base(5.0, 0.5), (-2.321928094887362), 1e-13);
  CHECK_NAN(scrub::math::log_base(5.0, 1.0));
  CHECK_NAN(scrub::math::log_base(5.0, (-2.0)));
  CHECK_NAN(scrub::math::log_base(scrub::NaN, 2.0));
}
TEST(logaddexp) {
  CHECK_NEAR(scrub::math::logaddexp(1.0, 2.0), 2.313261687518223, 1e-12);
  CHECK_NEAR(scrub::math::logaddexp(1000.0, 1000.0), 1000.6931471805599, 1e-12);
  CHECK_NEAR(scrub::math::logaddexp((-1000.0), (-1001.0)), (-999.6867383124818), 1e-12);
  CZ(scrub::math::logaddexp(0.0, (-scrub::Inf)), 1e-12);
  CHECK_NAN(scrub::math::logaddexp(scrub::NaN, 2.0));
}
TEST(xlogy) {
  CHECK_NEAR(scrub::math::xlogy(2.0, 5.0), 3.2188758248682006, 1e-12);
  CZ(scrub::math::xlogy(0.0, 0.0), 1e-12);
  CHECK_NEAR(scrub::math::xlogy(0.5, 0.25), (-0.6931471805599453), 1e-12);
  CHECK_NEAR(scrub::math::xlogy(3.0, 0.0), (-scrub::Inf), 1e-12);
}
TEST(floor) {
  CHECK_NEAR(scrub::math::floor(2.7), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::floor((-2.1)), (-3.0), 1e-12);
  CHECK_NEAR(scrub::math::floor(5.0), 5.0, 1e-12);
  CZ(scrub::math::floor(-0.0), 1e-12);
  CHECK_NAN(scrub::math::floor(scrub::NaN));
}
TEST(ceil) {
  CHECK_NEAR(scrub::math::ceil(2.1), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::ceil((-2.9)), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::ceil(5.0), 5.0, 1e-12);
  CHECK_NAN(scrub::math::ceil(scrub::NaN));
}
TEST(trunc) {
  CHECK_NEAR(scrub::math::trunc(2.9), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::trunc((-2.9)), (-2.0), 1e-12);
  CZ(scrub::math::trunc(0.4), 1e-12);
  CHECK_NAN(scrub::math::trunc(scrub::NaN));
}
TEST(frac) {
  CHECK_NEAR(scrub::math::frac(2.75), 0.75, 1e-12);
  CHECK_NEAR(scrub::math::frac((-2.75)), (-0.75), 1e-12);
  CZ(scrub::math::frac(5.0), 1e-12);
  CHECK_NAN(scrub::math::frac(scrub::NaN));
}
TEST(round_1) {
  CHECK(scrub::math::round_half_away(2.5) == std::int64_t{3});
  CHECK(scrub::math::round_half_away((-2.5)) == std::int64_t{-3});
  CHECK(scrub::math::round_half_away(2.4999) == std::int64_t{2});
  CHECK(scrub::math::round_half_away((-0.4)) == std::int64_t{0});
  CHECK(scrub::math::round_half_away(1000000000000000.5) == std::int64_t{1000000000000001});
  CHECK(scrub::math::round_half_away(scrub::NaN) == scrub::math::int_invalid);
  CHECK(scrub::math::round_half_away(1e+19) == scrub::math::int_invalid);
}
TEST(round_2) {
  CHECK_NEAR(scrub::math::round_places(3.14159, std::int64_t{2}), 3.14, 1e-12);
  CHECK_NEAR(scrub::math::round_places(2.675, std::int64_t{2}), 2.68, 1e-12);
  CHECK_NEAR(scrub::math::round_places(1.005, std::int64_t{2}), 1.01, 1e-12);
  CHECK_NEAR(scrub::math::round_places((-2.675), std::int64_t{2}), (-2.68), 1e-12);
  CHECK_NEAR(scrub::math::round_places(1234.5678, std::int64_t{-2}), 1200.0, 1e-12);
  CHECK_NEAR(scrub::math::round_places(0.5, std::int64_t{0}), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::round_places((-1.5), std::int64_t{0}), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::round_places(123456.789, std::int64_t{0}), 123457.0, 1e-12);
  CHECK_NEAR(scrub::math::round_places(1e+300, std::int64_t{2}), 1e+300, 1e-12);
  CHECK_NAN(scrub::math::round_places(scrub::NaN, std::int64_t{2}));
}
TEST(round_half_even) {
  CHECK_NEAR(scrub::math::round_half_even(2.5, std::int64_t{0}), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::round_half_even(3.5, std::int64_t{0}), 4.0, 1e-12);
  CHECK_NEAR(scrub::math::round_half_even((-2.5), std::int64_t{0}), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::round_half_even(0.125, std::int64_t{2}), 0.12, 1e-12);
  CHECK_NEAR(scrub::math::round_half_even(2.675, std::int64_t{2}), 2.68, 1e-12);
  CHECK_NEAR(scrub::math::round_half_even(2.665, std::int64_t{2}), 2.66, 1e-12);
  CHECK_NEAR(scrub::math::round_half_even(1250.0, std::int64_t{-2}), 1200.0, 1e-12);
  CHECK_NAN(scrub::math::round_half_even(scrub::NaN, std::int64_t{0}));
}
TEST(round_sig) {
  CHECK_NEAR(scrub::math::round_sig(123456.0, std::int64_t{2}), 120000.0, 1e-12);
  CHECK_NEAR(scrub::math::round_sig(0.0012345, std::int64_t{3}), 0.00123, 1e-12);
  CHECK_NEAR(scrub::math::round_sig((-98.765), std::int64_t{3}), (-98.8), 1e-12);
  CHECK_NEAR(scrub::math::round_sig(9.99, std::int64_t{2}), 10.0, 1e-12);
  CHECK_NAN(scrub::math::round_sig(1.0, std::int64_t{0}));
  CHECK_NAN(scrub::math::round_sig(scrub::NaN, std::int64_t{2}));
}
TEST(round_to_multiple) {
  CHECK_NEAR(scrub::math::round_to_multiple(17.0, 5.0), 15.0, 1e-12);
  CHECK_NEAR(scrub::math::round_to_multiple(4253.13, 0.25), 4253.25, 1e-12);
  CHECK_NEAR(scrub::math::round_to_multiple((-17.0), 5.0), (-15.0), 1e-12);
  CHECK_NEAR(scrub::math::round_to_multiple(2.5, 1.0), 3.0, 1e-12);
  CHECK_NAN(scrub::math::round_to_multiple(3.0, 0.0));
  CHECK_NAN(scrub::math::round_to_multiple(scrub::NaN, 5.0));
}
TEST(floor_to_multiple) {
  CHECK_NEAR(scrub::math::floor_to_multiple(17.0, 5.0), 15.0, 1e-12);
  CHECK_NEAR(scrub::math::floor_to_multiple((-17.0), 5.0), (-20.0), 1e-12);
  CHECK_NEAR(scrub::math::floor_to_multiple(0.3, 0.1), 0.30000000000000004, 1e-12);
  CHECK_NEAR(scrub::math::floor_to_multiple(4253.13, 0.25), 4253.0, 1e-12);
  CHECK_NAN(scrub::math::floor_to_multiple(1.0, 0.0));
  CHECK_NAN(scrub::math::floor_to_multiple(scrub::NaN, 5.0));
}
TEST(ceil_to_multiple) {
  CHECK_NEAR(scrub::math::ceil_to_multiple(17.0, 5.0), 20.0, 1e-12);
  CHECK_NEAR(scrub::math::ceil_to_multiple((-17.0), 5.0), (-15.0), 1e-12);
  CHECK_NEAR(scrub::math::ceil_to_multiple(0.3, 0.1), 0.30000000000000004, 1e-12);
  CHECK_NEAR(scrub::math::ceil_to_multiple(4253.13, 0.25), 4253.25, 1e-12);
  CHECK_NAN(scrub::math::ceil_to_multiple(1.0, 0.0));
  CHECK_NAN(scrub::math::ceil_to_multiple(scrub::NaN, 5.0));
}
TEST(floor_mod_1) {
  CHECK_NEAR(scrub::math::floor_mod(7.5, 2.0), 1.5, 1e-12);
  CHECK_NEAR(scrub::math::floor_mod((-1.0), 5.0), 4.0, 1e-12);
  CHECK_NEAR(scrub::math::floor_mod(5.0, (-3.0)), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::floor_mod((-7.5), 2.0), 0.5, 1e-12);
  CHECK_NAN(scrub::math::floor_mod(1.0, 0.0));
  CHECK_NAN(scrub::math::floor_mod(scrub::NaN, 2.0));
}
TEST(floor_mod_2) {
  CHECK(scrub::math::floor_mod(std::int64_t{7}, std::int64_t{3}) == std::int64_t{1});
  CHECK(scrub::math::floor_mod(std::int64_t{-7}, std::int64_t{3}) == std::int64_t{2});
  CHECK(scrub::math::floor_mod(std::int64_t{7}, std::int64_t{-3}) == std::int64_t{-2});
  CHECK(scrub::math::floor_mod(std::int64_t{-7}, std::int64_t{-3}) == std::int64_t{-1});
  CHECK(scrub::math::floor_mod(std::int64_t{0}, std::int64_t{5}) == std::int64_t{0});
  CHECK(scrub::math::floor_mod(std::int64_t{5}, std::int64_t{0}) == scrub::math::int_invalid);
  CHECK(scrub::math::floor_mod(scrub::math::int_invalid, std::int64_t{-1}) == std::int64_t{0});
}
TEST(fmod) {
  CHECK_NEAR(scrub::math::fmod(7.5, 2.0), 1.5, 1e-12);
  CHECK_NEAR(scrub::math::fmod((-7.0), 3.0), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::fmod(7.0, (-3.0)), 1.0, 1e-12);
  CHECK_NAN(scrub::math::fmod(1.0, 0.0));
  CHECK_NAN(scrub::math::fmod(scrub::NaN, 2.0));
}
TEST(remainder) {
  CHECK_NEAR(scrub::math::remainder(7.0, 3.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::remainder(8.0, 3.0), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::remainder((-7.0), 3.0), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::remainder(5.5, 2.0), (-0.5), 1e-12);
  CHECK_NAN(scrub::math::remainder(1.0, 0.0));
  CHECK_NAN(scrub::math::remainder(scrub::NaN, 3.0));
}
TEST(floor_div_1) {
  CHECK_NEAR(scrub::math::floor_div(7.5, 2.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::floor_div((-7.5), 2.0), (-4.0), 1e-12);
  CHECK_NEAR(scrub::math::floor_div(9.0, (-2.0)), (-5.0), 1e-12);
  CHECK_NAN(scrub::math::floor_div(1.0, 0.0));
  CHECK_NAN(scrub::math::floor_div(scrub::NaN, 2.0));
}
TEST(floor_div_2) {
  CHECK(scrub::math::floor_div(std::int64_t{7}, std::int64_t{2}) == std::int64_t{3});
  CHECK(scrub::math::floor_div(std::int64_t{-7}, std::int64_t{2}) == std::int64_t{-4});
  CHECK(scrub::math::floor_div(std::int64_t{7}, std::int64_t{-2}) == std::int64_t{-4});
  CHECK(scrub::math::floor_div(std::int64_t{-7}, std::int64_t{-2}) == std::int64_t{3});
  CHECK(scrub::math::floor_div(std::int64_t{3}, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(ceil_div) {
  CHECK(scrub::math::ceil_div(std::int64_t{7}, std::int64_t{2}) == std::int64_t{4});
  CHECK(scrub::math::ceil_div(std::int64_t{-7}, std::int64_t{2}) == std::int64_t{-3});
  CHECK(scrub::math::ceil_div(std::int64_t{8}, std::int64_t{2}) == std::int64_t{4});
  CHECK(scrub::math::ceil_div(std::int64_t{1}, std::int64_t{5}) == std::int64_t{1});
  CHECK(scrub::math::ceil_div(std::int64_t{3}, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(min_1) {
  CHECK_NEAR(scrub::math::min2(3.0, 5.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::min2((-1.0), (-2.0)), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::min2(4.0, 4.0), 4.0, 1e-12);
  CHECK_NAN(scrub::math::min2(scrub::NaN, 5.0));
}
TEST(max_1) {
  CHECK_NEAR(scrub::math::max2(3.0, 5.0), 5.0, 1e-12);
  CHECK_NEAR(scrub::math::max2((-1.0), (-2.0)), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::max2(4.0, 4.0), 4.0, 1e-12);
  CHECK_NAN(scrub::math::max2(scrub::NaN, 5.0));
}
TEST(min_2) {
  CHECK(scrub::math::min2(std::int64_t{3}, std::int64_t{5}) == std::int64_t{3});
  CHECK(scrub::math::min2(std::int64_t{-1}, std::int64_t{-2}) == std::int64_t{-2});
}
TEST(max_2) {
  CHECK(scrub::math::max2(std::int64_t{3}, std::int64_t{5}) == std::int64_t{5});
  CHECK(scrub::math::max2(std::int64_t{-1}, std::int64_t{-2}) == std::int64_t{-1});
}
TEST(min3_1) {
  CHECK_NEAR(scrub::math::min3(3.0, 1.0, 2.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::min3((-5.0), 0.0, 5.0), (-5.0), 1e-12);
  CHECK_NAN(scrub::math::min3(scrub::NaN, 1.0, 2.0));
}
TEST(max3_1) {
  CHECK_NEAR(scrub::math::max3(3.0, 1.0, 2.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::max3((-5.0), 0.0, 5.0), 5.0, 1e-12);
  CHECK_NAN(scrub::math::max3(scrub::NaN, 1.0, 2.0));
}
TEST(min3_2) {
  CHECK(scrub::math::min3(std::int64_t{3}, std::int64_t{1}, std::int64_t{2}) == std::int64_t{1});
}
TEST(max3_2) {
  CHECK(scrub::math::max3(std::int64_t{3}, std::int64_t{1}, std::int64_t{2}) == std::int64_t{3});
}
TEST(median3) {
  CHECK_NEAR(scrub::math::median3(3.0, 1.0, 2.0), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::median3(10.0, 10.0, (-4.0)), 10.0, 1e-12);
  CZ(scrub::math::median3((-1.0), 5.0, 0.0), 1e-12);
  CHECK_NAN(scrub::math::median3(scrub::NaN, 1.0, 2.0));
}
TEST(clamp_1) {
  CHECK_NEAR(scrub::math::clamp(5.0, 0.0, 3.0), 3.0, 1e-12);
  CZ(scrub::math::clamp((-1.0), 0.0, 3.0), 1e-12);
  CHECK_NEAR(scrub::math::clamp(2.0, 0.0, 3.0), 2.0, 1e-12);
  CHECK_NAN(scrub::math::clamp(1.0, 3.0, 0.0));
  CHECK_NAN(scrub::math::clamp(scrub::NaN, 0.0, 3.0));
}
TEST(clamp_2) {
  CHECK(scrub::math::clamp(std::int64_t{15}, std::int64_t{0}, std::int64_t{10}) == std::int64_t{10});
  CHECK(scrub::math::clamp(std::int64_t{-3}, std::int64_t{0}, std::int64_t{10}) == std::int64_t{0});
  CHECK(scrub::math::clamp(std::int64_t{7}, std::int64_t{0}, std::int64_t{10}) == std::int64_t{7});
  CHECK(scrub::math::clamp(std::int64_t{1}, std::int64_t{3}, std::int64_t{0}) == scrub::math::int_invalid);
}
TEST(clamp01) {
  CHECK_NEAR(scrub::math::clamp01(1.7), 1.0, 1e-12);
  CZ(scrub::math::clamp01((-0.2)), 1e-12);
  CHECK_NEAR(scrub::math::clamp01(0.35), 0.35, 1e-12);
  CHECK_NAN(scrub::math::clamp01(scrub::NaN));
}
TEST(abs_diff) {
  CHECK_NEAR(scrub::math::abs_diff(3.0, 10.0), 7.0, 1e-12);
  CHECK_NEAR(scrub::math::abs_diff((-2.0), 5.5), 7.5, 1e-12);
  CZ(scrub::math::abs_diff(4.0, 4.0), 1e-12);
  CHECK_NAN(scrub::math::abs_diff(scrub::NaN, 10.0));
}
TEST(copysign) {
  CHECK_NEAR(scrub::math::copysign(3.0, (-1.0)), (-3.0), 1e-12);
  CHECK_NEAR(scrub::math::copysign((-3.0), 2.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::copysign(3.0, -0.0), (-3.0), 1e-12);
  CHECK_NAN(scrub::math::copysign(scrub::NaN, (-1.0)));
}
TEST(approx_equal) {
  CHECK(scrub::math::approx_equal(0.30000000000000004, 0.3, 1e-09, 0.0) == true);
  CHECK(scrub::math::approx_equal(1.0, 1.001, 1e-09, 0.0) == false);
  CHECK(scrub::math::approx_equal(1.0, 1.001, 0.01, 0.0) == true);
  CHECK(scrub::math::approx_equal(0.0, 1e-12, 1e-09, 1e-09) == true);
  CHECK(scrub::math::approx_equal(scrub::Inf, scrub::Inf, 1e-09, 0.0) == true);
  CHECK(scrub::math::approx_equal(scrub::NaN, scrub::NaN, 1e-09, 0.0) == false);
}
TEST(fma) {
  CHECK_NEAR(scrub::math::fma(2.0, 3.0, 4.0), 10.0, 1e-12);
  CHECK_NEAR(scrub::math::fma(0.1, 10.0, (-1.0)), 5.551115123125783e-17, 1e-12);
  CHECK_NEAR(scrub::math::fma(1e+16, 1e-16, (-1.0)), (-2.0902213275965396e-17), 1e-12);
  CHECK_NAN(scrub::math::fma(scrub::NaN, 3.0, 4.0));
}
TEST(lerp) {
  CHECK_NEAR(scrub::math::lerp(10.0, 20.0, 0.25), 12.5, 1e-12);
  CHECK_NEAR(scrub::math::lerp(0.0, 1.0, 1.0), 1.0, 1e-12);
  CZ(scrub::math::lerp(5.0, (-5.0), 0.5), 1e-12);
  CHECK_NEAR(scrub::math::lerp(0.0, 10.0, 1.5), 15.0, 1e-12);
  CHECK_NAN(scrub::math::lerp(scrub::NaN, 20.0, 0.25));
}
TEST(inverse_lerp) {
  CHECK_NEAR(scrub::math::inverse_lerp(10.0, 20.0, 12.5), 0.25, 1e-12);
  CHECK_NEAR(scrub::math::inverse_lerp(0.0, 4.0, 6.0), 1.5, 1e-12);
  CHECK_NEAR(scrub::math::inverse_lerp(5.0, (-5.0), 0.0), 0.5, 1e-12);
  CHECK_NAN(scrub::math::inverse_lerp(1.0, 1.0, 1.0));
  CHECK_NAN(scrub::math::inverse_lerp(scrub::NaN, 20.0, 12.5));
}
TEST(remap) {
  CHECK_NEAR(scrub::math::remap(5.0, 0.0, 10.0, 0.0, 100.0), 50.0, 1e-12);
  CHECK_NEAR(scrub::math::remap(0.0, (-1.0), 1.0, 0.0, 255.0), 127.5, 1e-12);
  CHECK_NEAR(scrub::math::remap(75.0, 32.0, 212.0, 0.0, 100.0), 23.88888888888889, 1e-12);
  CHECK_NAN(scrub::math::remap(1.0, 2.0, 2.0, 0.0, 1.0));
  CHECK_NAN(scrub::math::remap(scrub::NaN, 0.0, 10.0, 0.0, 100.0));
}
TEST(wrap) {
  CHECK_NEAR(scrub::math::wrap(370.0, 0.0, 360.0), 10.0, 1e-12);
  CHECK_NEAR(scrub::math::wrap((-10.0), 0.0, 360.0), 350.0, 1e-12);
  CHECK_NEAR(scrub::math::wrap(5.0, (-1.0), 1.0), (-1.0), 1e-12);
  CHECK_NAN(scrub::math::wrap(1.0, 2.0, 2.0));
  CHECK_NAN(scrub::math::wrap(scrub::NaN, 0.0, 360.0));
}
TEST(heaviside) {
  CHECK_NEAR(scrub::math::heaviside(2.0), 1.0, 1e-12);
  CZ(scrub::math::heaviside((-2.0)), 1e-12);
  CHECK_NEAR(scrub::math::heaviside(0.0), 0.5, 1e-12);
  CHECK_NAN(scrub::math::heaviside(scrub::NaN));
}
TEST(smoothstep) {
  CHECK_NEAR(scrub::math::smoothstep(0.0, 10.0, 5.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::smoothstep(0.0, 10.0, 2.0), 0.10400000000000002, 1e-12);
  CZ(scrub::math::smoothstep(0.0, 10.0, (-3.0)), 1e-12);
  CHECK_NEAR(scrub::math::smoothstep(0.0, 10.0, 12.0), 1.0, 1e-12);
  CHECK_NAN(scrub::math::smoothstep(1.0, 1.0, 1.0));
  CHECK_NAN(scrub::math::smoothstep(scrub::NaN, 10.0, 5.0));
}
TEST(smootherstep) {
  CHECK_NEAR(scrub::math::smootherstep(0.0, 1.0, 0.5), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::smootherstep(0.0, 1.0, 0.25), 0.103515625, 1e-12);
  CHECK_NEAR(scrub::math::smootherstep(0.0, 1.0, 1.5), 1.0, 1e-12);
  CHECK_NAN(scrub::math::smootherstep(2.0, 2.0, 1.0));
  CHECK_NAN(scrub::math::smootherstep(scrub::NaN, 1.0, 0.5));
}
TEST(is_nan) {
  CHECK(scrub::math::is_nan_value(scrub::NaN) == true);
  CHECK(scrub::math::is_nan_value(1.0) == false);
  CHECK(scrub::math::is_nan_value(scrub::Inf) == false);
}
TEST(is_finite) {
  CHECK(scrub::math::is_finite_value(1.5) == true);
  CHECK(scrub::math::is_finite_value(scrub::Inf) == false);
  CHECK(scrub::math::is_finite_value(scrub::NaN) == false);
  CHECK(scrub::math::is_finite_value((-scrub::Inf)) == false);
}
TEST(is_inf) {
  CHECK(scrub::math::is_inf_value(scrub::Inf) == true);
  CHECK(scrub::math::is_inf_value((-scrub::Inf)) == true);
  CHECK(scrub::math::is_inf_value(1e+308) == false);
  CHECK(scrub::math::is_inf_value(scrub::NaN) == false);
}
TEST(is_whole) {
  CHECK(scrub::math::is_whole(3.0) == true);
  CHECK(scrub::math::is_whole(3.5) == false);
  CHECK(scrub::math::is_whole(-0.0) == true);
  CHECK(scrub::math::is_whole(1e+20) == true);
  CHECK(scrub::math::is_whole(scrub::Inf) == false);
}
TEST(nan_to_num) {
  CZ(scrub::math::nan_to_num(scrub::NaN, 0.0), 1e-12);
  CHECK_NEAR(scrub::math::nan_to_num(scrub::NaN, (-1.0)), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::nan_to_num(scrub::Inf, 0.0), 1.7976931348623157e+308, 1e-12);
  CHECK_NEAR(scrub::math::nan_to_num((-scrub::Inf), 0.0), (-1.7976931348623157e+308), 1e-12);
  CHECK_NEAR(scrub::math::nan_to_num(2.5, 9.0), 2.5, 1e-12);
}
TEST(if_nan) {
  CHECK_NEAR(scrub::math::if_nan(scrub::NaN, 7.0), 7.0, 1e-12);
  CHECK_NEAR(scrub::math::if_nan(3.0, 7.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::if_nan(scrub::Inf, 7.0), scrub::Inf, 1e-12);
}
TEST(safe_div) {
  CHECK_NEAR(scrub::math::safe_div(10.0, 4.0, 0.0), 2.5, 1e-12);
  CHECK_NEAR(scrub::math::safe_div(1.0, 0.0, (-1.0)), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::safe_div(0.0, 0.0, 99.0), 99.0, 1e-12);
  CZ(scrub::math::safe_div(5.0, 0.0, 0.0), 1e-12);
}
TEST(mantissa) {
  CHECK_NEAR(scrub::math::mantissa(8.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::mantissa(0.3), 0.6, 1e-12);
  CHECK_NEAR(scrub::math::mantissa((-5.0)), (-0.625), 1e-12);
  CZ(scrub::math::mantissa(0.0), 1e-12);
  CHECK_NEAR(scrub::math::mantissa(1e+300), 0.7466108948025751, 1e-12);
  CHECK_NAN(scrub::math::mantissa(scrub::NaN));
}
TEST(exponent) {
  CHECK(scrub::math::exponent(8.0) == std::int64_t{4});
  CHECK(scrub::math::exponent(0.3) == std::int64_t{-1});
  CHECK(scrub::math::exponent(1e+300) == std::int64_t{997});
  CHECK(scrub::math::exponent(0.0) == std::int64_t{0});
  CHECK(scrub::math::exponent(scrub::NaN) == scrub::math::int_invalid);
}
TEST(ldexp) {
  CHECK_NEAR(scrub::math::ldexp(0.5, std::int64_t{4}), 8.0, 1e-12);
  CHECK_NEAR(scrub::math::ldexp(3.0, std::int64_t{-2}), 0.75, 1e-12);
  CHECK_NEAR(scrub::math::ldexp(1.0, std::int64_t{1023}), 8.98846567431158e+307, 1e-12);
  CHECK_NEAR(scrub::math::ldexp(1.0, std::int64_t{2000}), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::ldexp(scrub::NaN, std::int64_t{4}));
}
TEST(ulp) {
  CHECK_NEAR(scrub::math::ulp(1.0), 2.220446049250313e-16, 1e-12);
  CHECK_NEAR(scrub::math::ulp(10000000000.0), 1.9073486328125e-06, 1e-12);
  CHECK_NEAR(scrub::math::ulp(0.1), 1.3877787807814457e-17, 1e-12);
  CHECK_NEAR(scrub::math::ulp(0.0), 5e-324, 1e-12);
  CHECK_NEAR(scrub::math::ulp((-3.0)), 4.440892098500626e-16, 1e-12);
  CHECK_NAN(scrub::math::ulp(scrub::NaN));
}
TEST(next_float) {
  CHECK_NEAR(scrub::math::next_float(1.0), 1.0000000000000002, 1e-15);
  CHECK_NEAR(scrub::math::next_float(0.0), 5e-324, 1e-15);
  CHECK_NEAR(scrub::math::next_float((-1.0)), (-0.9999999999999999), 1e-15);
  CHECK_NEAR(scrub::math::next_float(1e+300), 1.0000000000000002e+300, 1e-15);
  CHECK_NAN(scrub::math::next_float(scrub::NaN));
}
TEST(prev_float) {
  CHECK_NEAR(scrub::math::prev_float(1.0), 0.9999999999999999, 1e-15);
  CHECK_NEAR(scrub::math::prev_float(0.0), (-5e-324), 1e-15);
  CHECK_NEAR(scrub::math::prev_float((-1.0)), (-1.0000000000000002), 1e-15);
  CHECK_NEAR(scrub::math::prev_float(1e+300), 9.999999999999999e+299, 1e-15);
  CHECK_NAN(scrub::math::prev_float(scrub::NaN));
}
TEST(next_after) {
  CHECK_NEAR(scrub::math::next_after(1.0, 2.0), 1.0000000000000002, 1e-15);
  CHECK_NEAR(scrub::math::next_after(1.0, 0.0), 0.9999999999999999, 1e-15);
  CHECK_NEAR(scrub::math::next_after(5.0, 5.0), 5.0, 1e-15);
  CHECK_NAN(scrub::math::next_after(scrub::NaN, 2.0));
}
TEST(float_to_bits) {
  CHECK(scrub::math::float_to_bits(1.0) == std::int64_t{4607182418800017408});
  CHECK(scrub::math::float_to_bits((-2.0)) == std::int64_t{-4611686018427387904});
  CHECK(scrub::math::float_to_bits(0.0) == std::int64_t{0});
  CHECK(scrub::math::float_to_bits(0.1) == std::int64_t{4591870180066957722});
}
TEST(bits_to_float) {
  CHECK_NEAR(scrub::math::bits_to_float(std::int64_t{4607182418800017408}), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::bits_to_float(std::int64_t{-4616189618054758400}), (-1.0), 1e-12);
  CZ(scrub::math::bits_to_float(std::int64_t{0}), 1e-12);
}
TEST(sin) {
  CHECK_NEAR(scrub::math::sin(0.5235987755982988), 0.49999999999999994, 1e-12);
  CHECK_NEAR(scrub::math::sin(1.0), 0.8414709848078965, 1e-12);
  CHECK_NEAR(scrub::math::sin((-2.0)), (-0.9092974268256817), 1e-12);
  CHECK_NEAR(scrub::math::sin(1000000.0), (-0.34999350217129294), 1e-12);
  CHECK_NAN(scrub::math::sin(scrub::Inf));
  CHECK_NAN(scrub::math::sin(scrub::NaN));
}
TEST(cos) {
  CHECK_NEAR(scrub::math::cos(1.0471975511965976), 0.5000000000000001, 1e-12);
  CHECK_NEAR(scrub::math::cos(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::cos(2.0), (-0.4161468365471424), 1e-12);
  CHECK_NEAR(scrub::math::cos(1000000.0), 0.9367521275331447, 1e-12);
  CHECK_NAN(scrub::math::cos(scrub::NaN));
}
TEST(tan) {
  CHECK_NEAR(scrub::math::tan(0.7853981633974483), 0.9999999999999999, 1e-12);
  CHECK_NEAR(scrub::math::tan(1.0), 1.5574077246549023, 1e-12);
  CHECK_NEAR(scrub::math::tan((-0.5)), (-0.5463024898437905), 1e-12);
  CHECK_NEAR(scrub::math::tan(1.5), 14.101419947171719, 1e-12);
  CHECK_NAN(scrub::math::tan(scrub::NaN));
}
TEST(asin) {
  CHECK_NEAR(scrub::math::asin(0.5), 0.5235987755982989, 1e-12);
  CHECK_NEAR(scrub::math::asin(1.0), 1.5707963267948966, 1e-12);
  CHECK_NEAR(scrub::math::asin((-0.25)), (-0.25268025514207865), 1e-12);
  CHECK_NAN(scrub::math::asin(1.5));
  CHECK_NAN(scrub::math::asin(scrub::NaN));
}
TEST(acos) {
  CHECK_NEAR(scrub::math::acos(0.5), 1.0471975511965979, 1e-12);
  CHECK_NEAR(scrub::math::acos((-1.0)), 3.141592653589793, 1e-12);
  CHECK_NEAR(scrub::math::acos(0.25), 1.318116071652818, 1e-12);
  CHECK_NAN(scrub::math::acos((-1.5)));
  CHECK_NAN(scrub::math::acos(scrub::NaN));
}
TEST(atan) {
  CHECK_NEAR(scrub::math::atan(1.0), 0.7853981633974483, 1e-12);
  CHECK_NEAR(scrub::math::atan((-3.0)), (-1.2490457723982544), 1e-12);
  CHECK_NEAR(scrub::math::atan(0.5), 0.4636476090008061, 1e-12);
  CHECK_NEAR(scrub::math::atan(scrub::Inf), 1.5707963267948966, 1e-12);
  CHECK_NAN(scrub::math::atan(scrub::NaN));
}
TEST(atan2) {
  CHECK_NEAR(scrub::math::atan2(1.0, 1.0), 0.7853981633974483, 1e-12);
  CHECK_NEAR(scrub::math::atan2(1.0, (-1.0)), 2.356194490192345, 1e-12);
  CHECK_NEAR(scrub::math::atan2((-1.0), (-1.0)), (-2.356194490192345), 1e-12);
  CHECK_NEAR(scrub::math::atan2(0.0, (-1.0)), 3.141592653589793, 1e-12);
  CZ(scrub::math::atan2(0.0, 0.0), 1e-12);
  CHECK_NEAR(scrub::math::atan2(3.0, 4.0), 0.6435011087932844, 1e-12);
  CHECK_NAN(scrub::math::atan2(scrub::NaN, 1.0));
}
TEST(sec) {
  CHECK_NEAR(scrub::math::sec(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::sec(1.0), 1.8508157176809255, 1e-12);
  CHECK_NEAR(scrub::math::sec(1.0471975511965976), 1.9999999999999996, 1e-12);
  CHECK_NAN(scrub::math::sec(scrub::NaN));
}
TEST(csc) {
  CHECK_NEAR(scrub::math::csc(1.5707963267948966), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::csc(1.0), 1.1883951057781212, 1e-12);
  CHECK_NEAR(scrub::math::csc((-0.7)), (-1.552270326957104), 1e-12);
  CHECK_NEAR(scrub::math::csc(0.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::csc(scrub::NaN));
}
TEST(cot) {
  CHECK_NEAR(scrub::math::cot(0.7853981633974483), 1.0000000000000002, 1e-12);
  CHECK_NEAR(scrub::math::cot(1.0), 0.6420926159343306, 1e-12);
  CHECK_NEAR(scrub::math::cot(2.0), (-0.45765755436028577), 1e-12);
  CHECK_NEAR(scrub::math::cot(0.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::cot(scrub::NaN));
}
TEST(asec) {
  CHECK_NEAR(scrub::math::asec(2.0), 1.0471975511965979, 1e-12);
  CHECK_NEAR(scrub::math::asec((-2.0)), 2.0943951023931957, 1e-12);
  CZ(scrub::math::asec(1.0), 1e-12);
  CHECK_NAN(scrub::math::asec(0.5));
  CHECK_NAN(scrub::math::asec(scrub::NaN));
}
TEST(acsc) {
  CHECK_NEAR(scrub::math::acsc(2.0), 0.5235987755982989, 1e-12);
  CHECK_NEAR(scrub::math::acsc((-2.0)), (-0.5235987755982989), 1e-12);
  CHECK_NEAR(scrub::math::acsc(1.0), 1.5707963267948966, 1e-12);
  CHECK_NAN(scrub::math::acsc(0.5));
  CHECK_NAN(scrub::math::acsc(scrub::NaN));
}
TEST(acot) {
  CHECK_NEAR(scrub::math::acot(1.0), 0.7853981633974483, 1e-12);
  CHECK_NEAR(scrub::math::acot((-1.0)), (-0.7853981633974483), 1e-12);
  CHECK_NEAR(scrub::math::acot(0.0), 1.5707963267948966, 1e-12);
  CHECK_NEAR(scrub::math::acot(2.0), 0.4636476090008061, 1e-12);
  CHECK_NAN(scrub::math::acot(scrub::NaN));
}
TEST(sincos) {
  {
    auto t_ = scrub::math::sincos(1.0);
    CHECK_NEAR(std::get<0>(t_), 0.8414709848078965, 1e-12);
    CHECK_NEAR(std::get<1>(t_), 0.5403023058681398, 1e-12);
  }
  {
    auto t_ = scrub::math::sincos(1.5707963267948966);
    CHECK_NEAR(std::get<0>(t_), 1.0, 1e-12);
    CHECK_NEAR(std::get<1>(t_), 6.123233995736766e-17, 1e-12);
  }
  {
    auto t_ = scrub::math::sincos((-2.0));
    CHECK_NEAR(std::get<0>(t_), (-0.9092974268256817), 1e-12);
    CHECK_NEAR(std::get<1>(t_), (-0.4161468365471424), 1e-12);
  }
}
TEST(versine) {
  CHECK_NEAR(scrub::math::versine(1.0471975511965976), 0.4999999999999999, 1e-11);
  CHECK_NEAR(scrub::math::versine(1e-05), 4.9999999999583335e-11, 1e-11);
  CHECK_NEAR(scrub::math::versine(3.141592653589793), 2.0, 1e-11);
  CHECK_NAN(scrub::math::versine(scrub::NaN));
}
TEST(hav) {
  CHECK_NEAR(scrub::math::hav(1.0471975511965976), 0.24999999999999994, 1e-11);
  CHECK_NEAR(scrub::math::hav(1e-05), 2.4999999999791668e-11, 1e-11);
  CHECK_NEAR(scrub::math::hav(3.141592653589793), 1.0, 1e-11);
  CHECK_NAN(scrub::math::hav(scrub::NaN));
}
TEST(sinc) {
  CHECK_NEAR(scrub::math::sinc(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::sinc(1.0), 0.8414709848078965, 1e-12);
  CHECK_NEAR(scrub::math::sinc(3.141592653589793), 3.8981718325193755e-17, 1e-12);
  CHECK_NEAR(scrub::math::sinc(1e-06), 0.9999999999998334, 1e-12);
  CHECK_NEAR(scrub::math::sinc((-2.5)), 0.23938885764158258, 1e-12);
  CHECK_NAN(scrub::math::sinc(scrub::NaN));
}
TEST(sinc_norm) {
  CHECK_NEAR(scrub::math::sinc_norm(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::sinc_norm(0.5), 0.6366197723675814, 1e-12);
  CZ(scrub::math::sinc_norm(1.0), 1e-12);
  CZ(scrub::math::sinc_norm(2.0), 1e-12);
  CHECK_NEAR(scrub::math::sinc_norm(0.25), 0.9003163161571062, 1e-12);
  CHECK_NEAR(scrub::math::sinc_norm((-1.5)), (-0.2122065907891938), 1e-12);
  CHECK_NAN(scrub::math::sinc_norm(scrub::NaN));
}
TEST(sinpi) {
  CHECK_NEAR(scrub::math::sinpi(0.5), 1.0, 1e-14);
  CZ(scrub::math::sinpi(1.0), 1e-12);
  CHECK_NEAR(scrub::math::sinpi(0.25), 0.7071067811865476, 1e-14);
  CHECK_NEAR(scrub::math::sinpi(1.75), (-0.7071067811865477), 1e-14);
  CHECK_NEAR(scrub::math::sinpi((-0.5)), (-1.0), 1e-14);
  CZ(scrub::math::sinpi(100.0), 1e-12);
  CHECK_NAN(scrub::math::sinpi(scrub::NaN));
}
TEST(cospi) {
  CZ(scrub::math::cospi(0.5), 1e-12);
  CHECK_NEAR(scrub::math::cospi(1.0), (-1.0), 1e-14);
  CHECK_NEAR(scrub::math::cospi(0.25), 0.7071067811865476, 1e-14);
  CHECK_NEAR(scrub::math::cospi(1.75), 0.7071067811865474, 1e-14);
  CZ(scrub::math::cospi((-0.5)), 1e-12);
  CHECK_NEAR(scrub::math::cospi(100.0), 1.0, 1e-14);
  CHECK_NAN(scrub::math::cospi(scrub::NaN));
}
TEST(tanpi) {
  CHECK_NEAR(scrub::math::tanpi(0.25), 0.9999999999999999, 1e-14);
  CZ(scrub::math::tanpi(1.0), 1e-12);
  CHECK_NAN(scrub::math::tanpi(0.5));
  CHECK_NEAR(scrub::math::tanpi(0.125), 0.41421356237309503, 1e-14);
  CHECK_NEAR(scrub::math::tanpi((-0.25)), (-1.0000000000000002), 1e-14);
  CHECK_NAN(scrub::math::tanpi(scrub::NaN));
}
TEST(sin_deg) {
  CHECK_NEAR(scrub::math::sin_deg(30.0), 0.49999999999999994, 1e-12);
  CHECK_NEAR(scrub::math::sin_deg(90.0), 1.0, 1e-12);
  CZ(scrub::math::sin_deg(180.0), 1e-12);
  CHECK_NEAR(scrub::math::sin_deg((-45.0)), (-0.7071067811865477), 1e-12);
  CZ(scrub::math::sin_deg(720.0), 1e-12);
  CHECK_NEAR(scrub::math::sin_deg(1000000000.5), (-0.9832549075639546), 1e-12);
  CHECK_NAN(scrub::math::sin_deg(scrub::NaN));
}
TEST(cos_deg) {
  CHECK_NEAR(scrub::math::cos_deg(60.0), 0.5000000000000001, 1e-12);
  CZ(scrub::math::cos_deg(90.0), 1e-12);
  CHECK_NEAR(scrub::math::cos_deg(180.0), (-1.0), 1e-12);
  CHECK_NEAR(scrub::math::cos_deg((-45.0)), 0.7071067811865474, 1e-12);
  CHECK_NEAR(scrub::math::cos_deg(360.0), 1.0, 1e-12);
  CHECK_NAN(scrub::math::cos_deg(scrub::NaN));
}
TEST(tan_deg) {
  CHECK_NEAR(scrub::math::tan_deg(45.0), 0.9999999999999999, 1e-12);
  CZ(scrub::math::tan_deg(0.0), 1e-12);
  CHECK_NEAR(scrub::math::tan_deg(135.0), (-1.0000000000000002), 1e-12);
  CHECK_NEAR(scrub::math::tan_deg(30.0), 0.5773502691896257, 1e-12);
  CHECK_NAN(scrub::math::tan_deg(90.0));
  CHECK_NAN(scrub::math::tan_deg(scrub::NaN));
}
TEST(sec_deg) {
  CHECK_NEAR(scrub::math::sec_deg(60.0), 1.9999999999999996, 1e-12);
  CHECK_NEAR(scrub::math::sec_deg(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::sec_deg(180.0), (-1.0), 1e-12);
  CHECK_NAN(scrub::math::sec_deg(scrub::NaN));
}
TEST(csc_deg) {
  CHECK_NEAR(scrub::math::csc_deg(30.0), 2.0000000000000004, 1e-12);
  CHECK_NEAR(scrub::math::csc_deg(90.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::csc_deg(270.0), (-1.0), 1e-12);
  CHECK_NAN(scrub::math::csc_deg(scrub::NaN));
}
TEST(cot_deg) {
  CHECK_NEAR(scrub::math::cot_deg(45.0), 1.0000000000000002, 1e-12);
  CZ(scrub::math::cot_deg(90.0), 1e-12);
  CHECK_NEAR(scrub::math::cot_deg(30.0), 1.7320508075688774, 1e-12);
  CHECK_NAN(scrub::math::cot_deg(scrub::NaN));
}
TEST(asin_deg) {
  CHECK_NEAR(scrub::math::asin_deg(0.5), 30.000000000000004, 1e-12);
  CHECK_NEAR(scrub::math::asin_deg(1.0), 90.0, 1e-12);
  CHECK_NEAR(scrub::math::asin_deg((-1.0)), (-90.0), 1e-12);
  CHECK_NAN(scrub::math::asin_deg(2.0));
  CHECK_NAN(scrub::math::asin_deg(scrub::NaN));
}
TEST(acos_deg) {
  CHECK_NEAR(scrub::math::acos_deg(0.5), 60.00000000000001, 1e-12);
  CHECK_NEAR(scrub::math::acos_deg((-1.0)), 180.0, 1e-12);
  CHECK_NEAR(scrub::math::acos_deg(0.0), 90.0, 1e-12);
  CHECK_NAN(scrub::math::acos_deg(2.0));
  CHECK_NAN(scrub::math::acos_deg(scrub::NaN));
}
TEST(atan_deg) {
  CHECK_NEAR(scrub::math::atan_deg(1.0), 45.0, 1e-12);
  CHECK_NEAR(scrub::math::atan_deg((-1.0)), (-45.0), 1e-12);
  CHECK_NEAR(scrub::math::atan_deg(0.5), 26.56505117707799, 1e-12);
  CHECK_NEAR(scrub::math::atan_deg(scrub::Inf), 90.0, 1e-12);
  CHECK_NAN(scrub::math::atan_deg(scrub::NaN));
}
TEST(atan2_deg) {
  CHECK_NEAR(scrub::math::atan2_deg(1.0, 1.0), 45.0, 1e-12);
  CHECK_NEAR(scrub::math::atan2_deg(1.0, (-1.0)), 135.0, 1e-12);
  CHECK_NEAR(scrub::math::atan2_deg((-1.0), (-1.0)), (-135.0), 1e-12);
  CHECK_NEAR(scrub::math::atan2_deg(0.0, (-1.0)), 180.0, 1e-12);
  CHECK_NAN(scrub::math::atan2_deg(scrub::NaN, 1.0));
}
TEST(sinh) {
  CHECK_NEAR(scrub::math::sinh(1.0), 1.1752011936438014, 1e-12);
  CHECK_NEAR(scrub::math::sinh((-0.5)), (-0.5210953054937474), 1e-12);
  CHECK_NEAR(scrub::math::sinh(1e-05), 1.0000000000166668e-05, 1e-12);
  CHECK_NEAR(scrub::math::sinh(20.0), 242582597.70489514, 1e-12);
  CHECK_NAN(scrub::math::sinh(scrub::NaN));
}
TEST(cosh) {
  CHECK_NEAR(scrub::math::cosh(1.0), 1.5430806348152437, 1e-12);
  CHECK_NEAR(scrub::math::cosh(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::cosh((-2.0)), 3.7621956910836314, 1e-12);
  CHECK_NEAR(scrub::math::cosh(10.0), 11013.232920103323, 1e-12);
  CHECK_NAN(scrub::math::cosh(scrub::NaN));
}
TEST(tanh) {
  CHECK_NEAR(scrub::math::tanh(0.5), 0.46211715726000974, 1e-12);
  CHECK_NEAR(scrub::math::tanh((-1.0)), (-0.7615941559557649), 1e-12);
  CHECK_NEAR(scrub::math::tanh(20.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::tanh(1e-08), 1e-08, 1e-12);
  CHECK_NAN(scrub::math::tanh(scrub::NaN));
}
TEST(asinh) {
  CHECK_NEAR(scrub::math::asinh(1.0), 0.881373587019543, 1e-12);
  CHECK_NEAR(scrub::math::asinh((-2.0)), (-1.4436354751788103), 1e-12);
  CHECK_NEAR(scrub::math::asinh(1e-06), 9.999999999998333e-07, 1e-12);
  CHECK_NEAR(scrub::math::asinh(10000000000.0), 23.7189981105004, 1e-12);
  CHECK_NAN(scrub::math::asinh(scrub::NaN));
}
TEST(acosh) {
  CHECK_NEAR(scrub::math::acosh(2.0), 1.3169578969248166, 1e-12);
  CZ(scrub::math::acosh(1.0), 1e-12);
  CHECK_NEAR(scrub::math::acosh(100.0), 5.298292365610485, 1e-12);
  CHECK_NAN(scrub::math::acosh(0.5));
  CHECK_NAN(scrub::math::acosh(scrub::NaN));
}
TEST(atanh) {
  CHECK_NEAR(scrub::math::atanh(0.5), 0.5493061443340549, 1e-12);
  CHECK_NEAR(scrub::math::atanh((-0.9)), (-1.4722194895832204), 1e-12);
  CHECK_NEAR(scrub::math::atanh(1e-09), 1e-09, 1e-12);
  CHECK_NEAR(scrub::math::atanh(1.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::atanh(2.0));
  CHECK_NAN(scrub::math::atanh(scrub::NaN));
}
TEST(sech) {
  CHECK_NEAR(scrub::math::sech(0.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::sech(1.0), 0.6480542736638855, 1e-12);
  CHECK_NEAR(scrub::math::sech((-2.0)), 0.2658022288340797, 1e-12);
  CHECK_NAN(scrub::math::sech(scrub::NaN));
}
TEST(csch) {
  CHECK_NEAR(scrub::math::csch(1.0), 0.8509181282393216, 1e-12);
  CHECK_NEAR(scrub::math::csch((-2.0)), (-0.27572056477178325), 1e-12);
  CHECK_NEAR(scrub::math::csch(0.5), 1.9190347513349437, 1e-12);
  CHECK_NAN(scrub::math::csch(scrub::NaN));
}
TEST(coth) {
  CHECK_NEAR(scrub::math::coth(1.0), 1.3130352854993315, 1e-12);
  CHECK_NEAR(scrub::math::coth((-2.0)), (-1.0373147207275482), 1e-12);
  CHECK_NEAR(scrub::math::coth(0.1), 10.03331113225399, 1e-12);
  CHECK_NAN(scrub::math::coth(scrub::NaN));
}
TEST(asech) {
  CHECK_NEAR(scrub::math::asech(0.5), 1.3169578969248166, 1e-12);
  CZ(scrub::math::asech(1.0), 1e-12);
  CHECK_NEAR(scrub::math::asech(0.1), 2.993222846126381, 1e-12);
  CHECK_NAN(scrub::math::asech(1.5));
  CHECK_NAN(scrub::math::asech(0.0));
  CHECK_NAN(scrub::math::asech(scrub::NaN));
}
TEST(acsch) {
  CHECK_NEAR(scrub::math::acsch(1.0), 0.881373587019543, 1e-12);
  CHECK_NEAR(scrub::math::acsch((-2.0)), (-0.48121182505960347), 1e-12);
  CHECK_NEAR(scrub::math::acsch(0.25), 2.0947125472611012, 1e-12);
  CHECK_NAN(scrub::math::acsch(scrub::NaN));
}
TEST(acoth) {
  CHECK_NEAR(scrub::math::acoth(2.0), 0.5493061443340549, 1e-12);
  CHECK_NEAR(scrub::math::acoth((-3.0)), (-0.3465735902799726), 1e-12);
  CHECK_NEAR(scrub::math::acoth(1.5), 0.8047189562170501, 1e-12);
  CHECK_NAN(scrub::math::acoth(0.5));
  CHECK_NAN(scrub::math::acoth(scrub::NaN));
}
TEST(deg2rad) {
  CHECK_NEAR(scrub::math::deg2rad(180.0), 3.141592653589793, 1e-12);
  CHECK_NEAR(scrub::math::deg2rad(90.0), 1.5707963267948966, 1e-12);
  CHECK_NEAR(scrub::math::deg2rad((-45.0)), (-0.7853981633974483), 1e-12);
  CHECK_NEAR(scrub::math::deg2rad(1.0), 0.017453292519943295, 1e-12);
  CHECK_NAN(scrub::math::deg2rad(scrub::NaN));
}
TEST(rad2deg) {
  CHECK_NEAR(scrub::math::rad2deg(3.141592653589793), 180.0, 1e-12);
  CHECK_NEAR(scrub::math::rad2deg(1.0), 57.29577951308232, 1e-12);
  CHECK_NEAR(scrub::math::rad2deg(0.5235987755982988), 29.999999999999996, 1e-12);
  CHECK_NEAR(scrub::math::rad2deg((-2.0)), (-114.59155902616465), 1e-12);
  CHECK_NAN(scrub::math::rad2deg(scrub::NaN));
}
TEST(deg2grad) {
  CHECK_NEAR(scrub::math::deg2grad(90.0), 100.0, 1e-12);
  CHECK_NEAR(scrub::math::deg2grad(180.0), 200.0, 1e-12);
  CHECK_NEAR(scrub::math::deg2grad(1.0), 1.1111111111111112, 1e-12);
  CHECK_NAN(scrub::math::deg2grad(scrub::NaN));
}
TEST(grad2deg) {
  CHECK_NEAR(scrub::math::grad2deg(100.0), 90.0, 1e-12);
  CHECK_NEAR(scrub::math::grad2deg(400.0), 360.0, 1e-12);
  CHECK_NEAR(scrub::math::grad2deg(1.0), 0.9, 1e-12);
  CHECK_NAN(scrub::math::grad2deg(scrub::NaN));
}
TEST(rad2grad) {
  CHECK_NEAR(scrub::math::rad2grad(3.141592653589793), 200.0, 1e-12);
  CHECK_NEAR(scrub::math::rad2grad(1.0), 63.66197723675813, 1e-12);
  CHECK_NEAR(scrub::math::rad2grad(1.5707963267948966), 100.0, 1e-12);
  CHECK_NAN(scrub::math::rad2grad(scrub::NaN));
}
TEST(grad2rad) {
  CHECK_NEAR(scrub::math::grad2rad(200.0), 3.141592653589793, 1e-12);
  CHECK_NEAR(scrub::math::grad2rad(100.0), 1.5707963267948966, 1e-12);
  CHECK_NEAR(scrub::math::grad2rad(1.0), 0.015707963267948967, 1e-12);
  CHECK_NAN(scrub::math::grad2rad(scrub::NaN));
}
TEST(deg2turns) {
  CHECK_NEAR(scrub::math::deg2turns(90.0), 0.25, 1e-12);
  CHECK_NEAR(scrub::math::deg2turns(720.0), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::deg2turns((-180.0)), (-0.5), 1e-12);
  CHECK_NAN(scrub::math::deg2turns(scrub::NaN));
}
TEST(turns2deg) {
  CHECK_NEAR(scrub::math::turns2deg(0.25), 90.0, 1e-12);
  CHECK_NEAR(scrub::math::turns2deg(2.0), 720.0, 1e-12);
  CHECK_NEAR(scrub::math::turns2deg((-0.5)), (-180.0), 1e-12);
  CHECK_NAN(scrub::math::turns2deg(scrub::NaN));
}
TEST(rad2turns) {
  CHECK_NEAR(scrub::math::rad2turns(3.141592653589793), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::rad2turns(6.283185307179586), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::rad2turns(1.0), 0.15915494309189535, 1e-12);
  CHECK_NAN(scrub::math::rad2turns(scrub::NaN));
}
TEST(turns2rad) {
  CHECK_NEAR(scrub::math::turns2rad(0.5), 3.141592653589793, 1e-12);
  CHECK_NEAR(scrub::math::turns2rad(1.0), 6.283185307179586, 1e-12);
  CHECK_NEAR(scrub::math::turns2rad(0.25), 1.5707963267948966, 1e-12);
  CHECK_NAN(scrub::math::turns2rad(scrub::NaN));
}
TEST(wrap_degrees) {
  CHECK_NEAR(scrub::math::wrap_degrees(725.0), 5.0, 1e-12);
  CHECK_NEAR(scrub::math::wrap_degrees((-90.0)), 270.0, 1e-12);
  CZ(scrub::math::wrap_degrees(360.0), 1e-12);
  CZ(scrub::math::wrap_degrees(0.0), 1e-12);
  CHECK_NAN(scrub::math::wrap_degrees(scrub::NaN));
}
TEST(wrap_degrees_signed) {
  CHECK_NEAR(scrub::math::wrap_degrees_signed(190.0), (-170.0), 1e-12);
  CHECK_NEAR(scrub::math::wrap_degrees_signed((-190.0)), 170.0, 1e-12);
  CHECK_NEAR(scrub::math::wrap_degrees_signed(180.0), (-180.0), 1e-12);
  CHECK_NEAR(scrub::math::wrap_degrees_signed(45.0), 45.0, 1e-12);
  CHECK_NAN(scrub::math::wrap_degrees_signed(scrub::NaN));
}
TEST(wrap_radians) {
  CHECK_NEAR(scrub::math::wrap_radians(7.0), 0.7168146928204138, 1e-12);
  CHECK_NEAR(scrub::math::wrap_radians((-1.0)), 5.283185307179586, 1e-12);
  CZ(scrub::math::wrap_radians(6.283185307179586), 1e-12);
  CHECK_NAN(scrub::math::wrap_radians(scrub::NaN));
}
TEST(wrap_radians_signed) {
  CHECK_NEAR(scrub::math::wrap_radians_signed(4.0), (-2.2831853071795862), 1e-12);
  CHECK_NEAR(scrub::math::wrap_radians_signed((-4.0)), 2.2831853071795862, 1e-12);
  CHECK_NEAR(scrub::math::wrap_radians_signed(3.0), 3.0, 1e-12);
  CHECK_NAN(scrub::math::wrap_radians_signed(scrub::NaN));
}
TEST(angle_diff_deg) {
  CHECK_NEAR(scrub::math::angle_diff_deg(350.0, 10.0), 20.0, 1e-12);
  CHECK_NEAR(scrub::math::angle_diff_deg(10.0, 350.0), (-20.0), 1e-12);
  CHECK_NEAR(scrub::math::angle_diff_deg(0.0, 180.0), 180.0, 1e-12);
  CZ(scrub::math::angle_diff_deg(90.0, 90.0), 1e-12);
  CHECK_NAN(scrub::math::angle_diff_deg(scrub::NaN, 10.0));
}
TEST(angle_diff_rad) {
  CHECK_NEAR(scrub::math::angle_diff_rad(6.0, 0.5), 0.7831853071795862, 1e-12);
  CHECK_NEAR(scrub::math::angle_diff_rad(0.5, 6.0), (-0.7831853071795862), 1e-12);
  CHECK_NEAR(scrub::math::angle_diff_rad(0.0, 3.0), 3.0, 1e-12);
  CHECK_NAN(scrub::math::angle_diff_rad(scrub::NaN, 0.5));
}
TEST(dms_to_deg) {
  CHECK_NEAR(scrub::math::dms_to_deg(40.0, 26.0, 46.0), 40.44611111111111, 1e-12);
  CHECK_NEAR(scrub::math::dms_to_deg((-33.0), 51.0, 36.0), (-33.86), 1e-12);
  CHECK_NEAR(scrub::math::dms_to_deg(0.0, 30.0, 0.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::dms_to_deg(10.0, 0.0, 0.0), 10.0, 1e-12);
  CHECK_NAN(scrub::math::dms_to_deg(scrub::NaN, 26.0, 46.0));
}
TEST(sigmoid) {
  CHECK_NEAR(scrub::math::sigmoid(0.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::sigmoid(2.0), 0.8807970779778823, 1e-12);
  CHECK_NEAR(scrub::math::sigmoid((-3.0)), 0.04742587317756678, 1e-12);
  CHECK_NEAR(scrub::math::sigmoid(40.0), 1.0, 1e-12);
  CZ(scrub::math::sigmoid((-800.0)), 1e-12);
  CHECK_NAN(scrub::math::sigmoid(scrub::NaN));
}
TEST(logit) {
  CZ(scrub::math::logit(0.5), 1e-12);
  CHECK_NEAR(scrub::math::logit(0.9), 2.1972245773362196, 1e-12);
  CHECK_NEAR(scrub::math::logit(0.01), (-4.59511985013459), 1e-12);
  CHECK_NEAR(scrub::math::logit(0.0), (-scrub::Inf), 1e-12);
  CHECK_NEAR(scrub::math::logit(1.0), scrub::Inf, 1e-12);
  CHECK_NAN(scrub::math::logit(1.5));
  CHECK_NAN(scrub::math::logit(scrub::NaN));
}
TEST(softplus) {
  CHECK_NEAR(scrub::math::softplus(0.0), 0.6931471805599453, 1e-12);
  CHECK_NEAR(scrub::math::softplus(2.0), 2.1269280110429727, 1e-12);
  CHECK_NEAR(scrub::math::softplus((-5.0)), 0.006715348489118068, 1e-12);
  CHECK_NEAR(scrub::math::softplus(800.0), 800.0, 1e-12);
  CZ(scrub::math::softplus((-800.0)), 1e-12);
  CHECK_NAN(scrub::math::softplus(scrub::NaN));
}
TEST(relu) {
  CHECK_NEAR(scrub::math::relu(2.5), 2.5, 1e-12);
  CZ(scrub::math::relu((-3.0)), 1e-12);
  CZ(scrub::math::relu(0.0), 1e-12);
  CHECK_NAN(scrub::math::relu(scrub::NaN));
}
TEST(relu6) {
  CHECK_NEAR(scrub::math::relu6(3.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::relu6(8.0), 6.0, 1e-12);
  CZ(scrub::math::relu6((-2.0)), 1e-12);
  CHECK_NAN(scrub::math::relu6(scrub::NaN));
}
TEST(leaky_relu) {
  CHECK_NEAR(scrub::math::leaky_relu(2.0, 0.01), 2.0, 1e-12);
  CHECK_NEAR(scrub::math::leaky_relu((-2.0), 0.01), (-0.02), 1e-12);
  CHECK_NEAR(scrub::math::leaky_relu((-2.0), 0.2), (-0.4), 1e-12);
  CHECK_NAN(scrub::math::leaky_relu(scrub::NaN, 0.01));
}
TEST(elu) {
  CHECK_NEAR(scrub::math::elu(1.5, 1.0), 1.5, 1e-12);
  CHECK_NEAR(scrub::math::elu((-1.0), 1.0), (-0.6321205588285577), 1e-12);
  CHECK_NEAR(scrub::math::elu((-2.0), 0.5), (-0.43233235838169365), 1e-12);
  CHECK_NAN(scrub::math::elu(scrub::NaN, 1.0));
}
TEST(selu) {
  CHECK_NEAR(scrub::math::selu(1.0), 1.0507009873554805, 1e-12);
  CHECK_NEAR(scrub::math::selu((-1.0)), (-1.1113307378125625), 1e-12);
  CZ(scrub::math::selu(0.0), 1e-12);
  CHECK_NAN(scrub::math::selu(scrub::NaN));
}
TEST(gelu) {
  CHECK_NEAR(scrub::math::gelu(1.0), 0.8413447460685428, 1e-12);
  CHECK_NEAR(scrub::math::gelu((-1.0)), (-0.15865525393145713), 1e-12);
  CZ(scrub::math::gelu(0.0), 1e-12);
  CHECK_NEAR(scrub::math::gelu(3.0), 2.99595030590511, 1e-12);
  CHECK_NAN(scrub::math::gelu(scrub::NaN));
}
TEST(gelu_tanh) {
  CHECK_NEAR(scrub::math::gelu_tanh(1.0), 0.8411919906082768, 1e-12);
  CHECK_NEAR(scrub::math::gelu_tanh((-1.0)), (-0.15880800939172324), 1e-12);
  CHECK_NEAR(scrub::math::gelu_tanh(2.0), 1.954597694087775, 1e-12);
  CHECK_NAN(scrub::math::gelu_tanh(scrub::NaN));
}
TEST(swish) {
  CHECK_NEAR(scrub::math::swish(1.0, 1.0), 0.7310585786300049, 1e-12);
  CHECK_NEAR(scrub::math::swish((-2.0), 1.0), (-0.2384058440442351), 1e-12);
  CHECK_NEAR(scrub::math::swish(1.0, 2.0), 0.8807970779778823, 1e-12);
  CZ(scrub::math::swish(0.0, 1.0), 1e-12);
  CHECK_NAN(scrub::math::swish(scrub::NaN, 1.0));
}
TEST(mish) {
  CHECK_NEAR(scrub::math::mish(1.0), 0.8650983882673103, 1e-12);
  CHECK_NEAR(scrub::math::mish((-1.0)), (-0.30340146137410895), 1e-12);
  CZ(scrub::math::mish(0.0), 1e-12);
  CHECK_NEAR(scrub::math::mish(3.0), 2.9865350049679575, 1e-12);
  CHECK_NAN(scrub::math::mish(scrub::NaN));
}
TEST(hard_sigmoid) {
  CHECK_NEAR(scrub::math::hard_sigmoid(0.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::hard_sigmoid(1.0), 0.6666666666666666, 1e-12);
  CHECK_NEAR(scrub::math::hard_sigmoid(4.0), 1.0, 1e-12);
  CZ(scrub::math::hard_sigmoid((-4.0)), 1e-12);
  CHECK_NAN(scrub::math::hard_sigmoid(scrub::NaN));
}
TEST(hard_swish) {
  CHECK_NEAR(scrub::math::hard_swish(1.0), 0.6666666666666666, 1e-12);
  CHECK_NEAR(scrub::math::hard_swish((-1.0)), (-0.33333333333333337), 1e-12);
  CHECK_NEAR(scrub::math::hard_swish(4.0), 4.0, 1e-12);
  CZ(scrub::math::hard_swish((-4.0)), 1e-12);
  CHECK_NAN(scrub::math::hard_swish(scrub::NaN));
}
TEST(hard_tanh) {
  CHECK_NEAR(scrub::math::hard_tanh(0.3), 0.3, 1e-12);
  CHECK_NEAR(scrub::math::hard_tanh(2.0), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::hard_tanh((-5.0)), (-1.0), 1e-12);
  CHECK_NAN(scrub::math::hard_tanh(scrub::NaN));
}
TEST(softsign) {
  CHECK_NEAR(scrub::math::softsign(1.0), 0.5, 1e-12);
  CHECK_NEAR(scrub::math::softsign((-3.0)), (-0.75), 1e-12);
  CZ(scrub::math::softsign(0.0), 1e-12);
  CHECK_NEAR(scrub::math::softsign(100.0), 0.9900990099009901, 1e-12);
  CHECK_NAN(scrub::math::softsign(scrub::NaN));
}
TEST(lecun_tanh) {
  CHECK_NEAR(scrub::math::lecun_tanh(1.0), 0.9999972559224789, 1e-12);
  CHECK_NEAR(scrub::math::lecun_tanh((-1.0)), (-0.9999972559224789), 1e-12);
  CZ(scrub::math::lecun_tanh(0.0), 1e-12);
  CHECK_NEAR(scrub::math::lecun_tanh(3.0), 1.6541749246520943, 1e-12);
  CHECK_NAN(scrub::math::lecun_tanh(scrub::NaN));
}
TEST(signed_log1p) {
  CHECK_NEAR(scrub::math::signed_log1p(9.0), 2.302585092994046, 1e-12);
  CHECK_NEAR(scrub::math::signed_log1p((-9.0)), (-2.302585092994046), 1e-12);
  CZ(scrub::math::signed_log1p(0.0), 1e-12);
  CHECK_NEAR(scrub::math::signed_log1p(1e-08), 9.999999950000001e-09, 1e-12);
  CHECK_NAN(scrub::math::signed_log1p(scrub::NaN));
}
TEST(signed_expm1) {
  CHECK_NEAR(scrub::math::signed_expm1(2.0), 6.38905609893065, 1e-12);
  CHECK_NEAR(scrub::math::signed_expm1((-2.0)), (-6.38905609893065), 1e-12);
  CZ(scrub::math::signed_expm1(0.0), 1e-12);
  CHECK_NAN(scrub::math::signed_expm1(scrub::NaN));
}
TEST(signed_sqrt) {
  CHECK_NEAR(scrub::math::signed_sqrt(9.0), 3.0, 1e-12);
  CHECK_NEAR(scrub::math::signed_sqrt((-16.0)), (-4.0), 1e-12);
  CZ(scrub::math::signed_sqrt(0.0), 1e-12);
  CHECK_NAN(scrub::math::signed_sqrt(scrub::NaN));
}
TEST(signed_pow) {
  CHECK_NEAR(scrub::math::signed_pow((-8.0), 0.3333333333333333), (-2.0), 1e-12);
  CHECK_NEAR(scrub::math::signed_pow(3.0, 2.0), 9.0, 1e-12);
  CHECK_NEAR(scrub::math::signed_pow((-3.0), 2.0), (-9.0), 1e-12);
  CZ(scrub::math::signed_pow(0.0, 0.5), 1e-12);
  CHECK_NAN(scrub::math::signed_pow(scrub::NaN, 0.3333333333333333));
}
TEST(percent_change) {
  CHECK_NEAR(scrub::math::percent_change(80.0, 100.0), 25.0, 1e-12);
  CHECK_NEAR(scrub::math::percent_change(100.0, 80.0), (-20.0), 1e-12);
  CHECK_NEAR(scrub::math::percent_change((-50.0), (-25.0)), 50.0, 1e-12);
  CZ(scrub::math::percent_change(50.0, 50.0), 1e-12);
  CHECK_NAN(scrub::math::percent_change(0.0, 5.0));
  CHECK_NAN(scrub::math::percent_change(scrub::NaN, 100.0));
}
TEST(fractional_change) {
  CHECK_NEAR(scrub::math::fractional_change(80.0, 100.0), 0.25, 1e-12);
  CHECK_NEAR(scrub::math::fractional_change(100.0, 80.0), (-0.2), 1e-12);
  CZ(scrub::math::fractional_change(10.0, 10.0), 1e-12);
  CHECK_NAN(scrub::math::fractional_change(0.0, 1.0));
  CHECK_NAN(scrub::math::fractional_change(scrub::NaN, 100.0));
}
TEST(log_return) {
  CHECK_NEAR(scrub::math::log_return(100.0, 110.0), 0.09531017980432493, 1e-12);
  CHECK_NEAR(scrub::math::log_return(110.0, 100.0), (-0.0953101798043249), 1e-12);
  CZ(scrub::math::log_return(50.0, 50.0), 1e-12);
  CHECK_NAN(scrub::math::log_return(0.0, 1.0));
  CHECK_NAN(scrub::math::log_return(1.0, (-1.0)));
  CHECK_NAN(scrub::math::log_return(scrub::NaN, 110.0));
}
TEST(percent_of) {
  CHECK_NEAR(scrub::math::percent_of(15.0, 80.0), 12.0, 1e-12);
  CHECK_NEAR(scrub::math::percent_of(200.0, 7.5), 15.0, 1e-12);
  CHECK_NEAR(scrub::math::percent_of(0.5, 1000.0), 5.0, 1e-12);
  CHECK_NAN(scrub::math::percent_of(scrub::NaN, 80.0));
}
TEST(percentage_of) {
  CHECK_NEAR(scrub::math::percentage_of(12.0, 80.0), 15.0, 1e-12);
  CHECK_NEAR(scrub::math::percentage_of(3.0, 4.0), 75.0, 1e-12);
  CHECK_NEAR(scrub::math::percentage_of(5.0, 2.0), 250.0, 1e-12);
  CHECK_NAN(scrub::math::percentage_of(1.0, 0.0));
  CHECK_NAN(scrub::math::percentage_of(scrub::NaN, 80.0));
}
TEST(percent_diff) {
  CHECK_NEAR(scrub::math::percent_diff(80.0, 100.0), 22.22222222222222, 1e-12);
  CHECK_NEAR(scrub::math::percent_diff(100.0, 80.0), 22.22222222222222, 1e-12);
  CZ(scrub::math::percent_diff(5.0, 5.0), 1e-12);
  CZ(scrub::math::percent_diff(0.0, 0.0), 1e-12);
  CHECK_NEAR(scrub::math::percent_diff(0.0, 3.0), 200.0, 1e-12);
  CHECK_NAN(scrub::math::percent_diff(scrub::NaN, 100.0));
}
TEST(add_percent) {
  CHECK_NEAR(scrub::math::add_percent(200.0, 15.0), 229.99999999999997, 1e-12);
  CHECK_NEAR(scrub::math::add_percent(80.0, (-25.0)), 60.0, 1e-12);
  CHECK_NEAR(scrub::math::add_percent(50.0, 0.0), 50.0, 1e-12);
  CHECK_NAN(scrub::math::add_percent(scrub::NaN, 15.0));
}
TEST(sub_percent) {
  CHECK_NEAR(scrub::math::sub_percent(200.0, 15.0), 170.0, 1e-12);
  CHECK_NEAR(scrub::math::sub_percent(80.0, (-25.0)), 100.0, 1e-12);
  CZ(scrub::math::sub_percent(50.0, 100.0), 1e-12);
  CHECK_NAN(scrub::math::sub_percent(scrub::NaN, 15.0));
}
TEST(compound_growth) {
  CHECK_NEAR(scrub::math::compound_growth(1000.0, 0.05, 10.0), 1628.894626777442, 1e-12);
  CHECK_NEAR(scrub::math::compound_growth(100.0, 0.1, 2.5), 126.90587062858836, 1e-12);
  CHECK_NEAR(scrub::math::compound_growth(500.0, (-0.02), 5.0), 451.9603984, 1e-12);
  CHECK_NEAR(scrub::math::compound_growth(1.0, 0.0, 100.0), 1.0, 1e-12);
  CHECK_NAN(scrub::math::compound_growth(scrub::NaN, 0.05, 10.0));
}
TEST(compound_rate) {
  CHECK_NEAR(scrub::math::compound_rate(100.0, 200.0, 5.0), 0.1486983549970351, 1e-12);
  CHECK_NEAR(scrub::math::compound_rate(1000.0, 1500.0, 3.0), 0.14471424255333187, 1e-12);
  CHECK_NEAR(scrub::math::compound_rate(200.0, 100.0, 5.0), (-0.12944943670387588), 1e-12);
  CHECK_NAN(scrub::math::compound_rate(0.0, 1.0, 1.0));
  CHECK_NAN(scrub::math::compound_rate(scrub::NaN, 200.0, 5.0));
}
TEST(compound_periods) {
  CHECK_NEAR(scrub::math::compound_periods(100.0, 200.0, 0.07), 10.244768351058719, 1e-12);
  CHECK_NEAR(scrub::math::compound_periods(1000.0, 5000.0, 0.1), 16.886317030755084, 1e-12);
  CHECK_NEAR(scrub::math::compound_periods(200.0, 100.0, (-0.05)), 13.513407333964885, 1e-12);
  CHECK_NAN(scrub::math::compound_periods(100.0, 200.0, 0.0));
  CHECK_NAN(scrub::math::compound_periods(scrub::NaN, 200.0, 0.07));
}
TEST(rule_of_72) {
  CHECK_NEAR(scrub::math::rule_of_72(8.0), 9.0, 1e-12);
  CHECK_NEAR(scrub::math::rule_of_72(6.0), 12.0, 1e-12);
  CHECK_NEAR(scrub::math::rule_of_72(12.0), 6.0, 1e-12);
  CHECK_NAN(scrub::math::rule_of_72(0.0));
  CHECK_NAN(scrub::math::rule_of_72(scrub::NaN));
}
TEST(continuous_growth) {
  CHECK_NEAR(scrub::math::continuous_growth(1000.0, 0.05, 10.0), 1648.7212707001281, 1e-12);
  CHECK_NEAR(scrub::math::continuous_growth(50.0, (-0.1), 3.0), 37.040911034085894, 1e-12);
  CHECK_NEAR(scrub::math::continuous_growth(1.0, 1.0, 1.0), 2.718281828459045, 1e-12);
  CHECK_NAN(scrub::math::continuous_growth(scrub::NaN, 0.05, 10.0));
}
TEST(effective_rate) {
  CHECK_NEAR(scrub::math::effective_rate(0.12, 12.0), 0.12682503013196977, 1e-12);
  CHECK_NEAR(scrub::math::effective_rate(0.05, 1.0), 0.050000000000000044, 1e-12);
  CHECK_NEAR(scrub::math::effective_rate(0.05, 365.0), 0.05126749646744733, 1e-12);
  CHECK_NAN(scrub::math::effective_rate(0.05, 0.0));
  CHECK_NAN(scrub::math::effective_rate(scrub::NaN, 12.0));
}
TEST(continuous_rate) {
  CHECK_NEAR(scrub::math::continuous_rate(0.05), 0.048790164169432, 1e-12);
  CHECK_NEAR(scrub::math::continuous_rate(0.1), 0.09531017980432487, 1e-12);
  CHECK_NEAR(scrub::math::continuous_rate((-0.5)), (-0.6931471805599453), 1e-12);
  CHECK_NAN(scrub::math::continuous_rate((-1.5)));
  CHECK_NAN(scrub::math::continuous_rate(scrub::NaN));
}
TEST(mean2) {
  CHECK_NEAR(scrub::math::mean2(3.0, 8.0), 5.5, 1e-12);
  CZ(scrub::math::mean2((-4.0), 4.0), 1e-12);
  CHECK_NEAR(scrub::math::mean2(1e+308, 1e+308), 1e+308, 1e-12);
  CHECK_NAN(scrub::math::mean2(scrub::NaN, 8.0));
}
TEST(geometric_mean2) {
  CHECK_NEAR(scrub::math::geometric_mean2(4.0, 9.0), 6.0, 1e-12);
  CHECK_NEAR(scrub::math::geometric_mean2(2.0, 8.0), 4.000000000000001, 1e-12);
  CHECK_NEAR(scrub::math::geometric_mean2(1e+200, 1e+200), 1e+200, 1e-12);
  CHECK_NAN(scrub::math::geometric_mean2((-1.0), 4.0));
  CHECK_NAN(scrub::math::geometric_mean2(scrub::NaN, 9.0));
}
TEST(harmonic_mean2) {
  CHECK_NEAR(scrub::math::harmonic_mean2(60.0, 40.0), 48.0, 1e-12);
  CHECK_NEAR(scrub::math::harmonic_mean2(1.0, 4.0), 1.6, 1e-12);
  CZ(scrub::math::harmonic_mean2(0.0, 0.0), 1e-12);
  CHECK_NAN(scrub::math::harmonic_mean2(scrub::NaN, 40.0));
}
TEST(rms2) {
  CHECK_NEAR(scrub::math::rms2(3.0, 4.0), 3.5355339059327378, 1e-12);
  CHECK_NEAR(scrub::math::rms2(1.0, (-1.0)), 1.0, 1e-12);
  CHECK_NEAR(scrub::math::rms2(0.0, 5.0), 3.5355339059327378, 1e-12);
  CHECK_NAN(scrub::math::rms2(scrub::NaN, 4.0));
}
TEST(weighted_mean2) {
  CHECK_NEAR(scrub::math::weighted_mean2(80.0, 90.0, 1.0, 3.0), 87.5, 1e-12);
  CHECK_NEAR(scrub::math::weighted_mean2(10.0, 20.0, 1.0, 1.0), 15.0, 1e-12);
  CHECK_NAN(scrub::math::weighted_mean2(1.0, 2.0, 0.0, 0.0));
  CHECK_NAN(scrub::math::weighted_mean2(scrub::NaN, 90.0, 1.0, 3.0));
}
TEST(quadratic_discriminant) {
  CHECK_NEAR(scrub::math::quadratic_discriminant(1.0, (-3.0), 2.0), 1.0, 1e-12);
  CZ(scrub::math::quadratic_discriminant(1.0, 2.0, 1.0), 1e-12);
  CHECK_NEAR(scrub::math::quadratic_discriminant(1.0, 0.0, 1.0), (-4.0), 1e-12);
  CHECK_NAN(scrub::math::quadratic_discriminant(scrub::NaN, (-3.0), 2.0));
}
TEST(quadratic_roots) {
  {
    auto t_ = scrub::math::quadratic_roots(1.0, (-3.0), 2.0);
    CHECK_NEAR(std::get<0>(t_), 1.0, 1e-10);
    CHECK_NEAR(std::get<1>(t_), 2.0, 1e-10);
  }
  {
    auto t_ = scrub::math::quadratic_roots(1.0, 2.0, 1.0);
    CHECK_NEAR(std::get<0>(t_), (-1.0), 1e-10);
    CHECK_NEAR(std::get<1>(t_), (-1.0), 1e-10);
  }
  {
    auto t_ = scrub::math::quadratic_roots(2.0, 0.0, (-8.0));
    CHECK_NEAR(std::get<0>(t_), (-2.0), 1e-10);
    CHECK_NEAR(std::get<1>(t_), 2.0, 1e-10);
  }
  {
    auto t_ = scrub::math::quadratic_roots(1.0, 0.0, 1.0);
    CHECK_NAN(std::get<0>(t_));
    CHECK_NAN(std::get<1>(t_));
  }
  {
    auto t_ = scrub::math::quadratic_roots(0.0, 2.0, (-4.0));
    CHECK_NEAR(std::get<0>(t_), 2.0, 1e-10);
    CHECK_NEAR(std::get<1>(t_), 2.0, 1e-10);
  }
  {
    auto t_ = scrub::math::quadratic_roots(1.0, (-100000000.0), 1.0);
    CHECK_NEAR(std::get<0>(t_), 1e-08, 1e-10);
    CHECK_NEAR(std::get<1>(t_), 100000000.0, 1e-10);
  }
}
TEST(quadratic_vertex) {
  {
    auto t_ = scrub::math::quadratic_vertex(1.0, (-4.0), 3.0);
    CHECK_NEAR(std::get<0>(t_), 2.0, 1e-12);
    CHECK_NEAR(std::get<1>(t_), (-1.0), 1e-12);
  }
  {
    auto t_ = scrub::math::quadratic_vertex((-2.0), 8.0, 0.0);
    CHECK_NEAR(std::get<0>(t_), 2.0, 1e-12);
    CHECK_NEAR(std::get<1>(t_), 8.0, 1e-12);
  }
  {
    auto t_ = scrub::math::quadratic_vertex(0.0, 1.0, 1.0);
    CHECK_NAN(std::get<0>(t_));
    CHECK_NAN(std::get<1>(t_));
  }
}
