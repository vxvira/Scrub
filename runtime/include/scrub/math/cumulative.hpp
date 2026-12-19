// Cumulative (running, since-the-first-row) stream functions. Recursive classes (memory = -1): a NaN input row gives
// NaN and is skipped, i.e. it does not change the running state, unless the class documents otherwise.
#pragma once
#include "streams.hpp"

namespace scrub::math {

struct CumSum {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; s_.add(x); return s_.value(); }
  void reset() { s_.clear(); }
 private:
  sx::KSum s_;
};

struct CumProd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; p_ *= x; return p_; }
  void reset() { p_ = 1.0; }
 private:
  double p_ = 1.0;
};

struct CumMax {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; if (!has_ || x > m_) m_ = x; has_ = true; return m_; }
  void reset() { has_ = false; }
 private:
  double m_ = 0.0; bool has_ = false;
};

struct CumMin {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; if (!has_ || x < m_) m_ = x; has_ = true; return m_; }
  void reset() { has_ = false; }
 private:
  double m_ = 0.0; bool has_ = false;
};

struct CumMean {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; s_.add(x); n_ += 1.0; return s_.value() / n_; }
  void reset() { s_.clear(); n_ = 0.0; }
 private:
  sx::KSum s_; double n_ = 0.0;
};

struct CumVar {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit CumVar(std::int64_t ddof = 1) : ddof_(ddof), bad_(ddof < 0) {}
  double push(double x) { if (bad_ || x != x) return NaN; m_.push(x); return m_.var(static_cast<int>(ddof_)); }
  void reset() { m_.clear(); }
 private:
  std::int64_t ddof_; bool bad_; sx::Moments m_;
};

struct CumStd {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit CumStd(std::int64_t ddof = 1) : v_(ddof) {}
  double push(double x) { return std::sqrt(v_.push(x)); }
  void reset() { v_.reset(); }
 private:
  CumVar v_;
};

// Number of non-NaN values seen so far. Never NaN.
struct CumCount {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x == x) n_ += 1.0; return n_; }
  void reset() { n_ = 0.0; }
 private:
  double n_ = 0.0;
};

// Number of true rows so far (nonzero, not NaN). Never NaN.
struct CumCountIf {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double c) { if (sx::flag(c)) n_ += 1.0; return n_; }
  void reset() { n_ = 0.0; }
 private:
  double n_ = 0.0;
};

// Running sum of x over rows where cond is true. A true row with NaN x gives NaN and is skipped.
struct CumSumIf {
  static constexpr int inputs = 2;
  static constexpr std::int64_t memory = -1;
  double push(double x, double cond) {
    if (sx::flag(cond)) { if (x != x) return NaN; s_.add(x); }
    return s_.value();
  }
  void reset() { s_.clear(); }
 private:
  sx::KSum s_;
};

struct CumAbsSum {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; s_.add(std::fabs(x)); return s_.value(); }
  void reset() { s_.clear(); }
 private:
  sx::KSum s_;
};

struct CumSumSq {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; s_.add(x * x); return s_.value(); }
  void reset() { s_.clear(); }
 private:
  sx::KSum s_;
};

struct CumRange {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_) { lo_ = hi_ = x; has_ = true; } else { if (x > hi_) hi_ = x; if (x < lo_) lo_ = x; }
    return hi_ - lo_;
  }
  void reset() { has_ = false; }
 private:
  double lo_ = 0.0, hi_ = 0.0; bool has_ = false;
};

// Row index (0-based, NaN rows counted) of the first occurrence of the running maximum / minimum.
struct CumArgmax {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    ++t_;
    if (x != x) return NaN;
    if (!has_ || x > m_) { m_ = x; at_ = t_; has_ = true; }
    return static_cast<double>(at_);
  }
  void reset() { has_ = false; t_ = -1; at_ = 0; }
 private:
  double m_ = 0.0; bool has_ = false; std::int64_t t_ = -1, at_ = 0;
};

struct CumArgmin {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    ++t_;
    if (x != x) return NaN;
    if (!has_ || x < m_) { m_ = x; at_ = t_; has_ = true; }
    return static_cast<double>(at_);
  }
  void reset() { has_ = false; t_ = -1; at_ = 0; }
 private:
  double m_ = 0.0; bool has_ = false; std::int64_t t_ = -1, at_ = 0;
};

// Fractional drawdown from the running maximum: x / max - 1 (<= 0). NaN while the running maximum is 0.
struct RunningDrawdown {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_ || x > hwm_) hwm_ = x;
    has_ = true;
    return hwm_ == 0.0 ? NaN : x / hwm_ - 1.0;
  }
  void reset() { has_ = false; }
 private:
  double hwm_ = 0.0; bool has_ = false;
};

// Drawdown in the units of x: x - running maximum (<= 0).
struct RunningDrawdownAbs {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_ || x > hwm_) hwm_ = x;
    has_ = true;
    return x - hwm_;
  }
  void reset() { has_ = false; }
 private:
  double hwm_ = 0.0; bool has_ = false;
};

// Most negative fractional drawdown so far.
struct RunningMaxDrawdown {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_ || x > hwm_) hwm_ = x;
    has_ = true;
    if (hwm_ == 0.0) return NaN;
    double d = x / hwm_ - 1.0;
    if (!any_ || d < worst_) { worst_ = d; any_ = true; }
    return worst_;
  }
  void reset() { has_ = false; any_ = false; }
 private:
  double hwm_ = 0.0, worst_ = 0.0; bool has_ = false, any_ = false;
};

// Fractional run-up from the running minimum: x / min - 1 (>= 0). NaN while the running minimum is 0.
struct RunUp {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_ || x < lo_) lo_ = x;
    has_ = true;
    return lo_ == 0.0 ? NaN : x / lo_ - 1.0;
  }
  void reset() { has_ = false; }
 private:
  double lo_ = 0.0; bool has_ = false;
};

// Rows since the running maximum was last matched or exceeded (0 on a new or equal high).
struct DrawdownDuration {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) {
    if (x != x) return NaN;
    if (!has_ || x >= hwm_) { hwm_ = x; since_ = 0; } else { ++since_; }
    has_ = true;
    return static_cast<double>(since_);
  }
  void reset() { has_ = false; since_ = 0; }
 private:
  double hwm_ = 0.0; bool has_ = false; std::int64_t since_ = 0;
};

// Rows since cond was last true (0 on a true row); NaN before the first true row. NaN cond counts as false.
struct BarsSince {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double c) {
    if (sx::flag(c)) { since_ = 0; seen_ = true; } else if (seen_) { ++since_; }
    return seen_ ? static_cast<double>(since_) : NaN;
  }
  void reset() { seen_ = false; since_ = 0; }
 private:
  bool seen_ = false; std::int64_t since_ = 0;
};

namespace sx {
struct StreakCore {
  double prev = 0.0; bool has = false; double up = 0.0, dn = 0.0;
  void clear() { has = false; up = dn = 0.0; }
  // returns false on the first valid row (no previous value yet)
  bool push(double x) {
    if (!has) { has = true; prev = x; return false; }
    if (x > prev) { up += 1.0; dn = 0.0; } else if (x < prev) { dn += 1.0; up = 0.0; } else { up = dn = 0.0; }
    prev = x;
    return true;
  }
};
}  // namespace sx

// Consecutive rows with x greater than the previous row's x.
struct StreakUp {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; return c_.push(x) ? c_.up : NaN; }
  void reset() { c_.clear(); }
 private:
  sx::StreakCore c_;
};

struct StreakDown {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; return c_.push(x) ? c_.dn : NaN; }
  void reset() { c_.clear(); }
 private:
  sx::StreakCore c_;
};

// Signed streak: +k after k consecutive rises, -k after k consecutive falls, 0 on an unchanged row.
struct Streak {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x != x) return NaN; return c_.push(x) ? c_.up - c_.dn : NaN; }
  void reset() { c_.clear(); }
 private:
  sx::StreakCore c_;
};

struct ConsecutiveTrue {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double c) { n_ = sx::flag(c) ? n_ + 1.0 : 0.0; return n_; }
  void reset() { n_ = 0.0; }
 private:
  double n_ = 0.0;
};

struct ConsecutiveFalse {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double c) { n_ = sx::flag(c) ? 0.0 : n_ + 1.0; return n_; }
  void reset() { n_ = 0.0; }
 private:
  double n_ = 0.0;
};

// Compounded return: prod(1 + r) - 1.
struct CumReturn {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double r) { if (r != r) return NaN; p_ *= 1.0 + r; return p_ - 1.0; }
  void reset() { p_ = 1.0; }
 private:
  double p_ = 1.0;
};

// Equity curve: start * prod(1 + r).
struct EquityCurve {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  explicit EquityCurve(double start = 1.0) : start_(start), p_(start) {}
  double push(double r) { if (r != r) return NaN; p_ *= 1.0 + r; return p_; }
  void reset() { p_ = start_; }
 private:
  double start_, p_;
};

// Forward fill: the last non-NaN value; NaN until the first one. Never skips a row.
struct Ffill {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (x == x) { last_ = x; } return last_; }
  void reset() { last_ = NaN; }
 private:
  double last_ = NaN;
};

// The first non-NaN value of the series, repeated (an anchor); NaN before it.
struct CumFirst {
  static constexpr int inputs = 1;
  static constexpr std::int64_t memory = -1;
  double push(double x) { if (!has_ && x == x) { first_ = x; has_ = true; } return has_ ? first_ : NaN; }
  void reset() { has_ = false; first_ = NaN; }
 private:
  double first_ = NaN; bool has_ = false;
};

}  // namespace scrub::math
