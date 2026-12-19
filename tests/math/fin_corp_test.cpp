// Tests for fin_corp.hpp. Expected values come from the independent Python reference at the end of this file (numpy discount-factor vectors, scipy.stats.norm, scipy.optimize.root for the
// Merton asset/volatility system, a port of the BCBS IRB formula) and hand-computed values (Altman Z of a worked example 3.05, WACC 8.88 %, the BCBS Basel II IRB benchmark risk weights
// 14.44 % / 19.65 % / 29.65 % / 49.47 % / 69.61 % / 92.32 % for PD 0.03 % .. 1 %, LGD 45 %, M 2.5); no value comes from this C++ code.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>
#include <scrub/math/fin_corp.hpp>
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

TEST(gordon_growth_value) {
  CK(gordon_growth_value(2.0, 0.09, 0.04), 40.0, 1e-12, 1e-300);
  CK(gordon_growth_value(2.0, 0.09, 0.04), 40.0, 1e-12, 1e-300);
  CK(gordon_growth_value(5.0, 0.1, 0.0), 50.0, 1e-12, 1e-300);
  CK(gordon_growth_value(1.5, 0.08, -0.02), 15.0, 1e-12, 1e-300);
  CHECK_NAN(gordon_growth_value(2.0, 0.04, 0.04));
  CHECK_NAN(gordon_growth_value(2.0, 0.03, 0.05));
  CHECK_NAN(gordon_growth_value(NaN, 0.09, 0.04));
}

TEST(terminal_value_gordon) {
  CK(terminal_value_gordon(100.0, 0.1, 0.03), 1471.4285714285713, 1e-12, 1e-300);
  CK(terminal_value_gordon(100.0, 0.1, 0.03), 1471.4285714285713, 1e-12, 1e-300);
  CK(terminal_value_gordon(250.0, 0.08, 0.02), 4250.0, 1e-12, 1e-300);
  CK(terminal_value_gordon(100.0, 0.1, -0.01), 900.0, 1e-12, 1e-300);
  CHECK_NAN(terminal_value_gordon(100.0, 0.03, 0.03));
}

TEST(terminal_value_exit_multiple) {
  CK(terminal_value_exit_multiple(120.0, 8.5), 1020.0, 1e-13, 1e-300);
  CK(terminal_value_exit_multiple(120.0, 8.5), 1020.0, 1e-13, 1e-300);
  CK(terminal_value_exit_multiple(0.0, 10.0), 0.0, 1e-13, 1e-300);
  CK(terminal_value_exit_multiple(-5.0, 8.0), -40.0, 1e-13, 1e-300);
  CHECK_NAN(terminal_value_exit_multiple(NaN, 8.0));
}

TEST(ddm_two_stage) {
  CK(ddm_two_stage(2.0, 0.15, 5, 0.04, 0.1), 54.74416165790129, 1e-12, 1e-300);
  CK(ddm_two_stage(1.0, 0.25, 3, 0.05, 0.12), 24.60481960641399, 1e-12, 1e-300);
  CK(ddm_two_stage(1.0, 0.08, 0, 0.04, 0.1), 17.333333333333332, 1e-12, 1e-300);
  CK(ddm_two_stage(1.0, 0.1, 10, 0.04, 0.1), 27.333333333333332, 1e-12, 1e-300);
  CHECK_NAN(ddm_two_stage(2.0, 0.15, 5, 0.12, 0.1));
  CHECK_NAN(ddm_two_stage(2.0, 0.15, -1, 0.04, 0.1));
}

TEST(ddm_h_model) {
  CK(ddm_h_model(2.0, 0.12, 0.06, 0.2, 5.0), 58.66666666666667, 1e-12, 1e-300);
  CK(ddm_h_model(2.0, 0.12, 0.06, 0.2, 5.0), 58.66666666666668, 1e-12, 1e-300);
  CK(ddm_h_model(1.0, 0.1, 0.04, 0.04, 3.0), 17.333333333333332, 1e-12, 1e-300);
  CK(ddm_h_model(1.0, 0.1, 0.04, 0.12, 0.0), 17.333333333333332, 1e-12, 1e-300);
  CHECK_NAN(ddm_h_model(1.0, 0.04, 0.04, 0.12, 5.0));
}

TEST(ddm_multi_stage) {
  CK(ddm_multi_stage(2.0, V{0.2, 0.15, 0.1, 0.06}, 0.1, 0.04), 47.04132231404958, 1e-12, 1e-300);
  CK(ddm_multi_stage(1.0, V{0.05}, 0.09, 0.03), 17.500000000000004, 1e-12, 1e-300);
  CK(ddm_multi_stage(1.0, V{}, 0.09, 0.03), 17.166666666666668, 1e-12, 1e-300);
  CHECK_NAN(ddm_multi_stage(1.0, V{0.1, 0.1}, 0.09, 0.09));
  CHECK_NAN(ddm_multi_stage(1.0, V{0.1, NaN}, 0.09, 0.03));
}

TEST(growing_annuity_pv) {
  CK(growing_annuity_pv(100.0, 0.05, 0.05, 10.0), 952.3809523809523, 1e-12, 1e-300);
  CK(growing_annuity_pv(100.0, 0.08, 0.03, 10.0), 755.0133691149122, 1e-12, 1e-300);
  CK(growing_annuity_pv(100.0, 0.05, 0.05, 10.0), 952.3809523809523, 1e-12, 1e-300);
  CK(growing_annuity_pv(100.0, 0.05, -0.02, 20.0), 1069.1222525190428, 1e-12, 1e-300);
  CK(growing_annuity_pv(100.0, 0.08, 0.03, 0.0), 0.0, 1e-12, 1e-300);
  CK(growing_annuity_pv(100.0, 0.08, 0.03, 7.5), 598.377647594719, 1e-12, 1e-300);
  CHECK_NAN(growing_annuity_pv(100.0, 0.08, 0.03, -1.0));
}

TEST(growing_annuity_fv) {
  CK(growing_annuity_fv(100.0, 0.08, 0.03, 10.0), 1630.017235857332, 1e-12, 1e-300);
  CK(growing_annuity_fv(100.0, 0.05, 0.05, 10.0), 1551.3282159785163, 1e-12, 1e-300);
  CK(growing_annuity_fv(100.0, 0.05, -0.02, 20.0), 2836.699619127611, 1e-12, 1e-300);
  CK(growing_annuity_fv(100.0, 0.08, 0.03, 0.0), 0.0, 1e-12, 1e-300);
  CHECK_NAN(growing_annuity_fv(100.0, 0.08, 0.03, -1.0));
}

TEST(growing_perpetuity_pv) {
  CK(growing_perpetuity_pv(100.0, 0.08, 0.03), 2000.0, 1e-12, 1e-300);
  CK(growing_perpetuity_pv(100.0, 0.08, 0.03), 2000.0, 1e-12, 1e-300);
  CK(growing_perpetuity_pv(50.0, 0.05, 0.0), 1000.0, 1e-12, 1e-300);
  CK(growing_perpetuity_pv(50.0, 0.05, -0.01), 833.3333333333333, 1e-12, 1e-300);
  CHECK_NAN(growing_perpetuity_pv(50.0, 0.03, 0.03));
}

TEST(dcf_enterprise_value) {
  CK(dcf_enterprise_value(V{100.0, 110.0, 121.0, 130.0, 138.0}, 0.09, 0.025), 1873.8986143896577, 1e-12, 1e-300);
  CK(dcf_enterprise_value(V{50.0}, 0.1, 0.0), 499.99999999999994, 1e-12, 1e-300);
  CK(dcf_enterprise_value(V{100.0, 90.0, 80.0}, 0.12, -0.03), 586.2032312925169, 1e-12, 1e-300);
  CHECK_NAN(dcf_enterprise_value(V{100.0, 110.0}, 0.05, 0.05));
  CHECK_NAN(dcf_enterprise_value(V{}, 0.1, 0.02));
}

TEST(dcf_value_with_terminal) {
  CK(dcf_value_with_terminal(V{100.0, 110.0, 121.0}, 0.09, 1500.0), 1436.0373397043616, 1e-12, 1e-300);
  CK(dcf_value_with_terminal(V{50.0}, 0.1, 600.0), 590.9090909090909, 1e-12, 1e-300);
  CK(dcf_value_with_terminal(V{100.0, 90.0}, 0.0, 0.0), 190.0, 1e-12, 1e-300);
  CHECK_NAN(dcf_value_with_terminal(V{}, 0.1, 100.0));
}

TEST(residual_income_value) {
  CK(residual_income_value(50.0, V{5.0, 6.0, 6.5, 7.0}, 0.1, 0.02), 130.12772351615325, 1e-12, 1e-300);
  CK(residual_income_value(100.0, V{0.0, 0.0}, 0.1, 0.0), 100.0, 1e-12, 1e-300);
  CK(residual_income_value(100.0, V{-2.0, -1.0, 0.0}, 0.09, -0.1), 97.32345762141235, 1e-12, 1e-300);
  CHECK_NAN(residual_income_value(100.0, V{5.0}, 0.05, 0.05));
}

TEST(implied_growth_rate) {
  CK(implied_growth_rate(52.0, 2.0, 0.08), 0.04, 1e-12, 1e-300);
  CK(implied_growth_rate(40.0, 1.923076923, 0.09), 0.04000000000190825, 1e-12, 1e-300);
  CK(implied_growth_rate(50.0, 2.0, 0.08), 0.038461538461538464, 1e-12, 1e-300);
  CK(implied_growth_rate(100.0, 0.0, 0.07), 0.07, 1e-12, 1e-300);
  CHECK_NAN(implied_growth_rate(-5.0, 1.0, 0.08));
}

TEST(wacc) {
  CK(wacc(600.0, 400.0, 0.12, 0.06, 0.3), 0.0888, 1e-12, 1e-300);
  CK(wacc(600.0, 400.0, 0.12, 0.06, 0.3), 0.08879999999999999, 1e-12, 1e-300);
  CK(wacc(1000.0, 0.0, 0.1, 0.05, 0.25), 0.1, 1e-12, 1e-300);
  CK(wacc(0.0, 500.0, 0.1, 0.05, 0.25), 0.037500000000000006, 1e-12, 1e-300);
  CK(wacc(300.0, 700.0, 0.15, 0.07, 0.0), 0.094, 1e-12, 1e-300);
  CHECK_NAN(wacc(0.0, 0.0, 0.1, 0.05, 0.3));
  CHECK_NAN(wacc(-1.0, 5.0, 0.1, 0.05, 0.3));
}

TEST(cost_of_equity_capm) {
  CK(cost_of_equity_capm(0.03, 1.2, 0.05), 0.09, 1e-13, 1e-16);
  CK(cost_of_equity_capm(0.03, 1.2, 0.05), 0.09, 1e-13, 1e-16);
  CK(cost_of_equity_capm(0.02, 0.0, 0.06), 0.02, 1e-13, 1e-16);
  CK(cost_of_equity_capm(0.03, -0.3, 0.05), 0.015, 1e-13, 1e-16);
  CHECK_NAN(cost_of_equity_capm(0.03, NaN, 0.05));
}

TEST(cost_of_equity_ddm) {
  CK(cost_of_equity_ddm(2.1, 40.0, 0.04), 0.0925, 1e-13, 1e-16);
  CK(cost_of_equity_ddm(2.1, 40.0, 0.04), 0.0925, 1e-13, 1e-16);
  CK(cost_of_equity_ddm(1.0, 25.0, 0.0), 0.04, 1e-13, 1e-16);
  CK(cost_of_equity_ddm(1.0, 25.0, -0.02), 0.02, 1e-13, 1e-16);
  CHECK_NAN(cost_of_equity_ddm(1.0, 0.0, 0.03));
}

TEST(cost_of_equity_mm) {
  CK(cost_of_equity_mm(0.1, 0.05, 0.5, 0.0), 0.125, 1e-13, 1e-16);
  CK(cost_of_equity_mm(0.1, 0.05, 0.5, 0.0), 0.125, 1e-13, 1e-16);
  CK(cost_of_equity_mm(0.1, 0.05, 0.5, 0.3), 0.11750000000000001, 1e-13, 1e-16);
  CK(cost_of_equity_mm(0.1, 0.05, 0.0, 0.3), 0.1, 1e-13, 1e-16);
  CHECK_NAN(cost_of_equity_mm(0.1, 0.05, -0.5, 0.3));
}

TEST(after_tax_cost_of_debt) {
  CK(after_tax_cost_of_debt(0.06, 0.3), 0.042, 1e-13, 1e-16);
  CK(after_tax_cost_of_debt(0.06, 0.3), 0.041999999999999996, 1e-13, 1e-16);
  CK(after_tax_cost_of_debt(0.06, 0.0), 0.06, 1e-13, 1e-16);
  CK(after_tax_cost_of_debt(0.06, 1.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(after_tax_cost_of_debt(0.06, 1.5));
  CK(after_tax_cost_of_debt(-0.01, 0.2), -0.008, 1e-13, 1e-16);
}

TEST(levered_beta) {
  CK(levered_beta(1.0, 0.5, 0.4), 1.3, 1e-13, 1e-16);
  CK(levered_beta(1.0, 0.5, 0.4), 1.3, 1e-13, 1e-16);
  CK(levered_beta(0.8, 1.0, 0.25), 1.4000000000000001, 1e-13, 1e-16);
  CK(levered_beta(1.2, 0.0, 0.3), 1.2, 1e-13, 1e-16);
  CHECK_NAN(levered_beta(1.0, -0.5, 0.4));
}

TEST(unlevered_beta) {
  CK(unlevered_beta(1.3, 0.5, 0.4), 1.0, 1e-13, 1e-16);
  CK(unlevered_beta(1.3, 0.5, 0.4), 1.0, 1e-13, 1e-16);
  CK(unlevered_beta(1.1, 1.0, 0.25), 0.6285714285714287, 1e-13, 1e-16);
  CK(unlevered_beta(1.2, 0.0, 0.3), 1.2, 1e-13, 1e-16);
  CHECK_NAN(unlevered_beta(1.0, -0.5, 0.4));
}

TEST(cost_of_preferred) {
  CK(cost_of_preferred(5.0, 50.0), 0.1, 1e-13, 1e-16);
  CK(cost_of_preferred(5.0, 50.0), 0.1, 1e-13, 1e-16);
  CK(cost_of_preferred(2.5, 31.25), 0.08, 1e-13, 1e-16);
  CK(cost_of_preferred(0.0, 20.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(cost_of_preferred(5.0, 0.0));
}

TEST(enterprise_value) {
  CK(enterprise_value(1000.0, 300.0, 100.0, 20.0, 0.0), 1220.0, 1e-13, 1e-13);
  CK(enterprise_value(1000.0, 300.0, 100.0, 20.0, 0.0), 1220.0, 1e-13, 1e-13);
  CK(enterprise_value(1000.0, 0.0, 0.0, 0.0, 0.0), 1000.0, 1e-13, 1e-13);
  CK(enterprise_value(500.0, 100.0, 700.0, 0.0, 50.0), -50.0, 1e-13, 1e-13);
  CHECK_NAN(enterprise_value(NaN, 1.0, 1.0, 0.0, 0.0));
}

TEST(equity_value_from_ev) {
  CK(equity_value_from_ev(1220.0, 300.0, 100.0, 20.0, 0.0), 1000.0, 1e-13, 1e-13);
  CK(equity_value_from_ev(1220.0, 300.0, 100.0, 20.0, 0.0), 1000.0, 1e-13, 1e-13);
  CK(equity_value_from_ev(2000.0, 500.0, 50.0, 0.0, 100.0), 1450.0, 1e-13, 1e-13);
  CK(equity_value_from_ev(500.0, 600.0, 0.0, 0.0, 0.0), -100.0, 1e-13, 1e-13);
  CHECK_NAN(equity_value_from_ev(NaN, 1.0, 1.0, 0.0, 0.0));
}

TEST(equity_value_per_share) {
  CK(equity_value_per_share(1000.0, 50.0), 20.0, 1e-13, 1e-16);
  CK(equity_value_per_share(1000.0, 50.0), 20.0, 1e-13, 1e-16);
  CK(equity_value_per_share(-100.0, 10.0), -10.0, 1e-13, 1e-16);
  CK(equity_value_per_share(0.0, 10.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(equity_value_per_share(1000.0, 0.0));
}

TEST(free_cash_flow_to_firm) {
  CK(free_cash_flow_to_firm(200.0, 0.25, 40.0, 60.0, 10.0), 120.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_firm(200.0, 0.25, 40.0, 60.0, 10.0), 120.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_firm(100.0, 0.3, 0.0, 0.0, 0.0), 70.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_firm(50.0, 0.2, 10.0, 80.0, -5.0), -25.0, 1e-13, 1e-13);
  CHECK_NAN(free_cash_flow_to_firm(NaN, 0.2, 1.0, 1.0, 1.0));
}

TEST(free_cash_flow_to_equity) {
  CK(free_cash_flow_to_equity(120.0, 40.0, 60.0, 10.0, 25.0), 115.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_equity(120.0, 40.0, 60.0, 10.0, 25.0), 115.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_equity(100.0, 0.0, 0.0, 0.0, 0.0), 100.0, 1e-13, 1e-13);
  CK(free_cash_flow_to_equity(80.0, 20.0, 150.0, 5.0, -10.0), -65.0, 1e-13, 1e-13);
  CHECK_NAN(free_cash_flow_to_equity(NaN, 1.0, 1.0, 1.0, 1.0));
}

TEST(ev_to_ebitda) {
  CK(ev_to_ebitda(1200.0, 150.0), 8.0, 1e-13, 1e-16);
  CK(ev_to_ebitda(1220.0, 150.0), 8.133333333333333, 1e-13, 1e-16);
  CK(ev_to_ebitda(1000.0, -50.0), -20.0, 1e-13, 1e-16);
  CHECK_NAN(ev_to_ebitda(1000.0, 0.0));
  CHECK_NAN(ev_to_ebitda(NaN, 100.0));
}

TEST(peg_ratio) {
  CK(peg_ratio(24.0, 15.0), 1.6, 1e-13, 1e-16);
  CK(peg_ratio(24.0, 15.0), 1.6, 1e-13, 1e-16);
  CK(peg_ratio(12.0, 20.0), 0.6, 1e-13, 1e-16);
  CHECK_NAN(peg_ratio(30.0, 0.0));
  CHECK_NAN(peg_ratio(30.0, -5.0));
}

TEST(graham_number) {
  CK(graham_number(4.0, 25.0), 47.43416490252569, 1e-13, 1e-16);
  CK(graham_number(4.0, 25.0), 47.43416490252569, 1e-13, 1e-16);
  CK(graham_number(2.5, 18.0), 31.81980515339464, 1e-13, 1e-16);
  CHECK_NAN(graham_number(-1.0, 10.0));
  CHECK_NAN(graham_number(3.0, 0.0));
}

TEST(earnings_per_share) {
  CK(earnings_per_share(500.0, 50.0, 100.0), 4.5, 1e-13, 1e-16);
  CK(earnings_per_share(500.0, 50.0, 100.0), 4.5, 1e-13, 1e-16);
  CK(earnings_per_share(500.0, 0.0, 250.0), 2.0, 1e-13, 1e-16);
  CK(earnings_per_share(-30.0, 0.0, 10.0), -3.0, 1e-13, 1e-16);
  CHECK_NAN(earnings_per_share(500.0, 50.0, 0.0));
}

TEST(diluted_eps_treasury_stock) {
  CK(diluted_eps_treasury_stock(500.0, 100.0, 20.0, 30.0, 50.0), 4.62962962962963, 1e-13, 1e-16);
  CK(diluted_eps_treasury_stock(500.0, 100.0, 20.0, 30.0, 50.0), 4.62962962962963, 1e-13, 1e-16);
  CK(diluted_eps_treasury_stock(500.0, 100.0, 20.0, 60.0, 50.0), 5.0, 1e-13, 1e-16);
  CK(diluted_eps_treasury_stock(500.0, 100.0, 0.0, 30.0, 50.0), 5.0, 1e-13, 1e-16);
  CHECK_NAN(diluted_eps_treasury_stock(500.0, 0.0, 20.0, 30.0, 50.0));
}

TEST(current_ratio) {
  CK(current_ratio(300.0, 150.0), 2.0, 1e-13, 1e-16);
  CK(current_ratio(300.0, 150.0), 2.0, 1e-13, 1e-16);
  CK(current_ratio(80.0, 160.0), 0.5, 1e-13, 1e-16);
  CHECK_NAN(current_ratio(100.0, 0.0));
  CHECK_NAN(current_ratio(NaN, 100.0));
}

TEST(quick_ratio) {
  CK(quick_ratio(300.0, 100.0, 150.0), 1.3333333333333333, 1e-13, 1e-16);
  CK(quick_ratio(300.0, 100.0, 150.0), 1.3333333333333333, 1e-13, 1e-16);
  CK(quick_ratio(80.0, 80.0, 160.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(quick_ratio(100.0, 10.0, 0.0));
  CHECK_NAN(quick_ratio(NaN, 1.0, 1.0));
}

TEST(cash_ratio) {
  CK(cash_ratio(50.0, 200.0), 0.25, 1e-13, 1e-16);
  CK(cash_ratio(50.0, 150.0), 0.3333333333333333, 1e-13, 1e-16);
  CK(cash_ratio(0.0, 150.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(cash_ratio(50.0, 0.0));
  CHECK_NAN(cash_ratio(NaN, 150.0));
}

TEST(interest_coverage) {
  CK(interest_coverage(500.0, 100.0), 5.0, 1e-13, 1e-16);
  CK(interest_coverage(500.0, 100.0), 5.0, 1e-13, 1e-16);
  CK(interest_coverage(50.0, 100.0), 0.5, 1e-13, 1e-16);
  CK(interest_coverage(-20.0, 10.0), -2.0, 1e-13, 1e-16);
  CHECK_NAN(interest_coverage(500.0, 0.0));
}

TEST(debt_service_coverage) {
  CK(debt_service_coverage(240.0, 200.0), 1.2, 1e-13, 1e-16);
  CK(debt_service_coverage(240.0, 200.0), 1.2, 1e-13, 1e-16);
  CK(debt_service_coverage(150.0, 200.0), 0.75, 1e-13, 1e-16);
  CHECK_NAN(debt_service_coverage(240.0, 0.0));
  CHECK_NAN(debt_service_coverage(NaN, 200.0));
}

TEST(debt_to_equity) {
  CK(debt_to_equity(400.0, 600.0), 0.6666666666666666, 1e-13, 1e-16);
  CK(debt_to_equity(400.0, 600.0), 0.6666666666666666, 1e-13, 1e-16);
  CK(debt_to_equity(400.0, -100.0), -4.0, 1e-13, 1e-16);
  CK(debt_to_equity(0.0, 600.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(debt_to_equity(400.0, 0.0));
}

TEST(debt_ratio) {
  CK(debt_ratio(400.0, 1000.0), 0.4, 1e-13, 1e-16);
  CK(debt_ratio(400.0, 1000.0), 0.4, 1e-13, 1e-16);
  CK(debt_ratio(1200.0, 1000.0), 1.2, 1e-13, 1e-16);
  CK(debt_ratio(0.0, 1000.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(debt_ratio(400.0, 0.0));
}

TEST(equity_multiplier) {
  CK(equity_multiplier(1000.0, 400.0), 2.5, 1e-13, 1e-16);
  CK(equity_multiplier(1000.0, 400.0), 2.5, 1e-13, 1e-16);
  CK(equity_multiplier(1000.0, 1000.0), 1.0, 1e-13, 1e-16);
  CK(equity_multiplier(1000.0, -50.0), -20.0, 1e-13, 1e-16);
  CHECK_NAN(equity_multiplier(1000.0, 0.0));
}

TEST(net_debt_to_ebitda) {
  CK(net_debt_to_ebitda(900.0, 200.0, 350.0), 2.0, 1e-13, 1e-16);
  CK(net_debt_to_ebitda(900.0, 200.0, 350.0), 2.0, 1e-13, 1e-16);
  CK(net_debt_to_ebitda(100.0, 400.0, 200.0), -1.5, 1e-13, 1e-16);
  CHECK_NAN(net_debt_to_ebitda(900.0, 200.0, 0.0));
  CHECK_NAN(net_debt_to_ebitda(NaN, 200.0, 350.0));
}

TEST(degree_of_financial_leverage) {
  CK(degree_of_financial_leverage(500.0, 100.0), 1.25, 1e-13, 1e-16);
  CK(degree_of_financial_leverage(500.0, 100.0), 1.25, 1e-13, 1e-16);
  CK(degree_of_financial_leverage(500.0, 0.0), 1.0, 1e-13, 1e-16);
  CHECK_NAN(degree_of_financial_leverage(100.0, 100.0));
  CK(degree_of_financial_leverage(100.0, 150.0), -2.0, 1e-13, 1e-16);
}

TEST(degree_of_operating_leverage) {
  CK(degree_of_operating_leverage(600.0, 200.0), 3.0, 1e-13, 1e-16);
  CK(degree_of_operating_leverage(600.0, 200.0), 3.0, 1e-13, 1e-16);
  CK(degree_of_operating_leverage(300.0, 300.0), 1.0, 1e-13, 1e-16);
  CK(degree_of_operating_leverage(300.0, -50.0), -6.0, 1e-13, 1e-16);
  CHECK_NAN(degree_of_operating_leverage(300.0, 0.0));
}

TEST(return_on_equity) {
  CK(return_on_equity(120.0, 800.0), 0.15, 1e-13, 1e-16);
  CK(return_on_equity(120.0, 800.0), 0.15, 1e-13, 1e-16);
  CK(return_on_equity(-20.0, 800.0), -0.025, 1e-13, 1e-16);
  CK(return_on_equity(120.0, -100.0), -1.2, 1e-13, 1e-16);
  CHECK_NAN(return_on_equity(120.0, 0.0));
}

TEST(return_on_assets) {
  CK(return_on_assets(120.0, 1500.0), 0.08, 1e-13, 1e-16);
  CK(return_on_assets(120.0, 1500.0), 0.08, 1e-13, 1e-16);
  CK(return_on_assets(-20.0, 1500.0), -0.013333333333333334, 1e-13, 1e-16);
  CHECK_NAN(return_on_assets(120.0, 0.0));
  CHECK_NAN(return_on_assets(NaN, 1500.0));
}

TEST(return_on_invested_capital) {
  CK(return_on_invested_capital(300.0, 0.25, 1500.0), 0.15, 1e-13, 1e-16);
  CK(return_on_invested_capital(300.0, 0.25, 1500.0), 0.15, 1e-13, 1e-16);
  CK(return_on_invested_capital(-50.0, 0.25, 1500.0), -0.025, 1e-13, 1e-16);
  CK(return_on_invested_capital(300.0, 0.0, 1500.0), 0.2, 1e-13, 1e-16);
  CHECK_NAN(return_on_invested_capital(300.0, 0.25, 0.0));
}

TEST(gross_margin) {
  CK(gross_margin(1000.0, 600.0), 0.4, 1e-13, 1e-16);
  CK(gross_margin(1000.0, 600.0), 0.4, 1e-13, 1e-16);
  CK(gross_margin(1000.0, 1100.0), -0.1, 1e-13, 1e-16);
  CK(gross_margin(1000.0, 0.0), 1.0, 1e-13, 1e-16);
  CHECK_NAN(gross_margin(0.0, 0.0));
}

TEST(operating_margin) {
  CK(operating_margin(150.0, 1000.0), 0.15, 1e-13, 1e-16);
  CK(operating_margin(150.0, 1000.0), 0.15, 1e-13, 1e-16);
  CK(operating_margin(-30.0, 1000.0), -0.03, 1e-13, 1e-16);
  CHECK_NAN(operating_margin(150.0, 0.0));
  CHECK_NAN(operating_margin(NaN, 1000.0));
}

TEST(net_margin) {
  CK(net_margin(100.0, 1000.0), 0.1, 1e-13, 1e-16);
  CK(net_margin(100.0, 1000.0), 0.1, 1e-13, 1e-16);
  CK(net_margin(-30.0, 1000.0), -0.03, 1e-13, 1e-16);
  CHECK_NAN(net_margin(100.0, 0.0));
  CHECK_NAN(net_margin(NaN, 1000.0));
}

TEST(asset_turnover) {
  CK(asset_turnover(1000.0, 800.0), 1.25, 1e-13, 1e-16);
  CK(asset_turnover(1000.0, 800.0), 1.25, 1e-13, 1e-16);
  CK(asset_turnover(0.0, 800.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(asset_turnover(1000.0, 0.0));
  CHECK_NAN(asset_turnover(NaN, 800.0));
}

TEST(inventory_turnover) {
  CK(inventory_turnover(600.0, 100.0), 6.0, 1e-13, 1e-16);
  CK(inventory_turnover(600.0, 100.0), 6.0, 1e-13, 1e-16);
  CHECK_NAN(inventory_turnover(600.0, 0.0));
  CK(inventory_turnover(0.0, 100.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(inventory_turnover(NaN, 100.0));
}

TEST(receivables_turnover) {
  CK(receivables_turnover(1000.0, 125.0), 8.0, 1e-13, 1e-16);
  CK(receivables_turnover(1000.0, 125.0), 8.0, 1e-13, 1e-16);
  CHECK_NAN(receivables_turnover(1000.0, 0.0));
  CK(receivables_turnover(0.0, 125.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(receivables_turnover(NaN, 125.0));
}

TEST(days_sales_outstanding) {
  CK(days_sales_outstanding(125.0, 1000.0, 365.0), 45.625, 1e-13, 1e-16);
  CK(days_sales_outstanding(125.0, 1000.0, 365.0), 45.625, 1e-13, 1e-16);
  CK(days_sales_outstanding(60.0, 400.0, 90.0), 13.5, 1e-13, 1e-16);
  CHECK_NAN(days_sales_outstanding(125.0, 0.0, 365.0));
  CK(days_sales_outstanding(0.0, 1000.0, 365.0), 0.0, 1e-13, 1e-16);
}

TEST(days_inventory_outstanding) {
  CK(days_inventory_outstanding(100.0, 600.0, 365.0), 60.833333333333336, 1e-13, 1e-16);
  CK(days_inventory_outstanding(100.0, 600.0, 365.0), 60.83333333333333, 1e-13, 1e-16);
  CK(days_inventory_outstanding(30.0, 150.0, 90.0), 18.0, 1e-13, 1e-16);
  CHECK_NAN(days_inventory_outstanding(100.0, 0.0, 365.0));
  CK(days_inventory_outstanding(0.0, 600.0, 365.0), 0.0, 1e-13, 1e-16);
}

TEST(days_payables_outstanding) {
  CK(days_payables_outstanding(75.0, 600.0, 365.0), 45.625, 1e-13, 1e-16);
  CK(days_payables_outstanding(75.0, 600.0, 365.0), 45.625, 1e-13, 1e-16);
  CK(days_payables_outstanding(20.0, 150.0, 90.0), 12.0, 1e-13, 1e-16);
  CHECK_NAN(days_payables_outstanding(75.0, 0.0, 365.0));
  CK(days_payables_outstanding(0.0, 600.0, 365.0), 0.0, 1e-13, 1e-16);
}

TEST(cash_conversion_cycle) {
  CK(cash_conversion_cycle(45.0, 60.0, 30.0), 75.0, 1e-13, 1e-13);
  CK(cash_conversion_cycle(45.6, 60.8, 45.6), 60.800000000000004, 1e-13, 1e-13);
  CK(cash_conversion_cycle(30.0, 20.0, 70.0), -20.0, 1e-13, 1e-13);
  CK(cash_conversion_cycle(0.0, 0.0, 0.0), 0.0, 1e-13, 1e-13);
  CHECK_NAN(cash_conversion_cycle(NaN, 1.0, 1.0));
}

TEST(dividend_payout_ratio) {
  CK(dividend_payout_ratio(40.0, 100.0), 0.4, 1e-13, 1e-16);
  CK(dividend_payout_ratio(40.0, 100.0), 0.4, 1e-13, 1e-16);
  CK(dividend_payout_ratio(0.0, 100.0), 0.0, 1e-13, 1e-16);
  CK(dividend_payout_ratio(150.0, 100.0), 1.5, 1e-13, 1e-16);
  CHECK_NAN(dividend_payout_ratio(40.0, 0.0));
}

TEST(free_cash_flow_yield) {
  CK(free_cash_flow_yield(80.0, 1600.0), 0.05, 1e-13, 1e-16);
  CK(free_cash_flow_yield(80.0, 1600.0), 0.05, 1e-13, 1e-16);
  CK(free_cash_flow_yield(-20.0, 1600.0), -0.0125, 1e-13, 1e-16);
  CHECK_NAN(free_cash_flow_yield(80.0, 0.0));
  CHECK_NAN(free_cash_flow_yield(NaN, 1600.0));
}

TEST(altman_z_score) {
  CK(altman_z_score(50.0, 120.0, 40.0, 300.0, 500.0, 400.0, 200.0), 3.05, 1e-13, 1e-13);
  CK(altman_z_score(50.0, 120.0, 40.0, 300.0, 500.0, 400.0, 200.0), 3.05, 1e-13, 1e-13);
  CK(altman_z_score(-30.0, -50.0, -10.0, 40.0, 250.0, 400.0, 360.0), 0.3441666666666666, 1e-13, 1e-13);
  CK(altman_z_score(20.0, 60.0, 30.0, 200.0, 420.0, 350.0, 150.0), 2.591428571428571, 1e-13, 1e-13);
  CHECK_NAN(altman_z_score(50.0, 120.0, 40.0, 300.0, 500.0, 0.0, 200.0));
  CHECK_NAN(altman_z_score(50.0, 120.0, 40.0, 300.0, 500.0, 400.0, 0.0));
}

TEST(altman_z_prime) {
  CK(altman_z_prime(50.0, 120.0, 40.0, 200.0, 500.0, 400.0, 200.0), 2.321925, 1e-12, 1e-13);
  CK(altman_z_prime(50.0, 120.0, 40.0, 200.0, 500.0, 400.0, 200.0), 2.321925, 1e-13, 1e-13);
  CK(altman_z_prime(-30.0, -50.0, -10.0, 40.0, 250.0, 400.0, 360.0), 0.43309166666666665, 1e-13, 1e-13);
  CK(altman_z_prime(20.0, 60.0, 30.0, 150.0, 420.0, 350.0, 200.0), 1.9650857142857143, 1e-13, 1e-13);
  CHECK_NAN(altman_z_prime(50.0, 120.0, 40.0, 200.0, 500.0, 400.0, -1.0));
}

TEST(altman_z_double_prime) {
  CK(altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 400.0, 200.0, 0.0), 3.52, 1e-13, 1e-13);
  CK(altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 400.0, 200.0, 0.0), 3.5199999999999996, 1e-13, 1e-13);
  CK(altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 400.0, 200.0, 3.25), 6.77, 1e-13, 1e-13);
  CK(altman_z_double_prime(-30.0, -50.0, -10.0, 40.0, 400.0, 360.0, 0.0), -0.9508333333333332, 1e-13, 1e-13);
  CHECK_NAN(altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 0.0, 200.0, 0.0));
}

TEST(altman_z_zone) {
  CHECK(altman_z_zone(1.5, 0) == 0);
  CHECK(altman_z_zone(2.3, 0) == 1);
  CHECK(altman_z_zone(3.05, 0) == 2);
  CHECK(altman_z_zone(3.05, 0) == 2);
  CHECK(altman_z_zone(1.5, 0) == 0);
  CHECK(altman_z_zone(2.3, 0) == 1);
  CHECK(altman_z_zone(1.0, 1) == 0);
  CHECK(altman_z_zone(2.0, 1) == 1);
  CHECK(altman_z_zone(3.0, 1) == 2);
  CHECK(altman_z_zone(0.5, 2) == 0);
  CHECK(altman_z_zone(2.7, 2) == 2);
  CHECK(altman_z_zone(3.5, 2) == 2);
  CHECK(altman_z_zone(2.0, 5) == -1);
  CHECK(altman_z_zone(NaN, 0) == -1);
}

TEST(piotroski_f_score) {
  CHECK(piotroski_f_score(100.0, 150.0, 0.08, 0.06, 0.2, 0.25, 1.5, 1.3, 100.0, 100.0, 0.4, 0.38, 0.9, 0.85) == 9);
  CHECK(piotroski_f_score(-10.0, -20.0, 0.01, 0.03, 0.4, 0.3, 0.9, 1.1, 120.0, 100.0, 0.3, 0.35, 0.7, 0.8) == 0);
  CHECK(piotroski_f_score(100.0, 150.0, 0.08, 0.06, 0.2, 0.25, 1.5, 1.3, 100.0, 100.0, 0.4, 0.38, 0.9, 0.85) == 9);
  CHECK(piotroski_f_score(-10.0, -20.0, 0.01, 0.03, 0.4, 0.3, 0.9, 1.1, 120.0, 100.0, 0.3, 0.35, 0.7, 0.8) == 0);
  CHECK(piotroski_f_score(50.0, 40.0, 0.05, 0.05, 0.3, 0.3, 1.2, 1.2, 100.0, 100.0, 0.35, 0.35, 0.8, 0.8) == 3);
  CHECK(piotroski_f_score(100.0, 150.0, 0.08, 0.06, 0.2, 0.25, 1.5, 1.3, 100.0, 100.0, 0.4, 0.38, 0.9, NaN) == -1);
}

TEST(dupont_3) {
  { auto r_ = dupont_3(100.0, 1000.0, 800.0, 400.0); CK(std::get<0>(r_), 0.1, 1e-13, 1e-16); CK(std::get<1>(r_), 1.25, 1e-13, 1e-16); CK(std::get<2>(r_), 2.0, 1e-13, 1e-16); CK(std::get<3>(r_), 0.25, 1e-13, 1e-16); }
  { auto r_ = dupont_3(100.0, 1000.0, 800.0, 400.0); CK(std::get<0>(r_), 0.1, 1e-13, 1e-16); CK(std::get<1>(r_), 1.25, 1e-13, 1e-16); CK(std::get<2>(r_), 2.0, 1e-13, 1e-16); CK(std::get<3>(r_), 0.25, 1e-13, 1e-16); }
  { auto r_ = dupont_3(-20.0, 500.0, 600.0, 300.0); CK(std::get<0>(r_), -0.04, 1e-13, 1e-16); CK(std::get<1>(r_), 0.8333333333333334, 1e-13, 1e-16); CK(std::get<2>(r_), 2.0, 1e-13, 1e-16); CK(std::get<3>(r_), -0.06666666666666667, 1e-13, 1e-16); }
  { auto r_ = dupont_3(100.0, 1000.0, 800.0, -50.0); CK(std::get<0>(r_), 0.1, 1e-13, 1e-16); CK(std::get<1>(r_), 1.25, 1e-13, 1e-16); CK(std::get<2>(r_), -16.0, 1e-13, 1e-16); CK(std::get<3>(r_), -2.0, 1e-13, 1e-16); }
  { auto r_ = dupont_3(100.0, 0.0, 800.0, 400.0); CHECK_NAN(std::get<0>(r_)); CK(std::get<1>(r_), 0.0, 1e-13, 1e-16); CK(std::get<2>(r_), 2.0, 1e-13, 1e-16); CHECK_NAN(std::get<3>(r_)); }
}

TEST(dupont_5) {
  { auto r_ = dupont_5(70.0, 100.0, 120.0, 1000.0, 800.0, 400.0); CK(std::get<0>(r_), 0.7, 1e-13, 1e-16); CK(std::get<1>(r_), 0.8333333333333334, 1e-13, 1e-16); CK(std::get<2>(r_), 0.12, 1e-13, 1e-16); CK(std::get<3>(r_), 1.25, 1e-13, 1e-16); CK(std::get<4>(r_), 2.0, 1e-13, 1e-16); CK(std::get<5>(r_), 0.175, 1e-13, 1e-16); }
  { auto r_ = dupont_5(70.0, 100.0, 120.0, 1000.0, 800.0, 400.0); CK(std::get<0>(r_), 0.7, 1e-13, 1e-16); CK(std::get<1>(r_), 0.8333333333333334, 1e-13, 1e-16); CK(std::get<2>(r_), 0.12, 1e-13, 1e-16); CK(std::get<3>(r_), 1.25, 1e-13, 1e-16); CK(std::get<4>(r_), 2.0, 1e-13, 1e-16); CK(std::get<5>(r_), 0.17500000000000002, 1e-13, 1e-16); }
  { auto r_ = dupont_5(-20.0, -10.0, 15.0, 500.0, 600.0, 300.0); CK(std::get<0>(r_), 2.0, 1e-13, 1e-16); CK(std::get<1>(r_), -0.6666666666666666, 1e-13, 1e-16); CK(std::get<2>(r_), 0.03, 1e-13, 1e-16); CK(std::get<3>(r_), 0.8333333333333334, 1e-13, 1e-16); CK(std::get<4>(r_), 2.0, 1e-13, 1e-16); CK(std::get<5>(r_), -0.06666666666666667, 1e-13, 1e-16); }
  { auto r_ = dupont_5(70.0, 100.0, 0.0, 1000.0, 800.0, 400.0); CK(std::get<0>(r_), 0.7, 1e-13, 1e-16); CHECK_NAN(std::get<1>(r_)); CK(std::get<2>(r_), 0.0, 1e-13, 1e-16); CK(std::get<3>(r_), 1.25, 1e-13, 1e-16); CK(std::get<4>(r_), 2.0, 1e-13, 1e-16); CHECK_NAN(std::get<5>(r_)); }
  { auto r_ = dupont_5(70.0, 100.0, 120.0, 1000.0, 800.0, 0.0); CK(std::get<0>(r_), 0.7, 1e-13, 1e-16); CK(std::get<1>(r_), 0.8333333333333334, 1e-13, 1e-16); CK(std::get<2>(r_), 0.12, 1e-13, 1e-16); CK(std::get<3>(r_), 1.25, 1e-13, 1e-16); CHECK_NAN(std::get<4>(r_)); CHECK_NAN(std::get<5>(r_)); }
}

TEST(merton_distance_to_default) {
  CK(merton_distance_to_default(100.0, 80.0, 0.05, 0.2, 1.0), 1.2657177565710487, 1e-12, 1e-14);
  CK(merton_distance_to_default(100.0, 80.0, 0.05, 0.2, 1.0), 1.2657177565710487, 1e-13, 1e-14);
  CK(merton_distance_to_default(120.0, 100.0, 0.08, 0.3, 2.0), 0.5947276128285063, 1e-13, 1e-14);
  CK(merton_distance_to_default(100.0, 150.0, 0.03, 0.25, 1.0), -1.6268604324326579, 1e-13, 1e-14);
  CHECK_NAN(merton_distance_to_default(100.0, 80.0, 0.05, 0.0, 1.0));
  CHECK_NAN(merton_distance_to_default(100.0, 80.0, 0.05, 0.2, 0.0));
  CHECK_NAN(merton_distance_to_default(100.0, 0.0, 0.05, 0.2, 1.0));
}

TEST(merton_default_probability) {
  CK(merton_default_probability(100.0, 80.0, 0.05, 0.2, 1.0), 0.10280707440266673, 1e-12, 1e-15);
  CK(merton_default_probability(120.0, 100.0, 0.08, 0.3, 2.0), 0.27601278054510314, 1e-12, 1e-15);
  CK(merton_default_probability(100.0, 150.0, 0.03, 0.25, 1.0), 0.9481166284114029, 1e-12, 1e-15);
  CHECK_NAN(merton_default_probability(100.0, 80.0, 0.05, 0.0, 1.0));
  CHECK_NAN(merton_default_probability(100.0, 80.0, 0.05, 0.2, 0.0));
  CHECK_NAN(merton_default_probability(100.0, 0.0, 0.05, 0.2, 1.0));
}

TEST(merton_equity_value) {
  CK(merton_equity_value(100.0, 80.0, 0.03, 0.25, 1.0), 24.147189642297413, 1e-10, 1e-12);
  CK(merton_equity_value(120.0, 100.0, 0.05, 0.3, 2.0), 36.1277075977102, 1e-10, 1e-12);
  CK(merton_equity_value(100.0, 150.0, 0.03, 0.25, 1.0), 0.875272188579828, 1e-10, 1e-12);
  CHECK_NAN(merton_equity_value(100.0, 80.0, 0.03, 0.0, 1.0));
}

TEST(merton_credit_spread) {
  CK(merton_credit_spread(100.0, 80.0, 0.03, 0.25, 2.0), 0.0248269786963234, 1e-08, 1e-12);
  CK(merton_credit_spread(120.0, 100.0, 0.05, 0.3, 2.0), 0.037937436280543496, 1e-08, 1e-12);
  CK(merton_credit_spread(100.0, 150.0, 0.03, 0.25, 1.0), 0.3842563600575467, 1e-08, 1e-12);
  CK(merton_credit_spread(300.0, 80.0, 0.03, 0.2, 1.0), 3.8682251846111626e-13, 1e-08, 1e-12);
  CHECK_NAN(merton_credit_spread(100.0, 80.0, 0.03, 0.0, 1.0));
}

TEST(merton_asset_value_and_vol) {
  { auto r_ = merton_asset_value_and_vol(30.0, 0.5, 70.0, 0.03, 1.0); CK(std::get<0>(r_), 97.8935086855766, 1e-07, 1e-10); CK(std::get<1>(r_), 0.15434726362174994, 1e-07, 1e-10); }
  { auto r_ = merton_asset_value_and_vol(50.0, 0.4, 100.0, 0.02, 2.0); CK(std::get<0>(r_), 145.94069681128974, 1e-07, 1e-10); CK(std::get<1>(r_), 0.13884256924695573, 1e-07, 1e-10); }
  { auto r_ = merton_asset_value_and_vol(80.0, 0.3, 40.0, 0.04, 1.0); CK(std::get<0>(r_), 118.4315775337681, 1e-07, 1e-10); CK(std::get<1>(r_), 0.2026486574504446, 1e-07, 1e-10); }
  { auto r_ = merton_asset_value_and_vol(30.0, 0.5, 0.0, 0.03, 1.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); }
  { auto r_ = merton_asset_value_and_vol(0.0, 0.5, 70.0, 0.03, 1.0); CHECK_NAN(std::get<0>(r_)); CHECK_NAN(std::get<1>(r_)); }
}

TEST(expected_loss) {
  CK(expected_loss(0.02, 0.45, 1000000.0), 9000.0, 1e-13, 1e-13);
  CK(expected_loss(0.02, 0.45, 1000000.0), 9000.000000000002, 1e-13, 1e-13);
  CK(expected_loss(0.0, 0.45, 1000000.0), 0.0, 1e-13, 1e-13);
  CK(expected_loss(1.0, 1.0, 500.0), 500.0, 1e-13, 1e-13);
  CHECK_NAN(expected_loss(1.2, 0.45, 100.0));
}

TEST(vasicek_default_rate_quantile) {
  CK(vasicek_default_rate_quantile(0.05, 0.0, 0.999), 0.05, 1e-10, 1e-14);
  CK(vasicek_default_rate_quantile(0.01, 0.12, 0.999), 0.09032583132606531, 1e-10, 1e-14);
  CK(vasicek_default_rate_quantile(0.02, 0.2, 0.99), 0.12860982493247136, 1e-10, 1e-14);
  CK(vasicek_default_rate_quantile(0.05, 0.0, 0.999), 0.049999999999999975, 1e-10, 1e-14);
  CK(vasicek_default_rate_quantile(0.001, 0.15, 0.9995), 0.024446140266210857, 1e-10, 1e-14);
  CHECK_NAN(vasicek_default_rate_quantile(0.0, 0.12, 0.999));
  CHECK_NAN(vasicek_default_rate_quantile(0.01, 1.0, 0.999));
}

TEST(irb_asset_correlation_corporate) {
  CK(irb_asset_correlation_corporate(0.0003), 0.2382134327523675, 1e-12, 1e-15);
  CK(irb_asset_correlation_corporate(0.01), 0.192783679165516, 1e-12, 1e-15);
  CK(irb_asset_correlation_corporate(0.05), 0.12985019983486787, 1e-12, 1e-15);
  CK(irb_asset_correlation_corporate(0.5), 0.12000000000166655, 1e-12, 1e-15);
  CHECK_NAN(irb_asset_correlation_corporate(0.0));
  CHECK_NAN(irb_asset_correlation_corporate(1.0));
}

TEST(irb_capital_requirement_corporate) {
  CK(irb_capital_requirement_corporate(0.0003, 0.45, 2.5), 0.011552, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.0005, 0.45, 2.5), 0.01572, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.001, 0.45, 2.5), 0.023719999999999998, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.0025, 0.45, 2.5), 0.039576, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.005, 0.45, 2.5), 0.055688, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.01, 0.45, 2.5), 0.073856, 0.001, 1e-14);
  CK(irb_capital_requirement_corporate(0.01, 0.45, 2.5), 0.07385344111364114, 1e-10, 1e-14);
  CK(irb_capital_requirement_corporate(0.0003, 0.45, 2.5), 0.011554853832932801, 1e-10, 1e-14);
  CK(irb_capital_requirement_corporate(0.05, 0.45, 1.0), 0.10551951867900079, 1e-10, 1e-14);
  CK(irb_capital_requirement_corporate(0.02, 0.6, 5.0), 0.15643745197485323, 1e-10, 1e-14);
  CK(irb_capital_requirement_corporate(0.005, 0.25, 2.5), 0.030938549498716262, 1e-10, 1e-14);
  CHECK_NAN(irb_capital_requirement_corporate(0.0, 0.45, 2.5));
  CHECK_NAN(irb_capital_requirement_corporate(0.01, 1.2, 2.5));
}

TEST(sustainable_growth_rate) {
  CK(sustainable_growth_rate(0.15, 0.4), 0.0989010989010989, 1e-13, 1e-16);
  CK(sustainable_growth_rate(0.15, 0.4), 0.0989010989010989, 1e-13, 1e-16);
  CK(sustainable_growth_rate(0.2, 0.0), 0.25, 1e-13, 1e-16);
  CK(sustainable_growth_rate(0.2, 1.0), 0.0, 1e-13, 1e-16);
  CK(sustainable_growth_rate(0.12, 0.25), 0.0989010989010989, 1e-13, 1e-16);
  CHECK_NAN(sustainable_growth_rate(1.2, 0.0));
}

TEST(internal_growth_rate) {
  CK(internal_growth_rate(0.08, 0.4), 0.05042016806722689, 1e-13, 1e-16);
  CK(internal_growth_rate(0.08, 0.4), 0.05042016806722689, 1e-13, 1e-16);
  CK(internal_growth_rate(0.1, 0.0), 0.11111111111111112, 1e-13, 1e-16);
  CK(internal_growth_rate(0.1, 1.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(internal_growth_rate(1.5, 0.0));
}

TEST(break_even_units) {
  CK(break_even_units(10000.0, 25.0, 15.0), 1000.0, 1e-13, 1e-16);
  CK(break_even_units(10000.0, 25.0, 15.0), 1000.0, 1e-13, 1e-16);
  CK(break_even_units(0.0, 25.0, 15.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(break_even_units(10000.0, 15.0, 15.0));
  CHECK_NAN(break_even_units(10000.0, 10.0, 15.0));
}

TEST(break_even_revenue) {
  CK(break_even_revenue(10000.0, 0.4), 25000.0, 1e-13, 1e-16);
  CK(break_even_revenue(10000.0, 0.4), 25000.0, 1e-13, 1e-16);
  CK(break_even_revenue(10000.0, 1.0), 10000.0, 1e-13, 1e-16);
  CHECK_NAN(break_even_revenue(10000.0, 0.0));
  CHECK_NAN(break_even_revenue(10000.0, 1.5));
}

TEST(margin_of_safety) {
  CK(margin_of_safety(40000.0, 25000.0), 0.375, 1e-13, 1e-16);
  CK(margin_of_safety(40000.0, 25000.0), 0.375, 1e-13, 1e-16);
  CK(margin_of_safety(20000.0, 25000.0), -0.25, 1e-13, 1e-16);
  CHECK_NAN(margin_of_safety(0.0, 25000.0));
  CHECK_NAN(margin_of_safety(NaN, 1.0));
}

TEST(economic_order_quantity) {
  CK(economic_order_quantity(1000.0, 10.0, 2.0), 100.0, 1e-13, 1e-16);
  CK(economic_order_quantity(1000.0, 10.0, 2.0), 100.0, 1e-13, 1e-16);
  CK(economic_order_quantity(12000.0, 50.0, 3.5), 585.5400437691198, 1e-13, 1e-16);
  CK(economic_order_quantity(0.0, 10.0, 2.0), 0.0, 1e-13, 1e-16);
  CHECK_NAN(economic_order_quantity(1000.0, 10.0, 0.0));
}

TEST(reorder_point) {
  CK(reorder_point(20.0, 7.0, 35.0), 175.0, 1e-13, 1e-16);
  CK(reorder_point(20.0, 7.0, 0.0), 140.0, 1e-13, 1e-16);
  CK(reorder_point(20.0, 7.0, 35.0), 175.0, 1e-13, 1e-16);
  CK(reorder_point(0.0, 7.0, 10.0), 10.0, 1e-13, 1e-16);
  CHECK_NAN(reorder_point(20.0, -1.0, 0.0));
}

TEST(safety_stock) {
  CK(safety_stock(0.95, 10.0, 4.0), 32.897072539029445, 1e-12, 1e-13);
  CK(safety_stock(0.99, 25.0, 2.5), 91.95697389824443, 1e-12, 1e-13);
  CK(safety_stock(0.5, 10.0, 4.0), 0.0, 1e-12, 1e-13);
  CHECK_NAN(safety_stock(1.0, 10.0, 4.0));
  CHECK_NAN(safety_stock(0.95, -1.0, 4.0));
}

TEST(newsvendor_critical_ratio) {
  CK(newsvendor_critical_ratio(10.0, 6.0, 2.0), 0.5, 1e-13, 1e-16);
  CK(newsvendor_critical_ratio(10.0, 6.0, 2.0), 0.5, 1e-13, 1e-16);
  CK(newsvendor_critical_ratio(10.0, 6.0, 0.0), 0.4, 1e-13, 1e-16);
  CHECK_NAN(newsvendor_critical_ratio(10.0, 10.0, 0.0));
  CHECK_NAN(newsvendor_critical_ratio(10.0, 6.0, 7.0));
  CK(newsvendor_critical_ratio(10.0, 3.0, 2.5), 0.9333333333333333, 1e-13, 1e-16);
}

TEST(newsvendor_quantity_normal) {
  CK(newsvendor_quantity_normal(10.0, 6.0, 2.0, 100.0, 20.0), 100.0, 1e-12, 1e-12);
  CK(newsvendor_quantity_normal(10.0, 6.0, 2.0, 100.0, 20.0), 100.0, 1e-12, 1e-12);
  CK(newsvendor_quantity_normal(10.0, 3.0, 0.0, 500.0, 80.0), 541.9520410166433, 1e-12, 1e-12);
  CK(newsvendor_quantity_normal(10.0, 9.0, 0.0, 50.0, 30.0), 11.553453033661988, 1e-12, 1e-12);
  CHECK_NAN(newsvendor_quantity_normal(10.0, 6.0, 2.0, 100.0, -1.0));
  CHECK_NAN(newsvendor_quantity_normal(10.0, 10.0, 2.0, 100.0, 20.0));
}

TEST(profitability_index) {
  CK(profitability_index(100.0, V{110.0}, 0.1), 1.0, 1e-13, 1e-16);
  CK(profitability_index(100.0, V{40.0, 50.0, 60.0}, 0.1), 1.2276483846731778, 1e-13, 1e-16);
  CK(profitability_index(100.0, V{20.0, 20.0}, 0.05), 0.37188208616780044, 1e-13, 1e-16);
  CK(profitability_index(100.0, V{110.0}, 0.1), 0.9999999999999999, 1e-13, 1e-16);
  CHECK_NAN(profitability_index(0.0, V{10.0}, 0.1));
  CHECK_NAN(profitability_index(100.0, V{}, 0.1));
}

TEST(equivalent_annual_annuity) {
  CK(equivalent_annual_annuity(500.0, 0.0, 5.0), 100.0, 1e-12, 1e-13);
  CK(equivalent_annual_annuity(500.0, 0.08, 5.0), 125.2282272834182, 1e-12, 1e-13);
  CK(equivalent_annual_annuity(-200.0, 0.1, 3.0), -80.42296072507546, 1e-12, 1e-13);
  CK(equivalent_annual_annuity(500.0, 0.0, 5.0), 100.0, 1e-12, 1e-13);
  CHECK_NAN(equivalent_annual_annuity(500.0, 0.08, 0.0));
}


TEST(corp_identities) {
  // WACC with no debt is the cost of equity, with no equity the after-tax cost of debt
  CK(wacc(100.0, 0.0, 0.11, 0.05, 0.3), 0.11, 1e-14, 1e-300);
  CK(wacc(0.0, 100.0, 0.11, 0.05, 0.3), after_tax_cost_of_debt(0.05, 0.3), 1e-14, 1e-300);
  // Hamada round trip and Modigliani-Miller consistency: WACC (no tax) is invariant to leverage
  CK(unlevered_beta(levered_beta(0.9, 0.7, 0.35), 0.7, 0.35), 0.9, 1e-14, 1e-300);
  for (double de : {0.0, 0.3, 1.0, 2.0}) {
    const double re = cost_of_equity_mm(0.10, 0.05, de, 0.0);
    CK(wacc(1.0, de, re, 0.05, 0.0), 0.10, 1e-13, 1e-300);
  }
  // EV bridge round trip
  CK(equity_value_from_ev(enterprise_value(900.0, 300.0, 120.0, 25.0, 40.0), 300.0, 120.0, 25.0, 40.0), 900.0, 1e-14, 1e-300);
  // Gordon / terminal value / growing perpetuity relations, growing annuity tends to the perpetuity for long horizons
  CK(terminal_value_gordon(100.0, 0.09, 0.03), gordon_growth_value(103.0, 0.09, 0.03), 1e-14, 1e-300);
  CK(growing_annuity_pv(100.0, 0.09, 0.03, 2000.0), growing_perpetuity_pv(100.0, 0.09, 0.03), 1e-12, 1e-300);
  CK(growing_annuity_fv(100.0, 0.08, 0.03, 12.0), growing_annuity_pv(100.0, 0.08, 0.03, 12.0) * std::pow(1.08, 12.0), 1e-12, 1e-300);
  // two-stage DDM with equal growth rates is the Gordon value of D0 (1 + g)
  CK(ddm_two_stage(2.0, 0.04, 7, 0.04, 0.1), gordon_growth_value(2.0 * 1.04, 0.1, 0.04), 1e-12, 1e-300);
  CK(ddm_multi_stage(2.0, std::vector<double>{0.04, 0.04, 0.04}, 0.1, 0.04), gordon_growth_value(2.0 * 1.04, 0.1, 0.04), 1e-12, 1e-300);
  // implied growth inverts the Gordon price
  CK(implied_growth_rate(gordon_growth_value(2.0 * 1.05, 0.09, 0.05), 2.0, 0.09), 0.05, 1e-12, 1e-300);
  // DCF with a Gordon terminal value equals the explicit-terminal version
  const std::vector<double> cf{100.0, 110.0, 121.0};
  CK(dcf_enterprise_value(cf, 0.09, 0.025), dcf_value_with_terminal(cf, 0.09, terminal_value_gordon(121.0, 0.09, 0.025)), 1e-13, 1e-300);
  // residual income with zero residual incomes values the firm at book
  CK(residual_income_value(100.0, std::vector<double>{0.0, 0.0, 0.0}, 0.09, 0.02), 100.0, 1e-14, 1e-300);
  // profitability index > 1 exactly when NPV > 0
  const std::vector<double> flows{40.0, 50.0, 60.0};
  CK(profitability_index(100.0, flows, 0.1) - 1.0, (-100.0 + 40.0 / 1.1 + 50.0 / 1.21 + 60.0 / 1.331) / 100.0, 1e-12, 1e-12);
  // equivalent annual annuity: PV of n level payments equals the NPV
  const double eaa = equivalent_annual_annuity(500.0, 0.08, 5.0);
  CK(eaa * (1.0 - std::pow(1.08, -5.0)) / 0.08, 500.0, 1e-13, 1e-300);
  // DuPont product is ROE and the five-step product is ROE too
  CK(std::get<3>(dupont_3(100.0, 1000.0, 800.0, 400.0)), return_on_equity(100.0, 400.0), 1e-14, 1e-300);
  CK(std::get<5>(dupont_5(70.0, 100.0, 120.0, 1000.0, 800.0, 400.0)), return_on_equity(70.0, 400.0), 1e-14, 1e-300);
  // cash conversion cycle components, sustainable growth is below ROE-based simple growth bound
  CK(cash_conversion_cycle(days_sales_outstanding(125.0, 1000.0), days_inventory_outstanding(100.0, 600.0), days_payables_outstanding(75.0, 600.0)), 45.625 + 365.0 / 6.0 - 45.625, 1e-13, 1e-12);
  // break-even: at break-even units profit is zero
  const double q = break_even_units(10000.0, 25.0, 15.0);
  CK(q * (25.0 - 15.0) - 10000.0, 0.0, 1.0, 1e-9);
  // newsvendor: symmetric costs put the order at the mean, more underage cost raises it
  CK(newsvendor_quantity_normal(10.0, 6.0, 2.0, 100.0, 20.0), 100.0, 1e-12, 1e-12);
  CHECK(newsvendor_quantity_normal(10.0, 3.0, 2.0, 100.0, 20.0) > 100.0);
  // EOQ at the optimum balances ordering and holding cost
  const double eoq = economic_order_quantity(1000.0, 10.0, 2.0);
  CK(1000.0 / eoq * 10.0, eoq / 2.0 * 2.0, 1e-12, 1e-300);
}

TEST(corp_scores_and_credit) {
  // Altman zones
  CHECK(altman_z_zone(altman_z_score(50.0, 120.0, 40.0, 300.0, 500.0, 400.0, 200.0), 0) == 2);
  CHECK(altman_z_zone(altman_z_score(-30.0, -50.0, -10.0, 40.0, 250.0, 400.0, 360.0), 0) == 0);
  // the emerging-market constant shifts Z'' by exactly 3.25
  CK(altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 400.0, 200.0, 3.25) - altman_z_double_prime(50.0, 120.0, 40.0, 200.0, 400.0, 200.0, 0.0), 3.25, 1e-13, 1e-300);
  // Merton: equity + risky debt = assets; default probability under mu = r is the risk-neutral probability N(-d2)
  const double V = 100.0, D = 80.0, r = 0.03, s = 0.25, t = 2.0;
  const double e = merton_equity_value(V, D, r, s, t);
  CHECK(e > V - D * std::exp(-r * t) - 1e-12 && e < V);
  const double d2 = (std::log(V / D) + (r - 0.5 * s * s) * t) / (s * std::sqrt(t));
  CK(merton_distance_to_default(V, D, r, s, t), d2, 1e-13, 1e-300);
  CHECK(merton_credit_spread(V, D, r, s, t) > 0.0);
  // a higher asset volatility widens the spread; more leverage raises the default probability
  CHECK(merton_credit_spread(V, D, r, 0.35, t) > merton_credit_spread(V, D, r, 0.25, t));
  CHECK(merton_default_probability(V, 95.0, r, s, t) > merton_default_probability(V, D, r, s, t));
  // calibration round trip: equity value and volatility generated from (V, sigma_V) give (V, sigma_V) back
  const double d1 = (std::log(V / D) + (r + 0.5 * s * s) * t) / (s * std::sqrt(t));
  const double nd1 = 0.5 * std::erfc(-d1 / std::sqrt(2.0));
  const double se = nd1 * s * V / e;
  const auto sol = merton_asset_value_and_vol(e, se, D, r, t);
  CK(std::get<0>(sol), V, 1e-7, 1e-300);
  CK(std::get<1>(sol), s, 1e-7, 1e-300);
  // Vasicek: zero correlation gives PD, higher confidence or correlation gives more loss, capital is increasing in PD and LGD
  CK(vasicek_default_rate_quantile(0.03, 0.0, 0.999), 0.03, 1e-12, 1e-300);
  CHECK(vasicek_default_rate_quantile(0.03, 0.2, 0.999) > vasicek_default_rate_quantile(0.03, 0.1, 0.999));
  CHECK(vasicek_default_rate_quantile(0.03, 0.2, 0.9999) > vasicek_default_rate_quantile(0.03, 0.2, 0.999));
  CHECK(irb_capital_requirement_corporate(0.02, 0.45) > irb_capital_requirement_corporate(0.01, 0.45));
  CHECK(irb_capital_requirement_corporate(0.01, 0.6) > irb_capital_requirement_corporate(0.01, 0.45));
  // IRB correlation limits: 0.24 for tiny PD, 0.12 for large PD
  CK(irb_asset_correlation_corporate(1e-9), 0.24, 1e-5, 1e-300);
  CK(irb_asset_correlation_corporate(0.5), 0.12, 1e-9, 1e-300);
}

#if 0
"""Independent numpy/scipy reference for tests/math/fin_corp_test.cpp. Valuation sums use explicit numpy discount-factor vectors, the dividend models are
expanded year by year, Merton quantities use scipy.stats.norm (the asset value / volatility system is solved with scipy.optimize.root, not by nesting root finders),
the Basel IRB capital function is a direct port of the BCBS formula with scipy.stats.norm."""
import math
import numpy as np
from scipy import optimize, stats

NAN = float("nan")


def fin(*xs):
    return all(math.isfinite(x) for x in xs)


def fseries(s):
    return np.all(np.isfinite(np.asarray(s, dtype=float)))


def ratio(a, b):
    return a / b if fin(a, b) and b != 0 else NAN


# ---------------------------------------------------------------- DCF and dividends
def gordon_growth_value(cf1, r, g):
    return cf1 / (r - g) if fin(cf1, r, g) and r > g else NAN


def terminal_value_gordon(cf0, r, g):
    return cf0 * (1 + g) / (r - g) if fin(cf0, r, g) and r > g else NAN


def terminal_value_exit_multiple(m, x):
    return m * x if fin(m, x) else NAN


def ddm_two_stage(d0, gh, n, gs, r):
    n = int(n)
    if not fin(d0, gh, gs, r) or n < 0 or n > 100000 or not r > gs or not 1 + r > 0:
        return NAN
    t = np.arange(1, n + 1)
    divs = d0 * (1 + gh) ** t
    pv = np.sum(divs / (1 + r) ** t)
    dn = d0 * (1 + gh) ** n
    return float(pv + dn * (1 + gs) / (r - gs) / (1 + r) ** n)


def ddm_h_model(d0, r, gl, gs, h):
    if not fin(d0, r, gl, gs, h) or not r > gl or h < 0:
        return NAN
    return d0 * ((1 + gl) + h * (gs - gl)) / (r - gl)


def ddm_multi_stage(d0, growth, r, gt):
    g = np.asarray(growth, dtype=float)
    if not fin(d0, r, gt) or not fseries(g) or not r > gt or not 1 + r > 0:
        return NAN
    divs = d0 * np.cumprod(1 + g)
    t = np.arange(1, len(g) + 1)
    pv = np.sum(divs / (1 + r) ** t)
    last = divs[-1] if len(g) else d0
    return float(pv + last * (1 + gt) / (r - gt) / (1 + r) ** len(g))


def growing_annuity_pv(c, r, g, n):
    if not fin(c, r, g, n) or n < 0 or not 1 + r > 0 or not 1 + g > 0:
        return NAN
    if r == g:
        return c * n / (1 + r)
    return c / (r - g) * (1 - ((1 + g) / (1 + r)) ** n)


def growing_annuity_fv(c, r, g, n):
    if not fin(c, r, g, n) or n < 0 or not 1 + r > 0 or not 1 + g > 0:
        return NAN
    if r == g:
        return c * n * (1 + r) ** (n - 1)
    return c * ((1 + r) ** n - (1 + g) ** n) / (r - g)


def growing_perpetuity_pv(c, r, g):
    return gordon_growth_value(c, r, g)


def dcf_enterprise_value(cfs, r, g):
    c = np.asarray(cfs, dtype=float)
    if len(c) == 0 or not fseries(c) or not fin(r, g) or not r > g or not 1 + r > 0:
        return NAN
    t = np.arange(1, len(c) + 1)
    return float(np.sum(c / (1 + r) ** t) + c[-1] * (1 + g) / (r - g) / (1 + r) ** len(c))


def dcf_value_with_terminal(cfs, r, tv):
    c = np.asarray(cfs, dtype=float)
    if len(c) == 0 or not fseries(c) or not fin(r, tv) or not 1 + r > 0:
        return NAN
    t = np.arange(1, len(c) + 1)
    return float(np.sum(c / (1 + r) ** t) + tv / (1 + r) ** len(c))


def residual_income_value(b0, ri, re, g):
    x = np.asarray(ri, dtype=float)
    if len(x) == 0 or not fseries(x) or not fin(b0, re, g) or not re > g or not 1 + re > 0:
        return NAN
    t = np.arange(1, len(x) + 1)
    return float(b0 + np.sum(x / (1 + re) ** t) + x[-1] * (1 + g) / (re - g) / (1 + re) ** len(x))


def implied_growth_rate(p, d0, re):
    if not fin(p, d0, re) or not p + d0 > 0 or not p > 0:
        return NAN
    return (p * re - d0) / (p + d0)


# ---------------------------------------------------------------- cost of capital
def wacc(e, d, re, rd, t):
    if not fin(e, d, re, rd, t) or e < 0 or d < 0 or not e + d > 0:
        return NAN
    return e / (e + d) * re + d / (e + d) * rd * (1 - t)


def cost_of_equity_capm(rf, beta, erp):
    return rf + beta * erp if fin(rf, beta, erp) else NAN


def cost_of_equity_ddm(d1, p, g):
    return d1 / p + g if fin(d1, p, g) and p > 0 else NAN


def cost_of_equity_mm(r0, rd, de, t):
    if not fin(r0, rd, de, t) or de < 0:
        return NAN
    return r0 + (r0 - rd) * de * (1 - t)


def after_tax_cost_of_debt(rd, t):
    return rd * (1 - t) if fin(rd, t) and 0 <= t <= 1 else NAN


def levered_beta(bu, de, t):
    if not fin(bu, de, t) or de < 0:
        return NAN
    return bu * (1 + (1 - t) * de)


def unlevered_beta(bl, de, t):
    if not fin(bl, de, t) or de < 0:
        return NAN
    return bl / (1 + (1 - t) * de)


def cost_of_preferred(d, p):
    return d / p if fin(d, p) and p > 0 else NAN


# ---------------------------------------------------------------- EV and per share
def enterprise_value(mc, debt, cash, mi, pref):
    return mc + debt + mi + pref - cash if fin(mc, debt, cash, mi, pref) else NAN


def equity_value_from_ev(ev, debt, cash, mi, pref):
    return ev - debt - mi - pref + cash if fin(ev, debt, cash, mi, pref) else NAN


def equity_value_per_share(e, n):
    return e / n if fin(e, n) and n > 0 else NAN


def free_cash_flow_to_firm(ebit, t, dep, capex, dnwc):
    return ebit * (1 - t) + dep - capex - dnwc if fin(ebit, t, dep, capex, dnwc) else NAN


def free_cash_flow_to_equity(ni, dep, capex, dnwc, nb):
    return ni + dep - capex - dnwc + nb if fin(ni, dep, capex, dnwc, nb) else NAN


def ev_to_ebitda(ev, e):
    return ratio(ev, e)


def peg_ratio(pe, g):
    return pe / g if fin(pe, g) and g > 0 else NAN


def graham_number(eps, bv):
    return math.sqrt(22.5 * eps * bv) if fin(eps, bv) and eps > 0 and bv > 0 else NAN


def earnings_per_share(ni, pd, n):
    return (ni - pd) / n if fin(ni, pd, n) and n > 0 else NAN


def diluted_eps_treasury_stock(ni, n, opts, k, p):
    if not fin(ni, n, opts, k, p) or not n > 0 or opts < 0 or not p > 0:
        return NAN
    extra = opts * (1 - k / p) if p > k else 0.0
    return ni / (n + extra)


# ---------------------------------------------------------------- ratios
def current_ratio(a, b):
    return ratio(a, b)


def quick_ratio(ca, inv, cl):
    return ratio(ca - inv, cl) if fin(ca, inv) else NAN


def cash_ratio(c, cl):
    return ratio(c, cl)


def interest_coverage(ebit, i):
    return ratio(ebit, i)


def debt_service_coverage(noi, ds):
    return ratio(noi, ds)


def debt_to_equity(d, e):
    return ratio(d, e)


def debt_ratio(tl, ta):
    return ratio(tl, ta)


def equity_multiplier(ta, e):
    return ratio(ta, e)


def net_debt_to_ebitda(d, c, e):
    return ratio(d - c, e) if fin(d, c) else NAN


def degree_of_financial_leverage(ebit, i):
    return ratio(ebit, ebit - i) if fin(ebit, i) else NAN


def degree_of_operating_leverage(cm, oi):
    return ratio(cm, oi)


def return_on_equity(ni, e):
    return ratio(ni, e)


def return_on_assets(ni, a):
    return ratio(ni, a)


def return_on_invested_capital(ebit, t, ic):
    return ratio(ebit * (1 - t), ic) if fin(ebit, t) else NAN


def gross_margin(rev, cogs):
    return ratio(rev - cogs, rev) if fin(rev, cogs) else NAN


def operating_margin(ebit, rev):
    return ratio(ebit, rev)


def net_margin(ni, rev):
    return ratio(ni, rev)


def asset_turnover(rev, a):
    return ratio(rev, a)


def inventory_turnover(cogs, inv):
    return ratio(cogs, inv)


def receivables_turnover(rev, ar):
    return ratio(rev, ar)


def days_sales_outstanding(ar, rev, days):
    return ratio(ar, rev) * days if fin(days) else NAN


def days_inventory_outstanding(inv, cogs, days):
    return ratio(inv, cogs) * days if fin(days) else NAN


def days_payables_outstanding(ap, cogs, days):
    return ratio(ap, cogs) * days if fin(days) else NAN


def cash_conversion_cycle(dso, dio, dpo):
    return dso + dio - dpo if fin(dso, dio, dpo) else NAN


def dividend_payout_ratio(d, ni):
    return ratio(d, ni)


def free_cash_flow_yield(f, mc):
    return ratio(f, mc)


# ---------------------------------------------------------------- scores
def altman_z_score(wc, re, ebit, mve, sales, ta, tl):
    if not fin(wc, re, ebit, mve, sales, ta, tl) or not ta > 0 or not tl > 0:
        return NAN
    x = np.array([wc / ta, re / ta, ebit / ta, mve / tl, sales / ta])
    return float(np.dot([1.2, 1.4, 3.3, 0.6, 1.0], x))


def altman_z_prime(wc, re, ebit, bve, sales, ta, tl):
    if not fin(wc, re, ebit, bve, sales, ta, tl) or not ta > 0 or not tl > 0:
        return NAN
    x = np.array([wc / ta, re / ta, ebit / ta, bve / tl, sales / ta])
    return float(np.dot([0.717, 0.847, 3.107, 0.420, 0.998], x))


def altman_z_double_prime(wc, re, ebit, bve, ta, tl, const):
    if not fin(wc, re, ebit, bve, ta, tl, const) or not ta > 0 or not tl > 0:
        return NAN
    x = np.array([wc / ta, re / ta, ebit / ta, bve / tl])
    return float(np.dot([6.56, 3.26, 6.72, 1.05], x) + const)


def altman_z_zone(z, model):
    if not math.isfinite(z) or model < 0 or model > 2:
        return -1
    lo, hi = [(1.81, 2.99), (1.23, 2.90), (1.10, 2.60)][int(model)]
    return 0 if z < lo else (2 if z > hi else 1)


def piotroski_f_score(ni, cfo, roa, roa0, lev, lev0, cr, cr0, sh, sh0, gm, gm0, at, at0):
    if not fin(ni, cfo, roa, roa0, lev, lev0, cr, cr0, sh, sh0, gm, gm0, at, at0):
        return -1
    tests = [ni > 0, cfo > 0, roa > roa0, cfo > ni, lev < lev0, cr > cr0, sh <= sh0, gm > gm0, at > at0]
    return int(sum(tests))


def dupont_3(ni, rev, ta, e):
    m, t, l = ratio(ni, rev), ratio(rev, ta), ratio(ta, e)
    return (m, t, l, m * t * l)


def dupont_5(ni, pti, ebit, rev, ta, e):
    tb, ib, om, at, em = ratio(ni, pti), ratio(pti, ebit), ratio(ebit, rev), ratio(rev, ta), ratio(ta, e)
    return (tb, ib, om, at, em, tb * ib * om * at * em)


# ---------------------------------------------------------------- Merton and credit
def _mok(*xs):
    return fin(*xs)


def merton_distance_to_default(v, d, mu, sig, t):
    if not _mok(v, d, mu, sig, t) or not (v > 0 and d > 0 and sig > 0 and t > 0):
        return NAN
    return (math.log(v / d) + (mu - 0.5 * sig * sig) * t) / (sig * math.sqrt(t))


def merton_default_probability(v, d, mu, sig, t):
    dd = merton_distance_to_default(v, d, mu, sig, t)
    return float(stats.norm.cdf(-dd)) if math.isfinite(dd) else NAN


def _bs_call(v, d, r, sig, t):
    d1 = (math.log(v / d) + (r + 0.5 * sig * sig) * t) / (sig * math.sqrt(t))
    d2 = d1 - sig * math.sqrt(t)
    return v * stats.norm.cdf(d1) - d * math.exp(-r * t) * stats.norm.cdf(d2)


def merton_equity_value(v, d, r, sig, t):
    if not _mok(v, d, r, sig, t) or not (v > 0 and d > 0 and sig > 0 and t > 0):
        return NAN
    return float(_bs_call(v, d, r, sig, t))


def merton_credit_spread(v, d, r, sig, t):
    e = merton_equity_value(v, d, r, sig, t)
    if not math.isfinite(e):
        return NAN
    debt_value = v - e
    if not debt_value > 0:
        return NAN
    return float(-math.log(debt_value / d) / t - r)


def merton_asset_value_and_vol(e, se, d, r, t):
    if not _mok(e, se, d, r, t) or not (e > 0 and se > 0 and d > 0 and t > 0):
        return (NAN, NAN)

    def eqs(x):
        v, s = np.exp(x[0]), np.exp(x[1])
        d1 = (math.log(v / d) + (r + 0.5 * s * s) * t) / (s * math.sqrt(t))
        return [_bs_call(v, d, r, s, t) / e - 1.0, stats.norm.cdf(d1) * s * v / (se * e) - 1.0]

    # damped starting point: assets about equity plus discounted debt, volatility scaled by the equity share
    v0 = e + d * math.exp(-r * t)
    s0 = se * e / v0
    sol = optimize.root(eqs, [math.log(v0), math.log(s0)], method="hybr", tol=1e-13)
    if np.max(np.abs(eqs(sol.x))) > 1e-10:
        return (NAN, NAN)
    return (float(math.exp(sol.x[0])), float(math.exp(sol.x[1])))


def expected_loss(pd, lgd, ead):
    return pd * lgd * ead if fin(pd, lgd, ead) and 0 <= pd <= 1 and 0 <= lgd <= 1 else NAN


def vasicek_default_rate_quantile(pd, rho, c):
    if not fin(pd, rho, c) or not (0 < pd < 1) or not (0 <= rho < 1) or not (0 < c < 1):
        return NAN
    return float(stats.norm.cdf((stats.norm.ppf(pd) + math.sqrt(rho) * stats.norm.ppf(c)) / math.sqrt(1 - rho)))


def irb_asset_correlation_corporate(pd):
    if not fin(pd) or not (0 < pd < 1):
        return NAN
    w = (1 - math.exp(-50 * pd)) / (1 - math.exp(-50))
    return 0.12 * w + 0.24 * (1 - w)


def irb_capital_requirement_corporate(pd, lgd, m):
    if not fin(pd, lgd, m) or not (0 < pd < 1) or not (0 <= lgd <= 1) or not m > 0:
        return NAN
    R = irb_asset_correlation_corporate(pd)
    b = (0.11852 - 0.05478 * math.log(pd)) ** 2
    K = lgd * stats.norm.cdf((stats.norm.ppf(pd) + math.sqrt(R) * stats.norm.ppf(0.999)) / math.sqrt(1 - R)) - pd * lgd
    return float(K / (1 - 1.5 * b) * (1 + (m - 2.5) * b))


# ---------------------------------------------------------------- growth, break-even, operations
def sustainable_growth_rate(roe, payout):
    if not fin(roe, payout):
        return NAN
    x = roe * (1 - payout)
    return x / (1 - x) if x < 1 else NAN


def internal_growth_rate(roa, payout):
    return sustainable_growth_rate(roa, payout)


def break_even_units(f, p, v):
    return f / (p - v) if fin(f, p, v) and p > v else NAN


def break_even_revenue(f, cmr):
    return f / cmr if fin(f, cmr) and 0 < cmr <= 1 else NAN


def margin_of_safety(a, b):
    return ratio(a - b, a) if fin(a, b) else NAN


def economic_order_quantity(d, s, h):
    return math.sqrt(2 * d * s / h) if fin(d, s, h) and d >= 0 and s >= 0 and h > 0 else NAN


def reorder_point(d, lt, ss):
    return d * lt + ss if fin(d, lt, ss) and d >= 0 and lt >= 0 and ss >= 0 else NAN


def safety_stock(sl, sd, lt):
    return float(stats.norm.ppf(sl) * sd * math.sqrt(lt)) if fin(sl, sd, lt) and 0 < sl < 1 and sd >= 0 and lt >= 0 else NAN


def newsvendor_critical_ratio(p, c, s):
    if not fin(p, c, s) or not p > c or not c > s:
        return NAN
    return (p - c) / (p - s)


def newsvendor_quantity_normal(p, c, s, mu, sd):
    cr = newsvendor_critical_ratio(p, c, s)
    if not math.isfinite(cr) or not fin(mu, sd) or sd < 0:
        return NAN
    return float(mu + sd * stats.norm.ppf(cr))


def profitability_index(i0, cfs, r):
    c = np.asarray(cfs, dtype=float)
    if len(c) == 0 or not fseries(c) or not fin(i0, r) or not i0 > 0 or not 1 + r > 0:
        return NAN
    return float(np.sum(c / (1 + r) ** np.arange(1, len(c) + 1)) / i0)


def equivalent_annual_annuity(npv, r, n):
    if not fin(npv, r, n) or not n > 0 or not 1 + r > 0:
        return NAN
    if r == 0:
        return npv / n
    return npv / ((1 - (1 + r) ** -n) / r)
#endif
