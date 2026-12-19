// Scrub math: returns, equity curves and annualization helpers (performance/returns).
// Also hosts the shared private helpers (scrub::math::detail::perf) used by the other performance, risk and
// volatility headers: NaN-skipping moments, quantiles, normal/chi-square functions.
// Conventions: series outputs have the same length as the input and keep positions (NaN where undefined);
// aggregates skip NaN; invalid input returns NaN or an empty vector. `rf` arguments are ANNUAL rates.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

inline constexpr double trading_days_per_year = 252.0;
inline constexpr double calendar_days_per_year = 365.0;
inline constexpr double weeks_per_year = 52.0;
inline constexpr double months_per_year = 12.0;
inline constexpr double funding_intervals_per_year_8h = 1095.0;
inline constexpr double globex_minutes_per_day = 1380.0;
inline constexpr double us_equity_minutes_per_day = 390.0;

namespace detail::perf {

using Sp = std::span<const double>;
inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kSqrt2 = 1.41421356237309504880;
inline constexpr double kSqrt2Pi = 2.50662827463100050242;
inline constexpr double kEulerGamma = 0.57721566490153286061;

inline bool isn(double x) { return x != x; }

inline std::vector<double> clean(Sp x) {
  std::vector<double> o;
  o.reserve(x.size());
  for (double v : x)
    if (!isn(v)) o.push_back(v);
  return o;
}
inline double sum(Sp x) {
  double s = 0.0;
  for (double v : x)
    if (!isn(v)) s += v;
  return s;
}
inline std::int64_t count(Sp x) {
  std::int64_t n = 0;
  for (double v : x) n += !isn(v);
  return n;
}
inline double mean(Sp x) {
  std::int64_t n = count(x);
  return n ? sum(x) / static_cast<double>(n) : NaN;
}
// two-pass variance, NaN-skipping; NaN when n <= ddof
inline double variance(Sp x, int ddof = 1) {
  std::int64_t n = count(x);
  if (n <= ddof) return NaN;
  double m = mean(x), s = 0.0;
  for (double v : x)
    if (!isn(v)) s += (v - m) * (v - m);
  return s / static_cast<double>(n - ddof);
}
inline double stdev(Sp x, int ddof = 1) { return std::sqrt(variance(x, ddof)); }
// a / b with +-Inf when b == 0 and a != 0, NaN for 0/0
inline double safe_div(double a, double b) {
  if (isn(a) || isn(b)) return NaN;
  if (b == 0.0) return a > 0 ? Inf : (a < 0 ? -Inf : NaN);
  return a / b;
}
// numpy-style linear interpolation quantile over an already sorted vector
inline double quantile_sorted(const std::vector<double>& s, double q) {
  if (s.empty() || isn(q) || q < 0.0 || q > 1.0) return NaN;
  double pos = q * static_cast<double>(s.size() - 1);
  auto lo = static_cast<std::size_t>(std::floor(pos));
  auto hi = static_cast<std::size_t>(std::ceil(pos));
  double f = pos - static_cast<double>(lo);
  return s[lo] + (s[hi] - s[lo]) * f;
}
inline double quantile(Sp x, double q) {
  auto c = clean(x);
  std::sort(c.begin(), c.end());
  return quantile_sorted(c, q);
}
// pairwise-complete observations; false on size mismatch
inline bool pairs(Sp a, Sp b, std::vector<double>& oa, std::vector<double>& ob) {
  if (a.size() != b.size()) return false;
  oa.clear();
  ob.clear();
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!isn(a[i]) && !isn(b[i])) {
      oa.push_back(a[i]);
      ob.push_back(b[i]);
    }
  return true;
}
inline double covariance(Sp a, Sp b, int ddof = 1) {
  std::vector<double> x, y;
  if (!pairs(a, b, x, y) || static_cast<int>(x.size()) <= ddof) return NaN;
  double mx = mean(x), my = mean(y), s = 0.0;
  for (std::size_t i = 0; i < x.size(); ++i) s += (x[i] - mx) * (y[i] - my);
  return s / static_cast<double>(static_cast<int>(x.size()) - ddof);
}
// biased (population-moment) skewness and non-excess kurtosis, as scipy's defaults
inline double skewness(Sp x) {
  auto c = clean(x);
  if (c.size() < 3) return NaN;
  double m = mean(c), m2 = 0.0, m3 = 0.0;
  for (double v : c) {
    double d = v - m;
    m2 += d * d;
    m3 += d * d * d;
  }
  double n = static_cast<double>(c.size());
  m2 /= n;
  m3 /= n;
  return m2 > 0 ? m3 / std::pow(m2, 1.5) : NaN;
}
inline double kurtosis(Sp x) {
  auto c = clean(x);
  if (c.size() < 4) return NaN;
  double m = mean(c), m2 = 0.0, m4 = 0.0;
  for (double v : c) {
    double d = v - m, d2 = d * d;
    m2 += d2;
    m4 += d2 * d2;
  }
  double n = static_cast<double>(c.size());
  m2 /= n;
  m4 /= n;
  return m2 > 0 ? m4 / (m2 * m2) : NaN;
}

inline double norm_pdf(double x) { return std::exp(-0.5 * x * x) / kSqrt2Pi; }
inline double norm_cdf(double x) { return 0.5 * std::erfc(-x / kSqrt2); }
// Acklam's rational approximation refined by one Halley step (relative error ~1e-15)
inline double norm_ppf(double p) {
  if (isn(p) || p < 0.0 || p > 1.0) return NaN;
  if (p == 0.0) return -Inf;
  if (p == 1.0) return Inf;
  static const double a[] = {-3.969683028665376e+01, 2.209460984245205e+02, -2.759285104469687e+02,
                             1.383577518672690e+02,  -3.066479806614716e+01, 2.506628277459239e+00};
  static const double b[] = {-5.447609879822406e+01, 1.615858368580409e+02, -1.556989798598866e+02,
                             6.680131188771972e+01,  -1.328068155288572e+01};
  static const double c[] = {-7.784894002430293e-03, -3.223964580411365e-01, -2.400758277161838e+00,
                             -2.549732539343734e+00, 4.374664141464968e+00,  2.938163982698783e+00};
  static const double d[] = {7.784695709041462e-03, 3.224671290700398e-01, 2.445134137142996e+00,
                             3.754408661907416e+00};
  double x;
  if (p < 0.02425) {
    double q = std::sqrt(-2.0 * std::log(p));
    x = (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
        ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
  } else if (p > 1.0 - 0.02425) {
    double q = std::sqrt(-2.0 * std::log(1.0 - p));
    x = -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) /
        ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1.0);
  } else {
    double q = p - 0.5, r = q * q;
    x = (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q /
        (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1.0);
  }
  double e = norm_cdf(x) - p;
  double u = e * kSqrt2Pi * std::exp(0.5 * x * x);
  return x - u / (1.0 + 0.5 * x * u);
}

// Regularized lower/upper incomplete gamma (Numerical Recipes series / continued fraction)
inline double gamma_p_series(double a, double x) {
  double ap = a, del = 1.0 / a, s = del;
  for (int i = 0; i < 1000; ++i) {
    ap += 1.0;
    del *= x / ap;
    s += del;
    if (std::fabs(del) < std::fabs(s) * 1e-16) break;
  }
  return s * std::exp(-x + a * std::log(x) - std::lgamma(a));
}
inline double gamma_q_cf(double a, double x) {
  const double tiny = 1e-300;
  double b = x + 1.0 - a, c = 1.0 / tiny, d = 1.0 / b, h = d;
  for (int i = 1; i < 1000; ++i) {
    double an = -i * (i - a);
    b += 2.0;
    d = an * d + b;
    if (std::fabs(d) < tiny) d = tiny;
    c = b + an / c;
    if (std::fabs(c) < tiny) c = tiny;
    d = 1.0 / d;
    double del = d * c;
    h *= del;
    if (std::fabs(del - 1.0) < 1e-16) break;
  }
  return std::exp(-x + a * std::log(x) - std::lgamma(a)) * h;
}
inline double gamma_q(double a, double x) {
  if (isn(a) || isn(x) || a <= 0.0 || x < 0.0) return NaN;
  if (x == 0.0) return 1.0;
  return x < a + 1.0 ? 1.0 - gamma_p_series(a, x) : gamma_q_cf(a, x);
}
// chi-square survival function P(X > x) with k degrees of freedom
inline double chi2_sf(double x, double k) { return gamma_q(0.5 * k, 0.5 * x); }
// binomial P(X <= k) by summing the pmf in log space
inline double binom_cdf(std::int64_t k, std::int64_t n, double p) {
  if (n < 0 || p < 0.0 || p > 1.0 || isn(p)) return NaN;
  if (k < 0) return 0.0;
  if (k >= n) return 1.0;
  if (p == 0.0) return 1.0;
  if (p == 1.0) return 0.0;
  double lp = std::log(p), lq = std::log1p(-p), s = 0.0, ln = std::lgamma(static_cast<double>(n) + 1.0);
  for (std::int64_t i = 0; i <= k; ++i)
    s += std::exp(ln - std::lgamma(static_cast<double>(i) + 1.0) - std::lgamma(static_cast<double>(n - i) + 1.0) +
                  static_cast<double>(i) * lp + static_cast<double>(n - i) * lq);
  return std::min(1.0, s);
}

inline double wins_sum(Sp p) {
  double s = 0.0;
  for (double v : p)
    if (!isn(v) && v > 0.0) s += v;
  return s;
}
inline double losses_sum(Sp p) {  // negative number
  double s = 0.0;
  for (double v : p)
    if (!isn(v) && v < 0.0) s += v;
  return s;
}
inline double avg_win(Sp p) {
  double s = 0.0;
  std::int64_t k = 0;
  for (double v : p)
    if (!isn(v) && v > 0.0) {
      s += v;
      ++k;
    }
  return k ? s / static_cast<double>(k) : NaN;
}
inline double avg_loss(Sp p) {  // negative
  double s = 0.0;
  std::int64_t k = 0;
  for (double v : p)
    if (!isn(v) && v < 0.0) {
      s += v;
      ++k;
    }
  return k ? s / static_cast<double>(k) : NaN;
}
// compounded total growth factor prod(1+r) over non-NaN entries
inline double growth_factor(Sp r) {
  double g = 1.0;
  for (double v : r)
    if (!isn(v)) g *= 1.0 + v;
  return g;
}
// annualized compounded return; periods per year given
inline double ann_return(Sp r, double periods) {
  std::int64_t n = count(r);
  if (n == 0 || !(periods > 0.0)) return NaN;
  double g = growth_factor(r);
  if (g < 0.0) return NaN;
  if (g == 0.0) return -1.0;
  return std::pow(g, periods / static_cast<double>(n)) - 1.0;
}
inline double rf_p(double rf, double periods) { return rf / periods; }
// historical VaR / CVaR as positive loss magnitudes of a return (or pnl) sample; linear-interpolated quantile
inline double hist_var(Sp r, double confidence) {
  if (!(confidence > 0.0 && confidence < 1.0)) return NaN;
  return -quantile(r, 1.0 - confidence);
}
inline double hist_cvar(Sp r, double confidence) {
  if (!(confidence > 0.0 && confidence < 1.0)) return NaN;
  double q = quantile(r, 1.0 - confidence);
  if (isn(q)) return NaN;
  double s = 0.0;
  std::int64_t k = 0;
  for (double v : r)
    if (!isn(v) && v <= q) {
      s += v;
      ++k;
    }
  return k ? -s / static_cast<double>(k) : NaN;
}

}  // namespace detail::perf

// ---- price / return conversion -------------------------------------------------------------------------------

inline std::vector<double> simple_returns(std::span<const double> prices) {
  std::vector<double> o(prices.size(), NaN);
  for (std::size_t i = 1; i < prices.size(); ++i) {
    double a = prices[i - 1], b = prices[i];
    if (a == a && b == b && a != 0.0) o[i] = b / a - 1.0;
  }
  return o;
}
inline std::vector<double> log_returns(std::span<const double> prices) {
  std::vector<double> o(prices.size(), NaN);
  for (std::size_t i = 1; i < prices.size(); ++i) {
    double a = prices[i - 1], b = prices[i];
    if (a > 0.0 && b > 0.0) o[i] = std::log(b / a);
  }
  return o;
}
inline std::vector<double> pnl_from_equity(std::span<const double> equity) {
  std::vector<double> o(equity.size(), NaN);
  for (std::size_t i = 1; i < equity.size(); ++i)
    if (equity[i] == equity[i] && equity[i - 1] == equity[i - 1]) o[i] = equity[i] - equity[i - 1];
  return o;
}
inline std::vector<double> cum_returns(std::span<const double> returns) {
  std::vector<double> o(returns.size(), NaN);
  double g = 1.0;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (returns[i] != returns[i]) continue;
    g *= 1.0 + returns[i];
    o[i] = g - 1.0;
  }
  return o;
}
inline std::vector<double> cum_log_returns(std::span<const double> log_ret) {
  std::vector<double> o(log_ret.size(), NaN);
  double s = 0.0;
  for (std::size_t i = 0; i < log_ret.size(); ++i) {
    if (log_ret[i] != log_ret[i]) continue;
    s += log_ret[i];
    o[i] = s;
  }
  return o;
}
inline std::vector<double> equity_from_returns(std::span<const double> returns, double start) {
  std::vector<double> o(returns.size(), NaN);
  double e = start;
  for (std::size_t i = 0; i < returns.size(); ++i) {
    if (returns[i] != returns[i]) continue;
    e *= 1.0 + returns[i];
    o[i] = e;
  }
  return o;
}
inline std::vector<double> equity_from_log_returns(std::span<const double> log_ret, double start) {
  std::vector<double> o(log_ret.size(), NaN);
  double e = start;
  for (std::size_t i = 0; i < log_ret.size(); ++i) {
    if (log_ret[i] != log_ret[i]) continue;
    e *= std::exp(log_ret[i]);
    o[i] = e;
  }
  return o;
}
inline std::vector<double> equity_from_pnl(std::span<const double> pnl, double start) {
  std::vector<double> o(pnl.size(), NaN);
  double e = start;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (pnl[i] != pnl[i]) continue;
    e += pnl[i];
    o[i] = e;
  }
  return o;
}
inline std::vector<double> returns_from_pnl(std::span<const double> pnl, double start_equity) {
  std::vector<double> o(pnl.size(), NaN);
  double e = start_equity;
  for (std::size_t i = 0; i < pnl.size(); ++i) {
    if (pnl[i] != pnl[i]) continue;
    if (e > 0.0) o[i] = pnl[i] / e;
    e += pnl[i];
  }
  return o;
}
inline double log_return_to_simple(double x) { return std::expm1(x); }
inline double simple_return_to_log(double x) { return x > -1.0 ? std::log1p(x) : NaN; }

// ---- aggregate returns ---------------------------------------------------------------------------------------

inline double total_return(std::span<const double> returns) {
  if (detail::perf::count(returns) == 0) return NaN;
  return detail::perf::growth_factor(returns) - 1.0;
}
inline double annualized_return(std::span<const double> returns, double periods) {
  return detail::perf::ann_return(returns, periods);
}
inline double annualized_return_arithmetic(std::span<const double> returns, double periods) {
  return detail::perf::mean(returns) * periods;
}
inline double geometric_mean_return(std::span<const double> returns) {
  std::int64_t n = detail::perf::count(returns);
  if (n == 0) return NaN;
  double g = detail::perf::growth_factor(returns);
  if (g < 0.0) return NaN;
  return std::pow(g, 1.0 / static_cast<double>(n)) - 1.0;
}
inline double mean_log_growth(std::span<const double> returns) {
  std::int64_t n = 0;
  double s = 0.0;
  for (double r : returns) {
    if (r != r) continue;
    if (r <= -1.0) return -Inf;
    s += std::log1p(r);
    ++n;
  }
  return n ? s / static_cast<double>(n) : NaN;
}
inline double cagr(double start_value, double end_value, double years) {
  if (!(start_value > 0.0) || end_value < 0.0 || !(years > 0.0)) return NaN;
  return std::pow(end_value / start_value, 1.0 / years) - 1.0;
}
inline double cagr_equity(std::span<const double> equity, double periods) {
  std::int64_t n = 0;
  double first = NaN, last = NaN;
  for (double v : equity) {
    if (v != v) continue;
    if (n == 0) first = v;
    last = v;
    ++n;
  }
  if (n < 2) return NaN;
  return cagr(first, last, static_cast<double>(n - 1) / periods);
}
inline double annualize_total_return(double total_ret, double years) {
  if (!(years > 0.0) || total_ret < -1.0) return NaN;
  return std::pow(1.0 + total_ret, 1.0 / years) - 1.0;
}
inline double holding_period_return(std::span<const double> prices) {
  double first = NaN, last = NaN;
  bool got = false;
  for (double v : prices) {
    if (v != v) continue;
    if (!got) {
      first = v;
      got = true;
    }
    last = v;
  }
  return (got && first != 0.0) ? last / first - 1.0 : NaN;
}
inline double percent_positive_periods(std::span<const double> returns) {
  std::int64_t n = detail::perf::count(returns), k = 0;
  if (!n) return NaN;
  for (double r : returns) k += (r == r && r > 0.0);
  return static_cast<double>(k) / static_cast<double>(n);
}
inline double doubling_time(double rate) { return rate > 0.0 ? std::log(2.0) / std::log1p(rate) : NaN; }

// ---- excess / active -----------------------------------------------------------------------------------------

inline std::vector<double> excess_returns(std::span<const double> returns, double rf, double periods) {
  std::vector<double> o(returns.size());
  double rp = rf / periods;
  for (std::size_t i = 0; i < returns.size(); ++i) o[i] = returns[i] - rp;
  return o;
}
inline std::vector<double> active_returns(std::span<const double> returns, std::span<const double> benchmark) {
  if (returns.size() != benchmark.size()) return {};
  std::vector<double> o(returns.size());
  for (std::size_t i = 0; i < returns.size(); ++i) o[i] = returns[i] - benchmark[i];
  return o;
}
inline double active_return(std::span<const double> returns, std::span<const double> benchmark, double periods) {
  std::vector<double> a, b;
  if (!detail::perf::pairs(returns, benchmark, a, b) || a.empty()) return NaN;
  return detail::perf::ann_return(a, periods) - detail::perf::ann_return(b, periods);
}

// ---- period conversion and annualization ---------------------------------------------------------------------

inline double rf_per_period(double annual_rf, double periods) { return periods > 0.0 ? annual_rf / periods : NaN; }
inline double compound_rf_per_period(double annual_rf, double periods) {
  return (periods > 0.0 && annual_rf > -1.0) ? std::pow(1.0 + annual_rf, 1.0 / periods) - 1.0 : NaN;
}
inline double annualize_return(double period_return, double periods) {
  return period_return > -1.0 ? std::pow(1.0 + period_return, periods) - 1.0 : NaN;
}
inline double convert_return_period(double r, double from_periods, double to_periods) {
  if (!(from_periods > 0.0) || !(to_periods > 0.0) || r <= -1.0) return NaN;
  return std::pow(1.0 + r, to_periods / from_periods) - 1.0;
}
inline double annualize_volatility(double period_vol, double periods) {
  return periods >= 0.0 ? period_vol * std::sqrt(periods) : NaN;
}
inline double deannualize_volatility(double annual_vol, double periods) {
  return periods > 0.0 ? annual_vol / std::sqrt(periods) : NaN;
}
inline double rescale_volatility(double vol, double from_periods, double to_periods) {
  return (from_periods > 0.0 && to_periods >= 0.0) ? vol * std::sqrt(to_periods / from_periods) : NaN;
}
inline double annualize_sharpe(double sharpe_per_period, double periods) {
  return periods >= 0.0 ? sharpe_per_period * std::sqrt(periods) : NaN;
}
inline double bars_per_year(double bar_minutes, double minutes_per_day, double days_per_year) {
  if (!(bar_minutes > 0.0) || !(minutes_per_day > 0.0) || !(days_per_year > 0.0)) return NaN;
  return days_per_year * minutes_per_day / bar_minutes;
}
inline double periods_per_year(std::string_view frequency) {
  std::string f;
  for (char c : frequency) f.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
  struct Row { const char* name; double v; };
  static const Row rows[] = {
      {"daily", 252}, {"d", 252}, {"day", 252}, {"1d", 252}, {"weekly", 52}, {"w", 52}, {"week", 52},
      {"monthly", 12}, {"m", 12}, {"month", 12}, {"quarterly", 4}, {"q", 4}, {"quarter", 4},
      {"semiannual", 2}, {"annual", 1}, {"yearly", 1}, {"y", 1}, {"year", 1},
      {"daily_365", 365}, {"crypto_daily", 365}, {"calendar_daily", 365},
      {"hourly_us", 1638}, {"hourly_24h", 8760}, {"hourly_globex", 5796},
      {"minute_us", 98280}, {"minute_24h", 525600}, {"minute_globex", 347760},
      {"8h", 1095}, {"4h", 2190}, {"1h", 8760}, {"15m", 35040}, {"5m", 105120}, {"1m", 525600}};
  for (const Row& r : rows)
    if (f == r.name) return r.v;
  return NaN;
}

// ---- cash-flow aware returns ---------------------------------------------------------------------------------

inline std::vector<double> time_weighted_return_series(std::span<const double> values, std::span<const double> cashflows) {
  if (values.size() != cashflows.size()) return {};
  std::vector<double> o(values.size(), NaN);
  for (std::size_t i = 1; i < values.size(); ++i) {
    double v0 = values[i - 1], v1 = values[i], cf = cashflows[i];
    if (v0 == v0 && v1 == v1 && cf == cf && v0 > 0.0) o[i] = (v1 - cf) / v0 - 1.0;
  }
  return o;
}
inline double time_weighted_return(std::span<const double> values, std::span<const double> cashflows) {
  auto r = time_weighted_return_series(values, cashflows);
  return r.empty() ? NaN : total_return(r);
}
// IRR per period: V0 (1+r)^m + sum_k CF_k (1+r)^(m-1-k) = V_end, flow k lands at the end of period k+1; bisection
inline double money_weighted_return(double start_value, std::span<const double> cashflows, double end_value) {
  const std::size_t m = cashflows.size();
  if (!(m > 0) || start_value != start_value || end_value != end_value) return NaN;
  for (double c : cashflows)
    if (c != c) return NaN;
  auto fe = [&](double r) {
    double g = 1.0 + r, s = 0.0;
    for (std::size_t k = 0; k < m; ++k) s = s * g + cashflows[k];
    return start_value * std::pow(g, static_cast<double>(m)) + s - end_value;
  };
  double lo = -0.9999, hi = 10.0, flo = fe(lo), fhi = fe(hi);
  if (flo != flo || fhi != fhi || flo * fhi > 0.0) return NaN;
  for (int it = 0; it < 300; ++it) {
    double mid = 0.5 * (lo + hi), fm = fe(mid);
    if (fm == 0.0) return mid;
    if ((fm < 0.0) == (flo < 0.0)) {
      lo = mid;
      flo = fm;
    } else {
      hi = mid;
    }
  }
  return 0.5 * (lo + hi);
}
inline double modified_dietz_return(double start_value, double end_value, std::span<const double> flows,
                                    std::span<const double> weights) {
  if (flows.size() != weights.size()) return NaN;
  double cf = 0.0, wcf = 0.0;
  for (std::size_t i = 0; i < flows.size(); ++i) {
    cf += flows[i];
    wcf += weights[i] * flows[i];
  }
  double den = start_value + wcf;
  return den != 0.0 ? (end_value - start_value - cf) / den : NaN;
}

// ---- misc ----------------------------------------------------------------------------------------------------

inline double volatility_drag(double volatility) { return 0.5 * volatility * volatility; }
inline double geometric_mean_estimate(double arithmetic_mean, double volatility) {
  return arithmetic_mean - 0.5 * volatility * volatility;
}
inline std::vector<double> leveraged_returns(std::span<const double> returns, double leverage, double financing_rate,
                                             double periods) {
  std::vector<double> o(returns.size());
  double fin = (leverage - 1.0) * financing_rate / periods;
  for (std::size_t i = 0; i < returns.size(); ++i) o[i] = leverage * returns[i] - fin;
  return o;
}
inline std::vector<double> aggregate_returns(std::span<const double> returns, std::int64_t k) {
  if (k < 1) return {};
  std::vector<double> o;
  auto kk = static_cast<std::size_t>(k);
  for (std::size_t i = 0; i + kk <= returns.size(); i += kk) {
    double g = 1.0;
    bool bad = false;
    for (std::size_t j = i; j < i + kk; ++j) {
      if (returns[j] != returns[j]) bad = true;
      g *= 1.0 + returns[j];
    }
    o.push_back(bad ? NaN : g - 1.0);
  }
  return o;
}
inline std::vector<double> rebase_series(std::span<const double> values, double base) {
  std::vector<double> o(values.size(), NaN);
  double first = NaN;
  for (double v : values)
    if (v == v) {
      first = v;
      break;
    }
  if (!(first != 0.0) || first != first) return o;
  for (std::size_t i = 0; i < values.size(); ++i) o[i] = values[i] / first * base;
  return o;
}
inline double real_return(double nominal, double inflation) {
  return inflation > -1.0 ? (1.0 + nominal) / (1.0 + inflation) - 1.0 : NaN;
}

}  // namespace scrub::math
