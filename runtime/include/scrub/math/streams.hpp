// Shared building blocks for `stream` catalog functions, plus the stream_apply helpers.
//
// ---------------------------------------------------------------------------------------------------------
// stream_apply (used by the compiler to vectorize a stream function over whole columns)
//
//   template <class S, class... Cols> auto scrub::math::stream_apply(S s, const Cols&... cols);
//     S      a stream class instance, already constructed with its constructor parameters (taken by value;
//            reset() is called first, so a used instance is fine).
//     cols   exactly S::inputs columns (std::vector<double>, std::span<const double>, Vec ...: anything
//            convertible to std::span<const double>), all the same length.
//     result one output row per input row. std::vector<double> when push() returns double, otherwise a
//            std::tuple<std::vector<double>, ...> with one vector per tuple element. If the column lengths
//            differ the result holds empty vectors. Equivalent to calling s.push(...) row by row.
//
//   template <class S> void scrub::math::stream_apply_range(S& s, std::int64_t from, std::int64_t to,
//        const std::array<const double*, S::inputs>& in, const std::array<double*, stream_outputs<S>>& out);
//     Feeds rows [from, to) of the raw input columns to `s` (its state carries on from wherever it is) and
//     stores output k of row i at out[k][i]. The compiler uses this to replay or catch up after a jmp.
//
//   stream_outputs<S>        number of values push() returns (1 for double, N for std::tuple<double x N>)
//   stream_memory(const S&)  rows of history that determine one output: S::memory when it is >= 0, else
//                            s.memory_rows() when the class has it (windows whose length is a constructor
//                            parameter), else -1 (recursive / unbounded: replay from the first row).
//
// Class contract (docs/CATALOG.md): `static constexpr int inputs`, `static constexpr std::int64_t memory`,
// constructor takes the non-input sig params, `push(inputs...)`, `reset()`. `memory` is a static constant, so a
// class whose window length is a constructor parameter reports memory = -1 and additionally has a non-static
// `std::int64_t memory_rows() const` (exact number of most recent rows, current included, that determine the
// output; replaying only that many rows into a fresh instance reproduces the output bit-for-bit up to
// compensated-summation rounding). Flag / condition inputs (sig type bool) are passed to push() as doubles:
// nonzero and not NaN means true.
//
// NaN policy used by the whole stream library:
//   * windowed classes: a window that contains a NaN input gives NaN output until the NaN has left the window.
//   * recursive classes: a row with any NaN input gives NaN output and leaves the state untouched (the row is
//     skipped as if it were absent); the warm-up counts valid rows only.
//   * an invalid constructor parameter (n < 1, ...) makes every output NaN.
// Never compile this library with -ffast-math: compensated summation relies on IEEE semantics.
// ---------------------------------------------------------------------------------------------------------
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include "../core.hpp"

namespace scrub::math {

namespace detail {
template <class S, std::size_t... I>
auto stream_push_type(std::index_sequence<I...>) -> decltype(std::declval<S&>().push((static_cast<void>(I), 0.0)...));
template <class T>
struct stream_arity { static constexpr std::size_t value = 1; };
template <class... T>
struct stream_arity<std::tuple<T...>> { static constexpr std::size_t value = sizeof...(T); };
template <std::size_t... I>
auto stream_vec_tuple(std::index_sequence<I...>) -> std::tuple<decltype((static_cast<void>(I), std::vector<double>{}))...>;
template <class S, std::size_t... I>
inline auto stream_push_row(S& s, const std::array<const double*, S::inputs>& in, std::int64_t i, std::index_sequence<I...>) {
  return s.push(in[I][i]...);
}
}  // namespace detail

template <class S>
using stream_result_t = decltype(detail::stream_push_type<S>(std::make_index_sequence<S::inputs>{}));
template <class S>
inline constexpr std::size_t stream_outputs = detail::stream_arity<stream_result_t<S>>::value;

template <class S>
inline std::int64_t stream_memory(const S& s) {
  if constexpr (S::memory >= 0) {
    return S::memory;
  } else if constexpr (requires { s.memory_rows(); }) {
    return static_cast<std::int64_t>(s.memory_rows());
  } else {
    return -1;
  }
}

template <class S>
inline void stream_apply_range(S& s, std::int64_t from, std::int64_t to, const std::array<const double*, S::inputs>& in,
                               const std::array<double*, stream_outputs<S>>& out) {
  constexpr std::size_t K = stream_outputs<S>;
  for (std::int64_t i = from; i < to; ++i) {
    auto r = detail::stream_push_row(s, in, i, std::make_index_sequence<S::inputs>{});
    if constexpr (K == 1) {
      out[0][i] = r;
    } else {
      [&]<std::size_t... J>(std::index_sequence<J...>) { ((out[J][i] = std::get<J>(r)), ...); }(std::make_index_sequence<K>{});
    }
  }
}

template <class S, class... Cols>
inline auto stream_apply(S s, const Cols&... cols) {
  static_assert(sizeof...(Cols) == S::inputs, "stream_apply: wrong number of input columns");
  constexpr std::size_t K = stream_outputs<S>;
  using Out = std::conditional_t<K == 1, std::vector<double>, decltype(detail::stream_vec_tuple(std::make_index_sequence<K>{}))>;
  s.reset();
  const std::array<std::span<const double>, S::inputs> sp{std::span<const double>(cols)...};
  Out out{};
  std::array<std::vector<double>*, K> vp{};
  if constexpr (K == 1) {
    vp[0] = &out;
  } else {
    [&]<std::size_t... J>(std::index_sequence<J...>) { ((vp[J] = &std::get<J>(out)), ...); }(std::make_index_sequence<K>{});
  }
  const std::size_t n = sp[0].size();
  for (const auto& c : sp)
    if (c.size() != n) return out;
  std::array<const double*, S::inputs> in{};
  for (std::size_t j = 0; j < S::inputs; ++j) in[j] = sp[j].data();
  std::array<double*, K> op{};
  for (std::size_t k = 0; k < K; ++k) {
    vp[k]->assign(n, NaN);
    op[k] = vp[k]->data();
  }
  stream_apply_range(s, 0, static_cast<std::int64_t>(n), in, op);
  return out;
}

// ---------------------------------------------------------------------------------------------------------
// Building blocks (namespace sx). All are plain structs/classes with init()/clear(); no allocation after init.
// ---------------------------------------------------------------------------------------------------------
namespace sx {

using i64 = std::int64_t;

inline bool nan_(double x) { return x != x; }
inline bool flag(double x) { return x != 0.0 && x == x; }
inline double sgn(double x) { return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0); }
// ratio that is NaN when the denominator is zero (0/0 and x/0 are undefined for indicators)
inline double ratio(double a, double b) { return b == 0.0 ? NaN : a / b; }
inline double max2(double a, double b) { return a > b ? a : b; }
inline double min2(double a, double b) { return a < b ? a : b; }
template <class... T>
inline bool any_nan(T... v) { return ((v != v) || ...); }
template <std::size_t N>
inline std::array<double, N> nan_array() { std::array<double, N> a; a.fill(NaN); return a; }

// Neumaier-compensated running sum.
struct KSum {
  double s = 0.0, c = 0.0;
  void add(double x) {
    double t = s + x;
    if (std::fabs(s) >= std::fabs(x)) c += (s - t) + x; else c += (x - t) + s;
    s = t;
  }
  double value() const { return s + c; }
  void clear() { s = 0.0; c = 0.0; }
};

// Ring buffer whose most recent min(size, cap) values are always one contiguous chronological block
// (the storage is doubled), so window algorithms can take a plain pointer.
class Ring {
 public:
  Ring() = default;
  explicit Ring(i64 n) { init(n); }
  void init(i64 n) { n_ = n < 1 ? 1 : n; buf_.assign(static_cast<std::size_t>(2 * n_), 0.0); pos_ = 0; cnt_ = 0; }
  void clear() { pos_ = 0; cnt_ = 0; }
  i64 cap() const { return n_; }
  i64 size() const { return cnt_; }
  bool full() const { return cnt_ == n_; }
  void push(double x) {
    buf_[static_cast<std::size_t>(pos_)] = x;
    buf_[static_cast<std::size_t>(pos_ + n_)] = x;
    if (++pos_ == n_) pos_ = 0;
    if (cnt_ < n_) ++cnt_;
  }
  const double* data() const { return buf_.data() + start(); }
  std::span<const double> window() const { return {data(), static_cast<std::size_t>(cnt_)}; }
  double oldest() const { return data()[0]; }
  double newest() const { return data()[cnt_ - 1]; }
  double back(i64 j = 0) const { return data()[cnt_ - 1 - j]; }   // value pushed j rows ago (0 = latest)
  double operator[](i64 k) const { return data()[k]; }            // k-th oldest
 private:
  i64 start() const { i64 s = pos_ - cnt_; return s < 0 ? s + n_ : s; }
  std::vector<double> buf_;
  i64 n_ = 1, pos_ = 0, cnt_ = 0;
};

// Exponential smoother core: y += a (x - y). The first `seed` valid inputs are averaged to seed y
// (seed = 1 starts from the first value). NaN inputs return NaN and do not touch the state.
struct Smooth {
  double a = 1.0, acc = 0.0, y = NaN;
  i64 seed = 1, cnt = 0;
  void init(double alpha, i64 seed_n) { a = alpha; seed = seed_n < 1 ? 1 : seed_n; clear(); }
  void clear() { acc = 0.0; y = NaN; cnt = 0; }
  bool ready() const { return cnt >= seed; }
  double push(double x) {
    if (x != x) return NaN;
    if (cnt < seed) {
      acc += x;
      if (++cnt < seed) return NaN;
      y = acc / static_cast<double>(seed);
      return y;
    }
    y += a * (x - y);
    return y;
  }
};

// Sliding-window sum with NaN counter; refreshed every cap pushes to bound drift. valid() = full and NaN free.
class WinSum {
 public:
  void init(i64 n) { r_.init(n); clear(); }
  void clear() { r_.clear(); s_.clear(); nan_ = 0; since_ = 0; }
  bool push(double x) {
    if (r_.full()) {
      double o = r_.oldest();
      if (o != o) --nan_; else s_.add(-o);
    }
    r_.push(x);
    if (x != x) ++nan_; else s_.add(x);
    if (++since_ >= r_.cap()) refresh();
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  double sum() const { return s_.value(); }
  double mean() const { return s_.value() / static_cast<double>(r_.cap()); }
  const Ring& ring() const { return r_; }
  i64 n() const { return r_.cap(); }
 private:
  void refresh() {
    since_ = 0;
    s_.clear();
    for (double v : r_.window()) if (v == v) s_.add(v);
  }
  Ring r_;
  KSum s_;
  i64 nan_ = 0, since_ = 0;
};

// Sliding window with shifted power sums (orders 1..4) for variance, skewness, kurtosis in O(1).
class Win1 {
 public:
  void init(i64 n) { r_.init(n); clear(); }
  void clear() { r_.clear(); nan_ = 0; since_ = 0; shift_ = 0.0; have_ = false; zero(); }
  bool push(double x) {
    if (r_.full()) {
      double o = r_.oldest();
      if (o != o) --nan_; else add(o - shift_, -1.0);
    }
    r_.push(x);
    if (x != x) {
      ++nan_;
    } else {
      if (!have_) { shift_ = x; have_ = true; }
      add(x - shift_, 1.0);
    }
    if (++since_ >= r_.cap()) refresh();
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  i64 n() const { return r_.cap(); }
  const Ring& ring() const { return r_; }
  double mean() const { return shift_ + s1_.value() / dn(); }
  // central sums about the window mean; clamped so that variance is never negative
  double m2() const { double mu = s1_.value() / dn(); double v = s2_.value() - dn() * mu * mu; return v < 0.0 ? 0.0 : v; }
  double m3() const { double mu = s1_.value() / dn(); return s3_.value() - 3.0 * mu * s2_.value() + 2.0 * dn() * mu * mu * mu; }
  double m4() const {
    double mu = s1_.value() / dn();
    double mu2 = mu * mu;
    return s4_.value() - 4.0 * mu * s3_.value() + 6.0 * mu2 * s2_.value() - 3.0 * dn() * mu2 * mu2;
  }
  // true when the spread is indistinguishable from rounding noise (constant window)
  bool flat() const { double mu = mean(); double v = m2(); return v <= 1e-22 * dn() * mu * mu || v <= 4e-14 * s2_.value(); }
  double var(int ddof) const { double d = dn() - ddof; return d <= 0.0 ? NaN : (flat() ? 0.0 : m2() / d); }
 private:
  double dn() const { return static_cast<double>(r_.cap()); }
  void zero() { s1_.clear(); s2_.clear(); s3_.clear(); s4_.clear(); }
  void add(double d, double sign) {
    double d2 = d * d;
    s1_.add(sign * d); s2_.add(sign * d2); s3_.add(sign * d2 * d); s4_.add(sign * d2 * d2);
  }
  void refresh() {
    since_ = 0;
    double sum = 0.0; i64 k = 0;
    for (double v : r_.window()) if (v == v) { sum += v; ++k; }
    if (k == 0) return;
    shift_ = sum / static_cast<double>(k);
    have_ = true;
    zero();
    for (double v : r_.window()) if (v == v) add(v - shift_, 1.0);
  }
  Ring r_;
  KSum s1_, s2_, s3_, s4_;
  double shift_ = 0.0;
  bool have_ = false;
  i64 nan_ = 0, since_ = 0;
};

// Two aligned sliding windows (x, y) with shifted sums for covariance, correlation and regression of y on x.
// A pair with a NaN in either member poisons the window until it leaves.
class Win2 {
 public:
  void init(i64 n) { rx_.init(n); ry_.init(n); clear(); }
  void clear() { rx_.clear(); ry_.clear(); nan_ = 0; since_ = 0; sx_ = sy_ = 0.0; have_ = false; zero(); }
  bool push(double x, double y) {
    if (rx_.full()) {
      double ox = rx_.oldest(), oy = ry_.oldest();
      if (ox != ox || oy != oy) --nan_; else add(ox - sx_, oy - sy_, -1.0);
    }
    rx_.push(x); ry_.push(y);
    if (x != x || y != y) {
      ++nan_;
    } else {
      if (!have_) { sx_ = x; sy_ = y; have_ = true; }
      add(x - sx_, y - sy_, 1.0);
    }
    if (++since_ >= rx_.cap()) refresh();
    return rx_.full();
  }
  bool valid() const { return rx_.full() && nan_ == 0; }
  i64 n() const { return rx_.cap(); }
  double mean_x() const { return sx_ + a_.value() / dn(); }
  double mean_y() const { return sy_ + b_.value() / dn(); }
  double sxx() const { double m = a_.value() / dn(); double v = aa_.value() - dn() * m * m; return v < 0.0 ? 0.0 : v; }
  double syy() const { double m = b_.value() / dn(); double v = bb_.value() - dn() * m * m; return v < 0.0 ? 0.0 : v; }
  double sxy() const { return ab_.value() - a_.value() * b_.value() / dn(); }
  bool flat_x() const { double m = mean_x(); double v = sxx(); return v <= 1e-22 * dn() * m * m || v <= 4e-14 * aa_.value(); }
  bool flat_y() const { double m = mean_y(); double v = syy(); return v <= 1e-22 * dn() * m * m || v <= 4e-14 * bb_.value(); }
 private:
  double dn() const { return static_cast<double>(rx_.cap()); }
  void zero() { a_.clear(); b_.clear(); aa_.clear(); bb_.clear(); ab_.clear(); }
  void add(double dx, double dy, double s) { a_.add(s * dx); b_.add(s * dy); aa_.add(s * dx * dx); bb_.add(s * dy * dy); ab_.add(s * dx * dy); }
  void refresh() {
    since_ = 0;
    double mx = 0.0, my = 0.0; i64 k = 0;
    const double* px = rx_.data(); const double* py = ry_.data();
    for (i64 i = 0; i < rx_.size(); ++i) if (px[i] == px[i] && py[i] == py[i]) { mx += px[i]; my += py[i]; ++k; }
    if (k == 0) return;
    sx_ = mx / static_cast<double>(k); sy_ = my / static_cast<double>(k); have_ = true;
    zero();
    for (i64 i = 0; i < rx_.size(); ++i) if (px[i] == px[i] && py[i] == py[i]) add(px[i] - sx_, py[i] - sy_, 1.0);
  }
  Ring rx_, ry_;
  KSum a_, b_, aa_, bb_, ab_;
  double sx_ = 0.0, sy_ = 0.0;
  bool have_ = false;
  i64 nan_ = 0, since_ = 0;
};

// Least-squares line of the window values against the row position j = 0 (oldest) .. n-1 (newest), O(1) per push.
// slope/intercept are for y = intercept + slope * j; forecast(h) evaluates the line at j = n-1+h.
class WinReg {
 public:
  void init(i64 n) { r_.init(n); clear(); }
  void clear() { r_.clear(); nan_ = 0; since_ = 0; shift_ = 0.0; have_ = false; s_.clear(); t_.clear(); q_.clear(); }
  bool push(double x) {
    const double dn = static_cast<double>(r_.cap());
    double d = 0.0;
    if (x != x) { ++nan_; } else { if (!have_) { shift_ = x; have_ = true; } d = x - shift_; }
    if (r_.full()) {
      double o = r_.oldest();
      double od = 0.0;
      if (o != o) --nan_; else od = o - shift_;
      // T' = T - S + y0 + (n-1) y_new, S' = S - y0 + y_new
      t_.add(-s_.value() + od + (dn - 1.0) * d);
      s_.add(d - od);
      q_.add(d * d - od * od);
    } else {
      t_.add(static_cast<double>(r_.size()) * d);
      s_.add(d);
      q_.add(d * d);
    }
    r_.push(x);
    if (++since_ >= r_.cap()) refresh();
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  i64 n() const { return r_.cap(); }
  double mean() const { return shift_ + s_.value() / dn(); }
  // sum over j of (j - jbar)^2
  double sjj() const { double n = dn(); return n * (n * n - 1.0) / 12.0; }
  double sjy() const { double n = dn(); return t_.value() - (n - 1.0) / 2.0 * s_.value(); }
  double syy() const { double m = s_.value() / dn(); double v = q_.value() - dn() * m * m; return v < 0.0 ? 0.0 : v; }
  double slope() const { return dn() < 2.0 ? NaN : sjy() / sjj(); }
  double intercept() const { return mean() - slope() * (dn() - 1.0) / 2.0; }
  double forecast(double h) const { return mean() + slope() * (dn() - 1.0 + h - (dn() - 1.0) / 2.0); }
  double r2() const {
    double yy = syy();
    double my = mean();
    if (dn() < 2.0 || yy <= 1e-22 * dn() * my * my || yy <= 4e-14 * q_.value()) return NaN;
    double c = sjy();
    return c * c / (sjj() * yy);
  }
  const Ring& ring() const { return r_; }
 private:
  double dn() const { return static_cast<double>(r_.cap()); }
  void refresh() {
    since_ = 0;
    double sum = 0.0; i64 k = 0;
    for (double v : r_.window()) if (v == v) { sum += v; ++k; }
    if (k == 0) return;
    shift_ = sum / static_cast<double>(k);
    have_ = true;
    s_.clear(); t_.clear(); q_.clear();
    i64 j = 0;
    for (double v : r_.window()) {
      double d = v == v ? v - shift_ : 0.0;
      s_.add(d); t_.add(static_cast<double>(j) * d); q_.add(d * d);
      ++j;
    }
  }
  Ring r_;
  KSum s_, t_, q_;
  double shift_ = 0.0;
  bool have_ = false;
  i64 nan_ = 0, since_ = 0;
};

// Sliding-window maximum or minimum with the row index of the extreme, amortized O(1).
// Ties keep the most recent row. NaN values are never stored (a NaN cannot be an extreme); the owner tracks NaNs.
class MonoQ {
 public:
  void init(i64 n, bool is_max) { n_ = n < 1 ? 1 : n; max_ = is_max; v_.assign(static_cast<std::size_t>(n_), 0.0); ix_.assign(static_cast<std::size_t>(n_), 0); clear(); }
  void clear() { head_ = 0; cnt_ = 0; t_ = -1; }
  void push(double x) {
    ++t_;
    while (cnt_ > 0 && ix_[slot(0)] <= t_ - n_) { head_ = (head_ + 1) % n_; --cnt_; }
    if (x == x) {
      while (cnt_ > 0 && (max_ ? v_[slot(cnt_ - 1)] <= x : v_[slot(cnt_ - 1)] >= x)) --cnt_;
      i64 s = slot(cnt_);
      v_[static_cast<std::size_t>(s)] = x;
      ix_[static_cast<std::size_t>(s)] = t_;
      ++cnt_;
    }
  }
  bool empty() const { return cnt_ == 0; }
  double value() const { return v_[static_cast<std::size_t>(head_)]; }
  i64 index() const { return ix_[static_cast<std::size_t>(head_)]; }
  i64 t() const { return t_; }
 private:
  i64 slot(i64 k) const { return (head_ + k) % n_; }
  std::vector<double> v_;
  std::vector<i64> ix_;
  i64 n_ = 1, head_ = 0, cnt_ = 0, t_ = -1;
  bool max_ = true;
};

// Rolling max/min pair with NaN tracking: the building block for stochastic-type indicators and channels.
class WinExt {
 public:
  void init(i64 n) { n_ = n < 1 ? 1 : n; hi_.init(n_, true); lo_.init(n_, false); r_.init(n_); clear(); }
  void clear() { hi_.clear(); lo_.clear(); r_.clear(); nan_ = 0; }
  // push one row (high-like value, low-like value); returns true when the window is full
  bool push(double h, double l) {
    if (r_.full()) { double o = r_.oldest(); if (o != o) --nan_; }
    double bad = (h != h || l != l) ? NaN : 0.0;
    r_.push(bad);
    if (bad != bad) ++nan_;
    hi_.push(h); lo_.push(l);
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  double hi() const { return hi_.value(); }
  double lo() const { return lo_.value(); }
  i64 hi_ago() const { return hi_.t() - hi_.index(); }
  i64 lo_ago() const { return lo_.t() - lo_.index(); }
  i64 n() const { return n_; }
 private:
  MonoQ hi_, lo_;
  Ring r_;
  i64 n_ = 1, nan_ = 0;
};

// Sliding-window maximum or minimum with NaN tracking and bars-since-extreme.
class WinMono {
 public:
  void init(i64 n, bool is_max) { n_ = n < 1 ? 1 : n; q_.init(n_, is_max); r_.init(n_); clear(); }
  void clear() { q_.clear(); r_.clear(); nan_ = 0; }
  bool push(double x) {
    if (r_.full()) { double o = r_.oldest(); if (o != o) --nan_; }
    r_.push(x);
    if (x != x) ++nan_;
    q_.push(x);
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  double value() const { return q_.value(); }
  i64 ago() const { return q_.t() - q_.index(); }   // rows since the extreme (0 = current row); most recent on ties
  i64 n() const { return n_; }
 private:
  MonoQ q_;
  Ring r_;
  i64 n_ = 1, nan_ = 0;
};

// Online moments (Welford / Pebay): count, mean, central sums M2..M4. Used by expanding and cumulative statistics.
struct Moments {
  double n = 0.0, mean = 0.0, m2 = 0.0, m3 = 0.0, m4 = 0.0;
  void clear() { n = mean = m2 = m3 = m4 = 0.0; }
  void push(double x) {
    double n1 = n;
    n += 1.0;
    double d = x - mean, dn = d / n, dn2 = dn * dn, t1 = d * dn * n1;
    mean += dn;
    m4 += t1 * dn2 * (n * n - 3.0 * n + 3.0) + 6.0 * dn2 * m2 - 4.0 * dn * m3;
    m3 += t1 * dn * (n - 2.0) - 3.0 * dn * m2;
    m2 += t1;
  }
  bool flat() const { return m2 <= 1e-22 * n * mean * mean; }
  double var(int ddof) const { double d = n - ddof; return d <= 0.0 ? NaN : (flat() ? 0.0 : m2 / d); }
  double skew(bool bias) const {
    if (n < 3.0 || flat()) return NaN;
    double g1 = (m3 / n) / std::pow(m2 / n, 1.5);
    return bias ? g1 : g1 * std::sqrt(n * (n - 1.0)) / (n - 2.0);
  }
  double kurt(bool bias) const {
    if (n < 4.0 || flat()) return NaN;
    double g2 = (m4 / n) / ((m2 / n) * (m2 / n)) - 3.0;
    return bias ? g2 : (n - 1.0) / ((n - 2.0) * (n - 3.0)) * ((n + 1.0) * g2 + 6.0);
  }
};

// Sorted window for order statistics (median, quantile, rank, MAD). Insert/erase use a binary search plus a
// memmove of at most n doubles, which beats balanced trees for realistic window lengths.
class OrdWin {
 public:
  void init(i64 n) { r_.init(n); s_.clear(); s_.reserve(static_cast<std::size_t>(n < 1 ? 1 : n)); nan_ = 0; }
  void clear() { r_.clear(); s_.clear(); nan_ = 0; }
  bool push(double x) {
    if (r_.full()) {
      double o = r_.oldest();
      if (o != o) --nan_; else s_.erase(std::lower_bound(s_.begin(), s_.end(), o));
    }
    r_.push(x);
    if (x != x) ++nan_; else s_.insert(std::upper_bound(s_.begin(), s_.end(), x), x);
    return r_.full();
  }
  bool valid() const { return r_.full() && nan_ == 0; }
  i64 n() const { return r_.cap(); }
  const std::vector<double>& sorted() const { return s_; }
  const Ring& ring() const { return r_; }
  double median() const {
    std::size_t m = s_.size();
    return (m & 1) ? s_[m / 2] : 0.5 * (s_[m / 2 - 1] + s_[m / 2]);
  }
  // linear interpolation between order statistics (numpy default, "type 7"); q in [0, 1]
  double quantile(double q) const {
    std::size_t m = s_.size();
    double pos = q * static_cast<double>(m - 1);
    std::size_t lo = static_cast<std::size_t>(std::floor(pos));
    std::size_t hi = std::min(lo + 1, m - 1);
    double f = pos - static_cast<double>(lo);
    return f == 0.0 ? s_[lo] : s_[lo] + (s_[hi] - s_[lo]) * f;
  }
  i64 count_less(double x) const { return std::lower_bound(s_.begin(), s_.end(), x) - s_.begin(); }
  i64 count_leq(double x) const { return std::upper_bound(s_.begin(), s_.end(), x) - s_.begin(); }
 private:
  Ring r_;
  std::vector<double> s_;
  i64 nan_ = 0;
};

}  // namespace sx
}  // namespace scrub::math
