// Sequence/series acceleration, limit estimation, continued fractions, rational approximation and error measures.
// Sequences are plain series (index = term number). NaN or non-finite entries make accelerators return NaN.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

namespace detail::accel {

inline bool fin(double x) { return x - x == 0.0; }
inline bool all_fin(std::span<const double> v) {
  for (double x : v)
    if (!fin(x)) return false;
  return true;
}

// Wynn's epsilon algorithm. Returns the even columns eps_{2k}^{(i)} (k = 0, 1, ...) as rows: cols[k][i].
// Entries that become non-finite (exact convergence makes a difference vanish) fall back to the entry of the previous
// even column two places later, which is the Aitken rule "return the newest term" generalised.
inline std::vector<Vec> epsilon_even_columns(std::span<const double> s) {
  std::vector<Vec> even;
  const std::size_t n = s.size();
  Vec prev(n + 1, 0.0), cur(s.begin(), s.end());  // eps_{-1} (zeros, length n+1), eps_0 = s
  even.push_back(cur);
  std::size_t col = 0;
  while (cur.size() >= 2) {
    Vec next(cur.size() - 1);
    for (std::size_t i = 0; i < next.size(); ++i) next[i] = prev[i + 1] + 1.0 / (cur[i + 1] - cur[i]);
    ++col;
    if (col % 2 == 0) {
      const Vec& pe = even.back();
      for (std::size_t i = 0; i < next.size(); ++i)
        if (!fin(next[i])) next[i] = pe[i + 2];
      even.push_back(next);
    }
    prev = std::move(cur);
    cur = std::move(next);
  }
  return even;
}

// Best estimate over the even columns: the column whose last entry differs least from the previous column's last entry.
inline void best_estimate(std::span<const double> s, double& value, double& err) {
  auto cols = epsilon_even_columns(s);
  value = s.back();
  err = s.size() >= 2 ? std::fabs(s.back() - s[s.size() - 2]) : NaN;
  for (std::size_t k = 1; k < cols.size(); ++k) {
    double a = cols[k].back(), b = cols[k - 1].back();
    if (!fin(a) || !fin(b)) continue;
    double d = std::fabs(a - b);
    if (d < err || is_nan(err)) {
      err = d;
      value = a;
    }
  }
}

}  // namespace detail::accel

// Aitken's delta-squared process: x_n - (dx_n)^2 / d2x_n; the newest term is used where the denominator vanishes.
inline Vec aitken_delta2(std::span<const double> seq) {
  if (seq.size() < 3 || !detail::accel::all_fin(seq)) return {};
  Vec out(seq.size() - 2);
  for (std::size_t i = 0; i + 2 < seq.size(); ++i) {
    double d2 = seq[i + 2] - 2.0 * seq[i + 1] + seq[i];
    out[i] = d2 == 0 ? seq[i + 2] : seq[i + 2] - (seq[i + 2] - seq[i + 1]) * (seq[i + 2] - seq[i + 1]) / d2;
  }
  return out;
}

// Repeated Aitken passes; returns the last value of the pass whose last two values agree best.
inline double aitken_limit(std::span<const double> seq) {
  if (seq.empty() || !detail::accel::all_fin(seq)) return NaN;
  Vec cur(seq.begin(), seq.end());
  double best = cur.back(), best_gap = cur.size() >= 2 ? std::fabs(cur.back() - cur[cur.size() - 2]) : NaN;
  while (cur.size() >= 3) {
    cur = aitken_delta2(cur);
    if (cur.size() < 2) {
      if (cur.size() == 1 && is_nan(best_gap)) best = cur[0];
      break;
    }
    double gap = std::fabs(cur.back() - cur[cur.size() - 2]);
    if (is_nan(best_gap) || gap < best_gap) {
      best_gap = gap;
      best = cur.back();
    }
  }
  return best;
}

// Shanks transformation e_k(S_n) = eps_{2k}^{(n)} via Wynn's epsilon algorithm; length n - 2k. order 1 is Aitken's.
inline Vec shanks_transformation(std::span<const double> seq, std::int64_t order) {
  if (order < 1 || order > 100 || seq.size() < 2 * static_cast<std::size_t>(order) + 1 || !detail::accel::all_fin(seq)) return {};
  auto cols = detail::accel::epsilon_even_columns(seq);
  if (cols.size() <= static_cast<std::size_t>(order)) return {};
  return cols[static_cast<std::size_t>(order)];
}

inline double wynn_epsilon(std::span<const double> seq) {
  if (seq.empty() || !detail::accel::all_fin(seq)) return NaN;
  double v, e;
  detail::accel::best_estimate(seq, v, e);
  return v;
}

// (limit estimate, error estimate) using the epsilon algorithm.
inline std::tuple<double, double> limit_estimate(std::span<const double> seq) {
  if (seq.empty() || !detail::accel::all_fin(seq)) return {NaN, NaN};
  double v, e;
  detail::accel::best_estimate(seq, v, e);
  return {v, e};
}

inline double richardson_step(double coarse, double fine, double order, double ratio) {
  if (!(ratio > 1) || !(order > 0)) return NaN;
  double f = std::pow(ratio, order);
  return (f * fine - coarse) / (f - 1.0);
}

// Richardson table over estimates computed with steps h, h/ratio, h/ratio^2, ...; the error expansion is
// c1 h^order + c2 h^(2 order) + ... Returns the last diagonal entry.
inline double richardson_limit(std::span<const double> estimates, double ratio, double order) {
  const std::size_t n = estimates.size();
  if (n == 0 || !(ratio > 1) || !(order > 0) || !detail::accel::all_fin(estimates)) return NaN;
  Vec t(estimates.begin(), estimates.end());
  for (std::size_t j = 1; j < n; ++j) {
    double f = std::pow(ratio, order * static_cast<double>(j));
    for (std::size_t i = n - 1; i >= j; --i) t[i] = (f * t[i] - t[i - 1]) / (f - 1.0);
  }
  return t[n - 1];
}

// Sum of the alternating series a_0 - a_1 + a_2 - ... (terms are the positive magnitudes) with the Euler transform
// applied to the last (up to) 14 partial sums.
inline double euler_transform_sum(std::span<const double> terms) {
  const std::size_t n = terms.size();
  if (n == 0 || !detail::accel::all_fin(terms)) return NaN;
  Vec ps(n);
  double s = 0;
  for (std::size_t k = 0; k < n; ++k) {
    s += (k % 2 == 0 ? 1.0 : -1.0) * terms[k];
    ps[k] = s;
  }
  std::size_t m = std::min<std::size_t>(n, 14);
  Vec t(ps.end() - static_cast<std::ptrdiff_t>(m), ps.end());
  for (std::size_t r = 1; r < m; ++r)
    for (std::size_t i = 0; i + r < m; ++i) t[i] = 0.5 * (t[i] + t[i + 1]);
  return t[0];
}

// (value, error bound) for sum (-1)^k a_k with non-increasing non-negative magnitudes: the mean of the last two partial
// sums, +- half the last term. Non-monotone input gives NaN.
inline std::tuple<double, double> alternating_series_estimate(std::span<const double> terms) {
  const std::size_t n = terms.size();
  if (n < 2 || !detail::accel::all_fin(terms)) return {NaN, NaN};
  for (std::size_t k = 0; k < n; ++k)
    if (terms[k] < 0 || (k > 0 && terms[k] > terms[k - 1])) return {NaN, NaN};
  double s = 0, prev = 0;
  for (std::size_t k = 0; k < n; ++k) {
    prev = s;
    s += (k % 2 == 0 ? 1.0 : -1.0) * terms[k];
  }
  return {0.5 * (s + prev), 0.5 * terms[n - 1]};
}

// Levin u-transform of sum_k t_k (signed terms); uses at most the first 24 terms (binomial cancellation).
inline double levin_u_sum(std::span<const double> terms, double beta) {
  std::size_t n = std::min<std::size_t>(terms.size(), 24);
  if (n < 2 || !(beta > 0) || !detail::accel::all_fin(terms.subspan(0, n))) return NaN;
  const std::size_t N = n - 1;
  double num = 0, den = 0, ps = 0, binom = 1.0;
  for (std::size_t j = 0; j <= N; ++j) {
    ps += terms[j];
    double w = (beta + static_cast<double>(j)) * terms[j];
    if (w == 0) return NaN;
    double base = (beta + static_cast<double>(j)) / (beta + static_cast<double>(N));
    double c = (j % 2 ? -1.0 : 1.0) * binom * std::pow(base, static_cast<double>(N) - 1.0);
    num += c * ps / w;
    den += c / w;
    binom = binom * static_cast<double>(N - j) / static_cast<double>(j + 1);
  }
  return num / den;
}

// Observed order of convergence from the last three step sizes |x_{k+1} - x_k|.
inline double convergence_order_estimate(std::span<const double> seq) {
  const std::size_t n = seq.size();
  if (n < 4 || !detail::accel::all_fin(seq)) return NaN;
  double d1 = std::fabs(seq[n - 3] - seq[n - 4]), d2 = std::fabs(seq[n - 2] - seq[n - 3]), d3 = std::fabs(seq[n - 1] - seq[n - 2]);
  if (d1 == 0 || d2 == 0 || d3 == 0) return NaN;
  double den = std::log(d2 / d1);
  if (den == 0) return NaN;
  return std::log(d3 / d2) / den;
}
// Ratio of the last two step sizes (asymptotic error constant of a linearly convergent sequence).
inline double convergence_ratio(std::span<const double> seq) {
  const std::size_t n = seq.size();
  if (n < 3 || !detail::accel::all_fin(seq)) return NaN;
  double d2 = std::fabs(seq[n - 2] - seq[n - 3]);
  if (d2 == 0) return NaN;
  return std::fabs(seq[n - 1] - seq[n - 2]) / d2;
}

// ======================================================================= continued fractions

// b_0 + a_1 / (b_1 + a_2 / (b_2 + ...)) with a.size() == b.size() - 1, by the modified Lentz algorithm.
inline double continued_fraction_eval(std::span<const double> a, std::span<const double> b) {
  if (b.empty() || a.size() + 1 != b.size() || !detail::accel::all_fin(a) || !detail::accel::all_fin(b)) return NaN;
  const double tiny = 1e-300;
  double f = b[0] == 0 ? tiny : b[0], C = f, D = 0;
  for (std::size_t j = 1; j < b.size(); ++j) {
    D = b[j] + a[j - 1] * D;
    if (D == 0) D = tiny;
    C = b[j] + a[j - 1] / C;
    if (C == 0) C = tiny;
    D = 1.0 / D;
    f *= C * D;
  }
  return f;
}
// [a_0; a_1, a_2, ...] = a_0 + 1 / (a_1 + 1 / (a_2 + ...)), evaluated backwards.
inline double continued_fraction_simple(std::span<const double> a) {
  if (a.empty() || !detail::accel::all_fin(a)) return NaN;
  double v = a.back();
  for (std::size_t i = a.size() - 1; i-- > 0;) v = a[i] + 1.0 / v;
  return v;
}
// Numerators h_n and denominators k_n of the convergents of a simple continued fraction.
inline std::tuple<Vec, Vec> cf_convergents(std::span<const double> a) {
  if (a.empty() || !detail::accel::all_fin(a)) return {Vec{}, Vec{}};
  Vec h(a.size()), k(a.size());
  double h1 = 1, h2 = 0, k1 = 0, k2 = 1;  // h_{-1}, h_{-2}, k_{-1}, k_{-2}
  for (std::size_t i = 0; i < a.size(); ++i) {
    double hn = a[i] * h1 + h2, kn = a[i] * k1 + k2;
    h[i] = hn;
    k[i] = kn;
    h2 = h1;
    h1 = hn;
    k2 = k1;
    k1 = kn;
  }
  return {std::move(h), std::move(k)};
}
// First n coefficients of the simple continued fraction of x (shorter if x is reproduced exactly sooner).
inline Vec cf_expansion(double x, std::int64_t n) {
  if (!detail::accel::fin(x) || n < 1 || n > 64) return {};
  Vec out;
  double r = x;
  for (std::int64_t i = 0; i < n; ++i) {
    double a = std::floor(r);
    out.push_back(a);
    double frac = r - a;
    if (frac < 1e-12) break;
    r = 1.0 / frac;
    if (!detail::accel::fin(r) || r > 1e15) break;
  }
  return out;
}
// Best rational approximation num/den of x with 0 < den <= max_den (convergents + semiconvergents, as Python's
// Fraction.limit_denominator). Returns (0, 0) for invalid input.
inline std::tuple<std::int64_t, std::int64_t> rational_approximation(double x, std::int64_t max_den) {
  if (!detail::accel::fin(x) || max_den < 1 || std::fabs(x) * static_cast<double>(max_den) > 4e18) return {0, 0};
  const bool neg = x < 0;
  double r = std::fabs(x);
  std::int64_t p0 = 0, q0 = 1, p1 = 1, q1 = 0;
  for (int it = 0; it < 80; ++it) {
    double af = std::floor(r);
    std::int64_t a = static_cast<std::int64_t>(af);
    if (static_cast<double>(q0) + af * static_cast<double>(q1) > static_cast<double>(max_den)) break;
    std::int64_t q2 = q0 + a * q1, p2 = p0 + a * p1;
    p0 = p1;
    q0 = q1;
    p1 = p2;
    q1 = q2;
    double frac = r - af;
    if (frac < 1e-13 * std::max(1.0, r)) return {neg ? -p1 : p1, q1};
    r = 1.0 / frac;
  }
  if (q1 == 0) return {0, 0};
  std::int64_t k = (max_den - q0) / q1;
  std::int64_t pb1 = p0 + k * p1, qb1 = q0 + k * q1;
  double ax = std::fabs(x);
  double e1 = std::fabs(static_cast<double>(pb1) / static_cast<double>(qb1) - ax);
  double e2 = std::fabs(static_cast<double>(p1) / static_cast<double>(q1) - ax);
  std::int64_t p = e2 <= e1 ? p1 : pb1, q = e2 <= e1 ? q1 : qb1;
  return {neg ? -p : p, q};
}

// ======================================================================= error measures

inline double absolute_error(double approx, double exact) { return std::fabs(approx - exact); }
inline double relative_error(double approx, double exact) {
  if (exact == 0) return NaN;
  return std::fabs(approx - exact) / std::fabs(exact);
}
inline bool is_close(double a, double b, double rtol, double atol) {
  if (is_nan(a) || is_nan(b)) return false;
  if (a == b) return true;
  if (!detail::accel::fin(a) || !detail::accel::fin(b)) return false;
  return std::fabs(a - b) <= atol + rtol * std::max(std::fabs(a), std::fabs(b));
}
// Number of representable doubles between a and b (0 when equal, -1 when either is NaN or infinite).
inline std::int64_t ulp_distance(double a, double b) {
  if (!detail::accel::fin(a) || !detail::accel::fin(b)) return -1;
  auto ord = [](double v) {
    std::int64_t bits = __builtin_bit_cast(std::int64_t, v);
    return bits < 0 ? std::numeric_limits<std::int64_t>::min() - bits : bits;
  };
  std::int64_t ia = ord(a), ib = ord(b);
  // a - b cannot overflow for finite doubles: the ordered integers stay within +-2^63 / 2 of zero... guard anyway
  if ((ia >= 0) != (ib >= 0)) {
    std::uint64_t d = static_cast<std::uint64_t>(ia >= 0 ? ia : -ia) + static_cast<std::uint64_t>(ib >= 0 ? ib : -ib);
    return d > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ? std::numeric_limits<std::int64_t>::max()
                                                                                    : static_cast<std::int64_t>(d);
  }
  return ia > ib ? ia - ib : ib - ia;
}
// Gap between |x| and the next larger double.
inline double ulp_spacing(double x) {
  if (!detail::accel::fin(x)) return NaN;
  double ax = std::fabs(x);
  return std::nextafter(ax, Inf) - ax;
}
// Number of leading decimal digits on which a and b agree: -log10(|a - b| / max(|a|, |b|)), capped at 17.
inline double significant_digits_agree(double a, double b) {
  if (is_nan(a) || is_nan(b)) return NaN;
  if (a == b) return 17.0;
  double m = std::max(std::fabs(a), std::fabs(b));
  double d = std::fabs(a - b) / m;
  if (!detail::accel::fin(d)) return NaN;
  return std::min(17.0, -std::log10(d));
}

// A priori error bound of a contraction with Lipschitz constant L < 1 after n steps: L^n / (1 - L) |x_1 - x_0|.
inline double fixed_point_error_bound(double lipschitz, double first_step, std::int64_t n) {
  if (!(lipschitz >= 0 && lipschitz < 1) || n < 0) return NaN;
  return std::pow(lipschitz, static_cast<double>(n)) / (1.0 - lipschitz) * std::fabs(first_step);
}
// Smallest n with that bound <= tol (-1 if L is not in [0, 1) or tol <= 0).
inline std::int64_t fixed_point_iterations_needed(double lipschitz, double first_step, double tol) {
  if (!(lipschitz >= 0 && lipschitz < 1) || !(tol > 0) || !detail::accel::fin(first_step)) return -1;
  double d0 = std::fabs(first_step);
  if (d0 == 0 || d0 / (1.0 - lipschitz) <= tol) return 0;
  if (lipschitz == 0) return 1;
  double n = std::ceil(std::log(tol * (1.0 - lipschitz) / d0) / std::log(lipschitz));
  return n > 1e15 ? -1 : static_cast<std::int64_t>(n);
}

}  // namespace scrub::math
