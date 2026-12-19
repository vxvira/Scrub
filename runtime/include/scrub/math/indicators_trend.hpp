// Trend indicators as stream classes: ADX/DMI, Supertrend, Parabolic SAR, Ichimoku, regression channels, efficiency
// ratio, Chandelier exit, vertical horizontal filter and swing points (see streams.hpp for the class contract and the
// NaN policy). Conventions: Wilder smoothing as in TA-Lib (the first n - 1 directional movements are summed, smoothing
// starts on row n); ATR-based indicators start at row n (the first true range needs a previous close). Windowed classes
// give NaN while their window holds a NaN; recursive ones (ADX, Supertrend, SAR, ...) skip NaN rows.
#pragma once
#include "indicators_vol.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace ix {
using T5 = std::tuple<double, double, double, double, double>;
inline T5 nan5() { return T5{NaN, NaN, NaN, NaN, NaN}; }
}  // namespace ix

// Directional movement system (Wilder, TA-Lib seeding): (+DI, -DI, DX, ADX, ADXR). A zero true range or zero DI sum
// gives 0 (TA-Lib). First valid: +DI/-DI/DX at row n, ADX at row 2n - 1, ADXR at row 3n - 2.
struct AdxAll {
  SCRUB_IX_STREAM(3)
  explicit AdxAll(std::int64_t n) : n_(n), bad_(n < 1) { hist_.init(n); }
  ix::T5 push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return ix::nan5();
    if (!has_) { ph_ = h; pl_ = l; pc_ = c; has_ = true; return ix::nan5(); }
    const double up = h - ph_, dn = pl_ - l;
    const double pdm = (up > dn && up > 0.0) ? up : 0.0, mdm = (dn > up && dn > 0.0) ? dn : 0.0;
    const double tr = ix::tr_of(h, l, pc_);
    ph_ = h; pl_ = l; pc_ = c;
    const double dn_ = static_cast<double>(n_);
    if (cnt_ < n_ - 1) { sp_ += pdm; sm_ += mdm; st_ += tr; ++cnt_; return ix::nan5(); }
    sp_ = sp_ - sp_ / dn_ + pdm; sm_ = sm_ - sm_ / dn_ + mdm; st_ = st_ - st_ / dn_ + tr;
    const double pdi = st_ > 0.0 ? 100.0 * sp_ / st_ : 0.0, mdi = st_ > 0.0 ? 100.0 * sm_ / st_ : 0.0;
    const double s = pdi + mdi, dx = s > 0.0 ? 100.0 * std::fabs(pdi - mdi) / s : 0.0;
    if (dcnt_ < n_) {
      dsum_ += dx;
      if (++dcnt_ == n_) adx_ = dsum_ / dn_;
    } else {
      adx_ = (adx_ * (dn_ - 1.0) + dx) / dn_;
    }
    double adx = NaN, adxr = NaN;
    if (dcnt_ >= n_) {
      adx = adx_;
      hist_.push(adx);
      if (hist_.full()) adxr = 0.5 * (adx + hist_.oldest());
    }
    return ix::T5{pdi, mdi, dx, adx, adxr};
  }
  void reset() { has_ = false; cnt_ = dcnt_ = 0; sp_ = sm_ = st_ = dsum_ = adx_ = 0.0; hist_.clear(); }
 private:
  std::int64_t n_; bool bad_; bool has_ = false; std::int64_t cnt_ = 0, dcnt_ = 0;
  double ph_ = 0.0, pl_ = 0.0, pc_ = 0.0, sp_ = 0.0, sm_ = 0.0, st_ = 0.0, dsum_ = 0.0, adx_ = 0.0; sx::Ring hist_;
};
using PlusDi = ix::Pick<AdxAll, 0>;
using MinusDi = ix::Pick<AdxAll, 1>;
using Dx = ix::Pick<AdxAll, 2>;
using Adx = ix::Pick<AdxAll, 3>;
using Adxr = ix::Pick<AdxAll, 4>;

// (+DI, -DI, ADX) in one call.
struct Dmi {
  SCRUB_IX_STREAM(3)
  explicit Dmi(std::int64_t n) : a_(n) {}
  ix::T3 push(double h, double l, double c) {
    const auto [p, m, dx, adx, adxr] = a_.push(h, l, c);
    (void)dx; (void)adxr;
    return ix::T3{p, m, adx};
  }
  void reset() { a_.reset(); }
 private:
  AdxAll a_;
};

// Supertrend (TradingView formulation, Wilder ATR): (line, direction) with direction +1 = uptrend (line is the lower
// band) and -1 = downtrend (line is the upper band). The first valid row starts in a downtrend.
struct Supertrend {
  SCRUB_IX_STREAM(3)
  Supertrend(std::int64_t n = 10, double mult = 3.0) : bad_(n < 1 || mult != mult), m_(mult), a_(n) {}
  ix::T2 push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return ix::nan2();
    const double a = a_.push(h, l, c);
    if (a != a) return ix::nan2();
    const double mid = 0.5 * (h + l), ub = mid + m_ * a, lb = mid - m_ * a;
    double fub, flb, st, dir;
    if (!init_) {
      fub = ub; flb = lb; dir = -1.0; st = fub; init_ = true;
    } else {
      flb = (lb > flb_ || pc_ < flb_) ? lb : flb_;
      fub = (ub < fub_ || pc_ > fub_) ? ub : fub_;
      if (st_ == fub_) dir = c > fub ? 1.0 : -1.0;
      else dir = c < flb ? -1.0 : 1.0;
      st = dir > 0.0 ? flb : fub;
    }
    fub_ = fub; flb_ = flb; st_ = st; pc_ = c;
    return ix::T2{st, dir};
  }
  void reset() { a_.reset(); init_ = false; }
 private:
  bool bad_; double m_; Atr a_; bool init_ = false; double fub_ = 0.0, flb_ = 0.0, st_ = 0.0, pc_ = 0.0;
};
using SupertrendLine = ix::Pick<Supertrend, 0>;
using SupertrendDirection = ix::Pick<Supertrend, 1>;

// Parabolic SAR (Wilder, TA-Lib algorithm): acceleration factor starts at step, grows by step on every new extreme up
// to max_step. The initial direction comes from the first bar's minus DM. First valid at row 1.
struct ParabolicSar {
  SCRUB_IX_STREAM(2)
  ParabolicSar(double step = 0.02, double max_step = 0.2) : bad_(!(step > 0.0) || !(max_step > 0.0)), step_(step), max_(max_step) { if (step_ > max_) step_ = max_; }
  double push(double h, double l) {
    if (bad_ || h != h || l != l) return NaN;
    if (!has_) { ph_ = h; pl_ = l; has_ = true; return NaN; }
    if (!init_) {
      const double up = h - ph_, dn = pl_ - l;
      const double mdm = (dn > up && dn > 0.0) ? dn : 0.0;
      long_ = !(mdm > 0.0);
      if (long_) { ep_ = h; sar_ = pl_; } else { ep_ = l; sar_ = ph_; }
      af_ = step_;
      init_ = true;
    }
    const double nh = h, nl = l, prevh = ph_, prevl = pl_;
    double out;
    if (long_) {
      if (nl <= sar_) {
        long_ = false; sar_ = ep_;
        if (sar_ < prevh) sar_ = prevh;
        if (sar_ < nh) sar_ = nh;
        out = sar_;
        af_ = step_; ep_ = nl;
        sar_ = sar_ + af_ * (ep_ - sar_);
        if (sar_ < prevh) sar_ = prevh;
        if (sar_ < nh) sar_ = nh;
      } else {
        out = sar_;
        if (nh > ep_) { ep_ = nh; af_ += step_; if (af_ > max_) af_ = max_; }
        sar_ = sar_ + af_ * (ep_ - sar_);
        if (sar_ > prevl) sar_ = prevl;
        if (sar_ > nl) sar_ = nl;
      }
    } else {
      if (nh >= sar_) {
        long_ = true; sar_ = ep_;
        if (sar_ > prevl) sar_ = prevl;
        if (sar_ > nl) sar_ = nl;
        out = sar_;
        af_ = step_; ep_ = nh;
        sar_ = sar_ + af_ * (ep_ - sar_);
        if (sar_ > prevl) sar_ = prevl;
        if (sar_ > nl) sar_ = nl;
      } else {
        out = sar_;
        if (nl < ep_) { ep_ = nl; af_ += step_; if (af_ > max_) af_ = max_; }
        sar_ = sar_ + af_ * (ep_ - sar_);
        if (sar_ < prevh) sar_ = prevh;
        if (sar_ < nh) sar_ = nh;
      }
    }
    ph_ = h; pl_ = l;
    return out;
  }
  void reset() { has_ = false; init_ = false; }
 private:
  bool bad_; double step_, max_; bool has_ = false, init_ = false, long_ = true; double ph_ = 0.0, pl_ = 0.0, sar_ = 0.0, ep_ = 0.0, af_ = 0.0;
};

// Ichimoku Kinko Hyo: (tenkan-sen, kijun-sen, senkou span A, senkou span B) as drawn at the current row, i.e. the spans
// are computed from `displacement` rows ago. The chikou span (close shifted back) needs future rows and is omitted.
struct Ichimoku {
  SCRUB_IX_STREAM(2)
  Ichimoku(std::int64_t tenkan = 9, std::int64_t kijun = 26, std::int64_t senkou_b = 52, std::int64_t displacement = 26)
      : bad_(tenkan < 1 || kijun < 1 || senkou_b < 1 || displacement < 0) {
    t_.init(tenkan); k_.init(kijun); b_.init(senkou_b); da_.init(displacement < 0 ? 0 : displacement); db_.init(displacement < 0 ? 0 : displacement);
    const std::int64_t tk = tenkan > kijun ? tenkan : kijun, d = displacement < 0 ? 0 : displacement;
    mem_ = tenkan;
    if (tk + d > mem_) mem_ = tk + d;
    if (senkou_b + d > mem_) mem_ = senkou_b + d;
  }
  ix::T4 push(double h, double l) {
    if (bad_) return ix::nan4();
    t_.push(h, l); k_.push(h, l); b_.push(h, l);
    const double t = t_.valid() ? 0.5 * (t_.hi() + t_.lo()) : NaN, k = k_.valid() ? 0.5 * (k_.hi() + k_.lo()) : NaN;
    const double b = b_.valid() ? 0.5 * (b_.hi() + b_.lo()) : NaN;
    const double sa = da_.push((t == t && k == k) ? 0.5 * (t + k) : NaN), sb = db_.push(b);
    return ix::T4{t, k, sa, sb};
  }
  void reset() { t_.clear(); k_.clear(); b_.clear(); da_.clear(); db_.clear(); }
  std::int64_t memory_rows() const { return mem_; }
 private:
  bool bad_; std::int64_t mem_ = 1; sx::WinExt t_, k_, b_; ix::Delay da_, db_;
};
using IchimokuTenkan = ix::Pick<Ichimoku, 0>;
using IchimokuKijun = ix::Pick<Ichimoku, 1>;
using IchimokuSpanA = ix::Pick<Ichimoku, 2>;
using IchimokuSpanB = ix::Pick<Ichimoku, 3>;

// Slope of the n-row least-squares line expressed as an angle in degrees: atan(slope) * 180 / pi.
struct LinregAngle {
  SCRUB_IX_STREAM(1)
  explicit LinregAngle(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    return w_.valid() ? std::atan(w_.slope()) * (180.0 / 3.14159265358979323846) : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinReg w_;
};

// Linear regression channel: (upper, middle, lower) = fitted value at the current row +/- k * standard deviation of the
// residuals (ddof = 0) over the last n rows.
struct LinregChannel {
  SCRUB_IX_STREAM(1)
  LinregChannel(std::int64_t n, double k = 2.0) : n_(n), k_(k), bad_(n < 2 || k != k) { w_.init(n); }
  ix::T3 push(double x) {
    if (bad_) return ix::nan3();
    w_.push(x);
    if (!w_.valid()) return ix::nan3();
    const double mid = w_.forecast(0.0), sl = w_.slope();
    const double* p = w_.ring().data();
    double ss = 0.0;
    for (std::int64_t j = 0; j < n_; ++j) {
      const double e = p[j] - (mid - sl * static_cast<double>(n_ - 1 - j));
      ss += e * e;
    }
    const double sd = std::sqrt(ss / static_cast<double>(n_));
    return ix::T3{mid + k_ * sd, mid, mid - k_ * sd};
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double k_; bool bad_; sx::WinReg w_;
};

// Kaufman efficiency ratio: |x - x[n rows ago]| / sum of |1-row changes| over n rows (NaN for a flat window).
struct EfficiencyRatio {
  SCRUB_IX_STREAM(1)
  explicit EfficiencyRatio(std::int64_t n) : n_(n), bad_(n < 1) { d_.init(n); s_.init(n); }
  double push(double x) {
    const double lag = d_.push(x), ad = std::fabs(x - px_);
    px_ = x;
    if (bad_) return NaN;
    s_.push(ad);
    return (s_.valid() && lag == lag && s_.sum() > 0.0) ? std::fabs(x - lag) / s_.sum() : NaN;
  }
  void reset() { d_.clear(); s_.clear(); px_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; ix::Delay d_; sx::WinSum s_; double px_ = NaN;
};

// Chandelier exit: (long exit = highest high(n) - mult ATR(n), short exit = lowest low(n) + mult ATR(n)).
struct ChandelierExit {
  SCRUB_IX_STREAM(3)
  ChandelierExit(std::int64_t n = 22, double mult = 3.0) : bad_(n < 1 || mult != mult), m_(mult), a_(n) { w_.init(n); }
  ix::T2 push(double h, double l, double c) {
    if (bad_ || h != h || l != l || c != c) return ix::nan2();
    w_.push(h, l);
    const double a = a_.push(h, l, c);
    if (!w_.valid() || a != a) return ix::nan2();
    return ix::T2{w_.hi() - m_ * a, w_.lo() + m_ * a};
  }
  void reset() { w_.clear(); a_.reset(); }
 private:
  bool bad_; double m_; sx::WinExt w_; Atr a_;
};

// Vertical horizontal filter: (highest - lowest of n rows) / sum of |1-row changes| over n rows (NaN for a flat window).
struct Vhf {
  SCRUB_IX_STREAM(1)
  explicit Vhf(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); s_.init(n); }
  double push(double x) {
    const double ad = std::fabs(x - px_);
    px_ = x;
    if (bad_) return NaN;
    w_.push(x, x);
    s_.push(ad);
    return (w_.valid() && s_.valid() && s_.sum() > 0.0) ? (w_.hi() - w_.lo()) / s_.sum() : NaN;
  }
  void reset() { w_.clear(); s_.clear(); px_ = NaN; }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_; sx::WinSum s_; double px_ = NaN;
};

// Confirmed swing high: the price of the row `right` rows ago when it is strictly above the `left` rows before it and at
// least as high as the `right` rows after it; NaN on every other row. Needs no future data: it appears `right` rows late.
struct SwingHigh {
  SCRUB_IX_STREAM(1)
  SwingHigh(std::int64_t left, std::int64_t right) : n_(left + right + 1), l_(left), bad_(left < 0 || right < 0) { r_.init(n_); }
  double push(double x) {
    if (bad_) return NaN;
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    const double c = p[l_];
    for (std::int64_t i = 0; i < l_; ++i) if (!(p[i] < c)) return NaN;
    for (std::int64_t i = l_ + 1; i < n_; ++i) if (!(p[i] <= c)) return NaN;
    return c;
  }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, l_; bool bad_; sx::Ring r_;
};

// Confirmed swing low: mirror image of swing_high (strictly below the left rows, at most the right rows).
struct SwingLow {
  SCRUB_IX_STREAM(1)
  SwingLow(std::int64_t left, std::int64_t right) : n_(left + right + 1), l_(left), bad_(left < 0 || right < 0) { r_.init(n_); }
  double push(double x) {
    if (bad_) return NaN;
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    const double c = p[l_];
    for (std::int64_t i = 0; i < l_; ++i) if (!(p[i] > c)) return NaN;
    for (std::int64_t i = l_ + 1; i < n_; ++i) if (!(p[i] >= c)) return NaN;
    return c;
  }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, l_; bool bad_; sx::Ring r_;
};

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
