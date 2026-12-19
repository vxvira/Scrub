// Scrub math: drawdown, underwater curves and drawdown-based performance ratios (performance/drawdown).
// Drawdowns are fractions <= 0 (e.g. -0.12 = 12% below the high-water mark). Peak = running maximum of the equity
// curve; the first valid value is the initial peak. Return-based variants start from an equity of 1.
// NaN entries are skipped (series outputs keep their positions as NaN).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

#include "perf_returns.hpp"

namespace scrub::math {
namespace detail::perf {

struct DDEpisode {
  double depth = 0.0;           // fraction (<= 0) or absolute (<= 0)
  std::int64_t peak = -1;       // index of the high-water mark before the episode (-1 = initial equity)
  std::int64_t trough = -1;     // index of the lowest point
  std::int64_t recovery = -1;   // first index back at/above the peak, -1 if never recovered
  std::int64_t last = -1;       // last valid index of the data (for unrecovered episodes)
};

// episodes of a value series; absolute = depth in value units instead of fractions; init_peak = NaN for none
inline std::vector<DDEpisode> dd_episodes(Sp v, bool absolute = false, double init_peak = NaN) {
  std::vector<DDEpisode> out;
  double peak = init_peak;
  bool have = !isn(init_peak);
  std::int64_t peak_idx = -1, last = -1;
  bool in_ep = false;
  DDEpisode ep;
  for (std::size_t i = 0; i < v.size(); ++i) {
    double x = v[i];
    if (isn(x)) continue;
    last = static_cast<std::int64_t>(i);
    if (!have || x >= peak) {
      if (in_ep) {
        ep.recovery = last;
        out.push_back(ep);
        in_ep = false;
      }
      peak = x;
      peak_idx = last;
      have = true;
      continue;
    }
    double d = absolute ? x - peak : (peak > 0.0 ? x / peak - 1.0 : NaN);
    if (isn(d)) continue;
    if (!in_ep) {
      ep = DDEpisode{d, peak_idx, last, -1, -1};
      in_ep = true;
    } else if (d < ep.depth) {
      ep.depth = d;
      ep.trough = last;
    }
  }
  if (in_ep) out.push_back(ep);
  for (auto& e : out) e.last = last;
  return out;
}
// drawdown fraction series (<= 0); peak starts at init_peak when given
inline std::vector<double> dd_frac(Sp eq, double init_peak = NaN) {
  std::vector<double> o(eq.size(), NaN);
  double peak = init_peak;
  bool have = !isn(init_peak);
  for (std::size_t i = 0; i < eq.size(); ++i) {
    double x = eq[i];
    if (isn(x)) continue;
    if (!have || x > peak) {
      peak = x;
      have = true;
    }
    o[i] = peak > 0.0 ? x / peak - 1.0 : NaN;
  }
  return o;
}
// growth curve of the non-NaN returns starting from 1 (positions dropped)
inline std::vector<double> unit_equity(Sp r) {
  std::vector<double> e;
  double g = 1.0;
  for (double v : r)
    if (!isn(v)) {
      g *= 1.0 + v;
      e.push_back(g);
    }
  return e;
}
inline double min_of(Sp x) {
  double m = NaN;
  for (double v : x)
    if (!isn(v) && (isn(m) || v < m)) m = v;
  return m;
}
inline double dd_max_ret(Sp r) {
  auto e = unit_equity(r);
  if (e.empty()) return NaN;
  return min_of(dd_frac(e, 1.0));
}
inline double ulcer_of(Sp dd) {
  double s = 0.0;
  std::int64_t n = 0;
  for (double d : dd)
    if (!isn(d)) {
      s += d * d;
      ++n;
    }
  return n ? std::sqrt(s / static_cast<double>(n)) : NaN;
}
inline double pain_of(Sp dd) {
  double s = 0.0;
  std::int64_t n = 0;
  for (double d : dd)
    if (!isn(d)) {
      s -= d;
      ++n;
    }
  return n ? s / static_cast<double>(n) : NaN;
}
inline const DDEpisode* worst_episode(const std::vector<DDEpisode>& eps) {
  const DDEpisode* w = nullptr;
  for (auto& e : eps)
    if (!w || e.depth < w->depth) w = &e;
  return w;
}
inline std::vector<std::size_t> episode_order(const std::vector<DDEpisode>& eps) {
  std::vector<std::size_t> idx(eps.size());
  for (std::size_t i = 0; i < idx.size(); ++i) idx[i] = i;
  std::stable_sort(idx.begin(), idx.end(), [&](std::size_t a, std::size_t b) { return eps[a].depth < eps[b].depth; });
  return idx;
}

}  // namespace detail::perf

// ---- drawdown series -----------------------------------------------------------------------------------------

inline std::vector<double> drawdown_series(std::span<const double> equity) { return detail::perf::dd_frac(equity); }
inline std::vector<double> drawdown_from_returns(std::span<const double> returns) {
  std::vector<double> o(returns.size(), NaN);
  double e = 1.0, peak = 1.0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (returns[i] != returns[i]) continue;
    e *= 1.0 + returns[i];
    peak = std::max(peak, e);
    o[i] = e / peak - 1.0;
  }
  return o;
}
inline std::vector<double> drawdown_absolute(std::span<const double> equity) {
  std::vector<double> o(equity.size(), NaN);
  double peak = NaN;
  for (std::size_t i = 0; i < equity.size(); ++i) {
    double x = equity[i];
    if (x != x) continue;
    if (peak != peak || x > peak) peak = x;
    o[i] = x - peak;
  }
  return o;
}
inline std::vector<double> high_water_mark(std::span<const double> equity) {
  std::vector<double> o(equity.size(), NaN);
  double peak = NaN;
  for (std::size_t i = 0; i < equity.size(); ++i) {
    double x = equity[i];
    if (x != x) continue;
    if (peak != peak || x > peak) peak = x;
    o[i] = peak;
  }
  return o;
}
inline std::vector<double> drawdown_duration_series(std::span<const double> equity) {
  std::vector<double> o(equity.size(), NaN);
  double peak = NaN, bars = 0.0;
  for (std::size_t i = 0; i < equity.size(); ++i) {
    double x = equity[i];
    if (x != x) continue;
    if (peak != peak || x >= peak) {
      peak = x;
      bars = 0.0;
    } else {
      bars += 1.0;
    }
    o[i] = bars;
  }
  return o;
}

// ---- drawdown scalars ----------------------------------------------------------------------------------------

inline double max_drawdown(std::span<const double> equity) { return detail::perf::min_of(detail::perf::dd_frac(equity)); }
inline double max_drawdown_returns(std::span<const double> returns) { return detail::perf::dd_max_ret(returns); }
inline double max_drawdown_value(std::span<const double> equity) {
  return detail::perf::min_of(drawdown_absolute(equity));
}
inline double max_drawdown_pnl(std::span<const double> pnl, double start_equity) {
  double e = start_equity, peak = start_equity, worst = 0.0;
  std::int64_t n = 0;
  for (double p : pnl) {
    if (p != p) continue;
    e += p;
    peak = std::max(peak, e);
    worst = std::min(worst, e - peak);
    ++n;
  }
  return n ? worst : NaN;
}
inline std::int64_t max_drawdown_duration(std::span<const double> equity) {
  double m = 0.0;
  for (double d : drawdown_duration_series(equity))
    if (d == d) m = std::max(m, d);
  return static_cast<std::int64_t>(m);
}
inline double time_under_water(std::span<const double> equity) {
  std::int64_t n = 0, k = 0;
  for (double d : detail::perf::dd_frac(equity))
    if (d == d) {
      ++n;
      k += d < 0.0;
    }
  return n ? static_cast<double>(k) / static_cast<double>(n) : NaN;
}
inline std::int64_t drawdown_count(std::span<const double> equity) {
  return static_cast<std::int64_t>(detail::perf::dd_episodes(equity).size());
}
inline double average_drawdown(std::span<const double> equity) {
  if (detail::perf::count(equity) == 0) return NaN;
  auto eps = detail::perf::dd_episodes(equity);
  if (eps.empty()) return 0.0;
  double s = 0.0;
  for (auto& e : eps) s += e.depth;
  return s / static_cast<double>(eps.size());
}
inline double average_underwater_depth(std::span<const double> equity) {
  if (detail::perf::count(equity) == 0) return NaN;
  double s = 0.0;
  std::int64_t k = 0;
  for (double d : detail::perf::dd_frac(equity))
    if (d == d && d < 0.0) {
      s += d;
      ++k;
    }
  return k ? s / static_cast<double>(k) : 0.0;
}
inline double ulcer_index(std::span<const double> equity) { return detail::perf::ulcer_of(detail::perf::dd_frac(equity)); }
inline double ulcer_index_returns(std::span<const double> returns) {
  return detail::perf::ulcer_of(drawdown_from_returns(returns));
}
inline double pain_index(std::span<const double> equity) { return detail::perf::pain_of(detail::perf::dd_frac(equity)); }
inline double pain_index_returns(std::span<const double> returns) {
  return detail::perf::pain_of(drawdown_from_returns(returns));
}
inline double recovery_gain_required(double drawdown) {
  double d = std::fabs(drawdown);
  return (d < 1.0) ? 1.0 / (1.0 - d) - 1.0 : (d == 1.0 ? Inf : NaN);
}
inline double expected_max_drawdown_zero_drift(double sigma, double t) {
  return (sigma >= 0.0 && t >= 0.0) ? sigma * std::sqrt(detail::perf::kPi * t / 2.0) : NaN;
}
inline std::tuple<double, double, double, double, std::int64_t> drawdown_summary(std::span<const double> equity) {
  return {max_drawdown(equity), average_drawdown(equity), ulcer_index(equity), time_under_water(equity),
          max_drawdown_duration(equity)};
}

// ---- drawdown episodes ---------------------------------------------------------------------------------------

// rows sorted by depth: depth, peak_idx, trough_idx, recovery_idx (NaN = not recovered), length_bars
inline Matrix top_drawdowns(std::span<const double> equity, std::int64_t n) {
  auto eps = detail::perf::dd_episodes(equity);
  if (n < 1 || eps.empty()) return Matrix();
  auto ord = detail::perf::episode_order(eps);
  auto rows = std::min<std::size_t>(static_cast<std::size_t>(n), ord.size());
  Matrix m(static_cast<i64>(rows), 5, 0.0);
  for (std::size_t r = 0; r < rows; ++r) {
    const auto& e = eps[ord[r]];
    m(static_cast<i64>(r), 0) = e.depth;
    m(static_cast<i64>(r), 1) = static_cast<double>(e.peak);
    m(static_cast<i64>(r), 2) = static_cast<double>(e.trough);
    m(static_cast<i64>(r), 3) = e.recovery >= 0 ? static_cast<double>(e.recovery) : NaN;
    m(static_cast<i64>(r), 4) = static_cast<double>((e.recovery >= 0 ? e.recovery : e.last) - e.peak);
  }
  return m;
}
inline std::int64_t max_drawdown_peak_index(std::span<const double> equity) {
  auto eps = detail::perf::dd_episodes(equity);
  auto* w = detail::perf::worst_episode(eps);
  return w ? w->peak : -1;
}
inline std::int64_t max_drawdown_trough_index(std::span<const double> equity) {
  auto eps = detail::perf::dd_episodes(equity);
  auto* w = detail::perf::worst_episode(eps);
  return w ? w->trough : -1;
}
inline std::int64_t max_drawdown_recovery_index(std::span<const double> equity) {
  auto eps = detail::perf::dd_episodes(equity);
  auto* w = detail::perf::worst_episode(eps);
  return w ? w->recovery : -1;
}

// ---- drawdown at risk ----------------------------------------------------------------------------------------

inline double drawdown_at_risk(std::span<const double> equity, double confidence) {
  if (!(confidence > 0.0 && confidence < 1.0)) return NaN;
  return detail::perf::quantile(detail::perf::dd_frac(equity), 1.0 - confidence);
}
inline double conditional_drawdown_at_risk(std::span<const double> equity, double confidence) {
  if (!(confidence > 0.0 && confidence < 1.0)) return NaN;
  auto dd = detail::perf::dd_frac(equity);
  double q = detail::perf::quantile(dd, 1.0 - confidence);
  if (q != q) return NaN;
  double s = 0.0;
  std::int64_t k = 0;
  for (double d : dd)
    if (d == d && d <= q) {
      s += d;
      ++k;
    }
  return k ? s / static_cast<double>(k) : NaN;
}

// ---- drawdown-based ratios (take RETURN series; rf annual) ---------------------------------------------------

inline double calmar_ratio(std::span<const double> returns, double periods) {
  double ar = detail::perf::ann_return(returns, periods), dd = detail::perf::dd_max_ret(returns);
  return detail::perf::safe_div(ar, std::fabs(dd));
}
inline double calmar_ratio_last(std::span<const double> returns, std::int64_t window, double periods) {
  auto c = detail::perf::clean(returns);
  if (window < 1 || c.empty()) return NaN;
  std::size_t w = std::min<std::size_t>(static_cast<std::size_t>(window), c.size());
  return calmar_ratio(std::span<const double>(c).subspan(c.size() - w), periods);
}
inline double pain_ratio(std::span<const double> returns, double rf, double periods) {
  double ar = detail::perf::ann_return(returns, periods);
  return detail::perf::safe_div(ar - rf, pain_index_returns(returns));
}
inline double martin_ratio(std::span<const double> returns, double rf, double periods) {
  double ar = detail::perf::ann_return(returns, periods);
  return detail::perf::safe_div(ar - rf, ulcer_index_returns(returns));
}
inline double sterling_ratio(std::span<const double> returns, double rf, double periods, std::int64_t n, double add_on) {
  using namespace detail::perf;
  double ar = ann_return(returns, periods);
  auto e = unit_equity(returns);
  if (e.empty() || n < 1) return NaN;
  auto eps = dd_episodes(e, false, 1.0);
  auto ord = episode_order(eps);
  std::size_t k = std::min<std::size_t>(static_cast<std::size_t>(n), ord.size());
  double s = 0.0;
  for (std::size_t i = 0; i < k; ++i) s += eps[ord[i]].depth;
  double avg = k ? s / static_cast<double>(k) : 0.0;
  return safe_div(ar - rf, std::fabs(avg) + add_on);
}
inline double burke_ratio(std::span<const double> returns, double rf, double periods) {
  using namespace detail::perf;
  double ar = ann_return(returns, periods);
  auto e = unit_equity(returns);
  if (e.empty()) return NaN;
  auto eps = dd_episodes(e, false, 1.0);
  double s = 0.0;
  for (auto& ep : eps) s += ep.depth * ep.depth;
  return safe_div(ar - rf, std::sqrt(s / static_cast<double>(e.size())));
}
inline double recovery_factor(std::span<const double> pnl) {
  double dd = max_drawdown_pnl(pnl, 0.0);
  if (dd != dd) return NaN;
  return detail::perf::safe_div(detail::perf::sum(pnl), std::fabs(dd));
}
inline double recovery_factor_returns(std::span<const double> returns) {
  return detail::perf::safe_div(total_return(returns), std::fabs(detail::perf::dd_max_ret(returns)));
}

}  // namespace scrub::math
