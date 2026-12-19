// Volatility indicators as stream classes: true range, ATR, Bollinger, Keltner, Donchian, range-based and
// return-based volatility estimators (see streams.hpp for the class contract and the NaN policy).
// Conventions: ATR uses Wilder smoothing (alpha = 1/n) seeded with the mean of the first n true ranges (TA-Lib);
// the first true range needs a previous close, so the first valid ATR is at row n. Bollinger bands use the population
// standard deviation (ddof = 0, TA-Lib/TradingView); the return-based estimators use the sample deviation (ddof = 1).
// Windowed classes give NaN while their window holds a NaN; recursive ones (ATR, Keltner, ...) skip NaN rows.
#pragma once
#include <type_traits>

#include "streams.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace ix {

using T2 = std::tuple<double, double>;
using T3 = std::tuple<double, double, double>;
using T4 = std::tuple<double, double, double, double>;
inline T2 nan2() { return T2{NaN, NaN}; }
inline T3 nan3() { return T3{NaN, NaN, NaN}; }
inline T4 nan4() { return T4{NaN, NaN, NaN, NaN}; }

// smoothing factor of an n-period EMA
inline double ema_a(std::int64_t n) { return 2.0 / (static_cast<double>(n < 1 ? 1 : n) + 1.0); }
// ln(a / b), NaN unless both are positive
inline double lnr(double a, double b) { return (a > 0.0 && b > 0.0) ? std::log(a / b) : NaN; }
// true range from the current high/low and the previous close; NaN when any of them is NaN
inline double tr_of(double h, double l, double pc) {
  if (h != h || l != l || pc != pc) return NaN;
  const double hi = h > pc ? h : pc, lo = l < pc ? l : pc;
  return hi - lo;
}

// Windowed average: NaN until the window is full and NaN free.
struct Avg {
  void init(i64 n) { w_.init(n); }
  void clear() { w_.clear(); }
  double push(double x) { w_.push(x); return w_.valid() ? w_.mean() : NaN; }
  bool valid() const { return w_.valid(); }
  double sum() const { return w_.sum(); }
  sx::WinSum w_;
};

// Delay line: push(x) returns the value pushed k rows earlier (NaN until k + 1 values have been pushed).
struct Delay {
  void init(i64 k) { r_.init(k + 1); }
  void clear() { r_.clear(); }
  double push(double x) { r_.push(x); return r_.full() ? r_.oldest() : NaN; }
  sx::Ring r_;
};

// Single-output view of a tuple-returning stream class B (output K); constructor arguments are forwarded to B.
#ifndef SCRUB_IX_PICK
#define SCRUB_IX_PICK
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

// True range max(high, previous close) - min(low, previous close). Row 0 has no previous close and is NaN.
struct TrueRange {
  SCRUB_IX_STREAM(3)
  double push(double h, double l, double c) { const double r = ix::tr_of(h, l, pc_); pc_ = c; return r; }
  void reset() { pc_ = NaN; }
  std::int64_t memory_rows() const { return 2; }
 private:
  double pc_ = NaN;
};

// Wilder average true range: seeded with the mean of the first n true ranges, then ATR = (ATR (n - 1) + TR) / n.
struct Atr {
  SCRUB_IX_STREAM(3)
  explicit Atr(std::int64_t n) : bad_(n < 1) { s_.init(1.0 / static_cast<double>(n < 1 ? 1 : n), n); }
  double push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return NaN;
    if (!has_) { pc_ = c; has_ = true; return NaN; }
    const double t = ix::tr_of(h, l, pc_);
    pc_ = c;
    return s_.push(t);
  }
  void reset() { s_.clear(); has_ = false; pc_ = 0.0; }
 private:
  bool bad_; sx::Smooth s_; double pc_ = 0.0; bool has_ = false;
};

// ATR as a percentage of the close: 100 ATR / close.
struct Natr {
  SCRUB_IX_STREAM(3)
  explicit Natr(std::int64_t n) : a_(n) {}
  double push(double h, double l, double c) {
    const double a = a_.push(h, l, c);
    return (a == a && c != 0.0) ? 100.0 * a / c : NaN;
  }
  void reset() { a_.reset(); }
 private:
  Atr a_;
};

// Simple moving average of the true range (windowed variant of ATR).
struct AtrSma {
  SCRUB_IX_STREAM(3)
  explicit AtrSma(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); }
  double push(double h, double l, double c) { const double t = t_.push(h, l, c); if (bad_) return NaN; return a_.push(t); }
  void reset() { t_.reset(); a_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; TrueRange t_; ix::Avg a_;
};

// Bollinger bands: (upper, middle, lower) = SMA(n) +/- k * population standard deviation.
struct Bollinger {
  SCRUB_IX_STREAM(1)
  explicit Bollinger(std::int64_t n, double k = 2.0) : n_(n), k_(k), bad_(n < 1 || k != k) { w_.init(n); }
  ix::T3 push(double x) {
    if (bad_) return ix::nan3();
    w_.push(x);
    if (!w_.valid()) return ix::nan3();
    const double m = w_.mean(), sd = std::sqrt(w_.var(0));
    return ix::T3{m + k_ * sd, m, m - k_ * sd};
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double k_; bool bad_; sx::Win1 w_;
};
using BbUpper = ix::Pick<Bollinger, 0>;
using BbLower = ix::Pick<Bollinger, 2>;

// Bandwidth in percent: 100 (upper - lower) / middle.
struct BbandsWidth {
  SCRUB_IX_STREAM(1)
  BbandsWidth(std::int64_t n, double k = 2.0) : b_(n, k) {}
  double push(double x) {
    const auto [u, m, l] = b_.push(x);
    return (u == u && m != 0.0) ? 100.0 * (u - l) / m : NaN;
  }
  void reset() { b_.reset(); }
  std::int64_t memory_rows() const { return b_.memory_rows(); }
 private:
  Bollinger b_;
};

// %B: (x - lower) / (upper - lower); NaN when the bands collapse.
struct PercentB {
  SCRUB_IX_STREAM(1)
  PercentB(std::int64_t n, double k = 2.0) : b_(n, k) {}
  double push(double x) {
    const auto [u, m, l] = b_.push(x);
    (void)m;
    return (u == u && u != l) ? (x - l) / (u - l) : NaN;
  }
  void reset() { b_.reset(); }
  std::int64_t memory_rows() const { return b_.memory_rows(); }
 private:
  Bollinger b_;
};

// Keltner channel: (upper, middle, lower) = EMA(close, n) +/- mult * Wilder ATR(atr_n).
struct Keltner {
  SCRUB_IX_STREAM(3)
  Keltner(std::int64_t n, std::int64_t atr_n = 10, double mult = 2.0) : bad_(n < 1 || atr_n < 1 || mult != mult), m_(mult), a_(atr_n) {
    e_.init(2.0 / (static_cast<double>(n < 1 ? 1 : n) + 1.0), n);
  }
  ix::T3 push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return ix::nan3();
    const double e = e_.push(c), a = a_.push(h, l, c);
    if (e != e || a != a) return ix::nan3();
    return ix::T3{e + m_ * a, e, e - m_ * a};
  }
  void reset() { e_.clear(); a_.reset(); }
 private:
  bool bad_; double m_; sx::Smooth e_; Atr a_;
};

// Donchian channel over the last n rows including the current one: (upper, middle, lower).
struct Donchian {
  SCRUB_IX_STREAM(2)
  explicit Donchian(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  ix::T3 push(double h, double l) {
    if (bad_) return ix::nan3();
    w_.push(h, l);
    if (!w_.valid()) return ix::nan3();
    return ix::T3{w_.hi(), 0.5 * (w_.hi() + w_.lo()), w_.lo()};
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

// Parkinson high-low volatility: sqrt(mean(ln(H/L)^2) / (4 ln 2)) * sqrt(periods).
struct Parkinson {
  SCRUB_IX_STREAM(2)
  Parkinson(std::int64_t n, double periods = 1.0) : n_(n), bad_(n < 1 || !(periods > 0.0)), sq_(std::sqrt(periods)) { w_.init(n); }
  double push(double h, double l) {
    const double r = ix::lnr(h, l);
    if (bad_) return NaN;
    w_.push(r * r);
    if (!w_.valid()) return NaN;
    const double v = w_.sum() / (4.0 * static_cast<double>(n_) * std::log(2.0));
    return std::sqrt(v > 0.0 ? v : 0.0) * sq_;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; double sq_; sx::WinSum w_;
};

// Garman-Klass: sqrt(mean(0.5 ln(H/L)^2 - (2 ln 2 - 1) ln(C/O)^2)) * sqrt(periods).
struct GarmanKlass {
  SCRUB_IX_STREAM(4)
  GarmanKlass(std::int64_t n, double periods = 1.0) : n_(n), bad_(n < 1 || !(periods > 0.0)), sq_(std::sqrt(periods)) { w_.init(n); }
  double push(double o, double h, double l, double c) {
    const double a = ix::lnr(h, l), b = ix::lnr(c, o);
    if (bad_) return NaN;
    w_.push(0.5 * a * a - (2.0 * std::log(2.0) - 1.0) * b * b);
    if (!w_.valid()) return NaN;
    const double v = w_.sum() / static_cast<double>(n_);
    return std::sqrt(v > 0.0 ? v : 0.0) * sq_;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; double sq_; sx::WinSum w_;
};

// Rogers-Satchell (drift independent): sqrt(mean(ln(H/C) ln(H/O) + ln(L/C) ln(L/O))) * sqrt(periods).
struct RogersSatchell {
  SCRUB_IX_STREAM(4)
  RogersSatchell(std::int64_t n, double periods = 1.0) : n_(n), bad_(n < 1 || !(periods > 0.0)), sq_(std::sqrt(periods)) { w_.init(n); }
  double push(double o, double h, double l, double c) {
    if (bad_) return NaN;
    w_.push(ix::lnr(h, c) * ix::lnr(h, o) + ix::lnr(l, c) * ix::lnr(l, o));
    if (!w_.valid()) return NaN;
    const double v = w_.sum() / static_cast<double>(n_);
    return std::sqrt(v > 0.0 ? v : 0.0) * sq_;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; double sq_; sx::WinSum w_;
};

// Yang-Zhang: overnight, open-to-close and Rogers-Satchell components; sigma^2 = s_o^2 + k s_c^2 + (1 - k) s_rs^2.
struct YangZhang {
  SCRUB_IX_STREAM(4)
  YangZhang(std::int64_t n, double periods = 1.0) : n_(n), bad_(n < 2 || !(periods > 0.0)), sq_(std::sqrt(periods)) {
    wo_.init(n); wc_.init(n); wr_.init(n);
    k_ = n < 2 ? 0.0 : 0.34 / (1.34 + (static_cast<double>(n) + 1.0) / (static_cast<double>(n) - 1.0));
  }
  double push(double o, double h, double l, double c) {
    const double ov = ix::lnr(o, pc_), cv = ix::lnr(c, o);
    const double rs = ix::lnr(h, c) * ix::lnr(h, o) + ix::lnr(l, c) * ix::lnr(l, o);
    pc_ = c;
    if (bad_) return NaN;
    wo_.push(ov); wc_.push(cv); wr_.push(rs);
    if (!wo_.valid() || !wc_.valid() || !wr_.valid()) return NaN;
    const double v = wo_.var(1) + k_ * wc_.var(1) + (1.0 - k_) * wr_.sum() / static_cast<double>(n_);
    return std::sqrt(v > 0.0 ? v : 0.0) * sq_;
  }
  void reset() { wo_.clear(); wc_.clear(); wr_.clear(); pc_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; double sq_, k_ = 0.0; sx::Win1 wo_, wc_; sx::WinSum wr_; double pc_ = NaN;
};

// Close-to-close historical volatility: sample standard deviation (ddof = 1) of the last n log returns * sqrt(periods).
struct HistoricalVolatility {
  SCRUB_IX_STREAM(1)
  HistoricalVolatility(std::int64_t n, double periods = 252.0) : n_(n), bad_(n < 2 || !(periods > 0.0)), sq_(std::sqrt(periods)) { w_.init(n); }
  double push(double x) {
    const double r = ix::lnr(x, px_);
    px_ = x;
    if (bad_) return NaN;
    w_.push(r);
    return w_.valid() ? std::sqrt(w_.var(1)) * sq_ : NaN;
  }
  void reset() { w_.clear(); px_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; double sq_; sx::Win1 w_; double px_ = NaN;
};

// Realized volatility: sqrt(mean(r^2)) of the last n log returns * sqrt(periods) (no mean removal).
struct RealizedVolatility {
  SCRUB_IX_STREAM(1)
  RealizedVolatility(std::int64_t n, double periods = 252.0) : n_(n), bad_(n < 1 || !(periods > 0.0)), sq_(std::sqrt(periods)) { w_.init(n); }
  double push(double x) {
    const double r = ix::lnr(x, px_);
    px_ = x;
    if (bad_) return NaN;
    w_.push(r * r);
    return w_.valid() ? std::sqrt(w_.sum() / static_cast<double>(n_)) * sq_ : NaN;
  }
  void reset() { w_.clear(); px_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; double sq_; sx::WinSum w_; double px_ = NaN;
};

// Rolling Ulcer index (Martin): sqrt(mean over n rows of (100 (x - max_n(x)) / max_n(x))^2), where max_n is the
// highest value of the n rows ending at each row.
struct RollingUlcerIndex {
  SCRUB_IX_STREAM(1)
  explicit RollingUlcerIndex(std::int64_t n) : n_(n), bad_(n < 1) { m_.init(n, true); s_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    m_.push(x);
    double r = NaN;
    if (m_.valid()) { const double mx = m_.value(); r = mx > 0.0 ? 100.0 * (x - mx) / mx : NaN; }
    s_.push(r * r);
    return s_.valid() ? std::sqrt(s_.sum() / static_cast<double>(n_)) : NaN;
  }
  void reset() { m_.clear(); s_.clear(); }
  std::int64_t memory_rows() const { return 2 * n_ - 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono m_; sx::WinSum s_;
};

// Chaikin volatility: percentage change over roc_n rows of the EMA(ema_n) of the high-low range.
struct ChaikinVolatility {
  SCRUB_IX_STREAM(2)
  ChaikinVolatility(std::int64_t ema_n, std::int64_t roc_n = 10) : bad_(ema_n < 1 || roc_n < 1) {
    e_.init(2.0 / (static_cast<double>(ema_n < 1 ? 1 : ema_n) + 1.0), ema_n);
    d_.init(roc_n < 1 ? 1 : roc_n);
  }
  double push(double h, double l) {
    if (bad_ || h != h || l != l) return NaN;
    const double e = e_.push(h - l), d = d_.push(e);
    return (e == e && d == d && d != 0.0) ? 100.0 * (e - d) / d : NaN;
  }
  void reset() { e_.clear(); d_.clear(); }
 private:
  bool bad_; sx::Smooth e_; ix::Delay d_;
};

// TTM-style squeeze flag: 1 when the Bollinger bands (SMA +/- bb_k population sd) lie inside the Keltner channel
// (SMA +/- kc_mult SMA(true range)), else 0.
struct SqueezeOn {
  SCRUB_IX_STREAM(3)
  SqueezeOn(std::int64_t n, double bb_k = 2.0, double kc_mult = 1.5) : n_(n), bad_(n < 1 || bb_k != bb_k || kc_mult != kc_mult), bk_(bb_k), km_(kc_mult) { w_.init(n); a_.init(n); }
  double push(double h, double l, double c) {
    const double t = t_.push(h, l, c);
    if (bad_) return NaN;
    w_.push(c);
    const double a = a_.push(t);
    if (!w_.valid() || a != a) return NaN;
    const double m = w_.mean(), sd = std::sqrt(w_.var(0));
    return (m + bk_ * sd < m + km_ * a && m - bk_ * sd > m - km_ * a) ? 1.0 : 0.0;
  }
  void reset() { w_.clear(); a_.clear(); t_.reset(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; double bk_, km_; sx::Win1 w_; ix::Avg a_; TrueRange t_;
};

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
