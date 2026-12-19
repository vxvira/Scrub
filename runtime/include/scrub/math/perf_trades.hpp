// Scrub math: trade-list statistics, streaks, MAE/MFE, costs, exposure and position-to-trade conversion
// (performance/trades). Input `pnl` is one value per closed trade (currency, points or R). NaN entries are skipped.
// A winner is pnl > 0, a loser pnl < 0; pnl == 0 is breakeven (counted in the trade total only).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <span>
#include <tuple>
#include <vector>

#include "perf_returns.hpp"

namespace scrub::math {
namespace detail::perf {

struct Trade {
  std::int64_t entry = 0, exit = 0;
  double side = 0.0, max_qty = 0.0, avg_entry = 0.0, avg_exit = NaN, pnl = 0.0;
};
// Convert a signed position series and a price series into closed trades (average-cost accounting; a sign flip closes
// the old trade and opens a new one at the same bar). include_open marks a still-open trade to the last price.
inline std::vector<Trade> trades_from_positions(Sp pos, Sp px, double pv, bool include_open) {
  std::vector<Trade> out;
  if (pos.size() != px.size()) return out;
  double q = 0.0, avg = 0.0, realized = 0.0, closed_qty = 0.0, exit_sum = 0.0, max_q = 0.0;
  std::int64_t entry = 0, last = -1;
  double last_px = NaN;
  auto finalize = [&](std::int64_t at) {
    Trade t;
    t.entry = entry;
    t.exit = at;
    t.side = q > 0 ? 1.0 : -1.0;
    t.max_qty = max_q;
    t.avg_entry = avg;
    t.avg_exit = closed_qty > 0 ? exit_sum / closed_qty : NaN;
    t.pnl = realized;
    out.push_back(t);
  };
  auto reduce = [&](double qty, double p) {  // close `qty` units of the current position at p
    realized += qty * (p - avg) * (q > 0 ? 1.0 : -1.0) * pv;
    exit_sum += qty * p;
    closed_qty += qty;
  };
  for (std::size_t i = 0; i < pos.size(); ++i) {
    double nq = pos[i], p = px[i];
    if (isn(nq) || isn(p)) continue;
    last = static_cast<std::int64_t>(i);
    last_px = p;
    if (nq == q) continue;
    auto idx = static_cast<std::int64_t>(i);
    if (q == 0.0) {
      q = nq, avg = p, entry = idx, realized = 0.0, closed_qty = 0.0, exit_sum = 0.0, max_q = std::fabs(nq);
    } else if ((nq > 0) == (q > 0) && nq != 0.0) {
      if (std::fabs(nq) > std::fabs(q)) {
        double add = std::fabs(nq) - std::fabs(q);
        avg = (avg * std::fabs(q) + p * add) / std::fabs(nq);
        max_q = std::max(max_q, std::fabs(nq));
      } else {
        reduce(std::fabs(q) - std::fabs(nq), p);
      }
      q = nq;
    } else {  // flat or flip
      reduce(std::fabs(q), p);
      finalize(idx);
      if (nq == 0.0) {
        q = 0.0;
      } else {
        q = nq, avg = p, entry = idx, realized = 0.0, closed_qty = 0.0, exit_sum = 0.0, max_q = std::fabs(nq);
      }
    }
  }
  if (include_open && q != 0.0 && last >= 0) {
    reduce(std::fabs(q), last_px);
    finalize(last);
  }
  return out;
}
// longest-run probability helper: P(at least one run of >= len successes in n trials, success prob p)
inline double prob_run_at_least(double p, std::int64_t len, std::int64_t n) {
  if (len < 1 || n < 0 || !(p >= 0.0 && p <= 1.0)) return NaN;
  if (len > n) return 0.0;
  std::vector<double> s(static_cast<std::size_t>(len), 0.0), t(static_cast<std::size_t>(len), 0.0);
  s[0] = 1.0;
  double hit = 0.0;
  for (std::int64_t i = 0; i < n; ++i) {
    std::fill(t.begin(), t.end(), 0.0);
    double reset = 0.0;
    for (std::int64_t k = 0; k < len; ++k) {
      double m = s[static_cast<std::size_t>(k)];
      reset += m * (1.0 - p);
      if (k + 1 < len)
        t[static_cast<std::size_t>(k + 1)] += m * p;
      else
        hit += m * p;
    }
    t[0] += reset;
    s.swap(t);
  }
  return hit;
}

}  // namespace detail::perf

// ---- trade counts and sums -----------------------------------------------------------------------------------

inline std::int64_t trade_count(std::span<const double> pnl) { return detail::perf::count(pnl); }
inline std::int64_t winning_trades(std::span<const double> pnl) {
  std::int64_t k = 0;
  for (double v : pnl) k += (v == v && v > 0.0);
  return k;
}
inline std::int64_t losing_trades(std::span<const double> pnl) {
  std::int64_t k = 0;
  for (double v : pnl) k += (v == v && v < 0.0);
  return k;
}
inline std::int64_t breakeven_trades(std::span<const double> pnl) {
  std::int64_t k = 0;
  for (double v : pnl) k += (v == 0.0);
  return k;
}
inline double win_rate(std::span<const double> pnl) {
  std::int64_t n = trade_count(pnl);
  return n ? static_cast<double>(winning_trades(pnl)) / static_cast<double>(n) : NaN;
}
inline double loss_rate(std::span<const double> pnl) {
  std::int64_t n = trade_count(pnl);
  return n ? static_cast<double>(losing_trades(pnl)) / static_cast<double>(n) : NaN;
}
inline double gross_profit(std::span<const double> pnl) { return detail::perf::count(pnl) ? detail::perf::wins_sum(pnl) : NaN; }
inline double gross_loss(std::span<const double> pnl) { return detail::perf::count(pnl) ? detail::perf::losses_sum(pnl) : NaN; }
inline double net_profit(std::span<const double> pnl) { return detail::perf::count(pnl) ? detail::perf::sum(pnl) : NaN; }
inline double average_win(std::span<const double> pnl) { return detail::perf::avg_win(pnl); }
inline double average_loss(std::span<const double> pnl) { return detail::perf::avg_loss(pnl); }
inline double largest_win(std::span<const double> pnl) {
  double m = NaN;
  for (double v : pnl)
    if (v == v && v > 0.0 && (m != m || v > m)) m = v;
  return m;
}
inline double largest_loss(std::span<const double> pnl) {
  double m = NaN;
  for (double v : pnl)
    if (v == v && v < 0.0 && (m != m || v < m)) m = v;
  return m;
}

// ---- streaks -------------------------------------------------------------------------------------------------

inline std::vector<double> trade_outcomes(std::span<const double> pnl) {
  std::vector<double> o(pnl.size(), NaN);
  for (std::size_t i = 0; i < pnl.size(); ++i)
    if (pnl[i] == pnl[i]) o[i] = pnl[i] > 0.0 ? 1.0 : (pnl[i] < 0.0 ? -1.0 : 0.0);
  return o;
}
inline std::vector<double> streak_series(std::span<const double> pnl) {
  std::vector<double> o(pnl.size(), NaN);
  double run = 0.0;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    double v = pnl[i];
    if (v != v) continue;
    if (v > 0.0)
      run = run > 0.0 ? run + 1.0 : 1.0;
    else if (v < 0.0)
      run = run < 0.0 ? run - 1.0 : -1.0;
    else
      run = 0.0;
    o[i] = run;
  }
  return o;
}
inline std::int64_t max_consecutive_wins(std::span<const double> pnl) {
  double m = 0.0;
  for (double s : streak_series(pnl))
    if (s == s) m = std::max(m, s);
  return static_cast<std::int64_t>(m);
}
inline std::int64_t max_consecutive_losses(std::span<const double> pnl) {
  double m = 0.0;
  for (double s : streak_series(pnl))
    if (s == s) m = std::min(m, s);
  return static_cast<std::int64_t>(-m);
}
inline std::int64_t current_streak(std::span<const double> pnl) {
  auto s = streak_series(pnl);
  for (std::size_t i = s.size(); i-- > 0;)
    if (s[i] == s[i]) return static_cast<std::int64_t>(s[i]);
  return 0;
}
namespace detail::perf {
inline double mean_streak(std::span<const double> pnl, bool wins) {
  auto s = streak_series(pnl);
  double total = 0.0, n = 0.0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] != s[i]) continue;
    // a streak ends where the next valid value does not continue it
    double next = NaN;
    for (std::size_t j = i + 1; j < s.size(); ++j)
      if (s[j] == s[j]) {
        next = s[j];
        break;
      }
    bool ends = (next != next) || (wins ? !(next > s[i]) : !(next < s[i]));
    if (ends && (wins ? s[i] > 0.0 : s[i] < 0.0)) {
      total += std::fabs(s[i]);
      n += 1.0;
    }
  }
  return n > 0 ? total / n : NaN;
}
}  // namespace detail::perf
inline double average_win_streak(std::span<const double> pnl) { return detail::perf::mean_streak(pnl, true); }
inline double average_loss_streak(std::span<const double> pnl) { return detail::perf::mean_streak(pnl, false); }
inline double max_consecutive_loss_amount(std::span<const double> pnl) {
  double run = 0.0, worst = 0.0;
  bool any = false;
  for (double v : pnl) {
    if (v != v) continue;
    any = true;
    run = v < 0.0 ? run + v : 0.0;
    worst = std::min(worst, run);
  }
  return any ? worst : NaN;
}
inline double max_consecutive_win_amount(std::span<const double> pnl) {
  double run = 0.0, best = 0.0;
  bool any = false;
  for (double v : pnl) {
    if (v != v) continue;
    any = true;
    run = v > 0.0 ? run + v : 0.0;
    best = std::max(best, run);
  }
  return any ? best : NaN;
}
inline std::vector<double> running_win_rate(std::span<const double> pnl) {
  std::vector<double> o(pnl.size(), NaN);
  double n = 0.0, w = 0.0;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (pnl[i] != pnl[i]) continue;
    n += 1.0;
    w += pnl[i] > 0.0;
    o[i] = w / n;
  }
  return o;
}
inline std::vector<double> running_expectancy(std::span<const double> pnl) {
  std::vector<double> o(pnl.size(), NaN);
  double n = 0.0, s = 0.0;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (pnl[i] != pnl[i]) continue;
    n += 1.0;
    s += pnl[i];
    o[i] = s / n;
  }
  return o;
}
inline std::vector<double> running_profit_factor(std::span<const double> pnl) {
  std::vector<double> o(pnl.size(), NaN);
  double gp = 0.0, gl = 0.0;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (pnl[i] != pnl[i]) continue;
    if (pnl[i] > 0.0) gp += pnl[i];
    if (pnl[i] < 0.0) gl -= pnl[i];
    o[i] = detail::perf::safe_div(gp, gl);
  }
  return o;
}

// ---- holding periods -----------------------------------------------------------------------------------------

inline std::vector<double> holding_periods(std::span<const double> entry, std::span<const double> exit) {
  if (entry.size() != exit.size()) return {};
  std::vector<double> o(entry.size());
  for (std::size_t i = 0; i < entry.size(); ++i) o[i] = exit[i] - entry[i];
  return o;
}
inline double average_holding_period(std::span<const double> entry, std::span<const double> exit) {
  return detail::perf::mean(holding_periods(entry, exit));
}
namespace detail::perf {
inline double mean_hold_where(std::span<const double> pnl, std::span<const double> entry, std::span<const double> exit, bool wins) {
  if (pnl.size() != entry.size() || entry.size() != exit.size()) return NaN;
  double s = 0.0, n = 0.0;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (isn(pnl[i]) || isn(entry[i]) || isn(exit[i])) continue;
    if (wins ? pnl[i] > 0.0 : pnl[i] < 0.0) {
      s += exit[i] - entry[i];
      n += 1.0;
    }
  }
  return n > 0 ? s / n : NaN;
}
}  // namespace detail::perf
inline double average_holding_period_wins(std::span<const double> pnl, std::span<const double> entry, std::span<const double> exit) {
  return detail::perf::mean_hold_where(pnl, entry, exit, true);
}
inline double average_holding_period_losses(std::span<const double> pnl, std::span<const double> entry, std::span<const double> exit) {
  return detail::perf::mean_hold_where(pnl, entry, exit, false);
}

// ---- excursions and efficiency -------------------------------------------------------------------------------

inline double max_favorable_excursion(std::span<const double> path, double entry, std::int64_t side) {
  if (side != 1 && side != -1) return NaN;
  double m = 0.0;
  bool any = false;
  for (double p : path)
    if (p == p) {
      any = true;
      m = std::max(m, static_cast<double>(side) * (p - entry));
    }
  return any ? m : NaN;
}
inline double max_adverse_excursion(std::span<const double> path, double entry, std::int64_t side) {
  if (side != 1 && side != -1) return NaN;
  double m = 0.0;
  bool any = false;
  for (double p : path)
    if (p == p) {
      any = true;
      m = std::max(m, static_cast<double>(side) * (entry - p));
    }
  return any ? m : NaN;
}
inline std::tuple<double, double> trade_excursions(std::span<const double> path, double entry, std::int64_t side) {
  return {max_adverse_excursion(path, entry, side), max_favorable_excursion(path, entry, side)};
}
inline double edge_ratio(std::span<const double> mfe, std::span<const double> mae, std::span<const double> atr_at_entry) {
  if (mfe.size() != mae.size() || mae.size() != atr_at_entry.size()) return NaN;
  double sf = 0.0, sa = 0.0, n = 0.0;
  for (std::size_t i = 0; i < mfe.size(); ++i) {
    if (!(atr_at_entry[i] > 0.0) || mfe[i] != mfe[i] || mae[i] != mae[i]) continue;
    sf += mfe[i] / atr_at_entry[i];
    sa += mae[i] / atr_at_entry[i];
    n += 1.0;
  }
  return n > 0 ? detail::perf::safe_div(sf / n, sa / n) : NaN;
}
inline std::vector<double> trade_efficiency(std::span<const double> pnl, std::span<const double> mfe, std::span<const double> mae) {
  if (pnl.size() != mfe.size() || mfe.size() != mae.size()) return {};
  std::vector<double> o(pnl.size(), NaN);
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    double range = mfe[i] + std::fabs(mae[i]);
    if (range > 0.0) o[i] = pnl[i] / range;
  }
  return o;
}
inline std::vector<double> entry_efficiency(std::span<const double> mfe, std::span<const double> mae) {
  if (mfe.size() != mae.size()) return {};
  std::vector<double> o(mfe.size(), NaN);
  for (std::size_t i = 0; i < mfe.size(); ++i) {
    double range = mfe[i] + std::fabs(mae[i]);
    if (range > 0.0) o[i] = mfe[i] / range;
  }
  return o;
}
inline std::vector<double> exit_efficiency(std::span<const double> pnl, std::span<const double> mfe) {
  if (pnl.size() != mfe.size()) return {};
  std::vector<double> o(pnl.size(), NaN);
  for (std::size_t i = 0; i < pnl.size(); ++i)
    if (mfe[i] > 0.0) o[i] = pnl[i] / mfe[i];
  return o;
}
inline std::vector<double> giveback(std::span<const double> pnl, std::span<const double> mfe) {
  if (pnl.size() != mfe.size()) return {};
  std::vector<double> o(pnl.size());
  for (std::size_t i = 0; i < pnl.size(); ++i) o[i] = mfe[i] - pnl[i];
  return o;
}

// ---- R multiples and costs -----------------------------------------------------------------------------------

inline std::vector<double> r_multiples(std::span<const double> pnl, std::span<const double> risk) {
  if (pnl.size() != risk.size()) return {};
  std::vector<double> o(pnl.size(), NaN);
  for (std::size_t i = 0; i < pnl.size(); ++i)
    if (std::fabs(risk[i]) > 0.0) o[i] = pnl[i] / std::fabs(risk[i]);
  return o;
}
inline std::vector<double> r_multiples_fixed(std::span<const double> pnl, double risk) {
  std::vector<double> o(pnl.size(), NaN);
  if (!(std::fabs(risk) > 0.0)) return o;
  for (std::size_t i = 0; i < pnl.size(); ++i) o[i] = pnl[i] / std::fabs(risk);
  return o;
}
inline std::vector<double> net_pnl_after_costs(std::span<const double> gross_pnl, std::span<const double> quantity, double cost_per_unit) {
  if (gross_pnl.size() != quantity.size()) return {};
  std::vector<double> o(gross_pnl.size());
  for (std::size_t i = 0; i < gross_pnl.size(); ++i) o[i] = gross_pnl[i] - std::fabs(quantity[i]) * cost_per_unit;
  return o;
}
inline double commission_total(std::span<const double> quantity, double commission_per_unit) {
  double s = 0.0;
  for (double q : quantity)
    if (q == q) s += std::fabs(q);
  return s * commission_per_unit;
}
inline double slippage_cost(double slippage_ticks, double tick_value, double quantity) {
  return std::fabs(slippage_ticks) * tick_value * std::fabs(quantity);
}
inline double cost_drag_ratio(std::span<const double> gross_pnl, std::span<const double> net_pnl) {
  double g = detail::perf::sum(gross_pnl), n = detail::perf::sum(net_pnl);
  return g > 0.0 ? 1.0 - n / g : NaN;
}

// ---- exposure and turnover -----------------------------------------------------------------------------------

inline double exposure_time(std::span<const double> position) {
  std::int64_t n = detail::perf::count(position), k = 0;
  for (double p : position) k += (p == p && p != 0.0);
  return n ? static_cast<double>(k) / static_cast<double>(n) : NaN;
}
inline double average_exposure(std::span<const double> position) {
  double s = 0.0;
  std::int64_t n = 0;
  for (double p : position)
    if (p == p) {
      s += std::fabs(p);
      ++n;
    }
  return n ? s / static_cast<double>(n) : NaN;
}
inline double position_turnover(std::span<const double> position) {
  double prev = 0.0, s = 0.0;
  std::int64_t n = 0;
  for (double p : position) {
    if (p != p) continue;
    s += std::fabs(p - prev);
    prev = p;
    ++n;
  }
  return n ? s / static_cast<double>(n) : NaN;
}
inline double annualized_turnover(std::span<const double> position, double periods) { return position_turnover(position) * periods; }
inline std::int64_t position_changes(std::span<const double> position) {
  double prev = 0.0;
  std::int64_t k = 0;
  for (double p : position) {
    if (p != p) continue;
    k += (p != prev);
    prev = p;
  }
  return k;
}
inline std::int64_t round_trip_count(std::span<const double> position) {
  double prev = 0.0;
  std::int64_t k = 0;
  for (double p : position) {
    if (p != p) continue;
    if (p != 0.0 && (prev == 0.0 || (p > 0.0) != (prev > 0.0))) ++k;
    prev = p;
  }
  return k;
}

// ---- positions to pnl / trades -------------------------------------------------------------------------------

inline std::vector<double> bar_pnl(std::span<const double> position, std::span<const double> prices, double point_value) {
  if (position.size() != prices.size()) return {};
  std::vector<double> o(position.size(), NaN);
  for (std::size_t i = 1; i < position.size(); ++i) o[i] = position[i - 1] * (prices[i] - prices[i - 1]) * point_value;
  return o;
}
inline std::vector<double> strategy_returns(std::span<const double> position, std::span<const double> asset_returns) {
  if (position.size() != asset_returns.size()) return {};
  std::vector<double> o(position.size(), NaN);
  for (std::size_t i = 1; i < position.size(); ++i) o[i] = position[i - 1] * asset_returns[i];
  return o;
}
inline std::vector<double> trade_pnl_from_positions(std::span<const double> position, std::span<const double> prices,
                                                    double point_value, bool include_open) {
  auto t = detail::perf::trades_from_positions(position, prices, point_value, include_open);
  std::vector<double> o;
  o.reserve(t.size());
  for (auto& x : t) o.push_back(x.pnl);
  return o;
}
// columns: entry_idx, exit_idx, side, max_qty, avg_entry, avg_exit, pnl
inline Matrix trade_log_from_positions(std::span<const double> position, std::span<const double> prices, double point_value) {
  auto t = detail::perf::trades_from_positions(position, prices, point_value, false);
  if (t.empty()) return Matrix();
  Matrix m(static_cast<i64>(t.size()), 7, 0.0);
  for (std::size_t r = 0; r < t.size(); ++r) {
    auto i = static_cast<i64>(r);
    m(i, 0) = static_cast<double>(t[r].entry);
    m(i, 1) = static_cast<double>(t[r].exit);
    m(i, 2) = t[r].side;
    m(i, 3) = t[r].max_qty;
    m(i, 4) = t[r].avg_entry;
    m(i, 5) = t[r].avg_exit;
    m(i, 6) = t[r].pnl;
  }
  return m;
}

// ---- robustness of a trade list ------------------------------------------------------------------------------

inline double top_trades_profit_share(std::span<const double> pnl, std::int64_t n) {
  auto c = detail::perf::clean(pnl);
  if (n < 0 || c.empty()) return NaN;
  std::sort(c.begin(), c.end(), std::greater<double>());
  double gp = detail::perf::wins_sum(c), top = 0.0;
  for (std::size_t i = 0; i < c.size() && i < static_cast<std::size_t>(n); ++i)
    if (c[i] > 0.0) top += c[i];
  return gp > 0.0 ? top / gp : NaN;
}
inline double net_profit_excluding_top(std::span<const double> pnl, std::int64_t n) {
  auto c = detail::perf::clean(pnl);
  if (n < 0 || c.empty()) return NaN;
  std::sort(c.begin(), c.end(), std::greater<double>());
  double s = 0.0;
  for (std::size_t i = static_cast<std::size_t>(std::min<std::int64_t>(n, static_cast<std::int64_t>(c.size()))); i < c.size(); ++i) s += c[i];
  return s;
}
inline std::tuple<double, double> wilson_interval(std::int64_t successes, std::int64_t trials, double confidence) {
  if (trials < 1 || successes < 0 || successes > trials || !(confidence > 0.0 && confidence < 1.0)) return {NaN, NaN};
  double n = static_cast<double>(trials), p = static_cast<double>(successes) / n;
  double z = detail::perf::norm_ppf(0.5 + confidence / 2.0), z2 = z * z;
  double den = 1.0 + z2 / n, centre = (p + z2 / (2.0 * n)) / den;
  double half = z * std::sqrt(p * (1.0 - p) / n + z2 / (4.0 * n * n)) / den;
  return {std::max(0.0, centre - half), std::min(1.0, centre + half)};
}
inline double win_rate_zscore(double win_rate_value, double n, double p0) {
  if (!(n > 0.0) || !(p0 > 0.0 && p0 < 1.0)) return NaN;
  return (win_rate_value - p0) / std::sqrt(p0 * (1.0 - p0) / n);
}
inline double losing_streak_probability(double loss_rate_value, std::int64_t streak_length, std::int64_t trades) {
  return detail::perf::prob_run_at_least(loss_rate_value, streak_length, trades);
}
inline double expected_longest_streak(double rate, std::int64_t trades) {
  if (trades < 0 || !(rate >= 0.0 && rate <= 1.0)) return NaN;
  double e = 0.0;
  for (std::int64_t k = 1; k <= trades; ++k) {
    double pk = detail::perf::prob_run_at_least(rate, k, trades);
    e += pk;
    if (pk < 1e-16) break;
  }
  return e;
}

}  // namespace scrub::math
