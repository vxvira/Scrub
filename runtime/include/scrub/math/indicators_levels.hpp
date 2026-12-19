// Price transforms, pivot-point levels and Heikin-Ashi candles. The pivot functions are pure functions of one finished
// bar (usually the previous day/week/month) and return named tuples; Heikin-Ashi is a stream class (see streams.hpp for
// the class contract and the NaN policy: recursive, a NaN row gives NaN and is skipped).
// Every function propagates NaN inputs.
#pragma once
#include <tuple>
#include <type_traits>

#include "streams.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace ix {
#ifndef SCRUB_IX_PICK
#define SCRUB_IX_PICK
// Single-output view of a tuple-returning stream class B (output K); constructor arguments are forwarded to B.
template <class B, std::size_t K>
class Pick {
 public:
  static constexpr int inputs = B::inputs;
  static constexpr std::int64_t memory = B::memory;
  Pick() requires std::is_default_constructible_v<B> = default;
  template <class A0, class... A>
    requires(!std::is_same_v<std::remove_cvref_t<A0>, Pick>)
  explicit Pick(A0 a0, A... a) : b_(a0, a...) {}
  template <class... X>
  double push(X... x) { return std::get<K>(b_.push(x...)); }
  void reset() { b_.reset(); }
  std::int64_t memory_rows() const requires requires(const B& b) { b.memory_rows(); } { return b_.memory_rows(); }
 private:
  B b_;
};
#endif
}  // namespace ix

// (H + L + C) / 3
inline double typical_price(double high, double low, double close) { return (high + low + close) / 3.0; }
// (H + L) / 2
inline double median_price(double high, double low) { return (high + low) / 2.0; }
// (H + L + 2 C) / 4
inline double weighted_close(double high, double low, double close) { return (high + low + 2.0 * close) / 4.0; }
// (O + H + L + C) / 4
inline double ohlc4(double open, double high, double low, double close) { return (open + high + low + close) / 4.0; }

// Classic (floor) pivots from the previous bar: (pivot, r1, r2, r3, s1, s2, s3).
inline std::tuple<double, double, double, double, double, double, double> classic_pivots(double high, double low, double close) {
  const double p = (high + low + close) / 3.0, r = high - low;
  return {p, 2.0 * p - low, p + r, high + 2.0 * (p - low), 2.0 * p - high, p - r, low - 2.0 * (high - p)};
}

// Fibonacci pivots: P +/- 0.382, 0.618 and 1.0 times the previous range: (pivot, r1, r2, r3, s1, s2, s3).
inline std::tuple<double, double, double, double, double, double, double> fibonacci_pivots(double high, double low, double close) {
  const double p = (high + low + close) / 3.0, r = high - low;
  return {p, p + 0.382 * r, p + 0.618 * r, p + r, p - 0.382 * r, p - 0.618 * r, p - r};
}

// Woodie pivots (close counted twice): (pivot, r1, r2, s1, s2).
inline std::tuple<double, double, double, double, double> woodie_pivots(double high, double low, double close) {
  const double p = (high + low + 2.0 * close) / 4.0;
  return {p, 2.0 * p - low, p + high - low, 2.0 * p - high, p - high + low};
}

// Camarilla pivots: close +/- 1.1 range / 12, / 6, / 4, / 2: (pivot, r1, r2, r3, r4, s1, s2, s3, s4); pivot = (H + L + C) / 3.
inline std::tuple<double, double, double, double, double, double, double, double, double> camarilla_pivots(double high, double low, double close) {
  const double r = high - low, k = 1.1 * r;
  return {(high + low + close) / 3.0, close + k / 12.0, close + k / 6.0, close + k / 4.0, close + k / 2.0,
          close - k / 12.0, close - k / 6.0, close - k / 4.0, close - k / 2.0};
}

// Tom DeMark pivots: X = H + 2 L + C if close < open, 2 H + L + C if close > open, H + L + 2 C otherwise;
// (pivot = X / 4, r1 = X / 2 - L, s1 = X / 2 - H).
inline std::tuple<double, double, double> demark_pivots(double open, double high, double low, double close) {
  if (open != open || high != high || low != low || close != close) return {NaN, NaN, NaN};
  double x;
  if (close < open) x = high + 2.0 * low + close;
  else if (close > open) x = 2.0 * high + low + close;
  else x = high + low + 2.0 * close;
  return {x / 4.0, x / 2.0 - low, x / 2.0 - high};
}

// Central pivot range: (bottom central = (H + L) / 2, pivot = (H + L + C) / 3, top central = 2 pivot - bottom central).
inline std::tuple<double, double, double> central_pivot_range(double high, double low, double close) {
  const double bc = (high + low) / 2.0, p = (high + low + close) / 3.0;
  return {bc, p, 2.0 * p - bc};
}

// Fibonacci retracement level of a swing: high - ratio (high - low).
inline double fibonacci_retracement(double high, double low, double ratio) { return high - ratio * (high - low); }

// Fibonacci extension projected from a pullback: retrace + ratio (end - start) for the swing start -> end.
inline double fibonacci_extension(double start, double end, double retrace, double ratio) { return retrace + ratio * (end - start); }

// Heikin-Ashi candles: (open, high, low, close). close = (O + H + L + C) / 4; open = average of the previous
// Heikin-Ashi open and close (first row (O + C) / 2); high/low extend over the real high/low and both.
struct HeikinAshi {
  SCRUB_IX_STREAM(4)
  HeikinAshi() = default;
  std::tuple<double, double, double, double> push(double o, double h, double l, double c) {
    if (o != o || h != h || l != l || c != c) return {NaN, NaN, NaN, NaN};
    const double hc = (o + h + l + c) / 4.0;
    const double ho = has_ ? 0.5 * (po_ + pc_) : 0.5 * (o + c);
    po_ = ho; pc_ = hc; has_ = true;
    const double hh = h > ho ? (h > hc ? h : hc) : (ho > hc ? ho : hc);
    const double hl = l < ho ? (l < hc ? l : hc) : (ho < hc ? ho : hc);
    return {ho, hh, hl, hc};
  }
  void reset() { has_ = false; po_ = pc_ = 0.0; }
 private:
  bool has_ = false; double po_ = 0.0, pc_ = 0.0;
};
using HaOpen = ix::Pick<HeikinAshi, 0>;
using HaHigh = ix::Pick<HeikinAshi, 1>;
using HaLow = ix::Pick<HeikinAshi, 2>;
using HaClose = ix::Pick<HeikinAshi, 3>;

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
