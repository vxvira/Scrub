// Volume indicators as stream classes: OBV, accumulation/distribution, Chaikin money flow and oscillator, MFI, VWAP
// family, force index, ease of movement, VPT, NVI/PVI, volume oscillator, Klinger, relative volume, Williams AD
// (see streams.hpp for the class contract and the NaN policy). Cumulative and EMA-based classes are recursive: a NaN
// input row gives NaN and is skipped. Windowed ones (CMF, MFI, rolling VWAP, ...) give NaN while the window holds a NaN.
// EMAs are seeded with the SMA of their first n valid inputs. 0/0 results are NaN.
#pragma once
#include "indicators_vol.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace ix {
// close location value ((C - L) - (H - C)) / (H - L); 0 for a zero-range bar, NaN when an input is NaN
inline double clv(double h, double l, double c) {
  if (h != h || l != l || c != c) return NaN;
  const double t = h - l;
  return t > 0.0 ? ((c - l) - (h - c)) / t : 0.0;
}
inline double tp3(double h, double l, double c) { return (h + l + c) / 3.0; }
}  // namespace ix

// On-balance volume: running sum of +volume on up closes and -volume on down closes; the first row is its volume (TA-Lib).
struct Obv {
  SCRUB_IX_STREAM(2)
  Obv() = default;
  double push(double c, double v) {
    if (c != c || v != v) return NaN;
    if (!has_) { has_ = true; obv_ = v; pc_ = c; return obv_; }
    if (c > pc_) obv_ += v; else if (c < pc_) obv_ -= v;
    pc_ = c;
    return obv_;
  }
  void reset() { has_ = false; obv_ = pc_ = 0.0; }
 private:
  bool has_ = false; double obv_ = 0.0, pc_ = 0.0;
};

// Accumulation/distribution line: running sum of CLV * volume.
struct AdLine {
  SCRUB_IX_STREAM(4)
  AdLine() = default;
  double push(double h, double l, double c, double v) {
    if (h != h || l != l || c != c || v != v) return NaN;
    ad_ += ix::clv(h, l, c) * v;
    return ad_;
  }
  void reset() { ad_ = 0.0; }
 private:
  double ad_ = 0.0;
};

// Chaikin money flow: sum(CLV * volume) / sum(volume) over n rows.
struct ChaikinMoneyFlow {
  SCRUB_IX_STREAM(4)
  explicit ChaikinMoneyFlow(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); b_.init(n); }
  double push(double h, double l, double c, double v) {
    if (bad_) return NaN;
    const double m = ix::clv(h, l, c) * v;
    a_.push(m); b_.push(v);
    if (!a_.valid() || !b_.valid() || b_.sum() == 0.0) return NaN;
    return a_.sum() / b_.sum();
  }
  void reset() { a_.clear(); b_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum a_, b_;
};

// Chaikin oscillator: EMA(AD line, fast) - EMA(AD line, slow).
struct ChaikinOscillator {
  SCRUB_IX_STREAM(4)
  ChaikinOscillator(std::int64_t fast = 3, std::int64_t slow = 10) : bad_(fast < 1 || slow < 1) { f_.init(ix::ema_a(fast), fast); s_.init(ix::ema_a(slow), slow); }
  double push(double h, double l, double c, double v) {
    if (bad_) return NaN;
    const double ad = ad_.push(h, l, c, v);
    if (ad != ad) return NaN;
    const double f = f_.push(ad), s = s_.push(ad);
    return (f == f && s == s) ? f - s : NaN;
  }
  void reset() { ad_.reset(); f_.clear(); s_.clear(); }
 private:
  bool bad_; AdLine ad_; sx::Smooth f_, s_;
};

// Money flow index: 100 positive flow / (positive + negative flow) over n rows of typical price * volume.
struct Mfi {
  SCRUB_IX_STREAM(4)
  explicit Mfi(std::int64_t n) : n_(n), bad_(n < 1) { p_.init(n); q_.init(n); }
  double push(double h, double l, double c, double v) {
    const double tp = ix::tp3(h, l, c), fl = tp * v;
    const double pt = ptp_;
    ptp_ = tp;
    if (bad_) return NaN;
    const bool ok = (tp == tp && pt == pt && fl == fl);
    p_.push(ok ? (tp > pt ? fl : 0.0) : NaN);
    q_.push(ok ? (tp < pt ? fl : 0.0) : NaN);
    if (!p_.valid() || !q_.valid()) return NaN;
    const double s = p_.sum() + q_.sum();
    return s > 0.0 ? 100.0 * p_.sum() / s : NaN;
  }
  void reset() { p_.clear(); q_.clear(); ptp_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum p_, q_; double ptp_ = NaN;
};

// Cumulative VWAP of the typical price (H + L + C) / 3 from the first row.
struct Vwap {
  SCRUB_IX_STREAM(4)
  Vwap() = default;
  double push(double h, double l, double c, double v) {
    if (h != h || l != l || c != c || v != v) return NaN;
    pv_.add(ix::tp3(h, l, c) * v); vv_.add(v);
    return vv_.value() > 0.0 ? pv_.value() / vv_.value() : NaN;
  }
  void reset() { pv_.clear(); vv_.clear(); }
 private:
  sx::KSum pv_, vv_;
};

// Cumulative volume-weighted average of any price series.
struct VwapPrice {
  SCRUB_IX_STREAM(2)
  VwapPrice() = default;
  double push(double x, double v) {
    if (x != x || v != v) return NaN;
    pv_.add(x * v); vv_.add(v);
    return vv_.value() > 0.0 ? pv_.value() / vv_.value() : NaN;
  }
  void reset() { pv_.clear(); vv_.clear(); }
 private:
  sx::KSum pv_, vv_;
};

// VWAP of the typical price that restarts on every row where the anchor flag is true (e.g. a new session).
struct VwapAnchored {
  SCRUB_IX_STREAM(5)
  VwapAnchored() = default;
  double push(double h, double l, double c, double v, double anchor) {
    if (h != h || l != l || c != c || v != v) return NaN;
    if (sx::flag(anchor)) { pv_.clear(); vv_.clear(); }
    pv_.add(ix::tp3(h, l, c) * v); vv_.add(v);
    return vv_.value() > 0.0 ? pv_.value() / vv_.value() : NaN;
  }
  void reset() { pv_.clear(); vv_.clear(); }
 private:
  sx::KSum pv_, vv_;
};

// Cumulative VWAP with bands at +/- k volume-weighted standard deviations of the typical price: (upper, middle = vwap, lower).
struct VwapBands {
  SCRUB_IX_STREAM(4)
  explicit VwapBands(double k = 1.0) : k_(k), bad_(k != k) {}
  ix::T3 push(double h, double l, double c, double v) {
    if (bad_ || h != h || l != l || c != c || v != v) return ix::nan3();
    const double tp = ix::tp3(h, l, c);
    w_ += v;
    if (!(w_ > 0.0)) return ix::nan3();
    const double d = tp - m_;
    m_ += d * v / w_;
    s_ += v * d * (tp - m_);
    const double var = s_ / w_, sd = std::sqrt(var > 0.0 ? var : 0.0);
    return ix::T3{m_ + k_ * sd, m_, m_ - k_ * sd};
  }
  void reset() { w_ = m_ = s_ = 0.0; }
 private:
  double k_; bool bad_; double w_ = 0.0, m_ = 0.0, s_ = 0.0;
};

// VWAP of the typical price over the last n rows: sum(TP * volume) / sum(volume).
struct RollingVwap {
  SCRUB_IX_STREAM(4)
  explicit RollingVwap(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); b_.init(n); }
  double push(double h, double l, double c, double v) {
    if (bad_) return NaN;
    a_.push(ix::tp3(h, l, c) * v); b_.push(v);
    return (a_.valid() && b_.valid() && b_.sum() > 0.0) ? a_.sum() / b_.sum() : NaN;
  }
  void reset() { a_.clear(); b_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum a_, b_;
};

// Elder force index: EMA(n) of (close - previous close) * volume. n = 1 gives the raw force.
struct ForceIndex {
  SCRUB_IX_STREAM(2)
  explicit ForceIndex(std::int64_t n = 13) : bad_(n < 1) { e_.init(ix::ema_a(n), n); }
  double push(double c, double v) {
    if (bad_ || c != c || v != v) return NaN;
    if (!has_) { pc_ = c; has_ = true; return NaN; }
    const double f = (c - pc_) * v;
    pc_ = c;
    return e_.push(f);
  }
  void reset() { e_.clear(); has_ = false; pc_ = 0.0; }
 private:
  bool bad_; sx::Smooth e_; bool has_ = false; double pc_ = 0.0;
};

// Ease of movement: SMA(n) of (midpoint move) * (high - low) * scale / volume.
struct EaseOfMovement {
  SCRUB_IX_STREAM(3)
  EaseOfMovement(std::int64_t n = 14, double scale = 10000.0) : n_(n), bad_(n < 1 || scale != scale), sc_(scale) { a_.init(n); }
  double push(double h, double l, double v) {
    const double mid = 0.5 * (h + l), dm = mid - pm_;
    pm_ = mid;
    if (bad_) return NaN;
    return a_.push(v != 0.0 ? dm * (h - l) * sc_ / v : NaN);
  }
  void reset() { a_.clear(); pm_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; double sc_; ix::Avg a_; double pm_ = NaN;
};

// Volume price trend: running sum of volume * (close - previous close) / previous close; starts at 0.
struct VolumePriceTrend {
  SCRUB_IX_STREAM(2)
  VolumePriceTrend() = default;
  double push(double c, double v) {
    if (c != c || v != v) return NaN;
    if (has_ && pc_ != 0.0) s_ += v * (c - pc_) / pc_;
    has_ = true; pc_ = c;
    return s_;
  }
  void reset() { has_ = false; s_ = pc_ = 0.0; }
 private:
  bool has_ = false; double s_ = 0.0, pc_ = 0.0;
};

// Negative volume index: starts at `start`; on rows where volume fell, it changes by the close's percentage change.
struct Nvi {
  SCRUB_IX_STREAM(2)
  explicit Nvi(double start = 1000.0) : st_(start), bad_(start != start), s_(start) {}
  double push(double c, double v) {
    if (bad_ || c != c || v != v) return NaN;
    if (has_ && v < pv_ && pc_ != 0.0) s_ += s_ * (c - pc_) / pc_;
    has_ = true; pc_ = c; pv_ = v;
    return s_;
  }
  void reset() { has_ = false; s_ = st_; pc_ = pv_ = 0.0; }
 private:
  double st_; bool bad_; double s_; bool has_ = false; double pc_ = 0.0, pv_ = 0.0;
};

// Positive volume index: like NVI but updated on rows where volume rose.
struct Pvi {
  SCRUB_IX_STREAM(2)
  explicit Pvi(double start = 1000.0) : st_(start), bad_(start != start), s_(start) {}
  double push(double c, double v) {
    if (bad_ || c != c || v != v) return NaN;
    if (has_ && v > pv_ && pc_ != 0.0) s_ += s_ * (c - pc_) / pc_;
    has_ = true; pc_ = c; pv_ = v;
    return s_;
  }
  void reset() { has_ = false; s_ = st_; pc_ = pv_ = 0.0; }
 private:
  double st_; bool bad_; double s_; bool has_ = false; double pc_ = 0.0, pv_ = 0.0;
};

// Volume oscillator: 100 (EMA(volume, fast) - EMA(volume, slow)) / EMA(volume, slow).
struct VolumeOscillator {
  SCRUB_IX_STREAM(1)
  VolumeOscillator(std::int64_t fast = 5, std::int64_t slow = 10) : bad_(fast < 1 || slow < 1) { f_.init(ix::ema_a(fast), fast); s_.init(ix::ema_a(slow), slow); }
  double push(double v) {
    if (bad_ || v != v) return NaN;
    const double f = f_.push(v), s = s_.push(v);
    return (f == f && s == s && s != 0.0) ? 100.0 * (f - s) / s : NaN;
  }
  void reset() { f_.clear(); s_.clear(); }
 private:
  bool bad_; sx::Smooth f_, s_;
};

// Klinger volume oscillator: (EMA(VF, fast) - EMA(VF, slow), EMA(signal) of it) with the volume force
// VF = volume * |2 dm / cm - 1| * trend * 100, dm = high - low, trend = +1 if (H + L + C) rose else -1,
// cm = cm_prev + dm while the trend persists, else dm_prev + dm.
struct Klinger {
  SCRUB_IX_STREAM(4)
  Klinger(std::int64_t fast = 34, std::int64_t slow = 55, std::int64_t signal = 13) : bad_(fast < 1 || slow < 1 || signal < 1) {
    f_.init(ix::ema_a(fast), fast); s_.init(ix::ema_a(slow), slow); g_.init(ix::ema_a(signal), signal);
  }
  ix::T2 push(double h, double l, double c, double v) {
    if (bad_ || h != h || l != l || c != c || v != v) return ix::nan2();
    const double hlc = h + l + c, dm = h - l;
    if (!has_) { phlc_ = hlc; pdm_ = dm; has_ = true; return ix::nan2(); }
    const double trend = hlc > phlc_ ? 1.0 : -1.0;
    const double cm = (have_tr_ && trend == ptrend_) ? cm_ + dm : pdm_ + dm;
    const double vf = v * std::fabs(2.0 * (cm != 0.0 ? dm / cm : 0.0) - 1.0) * trend * 100.0;
    phlc_ = hlc; pdm_ = dm; ptrend_ = trend; cm_ = cm; have_tr_ = true;
    const double f = f_.push(vf), s = s_.push(vf);
    const double k = (f == f && s == s) ? f - s : NaN;
    return ix::T2{k, g_.push(k)};
  }
  void reset() { f_.clear(); s_.clear(); g_.clear(); has_ = false; have_tr_ = false; }
 private:
  bool bad_; sx::Smooth f_, s_, g_; bool has_ = false, have_tr_ = false; double phlc_ = 0.0, pdm_ = 0.0, ptrend_ = 0.0, cm_ = 0.0;
};

// Relative volume: volume / SMA(volume, n).
struct RelativeVolume {
  SCRUB_IX_STREAM(1)
  explicit RelativeVolume(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); }
  double push(double v) {
    const double m = a_.push(v);
    return (!bad_ && m == m && m != 0.0) ? v / m : NaN;
  }
  void reset() { a_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; ix::Avg a_;
};

// Williams accumulation/distribution: running sum of (close - true low) on up closes and (close - true high) on down closes.
struct WilliamsAd {
  SCRUB_IX_STREAM(3)
  WilliamsAd() = default;
  double push(double h, double l, double c) {
    if (h != h || l != l || c != c) return NaN;
    if (has_) {
      if (c > pc_) s_ += c - (l < pc_ ? l : pc_);
      else if (c < pc_) s_ += c - (h > pc_ ? h : pc_);
    }
    has_ = true; pc_ = c;
    return s_;
  }
  void reset() { has_ = false; s_ = pc_ = 0.0; }
 private:
  bool has_ = false; double s_ = 0.0, pc_ = 0.0;
};

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
