#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>
#include "check.hpp"
// BEGIN INCLUDES
#include <scrub/math/perf_returns.hpp>
#include <scrub/math/perf_drawdown.hpp>
#include <scrub/math/perf_ratios.hpp>
#include <scrub/math/perf_trades.hpp>
// END INCLUDES

namespace {
[[maybe_unused]] bool scrub_eq_vec(const std::vector<double>& a, std::initializer_list<double> b, double tol) {
  if (a.size() != b.size()) return false;
  std::size_t i = 0;
  for (double e : b) {
    if (!scrub_test::near(a[i], e, tol, 1e-12)) return false;
    ++i;
  }
  return true;
}
[[maybe_unused]] bool scrub_eq_ints(const std::vector<std::int64_t>& a, std::initializer_list<std::int64_t> b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin());
}
}  // namespace

// BEGIN GENERATED EXAMPLES (from stdlib/math/*.toml example/result)
TEST(catalog_examples) {
  // simple_returns([100, 102, 101, 105])
  CHECK(scrub_eq_vec(scrub::math::simple_returns(std::vector<double>{100.0, 102.0, 101.0, 105.0}), {scrub::NaN, 0.02, -0.00980392156862742, 0.0396039603960396}, 1e-9));
  // log_returns([100, 102, 101, 105])
  CHECK(scrub_eq_vec(scrub::math::log_returns(std::vector<double>{100.0, 102.0, 101.0, 105.0}), {scrub::NaN, 0.0198026272961797, -0.00985229644301159, 0.038839833316264}, 1e-9));
  // pnl_from_equity([1000, 1010, 995, 1030])
  CHECK(scrub_eq_vec(scrub::math::pnl_from_equity(std::vector<double>{1000.0, 1010.0, 995.0, 1030.0}), {scrub::NaN, 10, -15, 35}, 1e-9));
  // cum_returns([0.01, -0.02, 0.03])
  CHECK(scrub_eq_vec(scrub::math::cum_returns(std::vector<double>{0.01, -0.02, 0.03}), {0.01, -0.0102, 0.0194940000000001}, 1e-9));
  // cum_log_returns([0.01, -0.02, 0.03])
  CHECK(scrub_eq_vec(scrub::math::cum_log_returns(std::vector<double>{0.01, -0.02, 0.03}), {0.01, -0.01, 0.02}, 1e-9));
  // equity_from_returns([0.01, -0.02, 0.03], 100)
  CHECK(scrub_eq_vec(scrub::math::equity_from_returns(std::vector<double>{0.01, -0.02, 0.03}, 100.0), {101, 98.98, 101.9494}, 1e-9));
  // equity_from_log_returns([0.01, -0.02, 0.03], 100)
  CHECK(scrub_eq_vec(scrub::math::equity_from_log_returns(std::vector<double>{0.01, -0.02, 0.03}, 100.0), {101.005016708417, 99.0049833749168, 102.020134002676}, 1e-9));
  // equity_from_pnl([100, -50, 200, -25], 1000)
  CHECK(scrub_eq_vec(scrub::math::equity_from_pnl(std::vector<double>{100.0, -50.0, 200.0, -25.0}, 1000.0), {1100, 1050, 1250, 1225}, 1e-9));
  // returns_from_pnl([100, -50, 200], 1000)
  CHECK(scrub_eq_vec(scrub::math::returns_from_pnl(std::vector<double>{100.0, -50.0, 200.0}, 1000.0), {0.1, -0.0454545454545455, 0.19047619047619}, 1e-9));
  // log_return_to_simple(0.1)
  CHECK_NEAR(scrub::math::log_return_to_simple(0.1), 0.105170918075648, 1e-9);
  // simple_return_to_log(0.1)
  CHECK_NEAR(scrub::math::simple_return_to_log(0.1), 0.0953101798043249, 1e-9);
  // total_return([0.01, -0.02, 0.03])
  CHECK_NEAR(scrub::math::total_return(std::vector<double>{0.01, -0.02, 0.03}), 0.0194940000000001, 1e-9);
  // annualized_return([0.01, -0.005, 0.012, 0.003, -0.002], 252)
  CHECK_NEAR(scrub::math::annualized_return(std::vector<double>{0.01, -0.005, 0.012, 0.003, -0.002}, 252.0), 1.45994073129065, 1e-9);
  // annualized_return_arithmetic([0.01, -0.005, 0.012, 0.003, -0.002], 252)
  CHECK_NEAR(scrub::math::annualized_return_arithmetic(std::vector<double>{0.01, -0.005, 0.012, 0.003, -0.002}, 252.0), 0.9072, 1e-9);
  // geometric_mean_return([0.1, -0.1, 0.05])
  CHECK_NEAR(scrub::math::geometric_mean_return(std::vector<double>{0.1, -0.1, 0.05}), 0.012997012504073, 1e-9);
  // mean_log_growth([0.1, -0.1, 0.05])
  CHECK_NEAR(scrub::math::mean_log_growth(std::vector<double>{0.1, -0.1, 0.05}), 0.0129132761053102, 1e-9);
  // cagr(100, 250, 5)
  CHECK_NEAR(scrub::math::cagr(100.0, 250.0, 5.0), 0.201124433981431, 1e-9);
  // cagr_equity([100, 101, 103, 102, 106], 252)
  CHECK_NEAR(scrub::math::cagr_equity(std::vector<double>{100.0, 101.0, 103.0, 102.0, 106.0}, 252.0), 38.2888676093727, 1e-9);
  // annualize_total_return(0.5, 3)
  CHECK_NEAR(scrub::math::annualize_total_return(0.5, 3.0), 0.144714242553332, 1e-9);
  // holding_period_return([100, 90, 120])
  CHECK_NEAR(scrub::math::holding_period_return(std::vector<double>{100.0, 90.0, 120.0}), 0.2, 1e-9);
  // percent_positive_periods([0.01, -0.02, 0.03, 0, 0.005])
  CHECK_NEAR(scrub::math::percent_positive_periods(std::vector<double>{0.01, -0.02, 0.03, 0.0, 0.005}), 0.6, 1e-9);
  // doubling_time(0.07)
  CHECK_NEAR(scrub::math::doubling_time(0.07), 10.2447683510587, 1e-9);
  // excess_returns([0.01, -0.02, 0.03], 0.0252, 252)
  CHECK(scrub_eq_vec(scrub::math::excess_returns(std::vector<double>{0.01, -0.02, 0.03}, 0.0252, 252.0), {0.0099, -0.0201, 0.0299}, 1e-9));
  // active_returns([0.01, -0.02, 0.03], [0.005, -0.01, 0.02])
  CHECK(scrub_eq_vec(scrub::math::active_returns(std::vector<double>{0.01, -0.02, 0.03}, std::vector<double>{0.005, -0.01, 0.02}), {0.005, -0.01, 0.01}, 1e-9));
  // active_return([0.01, -0.02, 0.03, 0.01], [0.005, -0.01, 0.02, 0.0], 252)
  CHECK_NEAR(scrub::math::active_return(std::vector<double>{0.01, -0.02, 0.03, 0.01}, std::vector<double>{0.005, -0.01, 0.02, 0.0}, 252.0), 3.78557842662573, 1e-9);
  // rf_per_period(0.0504, 252)
  CHECK_NEAR(scrub::math::rf_per_period(0.0504, 252.0), 0.0002, 1e-9);
  // compound_rf_per_period(0.05, 252)
  CHECK_NEAR(scrub::math::compound_rf_per_period(0.05, 252.0), 0.000193630506543974, 1e-9);
  // annualize_return(0.001, 252)
  CHECK_NEAR(scrub::math::annualize_return(0.001, 252.0), 0.286434044376152, 1e-9);
  // convert_return_period(0.001, 252, 12)
  CHECK_NEAR(scrub::math::convert_return_period(0.001, 252.0, 12.0), 4.75963866284346e-05, 1e-9);
  // annualize_volatility(0.01, 252)
  CHECK_NEAR(scrub::math::annualize_volatility(0.01, 252.0), 0.158745078663875, 1e-9);
  // deannualize_volatility(0.16, 256)
  CHECK_NEAR(scrub::math::deannualize_volatility(0.16, 256.0), 0.01, 1e-9);
  // rescale_volatility(0.01, 252, 52)
  CHECK_NEAR(scrub::math::rescale_volatility(0.01, 252.0, 52.0), 0.00454256762579498, 1e-9);
  // annualize_sharpe(0.1, 252)
  CHECK_NEAR(scrub::math::annualize_sharpe(0.1, 252.0), 1.58745078663875, 1e-9);
  // bars_per_year(5, 1380, 252)
  CHECK_NEAR(scrub::math::bars_per_year(5.0, 1380.0, 252.0), 69552, 1e-9);
  // periods_per_year("weekly")
  CHECK_NEAR(scrub::math::periods_per_year(std::string_view("weekly")), 52, 1e-9);
  // time_weighted_return_series([1000, 1100, 1300, 1250], [0, 0, 100, 0])
  CHECK(scrub_eq_vec(scrub::math::time_weighted_return_series(std::vector<double>{1000.0, 1100.0, 1300.0, 1250.0}, std::vector<double>{0.0, 0.0, 100.0, 0.0}), {scrub::NaN, 0.1, 0.0909090909090908, -0.0384615384615384}, 1e-9));
  // time_weighted_return([1000, 1100, 1300, 1250], [0, 0, 100, 0])
  CHECK_NEAR(scrub::math::time_weighted_return(std::vector<double>{1000.0, 1100.0, 1300.0, 1250.0}, std::vector<double>{0.0, 0.0, 100.0, 0.0}), 0.153846153846154, 1e-9);
  // money_weighted_return(100, [0, 0, 50], 170)
  CHECK_NEAR(scrub::math::money_weighted_return(100.0, std::vector<double>{0.0, 0.0, 50.0}, 170.0), 0.0626585691826111, 1e-9);
  // modified_dietz_return(100, 160, [20, 30], [0.5, 0.25])
  CHECK_NEAR(scrub::math::modified_dietz_return(100.0, 160.0, std::vector<double>{20.0, 30.0}, std::vector<double>{0.5, 0.25}), 0.0851063829787234, 1e-9);
  // volatility_drag(0.2)
  CHECK_NEAR(scrub::math::volatility_drag(0.2), 0.02, 1e-9);
  // geometric_mean_estimate(0.1, 0.2)
  CHECK_NEAR(scrub::math::geometric_mean_estimate(0.1, 0.2), 0.08, 1e-9);
  // leveraged_returns([0.01, -0.02, 0.03], 2, 0.0504, 252)
  CHECK(scrub_eq_vec(scrub::math::leveraged_returns(std::vector<double>{0.01, -0.02, 0.03}, 2.0, 0.0504, 252.0), {0.0198, -0.0402, 0.0598}, 1e-9));
  // aggregate_returns([0.01, 0.02, -0.01, 0.005, 0.0, 0.01], 2)
  CHECK(scrub_eq_vec(scrub::math::aggregate_returns(std::vector<double>{0.01, 0.02, -0.01, 0.005, 0.0, 0.01}, std::int64_t{2}), {0.0302, -0.00505000000000011, 0.01}, 1e-9));
  // rebase_series([50, 55, 60], 100)
  CHECK(scrub_eq_vec(scrub::math::rebase_series(std::vector<double>{50.0, 55.0, 60.0}, 100.0), {100, 110, 120}, 1e-9));
  // real_return(0.08, 0.03)
  CHECK_NEAR(scrub::math::real_return(0.08, 0.03), 0.0485436893203883, 1e-9);
  // drawdown_series([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub_eq_vec(scrub::math::drawdown_series(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), {0, 0, -0.1, -0.0545454545454546, 0, -0.181818181818182, -0.136363636363636, 0}, 1e-9));
  // drawdown_from_returns([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02])
  CHECK(scrub_eq_vec(scrub::math::drawdown_from_returns(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}), {0, -0.03, -0.0203000000000001, -0.00560450000000023, -0.0254924100000002, 0, -0.01, 0}, 1e-9));
  // drawdown_absolute([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub_eq_vec(scrub::math::drawdown_absolute(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), {0, 0, -11, -6, 0, -20, -15, 0}, 1e-9));
  // high_water_mark([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub_eq_vec(scrub::math::high_water_mark(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), {100, 110, 110, 110, 110, 110, 110, 120}, 1e-9));
  // drawdown_duration_series([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub_eq_vec(scrub::math::drawdown_duration_series(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), {0, 0, 1, 2, 0, 1, 2, 0}, 1e-9));
  // max_drawdown([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::max_drawdown(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), -0.181818181818182, 1e-9);
  // max_drawdown_returns([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02])
  CHECK_NEAR(scrub::math::max_drawdown_returns(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}), -0.03, 1e-9);
  // max_drawdown_value([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::max_drawdown_value(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), -20, 1e-9);
  // max_drawdown_pnl([100, -50, -80, 200, -30], 0)
  CHECK_NEAR(scrub::math::max_drawdown_pnl(std::vector<double>{100.0, -50.0, -80.0, 200.0, -30.0}, 0.0), -130, 1e-9);
  // max_drawdown_duration([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub::math::max_drawdown_duration(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}) == 2);
  // time_under_water([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::time_under_water(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), 0.5, 1e-9);
  // drawdown_count([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub::math::drawdown_count(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}) == 2);
  // average_drawdown([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::average_drawdown(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), -0.140909090909091, 1e-9);
  // average_underwater_depth([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::average_underwater_depth(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), -0.118181818181818, 1e-9);
  // ulcer_index([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::ulcer_index(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), 0.0898805451512963, 1e-9);
  // ulcer_index_returns([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02])
  CHECK_NEAR(scrub::math::ulcer_index_returns(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}), 0.0161762301999652, 1e-9);
  // pain_index([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK_NEAR(scrub::math::pain_index(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}), 0.0590909090909091, 1e-9);
  // pain_index_returns([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02])
  CHECK_NEAR(scrub::math::pain_index_returns(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}), 0.0114246137500001, 1e-9);
  // recovery_gain_required(-0.5)
  CHECK_NEAR(scrub::math::recovery_gain_required(-0.5), 1, 1e-9);
  // expected_max_drawdown_zero_drift(0.16, 1)
  CHECK_NEAR(scrub::math::expected_max_drawdown_zero_drift(0.16, 1.0), 0.20053026197048, 1e-9);
  // drawdown_summary([100, 110, 99, 104, 110, 90, 95, 120])
  { auto t_ = scrub::math::drawdown_summary(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0});
    CHECK_NEAR(std::get<0>(t_), -0.181818181818182, 1e-9);
    CHECK_NEAR(std::get<1>(t_), -0.140909090909091, 1e-9);
    CHECK_NEAR(std::get<2>(t_), 0.0898805451512963, 1e-9);
    CHECK_NEAR(std::get<3>(t_), 0.5, 1e-9);
    CHECK(std::get<4>(t_) == 2);
  }
  // max_drawdown_peak_index([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub::math::max_drawdown_peak_index(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}) == 4);
  // max_drawdown_trough_index([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub::math::max_drawdown_trough_index(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}) == 5);
  // max_drawdown_recovery_index([100, 110, 99, 104, 110, 90, 95, 120])
  CHECK(scrub::math::max_drawdown_recovery_index(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}) == 7);
  // drawdown_at_risk([100, 110, 99, 104, 110, 90, 95, 120], 0.9)
  CHECK_NEAR(scrub::math::drawdown_at_risk(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}, 0.9), -0.15, 1e-9);
  // conditional_drawdown_at_risk([100, 110, 99, 104, 110, 90, 95, 120], 0.9)
  CHECK_NEAR(scrub::math::conditional_drawdown_at_risk(std::vector<double>{100.0, 110.0, 99.0, 104.0, 110.0, 90.0, 95.0, 120.0}, 0.9), -0.181818181818182, 1e-9);
  // calmar_ratio([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 252)
  CHECK_NEAR(scrub::math::calmar_ratio(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, 252.0), 61.7940154440242, 1e-9);
  // calmar_ratio_last([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 5, 252)
  CHECK_NEAR(scrub::math::calmar_ratio_last(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, std::int64_t{5}, 252.0), 227.403118025227, 1e-9);
  // pain_ratio([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 0, 252)
  CHECK_NEAR(scrub::math::pain_ratio(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, 0.0, 252.0), 162.265482570097, 1e-9);
  // martin_ratio([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 0, 252)
  CHECK_NEAR(scrub::math::martin_ratio(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, 0.0, 252.0), 114.601513480237, 1e-9);
  // sterling_ratio([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 0, 252, 3, 0.1)
  CHECK_NEAR(scrub::math::sterling_ratio(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, 0.0, 252.0, std::int64_t{3}, 0.1), 15.4485038610061, 1e-9);
  // burke_ratio([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02], 0, 252)
  CHECK_NEAR(scrub::math::burke_ratio(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}, 0.0, 252.0), 165.810742962612, 1e-9);
  // recovery_factor([100, -50, -80, 200, -30])
  CHECK_NEAR(scrub::math::recovery_factor(std::vector<double>{100.0, -50.0, -80.0, 200.0, -30.0}), 1.07692307692308, 1e-9);
  // recovery_factor_returns([0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02])
  CHECK_NEAR(scrub::math::recovery_factor_returns(std::vector<double>{0.02, -0.03, 0.01, 0.015, -0.02, 0.03, -0.01, 0.02}), 1.1283695753243, 1e-9);
  // sharpe_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.02, 252)
  CHECK_NEAR(scrub::math::sharpe_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.02, 252.0), 4.95935063929658, 1e-9);
  // sharpe_ratio_raw([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0001)
  CHECK_NEAR(scrub::math::sharpe_ratio_raw(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0001), 0.311072442814703, 1e-9);
  // sharpe_from_stats(0.0006, 0.01, 0.0, 252)
  CHECK_NEAR(scrub::math::sharpe_from_stats(0.0006, 0.01, 0.0, 252.0), 0.952470471983253, 1e-9);
  // adjusted_sharpe_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0, 252)
  CHECK_NEAR(scrub::math::adjusted_sharpe_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 252.0), 5.0522451262945, 1e-9);
  // lo_annualized_sharpe([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0, 5)
  CHECK_NEAR(scrub::math::lo_annualized_sharpe(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 5.0), 1.53334780898836, 1e-9);
  // sharpe_standard_error(0.1, 250, -0.5, 5)
  CHECK_NEAR(scrub::math::sharpe_standard_error(0.1, 250.0, -0.5, 5.0), 0.0652459049477421, 1e-9);
  // sharpe_confidence_interval(0.1, 250, 0, 3, 0.95)
  { auto t_ = scrub::math::sharpe_confidence_interval(0.1, 250.0, 0.0, 3.0, 0.95);
    CHECK_NEAR(std::get<0>(t_), -0.0245178027109305, 1e-9);
    CHECK_NEAR(std::get<1>(t_), 0.224517802710931, 1e-9);
  }
  // probabilistic_sharpe_ratio_stats(0.1, 250, -0.5, 5, 0.0)
  CHECK_NEAR(scrub::math::probabilistic_sharpe_ratio_stats(0.1, 250.0, -0.5, 5.0, 0.0), 0.937320574390259, 1e-9);
  // probabilistic_sharpe_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0)
  CHECK_NEAR(scrub::math::probabilistic_sharpe_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0), 0.825233073752442, 1e-9);
  // expected_max_sharpe(100, 0.0004)
  CHECK_NEAR(scrub::math::expected_max_sharpe(100.0, 0.0004), 0.0506120578640337, 1e-9);
  // deflated_sharpe_ratio_stats(0.15, 500, -0.3, 4, 100, 0.0004)
  CHECK_NEAR(scrub::math::deflated_sharpe_ratio_stats(0.15, 500.0, -0.3, 4.0, 100.0, 0.0004), 0.984399659558118, 1e-9);
  // deflated_sharpe_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 50, 0.001)
  CHECK_NEAR(scrub::math::deflated_sharpe_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 50.0, 0.001), 0.765293925811272, 1e-9);
  // min_track_record_length(0.1, 0.0, -0.5, 5, 0.95)
  CHECK_NEAR(scrub::math::min_track_record_length(0.1, 0.0, -0.5, 5.0, 0.95), 287.787606134114, 1e-9);
  // min_track_record_length_returns([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0, 0.95)
  CHECK_NEAR(scrub::math::min_track_record_length_returns(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 0.95), 28.8237172750631, 1e-9);
  // jobson_korkie_zscore([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006])
  CHECK_NEAR(scrub::math::jobson_korkie_zscore(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}), -1.56666397742329, 1e-9);
  // sortino_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0, 252)
  CHECK_NEAR(scrub::math::sortino_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 252.0), 10.1353488895919, 1e-9);
  // omega_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0)
  CHECK_NEAR(scrub::math::omega_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0), 2.13953488372093, 1e-9);
  // upside_potential_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0)
  CHECK_NEAR(scrub::math::upside_potential_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0), 1.1987543053312, 1e-9);
  // kappa_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 3, 0.0)
  CHECK_NEAR(scrub::math::kappa_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 3.0, 0.0), 0.496076659295099, 1e-9);
  // treynor_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006], 0.0, 252)
  CHECK_NEAR(scrub::math::treynor_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}, 0.0, 252.0), 0.745576237623762, 1e-9);
  // information_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006], 252)
  CHECK_NEAR(scrub::math::information_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}, 252.0), 3.2356758908091, 1e-9);
  // m2_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006], 0.0, 252)
  CHECK_NEAR(scrub::math::m2_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}, 0.0, 252.0), 0.739416855671462, 1e-9);
  // jensen_alpha([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006], 0.0, 252)
  CHECK_NEAR(scrub::math::jensen_alpha(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}, 0.0, 252.0), -0.267676210307132, 1e-9);
  // appraisal_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], [0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006], 0.0, 252)
  CHECK_NEAR(scrub::math::appraisal_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::vector<double>{0.005, -0.01, 0.02, 0.01, -0.002, 0.012, -0.004, 0.003, 0.008, -0.006}, 0.0, 252.0), -8.03183575421126, 1e-9);
  // gain_to_pain_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008])
  CHECK_NEAR(scrub::math::gain_to_pain_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}), 1.13953488372093, 1e-9);
  // profit_factor([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::profit_factor(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 2.28571428571429, 1e-9);
  // payoff_ratio([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::payoff_ratio(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 1.52380952380952, 1e-9);
  // expectancy([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::expectancy(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 36, 1e-9);
  // expectancy_ratio([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::expectancy_ratio(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 0.514285714285714, 1e-9);
  // expectancy_from_rates(0.45, 300, -200)
  CHECK_NEAR(scrub::math::expectancy_from_rates(0.45, 300.0, -200.0), 25, 1e-9);
  // tail_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.9)
  CHECK_NEAR(scrub::math::tail_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.9), 1.90909090909091, 1e-9);
  // common_sense_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008])
  CHECK_NEAR(scrub::math::common_sense_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}), 3.5198799699925, 1e-9);
  // rachev_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.2, 0.2)
  CHECK_NEAR(scrub::math::rachev_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.2, 0.2), 1.66666666666667, 1e-9);
  // starr_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0, 252, 0.8)
  CHECK_NEAR(scrub::math::starr_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 252.0, 0.8), 0.326666666666667, 1e-9);
  // serenity_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0, 252, 0.8)
  CHECK_NEAR(scrub::math::serenity_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0, 252.0, 0.8), 306.662286801085, 1e-9);
  // return_tstat([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008])
  CHECK_NEAR(scrub::math::return_tstat(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}), 1.00419113320292, 1e-9);
  // k_ratio([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 1996)
  CHECK_NEAR(scrub::math::k_ratio(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, std::int64_t{1996}), 4.86230675408845, 1e-9);
  // sqn([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::sqn(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 1.09634783054466, 1e-9);
  // sqn_capped([120, -80, 50, 200, -60, -40, 90, -100, 30, 150], 5)
  CHECK_NEAR(scrub::math::sqn_capped(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}, 5.0), 0.775234985517289, 1e-9);
  // runs_test_zscore([5, 4, 3, 2, -1, -2, -3, 6, 7, -4, -5, 8, 9, 3])
  CHECK_NEAR(scrub::math::runs_test_zscore(std::vector<double>{5.0, 4.0, 3.0, 2.0, -1.0, -2.0, -3.0, 6.0, 7.0, -4.0, -5.0, 8.0, 9.0, 3.0}), -1.48225369737836, 1e-9);
  // runs_test_pvalue([5, 4, 3, 2, -1, -2, -3, 6, 7, -4, -5, 8, 9, 3])
  CHECK_NEAR(scrub::math::runs_test_pvalue(std::vector<double>{5.0, 4.0, 3.0, 2.0, -1.0, -2.0, -3.0, 6.0, 7.0, -4.0, -5.0, 8.0, 9.0, 3.0}), 0.138272803523349, 1e-9);
  // kelly_fraction(0.55, 1.5)
  CHECK_NEAR(scrub::math::kelly_fraction(0.55, 1.5), 0.25, 1e-9);
  // kelly_fraction_from_pnl([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::kelly_fraction_from_pnl(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 0.3375, 1e-9);
  // kelly_gaussian(0.0006, 0.0001)
  CHECK_NEAR(scrub::math::kelly_gaussian(0.0006, 0.0001), 6, 1e-9);
  // kelly_from_returns([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.0)
  CHECK_NEAR(scrub::math::kelly_from_returns(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.0), 20.5795884082318, 1e-9);
  // kelly_optimal_leverage([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008])
  CHECK_NEAR(scrub::math::kelly_optimal_leverage(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}), 22.6512296045088, 1e-9);
  // fractional_kelly(0.2, 0.5)
  CHECK_NEAR(scrub::math::fractional_kelly(0.2, 0.5), 0.1, 1e-9);
  // kelly_growth_rate(0.55, 1.5, 0.25)
  CHECK_NEAR(scrub::math::kelly_growth_rate(0.55, 1.5, 0.25), 0.0456926195118926, 1e-9);
  // optimal_f([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::optimal_f(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 0.41138705963498, 1e-9);
  // terminal_wealth_relative([120, -80, 50, 200, -60, -40, 90, -100, 30, 150], 0.2)
  CHECK_NEAR(scrub::math::terminal_wealth_relative(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}, 0.2), 1.68932575569838, 1e-9);
  // risk_of_ruin_classic(0.55, 20)
  CHECK_NEAR(scrub::math::risk_of_ruin_classic(0.55, 20.0), 0.0180715950213803, 1e-9);
  // risk_of_ruin(0.45, 2, 15)
  CHECK_NEAR(scrub::math::risk_of_ruin(0.45, 2.0, 15.0), 0.00630311216272579, 1e-9);
  // risk_of_ruin_brownian(100, 1000, 5000)
  CHECK_NEAR(scrub::math::risk_of_ruin_brownian(100.0, 1000.0, 5000.0), 0.367879441171442, 1e-9);
  // risk_of_ruin_returns([0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008], 0.3)
  CHECK_NEAR(scrub::math::risk_of_ruin_returns(std::vector<double>{0.01, -0.02, 0.03, 0.015, -0.005, 0.02, -0.01, 0.005, 0.012, -0.008}, 0.3), 5.27540688066252e-07, 1e-9);
  // risk_of_ruin_fixed_fraction(0.45, 2.0, 0.02, 0.5)
  CHECK_NEAR(scrub::math::risk_of_ruin_fixed_fraction(0.45, 2.0, 0.02, 0.5), 0.000215075888475949, 1e-9);
  // trade_count([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub::math::trade_count(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}) == 8);
  // winning_trades([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub::math::winning_trades(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}) == 4);
  // losing_trades([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub::math::losing_trades(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}) == 3);
  // breakeven_trades([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub::math::breakeven_trades(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}) == 1);
  // win_rate([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK_NEAR(scrub::math::win_rate(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}), 0.5, 1e-9);
  // loss_rate([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK_NEAR(scrub::math::loss_rate(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}), 0.375, 1e-9);
  // gross_profit([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::gross_profit(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 640, 1e-9);
  // gross_loss([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::gross_loss(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), -280, 1e-9);
  // net_profit([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::net_profit(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 360, 1e-9);
  // average_win([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::average_win(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 106.666666666667, 1e-9);
  // average_loss([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::average_loss(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), -70, 1e-9);
  // largest_win([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::largest_win(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), 200, 1e-9);
  // largest_loss([120, -80, 50, 200, -60, -40, 90, -100, 30, 150])
  CHECK_NEAR(scrub::math::largest_loss(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}), -100, 1e-9);
  // trade_outcomes([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub_eq_vec(scrub::math::trade_outcomes(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}), {1, 0, -1, -1, 1, 1, 1, -1}, 1e-9));
  // streak_series([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK(scrub_eq_vec(scrub::math::streak_series(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}), {1, 2, -1, -2, -3, 1, 2, 3, -1, 1}, 1e-9));
  // max_consecutive_wins([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK(scrub::math::max_consecutive_wins(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}) == 3);
  // max_consecutive_losses([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK(scrub::math::max_consecutive_losses(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}) == 3);
  // current_streak([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK(scrub::math::current_streak(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}) == 1);
  // average_win_streak([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK_NEAR(scrub::math::average_win_streak(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}), 2, 1e-9);
  // average_loss_streak([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK_NEAR(scrub::math::average_loss_streak(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}), 2, 1e-9);
  // max_consecutive_loss_amount([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK_NEAR(scrub::math::max_consecutive_loss_amount(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}), -7, 1e-9);
  // max_consecutive_win_amount([5, 3, -2, -1, -4, 6, 7, 8, -3, 2])
  CHECK_NEAR(scrub::math::max_consecutive_win_amount(std::vector<double>{5.0, 3.0, -2.0, -1.0, -4.0, 6.0, 7.0, 8.0, -3.0, 2.0}), 21, 1e-9);
  // running_win_rate([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub_eq_vec(scrub::math::running_win_rate(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}), {1, 0.5, 0.333333333333333, 0.25, 0.4, 0.5, 0.571428571428571, 0.5}, 1e-9));
  // running_expectancy([50, 0, -20, -30, 40, 10, 20, -10])
  CHECK(scrub_eq_vec(scrub::math::running_expectancy(std::vector<double>{50.0, 0.0, -20.0, -30.0, 40.0, 10.0, 20.0, -10.0}), {50, 25, 10, 0, 8, 8.33333333333333, 10, 7.5}, 1e-9));
  // running_profit_factor([-50, 120, -30, 80, -20, 60])
  CHECK(scrub_eq_vec(scrub::math::running_profit_factor(std::vector<double>{-50.0, 120.0, -30.0, 80.0, -20.0, 60.0}), {0, 2.4, 1.5, 2.5, 2, 2.6}, 1e-9));
  // holding_periods([0, 5, 9], [4, 8, 20])
  CHECK(scrub_eq_vec(scrub::math::holding_periods(std::vector<double>{0.0, 5.0, 9.0}, std::vector<double>{4.0, 8.0, 20.0}), {4, 3, 11}, 1e-9));
  // average_holding_period([0, 5, 9], [4, 8, 20])
  CHECK_NEAR(scrub::math::average_holding_period(std::vector<double>{0.0, 5.0, 9.0}, std::vector<double>{4.0, 8.0, 20.0}), 6, 1e-9);
  // average_holding_period_wins([10, -5, 20], [0, 5, 9], [4, 8, 20])
  CHECK_NEAR(scrub::math::average_holding_period_wins(std::vector<double>{10.0, -5.0, 20.0}, std::vector<double>{0.0, 5.0, 9.0}, std::vector<double>{4.0, 8.0, 20.0}), 7.5, 1e-9);
  // average_holding_period_losses([10, -5, 20], [0, 5, 9], [4, 8, 20])
  CHECK_NEAR(scrub::math::average_holding_period_losses(std::vector<double>{10.0, -5.0, 20.0}, std::vector<double>{0.0, 5.0, 9.0}, std::vector<double>{4.0, 8.0, 20.0}), 3, 1e-9);
  // max_favorable_excursion([100, 98, 103, 101], 100, 1)
  CHECK_NEAR(scrub::math::max_favorable_excursion(std::vector<double>{100.0, 98.0, 103.0, 101.0}, 100.0, std::int64_t{1}), 3, 1e-9);
  // max_adverse_excursion([100, 98, 103, 101], 100, 1)
  CHECK_NEAR(scrub::math::max_adverse_excursion(std::vector<double>{100.0, 98.0, 103.0, 101.0}, 100.0, std::int64_t{1}), 2, 1e-9);
  // trade_excursions([100, 98, 103, 101], 100, 1)
  { auto t_ = scrub::math::trade_excursions(std::vector<double>{100.0, 98.0, 103.0, 101.0}, 100.0, std::int64_t{1});
    CHECK_NEAR(std::get<0>(t_), 2, 1e-9);
    CHECK_NEAR(std::get<1>(t_), 3, 1e-9);
  }
  // edge_ratio([3, 5, 2], [1, 2, 2], [1.0, 1.5, 1.0])
  CHECK_NEAR(scrub::math::edge_ratio(std::vector<double>{3.0, 5.0, 2.0}, std::vector<double>{1.0, 2.0, 2.0}, std::vector<double>{1.0, 1.5, 1.0}), 1.92307692307692, 1e-9);
  // trade_efficiency([2, -1, 3], [3, 1, 4], [1, 2, 1])
  CHECK(scrub_eq_vec(scrub::math::trade_efficiency(std::vector<double>{2.0, -1.0, 3.0}, std::vector<double>{3.0, 1.0, 4.0}, std::vector<double>{1.0, 2.0, 1.0}), {0.5, -0.333333333333333, 0.6}, 1e-9));
  // entry_efficiency([3, 1, 4], [1, 2, 1])
  CHECK(scrub_eq_vec(scrub::math::entry_efficiency(std::vector<double>{3.0, 1.0, 4.0}, std::vector<double>{1.0, 2.0, 1.0}), {0.75, 0.333333333333333, 0.8}, 1e-9));
  // exit_efficiency([2, -1, 3], [3, 1, 4])
  CHECK(scrub_eq_vec(scrub::math::exit_efficiency(std::vector<double>{2.0, -1.0, 3.0}, std::vector<double>{3.0, 1.0, 4.0}), {0.666666666666667, -1, 0.75}, 1e-9));
  // giveback([2, -1, 3], [3, 1, 4])
  CHECK(scrub_eq_vec(scrub::math::giveback(std::vector<double>{2.0, -1.0, 3.0}, std::vector<double>{3.0, 1.0, 4.0}), {1, 2, 1}, 1e-9));
  // r_multiples([200, -100, 300], [100, 100, 150])
  CHECK(scrub_eq_vec(scrub::math::r_multiples(std::vector<double>{200.0, -100.0, 300.0}, std::vector<double>{100.0, 100.0, 150.0}), {2, -1, 2}, 1e-9));
  // r_multiples_fixed([200, -100, 300], 100)
  CHECK(scrub_eq_vec(scrub::math::r_multiples_fixed(std::vector<double>{200.0, -100.0, 300.0}, 100.0), {2, -1, 3}, 1e-9));
  // net_pnl_after_costs([100, -50, 80], [2, 1, 3], 4.5)
  CHECK(scrub_eq_vec(scrub::math::net_pnl_after_costs(std::vector<double>{100.0, -50.0, 80.0}, std::vector<double>{2.0, 1.0, 3.0}, 4.5), {91, -54.5, 66.5}, 1e-9));
  // commission_total([2, -1, 3], 1.25)
  CHECK_NEAR(scrub::math::commission_total(std::vector<double>{2.0, -1.0, 3.0}, 1.25), 7.5, 1e-9);
  // slippage_cost(1.5, 5.0, 2)
  CHECK_NEAR(scrub::math::slippage_cost(1.5, 5.0, 2.0), 15, 1e-9);
  // cost_drag_ratio([100, -50, 80], [95, -55, 72])
  CHECK_NEAR(scrub::math::cost_drag_ratio(std::vector<double>{100.0, -50.0, 80.0}, std::vector<double>{95.0, -55.0, 72.0}), 0.138461538461538, 1e-9);
  // exposure_time([0, 1, 1, 0, -1, 0])
  CHECK_NEAR(scrub::math::exposure_time(std::vector<double>{0.0, 1.0, 1.0, 0.0, -1.0, 0.0}), 0.5, 1e-9);
  // average_exposure([0, 2, 2, 0, -1, 0])
  CHECK_NEAR(scrub::math::average_exposure(std::vector<double>{0.0, 2.0, 2.0, 0.0, -1.0, 0.0}), 0.833333333333333, 1e-9);
  // position_turnover([0, 1, 1, 0, -1, 0])
  CHECK_NEAR(scrub::math::position_turnover(std::vector<double>{0.0, 1.0, 1.0, 0.0, -1.0, 0.0}), 0.666666666666667, 1e-9);
  // annualized_turnover([0, 1, 1, 0, -1, 0], 252)
  CHECK_NEAR(scrub::math::annualized_turnover(std::vector<double>{0.0, 1.0, 1.0, 0.0, -1.0, 0.0}, 252.0), 168, 1e-9);
  // position_changes([0, 1, 1, 2, 0, -1])
  CHECK(scrub::math::position_changes(std::vector<double>{0.0, 1.0, 1.0, 2.0, 0.0, -1.0}) == 4);
  // round_trip_count([0, 1, 2, 1, 0, -1, 1])
  CHECK(scrub::math::round_trip_count(std::vector<double>{0.0, 1.0, 2.0, 1.0, 0.0, -1.0, 1.0}) == 3);
  // bar_pnl([0, 1, 1, 0], [100, 101, 103, 102], 50)
  CHECK(scrub_eq_vec(scrub::math::bar_pnl(std::vector<double>{0.0, 1.0, 1.0, 0.0}, std::vector<double>{100.0, 101.0, 103.0, 102.0}, 50.0), {scrub::NaN, 0, 100, -50}, 1e-9));
  // strategy_returns([0, 1, 1, -1], [0.0, 0.01, -0.02, 0.005])
  CHECK(scrub_eq_vec(scrub::math::strategy_returns(std::vector<double>{0.0, 1.0, 1.0, -1.0}, std::vector<double>{0.0, 0.01, -0.02, 0.005}), {scrub::NaN, 0, -0.02, 0.005}, 1e-9));
  // trade_pnl_from_positions([0, 1, 1, 2, 0, -1, -1, 0], [100, 101, 102, 103, 105, 104, 103, 101], 50)
  CHECK(scrub_eq_vec(scrub::math::trade_pnl_from_positions(std::vector<double>{0.0, 1.0, 1.0, 2.0, 0.0, -1.0, -1.0, 0.0}, std::vector<double>{100.0, 101.0, 102.0, 103.0, 105.0, 104.0, 103.0, 101.0}, 50.0, false), {300, 150}, 1e-9));
  // top_trades_profit_share([120, -80, 50, 200, -60, -40, 90, -100, 30, 150], 2)
  CHECK_NEAR(scrub::math::top_trades_profit_share(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}, std::int64_t{2}), 0.546875, 1e-9);
  // net_profit_excluding_top([120, -80, 50, 200, -60, -40, 90, -100, 30, 150], 2)
  CHECK_NEAR(scrub::math::net_profit_excluding_top(std::vector<double>{120.0, -80.0, 50.0, 200.0, -60.0, -40.0, 90.0, -100.0, 30.0, 150.0}, std::int64_t{2}), 10, 1e-9);
  // wilson_interval(30, 50, 0.95)
  { auto t_ = scrub::math::wilson_interval(std::int64_t{30}, std::int64_t{50}, 0.95);
    CHECK_NEAR(std::get<0>(t_), 0.461814377475894, 1e-9);
    CHECK_NEAR(std::get<1>(t_), 0.723916102697435, 1e-9);
  }
  // win_rate_zscore(0.6, 100, 0.5)
  CHECK_NEAR(scrub::math::win_rate_zscore(0.6, 100.0, 0.5), 2, 1e-9);
  // losing_streak_probability(0.5, 5, 20)
  CHECK_NEAR(scrub::math::losing_streak_probability(0.5, std::int64_t{5}, std::int64_t{20}), 0.249870300292969, 1e-9);
  // expected_longest_streak(0.5, 20)
  CHECK_NEAR(scrub::math::expected_longest_streak(0.5, std::int64_t{20}), 3.72924613952637, 1e-9);
}
// END GENERATED EXAMPLES
