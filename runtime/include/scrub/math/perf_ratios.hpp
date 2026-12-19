// Scrub math: risk-adjusted performance ratios, trade-quality ratios, Kelly / optimal-f sizing maths and risk of ruin
// (performance/ratios). Return-series functions take PER-PERIOD returns; `rf` and `mar` are ANNUAL rates divided by
// `periods`; `threshold` arguments are per-period. Division by zero gives +-Inf (NaN for 0/0). NaN inputs are skipped.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

#include "perf_drawdown.hpp"
#include "perf_returns.hpp"

namespace scrub::math {
namespace detail::perf {

inline double sharpe_pp(Sp r, double rf_period) {  // per-period Sharpe
  double sd = stdev(r, 1);
  return safe_div(mean(r) - rf_period, sd);
}
inline double autocorr(const std::vector<double>& x, std::size_t k) {
  std::size_t n = x.size();
  if (k >= n) return NaN;
  double m = mean(x), num = 0.0, den = 0.0;
  for (std::size_t i = 0; i < n; ++i) den += (x[i] - m) * (x[i] - m);
  for (std::size_t i = k; i < n; ++i) num += (x[i] - m) * (x[i - k] - m);
  return den > 0.0 ? num / den : NaN;
}
// OLS y = a + b x on pairwise-complete data; returns {a, b, residual sd (n-2), n}
struct Ols {
  double a = NaN, b = NaN, se = NaN;
  std::int64_t n = 0;
};
inline Ols ols(Sp x, Sp y) {
  std::vector<double> xs, ys;
  Ols o;
  if (!pairs(x, y, xs, ys) || xs.size() < 3) return o;
  double mx = mean(xs), my = mean(ys), sxx = 0.0, sxy = 0.0;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    sxx += (xs[i] - mx) * (xs[i] - mx);
    sxy += (xs[i] - mx) * (ys[i] - my);
  }
  if (sxx <= 0.0) return o;
  o.b = sxy / sxx;
  o.a = my - o.b * mx;
  double ss = 0.0;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    double e = ys[i] - o.a - o.b * xs[i];
    ss += e * e;
  }
  o.n = static_cast<std::int64_t>(xs.size());
  o.se = std::sqrt(ss / static_cast<double>(o.n - 2));
  return o;
}
inline double beta_of(Sp r, Sp b) {
  double v = covariance(b, b);
  return safe_div(covariance(r, b), v);
}
inline double lpm(Sp r, double order, double tau) {  // mean of max(tau - r, 0)^order over all valid obs
  double s = 0.0;
  std::int64_t n = 0;
  for (double v : r)
    if (!isn(v)) {
      double d = tau - v;
      s += d > 0.0 ? std::pow(d, order) : 0.0;
      ++n;
    }
  return n ? s / static_cast<double>(n) : NaN;
}
inline double upm(Sp r, double order, double tau) {
  double s = 0.0;
  std::int64_t n = 0;
  for (double v : r)
    if (!isn(v)) {
      double d = v - tau;
      s += d > 0.0 ? std::pow(d, order) : 0.0;
      ++n;
    }
  return n ? s / static_cast<double>(n) : NaN;
}
inline double tail_mean_lower(Sp r, double q) {  // mean of observations <= q-quantile
  double thr = quantile(r, q);
  if (isn(thr)) return NaN;
  double s = 0.0;
  std::int64_t k = 0;
  for (double v : r)
    if (!isn(v) && v <= thr) {
      s += v;
      ++k;
    }
  return k ? s / static_cast<double>(k) : NaN;
}
inline double tail_mean_upper(Sp r, double q) {  // mean of observations >= q-quantile
  double thr = quantile(r, q);
  if (isn(thr)) return NaN;
  double s = 0.0;
  std::int64_t k = 0;
  for (double v : r)
    if (!isn(v) && v >= thr) {
      s += v;
      ++k;
    }
  return k ? s / static_cast<double>(k) : NaN;
}
inline double psr(double sr, double n, double skew, double kurt, double bench) {
  if (!(n > 1.0)) return NaN;
  double rad = 1.0 - skew * sr + (kurt - 1.0) / 4.0 * sr * sr;
  if (!(rad > 0.0)) return NaN;
  return norm_cdf((sr - bench) * std::sqrt(n - 1.0) / std::sqrt(rad));
}
// maximiser of a concave function from its decreasing derivative gd: bisection for gd(f) = 0 on [lo, hi]
template <class GD>
inline double argmax_by_derivative(GD gd, double lo, double hi) {
  if (gd(lo) <= 0.0) return lo;
  if (gd(hi) >= 0.0) return hi;
  for (int i = 0; i < 200; ++i) {
    double mid = 0.5 * (lo + hi);
    if (gd(mid) > 0.0)
      lo = mid;
    else
      hi = mid;
  }
  return 0.5 * (lo + hi);
}

}  // namespace detail::perf

// ---- Sharpe family -------------------------------------------------------------------------------------------

inline double sharpe_ratio(std::span<const double> returns, double rf, double periods) {
  if (!(periods > 0.0)) return NaN;
  return detail::perf::sharpe_pp(returns, rf / periods) * std::sqrt(periods);
}
inline double sharpe_ratio_raw(std::span<const double> returns, double rf_per_period_rate) {
  return detail::perf::sharpe_pp(returns, rf_per_period_rate);
}
inline double sharpe_from_stats(double mean, double sd, double rf, double periods) {
  if (!(periods > 0.0)) return NaN;
  return detail::perf::safe_div(mean - rf / periods, sd) * std::sqrt(periods);
}
inline double adjusted_sharpe_ratio(std::span<const double> returns, double rf, double periods) {
  using namespace detail::perf;
  double sr = sharpe_pp(returns, rf / periods), s = skewness(returns), k = kurtosis(returns) - 3.0;
  if (isn(sr) || isn(s) || isn(k)) return NaN;
  return sr * (1.0 + s / 6.0 * sr - k / 24.0 * sr * sr) * std::sqrt(periods);
}
inline double lo_annualized_sharpe(std::span<const double> returns, double rf, double periods) {
  using namespace detail::perf;
  auto c = clean(returns);
  if (c.size() < 3 || !(periods >= 1.0)) return NaN;
  double sr = sharpe_pp(c, rf / periods);
  auto q = static_cast<std::size_t>(std::llround(periods));
  std::size_t kmax = std::min(q > 0 ? q - 1 : 0, c.size() - 1);
  double acc = 0.0;
  for (std::size_t k = 1; k <= kmax; ++k) {
    double rho = autocorr(c, k);
    if (isn(rho)) return NaN;
    acc += static_cast<double>(q - k) * rho;
  }
  double rad = static_cast<double>(q) + 2.0 * acc;
  if (!(rad > 0.0)) return NaN;
  return sr * static_cast<double>(q) / std::sqrt(rad);
}
inline double sharpe_standard_error(double sharpe, double n, double skew, double kurt) {
  if (!(n > 1.0)) return NaN;
  double rad = 1.0 - skew * sharpe + (kurt - 1.0) / 4.0 * sharpe * sharpe;
  return rad > 0.0 ? std::sqrt(rad / (n - 1.0)) : NaN;
}
inline std::tuple<double, double> sharpe_confidence_interval(double sharpe, double n, double skew, double kurt,
                                                             double confidence) {
  double se = sharpe_standard_error(sharpe, n, skew, kurt);
  if (!(confidence > 0.0 && confidence < 1.0) || se != se) return {NaN, NaN};
  double z = detail::perf::norm_ppf(0.5 + confidence / 2.0);
  return {sharpe - z * se, sharpe + z * se};
}
inline double probabilistic_sharpe_ratio_stats(double sharpe, double n, double skew, double kurt, double benchmark_sharpe) {
  return detail::perf::psr(sharpe, n, skew, kurt, benchmark_sharpe);
}
inline double probabilistic_sharpe_ratio(std::span<const double> returns, double benchmark_sharpe) {
  using namespace detail::perf;
  double n = static_cast<double>(count(returns));
  return psr(sharpe_pp(returns, 0.0), n, skewness(returns), kurtosis(returns), benchmark_sharpe);
}
inline double expected_max_sharpe(double n_trials, double sharpe_variance) {
  using namespace detail::perf;
  if (!(sharpe_variance >= 0.0) || !(n_trials >= 1.0)) return NaN;
  if (n_trials < 2.0) return 0.0;
  double e = std::exp(1.0);
  return std::sqrt(sharpe_variance) *
         ((1.0 - kEulerGamma) * norm_ppf(1.0 - 1.0 / n_trials) + kEulerGamma * norm_ppf(1.0 - 1.0 / (n_trials * e)));
}
inline double deflated_sharpe_ratio_stats(double sharpe, double n, double skew, double kurt, double n_trials,
                                          double sharpe_variance) {
  return detail::perf::psr(sharpe, n, skew, kurt, expected_max_sharpe(n_trials, sharpe_variance));
}
inline double deflated_sharpe_ratio(std::span<const double> returns, double n_trials, double sharpe_variance) {
  using namespace detail::perf;
  double n = static_cast<double>(count(returns));
  return psr(sharpe_pp(returns, 0.0), n, skewness(returns), kurtosis(returns), expected_max_sharpe(n_trials, sharpe_variance));
}
inline double min_track_record_length(double sharpe, double benchmark_sharpe, double skew, double kurt, double confidence) {
  using namespace detail::perf;
  if (!(confidence > 0.0 && confidence < 1.0)) return NaN;
  double rad = 1.0 - skew * sharpe + (kurt - 1.0) / 4.0 * sharpe * sharpe;
  if (!(rad > 0.0)) return NaN;
  double d = sharpe - benchmark_sharpe;
  if (!(d > 0.0)) return Inf;
  double z = norm_ppf(confidence);
  return 1.0 + rad * (z / d) * (z / d);
}
inline double min_track_record_length_returns(std::span<const double> returns, double benchmark_sharpe, double confidence) {
  using namespace detail::perf;
  return min_track_record_length(sharpe_pp(returns, 0.0), benchmark_sharpe, skewness(returns), kurtosis(returns), confidence);
}
inline double jobson_korkie_zscore(std::span<const double> returns_a, std::span<const double> returns_b) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns_a, returns_b, a, b) || a.size() < 3) return NaN;
  double s1 = sharpe_pp(a, 0.0), s2 = sharpe_pp(b, 0.0);
  double rho = covariance(a, b) / (stdev(a) * stdev(b));
  double n = static_cast<double>(a.size());
  double theta = (2.0 * (1.0 - rho) + 0.5 * (s1 * s1 + s2 * s2 - 2.0 * s1 * s2 * rho * rho)) / n;
  return theta > 0.0 ? (s1 - s2) / std::sqrt(theta) : NaN;
}

// ---- downside / benchmark ratios -----------------------------------------------------------------------------

inline double sortino_ratio(std::span<const double> returns, double mar, double periods) {
  using namespace detail::perf;
  if (!(periods > 0.0)) return NaN;
  double tau = mar / periods;
  double dd = std::sqrt(lpm(returns, 2.0, tau));
  return safe_div(mean(returns) - tau, dd) * std::sqrt(periods);
}
inline double omega_ratio(std::span<const double> returns, double threshold) {
  using namespace detail::perf;
  double up = 0.0, dn = 0.0;
  std::int64_t n = 0;
  for (double r : returns)
    if (!isn(r)) {
      up += std::max(r - threshold, 0.0);
      dn += std::max(threshold - r, 0.0);
      ++n;
    }
  return n ? safe_div(up, dn) : NaN;
}
inline double upside_potential_ratio(std::span<const double> returns, double threshold) {
  using namespace detail::perf;
  return safe_div(upm(returns, 1.0, threshold), std::sqrt(lpm(returns, 2.0, threshold)));
}
inline double kappa_ratio(std::span<const double> returns, double order, double threshold) {
  using namespace detail::perf;
  if (!(order > 0.0)) return NaN;
  double l = lpm(returns, order, threshold);
  return safe_div(mean(returns) - threshold, std::pow(l, 1.0 / order));
}
inline double treynor_ratio(std::span<const double> returns, std::span<const double> benchmark, double rf, double periods) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns, benchmark, a, b) || a.size() < 3) return NaN;
  return safe_div((mean(a) - rf / periods) * periods, beta_of(a, b));
}
inline double information_ratio(std::span<const double> returns, std::span<const double> benchmark, double periods) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns, benchmark, a, b) || a.size() < 3) return NaN;
  std::vector<double> d(a.size());
  for (std::size_t i = 0; i < a.size(); ++i) d[i] = a[i] - b[i];
  return safe_div(mean(d), stdev(d)) * std::sqrt(periods);
}
inline double m2_ratio(std::span<const double> returns, std::span<const double> benchmark, double rf, double periods) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns, benchmark, a, b) || a.size() < 3) return NaN;
  double sr = safe_div(mean(a) - rf / periods, stdev(a)) * std::sqrt(periods);
  return sr * stdev(b) * std::sqrt(periods) + rf;
}
inline double jensen_alpha(std::span<const double> returns, std::span<const double> benchmark, double rf, double periods) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns, benchmark, a, b) || a.size() < 3) return NaN;
  double rp = rf / periods, beta = beta_of(a, b);
  return ((mean(a) - rp) - beta * (mean(b) - rp)) * periods;
}
inline double appraisal_ratio(std::span<const double> returns, std::span<const double> benchmark, double rf, double periods) {
  using namespace detail::perf;
  std::vector<double> a, b;
  if (!pairs(returns, benchmark, a, b) || a.size() < 4) return NaN;
  double rp = rf / periods;
  std::vector<double> ex(a.size()), bx(b.size());
  for (std::size_t i = 0; i < a.size(); ++i) {
    ex[i] = a[i] - rp;
    bx[i] = b[i] - rp;
  }
  Ols o = ols(bx, ex);
  return safe_div(o.a * periods, o.se * std::sqrt(periods));
}

// ---- gain/loss quality ratios --------------------------------------------------------------------------------

inline double gain_to_pain_ratio(std::span<const double> returns) {
  using namespace detail::perf;
  if (count(returns) == 0) return NaN;
  return safe_div(sum(returns), std::fabs(losses_sum(returns)));
}
inline double profit_factor(std::span<const double> pnl) {
  using namespace detail::perf;
  if (count(pnl) == 0) return NaN;
  return safe_div(wins_sum(pnl), std::fabs(losses_sum(pnl)));
}
inline double payoff_ratio(std::span<const double> pnl) {
  using namespace detail::perf;
  return safe_div(avg_win(pnl), std::fabs(avg_loss(pnl)));
}
inline double expectancy(std::span<const double> pnl) { return detail::perf::mean(pnl); }
inline double expectancy_ratio(std::span<const double> pnl) {
  using namespace detail::perf;
  double l = avg_loss(pnl);
  if (isn(l)) return mean(pnl) > 0.0 ? Inf : NaN;
  return safe_div(mean(pnl), std::fabs(l));
}
inline double expectancy_from_rates(double win_rate, double avg_win_amount, double avg_loss_amount) {
  if (!(win_rate >= 0.0 && win_rate <= 1.0)) return NaN;
  return win_rate * avg_win_amount - (1.0 - win_rate) * std::fabs(avg_loss_amount);
}
inline double tail_ratio(std::span<const double> returns, double confidence) {
  using namespace detail::perf;
  if (!(confidence > 0.5 && confidence < 1.0)) return NaN;
  return safe_div(std::fabs(quantile(returns, confidence)), std::fabs(quantile(returns, 1.0 - confidence)));
}
inline double common_sense_ratio(std::span<const double> returns) { return profit_factor(returns) * tail_ratio(returns, 0.95); }
inline double rachev_ratio(std::span<const double> returns, double alpha, double beta) {
  using namespace detail::perf;
  if (!(alpha > 0.0 && alpha < 1.0 && beta > 0.0 && beta < 1.0)) return NaN;
  return safe_div(tail_mean_upper(returns, 1.0 - beta), -tail_mean_lower(returns, alpha));
}
inline double starr_ratio(std::span<const double> returns, double rf, double periods, double confidence) {
  using namespace detail::perf;
  return safe_div(mean(returns) - rf / periods, hist_cvar(returns, confidence));
}
inline double serenity_ratio(std::span<const double> returns, double rf, double periods, double confidence) {
  using namespace detail::perf;
  double ar = ann_return(returns, periods) - rf;
  double ui = ulcer_index_returns(returns);
  double pitfall = hist_cvar(returns, confidence) / stdev(returns);
  return safe_div(ar, ui * pitfall);
}
inline double return_tstat(std::span<const double> returns) {
  using namespace detail::perf;
  double n = static_cast<double>(count(returns));
  return safe_div(mean(returns), stdev(returns) / std::sqrt(n));
}
inline double k_ratio(std::span<const double> returns, std::int64_t version) {
  using namespace detail::perf;
  if (version != 1996 && version != 2003) return NaN;
  std::vector<double> y, t;
  double s = 0.0;
  for (double r : returns) {
    if (isn(r) || r <= -1.0) continue;
    s += std::log1p(r);
    y.push_back(s);
    t.push_back(static_cast<double>(y.size()));
  }
  Ols o = ols(t, y);
  if (isn(o.b)) return NaN;
  double sxx = 0.0, mt = mean(t);
  for (double v : t) sxx += (v - mt) * (v - mt);
  double se_b = o.se / std::sqrt(sxx);
  double k = safe_div(o.b, se_b);
  return version == 2003 ? k / std::sqrt(static_cast<double>(o.n)) : k;
}

// ---- trade-sequence quality ----------------------------------------------------------------------------------

inline double sqn(std::span<const double> pnl) {
  using namespace detail::perf;
  double n = static_cast<double>(count(pnl));
  return safe_div(mean(pnl), stdev(pnl)) * std::sqrt(n);
}
inline double sqn_capped(std::span<const double> pnl, double cap) {
  using namespace detail::perf;
  double n = static_cast<double>(count(pnl));
  return safe_div(mean(pnl), stdev(pnl)) * std::sqrt(std::min(n, cap));
}
inline double runs_test_zscore(std::span<const double> pnl) {
  double n1 = 0, n2 = 0, runs = 0;
  int last = 0;
  for (double v : pnl) {
    if (v != v || v == 0.0) continue;
    int s = v > 0.0 ? 1 : -1;
    (s > 0 ? n1 : n2) += 1.0;
    if (s != last) runs += 1.0;
    last = s;
  }
  double n = n1 + n2;
  if (n1 < 1.0 || n2 < 1.0 || n < 3.0) return NaN;
  double mu = 2.0 * n1 * n2 / n + 1.0;
  double var = (mu - 1.0) * (mu - 2.0) / (n - 1.0);
  return var > 0.0 ? (runs - mu) / std::sqrt(var) : NaN;
}
inline double runs_test_pvalue(std::span<const double> pnl) {
  double z = runs_test_zscore(pnl);
  return z == z ? 2.0 * (1.0 - detail::perf::norm_cdf(std::fabs(z))) : NaN;
}

// ---- Kelly and optimal f -------------------------------------------------------------------------------------

inline double kelly_fraction(double win_rate, double payoff) {
  if (!(win_rate >= 0.0 && win_rate <= 1.0) || !(payoff > 0.0)) return NaN;
  return win_rate - (1.0 - win_rate) / payoff;
}
inline double kelly_fraction_from_pnl(std::span<const double> pnl) {
  using namespace detail::perf;
  std::int64_t w = 0, l = 0;
  for (double v : pnl) {
    if (isn(v)) continue;
    w += v > 0.0;
    l += v < 0.0;
  }
  if (w + l == 0) return NaN;
  double p = static_cast<double>(w) / static_cast<double>(w + l);
  if (l == 0) return p;
  if (w == 0) return NaN;
  return kelly_fraction(p, avg_win(pnl) / std::fabs(avg_loss(pnl)));
}
inline double kelly_gaussian(double mean, double variance) { return variance > 0.0 ? mean / variance : NaN; }
inline double kelly_from_returns(std::span<const double> returns, double rf_per_period_rate) {
  using namespace detail::perf;
  return kelly_gaussian(mean(returns) - rf_per_period_rate, variance(returns));
}
inline double kelly_optimal_leverage(std::span<const double> returns) {
  using namespace detail::perf;
  auto c = clean(returns);
  if (c.size() < 2) return NaN;
  double mn = *std::min_element(c.begin(), c.end());
  if (mean(c) <= 0.0) return 0.0;
  if (mn >= 0.0) return Inf;
  double hi = -1.0 / mn * (1.0 - 1e-12);
  auto gd = [&](double f) {
    double s = 0.0;
    for (double r : c) s += r / (1.0 + f * r);
    return s;
  };
  return argmax_by_derivative(gd, 0.0, hi);
}
inline double fractional_kelly(double kelly, double fraction) { return kelly * fraction; }
inline double kelly_growth_rate(double win_rate, double payoff, double fraction) {
  if (!(win_rate >= 0.0 && win_rate <= 1.0) || !(payoff > 0.0) || !(fraction >= 0.0 && fraction < 1.0)) return NaN;
  return win_rate * std::log1p(payoff * fraction) + (1.0 - win_rate) * std::log1p(-fraction);
}
inline double optimal_f(std::span<const double> pnl) {
  using namespace detail::perf;
  auto c = clean(pnl);
  if (c.empty()) return NaN;
  double worst = *std::min_element(c.begin(), c.end());
  if (!(worst < 0.0)) return NaN;
  if (mean(c) <= 0.0) return 0.0;
  double w = -worst;
  auto gd = [&](double f) {
    double s = 0.0;
    for (double v : c) s += (v / w) / (1.0 + f * v / w);
    return s;
  };
  return argmax_by_derivative(gd, 0.0, 1.0 - 1e-12);
}
inline double terminal_wealth_relative(std::span<const double> pnl, double f) {
  using namespace detail::perf;
  auto c = clean(pnl);
  if (c.empty() || !(f >= 0.0 && f <= 1.0)) return NaN;
  double worst = *std::min_element(c.begin(), c.end());
  if (!(worst < 0.0)) return NaN;
  double g = 1.0;
  for (double v : c) g *= 1.0 + f * v / (-worst);
  return g;
}

// ---- risk of ruin --------------------------------------------------------------------------------------------

inline double risk_of_ruin_classic(double win_rate, double units) {
  if (!(win_rate >= 0.0 && win_rate <= 1.0) || !(units >= 0.0)) return NaN;
  if (win_rate <= 0.5) return 1.0;
  double edge = 2.0 * win_rate - 1.0;
  return std::pow((1.0 - edge) / (1.0 + edge), units);
}
// win `payoff` units with probability p, lose 1 unit otherwise; ruin = losing `units` below the start
inline double risk_of_ruin(double win_rate, double payoff, double units) {
  if (!(win_rate >= 0.0 && win_rate <= 1.0) || !(payoff > 0.0) || !(units >= 0.0)) return NaN;
  double p = win_rate, q = 1.0 - win_rate;
  if (p * payoff <= q) return 1.0;
  if (q == 0.0) return 0.0;
  // adjustment coefficient R > 0: p e^{-R b} + q e^{R} = 1, written with expm1 for accuracy near R = 0
  auto h = [&](double R) { return p * std::expm1(-R * payoff) + q * std::expm1(R); };
  double lo = 1e-9, hi = 1.0;
  if (h(lo) >= 0.0) return 1.0;  // edge too thin to resolve
  while (h(hi) < 0.0 && hi < 1e6) hi *= 2.0;
  for (int i = 0; i < 200; ++i) {
    double mid = 0.5 * (lo + hi);
    if (h(mid) < 0.0)
      lo = mid;
    else
      hi = mid;
  }
  return std::exp(-0.5 * (lo + hi) * units);
}
inline double risk_of_ruin_brownian(double mean, double sd, double loss_limit) {
  if (!(sd > 0.0) || !(loss_limit >= 0.0)) return NaN;
  if (mean <= 0.0) return 1.0;
  return std::exp(-2.0 * mean * loss_limit / (sd * sd));
}
inline double risk_of_ruin_returns(std::span<const double> returns, double ruin_level) {
  using namespace detail::perf;
  if (!(ruin_level > 0.0 && ruin_level < 1.0)) return NaN;
  std::vector<double> lg;
  for (double r : returns) {
    if (isn(r)) continue;
    if (r <= -1.0) return NaN;
    lg.push_back(std::log1p(r));
  }
  if (lg.size() < 2) return NaN;
  double mu = mean(lg), s2 = variance(lg);
  if (mu <= 0.0) return 1.0;
  if (!(s2 > 0.0)) return 0.0;
  return std::min(1.0, std::exp(-2.0 * mu * (-std::log1p(-ruin_level)) / s2));
}
inline double risk_of_ruin_fixed_fraction(double win_rate, double payoff, double risk_fraction, double ruin_level) {
  if (!(risk_fraction > 0.0) || !(ruin_level > 0.0)) return NaN;
  return risk_of_ruin(win_rate, payoff, ruin_level / risk_fraction);
}

}  // namespace scrub::math
