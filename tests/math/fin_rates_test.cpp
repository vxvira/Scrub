// Tests for fin_rates.hpp. Expected values come from the independent Python reference at the end of this file (numpy / scipy; balance simulation for annuities,
// np.roots for IRR) and from published textbook / spreadsheet values (Excel help examples); no value comes from this C++ code.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>
#include <scrub/math/fin_rates.hpp>
#include "check.hpp"

using namespace scrub::math::fin;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using V = std::vector<double>;

namespace {
[[maybe_unused]] Matrix M(long r, long c, V v) {
  Matrix m(r, c, 0.0);
  m.a = std::move(v);
  return m;
}
[[maybe_unused]] void chk_vec_impl(int line, const V& a, const V& e, double rel, double atol) {
  ++scrub_test::checks();
  if (a.size() != e.size()) { ++scrub_test::failures(); std::printf("  line %d: size %zu expected %zu\n", line, a.size(), e.size()); return; }
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!scrub_test::near(a[i], e[i], rel, atol)) { ++scrub_test::failures(); std::printf("  line %d: [%zu] = %.17g expected %.17g\n", line, i, a[i], e[i]); return; }
}
[[maybe_unused]] void chk_mat_impl(int line, const Matrix& m, long r, long c, const V& e, double rel, double atol) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) { ++scrub_test::failures(); std::printf("  line %d: shape %ldx%ld expected %ldx%ld\n", line, (long)m.rows, (long)m.cols, r, c); return; }
  chk_vec_impl(line, m.a, e, rel, atol);
}
}  // namespace
#define chk_vec(a, e, rel, atol) chk_vec_impl(__LINE__, (a), (e), (rel), (atol))
#define chk_mat(m, r, c, e, rel, atol) chk_mat_impl(__LINE__, (m), (r), (c), (e), (rel), (atol))
#define CK(a, e, rel, atol) do { ++scrub_test::checks(); double a_ = (a), e_ = (e); if (!scrub_test::near(a_, e_, (rel), (atol))) { ++scrub_test::failures(); std::printf("  %s:%d %s = %.17g, expected %.17g (rel %g)\n", __FILE__, __LINE__, #a, a_, e_, (double)(rel)); } } while (0)

TEST(rate_convert) {
  CK(rate_convert(0.12, 12.0, 1.0), 0.12682503013196977, 1e-09, 1e-300);
  CK(rate_convert(0.05, 1.0, 0.0), 0.04879016416943204, 1e-12, 1e-300);
  CK(rate_convert(0.05, 2.0, 12.0), 0.049486985581730814, 1e-12, 1e-300);
  CK(rate_convert(0.06, 12.0, 1.0), 0.06167781186449828, 1e-12, 1e-300);
  CK(rate_convert(0.04, 0.0, 4.0), 0.040200668336671797, 1e-12, 1e-300);
  CK(rate_convert(0.05, 4.0, 4.0), 0.04999999999999982, 1e-12, 1e-300);
  CK(rate_convert(-0.02, 1.0, 0.0), -0.020202707317519466, 1e-12, 1e-300);
  CK(rate_convert(0.05, 365.0, 0.0), 0.04999657565517326, 1e-12, 1e-300);
  CHECK_NAN(rate_convert(-3.0, 2.0, 1.0));
  CHECK_NAN(rate_convert(NaN, 1.0, 2.0));
  CHECK_NAN(rate_convert(0.05, -1.0, 2.0));
}

TEST(effective_to_nominal) {
  CK(effective_to_nominal(0.1268250301319698, 12.0), 0.1200000000000001, 1e-12, 1e-300);
  CK(effective_to_nominal(0.05, 1.0), 0.050000000000000044, 1e-12, 1e-300);
  CK(effective_to_nominal(0.05, 4.0), 0.04908893771615741, 1e-12, 1e-300);
  CK(effective_to_nominal(0.05, 0.0), 0.04879016416943204, 1e-12, 1e-300);
  CK(effective_to_nominal(-0.5, 2.0), -0.5857864376269049, 1e-12, 1e-300);
  CHECK_NAN(effective_to_nominal(-1.5, 2.0));
  CHECK_NAN(effective_to_nominal(0.05, -1.0));
}

TEST(continuous_to_effective) {
  CK(continuous_to_effective(0.05), 0.05127109637602412, 1e-13, 1e-300);
  CK(continuous_to_effective(0.0), 0.0, 1e-13, 1e-300);
  CK(continuous_to_effective(-0.1), -0.09516258196404048, 1e-13, 1e-300);
  CHECK_NAN(continuous_to_effective(NaN));
}

TEST(effective_to_continuous) {
  CK(effective_to_continuous(0.05127109637602412), 0.05000000000000007, 1e-13, 1e-300);
  CK(effective_to_continuous(0.0), 0.0, 1e-13, 1e-300);
  CK(effective_to_continuous(-0.5), -0.6931471805599453, 1e-13, 1e-300);
  CHECK_NAN(effective_to_continuous(-1.0));
  CHECK_NAN(effective_to_continuous(NaN));
}

TEST(simple_to_compound_rate) {
  CK(simple_to_compound_rate(0.06, 0.5, 1.0), 0.060899999999999954, 1e-12, 1e-300);
  CK(simple_to_compound_rate(0.06, 0.5, 2.0), 0.06000000000000005, 1e-12, 1e-300);
  CK(simple_to_compound_rate(0.06, 0.5, 0.0), 0.05911760448308886, 1e-12, 1e-300);
  CK(simple_to_compound_rate(0.03, 2.0, 1.0), 0.02956301409869999, 1e-12, 1e-300);
  CK(simple_to_compound_rate(-0.5, 1.0, 0.0), -0.6931471805599453, 1e-12, 1e-300);
  CHECK_NAN(simple_to_compound_rate(0.06, 0.0, 1.0));
  CHECK_NAN(simple_to_compound_rate(NaN, 1.0, 1.0));
}

TEST(compound_to_simple_rate) {
  CK(compound_to_simple_rate(0.06, 0.5, 1.0), 0.05912602819739998, 1e-12, 1e-300);
  CK(compound_to_simple_rate(0.06, 0.5, 2.0), 0.06000000000000005, 1e-12, 1e-300);
  CK(compound_to_simple_rate(0.06, 1.0, 0.0), 0.06183654654535964, 1e-12, 1e-300);
  CK(compound_to_simple_rate(0.05, 2.0, 12.0), 0.05247066777916343, 1e-12, 1e-300);
  CHECK_NAN(compound_to_simple_rate(0.05, 0.0, 1.0));
  CHECK_NAN(compound_to_simple_rate(-3.0, 1.0, 2.0));
}

TEST(discount_factor) {
  CK(discount_factor(0.05, 2.0, 1.0), 0.9070294784580498, 1e-09, 1e-300);
  CK(discount_factor(0.05, 2.0, 1.0), 0.9070294784580498, 1e-13, 1e-300);
  CK(discount_factor(0.05, 2.0, 2.0), 0.9059506447997552, 1e-13, 1e-300);
  CK(discount_factor(0.05, 2.0, 0.0), 0.9048374180359595, 1e-13, 1e-300);
  CK(discount_factor(0.05, 0.0, 1.0), 1.0, 1e-13, 1e-300);
  CK(discount_factor(-0.01, 10.0, 4.0), 1.1053093037802866, 1e-13, 1e-300);
  CHECK_NAN(discount_factor(0.05, -1.0, 1.0));
  CHECK_NAN(discount_factor(-1.5, 1.0, 1.0));
  CHECK_NAN(discount_factor(NaN, 1.0, 1.0));
}

TEST(discount_factor_simple) {
  CK(discount_factor_simple(0.04, 0.5), 0.9803921568627451, 1e-14, 1e-300);
  CK(discount_factor_simple(0.04, 0.0), 1.0, 1e-14, 1e-300);
  CK(discount_factor_simple(-0.02, 1.0), 1.0204081632653061, 1e-14, 1e-300);
  CHECK_NAN(discount_factor_simple(0.04, -1.0));
  CHECK_NAN(discount_factor_simple(-2.0, 1.0));
}

TEST(zero_rate_from_discount_factor) {
  CK(zero_rate_from_discount_factor(0.9, 2.0, 0.0), 0.052680257828913175, 1e-13, 1e-300);
  CK(zero_rate_from_discount_factor(0.9, 2.0, 1.0), 0.05409255338945984, 1e-13, 1e-300);
  CK(zero_rate_from_discount_factor(0.9, 2.0, 2.0), 0.053380192160681794, 1e-13, 1e-300);
  CK(zero_rate_from_discount_factor(1.05, 1.0, 0.0), -0.048790164169432056, 1e-13, 1e-300);
  CHECK_NAN(zero_rate_from_discount_factor(0.9, 0.0, 0.0));
  CHECK_NAN(zero_rate_from_discount_factor(0.0, 1.0, 0.0));
  CHECK_NAN(zero_rate_from_discount_factor(NaN, 1.0, 0.0));
}

TEST(forward_rate_from_df) {
  CK(forward_rate_from_df(1.0, 0.96, 2.0, 0.91, 0.0), 0.05348868495098622, 1e-13, 1e-300);
  CK(forward_rate_from_df(1.0, 0.96, 2.0, 0.91, 1.0), 0.05494505494505497, 1e-13, 1e-300);
  CK(forward_rate_from_df(0.0, 1.0, 2.0, 0.91, 0.0), 0.047155339735620604, 1e-13, 1e-300);
  CK(forward_rate_from_df(0.5, 0.98, 0.75, 0.97, 2.0), 0.041449675842278655, 1e-13, 1e-300);
  CHECK_NAN(forward_rate_from_df(2.0, 0.9, 1.0, 0.95, 0.0));
  CHECK_NAN(forward_rate_from_df(1.0, -0.9, 2.0, 0.9, 0.0));
}

TEST(forward_rate_from_zero) {
  CK(forward_rate_from_zero(1.0, 0.03, 2.0, 0.035, 0.0), 0.03999999999999999, 1e-12, 1e-300);
  CK(forward_rate_from_zero(1.0, 0.03, 2.0, 0.035, 1.0), 0.040024271844660175, 1e-12, 1e-300);
  CK(forward_rate_from_zero(0.0, 0.03, 2.0, 0.035, 0.0), 0.03500000000000003, 1e-12, 1e-300);
  CK(forward_rate_from_zero(2.0, 0.04, 5.0, 0.045, 2.0), 0.04834013975960705, 1e-12, 1e-300);
  CHECK_NAN(forward_rate_from_zero(3.0, 0.03, 2.0, 0.035, 0.0));
}

TEST(fra_rate) {
  CK(fra_rate(1.0, 0.05, 2.0, 0.06), 0.0666666666666667, 1e-09, 1e-300);
  CK(fra_rate(1.0, 0.05, 2.0, 0.06), 0.06666666666666665, 1e-13, 1e-300);
  CK(fra_rate(0.25, 0.03, 0.5, 0.035), 0.03970223325062072, 1e-13, 1e-300);
  CK(fra_rate(0.0, 0.03, 1.0, 0.04), 0.040000000000000036, 1e-13, 1e-300);
  CHECK_NAN(fra_rate(1.0, 0.05, 1.0, 0.06));
}

TEST(fra_value) {
  CK(fra_value(1000000.0, 0.05, 0.0666666666666667, 0.5, 0.95), 7916.666666666677, 1e-12, 1e-09);
  CK(fra_value(1000000.0, 0.07, 0.065, 1.0, 0.9), -4500.000000000005, 1e-12, 1e-09);
  CK(fra_value(1000000.0, 0.05, 0.05, 0.5, 0.95), 0.0, 1e-12, 1e-09);
  CHECK_NAN(fra_value(1000000.0, 0.05, 0.06, 0.0, 0.95));
}

TEST(bootstrap_discount_factors) {
  chk_vec(bootstrap_discount_factors(V{0.02, 0.025, 0.03, 0.032}, 1), (V{0.9803921568627451, 0.9516977522716404, 0.9145993230349208, 0.880722814506378}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{0.02, 0.025, 0.03, 0.032}, 2), (V{0.9900990099009901, 0.9754308764209755, 0.956174435177508, 0.9382408768267799}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{0.05}, 1), (V{0.9523809523809523}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{0.04, 0.04, 0.04}, 4), (V{0.9900990099009901, 0.9802960494069208, 0.9705901479276445}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{}, 1), (V{}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{0.02, NaN}, 1), (V{NaN, NaN}), 1e-13, 1e-15);
  chk_vec(bootstrap_discount_factors(V{0.02, 0.025, 0.03, 0.032}, 0), (V{}), 1e-13, 1e-15);
}

TEST(bootstrap_zero_rates) {
  chk_vec(bootstrap_zero_rates(V{0.02, 0.025, 0.03, 0.032}, 1, 0.0), (V{0.01980262729617973, 0.0247538908550477, 0.02975640264485867, 0.03175308213426179}), 1e-12, 1e-15);
  chk_vec(bootstrap_zero_rates(V{0.02, 0.025, 0.03, 0.032}, 1, 1.0), (V{0.020000000000000018, 0.025062812145782987, 0.030203548525386648, 0.03226258975926766}), 1e-12, 1e-15);
  chk_vec(bootstrap_zero_rates(V{0.02, 0.025, 0.03, 0.032}, 2, 2.0), (V{0.020000000000000018, 0.025031328078469084, 0.030100881001178248, 0.03212962947608}), 1e-12, 1e-15);
  chk_vec(bootstrap_zero_rates(V{0.05}, 1, 0.0), (V{0.04879016416943204}), 1e-12, 1e-15);
  chk_vec(bootstrap_zero_rates(V{}, 1, 0.0), (V{}), 1e-12, 1e-15);
  chk_vec(bootstrap_zero_rates(V{0.02, NaN}, 1, 0.0), (V{NaN, NaN}), 1e-12, 1e-15);
}

TEST(discount_factors_from_zeros) {
  chk_vec(discount_factors_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0), (V{0.9900498337491681, 0.9753099120283326, 0.9417645335842487, 0.8394570207692074}), 1e-13, 1e-300);
  chk_vec(discount_factors_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.0), (V{0.9901475429766743, 0.9756097560975611, 0.9425959091337544, 0.8419731668585242}), 1e-13, 1e-300);
  chk_vec(discount_factors_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 2.0), (V{0.9900990099009901, 0.9754610577655846, 0.9421842302867243, 0.840728598994271}), 1e-13, 1e-300);
  chk_vec(discount_factors_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03}, 0.0), (V{}), 1e-13, 1e-300);
  chk_vec(discount_factors_from_zeros(V{}, V{}, 0.0), (V{}), 1e-13, 1e-300);
  chk_vec(discount_factors_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, NaN, 0.03, 0.035}, 0.0), (V{0.9900498337491681, NaN, 0.9417645335842487, 0.8394570207692074}), 1e-13, 1e-300);
}

TEST(zero_rates_from_discount_factors) {
  chk_vec(zero_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94, 0.84}, 0.0), (V{0.020100671707003012, 0.02531780798429, 0.030937701859043727, 0.03487067742895555}), 1e-13, 1e-300);
  chk_vec(zero_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94, 0.84}, 1.0), (V{0.02030405060708107, 0.025641025641025772, 0.0314212462587935, 0.03548578845590522}), 1e-13, 1e-300);
  chk_vec(zero_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94}, 0.0), (V{}), 1e-13, 1e-300);
  chk_vec(zero_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, -0.975, 0.94, 0.84}, 0.0), (V{0.020100671707003012, NaN, 0.030937701859043727, 0.03487067742895555}), 1e-13, 1e-300);
}

TEST(forward_rates_from_discount_factors) {
  chk_vec(forward_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94, 0.84}, 0.0), (V{0.020100671707003012, 0.03053494426157676, 0.03655759573379773, 0.0374926611422301}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94, 0.84}, 1.0), (V{0.02030405060708107, 0.031005917159763197, 0.037234042553191626, 0.03820437781960195}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_discount_factors(V{0.5, 1.0, 2.0, 5.0}, V{0.99, 0.975, 0.94, 0.84}, 2.0), (V{0.020202020202020332, 0.03076923076923066, 0.03689375525891547, 0.03784629235828474}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_discount_factors(V{1.0, 1.0, 2.0}, V{0.9, 0.9, 0.8}, 0.0), (V{NaN, NaN, NaN}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_discount_factors(V{0.5, 1.0}, V{0.99}, 0.0), (V{}), 1e-12, 1e-300);
}

TEST(forward_rates_from_zeros) {
  chk_vec(forward_rates_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0), (V{0.019999999999999785, 0.03000000000000034, 0.035000000000000024, 0.03833333333333334}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.0), (V{0.020000000000000018, 0.03002450980392135, 0.03502439024390247, 0.03834681043010324}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_zeros(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 4.0), (V{0.019999999999999574, 0.03000621890547439, 0.03500621118012415, 0.03833677923284373}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_zeros(V{1.0, 2.0, 3.0}, V{0.03, 0.03, 0.03}, 0.0), (V{0.03000000000000008, 0.029999999999999864, 0.03000000000000008}), 1e-12, 1e-300);
  chk_vec(forward_rates_from_zeros(V{0.5, 1.0}, V{0.03}, 0.0), (V{}), 1e-12, 1e-300);
}

TEST(zero_rate_interp) {
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.5, 0), 0.0275, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.5, 1), 0.028333333333333332, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.5, 2), 0.028179347826086956, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.5, 3), 0.028024475524475526, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 3.7, 1), 0.03382882882882883, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 3.7, 2), 0.03352195652173913, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 0.25, 2), 0.02, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 9.0, 3), 0.035, 1e-11, 1e-300);
  CK(zero_rate_interp(V{1.0, 2.0}, V{0.02, 0.03}, 1.5, 2), 0.025, 1e-11, 1e-300);
  CK(zero_rate_interp(V{1.0, 2.0}, V{0.02, 0.03}, 1.5, 3), 0.025, 1e-11, 1e-300);
  CK(zero_rate_interp(V{1.0}, V{0.02}, 3.0, 1), 0.02, 1e-11, 1e-300);
  CHECK_NAN(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, -1.0, 0));
  CHECK_NAN(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, 1.0, 7));
  CHECK_NAN(zero_rate_interp(V{2.0, 1.0}, V{0.02, 0.03}, 1.5, 0));
  CHECK_NAN(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0}, V{0.02, 0.025, 0.03, 0.035}, NaN, 0));
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0, 10.0}, V{0.02, 0.031, 0.029, 0.04, 0.038}, 3.0, 3), 0.03185185185185185, 1e-11, 1e-300);
  CK(zero_rate_interp(V{0.5, 1.0, 2.0, 5.0, 10.0}, V{0.02, 0.031, 0.029, 0.04, 0.038}, 3.0, 2), 0.027589703486477685, 1e-11, 1e-300);
}

TEST(nelson_siegel_rate) {
  CK(nelson_siegel_rate(0.0, 0.05, -0.02, 0.01, 2.0), 0.03, 1e-12, 1e-300);
  CK(nelson_siegel_rate(5.0, 0.05, -0.02, 0.01, 2.0), 0.04550749000825661, 1e-12, 1e-300);
  CK(nelson_siegel_rate(0.0, 0.05, -0.02, 0.01, 2.0), 0.030000000000000002, 1e-12, 1e-300);
  CK(nelson_siegel_rate(1e-09, 0.05, -0.02, 0.01, 2.0), 0.030000000007500003, 1e-12, 1e-300);
  CK(nelson_siegel_rate(30.0, 0.05, -0.02, 0.01, 2.0), 0.04933333047824501, 1e-12, 1e-300);
  CK(nelson_siegel_rate(2.0, 0.04, 0.01, -0.03, 1.5), 0.0368618712152077, 1e-12, 1e-300);
  CHECK_NAN(nelson_siegel_rate(-1.0, 0.05, -0.02, 0.01, 2.0));
  CHECK_NAN(nelson_siegel_rate(1.0, 0.05, -0.02, 0.01, 0.0));
}

TEST(nelson_siegel_forward) {
  CK(nelson_siegel_forward(5.0, 0.05, -0.02, 0.01, 2.0), 0.0504104249931195, 1e-12, 1e-300);
  CK(nelson_siegel_forward(0.0, 0.05, -0.02, 0.01, 2.0), 0.030000000000000002, 1e-12, 1e-300);
  CK(nelson_siegel_forward(2.0, 0.04, 0.01, -0.03, 1.5), 0.0320920858565282, 1e-12, 1e-300);
  CHECK_NAN(nelson_siegel_forward(-1.0, 0.05, -0.02, 0.01, 2.0));
}

TEST(nelson_siegel_loadings) {
  { auto r_ = nelson_siegel_loadings(5.0, 2.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 0.36716600055044046, 1e-12, 1e-300); CK(std::get<2>(r_), 0.2850810019265417, 1e-12, 1e-300); }
  { auto r_ = nelson_siegel_loadings(0.0, 2.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 1.0, 1e-12, 1e-300); CK(std::get<2>(r_), 0.0, 1e-12, 1e-300); }
  { auto r_ = nelson_siegel_loadings(0.5, 3.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 0.9211096506563152, 1e-12, 1e-300); CK(std::get<2>(r_), 0.0746279257657011, 1e-12, 1e-300); }
  { auto r_ = nelson_siegel_loadings(-1.0, 2.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); CHECK_NAN(std::get<2>(r_)); }
  { auto r_ = nelson_siegel_loadings(1.0, -2.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); CHECK_NAN(std::get<2>(r_)); }
}

TEST(svensson_rate) {
  CK(svensson_rate(5.0, 0.05, -0.02, 0.01, 0.015, 2.0, 8.0), 0.04863229429601599, 1e-12, 1e-300);
  CK(svensson_rate(0.0, 0.05, -0.02, 0.01, 0.015, 2.0, 8.0), 0.030000000000000002, 1e-12, 1e-300);
  CK(svensson_rate(10.0, 0.04, 0.01, -0.02, 0.03, 1.0, 5.0), 0.047910865652877443, 1e-12, 1e-300);
  CHECK_NAN(svensson_rate(1.0, 0.05, -0.02, 0.01, 0.015, 2.0, 0.0));
  CHECK_NAN(svensson_rate(-1.0, 0.05, -0.02, 0.01, 0.015, 2.0, 8.0));
}

TEST(svensson_loadings) {
  { auto r_ = svensson_loadings(5.0, 2.0, 8.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 0.36716600055044046, 1e-12, 1e-300); CK(std::get<2>(r_), 0.2850810019265417, 1e-12, 1e-300); CK(std::get<3>(r_), 0.20832028585062523, 1e-12, 1e-300); }
  { auto r_ = svensson_loadings(0.0, 2.0, 8.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 1.0, 1e-12, 1e-300); CK(std::get<2>(r_), 0.0, 1e-12, 1e-300); CK(std::get<3>(r_), 0.0, 1e-12, 1e-300); }
  { auto r_ = svensson_loadings(10.0, 1.0, 5.0); CK(std::get<0>(r_), 1.0, 1e-12, 1e-300); CK(std::get<1>(r_), 0.09999546000702375, 1e-12, 1e-300); CK(std::get<2>(r_), 0.09995006007726126, 1e-12, 1e-300); CK(std::get<3>(r_), 0.29699707514508095, 1e-12, 1e-300); }
  { auto r_ = svensson_loadings(1.0, 0.0, 5.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); CHECK_NAN(std::get<2>(r_)); CHECK_NAN(std::get<3>(r_)); }
}

TEST(nelson_siegel_fit) {
  { auto r_ = nelson_siegel_fit(V{0.25, 0.5, 1.0, 2.0, 3.0, 5.0, 7.0, 10.0, 20.0, 30.0}, V{0.0212, 0.0224, 0.0243, 0.0272, 0.0291, 0.0323, 0.0338, 0.0352, 0.0381, 0.0379}, 2.0); CK(std::get<0>(r_), 0.039554314473309156, 1e-08, 1e-12); CK(std::get<1>(r_), -0.019299094883359815, 1e-08, 1e-12); CK(std::get<2>(r_), -0.001092969705217631, 1e-08, 1e-12); }
  { auto r_ = nelson_siegel_fit(V{0.5, 2.0, 10.0}, V{0.02, 0.03, 0.04}, 2.0); CK(std::get<0>(r_), 0.04127859187095009, 1e-08, 1e-12); CK(std::get<1>(r_), -0.026542332683594825, 1e-08, 1e-12); CK(std::get<2>(r_), 0.020811909767780478, 1e-08, 1e-12); }
  { auto r_ = nelson_siegel_fit(V{0.5, 2.0}, V{0.02, 0.03}, 2.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); CHECK_NAN(std::get<2>(r_)); }
  { auto r_ = nelson_siegel_fit(V{0.5, 2.0, 10.0}, V{0.02, 0.03, 0.04}, 0.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); CHECK_NAN(std::get<2>(r_)); }
}

TEST(npv) {
  CK(npv(0.1, V{-100.0, 10.0, 10.0, 110.0}), 0.0, 1e-09, 1e-10);
  CK(npv(0.1, V{-100.0, 10.0, 10.0, 110.0}), -2.842170943040401e-14, 1e-12, 1e-10);
  CK(npv(0.08, V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 164.63539696786657, 1e-12, 1e-10);
  CK(npv(0.0, V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 400.0, 1e-12, 1e-10);
  CK(npv(-0.05, V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 587.7256927126098, 1e-12, 1e-10);
  CK(npv(0.1, V{250.0}), 250.0, 1e-12, 1e-10);
  CHECK_NAN(npv(0.1, V{}));
  CHECK_NAN(npv(-1.0, V{-100.0, 10.0, 10.0, 110.0}));
  CHECK_NAN(npv(0.1, V{-100.0, NaN, 100.0}));
}

TEST(npv_excel) {
  CK(npv_excel(0.1, V{-100.0, 10.0, 10.0, 110.0}), -2.842170943040401e-14, 1e-12, 1e-10);
  CK(npv_excel(0.08, V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 152.4401823776541, 1e-12, 1e-10);
  CK(npv_excel(-0.05, V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 618.6586239080103, 1e-12, 1e-10);
  CHECK_NAN(npv_excel(0.1, V{}));
}

TEST(pv_at_times) {
  CK(pv_at_times(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 0.5, 1.0, 2.5, 4.0}, 0.07, 1.0), 238.62430960781558, 1e-12, 1e-10);
  CK(pv_at_times(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 0.5, 1.0, 2.5, 4.0}, 0.07, 2.0), 236.12824728284158, 1e-12, 1e-10);
  CK(pv_at_times(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 0.5, 1.0, 2.5, 4.0}, 0.07, 0.0), 233.52441151539807, 1e-12, 1e-10);
  CHECK_NAN(pv_at_times(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 1.0}, 0.07, 1.0));
  CHECK_NAN(pv_at_times(V{}, V{}, 0.07, 1.0));
}

TEST(xnpv) {
  CK(xnpv(0.09, V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0, 39859.0, 39904.0}), 2086.6476020315354, 1e-09, 1e-10);
  CK(xnpv(0.09, V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0, 39859.0, 39904.0}), 2086.647602031535, 1e-12, 1e-10);
  CK(xnpv(0.05, V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 90.0, 200.0, 400.0, 730.0}), 341.2341464154463, 1e-12, 1e-10);
  CK(xnpv(0.0, V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 90.0, 200.0, 400.0, 730.0}), 400.0, 1e-12, 1e-10);
  CK(xnpv(-0.1, V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 90.0, 200.0, 400.0, 730.0}), 539.7786331422683, 1e-12, 1e-10);
  CHECK_NAN(xnpv(0.09, V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0}));
  CHECK_NAN(xnpv(-1.0, V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0, 39859.0, 39904.0}));
}

TEST(irr) {
  CK(irr(V{-100.0, 10.0, 10.0, 110.0}, 0.1), 0.1, 1e-09, 1e-10);
  CK(irr(V{-100.0, 10.0, 10.0, 110.0}, 0.1), 0.09999999999999942, 1e-09, 1e-10);
  CK(irr(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, 0.1), 0.15322137877181574, 1e-09, 1e-10);
  CK(irr(V{-5000.0, 1200.0, 1500.0, 1800.0, 2000.0, 1000.0}, 0.1), 0.15015750108420534, 1e-09, 1e-10);
  CK(irr(V{-1000.0, 100.0, 100.0, 100.0}, 0.1), -0.42441744383162994, 1e-09, 1e-10);
  CK(irr(V{-100.0, 230.0, -132.0}, 0.05), 0.10000000000000209, 1e-09, 1e-10);
  CK(irr(V{-100.0, 230.0, -132.0}, 0.16), 0.19999999999999774, 1e-09, 1e-10);
  CHECK_NAN(irr(V{100.0, 120.0}, 0.1));
  CHECK_NAN(irr(V{-100.0, -50.0}, 0.1));
  CHECK_NAN(irr(V{-100.0, NaN, 150.0}, 0.1));
  CK(irr(V{0.0, -100.0, 50.0, 80.0}, 0.1), 0.17870878105033539, 1e-09, 1e-10);
  CK(irr(V{-100.0, 60.0, 60.0, 0.0, 0.0}, 0.1), 0.1306623862918075, 1e-09, 1e-10);
}

TEST(xirr) {
  CK(xirr(V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0, 39859.0, 39904.0}, 0.1), 0.3733625335188314, 1e-07, 1e-10);
  CK(xirr(V{-10000.0, 2750.0, 4250.0, 3250.0, 2750.0}, V{39448.0, 39508.0, 39751.0, 39859.0, 39904.0}, 0.1), 0.3733625335188313, 1e-09, 1e-10);
  CK(xirr(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 90.0, 200.0, 400.0, 730.0}, 0.1), 0.5024907198271048, 1e-09, 1e-10);
  CK(xirr(V{-5000.0, 1200.0, 1500.0, 1800.0, 2000.0, 1000.0}, V{0.0, 100.0, 250.0, 600.0, 900.0, 1500.0}, 0.1), 0.2867891474878745, 1e-09, 1e-10);
  CK(xirr(V{-100.0, 110.0}, V{0.0, 365.0}, 0.1), 0.09999999999999994, 1e-09, 1e-10);
  CHECK_NAN(xirr(V{100.0, 110.0}, V{0.0, 365.0}, 0.1));
  CHECK_NAN(xirr(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, V{0.0, 90.0, 200.0}, 0.1));
}

TEST(mirr) {
  CK(mirr(V{-120000.0, 39000.0, 30000.0, 21000.0, 37000.0, 46000.0}, 0.1, 0.12), 0.126094, 1e-05, 1e-300);
  CK(mirr(V{-120000.0, 39000.0, 30000.0, 21000.0, 37000.0, 46000.0}, 0.1, 0.12), 0.1260941303659051, 1e-12, 1e-300);
  CK(mirr(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, 0.08, 0.08), 0.12194418474962232, 1e-12, 1e-300);
  CK(mirr(V{-100.0, 10.0, 10.0, 110.0}, 0.1, 0.1), 0.10000000000000009, 1e-12, 1e-300);
  CK(mirr(V{-100.0, 230.0, -132.0}, 0.05, 0.1), 0.07304433673861377, 1e-12, 1e-300);
  CHECK_NAN(mirr(V{100.0, 50.0}, 0.1, 0.1));
  CHECK_NAN(mirr(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, -1.0, 0.1));
}

TEST(payback_period) {
  CK(payback_period(V{-1000.0, 300.0, 400.0, 500.0, 200.0}), 2.6, 1e-13, 1e-13);
  CK(payback_period(V{-5000.0, 1200.0, 1500.0, 1800.0, 2000.0, 1000.0}), 3.25, 1e-13, 1e-13);
  CHECK_NAN(payback_period(V{-100.0, 30.0, 30.0}));
  CK(payback_period(V{-100.0, 100.0}), 1.0, 1e-13, 1e-13);
  CK(payback_period(V{50.0, -10.0}), 0.0, 1e-13, 1e-13);
  CHECK_NAN(payback_period(V{-100.0, NaN, 200.0}));
  CHECK_NAN(payback_period(V{}));
}

TEST(discounted_payback_period) {
  CK(discounted_payback_period(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, 0.1), 3.154000000000001, 1e-13, 1e-13);
  CK(discounted_payback_period(V{-5000.0, 1200.0, 1500.0, 1800.0, 2000.0, 1000.0}, 0.08), 3.7985952000000003, 1e-13, 1e-13);
  CK(discounted_payback_period(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, 0.0), 2.6, 1e-13, 1e-13);
  CHECK_NAN(discounted_payback_period(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, 0.5));
  CHECK_NAN(discounted_payback_period(V{-100.0, 30.0, 30.0}, 0.1));
  CHECK_NAN(discounted_payback_period(V{-1000.0, 300.0, 400.0, 500.0, 200.0}, -1.0));
}

TEST(annuity_factor) {
  CK(annuity_factor(0.05, 10.0, 0.0), 7.721734929184812, 1e-09, 1e-300);
  CK(annuity_factor(0.05, 10.0, 0.0), 7.721734929184818, 1e-13, 1e-300);
  CK(annuity_factor(0.05, 10.0, 1.0), 8.10782167564406, 1e-13, 1e-300);
  CK(annuity_factor(0.0, 10.0, 0.0), 10.0, 1e-13, 1e-300);
  CK(annuity_factor(-0.02, 5.0, 0.0), 5.314580853772433, 1e-13, 1e-300);
  CK(annuity_factor(0.05, 0.0, 0.0), 0.0, 1e-13, 1e-300);
  CHECK_NAN(annuity_factor(0.05, 10.0, 2.0));
}

TEST(annuity_fv) {
  CK(annuity_fv(0.005, 10.0, -200.0, -500.0, 1.0), 2581.4033740601362, 1e-06, 1e-09);
  CK(annuity_fv(0.005, 10.0, -200.0, -500.0, 1.0), 2581.4033740601776, 1e-11, 1e-09);
  CK(annuity_fv(0.05, 10.0, -1000.0, 0.0, 0.0), 12577.892535548832, 1e-11, 1e-09);
  CK(annuity_fv(0.05, 10.0, -1000.0, 0.0, 1.0), 13206.787162326274, 1e-11, 1e-09);
  CK(annuity_fv(0.0, 10.0, -1000.0, -500.0, 0.0), 10500.0, 1e-11, 1e-09);
  CK(annuity_fv(0.05, 7.5, -1000.0, 200.0, 0.0), 8548.60773236469, 1e-11, 1e-09);
  CK(annuity_fv(0.05, 0.0, -1000.0, 300.0, 0.0), -300.0, 1e-11, 1e-09);
  CHECK_NAN(annuity_fv(0.05, 10.0, -1000.0, 0.0, 3.0));
  CHECK_NAN(annuity_fv(NaN, 10.0, -1000.0, 0.0, 0.0));
}

TEST(annuity_pv) {
  CK(annuity_pv(0.006666666666666667, 240.0, 500.0, 0.0, 0.0), -59777.14585118777, 1e-08, 1e-09);
  CK(annuity_pv(0.006666666666666667, 240.0, 500.0, 0.0, 0.0), -59777.14585118846, 1e-11, 1e-09);
  CK(annuity_pv(0.05, 10.0, 1000.0, 0.0, 1.0), -8107.821675644053, 1e-11, 1e-09);
  CK(annuity_pv(0.05, 10.0, 1000.0, 5000.0, 0.0), -10791.301196888608, 1e-11, 1e-09);
  CK(annuity_pv(0.0, 10.0, 1000.0, 500.0, 0.0), -10500.0, 1e-11, 1e-09);
  CK(annuity_pv(0.04, 6.5, 100.0, 0.0, 0.0), -562.5821208779614, 1e-11, 1e-09);
  CHECK_NAN(annuity_pv(0.05, 10.0, 1000.0, 0.0, 2.0));
}

TEST(annuity_pmt) {
  CK(annuity_pmt(0.004166666666666667, 360.0, 200000.0, 0.0, 0.0), -1073.6432460242788, 1e-09, 1e-09);
  CK(annuity_pmt(0.004166666666666667, 360.0, 200000.0, 0.0, 0.0), -1073.6432460242747, 1e-11, 1e-09);
  CK(annuity_pmt(0.004166666666666667, 360.0, 200000.0, 0.0, 1.0), -1069.1882947959582, 1e-11, 1e-09);
  CK(annuity_pmt(0.06, 10.0, 10000.0, -2000.0, 0.0), -1206.9436657630708, 1e-11, 1e-09);
  CK(annuity_pmt(0.0, 12.0, 1200.0, 0.0, 0.0), -100.0, 1e-11, 1e-09);
  CK(annuity_pmt(0.04, 5.5, 5000.0, 0.0, 0.0), -1030.7463265463443, 1e-11, 1e-09);
  CHECK_NAN(annuity_pmt(0.05, 0.0, 1000.0, 0.0, 0.0));
  CHECK_NAN(annuity_pmt(0.05, 10.0, 1000.0, 0.0, 5.0));
}

TEST(annuity_nper) {
  CK(annuity_nper(0.01, -100.0, -1000.0, 10000.0, 1.0), 59.67386567429457, 1e-08, 1e-09);
  CK(annuity_nper(0.01, -100.0, -1000.0, 10000.0, 1.0), 59.67386567429458, 1e-09, 1e-09);
  CK(annuity_nper(0.01, -200.0, 5000.0, 0.0, 0.0), 28.9118097374808, 1e-09, 1e-09);
  CK(annuity_nper(0.0, -100.0, 1000.0, 0.0, 0.0), 10.0, 1e-09, 1e-09);
  CHECK_NAN(annuity_nper(0.01, -40.0, 5000.0, 0.0, 0.0));
  CHECK_NAN(annuity_nper(0.01, 100.0, 1000.0, 0.0, 0.0));
  CK(annuity_nper(0.05, -100.0, 1000.0, -500.0, 1.0), 7.679692327745093, 1e-09, 1e-09);
}

TEST(annuity_rate) {
  CK(annuity_rate(48.0, -200.0, 8000.0, 0.0, 0.0, 0.1), 0.007701472488246008, 1e-07, 1e-10);
  CK(annuity_rate(48.0, -200.0, 8000.0, 0.0, 0.0, 0.1), 0.007701472488197636, 1e-08, 1e-10);
  CK(annuity_rate(360.0, -1073.64, 200000.0, 0.0, 0.0, 0.1), 0.0041666445363399696, 1e-08, 1e-10);
  CK(annuity_rate(10.0, -1000.0, 7000.0, 0.0, 1.0, 0.1), 0.08980510311000778, 1e-08, 1e-10);
  CK(annuity_rate(10.0, -1000.0, 12000.0, 0.0, 0.0, 0.1), -0.03184634631530314, 1e-08, 1e-10);
  CK(annuity_rate(5.0, 0.0, -1000.0, 1500.0, 0.0, 0.1), 0.08447177119769855, 1e-08, 1e-10);
  CK(annuity_rate(6.5, -100.0, 550.0, 0.0, 0.0, 0.1), 0.046546542027808765, 1e-08, 1e-10);
  CHECK_NAN(annuity_rate(10.0, 100.0, 1000.0, 0.0, 0.0, 0.1));
  CHECK_NAN(annuity_rate(0.0, -100.0, 1000.0, 0.0, 0.0, 0.1));
}

TEST(annuity_ipmt) {
  CK(annuity_ipmt(0.008333333333333333, 1.0, 36.0, 8000.0, 0.0, 0.0), -66.66666666666667, 1e-09, 1e-08);
  CK(annuity_ipmt(0.008333333333333333, 1.0, 36.0, 8000.0, 0.0, 0.0), -66.66666666666667, 1e-10, 1e-08);
  CK(annuity_ipmt(0.008333333333333333, 12.0, 36.0, 8000.0, 0.0, 0.0), -48.36527053109574, 1e-10, 1e-08);
  CK(annuity_ipmt(0.008333333333333333, 36.0, 36.0, 8000.0, 0.0, 0.0), -2.133367748352972, 1e-10, 1e-08);
  CK(annuity_ipmt(0.008333333333333333, 1.0, 36.0, 8000.0, 0.0, 1.0), -0.0, 1e-10, 1e-08);
  CK(annuity_ipmt(0.008333333333333333, 5.0, 36.0, 8000.0, 0.0, 1.0), -59.706527584899774, 1e-10, 1e-08);
  CK(annuity_ipmt(0.06, 3.0, 10.0, 10000.0, -2000.0, 0.0), -524.9817629116844, 1e-10, 1e-08);
  CHECK_NAN(annuity_ipmt(0.008333333333333333, 0.0, 36.0, 8000.0, 0.0, 0.0));
  CHECK_NAN(annuity_ipmt(0.008333333333333333, 37.0, 36.0, 8000.0, 0.0, 0.0));
}

TEST(annuity_ppmt) {
  CK(annuity_ppmt(0.008333333333333333, 1.0, 24.0, 2000.0, 0.0, 0.0), -75.62318600836, 1e-08, 1e-08);
  CK(annuity_ppmt(0.008333333333333333, 1.0, 24.0, 2000.0, 0.0, 0.0), -75.62318600836626, 1e-10, 1e-08);
  CK(annuity_ppmt(0.008333333333333333, 24.0, 24.0, 2000.0, 0.0, 0.0), -91.52712661986736, 1e-10, 1e-08);
  CK(annuity_ppmt(0.008333333333333333, 1.0, 24.0, 2000.0, 0.0, 1.0), -91.52712661986737, 1e-10, 1e-08);
  CK(annuity_ppmt(0.008333333333333333, 7.0, 24.0, 2000.0, 0.0, 1.0), -78.82710765413606, 1e-10, 1e-08);
  CK(annuity_ppmt(0.06, 3.0, 10.0, 10000.0, -2000.0, 0.0), -681.9619028513864, 1e-10, 1e-08);
  CHECK_NAN(annuity_ppmt(0.008333333333333333, 25.0, 24.0, 2000.0, 0.0, 0.0));
}

TEST(annuity_cumipmt) {
  CK(annuity_cumipmt(0.0075, 360.0, 125000.0, 13, 24, 0.0), -11135.232130750845, 1e-08, 1e-07);
  CK(annuity_cumipmt(0.0075, 360.0, 125000.0, 13, 24, 0.0), -11135.23213075083, 1e-10, 1e-07);
  CK(annuity_cumipmt(0.0075, 360.0, 125000.0, 1, 1, 0.0), -937.5, 1e-10, 1e-07);
  CK(annuity_cumipmt(0.0075, 360.0, 125000.0, 1, 360, 0.0), -237080.17762514204, 1e-10, 1e-07);
  CK(annuity_cumipmt(0.0075, 60.0, 20000.0, 3, 10, 1.0), -1102.413173842078, 1e-10, 1e-07);
  CHECK_NAN(annuity_cumipmt(0.0075, 60.0, 20000.0, 0, 10, 0.0));
  CHECK_NAN(annuity_cumipmt(0.0075, 60.0, 20000.0, 10, 70, 0.0));
}

TEST(annuity_cumprinc) {
  CK(annuity_cumprinc(0.0075, 360.0, 125000.0, 13, 24, 0.0), -934.1071234208765, 1e-08, 1e-07);
  CK(annuity_cumprinc(0.0075, 360.0, 125000.0, 13, 24, 0.0), -934.1071234209966, 1e-10, 1e-07);
  CK(annuity_cumprinc(0.0075, 360.0, 125000.0, 1, 1, 0.0), -68.27827118098548, 1e-10, 1e-07);
  CK(annuity_cumprinc(0.0075, 360.0, 125000.0, 1, 360, 0.0), -125000.00000001272, 1e-10, 1e-07);
  CK(annuity_cumprinc(0.0075, 60.0, 20000.0, 3, 10, 1.0), -2194.1990705416883, 1e-10, 1e-07);
  CHECK_NAN(annuity_cumprinc(0.0075, 60.0, 20000.0, 61, 62, 0.0));
}

TEST(loan_payment) {
  CK(loan_payment(200000.0, 0.005, 360.0), 1199.1010503234, 1e-08, 1e-300);
  CK(loan_payment(200000.0, 0.005, 360.0), 1199.1010503054877, 1e-11, 1e-300);
  CK(loan_payment(10000.0, 0.01, 24.0), 470.7347222326472, 1e-11, 1e-300);
  CK(loan_payment(10000.0, 0.0, 24.0), 416.6666666666667, 1e-11, 1e-300);
  CK(loan_payment(10000.0, 0.01, 7.5), 1390.6107820560603, 1e-11, 1e-300);
  CK(loan_payment(10000.0, -0.002, 12.0), 822.5397616123562, 1e-11, 1e-300);
  CHECK_NAN(loan_payment(10000.0, 0.01, 0.0));
  CHECK_NAN(loan_payment(NaN, 0.01, 12.0));
}

TEST(loan_balance) {
  CK(loan_balance(200000.0, 0.005, 360.0, 60.0), 186108.713645638, 1e-09, 0.0001);
  CK(loan_balance(200000.0, 0.005, 360.0, 0.0), 200000.0, 1e-09, 0.0001);
  CK(loan_balance(200000.0, 0.005, 360.0, 360.0), -8.888491720426828e-09, 1e-09, 0.0001);
  CK(loan_balance(10000.0, 0.0, 10.0, 4.0), 6000.0, 1e-09, 0.0001);
  CK(loan_balance(10000.0, 0.01, 24.0, 7.5), 7127.447504800531, 1e-09, 0.0001);
  CHECK_NAN(loan_balance(10000.0, 0.01, 24.0, 25.0));
  CHECK_NAN(loan_balance(10000.0, 0.01, 24.0, -1.0));
}

TEST(loan_principal_paid) {
  CK(loan_principal_paid(200000.0, 0.005, 360.0, 60.0), 13891.286354362004, 1e-09, 0.0001);
  CK(loan_principal_paid(10000.0, 0.01, 24.0, 12.0), 4701.844231812293, 1e-09, 0.0001);
  CK(loan_principal_paid(10000.0, 0.01, 24.0, 24.0), 10000.000000000004, 1e-09, 0.0001);
  CHECK_NAN(loan_principal_paid(10000.0, 0.01, 24.0, 30.0));
}

TEST(loan_interest_paid) {
  CK(loan_interest_paid(200000.0, 0.005, 360.0, 60.0), 58054.77666396726, 1e-09, 0.0001);
  CK(loan_interest_paid(10000.0, 0.01, 24.0, 12.0), 946.9724349794733, 1e-09, 0.0001);
  CK(loan_interest_paid(10000.0, 0.01, 24.0, 24.0), 1297.6333335835297, 1e-09, 0.0001);
  CHECK_NAN(loan_interest_paid(10000.0, 0.01, 24.0, 30.0));
}

TEST(loan_total_interest) {
  CK(loan_total_interest(200000.0, 0.005, 360.0), 231676.37810997554, 1e-09, 0.0001);
  CK(loan_total_interest(10000.0, 0.01, 24.0), 1297.6333335835334, 1e-09, 0.0001);
  CK(loan_total_interest(10000.0, 0.0, 24.0), 0.0, 1e-09, 0.0001);
  CHECK_NAN(loan_total_interest(10000.0, 0.01, 0.0));
}

TEST(loan_payoff_periods) {
  CK(loan_payoff_periods(10000.0, 0.01, 500.0), 22.425741878036437, 1e-11, 1e-300);
  CHECK_NAN(loan_payoff_periods(10000.0, 0.01, 100.0));
  CHECK_NAN(loan_payoff_periods(10000.0, 0.01, 90.0));
  CK(loan_payoff_periods(10000.0, 0.0, 400.0), 25.0, 1e-11, 1e-300);
  CHECK_NAN(loan_payoff_periods(0.0, 0.01, 100.0));
  CHECK_NAN(loan_payoff_periods(10000.0, 0.01, -5.0));
}

TEST(amortization_schedule) {
  chk_mat(amortization_schedule(1000.0, 0.01, 3), 3, 5, (V{1.0, 340.0221114814692, 10.0, 330.0221114814692, 669.9778885185308, 2.0, 340.0221114814692, 6.699778885185308, 333.3223325962839, 336.6555559222469, 3.0, 340.0221114814692, 3.366555559222469, 336.6555559222467, 0.0}), 1e-10, 1e-08);
  chk_mat(amortization_schedule(200000.0, 0.005, 6), 6, 5, (V{1.0, 33919.09112882143, 1000.0, 32919.09112882143, 167080.90887117857, 2.0, 33919.09112882143, 835.4045443558929, 33083.68658446553, 133997.22228671305, 3.0, 33919.09112882143, 669.9861114335653, 33249.10501738786, 100748.11726932519, 4.0, 33919.09112882143, 503.74058634662595, 33415.3505424748, 67332.76672685039, 5.0, 33919.09112882143, 336.66383363425194, 33582.427295187175, 33750.33943166321, 6.0, 33919.09112882143, 168.75169715831606, 33750.33943166311, 0.0}), 1e-10, 1e-08);
  chk_mat(amortization_schedule(5000.0, 0.0, 4), 4, 5, (V{1.0, 1250.0, 0.0, 1250.0, 3750.0, 2.0, 1250.0, 0.0, 1250.0, 2500.0, 3.0, 1250.0, 0.0, 1250.0, 1250.0, 4.0, 1250.0, 0.0, 1250.0, 0.0}), 1e-10, 1e-08);
  chk_mat(amortization_schedule(1000.0, 0.01, 1), 1, 5, (V{1.0, 1010.0, 10.0, 1000.0, 0.0}), 1e-10, 1e-08);
  chk_mat(amortization_schedule(1000.0, 0.01, 0), 0, 0, (V{}), 1e-10, 1e-08);
  chk_mat(amortization_schedule(NaN, 0.01, 2), 2, 5, (V{NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN, NaN}), 1e-10, 1e-08);
}

TEST(swap_annuity) {
  CK(swap_annuity(V{0.97, 0.94, 0.905, 0.87, 0.835}, 1.0), 4.52, 1e-13, 1e-300);
  CK(swap_annuity(V{0.97, 0.94, 0.905, 0.87, 0.835}, 0.5), 2.26, 1e-13, 1e-300);
  CK(swap_annuity(V{0.98}, 1.0), 0.98, 1e-13, 1e-300);
  CHECK_NAN(swap_annuity(V{}, 1.0));
  CHECK_NAN(swap_annuity(V{0.97, 0.94, 0.905, 0.87, 0.835}, 0.0));
}

TEST(swap_par_rate) {
  CK(swap_par_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 1.0), 0.03650442477876107, 1e-13, 1e-300);
  CK(swap_par_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 0.5), 0.07300884955752214, 1e-13, 1e-300);
  CK(swap_par_rate(V{0.98}, 1.0), 0.02040816326530614, 1e-13, 1e-300);
  CHECK_NAN(swap_par_rate(V{}, 1.0));
  CHECK_NAN(swap_par_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, -1.0));
}

TEST(forward_swap_rate) {
  CK(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 0, 1.0), 0.03650442477876107, 1e-13, 1e-300);
  CK(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 2, 1.0), 0.04022988505747126, 1e-13, 1e-300);
  CK(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 4, 1.0), 0.0419161676646707, 1e-13, 1e-300);
  CK(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 2, 0.5), 0.08045977011494251, 1e-13, 1e-300);
  CHECK_NAN(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, 5, 1.0));
  CHECK_NAN(forward_swap_rate(V{0.97, 0.94, 0.905, 0.87, 0.835}, -1, 1.0));
  CHECK_NAN(forward_swap_rate(V{}, 0, 1.0));
}

TEST(swap_value) {
  CK(swap_value(1000000.0, 0.03, V{0.97, 0.94, 0.905, 0.87, 0.835}, 1.0, true), 29400.00000000003, 1e-11, 1e-07);
  CK(swap_value(1000000.0, 0.03, V{0.97, 0.94, 0.905, 0.87, 0.835}, 1.0, false), -29400.00000000003, 1e-11, 1e-07);
  CK(swap_value(1000000.0, 0.0645, V{0.97, 0.94, 0.905, 0.87, 0.835}, 1.0, true), -126539.99999999997, 1e-11, 1e-07);
  CK(swap_value(1000000.0, 0.03, V{0.97, 0.94, 0.905, 0.87, 0.835}, 0.5, true), 97200.00000000003, 1e-11, 1e-07);
  CHECK_NAN(swap_value(1000000.0, 0.03, V{}, 1.0, true));
}

TEST(fisher_nominal_rate) {
  CK(fisher_nominal_rate(0.03, 0.02), 0.0506, 1e-12, 1e-16);
  CK(fisher_nominal_rate(0.03, 0.02), 0.05059999999999998, 1e-14, 1e-16);
  CK(fisher_nominal_rate(0.0, 0.04), 0.040000000000000036, 1e-14, 1e-16);
  CK(fisher_nominal_rate(-0.01, 0.03), 0.01970000000000005, 1e-14, 1e-16);
  CHECK_NAN(fisher_nominal_rate(NaN, 0.02));
}

TEST(breakeven_inflation) {
  CK(breakeven_inflation(0.045, 0.02), 0.02450980392156854, 1e-13, 1e-16);
  CK(breakeven_inflation(0.03, 0.03), 0.0, 1e-13, 1e-16);
  CK(breakeven_inflation(0.02, 0.025), -0.004878048780487698, 1e-13, 1e-16);
  CHECK_NAN(breakeven_inflation(NaN, 0.02));
}

TEST(inflation_rate_from_index) {
  CK(inflation_rate_from_index(100.0, 125.0, 5.0), 0.04563955259127317, 1e-13, 1e-16);
  CK(inflation_rate_from_index(250.0, 300.0, 3.5), 0.05347252413814996, 1e-13, 1e-16);
  CK(inflation_rate_from_index(100.0, 100.0, 2.0), 0.0, 1e-13, 1e-16);
  CK(inflation_rate_from_index(100.0, 90.0, 2.0), -0.05131670194948623, 1e-13, 1e-16);
  CHECK_NAN(inflation_rate_from_index(0.0, 100.0, 2.0));
  CHECK_NAN(inflation_rate_from_index(100.0, 110.0, 0.0));
}

TEST(inflation_adjusted_value) {
  CK(inflation_adjusted_value(1000.0, 0.03, 10.0), 744.093914896725, 1e-13, 1e-300);
  CK(inflation_adjusted_value(1000.0, 0.0, 10.0), 1000.0, 1e-13, 1e-300);
  CK(inflation_adjusted_value(1000.0, -0.01, 5.0), 1051.5357128133503, 1e-13, 1e-300);
  CK(inflation_adjusted_value(1000.0, 0.03, -2.0), 1060.9, 1e-13, 1e-300);
  CHECK_NAN(inflation_adjusted_value(1000.0, -1.0, 2.0));
}

TEST(inflated_value) {
  CK(inflated_value(1000.0, 0.03, 10.0), 1343.9163793441223, 1e-13, 1e-300);
  CK(inflated_value(1000.0, 0.0, 10.0), 1000.0, 1e-13, 1e-300);
  CK(inflated_value(1000.0, -0.01, 5.0), 950.9900498999999, 1e-13, 1e-300);
  CK(inflated_value(50000.0, 0.025, 30.0), 104878.37895408929, 1e-13, 1e-300);
}

TEST(doubling_time_continuous) {
  CK(doubling_time_continuous(0.05), 13.862943611198904, 1e-14, 1e-300);
  CK(doubling_time_continuous(0.1), 6.931471805599452, 1e-14, 1e-300);
  CHECK_NAN(doubling_time_continuous(0.0));
  CHECK_NAN(doubling_time_continuous(-0.02));
}

TEST(rule_of_n) {
  CK(rule_of_n(6.0, 72.0), 12.0, 1e-14, 1e-300);
  CK(rule_of_n(6.0, 70.0), 11.666666666666666, 1e-14, 1e-300);
  CK(rule_of_n(4.0, 69.3), 17.325, 1e-14, 1e-300);
  CHECK_NAN(rule_of_n(0.0, 72.0));
  CHECK_NAN(rule_of_n(6.0, -1.0));
}

TEST(rule_of_72_em) {
  CK(rule_of_72_em(8.0), 9.0, 1e-14, 1e-300);
  CK(rule_of_72_em(2.0), 35.0, 1e-14, 1e-300);
  CK(rule_of_72_em(15.0), 4.955555555555555, 1e-14, 1e-300);
  CHECK_NAN(rule_of_72_em(0.0));
}


// Properties that tie the functions together (identities, not values copied from the implementation).
TEST(rates_identities) {
  // bootstrapped discount factors reprice every par bond at 1
  V par{0.02, 0.025, 0.03, 0.032, 0.035};
  for (long freq : {1L, 2L}) {
    V d = bootstrap_discount_factors(par, freq);
    double ann = 0.0;
    for (std::size_t k = 0; k < d.size(); ++k) {
      ann += d[k];
      CK(par[k] / freq * ann + d[k], 1.0, 1e-13, 1e-300);
    }
  }
  // the amortisation schedule closes
  Matrix s = amortization_schedule(12345.0, 0.007, 36);
  CK(s(35, 4), 0.0, 1e-12, 1e-8);
  double tot = 0.0;
  for (long k = 0; k < 36; ++k) tot += s(k, 3);
  CK(tot, 12345.0, 1e-12, 1e-300);
  // npv at the irr is zero
  V cf{-500.0, 120.0, 180.0, 260.0, 90.0};
  CK(npv(irr(cf), cf), 0.0, 1e-9, 1e-9);
  // forward swap rate with start 0 equals the par rate, and the par swap has zero value
  V d5{0.97, 0.94, 0.905, 0.87, 0.835};
  CK(forward_swap_rate(d5, 0, 1.0), swap_par_rate(d5, 1.0), 1e-14, 1e-300);
  CK(swap_value(1e6, swap_par_rate(d5, 1.0), d5, 1.0, true), 0.0, 1e-9, 1e-6);
  // type 1 annuity due payment = type 0 payment / (1 + r)
  CK(annuity_pmt(0.01, 24, 5000.0, 0.0, 1.0), annuity_pmt(0.01, 24, 5000.0, 0.0, 0.0) / 1.01, 1e-12, 1e-300);
  // forward rates compound back to the zero curve
  V t{0.5, 1.0, 2.0, 5.0}, z{0.02, 0.025, 0.03, 0.035};
  V f = forward_rates_from_zeros(t, z, 0.0);
  CK(f[0] * 0.5 + f[1] * 0.5 + f[2] * 1.0 + f[3] * 3.0, z[3] * 5.0, 1e-13, 1e-300);
}

#if 0
"""Independent numpy/scipy reference for tests/math/fin_rates_test.cpp (no code shared with the C++).
IRR uses polynomial roots (np.roots); XIRR/RATE with non-integer nper use a brentq scan on a different grid than the C++;
annuity / loan functions are defined by simulating the balance period by period and solving the (linear) terminal condition."""
import math
import numpy as np
from scipy import interpolate, optimize

NAN = float("nan")


def bad(*xs):
    return any(isinstance(x, float) and x != x for x in xs)


def growth(r, t, m):
    if m < 0 or bad(r, t, m):
        return NAN
    if m == 0:
        return math.exp(r * t)
    if 1 + r / m <= 0:
        return NAN
    return (1 + r / m) ** (m * t)


def rate_from_growth(g, t, m):
    if bad(g, t, m) or g <= 0 or t <= 0 or m < 0:
        return NAN
    if m == 0:
        return math.log(g) / t
    return m * (g ** (1.0 / (m * t)) - 1)


def rate_convert(r, m1, m2):
    if bad(r, m1, m2) or m1 < 0 or m2 < 0:
        return NAN
    g = growth(r, 1.0, m1)
    return rate_from_growth(g, 1.0, m2)


def effective_to_nominal(e, m):
    return rate_convert(e, 1.0, m)


def continuous_to_effective(r):
    return math.exp(r) - 1 if not bad(r) else NAN


def effective_to_continuous(e):
    return math.log1p(e) if (not bad(e) and e > -1) else NAN


def simple_to_compound_rate(s, t, m):
    if bad(s, t, m) or t <= 0:
        return NAN
    return rate_from_growth(1 + s * t, t, m)


def compound_to_simple_rate(r, t, m):
    if bad(r, t, m) or t <= 0:
        return NAN
    g = growth(r, t, m)
    return (g - 1) / t


def discount_factor(r, t, m):
    if bad(r, t, m) or t < 0:
        return NAN
    g = growth(r, t, m)
    return 1.0 / g if g == g else NAN


def discount_factor_simple(r, t):
    if bad(r, t) or t < 0 or 1 + r * t <= 0:
        return NAN
    return 1.0 / (1 + r * t)


def zero_rate_from_discount_factor(df, t, m):
    if bad(df, t, m) or df <= 0 or t <= 0:
        return NAN
    return rate_from_growth(1.0 / df, t, m)


def forward_rate_from_df(t1, d1, t2, d2, m):
    if bad(t1, d1, t2, d2, m) or t1 < 0 or t2 <= t1 or d1 <= 0 or d2 <= 0:
        return NAN
    return rate_from_growth(d1 / d2, t2 - t1, m)


def forward_rate_from_zero(t1, r1, t2, r2, m):
    if bad(t1, r1, t2, r2, m) or t1 < 0 or t2 <= t1:
        return NAN
    d1, d2 = discount_factor(r1, t1, m), discount_factor(r2, t2, m)
    return forward_rate_from_df(t1, d1, t2, d2, m)


def fra_rate(t1, r1, t2, r2):
    if bad(t1, r1, t2, r2) or t1 < 0 or t2 <= t1 or 1 + r1 * t1 <= 0 or 1 + r2 * t2 <= 0:
        return NAN
    return ((1 + r2 * t2) / (1 + r1 * t1) - 1) / (t2 - t1)


def fra_value(n, k, f, tau, df):
    if bad(n, k, f, tau, df) or tau <= 0:
        return NAN
    # value today of the payment tau*(F-K)/(1+F*tau) made at the start of the accrual period
    # equals N tau (F-K) DF(end); evaluated here through the start-date route: DF(start) = DF(end) (1 + F tau)
    df_start = df * (1 + f * tau)
    return n * tau * (f - k) / (1 + f * tau) * df_start


def bootstrap_discount_factors(y, freq):
    y = np.asarray(y, float)
    n = len(y)
    if n == 0 or freq < 1:
        return np.array([])
    if np.any(np.isnan(y)) or np.any(1 + y / freq <= 0):
        return np.full(n, NAN)
    d = []
    for k in range(n):
        c = y[k] / freq
        # par condition: 1 = c * sum_{j<=k} d_j + d_k
        d.append((1 - c * sum(d)) / (1 + c))
    return np.array(d)


def bootstrap_zero_rates(y, freq, m):
    d = bootstrap_discount_factors(y, freq)
    return np.array([zero_rate_from_discount_factor(x, (k + 1) / freq, m) for k, x in enumerate(d)])


def discount_factors_from_zeros(t, z, m):
    t, z = np.asarray(t, float), np.asarray(z, float)
    if len(t) != len(z):
        return np.array([])
    return np.array([discount_factor(a, b, m) for a, b in zip(z, t)])


def zero_rates_from_discount_factors(t, d, m):
    t, d = np.asarray(t, float), np.asarray(d, float)
    if len(t) != len(d):
        return np.array([])
    return np.array([zero_rate_from_discount_factor(a, b, m) for a, b in zip(d, t)])


def forward_rates_from_discount_factors(t, d, m):
    t, d = np.asarray(t, float), np.asarray(d, float)
    if len(t) != len(d) or len(t) == 0:
        return np.array([])
    ok = np.all(np.isfinite(t)) and np.all(np.diff(t) > 0) and t[0] > 0
    if not ok:
        return np.full(len(t), NAN)
    out = [zero_rate_from_discount_factor(d[0], t[0], m)]
    for i in range(1, len(t)):
        out.append(forward_rate_from_df(t[i - 1], d[i - 1], t[i], d[i], m))
    return np.array(out)


def forward_rates_from_zeros(t, z, m):
    t, z = np.asarray(t, float), np.asarray(z, float)
    if len(t) != len(z) or len(t) == 0:
        return np.array([])
    return forward_rates_from_discount_factors(t, discount_factors_from_zeros(t, z, m), m)


def zero_rate_interp(t, r, x, method):
    t, r = np.asarray(t, float), np.asarray(r, float)
    n = len(t)
    if n == 0 or len(r) != n or x != x or x < 0 or method not in (0, 1, 2, 3):
        return NAN
    if not np.all(np.isfinite(t)) or (n > 1 and not np.all(np.diff(t) > 0)) or not np.all(np.isfinite(r)):
        return NAN
    if x <= t[0]:
        return float(r[0])
    if x >= t[-1]:
        return float(r[-1])
    if method == 0:
        return float(np.interp(x, t, r))
    if method == 1:
        return float(np.interp(x, t, t * r) / x)
    if method == 2:
        return float(interpolate.CubicSpline(t, r, bc_type="natural")(x))
    return float(interpolate.PchipInterpolator(t, r)(x))


def _ns_loads(t, tau):
    x = t / tau
    if x < 1e-4:  # Taylor series of (1 - e^-x)/x avoids the cancellation
        l1 = 1 - x / 2 + x ** 2 / 6 - x ** 3 / 24 + x ** 4 / 120
    else:
        l1 = (1 - math.exp(-x)) / x
    return 1.0, l1, l1 - math.exp(-x)


def nelson_siegel_rate(t, b0, b1, b2, tau):
    if bad(t, b0, b1, b2, tau) or t < 0 or tau <= 0:
        return NAN
    a, b, c = _ns_loads(t, tau)
    return b0 * a + b1 * b + b2 * c


def nelson_siegel_forward(t, b0, b1, b2, tau):
    if bad(t, b0, b1, b2, tau) or t < 0 or tau <= 0:
        return NAN
    x = t / tau
    return b0 + b1 * math.exp(-x) + b2 * x * math.exp(-x)


def nelson_siegel_loadings(t, tau):
    if bad(t, tau) or t < 0 or tau <= 0:
        return (NAN, NAN, NAN)
    return _ns_loads(t, tau)


def svensson_rate(t, b0, b1, b2, b3, tau1, tau2):
    if bad(t, b0, b1, b2, b3, tau1, tau2) or t < 0 or tau1 <= 0 or tau2 <= 0:
        return NAN
    a, l1, c1 = _ns_loads(t, tau1)
    _, _, c2 = _ns_loads(t, tau2)
    return b0 + b1 * l1 + b2 * c1 + b3 * c2


def svensson_loadings(t, tau1, tau2):
    if bad(t, tau1, tau2) or t < 0 or tau1 <= 0 or tau2 <= 0:
        return (NAN,) * 4
    a, l1, c1 = _ns_loads(t, tau1)
    _, _, c2 = _ns_loads(t, tau2)
    return (1.0, l1, c1, c2)


def nelson_siegel_fit(t, r, tau):
    t, r = np.asarray(t, float), np.asarray(r, float)
    if len(t) < 3 or len(r) != len(t) or tau <= 0 or not np.all(np.isfinite(t)) or np.any(t < 0) or not np.all(np.isfinite(r)):
        return (NAN, NAN, NAN)
    A = np.array([_ns_loads(x, tau) for x in t])
    b, *_ = np.linalg.lstsq(A, r, rcond=None)
    return tuple(float(v) for v in b)


def npv(rate, cf):
    cf = np.asarray(cf, float)
    if len(cf) == 0 or bad(rate) or rate <= -1:
        return NAN
    return float(sum(c / (1 + rate) ** k for k, c in enumerate(cf)))


def npv_excel(rate, cf):
    cf = np.asarray(cf, float)
    if len(cf) == 0 or bad(rate) or rate <= -1:
        return NAN
    return float(sum(c / (1 + rate) ** (k + 1) for k, c in enumerate(cf)))


def pv_at_times(cf, t, rate, m):
    cf, t = np.asarray(cf, float), np.asarray(t, float)
    if len(cf) == 0 or len(cf) != len(t):
        return NAN
    return float(sum(c * discount_factor(rate, x, m) for c, x in zip(cf, t)))


def xnpv(rate, cf, days):
    cf, days = np.asarray(cf, float), np.asarray(days, float)
    if len(cf) == 0 or len(cf) != len(days) or bad(rate) or rate <= -1:
        return NAN
    return float(sum(c / (1 + rate) ** ((d - days[0]) / 365.0) for c, d in zip(cf, days)))


def _both_signs(cf):
    return len(cf) > 0 and not np.any(np.isnan(cf)) and np.any(cf > 0) and np.any(cf < 0)


def irr(cf, guess):
    cf = np.asarray(cf, float)
    if not _both_signs(cf) or guess != guess:
        return NAN
    roots = np.roots(cf)  # sum cf_k x^(n-1-k), x = 1 + r
    best, bd = NAN, math.inf
    for z in roots:
        if abs(z.imag) < 1e-9 * max(1.0, abs(z.real)) and 1e-4 < z.real < 1001:
            r = z.real - 1
            if abs(r - guess) < bd:
                best, bd = r, abs(r - guess)
    return best


def _scan_root(f, guess):
    xs = np.geomspace(1e-4 * 1.0003, 1000.9, 900)  # x = 1 + r on a different grid than the C++ code
    best, bd = NAN, math.inf
    fx = [f(x - 1) for x in xs]
    for i in range(len(xs) - 1):
        a, b = fx[i], fx[i + 1]
        if a == 0:
            r = xs[i] - 1
        elif a * b < 0:
            r = optimize.brentq(lambda y: f(y), xs[i] - 1, xs[i + 1] - 1, xtol=1e-15, rtol=1e-15, maxiter=500)
        else:
            continue
        if abs(r - guess) < bd:
            best, bd = r, abs(r - guess)
    return best


def xirr(cf, days, guess):
    cf, days = np.asarray(cf, float), np.asarray(days, float)
    if len(cf) != len(days) or not _both_signs(cf) or guess != guess:
        return NAN
    return _scan_root(lambda r: sum(c * (1 + r) ** (-(d - days[0]) / 365.0) for c, d in zip(cf, days)), guess)


def mirr(cf, fr, rr):
    cf = np.asarray(cf, float)
    n = len(cf)
    if n < 2 or not _both_signs(cf) or bad(fr, rr) or fr <= -1 or rr <= -1:
        return NAN
    pos = sum(c * (1 + rr) ** (n - 1 - k) for k, c in enumerate(cf) if c > 0)
    neg = sum(c / (1 + fr) ** k for k, c in enumerate(cf) if c < 0)
    return (pos / -neg) ** (1.0 / (n - 1)) - 1


def payback_period(cf):
    cf = np.asarray(cf, float)
    if len(cf) == 0 or np.any(np.isnan(cf)):
        return NAN
    cum = np.cumsum(cf)
    idx = np.nonzero(cum >= 0)[0]
    if len(idx) == 0:
        return NAN
    k = idx[0]
    if k == 0:
        return 0.0
    return float(k - 1 + (0 - cum[k - 1]) / cf[k])


def discounted_payback_period(cf, rate):
    cf = np.asarray(cf, float)
    if len(cf) == 0 or bad(rate) or rate <= -1:
        return NAN
    return payback_period(cf / (1 + rate) ** np.arange(len(cf)))


# ------- annuities: balance simulation ---------------------------------------------------------------------
def _terminal(rate, n, pmt, pv, typ):
    """balance (positive for a positive loan) at time n after n payments, integer n"""
    x = pv
    for j in range(1, n + 1):
        if typ == 0:
            x = x * (1 + rate) + pmt
        else:
            x = (x + pmt) if j == 1 else x * (1 + rate) + pmt
    return x * (1 + rate) if typ == 1 else x


def _ok_ann(*args, typ):
    return not bad(*args) and typ in (0, 1)


def _is_int(n):
    return abs(n - round(n)) < 1e-12 and 0 < n < 5000


def annuity_fv(rate, n, pmt, pv, typ):
    if not _ok_ann(rate, n, pmt, pv, typ=typ) or rate <= -1:
        return NAN
    if _is_int(n) or n == 0:
        return -_terminal(rate, int(round(n)), pmt, pv, int(typ))
    g = (1 + rate) ** n
    ann = (g - 1) / rate * (1 + rate * typ) if rate != 0 else n
    return -(pv * g + pmt * ann)


def annuity_pv(rate, n, pmt, fv, typ):
    if not _ok_ann(rate, n, pmt, fv, typ=typ) or rate <= -1:
        return NAN
    if _is_int(n):
        B = _terminal(rate, int(round(n)), 0.0, 1.0, int(typ))
        F = _terminal(rate, int(round(n)), 1.0, 0.0, int(typ))
        return (-fv - pmt * F) / B
    g = (1 + rate) ** n
    ann = (g - 1) / rate * (1 + rate * typ) if rate != 0 else n
    return -(fv + pmt * ann) / g


def annuity_pmt(rate, n, pv, fv, typ):
    if not _ok_ann(rate, n, pv, fv, typ=typ) or rate <= -1 or n == 0:
        return NAN
    if _is_int(n):
        B = _terminal(rate, int(round(n)), 0.0, 1.0, int(typ))   # terminal balance per unit of pv
        F = _terminal(rate, int(round(n)), 1.0, 0.0, int(typ))   # terminal balance per unit of pmt
        return (-fv - pv * B) / F
    g = (1 + rate) ** n
    ann = (g - 1) / rate * (1 + rate * typ) if rate != 0 else n
    return -(fv + pv * g) / ann


def annuity_nper(rate, pmt, pv, fv, typ):
    if not _ok_ann(rate, pmt, pv, fv, typ=typ) or rate <= -1:
        return NAN
    def f(n):
        g = (1 + rate) ** n
        ann = (g - 1) / rate * (1 + rate * typ) if rate != 0 else n
        return pv * g + pmt * ann + fv
    ns = np.linspace(1e-6, 2000, 4001)
    vals = [f(n) for n in ns]
    for i in range(len(ns) - 1):
        if vals[i] == 0:
            return float(ns[i])
        if vals[i] * vals[i + 1] < 0:
            return float(optimize.brentq(f, ns[i], ns[i + 1], xtol=1e-14, rtol=1e-14))
    return NAN


def annuity_rate(n, pmt, pv, fv, typ, guess):
    if not _ok_ann(n, pmt, pv, fv, guess, typ=typ) or n <= 0:
        return NAN
    if _is_int(n):
        # polynomial in x = 1 + r:  pv x^n + pmt (type x + 1 - type)(x^(n-1) + ... + 1) + fv = 0
        n = int(round(n))
        poly = np.convolve(np.array([typ, 1 - typ], float), np.ones(n))  # highest degree first, length n + 1
        full = pmt * poly
        full[0] += pv
        full[-1] += fv
        best, bd = NAN, math.inf
        for z in np.roots(full):
            if abs(z.imag) < 1e-9 * max(1.0, abs(z.real)) and 1e-2 < z.real < 1001:
                r = z.real - 1
                if abs(r - guess) < bd:
                    best, bd = r, abs(r - guess)
        return best
    def f(r):
        g = (1 + r) ** n
        ann = (g - 1) / r * (1 + r * typ) if r != 0 else n
        return pv * g + pmt * ann + fv
    return _scan_root(f, guess)


def _interest_portion(rate, per, n, pv, pmt, typ):
    """positive interest included in payment number per (1-based), by simulation"""
    x = pv
    for j in range(1, per + 1):
        if typ == 0:
            interest = x * rate
            x = x + interest + pmt
        else:
            if j == 1:
                interest = 0.0
                x = x + pmt
            else:
                interest = x * rate
                x = x + interest + pmt
    return interest


def _split_ok(rate, per, n, pv, fv, typ):
    return not bad(rate, per, n, pv, fv, typ) and typ in (0, 1) and rate > -1 and per >= 1 and per <= n and n > 0


def annuity_ipmt(rate, per, n, pv, fv, typ):
    if not _split_ok(rate, per, n, pv, fv, typ):
        return NAN
    pmt = annuity_pmt(rate, n, pv, fv, typ)
    return -_interest_portion(rate, int(per), n, pv, pmt, int(typ))


def annuity_ppmt(rate, per, n, pv, fv, typ):
    if not _split_ok(rate, per, n, pv, fv, typ):
        return NAN
    pmt = annuity_pmt(rate, n, pv, fv, typ)
    return pmt + _interest_portion(rate, int(per), n, pv, pmt, int(typ))


def annuity_cumipmt(rate, n, pv, start, end, typ):
    if not _split_ok(rate, 1, n, pv, 0.0, typ) or start < 1 or end < start or end > n:
        return NAN
    return sum(annuity_ipmt(rate, k, n, pv, 0.0, typ) for k in range(int(start), int(end) + 1))


def annuity_cumprinc(rate, n, pv, start, end, typ):
    if not _split_ok(rate, 1, n, pv, 0.0, typ) or start < 1 or end < start or end > n:
        return NAN
    return sum(annuity_ppmt(rate, k, n, pv, 0.0, typ) for k in range(int(start), int(end) + 1))


def annuity_factor(rate, n, typ):
    if bad(rate, n, typ) or typ not in (0, 1) or rate <= -1:
        return NAN
    if rate == 0:
        return float(n)
    return (1 - (1 + rate) ** (-n)) / rate * (1 + rate * typ)


def loan_payment(p, r, n):
    if bad(p, r, n) or r <= -1 or n <= 0:
        return NAN
    if _is_int(n):
        B = _terminal(r, int(round(n)), 0.0, 1.0, 0)
        F = _terminal(r, int(round(n)), 1.0, 0.0, 0)
        return p * B / F  # terminal balance p B + pmt F = 0 gives pmt = -p B / F (Excel sign); the loan payment is its negative
    return p * r / (1 - (1 + r) ** (-n)) if r != 0 else p / n


def loan_balance(p, r, n, k):
    if bad(p, r, n, k) or r <= -1 or n <= 0 or k < 0 or k > n:
        return NAN
    pay = loan_payment(p, r, n)
    x = p
    kk = int(round(k))
    if abs(k - kk) > 1e-12:
        g = (1 + r) ** k
        return p * g - pay * ((g - 1) / r if r != 0 else k)
    for _ in range(kk):
        x = x * (1 + r) - pay
    return x


def loan_principal_paid(p, r, n, k):
    return p - loan_balance(p, r, n, k)


def loan_interest_paid(p, r, n, k):
    b = loan_balance(p, r, n, k)
    return k * loan_payment(p, r, n) - (p - b)


def loan_total_interest(p, r, n):
    return n * loan_payment(p, r, n) - p


def loan_payoff_periods(p, r, pay):
    if bad(p, r, pay) or p <= 0 or pay <= 0 or r <= -1:
        return NAN
    if r == 0:
        return p / pay
    x = 1 - p * r / pay
    if x <= 0:
        return NAN
    return -math.log(x) / math.log(1 + r)


def amortization_schedule(p, r, n):
    n = int(n)
    if n < 1 or n > 100000:
        return np.zeros((0, 0))
    if bad(p, r) or r <= -1:
        return np.full((n, 5), NAN)
    pay = loan_payment(p, r, n)
    rows, bal = [], p
    for k in range(1, n + 1):
        interest = bal * r
        princ = pay - interest
        bal = bal - princ
        if k == n and abs(bal) < 1e-9 * max(1.0, abs(p)):
            bal = 0.0
        rows.append([k, pay, interest, princ, bal])
    return np.array(rows)


def swap_annuity(dfs, tau):
    dfs = np.asarray(dfs, float)
    if len(dfs) == 0 or tau <= 0:
        return NAN
    return float(tau * dfs.sum())


def swap_par_rate(dfs, tau):
    dfs = np.asarray(dfs, float)
    a = swap_annuity(dfs, tau)
    return NAN if a != a else (1 - dfs[-1]) / a


def forward_swap_rate(dfs, start, tau):
    dfs = np.asarray(dfs, float)
    n = len(dfs)
    if n == 0 or start < 0 or start >= n or tau <= 0:
        return NAN
    d0 = 1.0 if start == 0 else dfs[start - 1]
    return float((d0 - dfs[-1]) / (tau * dfs[start:].sum()))


def swap_value(notional, k, dfs, tau, payer):
    dfs = np.asarray(dfs, float)
    a = swap_annuity(dfs, tau)
    if bad(a, notional, k):
        return NAN
    fixed = notional * k * a
    floating = notional * (1 - dfs[-1])
    return float(floating - fixed) if payer else float(fixed - floating)


def fisher_nominal_rate(real, infl):
    return (1 + real) * (1 + infl) - 1


def breakeven_inflation(nom, real):
    return (1 + nom) / (1 + real) - 1


def inflation_rate_from_index(a, b, years):
    if bad(a, b, years) or a <= 0 or b <= 0 or years <= 0:
        return NAN
    return (b / a) ** (1 / years) - 1


def inflation_adjusted_value(x, infl, years):
    if bad(x, infl, years) or infl <= -1:
        return NAN
    return x / (1 + infl) ** years


def inflated_value(x, infl, years):
    if bad(x, infl, years) or infl <= -1:
        return NAN
    return x * (1 + infl) ** years


def doubling_time_continuous(r):
    return math.log(2) / r if r > 0 else NAN


def rule_of_n(rate_percent, n):
    return n / rate_percent if (rate_percent > 0 and n > 0) else NAN


def rule_of_72_em(rate_percent):
    return (72 + (rate_percent - 8) / 3) / rate_percent if rate_percent > 0 else NAN
#endif
