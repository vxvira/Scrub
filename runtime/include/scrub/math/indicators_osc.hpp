// Oscillators and momentum indicators as stream classes (see streams.hpp for the class contract and the NaN policy).
// Conventions: Wilder smoothing (RSI) is seeded with the simple mean of the first n changes (TA-Lib); EMAs are seeded
// with the SMA of their first n valid inputs; MACD/PPO run the fast and slow EMA independently from row 0.
// 0/0 results of bounded oscillators (flat RSI, MFI, stochastic range) are NaN. Windowed classes give NaN while their
// window holds a NaN; recursive ones (RSI, MACD, TSI, ...) skip NaN rows (state untouched, output NaN).
#pragma once
#include "indicators_vol.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace ix {
// percentage change from the value xl (NaN when xl is zero or either value is NaN)
inline double roc_pct(double x, double xl) { return xl != 0.0 ? 100.0 * (x - xl) / xl : NaN; }
// linearly weighted average of the last n values (weights 1..n, newest heaviest); NaN until full or while it holds a NaN
struct WmaLin {
  void init(std::int64_t n) { r_.init(n); }
  void clear() { r_.clear(); }
  double push(double x) {
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    const std::int64_t n = r_.cap();
    double s = 0.0;
    for (std::int64_t i = 0; i < n; ++i) s += static_cast<double>(i + 1) * p[i];
    return s / (static_cast<double>(n) * static_cast<double>(n + 1) / 2.0);
  }
  sx::Ring r_;
};
// symmetric 4-point weighted average (1, 2, 2, 1) / 6 of the last four values
struct Swma4 {
  Swma4() { r_.init(4); }
  void clear() { r_.clear(); }
  double push(double x) {
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    return (p[0] + 2.0 * p[1] + 2.0 * p[2] + p[3]) / 6.0;
  }
  sx::Ring r_;
};
}  // namespace ix

// Relative strength index (Wilder): 100 avg_gain / (avg_gain + avg_loss), both Wilder-smoothed over n changes.
// A flat window (no gains and no losses) is NaN; only gains gives 100, only losses 0.
struct Rsi {
  SCRUB_IX_STREAM(1)
  explicit Rsi(std::int64_t n) : n_(n), bad_(n < 1) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!has_) { px_ = x; has_ = true; return NaN; }
    const double d = x - px_;
    px_ = x;
    const double g = d > 0.0 ? d : 0.0, l = d < 0.0 ? -d : 0.0, dn = static_cast<double>(n_);
    if (cnt_ < n_) {
      sg_ += g; sl_ += l;
      if (++cnt_ < n_) return NaN;
      ag_ = sg_ / dn; al_ = sl_ / dn;
    } else {
      ag_ = (ag_ * (dn - 1.0) + g) / dn;
      al_ = (al_ * (dn - 1.0) + l) / dn;
    }
    const double s = ag_ + al_;
    return s > 0.0 ? 100.0 * ag_ / s : NaN;
  }
  void reset() { has_ = false; cnt_ = 0; sg_ = sl_ = ag_ = al_ = px_ = 0.0; }
 private:
  std::int64_t n_; bool bad_; bool has_ = false; std::int64_t cnt_ = 0; double sg_ = 0.0, sl_ = 0.0, ag_ = 0.0, al_ = 0.0, px_ = 0.0;
};

// MACD line = EMA(fast) - EMA(slow); signal = EMA(signal) of the line; histogram = line - signal.
struct Macd {
  SCRUB_IX_STREAM(1)
  Macd(std::int64_t fast, std::int64_t slow, std::int64_t signal) : bad_(fast < 1 || slow < 1 || signal < 1) {
    f_.init(ix::ema_a(fast), fast); s_.init(ix::ema_a(slow), slow); g_.init(ix::ema_a(signal), signal);
  }
  ix::T3 push(double x) {
    if (bad_ || x != x) return ix::nan3();
    const double f = f_.push(x), s = s_.push(x);
    const double m = (f == f && s == s) ? f - s : NaN;
    const double sg = g_.push(m);
    return ix::T3{m, sg, (m == m && sg == sg) ? m - sg : NaN};
  }
  void reset() { f_.clear(); s_.clear(); g_.clear(); }
 private:
  bool bad_; sx::Smooth f_, s_, g_;
};
using MacdSignal = ix::Pick<Macd, 1>;
using MacdHist = ix::Pick<Macd, 2>;

struct MacdLine {
  SCRUB_IX_STREAM(1)
  MacdLine(std::int64_t fast, std::int64_t slow) : m_(fast, slow, 1) {}
  double push(double x) { return std::get<0>(m_.push(x)); }
  void reset() { m_.reset(); }
 private:
  Macd m_;
};

// Absolute price oscillator: EMA(fast) - EMA(slow).
struct Apo {
  SCRUB_IX_STREAM(1)
  Apo(std::int64_t fast, std::int64_t slow) : m_(fast, slow, 1) {}
  double push(double x) { return std::get<0>(m_.push(x)); }
  void reset() { m_.reset(); }
 private:
  Macd m_;
};

// Percentage price oscillator: 100 (EMA(fast) - EMA(slow)) / EMA(slow).
struct Ppo {
  SCRUB_IX_STREAM(1)
  Ppo(std::int64_t fast, std::int64_t slow) : bad_(fast < 1 || slow < 1) { f_.init(ix::ema_a(fast), fast); s_.init(ix::ema_a(slow), slow); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    const double f = f_.push(x), s = s_.push(x);
    return (f == f && s == s && s != 0.0) ? 100.0 * (f - s) / s : NaN;
  }
  void reset() { f_.clear(); s_.clear(); }
 private:
  bool bad_; sx::Smooth f_, s_;
};

// PPO with a signal line (EMA of the PPO) and histogram: (ppo, signal, hist).
struct PpoFull {
  SCRUB_IX_STREAM(1)
  PpoFull(std::int64_t fast, std::int64_t slow, std::int64_t signal) : bad_(signal < 1), p_(fast, slow) { g_.init(ix::ema_a(signal), signal); }
  ix::T3 push(double x) {
    if (bad_ || x != x) return ix::nan3();
    const double p = p_.push(x), sg = g_.push(p);
    return ix::T3{p, sg, (p == p && sg == sg) ? p - sg : NaN};
  }
  void reset() { p_.reset(); g_.clear(); }
 private:
  bool bad_; Ppo p_; sx::Smooth g_;
};

// Raw stochastic %K: 100 (close - lowest low) / (highest high - lowest low) over n rows; NaN for a zero range.
struct StochK {
  SCRUB_IX_STREAM(3)
  explicit StochK(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double h, double l, double c) {
    if (bad_) return NaN;
    if (c != c) { h = NaN; l = NaN; }
    w_.push(h, l);
    if (!w_.valid()) return NaN;
    const double r = w_.hi() - w_.lo();
    return r > 0.0 ? 100.0 * (c - w_.lo()) / r : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

// Fast stochastic: (%K over k rows, %D = SMA(%K, d)).
struct StochFast {
  SCRUB_IX_STREAM(3)
  StochFast(std::int64_t k, std::int64_t d) : k_(k), d_(d), bad_(d < 1), s_(k) { a_.init(d); }
  ix::T2 push(double h, double l, double c) {
    const double r = s_.push(h, l, c);
    if (bad_) return ix::nan2();
    return ix::T2{r, a_.push(r)};
  }
  void reset() { s_.reset(); a_.clear(); }
  std::int64_t memory_rows() const { return k_ + d_ - 1; }
 private:
  std::int64_t k_, d_; bool bad_; StochK s_; ix::Avg a_;
};

// Slow stochastic: (%K = SMA(raw %K, smooth), %D = SMA(%K, d)).
struct Stochastic {
  SCRUB_IX_STREAM(3)
  Stochastic(std::int64_t k, std::int64_t smooth = 3, std::int64_t d = 3) : k_(k), sm_(smooth), d_(d), bad_(smooth < 1 || d < 1), s_(k) { a_.init(smooth); b_.init(d); }
  ix::T2 push(double h, double l, double c) {
    const double r = s_.push(h, l, c);
    if (bad_) return ix::nan2();
    const double sk = a_.push(r);
    return ix::T2{sk, b_.push(sk)};
  }
  void reset() { s_.reset(); a_.clear(); b_.clear(); }
  std::int64_t memory_rows() const { return k_ + sm_ + d_ - 2; }
 private:
  std::int64_t k_, sm_, d_; bool bad_; StochK s_; ix::Avg a_, b_;
};
using StochSlowK = ix::Pick<Stochastic, 0>;
using StochSlowD = ix::Pick<Stochastic, 1>;

// Stochastic oscillator applied to the RSI: 100 (RSI - lowest RSI) / (highest RSI - lowest RSI) over stoch_n rows.
struct StochRsiRaw {
  SCRUB_IX_STREAM(1)
  StochRsiRaw(std::int64_t rsi_n, std::int64_t stoch_n) : bad_(stoch_n < 1), r_(rsi_n) { w_.init(stoch_n); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    const double r = r_.push(x);
    w_.push(r, r);
    if (!w_.valid()) return NaN;
    const double rg = w_.hi() - w_.lo();
    return rg > 0.0 ? 100.0 * (r - w_.lo()) / rg : NaN;
  }
  void reset() { r_.reset(); w_.clear(); }
 private:
  bool bad_; Rsi r_; sx::WinExt w_;
};

// Stochastic RSI with smoothing: (%K = SMA(raw, k), %D = SMA(%K, d)), scale 0..100.
struct StochRsi {
  SCRUB_IX_STREAM(1)
  StochRsi(std::int64_t rsi_n, std::int64_t stoch_n, std::int64_t k = 3, std::int64_t d = 3) : bad_(k < 1 || d < 1), s_(rsi_n, stoch_n) { a_.init(k); b_.init(d); }
  ix::T2 push(double x) {
    if (bad_ || x != x) return ix::nan2();
    const double sk = a_.push(s_.push(x));
    return ix::T2{sk, b_.push(sk)};
  }
  void reset() { s_.reset(); a_.clear(); b_.clear(); }
 private:
  bool bad_; StochRsiRaw s_; ix::Avg a_, b_;
};

// Williams %R: -100 (highest high - close) / (highest high - lowest low) over n rows.
struct WilliamsR {
  SCRUB_IX_STREAM(3)
  explicit WilliamsR(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double h, double l, double c) {
    if (bad_) return NaN;
    if (c != c) { h = NaN; l = NaN; }
    w_.push(h, l);
    if (!w_.valid()) return NaN;
    const double r = w_.hi() - w_.lo();
    return r > 0.0 ? -100.0 * (w_.hi() - c) / r : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

// Commodity channel index: (TP - SMA(TP)) / (0.015 mean absolute deviation) with TP = (H + L + C) / 3; flat window = 0.
struct Cci {
  SCRUB_IX_STREAM(3)
  explicit Cci(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double h, double l, double c) {
    const double tp = (h + l + c) / 3.0;
    if (bad_) return NaN;
    w_.push(tp);
    if (!w_.valid()) return NaN;
    const double m = w_.mean();
    const double* p = w_.ring().data();
    double s = 0.0;
    for (std::int64_t i = 0; i < n_; ++i) s += std::fabs(p[i] - m);
    const double md = s / static_cast<double>(n_);
    return md > 0.0 ? (tp - m) / (0.015 * md) : 0.0;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_;
};

// Momentum: x - x[n rows ago].
struct Momentum {
  SCRUB_IX_STREAM(1)
  explicit Momentum(std::int64_t n) : n_(n), bad_(n < 1) { d_.init(n); }
  double push(double x) { const double o = d_.push(x); return bad_ ? NaN : x - o; }
  void reset() { d_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; ix::Delay d_;
};

// TRIX: 1-row percentage change of the triple-smoothed EMA(n).
struct Trix {
  SCRUB_IX_STREAM(1)
  explicit Trix(std::int64_t n) : bad_(n < 1) { const double a = ix::ema_a(n); a_.init(a, n); b_.init(a, n); c_.init(a, n); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    const double e3 = c_.push(b_.push(a_.push(x)));
    if (e3 != e3) return NaN;
    const double r = (p_ == p_) ? ix::roc_pct(e3, p_) : NaN;
    p_ = e3;
    return r;
  }
  void reset() { a_.clear(); b_.clear(); c_.clear(); p_ = NaN; }
 private:
  bool bad_; sx::Smooth a_, b_, c_; double p_ = NaN;
};

// Ultimate oscillator (Williams): 100 (4 A1 + 2 A2 + A3) / 7, A_k = sum(buying pressure) / sum(true range) over p_k rows.
struct UltimateOscillator {
  SCRUB_IX_STREAM(3)
  UltimateOscillator(std::int64_t p1 = 7, std::int64_t p2 = 14, std::int64_t p3 = 28) : bad_(p1 < 1 || p2 < 1 || p3 < 1) {
    const std::int64_t p[3] = {p1, p2, p3};
    for (int i = 0; i < 3; ++i) { b_[i].init(p[i]); t_[i].init(p[i]); }
    mem_ = (p1 > p2 ? p1 : p2) > p3 ? (p1 > p2 ? p1 : p2) : p3;
  }
  double push(double h, double l, double c) {
    const double pc = pc_;
    pc_ = c;
    double bp = NaN, tr = NaN;
    if (h == h && l == l && c == c && pc == pc) {
      const double lo = l < pc ? l : pc, hi = h > pc ? h : pc;
      bp = c - lo; tr = hi - lo;
    }
    if (bad_) return NaN;
    for (int i = 0; i < 3; ++i) { b_[i].push(bp); t_[i].push(tr); }
    double a[3];
    for (int i = 0; i < 3; ++i) {
      if (!b_[i].valid() || !t_[i].valid() || t_[i].sum() <= 0.0) return NaN;
      a[i] = b_[i].sum() / t_[i].sum();
    }
    return 100.0 * (4.0 * a[0] + 2.0 * a[1] + a[2]) / 7.0;
  }
  void reset() { for (int i = 0; i < 3; ++i) { b_[i].clear(); t_[i].clear(); } pc_ = NaN; }
  std::int64_t memory_rows() const { return mem_ + 1; }
 private:
  bool bad_; std::int64_t mem_ = 1; sx::WinSum b_[3], t_[3]; double pc_ = NaN;
};

// Awesome oscillator: SMA(median price, fast) - SMA(median price, slow).
struct AwesomeOscillator {
  SCRUB_IX_STREAM(2)
  AwesomeOscillator(std::int64_t fast = 5, std::int64_t slow = 34) : mem_(fast > slow ? fast : slow), bad_(fast < 1 || slow < 1) { f_.init(fast); s_.init(slow); }
  double push(double h, double l) {
    const double m = 0.5 * (h + l), f = f_.push(m), s = s_.push(m);
    return bad_ ? NaN : f - s;
  }
  void reset() { f_.clear(); s_.clear(); }
  std::int64_t memory_rows() const { return mem_; }
 private:
  std::int64_t mem_; bool bad_; ix::Avg f_, s_;
};

// Accelerator oscillator (Williams): AO - SMA(AO, smooth).
struct AcceleratorOscillator {
  SCRUB_IX_STREAM(2)
  AcceleratorOscillator(std::int64_t fast = 5, std::int64_t slow = 34, std::int64_t smooth = 5) : mem_((fast > slow ? fast : slow) + smooth - 1), bad_(smooth < 1), ao_(fast, slow) { a_.init(smooth); }
  double push(double h, double l) {
    const double ao = ao_.push(h, l), s = a_.push(ao);
    return bad_ ? NaN : ao - s;
  }
  void reset() { ao_.reset(); a_.clear(); }
  std::int64_t memory_rows() const { return mem_; }
 private:
  std::int64_t mem_; bool bad_; AwesomeOscillator ao_; ix::Avg a_;
};

// Chande momentum oscillator: 100 (sum of gains - sum of losses) / (sum of gains + sum of losses) over n changes
// (plain sums, not Wilder smoothing as in TA-Lib).
struct Cmo {
  SCRUB_IX_STREAM(1)
  explicit Cmo(std::int64_t n) : n_(n), bad_(n < 1) { g_.init(n); l_.init(n); }
  double push(double x) {
    const double d = x - px_;
    px_ = x;
    if (bad_) return NaN;
    g_.push(d != d ? NaN : (d > 0.0 ? d : 0.0));
    l_.push(d != d ? NaN : (d < 0.0 ? -d : 0.0));
    if (!g_.valid() || !l_.valid()) return NaN;
    const double s = g_.sum() + l_.sum();
    return s > 0.0 ? 100.0 * (g_.sum() - l_.sum()) / s : NaN;
  }
  void reset() { g_.clear(); l_.clear(); px_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum g_, l_; double px_ = NaN;
};

// Detrended price oscillator: x[n / 2 + 1 rows ago] - SMA(x, n).
struct Dpo {
  SCRUB_IX_STREAM(1)
  explicit Dpo(std::int64_t n) : n_(n), bad_(n < 1), sh_(n / 2 + 1) { d_.init(sh_); a_.init(n); }
  double push(double x) {
    const double lag = d_.push(x), m = a_.push(x);
    return bad_ ? NaN : lag - m;
  }
  void reset() { d_.clear(); a_.clear(); }
  std::int64_t memory_rows() const { return n_ > sh_ + 1 ? n_ : sh_ + 1; }
 private:
  std::int64_t n_; bool bad_; std::int64_t sh_; ix::Delay d_; ix::Avg a_;
};

// Know sure thing (Pring): sum_k k * SMA(ROC(r_k), s_k) for k = 1..4, and its SMA(signal): (kst, signal).
struct Kst {
  SCRUB_IX_STREAM(1)
  Kst(std::int64_t r1, std::int64_t r2, std::int64_t r3, std::int64_t r4, std::int64_t s1, std::int64_t s2, std::int64_t s3, std::int64_t s4, std::int64_t signal)
      : bad_(r1 < 1 || r2 < 1 || r3 < 1 || r4 < 1 || s1 < 1 || s2 < 1 || s3 < 1 || s4 < 1 || signal < 1) {
    const std::int64_t r[4] = {r1, r2, r3, r4}, s[4] = {s1, s2, s3, s4};
    mem_ = 0;
    for (int i = 0; i < 4; ++i) { d_[i].init(r[i]); a_[i].init(s[i]); if (r[i] + s[i] > mem_) mem_ = r[i] + s[i]; }
    g_.init(signal);
    mem_ += signal - 1;
  }
  ix::T2 push(double x) {
    double k = 0.0;
    for (int i = 0; i < 4; ++i) k += static_cast<double>(i + 1) * a_[i].push(ix::roc_pct(x, d_[i].push(x)));
    if (bad_) return ix::nan2();
    return ix::T2{k, g_.push(k)};
  }
  void reset() { for (int i = 0; i < 4; ++i) { d_[i].clear(); a_[i].clear(); } g_.clear(); }
  std::int64_t memory_rows() const { return mem_; }
 private:
  bool bad_; std::int64_t mem_ = 1; ix::Delay d_[4]; ix::Avg a_[4]; ix::Avg g_;
};

// True strength index: 100 EMA(EMA(mom, long), short) / EMA(EMA(|mom|, long), short) with mom = 1-row change;
// (tsi, signal = EMA(tsi, signal)).
struct Tsi {
  SCRUB_IX_STREAM(1)
  Tsi(std::int64_t lng, std::int64_t shrt, std::int64_t signal) : bad_(lng < 1 || shrt < 1 || signal < 1) {
    e1_.init(ix::ema_a(lng), lng); e2_.init(ix::ema_a(shrt), shrt); f1_.init(ix::ema_a(lng), lng); f2_.init(ix::ema_a(shrt), shrt); g_.init(ix::ema_a(signal), signal);
  }
  ix::T2 push(double x) {
    if (bad_ || x != x) return ix::nan2();
    if (!has_) { px_ = x; has_ = true; return ix::nan2(); }
    const double m = x - px_;
    px_ = x;
    const double b = e2_.push(e1_.push(m)), d = f2_.push(f1_.push(std::fabs(m)));
    const double t = (b == b && d == d && d != 0.0) ? 100.0 * b / d : NaN;
    return ix::T2{t, g_.push(t)};
  }
  void reset() { e1_.clear(); e2_.clear(); f1_.clear(); f2_.clear(); g_.clear(); has_ = false; px_ = 0.0; }
 private:
  bool bad_; sx::Smooth e1_, e2_, f1_, f2_, g_; bool has_ = false; double px_ = 0.0;
};

// Relative volatility index (Dorsey): 100 U / (U + D), U and D the EMA(smooth) of the n-row population standard
// deviation on up rows and down rows respectively (unchanged rows count for neither).
struct Rvi {
  SCRUB_IX_STREAM(1)
  Rvi(std::int64_t n = 10, std::int64_t smooth = 14) : bad_(n < 1 || smooth < 1) { w_.init(n); u_.init(ix::ema_a(smooth), smooth); d_.init(ix::ema_a(smooth), smooth); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    w_.push(x);
    const double sd = w_.valid() ? std::sqrt(w_.var(0)) : NaN;
    double up = NaN, dn = NaN;
    if (has_ && sd == sd) { up = x > px_ ? sd : 0.0; dn = x < px_ ? sd : 0.0; }
    px_ = x; has_ = true;
    const double u = u_.push(up), d = d_.push(dn), s = u + d;
    return (u == u && d == d && s > 0.0) ? 100.0 * u / s : NaN;
  }
  void reset() { w_.clear(); u_.clear(); d_.clear(); has_ = false; px_ = 0.0; }
 private:
  bool bad_; sx::Win1 w_; sx::Smooth u_, d_; bool has_ = false; double px_ = 0.0;
};

// Relative vigor index: SMA(SWMA(close - open), n) / SMA(SWMA(high - low), n) and its SWMA signal: (rvgi, signal).
struct Rvgi {
  SCRUB_IX_STREAM(4)
  explicit Rvgi(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); b_.init(n); }
  ix::T2 push(double o, double h, double l, double c) {
    const double na = a_.push(p_.push(c - o)), nb = b_.push(q_.push(h - l));
    if (bad_) return ix::nan2();
    const double r = (na == na && nb == nb && nb != 0.0) ? na / nb : NaN;
    return ix::T2{r, s_.push(r)};
  }
  void reset() { a_.clear(); b_.clear(); p_.clear(); q_.clear(); s_.clear(); }
  std::int64_t memory_rows() const { return n_ + 6; }
 private:
  std::int64_t n_; bool bad_; ix::Avg a_, b_; ix::Swma4 p_, q_, s_;
};

// Signed run length of consecutive up (+1, +2, ...) or down (-1, -2, ...) closes; 0 when unchanged. NaN on row 0.
struct UpDownStreak {
  SCRUB_IX_STREAM(1)
  UpDownStreak() = default;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_) { px_ = x; has_ = true; return NaN; }
    run_ = x > px_ ? (run_ > 0.0 ? run_ + 1.0 : 1.0) : (x < px_ ? (run_ < 0.0 ? run_ - 1.0 : -1.0) : 0.0);
    px_ = x;
    return run_;
  }
  void reset() { has_ = false; run_ = 0.0; px_ = 0.0; }
 private:
  bool has_ = false; double run_ = 0.0, px_ = 0.0;
};

// RSI of the up/down streak length (Connors streak component).
struct StreakRsi {
  SCRUB_IX_STREAM(1)
  explicit StreakRsi(std::int64_t n) : r_(n) {}
  double push(double x) {
    if (x != x) return NaN;
    const double s = st_.push(x);
    return s == s ? r_.push(s) : NaN;
  }
  void reset() { st_.reset(); r_.reset(); }
 private:
  UpDownStreak st_; Rsi r_;
};

// Percent rank of the 1-row percentage change among the previous n changes: 100 * count(previous <= current) / n.
struct RocPercentRank {
  SCRUB_IX_STREAM(1)
  explicit RocPercentRank(std::int64_t n) : n_(n), bad_(n < 1) { r_.init(n + 1); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    const double roc = has_ ? ix::roc_pct(x, px_) : NaN;
    px_ = x; has_ = true;
    if (roc != roc) return NaN;
    r_.push(roc);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    std::int64_t c = 0;
    for (std::int64_t i = 0; i < n_; ++i) if (p[i] <= p[n_]) ++c;
    return 100.0 * static_cast<double>(c) / static_cast<double>(n_);
  }
  void reset() { r_.clear(); has_ = false; px_ = 0.0; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_; bool has_ = false; double px_ = 0.0;
};

// Connors RSI: (RSI(x, rsi_n) + RSI(streak, streak_n) + percent rank of the 1-row ROC over rank_n rows) / 3.
struct ConnorsRsi {
  SCRUB_IX_STREAM(1)
  ConnorsRsi(std::int64_t rsi_n = 3, std::int64_t streak_n = 2, std::int64_t rank_n = 100) : a_(rsi_n), b_(streak_n), c_(rank_n) {}
  double push(double x) {
    if (x != x) return NaN;
    const double a = a_.push(x), b = b_.push(x), c = c_.push(x);
    return (a == a && b == b && c == c) ? (a + b + c) / 3.0 : NaN;
  }
  void reset() { a_.reset(); b_.reset(); c_.reset(); }
 private:
  Rsi a_; StreakRsi b_; RocPercentRank c_;
};

// Balance of power: (close - open) / (high - low); 0 when the bar has no range.
inline double bop(double o, double h, double l, double c) {
  if (o != o || c != c) return NaN;
  const double r = h - l;
  return r != 0.0 ? (c - o) / r : 0.0;
}

// SMA of the balance of power over n rows.
struct BopSmooth {
  SCRUB_IX_STREAM(4)
  explicit BopSmooth(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); }
  double push(double o, double h, double l, double c) { const double v = bop(o, h, l, c); return bad_ ? NaN : a_.push(v); }
  void reset() { a_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; ix::Avg a_;
};

// Internal bar strength: (close - low) / (high - low); NaN for a zero-range bar.
inline double ibs(double h, double l, double c) {
  const double r = h - l;
  return r > 0.0 ? (c - l) / r : NaN;
}

// Ehlers Fisher transform of the median price (TradingView/Pine formulation): (fisher, trigger = previous fisher).
struct EhlersFisher {
  SCRUB_IX_STREAM(2)
  explicit EhlersFisher(std::int64_t n) : bad_(n < 1) { w_.init(n); }
  ix::T2 push(double h, double l) {
    if (bad_ || h != h || l != l) return ix::nan2();
    const double m = 0.5 * (h + l);
    w_.push(m, m);
    if (!w_.valid()) return ix::nan2();
    double rg = w_.hi() - w_.lo();
    if (rg < 0.001) rg = 0.001;
    double v = 0.66 * ((m - w_.lo()) / rg - 0.5) + 0.67 * v_;
    v = v > 0.99 ? 0.999 : (v < -0.99 ? -0.999 : v);
    double d = 1.0 - v;
    if (d < 0.001) d = 0.001;
    const double f = 0.5 * std::log((1.0 + v) / d) + 0.5 * f_;
    const double trig = have_ ? f_ : NaN;
    v_ = v; f_ = f; have_ = true;
    return ix::T2{f, trig};
  }
  void reset() { w_.clear(); v_ = f_ = 0.0; have_ = false; }
 private:
  bool bad_; sx::WinExt w_; double v_ = 0.0, f_ = 0.0; bool have_ = false;
};

// Coppock curve: WMA(wma_n) of ROC(long) + ROC(short), ROC in percent.
struct Coppock {
  SCRUB_IX_STREAM(1)
  Coppock(std::int64_t lng = 14, std::int64_t shrt = 11, std::int64_t wma_n = 10) : mem_((lng > shrt ? lng : shrt) + wma_n), bad_(lng < 1 || shrt < 1 || wma_n < 1) { a_.init(lng); b_.init(shrt); w_.init(wma_n); }
  double push(double x) {
    const double s = ix::roc_pct(x, a_.push(x)) + ix::roc_pct(x, b_.push(x));
    return bad_ ? NaN : w_.push(s);
  }
  void reset() { a_.clear(); b_.clear(); w_.clear(); }
  std::int64_t memory_rows() const { return mem_; }
 private:
  std::int64_t mem_; bool bad_; ix::Delay a_, b_; ix::WmaLin w_;
};

// Elder ray: (bull power = high - EMA(close, n), bear power = low - EMA(close, n)).
struct ElderRay {
  SCRUB_IX_STREAM(3)
  explicit ElderRay(std::int64_t n = 13) : bad_(n < 1) { e_.init(ix::ema_a(n), n); }
  ix::T2 push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return ix::nan2();
    const double e = e_.push(c);
    return e == e ? ix::T2{h - e, l - e} : ix::nan2();
  }
  void reset() { e_.clear(); }
 private:
  bool bad_; sx::Smooth e_;
};
using BullPower = ix::Pick<ElderRay, 0>;
using BearPower = ix::Pick<ElderRay, 1>;

// Qstick: SMA(close - open, n).
struct Qstick {
  SCRUB_IX_STREAM(2)
  explicit Qstick(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); }
  double push(double o, double c) { const double v = a_.push(c - o); return bad_ ? NaN : v; }
  void reset() { a_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; ix::Avg a_;
};

// Vortex indicator: (VI+, VI-) = (sum |H - prev L|, sum |L - prev H|) / sum(true range) over n rows.
struct Vortex {
  SCRUB_IX_STREAM(3)
  explicit Vortex(std::int64_t n) : n_(n), bad_(n < 1) { p_.init(n); m_.init(n); t_.init(n); }
  ix::T2 push(double h, double l, double c) {
    const double vp = std::fabs(h - pl_), vm = std::fabs(l - ph_), tr = ix::tr_of(h, l, pc_);
    ph_ = h; pl_ = l; pc_ = c;
    if (bad_) return ix::nan2();
    p_.push(vp); m_.push(vm); t_.push(tr);
    if (!p_.valid() || !m_.valid() || !t_.valid() || !(t_.sum() > 0.0)) return ix::nan2();
    return ix::T2{p_.sum() / t_.sum(), m_.sum() / t_.sum()};
  }
  void reset() { p_.clear(); m_.clear(); t_.clear(); ph_ = pl_ = pc_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum p_, m_, t_; double ph_ = NaN, pl_ = NaN, pc_ = NaN;
};
using VortexPlus = ix::Pick<Vortex, 0>;
using VortexMinus = ix::Pick<Vortex, 1>;

// Aroon (TA-Lib): 100 (n - rows since the highest high of the last n + 1 rows) / n, likewise for the lowest low:
// (up, down). Ties pick the most recent row.
struct Aroon {
  SCRUB_IX_STREAM(2)
  explicit Aroon(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n + 1); }
  ix::T2 push(double h, double l) {
    if (bad_) return ix::nan2();
    w_.push(h, l);
    if (!w_.valid()) return ix::nan2();
    const double dn = static_cast<double>(n_);
    return ix::T2{100.0 * (dn - static_cast<double>(w_.hi_ago())) / dn, 100.0 * (dn - static_cast<double>(w_.lo_ago())) / dn};
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

struct AroonUp {
  SCRUB_IX_STREAM(1)
  explicit AroonUp(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n + 1, true); }
  double push(double h) {
    if (bad_) return NaN;
    w_.push(h);
    return w_.valid() ? 100.0 * (static_cast<double>(n_) - static_cast<double>(w_.ago())) / static_cast<double>(n_) : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct AroonDown {
  SCRUB_IX_STREAM(1)
  explicit AroonDown(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n + 1, false); }
  double push(double l) {
    if (bad_) return NaN;
    w_.push(l);
    return w_.valid() ? 100.0 * (static_cast<double>(n_) - static_cast<double>(w_.ago())) / static_cast<double>(n_) : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct AroonOscillator {
  SCRUB_IX_STREAM(2)
  explicit AroonOscillator(std::int64_t n) : a_(n) {}
  double push(double h, double l) { const auto [u, d] = a_.push(h, l); return u - d; }
  void reset() { a_.reset(); }
  std::int64_t memory_rows() const { return a_.memory_rows(); }
 private:
  Aroon a_;
};

// Choppiness index: 100 log10(sum of true range over n / (highest high - lowest low)) / log10(n).
struct ChoppinessIndex {
  SCRUB_IX_STREAM(3)
  explicit ChoppinessIndex(std::int64_t n) : n_(n), bad_(n < 2) { s_.init(n); w_.init(n); }
  double push(double h, double l, double c) {
    const double t = t_.push(h, l, c);
    if (bad_) return NaN;
    s_.push(t);
    w_.push(h, l);
    if (!s_.valid() || !w_.valid()) return NaN;
    const double r = w_.hi() - w_.lo(), s = s_.sum();
    return (r > 0.0 && s > 0.0) ? 100.0 * std::log10(s / r) / std::log10(static_cast<double>(n_)) : NaN;
  }
  void reset() { s_.clear(); w_.clear(); t_.reset(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum s_; sx::WinExt w_; TrueRange t_;
};

// Mass index (Dorsey): sum over sum_n rows of EMA(high - low, ema_n) / EMA(EMA(high - low, ema_n), ema_n).
struct MassIndex {
  SCRUB_IX_STREAM(2)
  MassIndex(std::int64_t ema_n = 9, std::int64_t sum_n = 25) : bad_(ema_n < 1 || sum_n < 1) { a_.init(ix::ema_a(ema_n), ema_n); b_.init(ix::ema_a(ema_n), ema_n); s_.init(sum_n); }
  double push(double h, double l) {
    if (bad_ || h != h || l != l) return NaN;
    const double e1 = a_.push(h - l), e2 = b_.push(e1);
    s_.push((e2 == e2 && e2 != 0.0) ? e1 / e2 : NaN);
    return s_.valid() ? s_.sum() : NaN;
  }
  void reset() { a_.clear(); b_.clear(); s_.clear(); }
 private:
  bool bad_; sx::Smooth a_, b_; sx::WinSum s_;
};

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
