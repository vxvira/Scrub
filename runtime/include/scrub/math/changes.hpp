// Change, return, rebasing and crossing detection as stream classes. Lagged-difference classes read the value n rows
// ago directly: a NaN in either the current row or the row n back gives NaN, other NaNs do not matter.
// Recursive classes (memory = -1) skip rows with NaN inputs (output NaN, state untouched).
#pragma once
#include "streams.hpp"

namespace scrub::math {

// Value n rows back (ring of n + 1).
#define SCRUB_LAGGED_CLASS(NAME, EXPR) \
  struct NAME { \
    static constexpr int inputs = 1; \
    static constexpr std::int64_t memory = -1; \
    explicit NAME(std::int64_t n = 1) : n_(n), bad_(n < 1), r_(n + 1) {} \
    double push(double x) { \
      if (bad_) return NaN; \
      r_.push(x); \
      if (!r_.full()) return NaN; \
      const double p = r_.oldest(); \
      return (EXPR); \
    } \
    void reset() { r_.clear(); } \
    std::int64_t memory_rows() const { return n_ + 1; } \
   private: \
    std::int64_t n_; bool bad_; sx::Ring r_; \
  };

// x - x[n ago]
SCRUB_LAGGED_CLASS(Diff, x - p)
// x / x[n ago] - 1
SCRUB_LAGGED_CLASS(PctChange, p == 0.0 ? NaN : x / p - 1.0)
// ln(x / x[n ago]); NaN unless both are positive
SCRUB_LAGGED_CLASS(LogReturn, (x > 0.0 && p > 0.0) ? std::log(x / p) : NaN)
// 100 * (x / x[n ago] - 1)
SCRUB_LAGGED_CLASS(Roc, p == 0.0 ? NaN : 100.0 * (x / p - 1.0))
// x / x[n ago]
SCRUB_LAGGED_CLASS(Rocr, p == 0.0 ? NaN : x / p)
// 100 * x / x[n ago]
SCRUB_LAGGED_CLASS(Rocr100, p == 0.0 ? NaN : 100.0 * x / p)
// (x - x[n ago]) / n: average change per row
struct Slope {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Slope(std::int64_t n = 1) : n_(n), bad_(n < 1), r_(n + 1) {}
  double push(double x) { if (bad_) return NaN; r_.push(x); return r_.full() ? (x - r_.oldest()) / static_cast<double>(n_) : NaN; }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_;
};
// absolute change |x - x[n ago]|
SCRUB_LAGGED_CLASS(AbsChange, std::fabs(x - p))
// sign of the change over n rows: +1, 0 or -1
SCRUB_LAGGED_CLASS(Direction, (x != x || p != p) ? NaN : sx::sgn(x - p))
#undef SCRUB_LAGGED_CLASS

// Second difference at lag n: x - 2 x[n ago] + x[2n ago].
struct Diff2 {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Diff2(std::int64_t n = 1) : n_(n), bad_(n < 1), r_(2 * n + 1) {}
  double push(double x) {
    if (bad_) return NaN;
    r_.push(x);
    return r_.full() ? x - 2.0 * r_[n_] + r_.oldest() : NaN;
  }
  void reset() { r_.clear(); }
  std::int64_t memory_rows() const { return 2 * n_ + 1; }
 private:
  std::int64_t n_; bool bad_; sx::Ring r_;
};

// Second difference per squared lag: (x - 2 x[n ago] + x[2n ago]) / n^2.
struct Acceleration {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit Acceleration(std::int64_t n = 1) : d_(n), n2_(static_cast<double>(n) * static_cast<double>(n)) {}
  double push(double x) { return d_.push(x) / n2_; }
  void reset() { d_.reset(); }
  std::int64_t memory_rows() const { return d_.memory_rows(); }
 private:
  Diff2 d_; double n2_;
};

// max(x - previous x, 0) and max(previous x - x, 0): the directional moves used by Wilder indicators.
struct UpMove {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; double r = has_ ? sx::max2(x - p_, 0.0) : NaN; p_ = x; has_ = true; return r; }
  void reset() { has_ = false; }
 private:
  double p_ = 0.0; bool has_ = false;
};

struct DownMove {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; double r = has_ ? sx::max2(p_ - x, 0.0) : NaN; p_ = x; has_ = true; return r; }
  void reset() { has_ = false; }
 private:
  double p_ = 0.0; bool has_ = false;
};

// 1 when x differs from the previous row's x, else 0 (NaN on the first row).
struct Changed {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; double r = has_ ? (x != p_ ? 1.0 : 0.0) : NaN; p_ = x; has_ = true; return r; }
  void reset() { has_ = false; }
 private:
  double p_ = 0.0; bool has_ = false;
};

// Rows since x last changed value (0 on a row where it changed); NaN on the first row.
struct BarsSinceChange {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    double r = NaN;
    if (has_) { since_ = (x != p_) ? 0 : since_ + 1; r = static_cast<double>(since_); }
    p_ = x; has_ = true;
    return r;
  }
  void reset() { has_ = false; since_ = 0; }
 private:
  double p_ = 0.0; bool has_ = false; std::int64_t since_ = 0;
};

// Opening gap: open - previous close (inputs: open, close).
struct Gap {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double open, double close) {
    if (open != open || close != close) return NaN;
    double r = has_ ? open - pc_ : NaN;
    pc_ = close; has_ = true;
    return r;
  }
  void reset() { has_ = false; }
 private:
  double pc_ = 0.0; bool has_ = false;
};

// Opening gap as a fraction of the previous close.
struct GapPct {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double open, double close) {
    if (open != open || close != close) return NaN;
    double r = has_ && pc_ != 0.0 ? open / pc_ - 1.0 : NaN;
    pc_ = close; has_ = true;
    return r;
  }
  void reset() { has_ = false; }
 private:
  double pc_ = 0.0; bool has_ = false;
};

// True range as a fraction of the previous close: max(high, prev close) - min(low, prev close) over prev close.
struct TrueReturn {
  static constexpr int inputs = 3;
  static constexpr std::int64_t memory = -1;
  double push(double high, double low, double close) {
    if (sx::any_nan(high, low, close)) return NaN;
    double r = NaN;
    if (has_ && pc_ != 0.0) r = (sx::max2(high, pc_) - sx::min2(low, pc_)) / pc_;
    pc_ = close; has_ = true;
    return r;
  }
  void reset() { has_ = false; }
 private:
  double pc_ = 0.0; bool has_ = false;
};

// x / first valid x * base (rebased series; base 100 gives an index that starts at 100).
struct NormalizeFirst {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit NormalizeFirst(double base = 100.0) : base_(base) {}
  double push(double x) {
    if (x != x) return NaN;
    if (!has_) { first_ = x; has_ = true; }
    return first_ == 0.0 ? NaN : x / first_ * base_;
  }
  void reset() { has_ = false; }
 private:
  double base_, first_ = 0.0; bool has_ = false;
};

// Change since the last reset row. The first row counts as a reset. NaN x rows (and their reset flags) are skipped.
struct ChangeSinceOpen {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double x, double reset_flag) {
    if (x != x) return NaN;
    if (!has_ || sx::flag(reset_flag)) { anchor_ = x; has_ = true; }
    return x - anchor_;
  }
  void reset() { has_ = false; }
 private:
  double anchor_ = 0.0; bool has_ = false;
};

struct PctSinceOpen {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double x, double reset_flag) {
    if (x != x) return NaN;
    if (!has_ || sx::flag(reset_flag)) { anchor_ = x; has_ = true; }
    return anchor_ == 0.0 ? NaN : x / anchor_ - 1.0;
  }
  void reset() { has_ = false; }
 private:
  double anchor_ = 0.0; bool has_ = false;
};

// Number of sign flips (strictly positive <-> strictly negative on adjacent rows) among the last n rows.
struct SignChanges {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit SignChanges(std::int64_t n) : n_(n), bad_(n < 2) { w_.init(n < 2 ? 1 : n - 1); }
  double push(double x) {
    if (bad_) return NaN;
    double flip = NaN;
    const bool pair = has_;
    if (pair) flip = (x != x || p_ != p_) ? NaN : ((sx::sgn(x) * sx::sgn(p_) < 0.0) ? 1.0 : 0.0);
    p_ = x; has_ = true;
    if (!pair) return NaN;
    w_.push(flip);
    return w_.valid() ? w_.sum() : NaN;
  }
  void reset() { w_.clear(); has_ = false; }
  std::int64_t memory_rows() const { return n_; }
 private:
  std::int64_t n_; bool bad_; sx::WinSum w_; double p_ = 0.0; bool has_ = false;
};

// Cumulative number of sign flips between consecutive valid rows. NaN rows are skipped. First row: 0.
struct CumSignChanges {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (has_ && sx::sgn(x) * sx::sgn(p_) < 0.0) c_ += 1.0;
    p_ = x; has_ = true;
    return c_;
  }
  void reset() { has_ = false; c_ = 0.0; }
 private:
  double p_ = 0.0, c_ = 0.0; bool has_ = false;
};

namespace sx {
// previous values for crossing tests
struct CrossCore {
  double pa = 0.0, pb = 0.0; bool has = false;
  void clear() { has = false; }
};
}  // namespace sx

// 1 on the row where a rises above b (a[prev] <= b[prev] and a > b), else 0. NaN on the first row.
struct CrossesAbove {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double a, double b) {
    if (a != a || b != b) return NaN;
    double r = c_.has ? ((c_.pa <= c_.pb && a > b) ? 1.0 : 0.0) : NaN;
    c_.pa = a; c_.pb = b; c_.has = true;
    return r;
  }
  void reset() { c_.clear(); }
 private:
  sx::CrossCore c_;
};

// 1 on the row where a falls below b (a[prev] >= b[prev] and a < b), else 0.
struct CrossesBelow {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double a, double b) {
    if (a != a || b != b) return NaN;
    double r = c_.has ? ((c_.pa >= c_.pb && a < b) ? 1.0 : 0.0) : NaN;
    c_.pa = a; c_.pb = b; c_.has = true;
    return r;
  }
  void reset() { c_.clear(); }
 private:
  sx::CrossCore c_;
};

// +1 for a cross above, -1 for a cross below, 0 otherwise.
struct Crosses {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double a, double b) {
    if (a != a || b != b) return NaN;
    double r = NaN;
    if (c_.has) r = (c_.pa <= c_.pb && a > b) ? 1.0 : ((c_.pa >= c_.pb && a < b) ? -1.0 : 0.0);
    c_.pa = a; c_.pb = b; c_.has = true;
    return r;
  }
  void reset() { c_.clear(); }
 private:
  sx::CrossCore c_;
};

// x crosses a constant level.
struct CrossesAboveLevel {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit CrossesAboveLevel(double level) : lv_(level) {}
  double push(double x) {
    if (x != x || lv_ != lv_) return NaN;
    double r = has_ ? ((p_ <= lv_ && x > lv_) ? 1.0 : 0.0) : NaN;
    p_ = x; has_ = true;
    return r;
  }
  void reset() { has_ = false; }
 private:
  double lv_, p_ = 0.0; bool has_ = false;
};

struct CrossesBelowLevel {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit CrossesBelowLevel(double level) : lv_(level) {}
  double push(double x) {
    if (x != x || lv_ != lv_) return NaN;
    double r = has_ ? ((p_ >= lv_ && x < lv_) ? 1.0 : 0.0) : NaN;
    p_ = x; has_ = true;
    return r;
  }
  void reset() { has_ = false; }
 private:
  double lv_, p_ = 0.0; bool has_ = false;
};

// Replace NaN by `value` (a scalar helper; the one pure function of this header).
inline double fill_nan(double x, double value) { return x != x ? value : x; }

}  // namespace scrub::math
