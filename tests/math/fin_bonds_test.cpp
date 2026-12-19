// Tests for fin_bonds.hpp. Expected values come from the independent Python reference at the end of this file (explicit cash-flow expansion, scipy brentq for yields,
// scipy.differentiate for DV01) and textbook values (5-year 6 % par bond: Macaulay duration 4.4651; 10-year 5 % semi-annual bond at 6 %: price 92.5613); no value comes from this C++ code.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>
#include <scrub/math/fin_bonds.hpp>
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

TEST(bond_price) {
  CK(bond_price(100.0, 0.05, 0.06, 10.0, 2), 92.56126, 1e-06, 1e-300);
  CK(bond_price(100.0, 0.06, 0.06, 10.0, 2), 100.0, 1e-12, 1e-300);
  CK(bond_price(100.0, 0.05, 0.06, 10.0, 2), 92.56126256977221, 1e-12, 1e-300);
  CK(bond_price(100.0, 0.08, 0.075, 5.0, 1), 102.02294245099924, 1e-12, 1e-300);
  CK(bond_price(100.0, 0.045, 0.052, 7.3, 2), 95.78582991555749, 1e-12, 1e-300);
  CK(bond_price(1000.0, 0.0, 0.04, 3.0, 1), 888.9963586709148, 1e-12, 1e-300);
  CK(bond_price(100.0, 0.03, -0.005, 4.0, 4), 114.14987228228897, 1e-12, 1e-300);
  CK(bond_price(100.0, 0.06, 0.06, 10.0, 2), 99.99999999999996, 1e-12, 1e-300);
  CHECK_NAN(bond_price(100.0, 0.05, 0.06, 0.0, 2));
  CHECK_NAN(bond_price(100.0, 0.05, 0.06, 10.0, 0));
  CHECK_NAN(bond_price(100.0, 0.05, -2.0, 10.0, 2));
  CHECK_NAN(bond_price(NaN, 0.05, 0.06, 10.0, 2));
  CK(bond_price(100.0, 0.05, 0.06, 0.2, 2), 99.79522548159704, 1e-12, 1e-300);
}

TEST(bond_dirty_price) {
  CK(bond_dirty_price(100.0, 0.05, 0.06, 10.0, 2), 92.56126256977221, 1e-12, 1e-300);
  CK(bond_dirty_price(100.0, 0.045, 0.052, 7.3, 2), 96.68582991555749, 1e-12, 1e-300);
  CK(bond_dirty_price(100.0, 0.08, 0.075, 5.0, 1), 102.02294245099924, 1e-12, 1e-300);
  CK(bond_dirty_price(1000.0, 0.0, 0.04, 3.0, 1), 888.9963586709148, 1e-12, 1e-300);
  CK(bond_dirty_price(100.0, 0.05, 0.06, 0.2, 2), 101.29522548159704, 1e-12, 1e-300);
  CHECK_NAN(bond_dirty_price(100.0, 0.05, 0.06, -1.0, 2));
}

TEST(bond_price_redemption) {
  CK(bond_price_redemption(100.0, 0.06, 0.05, 5.0, 105.0, 2), 108.28202397411418, 1e-12, 1e-300);
  CK(bond_price_redemption(100.0, 0.06, 0.05, 5.0, 100.0, 2), 104.37603196548555, 1e-12, 1e-300);
  CK(bond_price_redemption(100.0, 0.06, 0.05, 4.3, 102.0, 2), 105.43494326773676, 1e-12, 1e-300);
  CHECK_NAN(bond_price_redemption(100.0, 0.06, 0.05, 5.0, NaN, 2));
}

TEST(bond_accrued_interest) {
  CK(bond_accrued_interest(100.0, 0.05, 7.3, 2), 1.0000000000000009, 1e-12, 1e-13);
  CK(bond_accrued_interest(100.0, 0.05, 7.0, 2), 0.0, 1e-12, 1e-13);
  CK(bond_accrued_interest(1000.0, 0.06, 2.9, 1), 6.000000000000005, 1e-12, 1e-13);
  CHECK_NAN(bond_accrued_interest(100.0, 0.05, 0.0, 2));
}

TEST(accrued_interest) {
  CK(accrued_interest(100.0, 0.05, 61.0, 181.0, 2), 0.8425414364640884, 1e-13, 1e-13);
  CK(accrued_interest(1000.0, 0.06, 30.0, 90.0, 4), 5.0, 1e-13, 1e-13);
  CK(accrued_interest(100.0, 0.05, 0.0, 181.0, 2), 0.0, 1e-13, 1e-13);
  CHECK_NAN(accrued_interest(100.0, 0.05, 61.0, 0.0, 2));
}

TEST(bond_ytm) {
  CK(bond_ytm(92.56126, 100.0, 0.05, 10.0, 2), 0.06, 1e-06, 1e-12);
  CK(bond_ytm(92.56126256977221, 100.0, 0.05, 10.0, 2), 0.06000000000000011, 1e-10, 1e-12);
  CK(bond_ytm(102.02294245099924, 100.0, 0.08, 5.0, 1), 0.0749999999999999, 1e-10, 1e-12);
  CK(bond_ytm(95.78582991555749, 100.0, 0.045, 7.3, 2), 0.05200000000000023, 1e-10, 1e-12);
  CK(bond_ytm(888.9963586709148, 1000.0, 0.0, 3.0, 1), 0.04000000000000009, 1e-10, 1e-12);
  CK(bond_ytm(80.0, 100.0, 0.03, 4.0, 4), 0.09010578234581684, 1e-10, 1e-12);
  CK(bond_ytm(110.0, 100.0, 0.03, 4.0, 4), 0.004747064430440233, 1e-10, 1e-12);
  CK(bond_ytm(100.0, 100.0, 0.05, 10.0, 2), 0.05000000000000003, 1e-10, 1e-12);
  CHECK_NAN(bond_ytm(-5.0, 100.0, 0.05, 10.0, 2));
  CHECK_NAN(bond_ytm(95.0, 100.0, 0.05, 0.0, 2));
  CK(bond_ytm(1000000000.0, 100.0, 0.05, 10.0, 2), -1.1046532201875934, 1e-10, 1e-12);
}

TEST(bond_current_yield) {
  CK(bond_current_yield(92.56, 100.0, 0.05), 0.054019014693171996, 1e-14, 1e-16);
  CK(bond_current_yield(100.0, 100.0, 0.06), 0.06, 1e-14, 1e-16);
  CK(bond_current_yield(105.0, 100.0, 0.0), 0.0, 1e-14, 1e-16);
  CHECK_NAN(bond_current_yield(0.0, 100.0, 0.05));
}

TEST(bond_ytm_approx) {
  CK(bond_ytm_approx(92.56, 100.0, 0.05, 10.0), 0.059659326963024506, 1e-13, 1e-15);
  CK(bond_ytm_approx(100.0, 100.0, 0.06, 5.0), 0.06, 1e-13, 1e-15);
  CK(bond_ytm_approx(110.0, 100.0, 0.07, 8.0), 0.05476190476190477, 1e-13, 1e-15);
  CHECK_NAN(bond_ytm_approx(92.56, 100.0, 0.05, 0.0));
}

TEST(zero_coupon_price) {
  CK(zero_coupon_price(1000.0, 0.05, 10.0, 2), 610.2709428588308, 1e-13, 1e-300);
  CK(zero_coupon_price(1000.0, 0.05, 10.0, 1), 613.9132535407591, 1e-13, 1e-300);
  CK(zero_coupon_price(1000.0, -0.01, 5.0, 4), 1051.3369125928598, 1e-13, 1e-300);
  CK(zero_coupon_price(1000.0, 0.05, 0.0, 2), 1000.0, 1e-13, 1e-300);
  CHECK_NAN(zero_coupon_price(1000.0, 0.05, -1.0, 2));
}

TEST(zero_coupon_yield) {
  CK(zero_coupon_yield(613.91, 1000.0, 10.0, 2), 0.04939069624852488, 1e-13, 1e-15);
  CK(zero_coupon_yield(613.91, 1000.0, 10.0, 1), 0.050000556467503454, 1e-13, 1e-15);
  CK(zero_coupon_yield(1050.0, 1000.0, 2.0, 2), -0.02424690515385186, 1e-13, 1e-15);
  CHECK_NAN(zero_coupon_yield(613.91, 1000.0, 0.0, 2));
}

TEST(bond_yield_to_call) {
  CK(bond_yield_to_call(108.0, 100.0, 0.07, 5.0, 104.0, 2), 0.058328383734771116, 1e-10, 1e-12);
  CK(bond_yield_to_call(95.0, 100.0, 0.05, 3.0, 100.0, 2), 0.06872762181492535, 1e-10, 1e-12);
  CK(bond_yield_to_call(108.0, 100.0, 0.07, 4.6, 104.0, 2), 0.0576504105454101, 1e-10, 1e-12);
  CHECK_NAN(bond_yield_to_call(108.0, 100.0, 0.07, 0.0, 104.0, 2));
}

TEST(bond_yield_to_worst) {
  CK(bond_yield_to_worst(108.0, 100.0, 0.07, 10.0, 5.0, 104.0, 2), 0.058328383734771116, 1e-10, 1e-12);
  CK(bond_yield_to_worst(95.0, 100.0, 0.05, 10.0, 3.0, 100.0, 2), 0.05661689076978399, 1e-10, 1e-12);
  CK(bond_yield_to_worst(100.0, 100.0, 0.05, 10.0, 5.0, 100.0, 2), 0.04999999999999965, 1e-10, 1e-12);
}

TEST(bond_cashflows) {
  chk_mat(bond_cashflows(100.0, 0.05, 2.0, 2), 4, 2, (V{0.5, 2.5, 1.0, 2.5, 1.5, 2.5, 2.0, 102.5}), 1e-13, 1e-14);
  chk_mat(bond_cashflows(100.0, 0.06, 1.3, 2), 3, 2, (V{0.30000000000000004, 3.0, 0.8, 3.0, 1.3, 103.0}), 1e-13, 1e-14);
  chk_mat(bond_cashflows(100.0, 0.0, 1.0, 1), 1, 2, (V{1.0, 100.0}), 1e-13, 1e-14);
  chk_mat(bond_cashflows(100.0, 0.05, 0.0, 2), 0, 0, (V{}), 1e-13, 1e-14);
}

TEST(bond_macaulay_duration) {
  CK(bond_macaulay_duration(100.0, 0.06, 0.06, 5.0, 1), 4.4651056127, 1e-09, 1e-300);
  CK(bond_macaulay_duration(1000.0, 0.0, 0.04, 3.0, 1), 3.0, 1e-12, 1e-300);
  CK(bond_macaulay_duration(100.0, 0.06, 0.06, 5.0, 1), 4.465105612699657, 1e-12, 1e-300);
  CK(bond_macaulay_duration(100.0, 0.05, 0.06, 10.0, 2), 7.894997340182341, 1e-12, 1e-300);
  CK(bond_macaulay_duration(100.0, 0.045, 0.052, 7.3, 2), 6.219535308471949, 1e-12, 1e-300);
  CK(bond_macaulay_duration(1000.0, 0.0, 0.04, 3.0, 1), 3.0000000000000004, 1e-12, 1e-300);
  CK(bond_macaulay_duration(100.0, 0.05, -0.01, 6.0, 4), 5.357808191540658, 1e-12, 1e-300);
  CHECK_NAN(bond_macaulay_duration(100.0, 0.05, 0.06, 0.0, 2));
}

TEST(bond_modified_duration) {
  CK(bond_modified_duration(100.0, 0.06, 0.06, 5.0, 1), 4.212363785565714, 1e-12, 1e-300);
  CK(bond_modified_duration(100.0, 0.05, 0.06, 10.0, 2), 7.665045961342078, 1e-12, 1e-300);
  CK(bond_modified_duration(100.0, 0.045, 0.052, 7.3, 2), 6.061925251921977, 1e-12, 1e-300);
  CK(bond_modified_duration(100.0, 0.05, -0.01, 6.0, 4), 5.371236282246274, 1e-12, 1e-300);
  CHECK_NAN(bond_modified_duration(100.0, 0.05, 0.06, 0.0, 2));
}

TEST(bond_convexity) {
  CK(bond_convexity(100.0, 0.06, 0.06, 5.0, 1), 22.918702778911026, 1e-12, 1e-300);
  CK(bond_convexity(100.0, 0.05, 0.06, 10.0, 2), 71.78539801290003, 1e-12, 1e-300);
  CK(bond_convexity(100.0, 0.045, 0.052, 7.3, 2), 43.701361521508154, 1e-12, 1e-300);
  CK(bond_convexity(1000.0, 0.0, 0.04, 3.0, 1), 11.094674556213016, 1e-12, 1e-300);
  CHECK_NAN(bond_convexity(100.0, 0.05, 0.06, -1.0, 2));
}

TEST(bond_dv01) {
  CK(bond_dv01(100.0, 0.05, 0.06, 10.0, 2), 0.07094863318369418, 1e-09, 1e-300);
  CK(bond_dv01(100.0, 0.06, 0.06, 5.0, 1), 0.04212363785565392, 1e-09, 1e-300);
  CK(bond_dv01(1000000.0, 0.045, 0.052, 7.3, 2), 586.1022738679997, 1e-09, 1e-300);
  CHECK_NAN(bond_dv01(100.0, 0.05, 0.06, 0.0, 2));
}

TEST(bond_effective_duration) {
  CK(bond_effective_duration(100.0, 0.05, 0.06, 10.0, 2, 0.0001), 7.665047185533389, 1e-11, 1e-300);
  CK(bond_effective_duration(100.0, 0.05, 0.06, 10.0, 2, 0.01), 7.6772955053627765, 1e-11, 1e-300);
  CK(bond_effective_duration(100.0, 0.045, 0.052, 7.3, 2, 0.0005), 6.06193959497685, 1e-11, 1e-300);
  CHECK_NAN(bond_effective_duration(100.0, 0.05, 0.06, 10.0, 2, 0.0));
}

TEST(bond_effective_convexity) {
  CK(bond_effective_convexity(100.0, 0.05, 0.06, 10.0, 2, 0.0001), 71.78540500812834, 1e-05, 1e-08);
  CK(bond_effective_convexity(100.0, 0.05, 0.06, 10.0, 2, 0.005), 71.80205290984829, 1e-05, 1e-08);
  CK(bond_effective_convexity(100.0, 0.045, 0.052, 7.3, 2, 0.001), 43.70160366443016, 1e-05, 1e-08);
  CHECK_NAN(bond_effective_convexity(100.0, 0.05, 0.06, 10.0, 2, -1.0));
}

TEST(bond_price_change_pct) {
  CK(bond_price_change_pct(7.4, 70.0, 0.01), -0.07050000000000001, 1e-13, 1e-16);
  CK(bond_price_change_pct(7.4, 70.0, -0.01), 0.07750000000000001, 1e-13, 1e-16);
  CK(bond_price_change_pct(7.4, 0.0, 0.01), -0.07400000000000001, 1e-13, 1e-16);
  CK(bond_price_change_pct(0.0, 0.0, 0.01), 0.0, 1e-13, 1e-16);
}

TEST(bond_price_change_approx) {
  CK(bond_price_change_approx(92.56, 7.4, 70.0, 0.01), -6.525480000000001, 1e-13, 1e-14);
  CK(bond_price_change_approx(92.56, 7.4, 70.0, -0.02), 14.994720000000003, 1e-13, 1e-14);
  CK(bond_price_change_approx(100.0, 5.0, 30.0, 0.0), 0.0, 1e-13, 1e-14);
}

TEST(cashflow_price) {
  CK(cashflow_price(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 1), 104.45182233101619, 1e-13, 1e-300);
  CK(cashflow_price(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 2), 104.2689512900953, 1e-13, 1e-300);
  CK(cashflow_price(V{0.5, 1.7, 3.2}, V{10.0, 10.0, 110.0}, 0.07, 1), 107.16674964249901, 1e-13, 1e-300);
  CHECK_NAN(cashflow_price(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0}, 0.04, 1));
  CHECK_NAN(cashflow_price(V{}, V{}, 0.04, 1));
}

TEST(cashflow_macaulay_duration) {
  CK(cashflow_macaulay_duration(V{2.0}, V{100.0}, 0.05, 1), 2.0, 1e-12, 1e-300);
  CK(cashflow_macaulay_duration(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 1), 4.557086741662756, 1e-13, 1e-300);
  CK(cashflow_macaulay_duration(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 2), 4.556644407361933, 1e-13, 1e-300);
  CK(cashflow_macaulay_duration(V{0.5, 1.7, 3.2}, V{10.0, 10.0, 110.0}, 0.07, 1), 2.8316757383586912, 1e-13, 1e-300);
  CK(cashflow_macaulay_duration(V{2.0}, V{100.0}, 0.05, 1), 2.0, 1e-13, 1e-300);
}

TEST(cashflow_modified_duration) {
  CK(cashflow_modified_duration(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 1), 4.381814174675727, 1e-13, 1e-300);
  CK(cashflow_modified_duration(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 2), 4.46729843859013, 1e-13, 1e-300);
  CK(cashflow_modified_duration(V{0.5, 1.7, 3.2}, V{10.0, 10.0, 110.0}, 0.07, 1), 2.646425923699711, 1e-13, 1e-300);
}

TEST(cashflow_convexity) {
  CK(cashflow_convexity(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 1), 24.47656941571143, 1e-13, 1e-300);
  CK(cashflow_convexity(V{1.0, 2.0, 3.0, 4.0, 5.0}, V{5.0, 5.0, 5.0, 5.0, 105.0}, 0.04, 2), 23.25276826149917, 1e-13, 1e-300);
  CK(cashflow_convexity(V{0.5, 1.7, 3.2}, V{10.0, 10.0, 110.0}, 0.07, 1), 10.096220450733519, 1e-13, 1e-300);
}

TEST(cashflow_price_zero_curve) {
  CK(cashflow_price_zero_curve(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0), 106.68379825159505, 1e-13, 1e-300);
  CK(cashflow_price_zero_curve(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.012), 103.12526974676982, 1e-13, 1e-300);
  CK(cashflow_price_zero_curve(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, -0.01), 109.7463219756654, 1e-13, 1e-300);
  CHECK_NAN(cashflow_price_zero_curve(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0));
  CHECK_NAN(cashflow_price_zero_curve(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{2.0, 1.0}, V{0.02, 0.03}, 0.0));
}

TEST(bond_z_spread) {
  CK(bond_z_spread(103.12526974676982, V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}), 0.011999999999999997, 1e-10, 1e-13);
  CK(bond_z_spread(106.68379825159505, V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}), -5.470475412613126e-17, 1e-10, 1e-13);
  CK(bond_z_spread(95.0, V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}), 0.04109161797142255, 1e-10, 1e-13);
  CHECK_NAN(bond_z_spread(1e-09, V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}));
  CHECK_NAN(bond_z_spread(-5.0, V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}));
}

TEST(key_rate_duration) {
  CK(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0, 0.0001), 0.0515620345370564, 1e-09, 1e-12);
  CK(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 1, 0.0001), 1.8811700666334379, 1e-09, 1e-12);
  CK(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 2, 0.0001), 0.8960680625210565, 1e-09, 1e-12);
  CK(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 3, 0.0001), 0.0, 1e-09, 1e-12);
  CHECK_NAN(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 4, 0.0001));
  CHECK_NAN(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, -1, 0.0001));
  CHECK_NAN(key_rate_duration(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 1, 0.0));
}

TEST(key_rate_durations) {
  chk_vec(key_rate_durations(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0001), (V{0.0515620345370564, 1.8811700666334379, 0.8960680625210565, 0.0}), 1e-09, 1e-12);
  chk_vec(key_rate_durations(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.001), (V{0.051562040382507605, 1.8811713011378393, 0.8960682091240219, 0.0}), 1e-09, 1e-12);
  chk_vec(key_rate_durations(V{5.0, 10.0}, V{4.0, 104.0}, V{1.0, 2.0, 5.0, 10.0}, V{0.02, 0.025, 0.03, 0.035}, 0.0001), (V{0.0, 0.0, 0.22434604489361765, 9.551309520792628}), 1e-09, 1e-12);
  chk_vec(key_rate_durations(V{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, V{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, V{}, V{}, 0.0001), (V{}), 1e-09, 1e-12);
}

TEST(discount_yield) {
  CK(discount_yield(98.5, 100.0, 90.0), 0.05999999999999999, 1e-13, 1e-16);
  CK(discount_yield(97.0, 100.0, 182.0), 0.05934065934065934, 1e-13, 1e-16);
  CK(discount_yield(100.0, 100.0, 30.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(discount_yield(98.5, 100.0, 0.0));
}

TEST(tbill_price) {
  CK(tbill_price(0.06, 100.0, 90.0), 98.5, 1e-13, 1e-14);
  CK(tbill_price(0.0525, 1000000.0, 182.0), 973458.3333333334, 1e-13, 1e-14);
  CK(tbill_price(0.06, 100.0, 0.0), 100.0, 1e-13, 1e-14);
  CHECK_NAN(tbill_price(0.06, 100.0, -5.0));
}

TEST(money_market_yield) {
  CK(money_market_yield(98.5, 100.0, 90.0), 0.06091370558375635, 1e-13, 1e-16);
  CK(money_market_yield(97.0, 100.0, 182.0), 0.061175937464597256, 1e-13, 1e-16);
  CHECK_NAN(money_market_yield(98.5, 100.0, 0.0));
  CHECK_NAN(money_market_yield(0.0, 100.0, 90.0));
}

TEST(bond_equivalent_yield) {
  CK(bond_equivalent_yield(98.5, 100.0, 90.0), 0.061759729272419635, 1e-12, 1e-14);
  CK(bond_equivalent_yield(97.0, 100.0, 182.0), 0.062025603262716666, 1e-12, 1e-14);
  CK(bond_equivalent_yield(97.0, 100.0, 183.0), 0.061681467994213326, 1e-12, 1e-14);
  CK(bond_equivalent_yield(95.0, 100.0, 273.0), 0.06956608658449873, 1e-12, 1e-14);
  CK(bond_equivalent_yield(94.5, 100.0, 364.0), 0.057535637416599776, 1e-12, 1e-14);
  CHECK_NAN(bond_equivalent_yield(98.5, 100.0, 0.0));
  CHECK_NAN(bond_equivalent_yield(98.5, 100.0, 400.0));
}

TEST(bill_effective_annual_yield) {
  CK(bill_effective_annual_yield(98.5, 100.0, 90.0), 0.06321166269633904, 1e-13, 1e-16);
  CK(bill_effective_annual_yield(97.0, 100.0, 182.0), 0.06299008639394366, 1e-13, 1e-16);
  CHECK_NAN(bill_effective_annual_yield(98.5, 100.0, 0.0));
}

TEST(mmy_to_bey) {
  CK(mmy_to_bey(0.06), 0.06083333333333333, 1e-14, 1e-18);
  CK(mmy_to_bey(0.0), 0.0, 1e-14, 1e-18);
  CK(mmy_to_bey(-0.01), -0.010138888888888888, 1e-14, 1e-18);
}

TEST(bey_to_mmy) {
  CK(bey_to_mmy(0.06083333333333333), 0.06, 1e-14, 1e-18);
  CK(bey_to_mmy(0.0), 0.0, 1e-14, 1e-18);
  CK(bey_to_mmy(-0.01), -0.009863013698630137, 1e-14, 1e-18);
}

TEST(frn_price) {
  CK(frn_price(100.0, 0.05, 0.01, 0.01, 5.0, 2), 100.0, 1e-12, 1e-300);
  CK(frn_price(100.0, 0.05, 0.01, 0.015, 5.0, 2), 97.8944012298879, 1e-12, 1e-300);
  CK(frn_price(100.0, 0.05, 0.01, 0.01, 5.0, 2), 100.0, 1e-12, 1e-300);
  CK(frn_price(100.0, 0.03, 0.005, -0.002, 3.0, 4), 102.00749116544338, 1e-12, 1e-300);
  CHECK_NAN(frn_price(100.0, 0.05, 0.01, 0.015, 5.2, 2));
  CHECK_NAN(frn_price(100.0, 0.05, 0.01, 0.015, 0.0, 2));
}

TEST(frn_discount_margin) {
  CK(frn_discount_margin(97.0, 100.0, 0.05, 0.01, 5.0, 2), 0.01716299399465002, 1e-10, 1e-13);
  CK(frn_discount_margin(100.0, 100.0, 0.05, 0.01, 5.0, 2), 0.01000000000000022, 1e-10, 1e-13);
  CK(frn_discount_margin(103.0, 100.0, 0.03, 0.005, 3.0, 4), -0.005404173626694953, 1e-10, 1e-13);
  CHECK_NAN(frn_discount_margin(-1.0, 100.0, 0.05, 0.01, 5.0, 2));
}

TEST(immunization_weights) {
  CK(immunization_weights(5.0, 3.0, 8.0), 0.6, 1e-12, 1e-16);
  CK(immunization_weights(5.0, 3.0, 8.0), 0.6, 1e-14, 1e-16);
  CK(immunization_weights(5.0, 8.0, 3.0), 0.4, 1e-14, 1e-16);
  CK(immunization_weights(2.0, 3.0, 8.0), 1.2, 1e-14, 1e-16);
  CHECK_NAN(immunization_weights(5.0, 4.0, 4.0));
}

TEST(duration_gap) {
  CK(duration_gap(5.0, 4.0, 1000.0, 900.0), 1.4, 1e-14, 1e-13);
  CK(duration_gap(4.0, 5.0, 1000.0, 800.0), 0.0, 1e-14, 1e-13);
  CK(duration_gap(3.6, 4.0, 1000.0, 900.0), 0.0, 1e-14, 1e-13);
  CHECK_NAN(duration_gap(5.0, 4.0, 0.0, 900.0));
}

TEST(portfolio_duration) {
  CK(portfolio_duration(V{0.5, 0.3, 0.2}, V{2.0, 5.0, 10.0}), 4.5, 1e-14, 1e-16);
  CK(portfolio_duration(V{1.0}, V{4.0}), 4.0, 1e-14, 1e-16);
  CHECK_NAN(portfolio_duration(V{0.5, 0.5}, V{2.0}));
  CHECK_NAN(portfolio_duration(V{}, V{}));
}

TEST(bond_bootstrap_discount_factors) {
  chk_vec(bond_bootstrap_discount_factors(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 1), (V{0.99, 0.9420388349514563, 0.8728061986557132, 0.7902454745901347}), 1e-13, 1e-15);
  chk_vec(bond_bootstrap_discount_factors(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 2), (V{0.99, 0.9705911330049262, 0.9272433111175505, 0.8759064769726225}), 1e-13, 1e-15);
  chk_vec(bond_bootstrap_discount_factors(V{99.0}, V{0.0}, 1), (V{0.99}), 1e-13, 1e-15);
  chk_vec(bond_bootstrap_discount_factors(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04}, 1), (V{}), 1e-13, 1e-15);
  chk_vec(bond_bootstrap_discount_factors(V{}, V{}, 1), (V{}), 1e-13, 1e-15);
  chk_vec(bond_bootstrap_discount_factors(V{99.0, NaN}, V{0.0, 0.03}, 1), (V{NaN, NaN}), 1e-13, 1e-15);
}

TEST(spot_rates_from_bond_prices) {
  chk_vec(spot_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 1, 0.0), (V{0.01005033585350145, 0.029854389596213816, 0.0453472474846645, 0.05885291361438098}), 1e-12, 1e-15);
  chk_vec(spot_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 1, 1.0), (V{0.010101010101010166, 0.03030449997626361, 0.04639115352470591, 0.06061922661810226}), 1e-12, 1e-15);
  chk_vec(spot_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 2, 2.0), (V{0.020202020202020332, 0.030073845279207312, 0.05099889295598947, 0.06735739175030009}), 1e-12, 1e-15);
  chk_vec(spot_rates_from_bond_prices(V{99.0}, V{0.0}, 1, 0.0), (V{0.01005033585350145}), 1e-12, 1e-15);
  chk_vec(spot_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04}, 1, 0.0), (V{}), 1e-12, 1e-15);
}

TEST(forward_rates_from_bond_prices) {
  chk_vec(forward_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 1, 0.0), (V{0.010050335853501506, 0.04965844333892616, 0.07633296326156588, 0.09936991200353036}), 1e-12, 1e-15);
  chk_vec(forward_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 1, 1.0), (V{0.010101010101010166, 0.0509120890446253, 0.07932188887106273, 0.10447478248249253}), 1e-12, 1e-15);
  chk_vec(forward_rates_from_bond_prices(V{99.0, 100.0, 98.5, 97.0}, V{0.0, 0.03, 0.04, 0.05}, 2, 2.0), (V{0.020202020202020332, 0.03999390955691995, 0.09349826818406726, 0.11721989845848046}), 1e-12, 1e-15);
  chk_vec(forward_rates_from_bond_prices(V{99.0}, V{0.0}, 1, 0.0), (V{0.010050335853501506}), 1e-12, 1e-15);
}


// Properties relating the analytic Greeks to full revaluation and to each other.
TEST(bond_identities) {
  // par bond: price equals face on a coupon date, accrued 0
  CK(bond_price(100.0, 0.06, 0.06, 10.0, 2), 100.0, 1e-13, 1e-300);
  CK(bond_accrued_interest(100.0, 0.06, 10.0, 2), 0.0, 1e-13, 1e-12);
  // analytic convexity versus the bumped one, analytic duration versus the bumped one
  const double c = bond_convexity(100.0, 0.05, 0.06, 10.0, 2), ce = bond_effective_convexity(100.0, 0.05, 0.06, 10.0, 2, 1e-4);
  CK(c, ce, 1e-5, 1e-300);
  CK(bond_modified_duration(100.0, 0.05, 0.06, 10.0, 2), bond_effective_duration(100.0, 0.05, 0.06, 10.0, 2, 1e-4), 1e-6, 1e-300);
  // second-order approximation of a 5 bp move is within 1e-7 (relative) of the exact repricing, the error being third order
  const double p0 = bond_dirty_price(100.0, 0.05, 0.06, 10.0, 2), p1 = bond_dirty_price(100.0, 0.05, 0.0605, 10.0, 2);
  CK(p0 + bond_price_change_approx(p0, bond_modified_duration(100.0, 0.05, 0.06, 10.0, 2), c, 0.0005), p1, 1e-7, 1e-300);
  // key-rate durations sum to the parallel-shift duration of the same cash flows on the interpolated curve
  V ct{0.5, 1.0, 1.5, 2.0, 2.5, 3.0}, cf{2.5, 2.5, 2.5, 2.5, 2.5, 102.5}, kt{1.0, 2.0, 5.0, 10.0}, kr{0.02, 0.025, 0.03, 0.035};
  V k = key_rate_durations(ct, cf, kt, kr, 1e-4);
  double sum = 0.0;
  for (double x : k) sum += x;
  const double p = cashflow_price_zero_curve(ct, cf, kt, kr, 0.0), pu = cashflow_price_zero_curve(ct, cf, kt, kr, 1e-4), pd = cashflow_price_zero_curve(ct, cf, kt, kr, -1e-4);
  CK(sum, (pd - pu) / (2.0 * p * 1e-4), 1e-6, 1e-300);
  // z-spread round trip
  CK(bond_z_spread(cashflow_price_zero_curve(ct, cf, kt, kr, 0.0123), ct, cf, kt, kr), 0.0123, 1e-10, 1e-300);
  // yield to maturity round trip, premium and discount, fractional life
  for (double y : {0.01, 0.065, 0.12}) CK(bond_ytm(bond_price(100.0, 0.07, y, 6.4, 2), 100.0, 0.07, 6.4, 2), y, 1e-11, 1e-13);
  // zero coupon duration equals maturity
  CK(bond_macaulay_duration(100.0, 0.0, 0.05, 7.0, 2), 7.0, 1e-13, 1e-300);
}

#if 0
"""Independent numpy/scipy reference for tests/math/fin_bonds_test.cpp. Bonds are expanded into explicit (time, cash flow) lists;
prices are sums of discounted cash flows, yields come from scipy.optimize.brentq, DV01 from scipy.differentiate.derivative of the price."""
import math
import numpy as np
from scipy import optimize
from scipy.differentiate import derivative

NAN = float("nan")


def bad(*xs):
    return any(isinstance(x, float) and x != x for x in xs)


def cf_list(face, cr, years, freq, redemption=None):
    if bad(face, cr, years) or years <= 0 or freq < 1:
        return None
    pf = years * freq
    n = max(1, math.ceil(pf - 1e-9))
    w = min(1.0, pf - (n - 1))
    times = np.array([(w + k) / freq for k in range(n)])
    cfs = np.full(n, face * cr / freq)
    cfs[-1] += face if redemption is None else redemption
    return times, cfs, w


def dirty(face, cr, y, years, freq, redemption=None):
    c = cf_list(face, cr, years, freq, redemption)
    if c is None or bad(y) or 1 + y / freq <= 0:
        return NAN
    t, cf, w = c
    return float(np.sum(cf * (1 + y / freq) ** (-freq * t)))


def accrued(face, cr, years, freq):
    c = cf_list(face, cr, years, freq)
    if c is None:
        return NAN
    return face * cr / freq * (1 - c[2])


def bond_dirty_price(face, cr, y, years, freq):
    return dirty(face, cr, y, years, freq)


def bond_price(face, cr, y, years, freq):
    return dirty(face, cr, y, years, freq) - accrued(face, cr, years, freq)


def bond_price_redemption(face, cr, y, years, red, freq):
    if bad(red):
        return NAN
    return dirty(face, cr, y, years, freq, red) - accrued(face, cr, years, freq)


def bond_accrued_interest(face, cr, years, freq):
    return accrued(face, cr, years, freq)


def accrued_interest(face, cr, days, per, freq):
    if bad(face, cr, days, per) or per <= 0 or days < 0 or freq < 1:
        return NAN
    return face * cr / freq * (days / per)


def _solve(price, face, cr, years, freq, red):
    if bad(price, face, cr, red) or price <= 0 or cf_list(face, cr, years, freq) is None:
        return NAN
    g = lambda y: dirty(face, cr, y, years, freq, red) - accrued(face, cr, years, freq) - price
    lo, hi = -0.99 * freq, 200.0
    if g(lo) < 0 or g(hi) > 0:
        return NAN
    return float(optimize.brentq(g, lo, hi, xtol=1e-15, rtol=1e-15, maxiter=500))


def bond_ytm(price, face, cr, years, freq):
    return _solve(price, face, cr, years, freq, face)


def bond_yield_to_call(price, face, cr, years, call, freq):
    return _solve(price, face, cr, years, freq, call)


def bond_yield_to_worst(price, face, cr, ym, yc, call, freq):
    a, b = bond_ytm(price, face, cr, ym, freq), bond_yield_to_call(price, face, cr, yc, call, freq)
    if a != a or b != b:
        return NAN
    return min(a, b)


def bond_current_yield(price, face, cr):
    if bad(price, face, cr) or price <= 0:
        return NAN
    return face * cr / price


def bond_ytm_approx(price, face, cr, years):
    if bad(price, face, cr, years) or years <= 0 or price + face <= 0:
        return NAN
    return (face * cr + (face - price) / years) / ((face + price) / 2)


def zero_coupon_price(face, y, years, freq):
    if bad(face, y, years) or years < 0 or freq < 1 or 1 + y / freq <= 0:
        return NAN
    return face / (1 + y / freq) ** (freq * years)


def zero_coupon_yield(price, face, years, freq):
    if bad(price, face, years) or years <= 0 or freq < 1 or price <= 0 or face <= 0:
        return NAN
    return freq * ((face / price) ** (1 / (freq * years)) - 1)


def bond_cashflows(face, cr, years, freq):
    c = cf_list(face, cr, years, freq)
    if c is None:
        return np.zeros((0, 0))
    return np.column_stack([c[0], c[1]])


def _pv(face, cr, y, years, freq):
    return dirty(face, cr, y, years, freq)


def bond_macaulay_duration(face, cr, y, years, freq):
    c = cf_list(face, cr, years, freq)
    if c is None or bad(y) or 1 + y / freq <= 0:
        return NAN
    t, cf, _ = c
    pv = cf * (1 + y / freq) ** (-freq * t)
    return float(np.sum(t * pv) / np.sum(pv))


def bond_modified_duration(face, cr, y, years, freq):
    return bond_macaulay_duration(face, cr, y, years, freq) / (1 + y / freq)


def bond_convexity(face, cr, y, years, freq):
    c = cf_list(face, cr, years, freq)
    if c is None or bad(y) or 1 + y / freq <= 0:
        return NAN
    t, cf, _ = c
    n = freq * t
    pv = cf * (1 + y / freq) ** (-freq * t)
    return float(np.sum(cf * n * (n + 1) / freq ** 2 * (1 + y / freq) ** (-n - 2)) / np.sum(pv))


def bond_dv01(face, cr, y, years, freq):
    if cf_list(face, cr, years, freq) is None or bad(y) or 1 + y / freq <= 0:
        return NAN
    d = derivative(lambda yy: np.vectorize(lambda v: dirty(face, cr, float(v), years, freq))(yy), y, order=8, initial_step=0.01)
    return float(-d.df * 1e-4)


def bond_effective_duration(face, cr, y, years, freq, dy):
    if dy <= 0:
        return NAN
    p0, pu, pd = dirty(face, cr, y, years, freq), dirty(face, cr, y + dy, years, freq), dirty(face, cr, y - dy, years, freq)
    return (pd - pu) / (2 * p0 * dy)


def bond_effective_convexity(face, cr, y, years, freq, dy):
    if dy <= 0:
        return NAN
    p0, pu, pd = dirty(face, cr, y, years, freq), dirty(face, cr, y + dy, years, freq), dirty(face, cr, y - dy, years, freq)
    return (pu + pd - 2 * p0) / (p0 * dy * dy)


def bond_price_change_pct(md, cv, dy):
    return -md * dy + 0.5 * cv * dy * dy


def bond_price_change_approx(p, md, cv, dy):
    return p * (-md * dy + 0.5 * cv * dy * dy)


def _cf_ok(t, cf, y, freq):
    t, cf = np.asarray(t, float), np.asarray(cf, float)
    return len(t) > 0 and len(t) == len(cf) and not bad(y) and freq >= 1 and 1 + y / freq > 0 and np.all(t >= 0) and not np.any(np.isnan(cf))


def cashflow_price(t, cf, y, freq):
    if not _cf_ok(t, cf, y, freq):
        return NAN
    t, cf = np.asarray(t, float), np.asarray(cf, float)
    return float(np.sum(cf * (1 + y / freq) ** (-freq * t)))


def cashflow_macaulay_duration(t, cf, y, freq):
    if not _cf_ok(t, cf, y, freq):
        return NAN
    t, cf = np.asarray(t, float), np.asarray(cf, float)
    pv = cf * (1 + y / freq) ** (-freq * t)
    return float(np.sum(t * pv) / np.sum(pv))


def cashflow_modified_duration(t, cf, y, freq):
    return cashflow_macaulay_duration(t, cf, y, freq) / (1 + y / freq)


def cashflow_convexity(t, cf, y, freq):
    if not _cf_ok(t, cf, y, freq):
        return NAN
    t, cf = np.asarray(t, float), np.asarray(cf, float)
    n = freq * t
    pv = cf * (1 + y / freq) ** (-n)
    return float(np.sum(cf * n * (n + 1) / freq ** 2 * (1 + y / freq) ** (-n - 2)) / np.sum(pv))


def _curve_pv(ct, cf, zt, zr, spread):
    ct, cf, zt, zr = (np.asarray(a, float) for a in (ct, cf, zt, zr))
    if len(ct) == 0 or len(ct) != len(cf) or np.any(ct < 0) or bad(spread):
        return NAN
    if len(zt) == 0 or len(zt) != len(zr) or np.any(np.diff(zt) <= 0) or not np.all(np.isfinite(zr)):
        return NAN
    z = np.interp(ct, zt, zr)
    return float(np.sum(cf * np.exp(-(z + spread) * ct)))


def cashflow_price_zero_curve(ct, cf, zt, zr, spread):
    return _curve_pv(ct, cf, zt, zr, spread)


def bond_z_spread(price, ct, cf, zt, zr):
    if bad(price) or price <= 0:
        return NAN
    g = lambda s: _curve_pv(ct, cf, zt, zr, s) - price
    lo, hi = -0.5, 0.5
    for _ in range(7):
        if g(lo) * g(hi) <= 0:
            return float(optimize.brentq(g, lo, hi, xtol=1e-15, rtol=1e-15, maxiter=500))
        lo, hi = lo * 2, hi * 2
    return NAN


def key_rate_duration(ct, cf, kt, kr, idx, bump):
    kt, kr = np.asarray(kt, float), np.asarray(kr, float)
    if idx < 0 or idx >= len(kt) or len(kr) != len(kt) or bump <= 0:
        return NAN
    up, dn = kr.copy(), kr.copy()
    up[idx] += bump
    dn[idx] -= bump
    p0 = _curve_pv(ct, cf, kt, kr, 0.0)
    return (_curve_pv(ct, cf, kt, dn, 0.0) - _curve_pv(ct, cf, kt, up, 0.0)) / (2 * p0 * bump)


def key_rate_durations(ct, cf, kt, kr, bump):
    kt, kr = np.asarray(kt, float), np.asarray(kr, float)
    if len(kt) == 0 or len(kr) != len(kt):
        return np.array([])
    return np.array([key_rate_duration(ct, cf, kt, kr, i, bump) for i in range(len(kt))])


def discount_yield(p, f, d):
    if bad(p, f, d) or d <= 0 or f <= 0:
        return NAN
    return (f - p) / f * 360 / d


def tbill_price(dy, f, d):
    if bad(dy, f, d) or d < 0:
        return NAN
    return f * (1 - dy * d / 360)


def money_market_yield(p, f, d):
    if bad(p, f, d) or d <= 0 or p <= 0:
        return NAN
    return (f - p) / p * 360 / d


def bond_equivalent_yield(p, f, d):
    if bad(p, f, d) or d <= 0 or p <= 0 or f <= 0 or d > 366:
        return NAN
    if d <= 182:
        return (f - p) / p * 365 / d
    # Treasury method: P (1 + y/2)(1 + y (d/365 - 1/2)) = F, solved numerically
    g = lambda y: p * (1 + y / 2) * (1 + y * (d / 365 - 0.5)) - f
    return float(optimize.brentq(g, -0.9, 10.0, xtol=1e-15, rtol=1e-15))


def bill_effective_annual_yield(p, f, d):
    if bad(p, f, d) or d <= 0 or p <= 0 or f <= 0:
        return NAN
    return (f / p) ** (365 / d) - 1


def mmy_to_bey(m):
    return m * 365 / 360


def bey_to_mmy(b):
    return b * 360 / 365


def frn_price(face, idx, qm, dm, years, freq):
    if bad(face, idx, qm, dm, years) or years <= 0 or freq < 1:
        return NAN
    n = years * freq
    if abs(n - round(n)) > 1e-9 or round(n) < 1:
        return NAN
    n = int(round(n))
    d = (idx + dm) / freq
    if 1 + d <= 0:
        return NAN
    c = face * (idx + qm) / freq
    return float(sum(c / (1 + d) ** k for k in range(1, n + 1)) + face / (1 + d) ** n)


def frn_discount_margin(price, face, idx, qm, years, freq):
    if bad(price) or price <= 0:
        return NAN
    g = lambda dm: frn_price(face, idx, qm, dm, years, freq) - price
    lo, hi = -(idx + 0.999 * freq), 200.0
    if g(lo) != g(lo) or g(lo) < 0 or g(hi) > 0:
        return NAN
    return float(optimize.brentq(g, lo, hi, xtol=1e-15, rtol=1e-15, maxiter=500))


def immunization_weights(dl, d1, d2):
    if bad(dl, d1, d2) or d1 == d2:
        return NAN
    return (dl - d2) / (d1 - d2)


def duration_gap(da, dl, a, l):
    if bad(da, dl, a, l) or a <= 0:
        return NAN
    return da - l / a * dl


def portfolio_duration(w, d):
    w, d = np.asarray(w, float), np.asarray(d, float)
    if len(w) == 0 or len(w) != len(d):
        return NAN
    return float(np.dot(w, d))


def bond_bootstrap_discount_factors(prices, coupons, freq):
    prices, coupons = np.asarray(prices, float), np.asarray(coupons, float)
    n = len(prices)
    if n == 0 or len(coupons) != n or freq < 1:
        return np.array([])
    d = []
    for k in range(n):
        c = 100 * coupons[k] / freq
        d.append((prices[k] - c * sum(d)) / (100 + c))
    d = np.array(d)
    return np.full(n, NAN) if np.any(np.isnan(d)) else d


def spot_rates_from_bond_prices(prices, coupons, freq, m):
    d = bond_bootstrap_discount_factors(prices, coupons, freq)
    out = []
    for k, x in enumerate(d):
        t = (k + 1) / freq
        if not (x > 0):
            out.append(NAN)
        elif m == 0:
            out.append(-math.log(x) / t)
        else:
            out.append(m * (x ** (-1 / (m * t)) - 1))
    return np.array(out)


def forward_rates_from_bond_prices(prices, coupons, freq, m):
    d = bond_bootstrap_discount_factors(prices, coupons, freq)
    n = len(d)
    if n == 0:
        return np.array([])
    t = np.arange(1, n + 1) / freq
    out = []
    for k in range(n):
        d0, t0 = (1.0, 0.0) if k == 0 else (d[k - 1], t[k - 1])
        g = d0 / d[k]
        tau = t[k] - t0
        if not (d[k] > 0 and d0 > 0):
            out.append(NAN)
        elif m == 0:
            out.append(math.log(g) / tau)
        else:
            out.append(m * (g ** (1 / (m * tau)) - 1))
    return np.array(out)
#endif
