// Candlestick patterns. Single-bar patterns are pure functions of (open, high, low, close); multi-bar patterns are
// stream classes over the last 2 or 3 bars (see streams.hpp for the class contract). Every pattern returns +1 (bullish),
// -1 (bearish) or 0 (none); non-directional patterns return 1 or 0. Patterns look at the bar shapes only and carry no
// trend context (a hammer is any hammer-shaped bar, not only one after a decline). NaN in any involved bar gives NaN;
// a zero-range bar is never a pattern. Stream classes are NaN until their bar history is complete.
#pragma once
#include <cmath>
#include <cstdint>
#include <tuple>

#include "streams.hpp"

#define SCRUB_IX_STREAM(N) static constexpr int inputs = N; static constexpr std::int64_t memory = -1;

namespace scrub::math {

namespace cdl {
struct Bar {
  double o = NaN, h = NaN, l = NaN, c = NaN;
  bool ok() const { return o == o && h == h && l == l && c == c; }
  double rng() const { return h - l; }
  double body() const { return std::fabs(c - o); }
  double top() const { return o > c ? o : c; }
  double bot() const { return o < c ? o : c; }
  double upper() const { return h - top(); }
  double lower() const { return bot() - l; }
};
inline double sgn(double x) { return x > 0.0 ? 1.0 : (x < 0.0 ? -1.0 : 0.0); }
}  // namespace cdl

// Doji: body no larger than body_pct of the bar range (default 10%). Returns 1 or 0.
inline double doji(double open, double high, double low, double close, double body_pct = 0.1) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok() || body_pct != body_pct) return NaN;
  return (b.rng() > 0.0 && b.body() <= body_pct * b.rng()) ? 1.0 : 0.0;
}

// Hammer shape: long lower shadow (>= 60% of the range and >= 2 bodies), almost no upper shadow (<= 10% of the range).
// Returns +1 or 0.
inline double hammer(double open, double high, double low, double close) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok()) return NaN;
  const double r = b.rng();
  return (r > 0.0 && b.lower() >= 2.0 * b.body() && b.lower() >= 0.6 * r && b.upper() <= 0.1 * r) ? 1.0 : 0.0;
}

// Hanging man: the hammer shape read as a bearish signal. Returns -1 or 0.
inline double hanging_man(double open, double high, double low, double close) {
  const double v = hammer(open, high, low, close);
  return v == 1.0 ? -1.0 : v;
}

// Inverted hammer shape: long upper shadow (>= 60% of the range and >= 2 bodies), almost no lower shadow. Returns +1 or 0.
inline double inverted_hammer(double open, double high, double low, double close) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok()) return NaN;
  const double r = b.rng();
  return (r > 0.0 && b.upper() >= 2.0 * b.body() && b.upper() >= 0.6 * r && b.lower() <= 0.1 * r) ? 1.0 : 0.0;
}

// Shooting star: the inverted-hammer shape read as a bearish signal. Returns -1 or 0.
inline double shooting_star(double open, double high, double low, double close) {
  const double v = inverted_hammer(open, high, low, close);
  return v == 1.0 ? -1.0 : v;
}

// Marubozu: both shadows at most 5% of the range. +1 for an up bar, -1 for a down bar, 0 otherwise.
inline double marubozu(double open, double high, double low, double close) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok()) return NaN;
  const double r = b.rng();
  return (r > 0.0 && b.upper() <= 0.05 * r && b.lower() <= 0.05 * r) ? cdl::sgn(close - open) : 0.0;
}

// Spinning top: non-zero body of at most 30% of the range with both shadows at least as long as the body.
// +1 for an up bar, -1 for a down bar, 0 otherwise.
inline double spinning_top(double open, double high, double low, double close) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok()) return NaN;
  const double r = b.rng(), bd = b.body();
  return (r > 0.0 && bd > 0.0 && bd <= 0.3 * r && b.upper() >= bd && b.lower() >= bd) ? cdl::sgn(close - open) : 0.0;
}

// Pin bar: one shadow takes at least tail_pct (default 66%) of the range. +1 for a long lower tail, -1 for a long upper tail.
inline double pin_bar(double open, double high, double low, double close, double tail_pct = 0.66) {
  const cdl::Bar b{open, high, low, close};
  if (!b.ok() || tail_pct != tail_pct) return NaN;
  const double r = b.rng();
  if (!(r > 0.0)) return 0.0;
  if (b.lower() >= tail_pct * r) return 1.0;
  if (b.upper() >= tail_pct * r) return -1.0;
  return 0.0;
}

// Size of the real body: |close - open|.
inline double real_body(double open, double close) { return std::fabs(close - open); }
// Upper shadow: high - max(open, close).
inline double upper_shadow(double open, double high, double close) {
  if (open != open || high != high || close != close) return NaN;
  return high - (open > close ? open : close);
}
// Lower shadow: min(open, close) - low.
inline double lower_shadow(double open, double low, double close) {
  if (open != open || low != low || close != close) return NaN;
  return (open < close ? open : close) - low;
}

// Engulfing (TA-Lib rules): the body covers the previous opposite-colour body. +1 bullish, -1 bearish.
struct Engulfing {
  SCRUB_IX_STREAM(4)
  Engulfing() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, p = p_;
    p_ = b;
    if (!b.ok() || !p.ok()) return NaN;
    if (b.c > b.o && p.c < p.o && ((b.c >= p.o && b.o < p.c) || (b.c > p.o && b.o <= p.c))) return 1.0;
    if (b.c < b.o && p.c > p.o && ((b.o >= p.c && b.c < p.o) || (b.o > p.c && b.c <= p.o))) return -1.0;
    return 0.0;
  }
  void reset() { p_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 2; }
 private:
  cdl::Bar p_;
};

// Harami: the body lies strictly inside the previous opposite-colour body. +1 bullish, -1 bearish.
struct Harami {
  SCRUB_IX_STREAM(4)
  Harami() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, p = p_;
    p_ = b;
    if (!b.ok() || !p.ok()) return NaN;
    if (p.c < p.o && b.c > b.o && b.o > p.c && b.c < p.o) return 1.0;
    if (p.c > p.o && b.c < b.o && b.o < p.c && b.c > p.o) return -1.0;
    return 0.0;
  }
  void reset() { p_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 2; }
 private:
  cdl::Bar p_;
};

// Inside bar: high below the previous high and low above the previous low. Returns 1 or 0.
struct InsideBar {
  SCRUB_IX_STREAM(2)
  InsideBar() = default;
  double push(double h, double l) {
    const double ph = ph_, pl = pl_;
    ph_ = h; pl_ = l;
    if (h != h || l != l || ph != ph || pl != pl) return NaN;
    return (h < ph && l > pl) ? 1.0 : 0.0;
  }
  void reset() { ph_ = pl_ = NaN; }
  std::int64_t memory_rows() const { return 2; }
 private:
  double ph_ = NaN, pl_ = NaN;
};

// Outside bar: high above the previous high and low below the previous low. Returns 1 or 0.
struct OutsideBar {
  SCRUB_IX_STREAM(2)
  OutsideBar() = default;
  double push(double h, double l) {
    const double ph = ph_, pl = pl_;
    ph_ = h; pl_ = l;
    if (h != h || l != l || ph != ph || pl != pl) return NaN;
    return (h > ph && l < pl) ? 1.0 : 0.0;
  }
  void reset() { ph_ = pl_ = NaN; }
  std::int64_t memory_rows() const { return 2; }
 private:
  double ph_ = NaN, pl_ = NaN;
};

// Piercing line (+1): after a down bar, an up bar opens below the previous low and closes above the midpoint of the
// previous body but below its open.
struct PiercingLine {
  SCRUB_IX_STREAM(4)
  PiercingLine() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, p = p_;
    p_ = b;
    if (!b.ok() || !p.ok()) return NaN;
    return (p.c < p.o && b.c > b.o && b.o < p.l && b.c < p.o && b.c > p.c + 0.5 * (p.o - p.c)) ? 1.0 : 0.0;
  }
  void reset() { p_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 2; }
 private:
  cdl::Bar p_;
};

// Dark cloud cover (-1): after an up bar, a down bar opens above the previous high and closes below the midpoint of the
// previous body but above its open.
struct DarkCloudCover {
  SCRUB_IX_STREAM(4)
  DarkCloudCover() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, p = p_;
    p_ = b;
    if (!b.ok() || !p.ok()) return NaN;
    return (p.c > p.o && b.c < b.o && b.o > p.h && b.c > p.o && b.c < p.c - 0.5 * (p.c - p.o)) ? -1.0 : 0.0;
  }
  void reset() { p_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 2; }
 private:
  cdl::Bar p_;
};

// Morning star (+1): long down bar (body >= 60% of its range), a small body (<= 30% of the first body) gapping below
// the first body, then an up bar closing above the midpoint of the first body.
struct MorningStar {
  SCRUB_IX_STREAM(4)
  MorningStar() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, a = p2_, m = p1_;
    p2_ = p1_; p1_ = b;
    if (!b.ok() || !a.ok() || !m.ok()) return NaN;
    const bool first = a.c < a.o && a.rng() > 0.0 && a.body() >= 0.6 * a.rng();
    const bool mid = m.body() <= 0.3 * a.body() && m.top() < a.c;
    const bool last = b.c > b.o && b.c > 0.5 * (a.o + a.c);
    return (first && mid && last) ? 1.0 : 0.0;
  }
  void reset() { p1_ = p2_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 3; }
 private:
  cdl::Bar p1_, p2_;
};

// Evening star (-1): long up bar, a small body gapping above the first body, then a down bar closing below its midpoint.
struct EveningStar {
  SCRUB_IX_STREAM(4)
  EveningStar() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, a = p2_, m = p1_;
    p2_ = p1_; p1_ = b;
    if (!b.ok() || !a.ok() || !m.ok()) return NaN;
    const bool first = a.c > a.o && a.rng() > 0.0 && a.body() >= 0.6 * a.rng();
    const bool mid = m.body() <= 0.3 * a.body() && m.bot() > a.c;
    const bool last = b.c < b.o && b.c < 0.5 * (a.o + a.c);
    return (first && mid && last) ? -1.0 : 0.0;
  }
  void reset() { p1_ = p2_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 3; }
 private:
  cdl::Bar p1_, p2_;
};

// Three white soldiers (+1): three up bars with bodies >= 60% of their range, each opening inside the previous body and
// closing above the previous close.
struct ThreeWhiteSoldiers {
  SCRUB_IX_STREAM(4)
  ThreeWhiteSoldiers() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, a = p2_, m = p1_;
    p2_ = p1_; p1_ = b;
    if (!b.ok() || !a.ok() || !m.ok()) return NaN;
    auto strong = [](const cdl::Bar& x) { return x.c > x.o && x.rng() > 0.0 && x.body() >= 0.6 * x.rng(); };
    const bool ok = strong(a) && strong(m) && strong(b) && m.c > a.c && m.o > a.o && m.o < a.c && b.c > m.c && b.o > m.o && b.o < m.c;
    return ok ? 1.0 : 0.0;
  }
  void reset() { p1_ = p2_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 3; }
 private:
  cdl::Bar p1_, p2_;
};

// Three black crows (-1): mirror image of three white soldiers.
struct ThreeBlackCrows {
  SCRUB_IX_STREAM(4)
  ThreeBlackCrows() = default;
  double push(double o, double h, double l, double c) {
    const cdl::Bar b{o, h, l, c}, a = p2_, m = p1_;
    p2_ = p1_; p1_ = b;
    if (!b.ok() || !a.ok() || !m.ok()) return NaN;
    auto strong = [](const cdl::Bar& x) { return x.c < x.o && x.rng() > 0.0 && x.body() >= 0.6 * x.rng(); };
    const bool ok = strong(a) && strong(m) && strong(b) && m.c < a.c && m.o < a.o && m.o > a.c && b.c < m.c && b.o < m.o && b.o > m.c;
    return ok ? -1.0 : 0.0;
  }
  void reset() { p1_ = p2_ = cdl::Bar{}; }
  std::int64_t memory_rows() const { return 3; }
 private:
  cdl::Bar p1_, p2_;
};

}  // namespace scrub::math

#undef SCRUB_IX_STREAM
