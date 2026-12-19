// Rolling-window, exponentially weighted and expanding statistics as stream classes (see streams.hpp for the
// class contract and the NaN policy). Windowed classes: a NaN inside the window gives NaN until it leaves.
// Expanding and ewm classes are recursive: a NaN row gives NaN and is skipped.
#pragma once
#include "streams.hpp"

namespace scrub::math {

struct RollingSum {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingSum(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.sum() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_;
};

struct RollingMean {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMean(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.mean() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_;
};

struct RollingMedian {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMedian(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.median() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::OrdWin w_;
};

struct RollingQuantile {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingQuantile(std::int64_t n, double q) : n_(n), q_(q), bad_(n < 1 || !(q >= 0.0 && q <= 1.0)) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.quantile(q_) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double q_; bool bad_; sx::OrdWin w_;
};

struct RollingMax {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMax(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, true); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.value() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct RollingMin {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMin(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, false); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.value() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct RollingRange {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingRange(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x, x); return w_.valid() ? w_.hi() - w_.lo() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinExt w_;
};

struct RollingProd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingProd(std::int64_t n) : n_(n), bad_(n < 1), r_(n) {}
  double push(double x) {
    if (bad_) return NaN;
    r_.push(x);
    if (!r_.full()) return NaN;
    double p = 1.0;
    for (double v : r_.window()) p *= v;   // NaN propagates by itself
    return p;
  }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_;
};

struct RollingVar {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingVar(std::int64_t n, std::int64_t ddof = 1) : n_(n), ddof_(ddof), bad_(n < 1 || ddof < 0) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.var(static_cast<int>(ddof_)) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, ddof_; bool bad_; sx::Win1 w_;
};

struct RollingStd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingStd(std::int64_t n, std::int64_t ddof = 1) : n_(n), ddof_(ddof), bad_(n < 1 || ddof < 0) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? std::sqrt(w_.var(static_cast<int>(ddof_))) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, ddof_; bool bad_; sx::Win1 w_;
};

struct RollingSkew {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingSkew(std::int64_t n, bool bias = false) : n_(n), bias_(bias), bad_(n < 3) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid() || w_.flat()) return NaN;
    double n = static_cast<double>(n_);
    double g1 = (w_.m3() / n) / std::pow(w_.m2() / n, 1.5);
    return bias_ ? g1 : g1 * std::sqrt(n * (n - 1.0)) / (n - 2.0);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bias_, bad_; sx::Win1 w_;
};

struct RollingKurt {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingKurt(std::int64_t n, bool bias = false) : n_(n), bias_(bias), bad_(n < 4) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid() || w_.flat()) return NaN;
    double n = static_cast<double>(n_), v = w_.m2() / n;
    double g2 = (w_.m4() / n) / (v * v) - 3.0;
    return bias_ ? g2 : (n - 1.0) / ((n - 2.0) * (n - 3.0)) * ((n + 1.0) * g2 + 6.0);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bias_, bad_; sx::Win1 w_;
};

struct RollingZscore {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingZscore(std::int64_t n, std::int64_t ddof = 1) : n_(n), ddof_(ddof), bad_(n < 2 || ddof < 0 || ddof >= n) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid() || w_.flat()) return NaN;
    return (x - w_.mean()) / std::sqrt(w_.var(static_cast<int>(ddof_)));
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, ddof_; bool bad_; sx::Win1 w_;
};

// Coefficient of variation: standard deviation over mean (NaN when the mean is 0).
struct RollingCv {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingCv(std::int64_t n, std::int64_t ddof = 1) : n_(n), ddof_(ddof), bad_(n < 2 || ddof < 0 || ddof >= n) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid()) return NaN;
    double m = w_.mean();
    return m == 0.0 ? NaN : std::sqrt(w_.var(static_cast<int>(ddof_))) / m;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, ddof_; bool bad_; sx::Win1 w_;
};

struct RollingRms {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingRms(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x * x); return w_.valid() ? std::sqrt(w_.mean()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_;
};

// Median absolute deviation: median(|x - median(x)|) over the window. O(n) per row (selection).
struct RollingMad {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMad(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); dev_.resize(static_cast<std::size_t>(n < 1 ? 1 : n)); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid()) return NaN;
    double md = w_.median();
    const auto& s = w_.sorted();
    std::size_t m = s.size();
    for (std::size_t i = 0; i < m; ++i) dev_[i] = std::fabs(s[i] - md);
    auto mid = dev_.begin() + static_cast<std::ptrdiff_t>(m / 2);
    std::nth_element(dev_.begin(), mid, dev_.begin() + static_cast<std::ptrdiff_t>(m));
    double hi = *mid;
    if (m & 1) return hi;
    double lo = *std::max_element(dev_.begin(), mid);
    return 0.5 * (lo + hi);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::OrdWin w_; std::vector<double> dev_;
};

// Mean absolute deviation about the window mean. O(n) per row.
struct RollingMeanAbsDev {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingMeanAbsDev(std::int64_t n) : n_(n), bad_(n < 1), r_(n) {}
  double push(double x) {
    if (bad_) return NaN;
    r_.push(x);
    if (!r_.full()) return NaN;
    double s = 0.0;
    for (double v : r_.window()) s += v;
    double m = s / static_cast<double>(n_), d = 0.0;
    for (double v : r_.window()) d += std::fabs(v - m);
    return d / static_cast<double>(n_);
  }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_;
};

struct RollingIqr {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingIqr(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.quantile(0.75) - w_.quantile(0.25) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::OrdWin w_;
};

// Average rank (1 = smallest, ties share the mean rank) of the current value within the window.
struct RollingRank {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingRank(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid()) return NaN;
    double less = static_cast<double>(w_.count_less(x)), eq = static_cast<double>(w_.count_leq(x)) - less;
    return less + (eq + 1.0) / 2.0;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::OrdWin w_;
};

struct RollingPctRank {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingPctRank(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid()) return NaN;
    double less = static_cast<double>(w_.count_less(x)), eq = static_cast<double>(w_.count_leq(x)) - less;
    return (less + (eq + 1.0) / 2.0) / static_cast<double>(n_);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::OrdWin w_;
};

// Number of non-NaN values among the last n rows (never NaN once n rows have been seen).
struct RollingCount {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingCount(std::int64_t n) : n_(n), bad_(n < 1), r_(n) {}
  double push(double x) {
    if (bad_) return NaN;
    if (r_.full() && r_.oldest() == r_.oldest()) --c_;
    r_.push(x);
    if (x == x) ++c_;
    return r_.full() ? static_cast<double>(c_) : NaN;
  }
  void reset() { r_.clear(); c_ = 0; }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_; std::int64_t c_ = 0;
};

// Number of true rows (nonzero, not NaN) among the last n rows; NaN counts as false.
struct RollingCountTrue {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingCountTrue(std::int64_t n) : n_(n), bad_(n < 1), r_(n) {}
  double push(double x) {
    if (bad_) return NaN;
    if (r_.full()) c_ -= static_cast<std::int64_t>(r_.oldest());
    double b = sx::flag(x) ? 1.0 : 0.0;
    r_.push(b);
    c_ += static_cast<std::int64_t>(b);
    return r_.full() ? static_cast<double>(c_) : NaN;
  }
  void reset() { r_.clear(); c_ = 0; }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_; std::int64_t c_ = 0;
};

// 1 when every row of the window is true, else 0.
struct RollingAll {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingAll(std::int64_t n) : c_(n) {}
  double push(double x) { double c = c_.push(x); return c == c ? (c == static_cast<double>(c_.memory_rows()) ? 1.0 : 0.0) : NaN; }
  void reset() { c_.reset(); }
  std::int64_t memory_rows() const { return c_.memory_rows(); }
 private:
  RollingCountTrue c_;
};

// 1 when at least one row of the window is true, else 0.
struct RollingAny {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingAny(std::int64_t n) : c_(n) {}
  double push(double x) { double c = c_.push(x); return c == c ? (c > 0.0 ? 1.0 : 0.0) : NaN; }
  void reset() { c_.reset(); }
  std::int64_t memory_rows() const { return c_.memory_rows(); }
 private:
  RollingCountTrue c_;
};

// Bars since the highest value of the last n rows (0 = the current row is the high; most recent on ties).
struct BarsSinceHigh {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit BarsSinceHigh(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, true); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? static_cast<double>(w_.ago()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct BarsSinceLow {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit BarsSinceLow(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, false); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? static_cast<double>(w_.ago()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

// Position of the window maximum, 0 = oldest row of the window, n-1 = current row.
struct RollingArgmax {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingArgmax(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, true); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? static_cast<double>(n_ - 1 - w_.ago()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

struct RollingArgmin {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingArgmin(std::int64_t n) : n_(n), bad_(n < 1) { w_.init(n, false); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? static_cast<double>(n_ - 1 - w_.ago()) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinMono w_;
};

// ---- two-series statistics -------------------------------------------------------------------------------

struct RollingCorr {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit RollingCorr(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x, double y) {
    if (bad_) return NaN;
    w_.push(x, y);
    if (!w_.valid() || w_.flat_x() || w_.flat_y()) return NaN;
    double r = w_.sxy() / std::sqrt(w_.sxx() * w_.syy());
    return r > 1.0 ? 1.0 : (r < -1.0 ? -1.0 : r);
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Win2 w_;
};

struct RollingCov {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  RollingCov(std::int64_t n, std::int64_t ddof = 1) : n_(n), ddof_(ddof), bad_(n < 1 || ddof < 0 || ddof >= n) { w_.init(n); }
  double push(double x, double y) {
    if (bad_) return NaN;
    w_.push(x, y);
    return w_.valid() ? w_.sxy() / static_cast<double>(n_ - ddof_) : NaN;
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, ddof_; bool bad_; sx::Win2 w_;
};

// beta of y on x: cov(y, x) / var(x).
struct RollingBeta {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit RollingBeta(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double y, double x) {
    if (bad_) return NaN;
    w_.push(x, y);
    if (!w_.valid() || w_.flat_x()) return NaN;
    return w_.sxy() / w_.sxx();
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::Win2 w_;
};

// Correlation of x with itself `lag` rows earlier, over a window of n rows (n - lag pairs).
struct RollingAutocorr {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  RollingAutocorr(std::int64_t n, std::int64_t lag = 1) : n_(n), lag_(lag), bad_(lag < 1 || n - lag < 2), hist_(lag + 1) { w_.init(n - lag < 1 ? 1 : n - lag); }
  double push(double x) {
    if (bad_) return NaN;
    hist_.push(x);
    if (hist_.size() <= lag_) return NaN;
    w_.push(x, hist_.back(lag_));
    if (!w_.valid() || w_.flat_x() || w_.flat_y()) return NaN;
    double r = w_.sxy() / std::sqrt(w_.sxx() * w_.syy());
    return r > 1.0 ? 1.0 : (r < -1.0 ? -1.0 : r);
  }
  void reset() { w_.clear(); hist_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_, lag_; bool bad_; sx::Ring hist_; sx::Win2 w_;
};

// ---- ordinary least squares of the window against time (0 = oldest .. n-1 = newest) --------------------------

struct RollingSlope {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingSlope(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.slope() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinReg w_;
};

struct RollingIntercept {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingIntercept(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.intercept() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinReg w_;
};

struct RollingR2 {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingR2(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.r2() : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinReg w_;
};

// Regression line value `ahead` rows past the newest row (ahead = 0: the line's end point, the "linreg" / LSMA).
struct LinregForecast {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  LinregForecast(std::int64_t n, double ahead = 0.0) : n_(n), ahead_(ahead), bad_(n < 2 || ahead != ahead) { w_.init(n); }
  double push(double x) { if (bad_) return NaN; w_.push(x); return w_.valid() ? w_.forecast(ahead_) : NaN; }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; double ahead_; bool bad_; sx::WinReg w_;
};

// Standard error of the regression (residual standard deviation, n - 2 degrees of freedom).
struct RollingRegStderr {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit RollingRegStderr(std::int64_t n) : n_(n), bad_(n < 3) { w_.init(n); }
  double push(double x) {
    if (bad_) return NaN;
    w_.push(x);
    if (!w_.valid()) return NaN;
    double sse = w_.syy() - w_.sjy() * w_.sjy() / w_.sjj();
    return std::sqrt((sse < 0.0 ? 0.0 : sse) / static_cast<double>(n_ - 2));
  }
  void reset() { w_.clear(); }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinReg w_;
};

// ---- exponentially weighted statistics (pandas ewm semantics, recursive, no warm-up) -------------------------
// Weights decay by (1 - alpha) per valid row. adjust = true: weights (1-alpha)^age normalised by their sum;
// adjust = false: recursive form with a fixed weight alpha on the newest value. NaN rows are skipped.

namespace sx {
// West-style weighted moment state shared by the ewm classes
struct EwmState {
  double alpha = 0.5, decay = 0.5, a_new = 1.0;
  double w1 = 0.0, w2 = 0.0, mx = 0.0, my = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0;
  bool started = false;
  void init(double alpha_, bool adjust) { alpha = alpha_; decay = 1.0 - alpha_; a_new = adjust ? 1.0 : alpha_; clear(); }
  void clear() { w1 = w2 = mx = my = sxx = syy = sxy = 0.0; started = false; }
  void push(double x, double y) {
    if (!started) { started = true; w1 = 1.0; w2 = 1.0; mx = x; my = y; sxx = syy = sxy = 0.0; return; }
    w1 *= decay; w2 *= decay * decay; sxx *= decay; syy *= decay; sxy *= decay;
    double dx = x - mx, dy = y - my;
    w1 += a_new; w2 += a_new * a_new;
    mx += dx * a_new / w1; my += dy * a_new / w1;
    sxx += a_new * dx * (x - mx); syy += a_new * dy * (y - my); sxy += a_new * dx * (y - my);
  }
  // reliability-weights correction: unbiased = biased / (1 - w2 / w1^2)
  double corr_unbiased() const { double d = w1 * w1 - w2; return d > 0.0 ? w1 * w1 / d : NaN; }
};
}  // namespace sx

struct EwmMean {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmMean(double alpha, bool adjust = true) : bad_(!(alpha > 0.0 && alpha <= 1.0)), alpha_(alpha), adjust_(adjust) { reset(); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    if (adjust_) {
      num_ = (1.0 - alpha_) * num_ + x;
      den_ = (1.0 - alpha_) * den_ + 1.0;
      return num_ / den_;
    }
    if (!started_) { started_ = true; m_ = x; } else { m_ = (1.0 - alpha_) * m_ + alpha_ * x; }
    return m_;
  }
  void reset() { num_ = den_ = m_ = 0.0; started_ = false; }
 private:
  bool bad_; double alpha_; bool adjust_; double num_ = 0, den_ = 0, m_ = 0; bool started_ = false;
};

struct EwmMeanSpan {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmMeanSpan(double span, bool adjust = true) : m_(2.0 / (span + 1.0), adjust) {}
  double push(double x) { return m_.push(x); }
  void reset() { m_.reset(); }
 private:
  EwmMean m_;
};

struct EwmVar {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmVar(double alpha, bool adjust = true, bool bias = false) : bad_(!(alpha > 0.0 && alpha <= 1.0)), bias_(bias) { s_.init(alpha, adjust); }
  double push(double x) {
    if (bad_ || x != x) return NaN;
    s_.push(x, x);
    double v = s_.sxx / s_.w1;
    return bias_ ? v : v * s_.corr_unbiased();
  }
  void reset() { s_.clear(); }
 private:
  bool bad_, bias_; sx::EwmState s_;
};

struct EwmStd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmStd(double alpha, bool adjust = true, bool bias = false) : v_(alpha, adjust, bias) {}
  double push(double x) { return std::sqrt(v_.push(x)); }
  void reset() { v_.reset(); }
 private:
  EwmVar v_;
};

struct EwmVarSpan {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmVarSpan(double span, bool adjust = true, bool bias = false) : v_(2.0 / (span + 1.0), adjust, bias) {}
  double push(double x) { return v_.push(x); }
  void reset() { v_.reset(); }
 private:
  EwmVar v_;
};

struct EwmStdSpan {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EwmStdSpan(double span, bool adjust = true, bool bias = false) : v_(2.0 / (span + 1.0), adjust, bias) {}
  double push(double x) { return std::sqrt(v_.push(x)); }
  void reset() { v_.reset(); }
 private:
  EwmVar v_;
};

// Exponential moving standard deviation: alpha = 2 / (n + 1), recursive weights, biased (population) form.
struct EmaStd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EmaStd(std::int64_t n) : v_(2.0 / (static_cast<double>(n) + 1.0), false, true), bad_(n < 1) {}
  double push(double x) { return bad_ ? NaN : std::sqrt(v_.push(x)); }
  void reset() { v_.reset(); }
 private:
  EwmVar v_; bool bad_;
};

struct EwmCov {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit EwmCov(double alpha, bool adjust = true, bool bias = false) : bad_(!(alpha > 0.0 && alpha <= 1.0)), bias_(bias) { s_.init(alpha, adjust); }
  double push(double x, double y) {
    if (bad_ || x != x || y != y) return NaN;
    s_.push(x, y);
    double c = s_.sxy / s_.w1;
    return bias_ ? c : c * s_.corr_unbiased();
  }
  void reset() { s_.clear(); }
 private:
  bool bad_, bias_; sx::EwmState s_;
};

struct EwmCovSpan {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit EwmCovSpan(double span, bool adjust = true, bool bias = false) : c_(2.0 / (span + 1.0), adjust, bias) {}
  double push(double x, double y) { return c_.push(x, y); }
  void reset() { c_.reset(); }
 private:
  EwmCov c_;
};

struct EwmCorr {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit EwmCorr(double alpha, bool adjust = true) : bad_(!(alpha > 0.0 && alpha <= 1.0)) { s_.init(alpha, adjust); }
  double push(double x, double y) {
    if (bad_ || x != x || y != y) return NaN;
    s_.push(x, y);
    if (s_.sxx <= 1e-22 * s_.w1 * s_.mx * s_.mx || s_.syy <= 1e-22 * s_.w1 * s_.my * s_.my) return NaN;
    double d = s_.sxx * s_.syy;
    double r = s_.sxy / std::sqrt(d);
    return r > 1.0 ? 1.0 : (r < -1.0 ? -1.0 : r);
  }
  void reset() { s_.clear(); }
 private:
  bool bad_; sx::EwmState s_;
};

struct EwmCorrSpan {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit EwmCorrSpan(double span, bool adjust = true) : c_(2.0 / (span + 1.0), adjust) {}
  double push(double x, double y) { return c_.push(x, y); }
  void reset() { c_.reset(); }
 private:
  EwmCorr c_;
};

// ---- expanding statistics (all rows so far; NaN rows skipped) ------------------------------------------------

struct ExpandingMedian {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingMedian(std::int64_t min_periods = 1) : mp_(min_periods < 1 ? 1 : min_periods) {}
  double push(double x) {
    if (x != x) return NaN;
    s_.insert(std::upper_bound(s_.begin(), s_.end(), x), x);
    if (static_cast<std::int64_t>(s_.size()) < mp_) return NaN;
    std::size_t m = s_.size();
    return (m & 1) ? s_[m / 2] : 0.5 * (s_[m / 2 - 1] + s_[m / 2]);
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t mp_; std::vector<double> s_;
};

struct ExpandingQuantile {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  ExpandingQuantile(double q, std::int64_t min_periods = 1) : q_(q), bad_(!(q >= 0.0 && q <= 1.0)), mp_(min_periods < 1 ? 1 : min_periods) {}
  double push(double x) {
    if (bad_ || x != x) return NaN;
    s_.insert(std::upper_bound(s_.begin(), s_.end(), x), x);
    if (static_cast<std::int64_t>(s_.size()) < mp_) return NaN;
    std::size_t m = s_.size();
    double pos = q_ * static_cast<double>(m - 1);
    std::size_t lo = static_cast<std::size_t>(std::floor(pos)), hi = std::min(lo + 1, m - 1);
    double f = pos - static_cast<double>(lo);
    return f == 0.0 ? s_[lo] : s_[lo] + (s_[hi] - s_[lo]) * f;
  }
  void reset() { s_.clear(); }
 private:
  double q_; bool bad_; std::int64_t mp_; std::vector<double> s_;
};

struct ExpandingSkew {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingSkew(std::int64_t min_periods = 3, bool bias = false) : mp_(min_periods < 3 ? 3 : min_periods), bias_(bias) {}
  double push(double x) { if (x != x) return NaN; m_.push(x); return m_.n < static_cast<double>(mp_) ? NaN : m_.skew(bias_); }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; bool bias_; sx::Moments m_;
};

struct ExpandingKurt {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingKurt(std::int64_t min_periods = 4, bool bias = false) : mp_(min_periods < 4 ? 4 : min_periods), bias_(bias) {}
  double push(double x) { if (x != x) return NaN; m_.push(x); return m_.n < static_cast<double>(mp_) ? NaN : m_.kurt(bias_); }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; bool bias_; sx::Moments m_;
};

// (x - mean) / std of all rows so far, the current row included.
struct ExpandingZscore {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingZscore(std::int64_t min_periods = 2) : mp_(min_periods < 2 ? 2 : min_periods) {}
  double push(double x) {
    if (x != x) return NaN;
    m_.push(x);
    if (m_.n < static_cast<double>(mp_) || m_.flat()) return NaN;
    return (x - m_.mean) / std::sqrt(m_.var(1));
  }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; sx::Moments m_;
};

// Average rank of the current value among all rows so far, as a fraction (0, 1].
struct ExpandingPctRank {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingPctRank(std::int64_t min_periods = 2) : mp_(min_periods < 1 ? 1 : min_periods) {}
  double push(double x) {
    if (x != x) return NaN;
    s_.insert(std::upper_bound(s_.begin(), s_.end(), x), x);
    if (static_cast<std::int64_t>(s_.size()) < mp_) return NaN;
    double less = static_cast<double>(std::lower_bound(s_.begin(), s_.end(), x) - s_.begin());
    double leq = static_cast<double>(std::upper_bound(s_.begin(), s_.end(), x) - s_.begin());
    return (less + (leq - less + 1.0) / 2.0) / static_cast<double>(s_.size());
  }
  void reset() { s_.clear(); }
 private:
  std::int64_t mp_; std::vector<double> s_;
};

namespace sx {
struct PairMoments {
  double n = 0, mx = 0, my = 0, sxx = 0, syy = 0, sxy = 0;
  void clear() { n = mx = my = sxx = syy = sxy = 0.0; }
  void push(double x, double y) {
    n += 1.0;
    double dx = x - mx;
    mx += dx / n;
    double dy = y - my;
    my += dy / n;
    sxx += dx * (x - mx); syy += dy * (y - my); sxy += dx * (y - my);
  }
  bool flat_x() const { return sxx <= 1e-22 * n * mx * mx; }
  bool flat_y() const { return syy <= 1e-22 * n * my * my; }
};
}  // namespace sx

struct ExpandingCorr {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingCorr(std::int64_t min_periods = 3) : mp_(min_periods < 2 ? 2 : min_periods) {}
  double push(double x, double y) {
    if (x != x || y != y) return NaN;
    m_.push(x, y);
    if (m_.n < static_cast<double>(mp_) || m_.flat_x() || m_.flat_y()) return NaN;
    double r = m_.sxy / std::sqrt(m_.sxx * m_.syy);
    return r > 1.0 ? 1.0 : (r < -1.0 ? -1.0 : r);
  }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; sx::PairMoments m_;
};

struct ExpandingCov {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingCov(std::int64_t min_periods = 2) : mp_(min_periods < 2 ? 2 : min_periods) {}
  double push(double x, double y) {
    if (x != x || y != y) return NaN;
    m_.push(x, y);
    return m_.n < static_cast<double>(mp_) ? NaN : m_.sxy / (m_.n - 1.0);
  }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; sx::PairMoments m_;
};

struct ExpandingBeta {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  explicit ExpandingBeta(std::int64_t min_periods = 3) : mp_(min_periods < 2 ? 2 : min_periods) {}
  double push(double y, double x) {
    if (x != x || y != y) return NaN;
    m_.push(x, y);
    if (m_.n < static_cast<double>(mp_) || m_.flat_x()) return NaN;
    return m_.sxy / m_.sxx;
  }
  void reset() { m_.clear(); }
 private:
  std::int64_t mp_; sx::PairMoments m_;
};

}  // namespace scrub::math
