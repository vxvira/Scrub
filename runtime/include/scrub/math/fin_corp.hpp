// Scrub math: corporate finance, valuation, financial-statement ratios, credit scores and operations helpers (finance/corporate).
// Conventions
//   * Rates, growth rates and tax rates are fractions (0.08 = 8 %); amounts are in any one currency unit. Cash flows are at the END of each period
//     (first flow after one period) unless a function says otherwise.
//   * Ratio functions return NaN for a zero denominator or non-finite input; a negative denominator is allowed and gives a negative ratio (the sign
//     is the information, for example negative equity). Valuation formulas that need discount rate > growth rate return NaN otherwise.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "dist_continuous.hpp"
#include "fin_options.hpp"
#include "numerical_roots.hpp"

namespace scrub::math::fin {

namespace detail_corp {
inline bool ok(f64 a) { return std::isfinite(a); }
inline bool ok(f64 a, f64 b) { return ok(a) && ok(b); }
inline bool ok(f64 a, f64 b, f64 c) { return ok(a) && ok(b) && ok(c); }
inline bool ok(f64 a, f64 b, f64 c, f64 d) { return ok(a, b) && ok(c, d); }
inline bool ok(f64 a, f64 b, f64 c, f64 d, f64 e) { return ok(a, b, c) && ok(d, e); }
inline bool ok(f64 a, f64 b, f64 c, f64 d, f64 e, f64 f) { return ok(a, b, c) && ok(d, e, f); }
inline bool ok(f64 a, f64 b, f64 c, f64 d, f64 e, f64 f, f64 g) { return ok(a, b, c, d) && ok(e, f, g); }
inline f64 ratio(f64 a, f64 b) { return (ok(a, b) && b != 0.0) ? a / b : NaN; }
inline bool finite_series(Span x) {
  for (f64 v : x)
    if (!std::isfinite(v)) return false;
  return true;
}
}  // namespace detail_corp

// ---------------------------------------------------------------------------------------------------------------
// Discounted cash flow and dividend models
// ---------------------------------------------------------------------------------------------------------------
inline f64 gordon_growth_value(f64 next_cash_flow, f64 discount_rate, f64 growth_rate) {
  using namespace detail_corp;
  if (!ok(next_cash_flow, discount_rate, growth_rate) || !(discount_rate > growth_rate)) return NaN;
  return next_cash_flow / (discount_rate - growth_rate);
}
inline f64 terminal_value_gordon(f64 last_cash_flow, f64 discount_rate, f64 growth_rate) {
  using namespace detail_corp;
  if (!ok(last_cash_flow, discount_rate, growth_rate) || !(discount_rate > growth_rate)) return NaN;
  return last_cash_flow * (1.0 + growth_rate) / (discount_rate - growth_rate);
}
inline f64 terminal_value_exit_multiple(f64 metric, f64 multiple) { return detail_corp::ok(metric, multiple) ? metric * multiple : NaN; }
inline f64 ddm_two_stage(f64 dividend0, f64 high_growth, std::int64_t high_growth_years, f64 stable_growth, f64 discount_rate) {
  using namespace detail_corp;
  if (!ok(dividend0, high_growth, stable_growth, discount_rate) || high_growth_years < 0 || high_growth_years > 100000 || !(discount_rate > stable_growth) || !(1.0 + discount_rate > 0.0)) return NaN;
  f64 pv = 0.0, d = dividend0;
  for (std::int64_t t = 1; t <= high_growth_years; ++t) {
    d *= 1.0 + high_growth;
    pv += d / std::pow(1.0 + discount_rate, static_cast<f64>(t));
  }
  return pv + d * (1.0 + stable_growth) / (discount_rate - stable_growth) / std::pow(1.0 + discount_rate, static_cast<f64>(high_growth_years));
}
inline f64 ddm_h_model(f64 dividend0, f64 discount_rate, f64 long_term_growth, f64 short_term_growth, f64 half_life_years) {
  using namespace detail_corp;
  if (!ok(dividend0, discount_rate, long_term_growth, short_term_growth, half_life_years) || !(discount_rate > long_term_growth) || half_life_years < 0.0) return NaN;
  return dividend0 * ((1.0 + long_term_growth) + half_life_years * (short_term_growth - long_term_growth)) / (discount_rate - long_term_growth);
}
inline f64 ddm_multi_stage(f64 dividend0, std::span<const double> growth_rates, f64 discount_rate, f64 terminal_growth) {
  using namespace detail_corp;
  if (!ok(dividend0, discount_rate, terminal_growth) || !finite_series(growth_rates) || !(discount_rate > terminal_growth) || !(1.0 + discount_rate > 0.0)) return NaN;
  f64 pv = 0.0, d = dividend0, df = 1.0;
  for (f64 g : growth_rates) {
    d *= 1.0 + g;
    df /= 1.0 + discount_rate;
    pv += d * df;
  }
  return pv + d * (1.0 + terminal_growth) / (discount_rate - terminal_growth) * df;
}
inline f64 growing_annuity_pv(f64 payment, f64 rate, f64 growth, f64 periods) {
  using namespace detail_corp;
  if (!ok(payment, rate, growth, periods) || periods < 0.0 || !(1.0 + rate > 0.0) || !(1.0 + growth > 0.0)) return NaN;
  if (rate == growth) return payment * periods / (1.0 + rate);
  return payment / (rate - growth) * (1.0 - std::pow((1.0 + growth) / (1.0 + rate), periods));
}
inline f64 growing_annuity_fv(f64 payment, f64 rate, f64 growth, f64 periods) {
  using namespace detail_corp;
  if (!ok(payment, rate, growth, periods) || periods < 0.0 || !(1.0 + rate > 0.0) || !(1.0 + growth > 0.0)) return NaN;
  if (rate == growth) return payment * periods * std::pow(1.0 + rate, periods - 1.0);
  return payment * (std::pow(1.0 + rate, periods) - std::pow(1.0 + growth, periods)) / (rate - growth);
}
inline f64 growing_perpetuity_pv(f64 payment, f64 rate, f64 growth) { return gordon_growth_value(payment, rate, growth); }
inline f64 dcf_enterprise_value(std::span<const double> cash_flows, f64 discount_rate, f64 terminal_growth) {
  using namespace detail_corp;
  if (cash_flows.empty() || !finite_series(cash_flows) || !ok(discount_rate, terminal_growth) || !(discount_rate > terminal_growth) || !(1.0 + discount_rate > 0.0)) return NaN;
  f64 pv = 0.0, df = 1.0;
  for (f64 c : cash_flows) {
    df /= 1.0 + discount_rate;
    pv += c * df;
  }
  return pv + cash_flows.back() * (1.0 + terminal_growth) / (discount_rate - terminal_growth) * df;
}
inline f64 dcf_value_with_terminal(std::span<const double> cash_flows, f64 discount_rate, f64 terminal_value) {
  using namespace detail_corp;
  if (cash_flows.empty() || !finite_series(cash_flows) || !ok(discount_rate, terminal_value) || !(1.0 + discount_rate > 0.0)) return NaN;
  f64 pv = 0.0, df = 1.0;
  for (f64 c : cash_flows) {
    df /= 1.0 + discount_rate;
    pv += c * df;
  }
  return pv + terminal_value * df;
}
inline f64 residual_income_value(f64 book_value, std::span<const double> residual_incomes, f64 cost_of_equity, f64 terminal_growth) {
  using namespace detail_corp;
  if (residual_incomes.empty() || !finite_series(residual_incomes) || !ok(book_value, cost_of_equity, terminal_growth) || !(cost_of_equity > terminal_growth) || !(1.0 + cost_of_equity > 0.0)) return NaN;
  f64 pv = 0.0, df = 1.0;
  for (f64 ri : residual_incomes) {
    df /= 1.0 + cost_of_equity;
    pv += ri * df;
  }
  return book_value + pv + residual_incomes.back() * (1.0 + terminal_growth) / (cost_of_equity - terminal_growth) * df;
}
inline f64 implied_growth_rate(f64 price, f64 dividend0, f64 cost_of_equity) {
  using namespace detail_corp;
  if (!ok(price, dividend0, cost_of_equity) || !(price + dividend0 > 0.0) || !(price > 0.0)) return NaN;
  return (price * cost_of_equity - dividend0) / (price + dividend0);
}

// ---------------------------------------------------------------------------------------------------------------
// Cost of capital
// ---------------------------------------------------------------------------------------------------------------
inline f64 wacc(f64 equity_value, f64 debt_value, f64 cost_of_equity, f64 cost_of_debt, f64 tax_rate = 0.0) {
  using namespace detail_corp;
  if (!ok(equity_value, debt_value, cost_of_equity, cost_of_debt, tax_rate) || equity_value < 0.0 || debt_value < 0.0 || !(equity_value + debt_value > 0.0)) return NaN;
  const f64 v = equity_value + debt_value;
  return equity_value / v * cost_of_equity + debt_value / v * cost_of_debt * (1.0 - tax_rate);
}
inline f64 cost_of_equity_capm(f64 rf, f64 beta, f64 equity_risk_premium) {
  using namespace detail_corp;
  return ok(rf, beta, equity_risk_premium) ? rf + beta * equity_risk_premium : NaN;
}
inline f64 cost_of_equity_ddm(f64 next_dividend, f64 price, f64 growth_rate) {
  using namespace detail_corp;
  return ok(next_dividend, price, growth_rate) && price > 0.0 ? next_dividend / price + growth_rate : NaN;
}
inline f64 cost_of_equity_mm(f64 unlevered_cost, f64 cost_of_debt, f64 debt_to_equity, f64 tax_rate = 0.0) {
  using namespace detail_corp;
  if (!ok(unlevered_cost, cost_of_debt, debt_to_equity, tax_rate) || debt_to_equity < 0.0) return NaN;
  return unlevered_cost + (unlevered_cost - cost_of_debt) * debt_to_equity * (1.0 - tax_rate);
}
inline f64 after_tax_cost_of_debt(f64 pre_tax_cost, f64 tax_rate) {
  using namespace detail_corp;
  return ok(pre_tax_cost, tax_rate) && tax_rate >= 0.0 && tax_rate <= 1.0 ? pre_tax_cost * (1.0 - tax_rate) : NaN;
}
inline f64 levered_beta(f64 unlevered_beta, f64 debt_to_equity, f64 tax_rate = 0.0) {
  using namespace detail_corp;
  if (!ok(unlevered_beta, debt_to_equity, tax_rate) || debt_to_equity < 0.0) return NaN;
  return unlevered_beta * (1.0 + (1.0 - tax_rate) * debt_to_equity);
}
inline f64 unlevered_beta(f64 levered_beta, f64 debt_to_equity, f64 tax_rate = 0.0) {
  using namespace detail_corp;
  if (!ok(levered_beta, debt_to_equity, tax_rate) || debt_to_equity < 0.0) return NaN;
  return levered_beta / (1.0 + (1.0 - tax_rate) * debt_to_equity);
}
inline f64 cost_of_preferred(f64 dividend, f64 price) {
  using namespace detail_corp;
  return ok(dividend, price) && price > 0.0 ? dividend / price : NaN;
}

// ---------------------------------------------------------------------------------------------------------------
// Enterprise value, free cash flow, multiples and per-share figures
// ---------------------------------------------------------------------------------------------------------------
inline f64 enterprise_value(f64 market_cap, f64 total_debt, f64 cash, f64 minority_interest = 0.0, f64 preferred_equity = 0.0) {
  using namespace detail_corp;
  return ok(market_cap, total_debt, cash, minority_interest, preferred_equity) ? market_cap + total_debt + minority_interest + preferred_equity - cash : NaN;
}
inline f64 equity_value_from_ev(f64 ev, f64 total_debt, f64 cash, f64 minority_interest = 0.0, f64 preferred_equity = 0.0) {
  using namespace detail_corp;
  return ok(ev, total_debt, cash, minority_interest, preferred_equity) ? ev - total_debt - minority_interest - preferred_equity + cash : NaN;
}
inline f64 equity_value_per_share(f64 equity_value, f64 shares) {
  using namespace detail_corp;
  return ok(equity_value, shares) && shares > 0.0 ? equity_value / shares : NaN;
}
inline f64 free_cash_flow_to_firm(f64 ebit, f64 tax_rate, f64 depreciation, f64 capex, f64 change_in_nwc) {
  using namespace detail_corp;
  return ok(ebit, tax_rate, depreciation, capex, change_in_nwc) ? ebit * (1.0 - tax_rate) + depreciation - capex - change_in_nwc : NaN;
}
inline f64 free_cash_flow_to_equity(f64 net_income, f64 depreciation, f64 capex, f64 change_in_nwc, f64 net_borrowing) {
  using namespace detail_corp;
  return ok(net_income, depreciation, capex, change_in_nwc, net_borrowing) ? net_income + depreciation - capex - change_in_nwc + net_borrowing : NaN;
}
inline f64 ev_to_ebitda(f64 ev, f64 ebitda) { return detail_corp::ratio(ev, ebitda); }
inline f64 peg_ratio(f64 price_to_earnings, f64 growth_percent) {
  using namespace detail_corp;
  return ok(price_to_earnings, growth_percent) && growth_percent > 0.0 ? price_to_earnings / growth_percent : NaN;
}
inline f64 graham_number(f64 eps, f64 book_value_per_share) {
  using namespace detail_corp;
  return ok(eps, book_value_per_share) && eps > 0.0 && book_value_per_share > 0.0 ? std::sqrt(22.5 * eps * book_value_per_share) : NaN;
}
inline f64 earnings_per_share(f64 net_income, f64 preferred_dividends, f64 weighted_shares) {
  using namespace detail_corp;
  return ok(net_income, preferred_dividends, weighted_shares) && weighted_shares > 0.0 ? (net_income - preferred_dividends) / weighted_shares : NaN;
}
inline f64 diluted_eps_treasury_stock(f64 net_income, f64 shares, f64 options, f64 strike, f64 average_price) {
  using namespace detail_corp;
  if (!ok(net_income, shares, options, strike, average_price) || !(shares > 0.0) || options < 0.0 || !(average_price > 0.0)) return NaN;
  const f64 extra = average_price > strike ? options * (1.0 - strike / average_price) : 0.0;
  return net_income / (shares + extra);
}

// ---------------------------------------------------------------------------------------------------------------
// Financial-statement ratios
// ---------------------------------------------------------------------------------------------------------------
inline f64 current_ratio(f64 current_assets, f64 current_liabilities) { return detail_corp::ratio(current_assets, current_liabilities); }
inline f64 quick_ratio(f64 current_assets, f64 inventory, f64 current_liabilities) { return detail_corp::ok(current_assets, inventory) ? detail_corp::ratio(current_assets - inventory, current_liabilities) : NaN; }
inline f64 cash_ratio(f64 cash, f64 current_liabilities) { return detail_corp::ratio(cash, current_liabilities); }
inline f64 interest_coverage(f64 ebit, f64 interest_expense) { return detail_corp::ratio(ebit, interest_expense); }
inline f64 debt_service_coverage(f64 net_operating_income, f64 debt_service) { return detail_corp::ratio(net_operating_income, debt_service); }
inline f64 debt_to_equity(f64 total_debt, f64 equity) { return detail_corp::ratio(total_debt, equity); }
inline f64 debt_ratio(f64 total_liabilities, f64 total_assets) { return detail_corp::ratio(total_liabilities, total_assets); }
inline f64 equity_multiplier(f64 total_assets, f64 equity) { return detail_corp::ratio(total_assets, equity); }
inline f64 net_debt_to_ebitda(f64 total_debt, f64 cash, f64 ebitda) { return detail_corp::ok(total_debt, cash) ? detail_corp::ratio(total_debt - cash, ebitda) : NaN; }
inline f64 degree_of_financial_leverage(f64 ebit, f64 interest_expense) { return detail_corp::ok(ebit, interest_expense) ? detail_corp::ratio(ebit, ebit - interest_expense) : NaN; }
inline f64 degree_of_operating_leverage(f64 contribution_margin, f64 operating_income) { return detail_corp::ratio(contribution_margin, operating_income); }
inline f64 return_on_equity(f64 net_income, f64 equity) { return detail_corp::ratio(net_income, equity); }
inline f64 return_on_assets(f64 net_income, f64 total_assets) { return detail_corp::ratio(net_income, total_assets); }
inline f64 return_on_invested_capital(f64 ebit, f64 tax_rate, f64 invested_capital) { return detail_corp::ok(ebit, tax_rate) ? detail_corp::ratio(ebit * (1.0 - tax_rate), invested_capital) : NaN; }
inline f64 gross_margin(f64 revenue, f64 cost_of_goods_sold) { return detail_corp::ok(revenue, cost_of_goods_sold) ? detail_corp::ratio(revenue - cost_of_goods_sold, revenue) : NaN; }
inline f64 operating_margin(f64 ebit, f64 revenue) { return detail_corp::ratio(ebit, revenue); }
inline f64 net_margin(f64 net_income, f64 revenue) { return detail_corp::ratio(net_income, revenue); }
inline f64 asset_turnover(f64 revenue, f64 total_assets) { return detail_corp::ratio(revenue, total_assets); }
inline f64 inventory_turnover(f64 cost_of_goods_sold, f64 inventory) { return detail_corp::ratio(cost_of_goods_sold, inventory); }
inline f64 receivables_turnover(f64 revenue, f64 receivables) { return detail_corp::ratio(revenue, receivables); }
inline f64 days_sales_outstanding(f64 receivables, f64 revenue, f64 days = 365.0) { return detail_corp::ok(days) ? detail_corp::ratio(receivables, revenue) * days : NaN; }
inline f64 days_inventory_outstanding(f64 inventory, f64 cost_of_goods_sold, f64 days = 365.0) { return detail_corp::ok(days) ? detail_corp::ratio(inventory, cost_of_goods_sold) * days : NaN; }
inline f64 days_payables_outstanding(f64 payables, f64 cost_of_goods_sold, f64 days = 365.0) { return detail_corp::ok(days) ? detail_corp::ratio(payables, cost_of_goods_sold) * days : NaN; }
inline f64 cash_conversion_cycle(f64 days_sales, f64 days_inventory, f64 days_payables) {
  using namespace detail_corp;
  return ok(days_sales, days_inventory, days_payables) ? days_sales + days_inventory - days_payables : NaN;
}
inline f64 dividend_payout_ratio(f64 dividends, f64 net_income) { return detail_corp::ratio(dividends, net_income); }
inline f64 free_cash_flow_yield(f64 free_cash_flow, f64 market_cap) { return detail_corp::ratio(free_cash_flow, market_cap); }

// ---------------------------------------------------------------------------------------------------------------
// Scores
// ---------------------------------------------------------------------------------------------------------------
inline f64 altman_z_score(f64 working_capital, f64 retained_earnings, f64 ebit, f64 market_value_equity, f64 sales, f64 total_assets, f64 total_liabilities) {
  using namespace detail_corp;
  if (!ok(working_capital, retained_earnings, ebit, market_value_equity, sales, total_assets, total_liabilities) || !(total_assets > 0.0) || !(total_liabilities > 0.0)) return NaN;
  return 1.2 * working_capital / total_assets + 1.4 * retained_earnings / total_assets + 3.3 * ebit / total_assets + 0.6 * market_value_equity / total_liabilities + 1.0 * sales / total_assets;
}
inline f64 altman_z_prime(f64 working_capital, f64 retained_earnings, f64 ebit, f64 book_value_equity, f64 sales, f64 total_assets, f64 total_liabilities) {
  using namespace detail_corp;
  if (!ok(working_capital, retained_earnings, ebit, book_value_equity, sales, total_assets, total_liabilities) || !(total_assets > 0.0) || !(total_liabilities > 0.0)) return NaN;
  return 0.717 * working_capital / total_assets + 0.847 * retained_earnings / total_assets + 3.107 * ebit / total_assets + 0.420 * book_value_equity / total_liabilities + 0.998 * sales / total_assets;
}
inline f64 altman_z_double_prime(f64 working_capital, f64 retained_earnings, f64 ebit, f64 book_value_equity, f64 total_assets, f64 total_liabilities, f64 constant = 0.0) {
  using namespace detail_corp;
  if (!ok(working_capital, retained_earnings, ebit, book_value_equity, total_assets, total_liabilities, constant) || !(total_assets > 0.0) || !(total_liabilities > 0.0)) return NaN;
  return 6.56 * working_capital / total_assets + 3.26 * retained_earnings / total_assets + 6.72 * ebit / total_assets + 1.05 * book_value_equity / total_liabilities + constant;
}
inline std::int64_t altman_z_zone(f64 z, std::int64_t model = 0) {
  if (!std::isfinite(z) || model < 0 || model > 2) return -1;
  static const f64 lo[] = {1.81, 1.23, 1.10}, hi[] = {2.99, 2.90, 2.60};
  return z < lo[model] ? 0 : (z > hi[model] ? 2 : 1);
}
inline std::int64_t piotroski_f_score(f64 net_income, f64 operating_cash_flow, f64 roa, f64 roa_prior, f64 leverage, f64 leverage_prior, f64 current_ratio_now, f64 current_ratio_prior, f64 shares, f64 shares_prior, f64 gross_margin_now,
                                      f64 gross_margin_prior, f64 asset_turnover_now, f64 asset_turnover_prior) {
  using namespace detail_corp;
  if (!ok(net_income, operating_cash_flow, roa, roa_prior, leverage, leverage_prior, current_ratio_now) || !ok(current_ratio_prior, shares, shares_prior, gross_margin_now, gross_margin_prior, asset_turnover_now, asset_turnover_prior)) return -1;
  std::int64_t s = 0;
  s += net_income > 0.0;
  s += operating_cash_flow > 0.0;
  s += roa > roa_prior;
  s += operating_cash_flow > net_income;
  s += leverage < leverage_prior;
  s += current_ratio_now > current_ratio_prior;
  s += shares <= shares_prior;
  s += gross_margin_now > gross_margin_prior;
  s += asset_turnover_now > asset_turnover_prior;
  return s;
}
inline std::tuple<f64, f64, f64, f64> dupont_3(f64 net_income, f64 revenue, f64 total_assets, f64 equity) {
  using namespace detail_corp;
  const f64 m = ratio(net_income, revenue), t = ratio(revenue, total_assets), l = ratio(total_assets, equity);
  return {m, t, l, m * t * l};
}
inline std::tuple<f64, f64, f64, f64, f64, f64> dupont_5(f64 net_income, f64 pretax_income, f64 ebit, f64 revenue, f64 total_assets, f64 equity) {
  using namespace detail_corp;
  const f64 tb = ratio(net_income, pretax_income), ib = ratio(pretax_income, ebit), om = ratio(ebit, revenue), at = ratio(revenue, total_assets), em = ratio(total_assets, equity);
  return {tb, ib, om, at, em, tb * ib * om * at * em};
}

// ---------------------------------------------------------------------------------------------------------------
// Structural credit (Merton) and regulatory credit risk
// ---------------------------------------------------------------------------------------------------------------
inline f64 merton_distance_to_default(f64 asset_value, f64 debt, f64 drift, f64 asset_volatility, f64 t = 1.0) {
  using namespace detail_corp;
  if (!ok(asset_value, debt, drift, asset_volatility, t) || !(asset_value > 0.0) || !(debt > 0.0) || !(asset_volatility > 0.0) || !(t > 0.0)) return NaN;
  return (std::log(asset_value / debt) + (drift - 0.5 * asset_volatility * asset_volatility) * t) / (asset_volatility * std::sqrt(t));
}
inline f64 merton_default_probability(f64 asset_value, f64 debt, f64 drift, f64 asset_volatility, f64 t = 1.0) {
  const f64 dd = merton_distance_to_default(asset_value, debt, drift, asset_volatility, t);
  return std::isfinite(dd) ? dist::normcdf(-dd) : NaN;
}
inline f64 merton_equity_value(f64 asset_value, f64 debt, f64 r, f64 asset_volatility, f64 t = 1.0) {
  using namespace detail_corp;
  if (!ok(asset_value, debt, r, asset_volatility, t) || !(asset_value > 0.0) || !(debt > 0.0) || !(asset_volatility > 0.0) || !(t > 0.0)) return NaN;
  return bs_price(asset_value, debt, t, r, asset_volatility, 0.0, true);
}
inline f64 merton_credit_spread(f64 asset_value, f64 debt, f64 r, f64 asset_volatility, f64 t = 1.0) {
  using namespace detail_corp;
  const f64 e = merton_equity_value(asset_value, debt, r, asset_volatility, t);
  if (!std::isfinite(e) || !(t > 0.0)) return NaN;
  const f64 d = asset_value - e;  // market value of the risky debt
  if (!(d > 0.0)) return NaN;
  return -std::log(d / debt) / t - r;
}
inline std::tuple<f64, f64> merton_asset_value_and_vol(f64 equity_value, f64 equity_volatility, f64 debt, f64 r, f64 t = 1.0) {
  using namespace detail_corp;
  if (!ok(equity_value, equity_volatility, debt, r, t) || !(equity_value > 0.0) || !(equity_volatility > 0.0) || !(debt > 0.0) || !(t > 0.0)) return {NaN, NaN};
  // for a trial asset volatility s solve E = call(V; s) for V in (E, E + D); then match the volatility relation sigma_E E = N(d1) s V
  const f64 dfd = debt * std::exp(-r * t);
  auto asset_for = [&](f64 s) {
    auto f = [&](f64 v) { return bs_price(v, debt, t, r, s, 0.0, true) - equity_value; };
    const f64 lo = std::max(equity_value, 1e-12), hi = equity_value + dfd + 1e-12 * (equity_value + dfd);
    return brent_root(f, lo, hi * 1.0000001, 1e-14 * hi, 400);
  };
  auto g = [&](f64 s) {
    const f64 v = asset_for(s);
    if (!std::isfinite(v)) return NaN;
    const f64 d1 = (std::log(v / debt) + (r + 0.5 * s * s) * t) / (s * std::sqrt(t));
    return dist::normcdf(d1) * s * v - equity_volatility * equity_value;
  };
  f64 lo = 1e-6, hi = std::max(1.0, 2.0 * equity_volatility);
  const f64 glo = g(lo);
  f64 ghi = g(hi);
  for (int i = 0; i < 40 && std::isfinite(glo) && std::isfinite(ghi) && glo * ghi > 0.0; ++i) {
    hi *= 1.5;
    ghi = g(hi);
  }
  if (!std::isfinite(glo) || !std::isfinite(ghi) || glo * ghi > 0.0) return {NaN, NaN};
  const f64 s = brent_root(g, lo, hi, 1e-14, 400);
  if (!std::isfinite(s)) return {NaN, NaN};
  return {asset_for(s), s};
}
inline f64 expected_loss(f64 pd, f64 lgd, f64 ead) {
  using namespace detail_corp;
  return ok(pd, lgd, ead) && pd >= 0.0 && pd <= 1.0 && lgd >= 0.0 && lgd <= 1.0 ? pd * lgd * ead : NaN;
}
inline f64 vasicek_default_rate_quantile(f64 pd, f64 asset_correlation, f64 confidence = 0.999) {
  using namespace detail_corp;
  if (!ok(pd, asset_correlation, confidence) || !(pd > 0.0 && pd < 1.0) || !(asset_correlation >= 0.0 && asset_correlation < 1.0) || !(confidence > 0.0 && confidence < 1.0)) return NaN;
  return dist::normcdf((dist::normppf(pd) + std::sqrt(asset_correlation) * dist::normppf(confidence)) / std::sqrt(1.0 - asset_correlation));
}
inline f64 irb_asset_correlation_corporate(f64 pd) {
  if (!detail_corp::ok(pd) || !(pd > 0.0 && pd < 1.0)) return NaN;
  const f64 w = (1.0 - std::exp(-50.0 * pd)) / (1.0 - std::exp(-50.0));
  return 0.12 * w + 0.24 * (1.0 - w);
}
inline f64 irb_capital_requirement_corporate(f64 pd, f64 lgd, f64 maturity = 2.5) {
  using namespace detail_corp;
  if (!ok(pd, lgd, maturity) || !(pd > 0.0 && pd < 1.0) || !(lgd >= 0.0 && lgd <= 1.0) || !(maturity > 0.0)) return NaN;
  const f64 r = irb_asset_correlation_corporate(pd), b = std::pow(0.11852 - 0.05478 * std::log(pd), 2.0);
  const f64 k = lgd * vasicek_default_rate_quantile(pd, r, 0.999) - pd * lgd;
  return k / (1.0 - 1.5 * b) * (1.0 + (maturity - 2.5) * b);
}

// ---------------------------------------------------------------------------------------------------------------
// Growth, break-even and operations
// ---------------------------------------------------------------------------------------------------------------
inline f64 sustainable_growth_rate(f64 roe, f64 payout_ratio) {
  using namespace detail_corp;
  if (!ok(roe, payout_ratio)) return NaN;
  const f64 x = roe * (1.0 - payout_ratio);
  return x < 1.0 ? x / (1.0 - x) : NaN;
}
inline f64 internal_growth_rate(f64 roa, f64 payout_ratio) { return sustainable_growth_rate(roa, payout_ratio); }
inline f64 break_even_units(f64 fixed_costs, f64 price, f64 variable_cost) {
  using namespace detail_corp;
  return ok(fixed_costs, price, variable_cost) && price > variable_cost ? fixed_costs / (price - variable_cost) : NaN;
}
inline f64 break_even_revenue(f64 fixed_costs, f64 contribution_margin_ratio) {
  using namespace detail_corp;
  return ok(fixed_costs, contribution_margin_ratio) && contribution_margin_ratio > 0.0 && contribution_margin_ratio <= 1.0 ? fixed_costs / contribution_margin_ratio : NaN;
}
inline f64 margin_of_safety(f64 actual_sales, f64 break_even_sales) { return detail_corp::ok(actual_sales, break_even_sales) ? detail_corp::ratio(actual_sales - break_even_sales, actual_sales) : NaN; }
inline f64 economic_order_quantity(f64 annual_demand, f64 order_cost, f64 holding_cost) {
  using namespace detail_corp;
  return ok(annual_demand, order_cost, holding_cost) && annual_demand >= 0.0 && order_cost >= 0.0 && holding_cost > 0.0 ? std::sqrt(2.0 * annual_demand * order_cost / holding_cost) : NaN;
}
inline f64 reorder_point(f64 daily_demand, f64 lead_time_days, f64 safety_stock = 0.0) {
  using namespace detail_corp;
  return ok(daily_demand, lead_time_days, safety_stock) && daily_demand >= 0.0 && lead_time_days >= 0.0 && safety_stock >= 0.0 ? daily_demand * lead_time_days + safety_stock : NaN;
}
inline f64 safety_stock(f64 service_level, f64 demand_sd, f64 lead_time) {
  using namespace detail_corp;
  return ok(service_level, demand_sd, lead_time) && service_level > 0.0 && service_level < 1.0 && demand_sd >= 0.0 && lead_time >= 0.0 ? dist::normppf(service_level) * demand_sd * std::sqrt(lead_time) : NaN;
}
inline f64 newsvendor_critical_ratio(f64 price, f64 cost, f64 salvage = 0.0) {
  using namespace detail_corp;
  if (!ok(price, cost, salvage) || !(price > cost) || !(cost > salvage)) return NaN;
  return (price - cost) / (price - salvage);
}
inline f64 newsvendor_quantity_normal(f64 price, f64 cost, f64 salvage, f64 demand_mean, f64 demand_sd) {
  using namespace detail_corp;
  const f64 cr = newsvendor_critical_ratio(price, cost, salvage);
  if (!std::isfinite(cr) || !ok(demand_mean, demand_sd) || demand_sd < 0.0) return NaN;
  return demand_mean + demand_sd * dist::normppf(cr);
}

// ---------------------------------------------------------------------------------------------------------------
// Capital budgeting
// ---------------------------------------------------------------------------------------------------------------
inline f64 profitability_index(f64 initial_investment, std::span<const double> cash_flows, f64 discount_rate) {
  using namespace detail_corp;
  if (cash_flows.empty() || !finite_series(cash_flows) || !ok(initial_investment, discount_rate) || !(initial_investment > 0.0) || !(1.0 + discount_rate > 0.0)) return NaN;
  f64 pv = 0.0, df = 1.0;
  for (f64 c : cash_flows) {
    df /= 1.0 + discount_rate;
    pv += c * df;
  }
  return pv / initial_investment;
}
inline f64 equivalent_annual_annuity(f64 npv_value, f64 rate, f64 periods) {
  using namespace detail_corp;
  if (!ok(npv_value, rate, periods) || !(periods > 0.0) || !(1.0 + rate > 0.0)) return NaN;
  if (rate == 0.0) return npv_value / periods;
  return npv_value * rate / (1.0 - std::pow(1.0 + rate, -periods));
}

}  // namespace scrub::math::fin
