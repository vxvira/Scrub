// Moving averages and smoothing filters as stream classes (see streams.hpp for the class contract and NaN policy).
// Conventions: ema/dema/tema/t3/smma are seeded with the SMA of their first n valid inputs (TA-Lib convention);
// windowed averages (sma, wma, hma, vwma, alma, ...) give NaN while their window contains a NaN; recursive ones
// skip NaN rows. IIR filters (gaussian, butterworth, supersmoother, ...) start from a constant pre-history equal to
// the first value and report NaN for their first n - 1 valid rows (the transient).
#pragma once
#include "streams.hpp"

namespace scrub::math {

namespace sx {
// Finite impulse response over the last n rows: sum(w[i] * x[oldest + i]) / sum(w). NaN in the window gives NaN.
class Fir {
 public:
  void init(const std::vector<double>& w) {
    w_ = w;
    double s = 0.0;
    for (double v : w_) s += v;
    for (double& v : w_) v /= s;
    r_.init(static_cast<i64>(w_.size()));
  }
  void clear() { r_.clear(); }
  double push(double x) {
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* p = r_.data();
    double acc = 0.0;
    for (std::size_t i = 0; i < w_.size(); ++i) acc += w_[i] * p[i];
    return acc;
  }
 private:
  std::vector<double> w_;
  Ring r_;
};

// Linearly weighted average (weights 1..n, newest heaviest) in O(1) per row.
class WmaCore {
 public:
  void init(i64 n) { r_.init(n); clear(); }
  void clear() { r_.clear(); s_.clear(); w_.clear(); nan_ = 0; since_ = 0; }
  double push(double x) {
    const double dn = static_cast<double>(r_.cap());
    double d = x == x ? x : 0.0;
    if (x != x) ++nan_;
    if (r_.full()) {
      double o = r_.oldest();
      double od = 0.0;
      if (o != o) --nan_; else od = o;
      w_.add(-s_.value() + dn * d);   // W' = W - S + n x_new
      s_.add(d - od);
    } else {
      w_.add((static_cast<double>(r_.size()) + 1.0) * d);
      s_.add(d);
    }
    r_.push(x);
    if (++since_ >= r_.cap()) refresh();
    if (!r_.full() || nan_ != 0) return NaN;
    return w_.value() / (dn * (dn + 1.0) / 2.0);
  }
 private:
  void refresh() {
    since_ = 0;
    s_.clear(); w_.clear();
    i64 k = 1;
    for (double v : r_.window()) { double d = v == v ? v : 0.0; s_.add(d); w_.add(static_cast<double>(k) * d); ++k; }
  }
  Ring r_;
  KSum s_, w_;
  i64 nan_ = 0, since_ = 0;
};
}  // namespace sx

struct Sma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Sma(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.mean() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_;
};

// alpha = 2 / (n + 1), seeded with the SMA of the first n valid values.
struct Ema {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Ema(std::int64_t n) : bad_(n < 1) { s_.init(2.0 / (static_cast<double>(n) + 1.0), n); }
  double push(double x) { return bad_ ? NaN : s_.push(x); }
  void reset() { s_.clear(); }
 private:
  bool bad_; sx::Smooth s_;
};

// y = y + alpha (x - y), starting from the first value (pandas ewm(adjust=False)).
struct EmaAlpha {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EmaAlpha(double alpha) : bad_(!(alpha > 0.0 && alpha <= 1.0)) { s_.init(alpha, 1); }
  double push(double x) { return bad_ ? NaN : s_.push(x); }
  void reset() { s_.clear(); }
 private:
  bool bad_; sx::Smooth s_;
};

struct Wma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Wma(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { return bad_ ? NaN : w_.push(x); }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WmaCore w_;
};

// WMA of a WMA, both of length n.
struct Dwma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Dwma(std::int64_t n) : n_(n), bad_(n < 1) { a_.init(n); b_.init(n); }
  double push(double x) { return bad_ ? NaN : b_.push(a_.push(x)); }
  void reset() { a_.clear(); b_.clear(); }
  std::int64_t memory_rows() const { return 2 * n_ - 1; }
 private:
  std::int64_t n_; bool bad_; sx::WmaCore a_, b_;
};

struct Dema {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Dema(std::int64_t n) : bad_(n < 1) { double a = 2.0 / (static_cast<double>(n) + 1.0); e1_.init(a, n); e2_.init(a, n); }
  double push(double x) {
    if (bad_) return NaN;
    double a = e1_.push(x), b = e2_.push(a);
    return b == b ? 2.0 * a - b : NaN;
  }
  void reset() { e1_.clear(); e2_.clear(); }
 private:
  bool bad_; sx::Smooth e1_, e2_;
};

struct Tema {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Tema(std::int64_t n) : bad_(n < 1) { double a = 2.0 / (static_cast<double>(n) + 1.0); e1_.init(a, n); e2_.init(a, n); e3_.init(a, n); }
  double push(double x) {
    if (bad_) return NaN;
    double a = e1_.push(x), b = e2_.push(a), c = e3_.push(b);
    return c == c ? 3.0 * a - 3.0 * b + c : NaN;
  }
  void reset() { e1_.clear(); e2_.clear(); e3_.clear(); }
 private:
  bool bad_; sx::Smooth e1_, e2_, e3_;
};

// Hull: WMA(2 * WMA(n/2) - WMA(n), round(sqrt(n))).
struct Hma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Hma(std::int64_t n) : n_(n), bad_(n < 1), half_(n / 2 < 1 ? 1 : n / 2), sq_(static_cast<std::int64_t>(std::llround(std::sqrt(static_cast<double>(n < 1 ? 1 : n))))) {
    a_.init(half_); b_.init(n < 1 ? 1 : n); c_.init(sq_ < 1 ? 1 : sq_);
  }
  double push(double x) {
    if (bad_) return NaN;
    double h = a_.push(x), f = b_.push(x);
    return c_.push(h == h && f == f ? 2.0 * h - f : NaN);
  }
  void reset() { a_.clear(); b_.clear(); c_.clear(); }
  std::int64_t memory_rows() const { return n_ + sq_ - 1; }
 private:
  std::int64_t n_; bool bad_; std::int64_t half_, sq_; sx::WmaCore a_, b_, c_;
};

// Hull with exponential averages: EMA(2 * EMA(n/2) - EMA(n), round(sqrt(n))).
struct Ehma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Ehma(std::int64_t n) : bad_(n < 1) {
    std::int64_t half = n / 2 < 1 ? 1 : n / 2, sq = static_cast<std::int64_t>(std::llround(std::sqrt(static_cast<double>(n < 1 ? 1 : n))));
    if (sq < 1) sq = 1;
    a_.init(2.0 / (static_cast<double>(half) + 1.0), half);
    b_.init(2.0 / (static_cast<double>(n) + 1.0), n);
    c_.init(2.0 / (static_cast<double>(sq) + 1.0), sq);
  }
  double push(double x) {
    if (bad_) return NaN;
    double h = a_.push(x), f = b_.push(x);
    return c_.push(h == h && f == f ? 2.0 * h - f : NaN);
  }
  void reset() { a_.clear(); b_.clear(); c_.clear(); }
 private:
  bool bad_; sx::Smooth a_, b_, c_;
};

// Kaufman adaptive moving average (TA-Lib seeding: the first output is at row n, seeded with the previous value).
struct Kama {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Kama(std::int64_t n, std::int64_t fast = 2, std::int64_t slow = 30)
      : n_(n), bad_(n < 1 || fast < 1 || slow < 1), fs_(2.0 / (static_cast<double>(fast) + 1.0)), ss_(2.0 / (static_cast<double>(slow) + 1.0)), xs_(n + 1) {
    d_.init(n < 1 ? 1 : n);
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (xs_.size() > 0) d_.push(std::fabs(x - xs_.newest()));
    xs_.push(x);
    if (!xs_.full()) return NaN;
    double roc = std::fabs(x - xs_.oldest()), vol = d_.sum();
    double er = vol <= 1e-14 ? 1.0 : sx::min2(1.0, roc / vol);
    double c = er * (fs_ - ss_) + ss_;
    if (!seeded_) { k_ = xs_.back(1); seeded_ = true; }
    k_ += c * c * (x - k_);
    return k_;
  }
  void reset() { xs_.clear(); d_.clear(); seeded_ = false; }
 private:
  std::int64_t n_; bool bad_; double fs_, ss_; sx::Ring xs_; sx::WinSum d_; double k_ = 0.0; bool seeded_ = false;
};

// Zero-lag EMA: EMA(n) of (2 x - x[lag ago]) with lag = (n - 1) / 2.
struct Zlema {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Zlema(std::int64_t n) : bad_(n < 1), lag_(n < 1 ? 0 : (n - 1) / 2), xs_(lag_ + 1) { e_.init(2.0 / (static_cast<double>(n) + 1.0), n); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    xs_.push(x);
    if (!xs_.full()) return NaN;
    return e_.push(2.0 * x - xs_.oldest());
  }
  void reset() { xs_.clear(); e_.clear(); }
 private:
  bool bad_; std::int64_t lag_; sx::Ring xs_; sx::Smooth e_;
};

// Volume-weighted moving average: sum(x v) / sum(v) over n rows (inputs: price, volume).
struct Vwma {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit Vwma(std::int64_t n) : n_(n), bad_(n < 1) { pv_.init(n); v_.init(n); }
  double push(double x, double vol) {
    if (bad_) return NaN;
    pv_.push(x * vol); v_.push(vol);
    if (!pv_.valid() || !v_.valid()) return NaN;
    double sv = v_.sum();
    return sv == 0.0 ? NaN : pv_.sum() / sv;
  }
  void reset() { pv_.clear(); v_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum pv_, v_;
};

// Wilder's smoothing: alpha = 1 / n, seeded with the SMA of the first n valid values.
struct Smma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Smma(std::int64_t n) : bad_(n < 1) { s_.init(1.0 / static_cast<double>(n < 1 ? 1 : n), n); }
  double push(double x) { return bad_ ? NaN : s_.push(x); }
  void reset() { s_.clear(); }
 private:
  bool bad_; sx::Smooth s_;
};

// Arnaud Legoux moving average: Gaussian weights centred at floor(offset (n - 1)) with width n / sigma.
struct Alma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Alma(std::int64_t n, double offset = 0.85, double sigma = 6.0) : n_(n), bad_(n < 1 || !(sigma > 0.0) || offset != offset) {
    if (bad_) { f_.init({1.0}); return; }
    double m = std::floor(offset * static_cast<double>(n - 1)), s = static_cast<double>(n) / sigma;
    std::vector<double> w(static_cast<std::size_t>(n));
    for (std::int64_t i = 0; i < n; ++i) { double d = static_cast<double>(i) - m; w[static_cast<std::size_t>(i)] = std::exp(-d * d / (2.0 * s * s)); }
    f_.init(w);
  }
  double push(double x) { double r = f_.push(x); return bad_ ? NaN : r; }
  void reset() { f_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Fir f_;
};

// Tillson T3: six cascaded EMAs combined with volume factor v.
struct T3 {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit T3(std::int64_t n, double vfactor = 0.7) : bad_(n < 1 || vfactor != vfactor) {
    double a = 2.0 / (static_cast<double>(n) + 1.0);
    for (auto& e : e_) e.init(a, n);
    double v = vfactor, v2 = v * v, v3 = v2 * v;
    c1_ = -v3; c2_ = 3.0 * v2 + 3.0 * v3; c3_ = -6.0 * v2 - 3.0 * v - 3.0 * v3; c4_ = 1.0 + 3.0 * v + v3 + 3.0 * v2;
  }
  double push(double x) {
    if (bad_) return NaN;
    double y[6]; double in = x;
    for (int i = 0; i < 6; ++i) { y[i] = e_[i].push(in); in = y[i]; }
    return y[5] == y[5] ? c1_ * y[5] + c2_ * y[4] + c3_ * y[3] + c4_ * y[2] : NaN;
  }
  void reset() { for (auto& e : e_) e.clear(); }
 private:
  bool bad_; sx::Smooth e_[6]; double c1_ = 0, c2_ = 0, c3_ = 0, c4_ = 0;
};

// Triangular MA: SMA of an SMA (lengths ceil((n+1)/2) for odd n, n/2 and n/2+1 for even n).
struct Trima {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Trima(std::int64_t n) : n_(n), bad_(n < 1) {
    std::int64_t m1 = (n % 2) ? (n + 1) / 2 : n / 2, m2 = (n % 2) ? (n + 1) / 2 : n / 2 + 1;
    a_.init(m1 < 1 ? 1 : m1); b_.init(m2 < 1 ? 1 : m2);
  }
  double push(double x) {
    if (bad_) return NaN;
    a_.push(x);
    double m = a_.valid() ? a_.mean() : NaN;
    b_.push(m);
    return b_.valid() ? b_.mean() : NaN;
  }
  void reset() { a_.clear(); b_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum a_, b_;
};

// McGinley dynamic: md += (x - md) / (0.6 n (x / md)^4), started at the first value.
struct Mcginley {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Mcginley(std::int64_t n) : n_(static_cast<double>(n)), bad_(n < 1) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!has_) { md_ = x; has_ = true; return md_; }
    double r = x / md_, den = 0.6 * n_ * r * r * r * r;
    md_ = (den == 0.0 || den != den || std::isinf(den)) ? x : md_ + (x - md_) / den;
    return md_;
  }
  void reset() { has_ = false; }
 private:
  double n_; bool bad_; double md_ = 0.0; bool has_ = false;
};

// Chande's variable index dynamic average: alpha = 2/(n+1) scaled by |CMO(cmo_n)| / 100.
struct Vidya {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Vidya(std::int64_t n, std::int64_t cmo_n = 9) : bad_(n < 1 || cmo_n < 1), a_(2.0 / (static_cast<double>(n) + 1.0)), xs_(cmo_n < 1 ? 1 : cmo_n + 1) {
    up_.init(cmo_n < 1 ? 1 : cmo_n); dn_.init(cmo_n < 1 ? 1 : cmo_n);
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (xs_.size() > 0) { double d = x - xs_.newest(); up_.push(d > 0 ? d : 0.0); dn_.push(d < 0 ? -d : 0.0); }
    xs_.push(x);
    if (!up_.valid()) return NaN;
    double su = up_.sum(), sd = dn_.sum(), t = su + sd;
    double k = t > 0.0 ? std::fabs(su - sd) / t : 0.0;
    if (!seeded_) { v_ = x; seeded_ = true; return v_; }
    double ak = a_ * k;
    v_ = ak * x + (1.0 - ak) * v_;
    return v_;
  }
  void reset() { xs_.clear(); up_.clear(); dn_.clear(); seeded_ = false; }
 private:
  bool bad_; double a_; sx::Ring xs_; sx::WinSum up_, dn_; double v_ = 0.0; bool seeded_ = false;
};

// Ehlers' fractal adaptive MA on a single series (highs and lows are both x). n is rounded down to an even number.
struct Frama {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Frama(std::int64_t n) : n_(n - n % 2), bad_(n < 2), r_(n < 2 ? 2 : n - n % 2) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    r_.push(x);
    if (!r_.full()) return NaN;
    const double* w = r_.data();
    const std::int64_t h = n_ / 2;
    double hi1 = w[h], lo1 = w[h], hi2 = w[0], lo2 = w[0];
    for (std::int64_t i = 1; i < h; ++i) { hi2 = sx::max2(hi2, w[i]); lo2 = sx::min2(lo2, w[i]); }
    for (std::int64_t i = h + 1; i < n_; ++i) { hi1 = sx::max2(hi1, w[i]); lo1 = sx::min2(lo1, w[i]); }
    double hi3 = sx::max2(hi1, hi2), lo3 = sx::min2(lo1, lo2);
    double n1 = (hi1 - lo1) / static_cast<double>(h), n2 = (hi2 - lo2) / static_cast<double>(h), n3 = (hi3 - lo3) / static_cast<double>(n_);
    double d = (n1 + n2 > 0.0 && n3 > 0.0) ? (std::log(n1 + n2) - std::log(n3)) / std::log(2.0) : 1.0;
    double a = std::exp(-4.6 * (d - 1.0));
    a = a < 0.01 ? 0.01 : (a > 1.0 ? 1.0 : a);
    if (!seeded_) { f_ = x; seeded_ = true; } else { f_ = a * x + (1.0 - a) * f_; }
    return f_;
  }
  void reset() { r_.clear(); seeded_ = false; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_; double f_ = 0.0; bool seeded_ = false;
};

// Linear-regression moving average: the end point of the least-squares line of the last n rows, optionally
// projected `offset` rows ahead.
struct Lsma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Lsma(std::int64_t n, std::int64_t offset = 0) : n_(n), off_(static_cast<double>(offset)), bad_(n < 2) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.forecast(off_) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double off_; bool bad_; sx::WinReg w_;
};

// 4-bar symmetric weighted average: (x + 2 x[1] + 2 x[2] + x[3]) / 6.
struct Swma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = 4;
  Swma() { f_.init({1.0, 2.0, 2.0, 1.0}); }
  double push(double x) { return f_.push(x); }
  void reset() { f_.clear(); }
 private:
  sx::Fir f_;
};

// Fibonacci-weighted MA: weights 1, 1, 2, 3, 5, ... with the largest on the newest row.
struct Fwma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Fwma(std::int64_t n) : n_(n), bad_(n < 1) {
    std::vector<double> w(static_cast<std::size_t>(n < 1 ? 1 : n));
    double a = 1.0, b = 1.0;
    for (auto& v : w) { v = a; double c = a + b; a = b; b = c; }
    f_.init(w);
  }
  double push(double x) { double r = f_.push(x); return bad_ ? NaN : r; }
  void reset() { f_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Fir f_;
};

// Pascal-weighted MA: binomial coefficients C(n-1, i).
struct Pwma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Pwma(std::int64_t n) : n_(n), bad_(n < 1) {
    std::int64_t m = n < 1 ? 1 : n;
    std::vector<double> w(static_cast<std::size_t>(m));
    w[0] = 1.0;
    for (std::int64_t i = 1; i < m; ++i) w[static_cast<std::size_t>(i)] = w[static_cast<std::size_t>(i - 1)] * static_cast<double>(m - i) / static_cast<double>(i);
    f_.init(w);
  }
  double push(double x) { double r = f_.push(x); return bad_ ? NaN : r; }
  void reset() { f_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Fir f_;
};

// Sine-weighted MA: weights sin(pi (i + 1) / (n + 1)).
struct Sinwma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Sinwma(std::int64_t n) : n_(n), bad_(n < 1) {
    std::int64_t m = n < 1 ? 1 : n;
    std::vector<double> w(static_cast<std::size_t>(m));
    for (std::int64_t i = 0; i < m; ++i) w[static_cast<std::size_t>(i)] = std::sin(3.14159265358979323846 * static_cast<double>(i + 1) / static_cast<double>(m + 1));
    f_.init(w);
  }
  double push(double x) { double r = f_.push(x); return bad_ ? NaN : r; }
  void reset() { f_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Fir f_;
};

// Holt-Winters moving average (level, velocity, acceleration), started at the first value.
struct Hwma {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Hwma(double na = 0.2, double nb = 0.1, double nc = 0.1) : na_(na), nb_(nb), nc_(nc), bad_(!(na > 0 && na <= 1 && nb > 0 && nb <= 1 && nc > 0 && nc <= 1)) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!has_) { f_ = x; v_ = 0.0; a_ = 0.0; has_ = true; }
    double f = (1.0 - na_) * (f_ + v_ + 0.5 * a_) + na_ * x;
    double v = (1.0 - nb_) * (v_ + a_) + nb_ * (f - f_);
    double a = (1.0 - nc_) * a_ + nc_ * (v - v_);
    f_ = f; v_ = v; a_ = a;
    return f_ + v_ + 0.5 * a_;
  }
  void reset() { has_ = false; }
 private:
  double na_, nb_, nc_; bool bad_; double f_ = 0, v_ = 0, a_ = 0; bool has_ = false;
};

namespace sx {
// IIR state with a constant pre-history: the first valid value fills the history of inputs and outputs.
struct IirState {
  double x[4] = {0, 0, 0, 0}, f[4] = {0, 0, 0, 0};
  bool has = false;
  i64 cnt = 0;
  void clear() { has = false; cnt = 0; }
  void start(double v) { for (int i = 0; i < 4; ++i) { x[i] = v; f[i] = v; } has = true; }
  void shift(double nx, double nf) {
    for (int i = 3; i > 0; --i) { x[i] = x[i - 1]; f[i] = f[i - 1]; }
    x[0] = nx; f[0] = nf;
  }
};
}  // namespace sx

// Ehlers' Gaussian low-pass filter with 1..4 poles; critical period n.
struct GaussianFilter {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit GaussianFilter(std::int64_t n, std::int64_t poles = 2) : n_(n), p_(poles), bad_(n < 2 || poles < 1 || poles > 4) {
    if (bad_) return;
    double beta = (1.0 - std::cos(2.0 * 3.14159265358979323846 / static_cast<double>(n))) / (std::pow(2.0, 1.0 / static_cast<double>(poles)) - 1.0);
    a_ = -beta + std::sqrt(beta * beta + 2.0 * beta);
    double d = 1.0 - a_;
    b0_ = std::pow(a_, static_cast<double>(poles));
    static const double binom[5][5] = {{0, 0, 0, 0, 0}, {1, 0, 0, 0, 0}, {2, -1, 0, 0, 0}, {3, -3, 1, 0, 0}, {4, -6, 4, -1, 0}};
    double dk = 1.0;
    for (int k = 0; k < 4; ++k) { dk *= d; c_[k] = binom[poles][k] * dk; }
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!s_.has) s_.start(x);
    double f = b0_ * x;
    for (int k = 0; k < p_; ++k) f += c_[k] * s_.f[k];
    s_.shift(x, f);
    return ++s_.cnt >= n_ ? f : NaN;
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t n_, p_; bool bad_; double a_ = 0, b0_ = 0, c_[4] = {0, 0, 0, 0}; sx::IirState s_;
};

// Ehlers' 2-pole Butterworth low-pass filter.
struct Butterworth2 {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Butterworth2(std::int64_t n) : n_(n), bad_(n < 2) {
    const double r2 = 1.4142135623730951, pi = 3.14159265358979323846;
    double a1 = std::exp(-r2 * pi / static_cast<double>(n));
    c2_ = 2.0 * a1 * std::cos(r2 * pi / static_cast<double>(n)); c3_ = -a1 * a1; c1_ = (1.0 - c2_ - c3_) / 4.0;
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!s_.has) s_.start(x);
    double f = c1_ * (x + 2.0 * s_.x[0] + s_.x[1]) + c2_ * s_.f[0] + c3_ * s_.f[1];
    s_.shift(x, f);
    return ++s_.cnt >= n_ ? f : NaN;
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t n_; bool bad_; double c1_ = 0, c2_ = 0, c3_ = 0; sx::IirState s_;
};

// Ehlers' 3-pole Butterworth low-pass filter.
struct Butterworth3 {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Butterworth3(std::int64_t n) : n_(n), bad_(n < 2) {
    const double pi = 3.14159265358979323846;
    double a1 = std::exp(-pi / static_cast<double>(n)), b1 = 2.0 * a1 * std::cos(1.738 * pi / static_cast<double>(n)), c1 = a1 * a1;
    k2_ = b1 + c1; k3_ = -(c1 + b1 * c1); k4_ = c1 * c1; k1_ = (1.0 - b1 + c1) * (1.0 - c1) / 8.0;
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!s_.has) s_.start(x);
    double f = k1_ * (x + 3.0 * s_.x[0] + 3.0 * s_.x[1] + s_.x[2]) + k2_ * s_.f[0] + k3_ * s_.f[1] + k4_ * s_.f[2];
    s_.shift(x, f);
    return ++s_.cnt >= n_ ? f : NaN;
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t n_; bool bad_; double k1_ = 0, k2_ = 0, k3_ = 0, k4_ = 0; sx::IirState s_;
};

// Ehlers' 2-pole SuperSmoother.
struct Supersmoother {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Supersmoother(std::int64_t n) : n_(n), bad_(n < 2) {
    const double r2 = 1.4142135623730951, pi = 3.14159265358979323846;
    double a1 = std::exp(-r2 * pi / static_cast<double>(n));
    c2_ = 2.0 * a1 * std::cos(r2 * pi / static_cast<double>(n)); c3_ = -a1 * a1; c1_ = 1.0 - c2_ - c3_;
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!s_.has) s_.start(x);
    double f = c1_ * 0.5 * (x + s_.x[0]) + c2_ * s_.f[0] + c3_ * s_.f[1];
    s_.shift(x, f);
    return ++s_.cnt >= n_ ? f : NaN;
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t n_; bool bad_; double c1_ = 0, c2_ = 0, c3_ = 0; sx::IirState s_;
};

// Ehlers' Ultimate Smoother: a zero-lag-in-the-passband 2-pole smoother.
struct UltimateSmoother {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit UltimateSmoother(std::int64_t n) : n_(n), bad_(n < 2) {
    const double r2 = 1.4142135623730951, pi = 3.14159265358979323846;
    double a1 = std::exp(-r2 * pi / static_cast<double>(n));
    c2_ = 2.0 * a1 * std::cos(r2 * pi / static_cast<double>(n)); c3_ = -a1 * a1; c1_ = (1.0 + c2_ - c3_) / 4.0;
  }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!s_.has) s_.start(x);
    double f = (1.0 - c1_) * x + (2.0 * c1_ - c2_) * s_.x[0] - (c1_ + c3_) * s_.x[1] + c2_ * s_.f[0] + c3_ * s_.f[1];
    s_.shift(x, f);
    return ++s_.cnt >= n_ ? f : NaN;
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t n_; bool bad_; double c1_ = 0, c2_ = 0, c3_ = 0; sx::IirState s_;
};

// Ehlers' Laguerre filter, damping factor gamma in [0, 1).
struct LaguerreFilter {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit LaguerreFilter(double gamma = 0.5) : g_(gamma), bad_(!(gamma >= 0.0 && gamma < 1.0)) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (!has_) { for (double& v : l_) v = x; has_ = true; }
    double l0 = (1.0 - g_) * x + g_ * l_[0];
    double l1 = -g_ * l0 + l_[0] + g_ * l_[1];
    double l2 = -g_ * l1 + l_[1] + g_ * l_[2];
    double l3 = -g_ * l2 + l_[2] + g_ * l_[3];
    l_[0] = l0; l_[1] = l1; l_[2] = l2; l_[3] = l3;
    return (l0 + 2.0 * l1 + 2.0 * l2 + l3) / 6.0;
  }
  void reset() { has_ = false; }
 private:
  double g_; bool bad_; double l_[4] = {0, 0, 0, 0}; bool has_ = false;
};

// (highest + lowest) / 2 of x over n rows.
struct Midpoint {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Midpoint(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x, x); return w_.valid() ? 0.5 * (w_.hi() + w_.lo()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

// (highest high + lowest low) / 2 over n rows.
struct Midprice {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit Midprice(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double high, double low) { if (bad_) return NaN; w_.push(high, low); return w_.valid() ? 0.5 * (w_.hi() + w_.lo()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

// SMA with a percentage envelope: (middle, upper = SMA (1 + pct/100), lower = SMA (1 - pct/100)).
struct MaEnvelope {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  MaEnvelope(std::int64_t n, double pct) : n_(n), k_(pct / 100.0), bad_(n < 1 || pct != pct) { w_.init(n); }
  std::tuple<double, double, double> push(double x) {
    if (bad_) return {NaN, NaN, NaN};
    w_.push(x);
    if (!w_.valid()) return {NaN, NaN, NaN};
    double m = w_.mean();
    return {m, m * (1.0 + k_), m * (1.0 - k_)};
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double k_; bool bad_; sx::WinSum w_;
};

}  // namespace scrub::math
