// changes.hpp / cumulative.hpp: lag semantics, NaN policy and spot values (expected values from pandas).
#include <scrub/math/changes.hpp>
#include <scrub/math/cumulative.hpp>
#include "check.hpp"
using namespace scrub;
using namespace scrub::math;

namespace {
const double nan_ = NaN;
}

// Regression: the lagged classes used a ring of n values, so they looked n - 1 rows back (Diff() was always 0).
TEST(lagged_classes_look_exactly_n_rows_back) {
  const std::vector<double> x = {10, 11, 13, 12, 16};
  const auto d1 = stream_apply(Diff(), x);  // default lag 1
  CHECK_NAN(d1[0]);
  CHECK_NEAR(d1[1], 1.0, 1e-15);
  CHECK_NEAR(d1[2], 2.0, 1e-15);
  CHECK_NEAR(d1[3], -1.0, 1e-15);
  CHECK_NEAR(d1[4], 4.0, 1e-15);
  const auto d2 = stream_apply(Diff(2), x);
  CHECK_NAN(d2[0]);
  CHECK_NAN(d2[1]);
  CHECK_NEAR(d2[2], 3.0, 1e-15);
  CHECK_NEAR(d2[3], 1.0, 1e-15);
  CHECK_NEAR(d2[4], 3.0, 1e-15);
  const auto pc = stream_apply(PctChange(2), x);
  CHECK_NAN(pc[1]);
  CHECK_NEAR(pc[2], 0.3, 1e-14);
  CHECK_NEAR(pc[4], 16.0 / 13.0 - 1.0, 1e-14);
  const auto lr = stream_apply(LogReturn(1), x);
  CHECK_NEAR(lr[1], std::log(1.1), 1e-14);
  const auto ro = stream_apply(Roc(2), x);
  CHECK_NEAR(ro[3], 100.0 * (12.0 / 11.0 - 1.0), 1e-12);
  const auto rr = stream_apply(Rocr(2), x);
  CHECK_NEAR(rr[2], 1.3, 1e-14);
  const auto r100 = stream_apply(Rocr100(2), x);
  CHECK_NEAR(r100[2], 130.0, 1e-12);
  const auto sl = stream_apply(Slope(2), x);
  CHECK_NAN(sl[1]);
  CHECK_NEAR(sl[2], 1.5, 1e-15);
  const auto ab = stream_apply(AbsChange(1), x);
  CHECK_NEAR(ab[3], 1.0, 1e-15);
  const auto di = stream_apply(Direction(1), x);
  CHECK_NEAR(di[1], 1.0, 1e-15);
  CHECK_NEAR(di[3], -1.0, 1e-15);
  const auto a2 = stream_apply(Diff2(1), x);
  CHECK_NAN(a2[1]);
  CHECK_NEAR(a2[2], 1.0, 1e-15);  // 13 - 2*11 + 10 ... = 1
  CHECK_NEAR(a2[3], -3.0, 1e-15);
  const auto bad = stream_apply(Diff(0), x);
  CHECK_NAN(bad[2]);
}

TEST(lagged_nan_policy) {
  const std::vector<double> x = {1, 2, nan_, 4, 5, 6};
  const auto d = stream_apply(Diff(2), x);
  CHECK_NAN(d[1]);
  CHECK_NAN(d[2]);  // current row NaN
  CHECK_NEAR(d[3], 2.0, 1e-15);  // 4 - 2
  CHECK_NAN(d[4]);  // row n back is NaN
  CHECK_NEAR(d[5], 2.0, 1e-15);
  // Direction used to return 0 (sgn of NaN) instead of NaN
  const auto s = stream_apply(Direction(2), x);
  CHECK_NAN(s[2]);
  CHECK_NEAR(s[3], 1.0, 1e-15);
  CHECK_NAN(s[4]);
}

TEST(crossings_and_moves) {
  const std::vector<double> a = {1, 2, 3, 4, 3, 2, 3};
  const std::vector<double> b(7, 2.5);
  const auto up = stream_apply(CrossesAbove(), a, b);
  const auto dn = stream_apply(CrossesBelow(), a, b);
  const auto both = stream_apply(Crosses(), a, b);
  CHECK_NAN(up[0]);
  CHECK_NEAR(up[2], 1.0, 1e-15);
  CHECK_NEAR(up[3], 0.0, 1e-15);
  CHECK_NEAR(dn[5], 1.0, 1e-15);
  CHECK_NEAR(both[2], 1.0, 1e-15);
  CHECK_NEAR(both[5], -1.0, 1e-15);
  CHECK_NEAR(both[6], 1.0, 1e-15);
  const auto lv = stream_apply(CrossesAboveLevel(2.5), a);
  CHECK_NEAR(lv[2], 1.0, 1e-15);
  const auto um = stream_apply(UpMove(), a);
  const auto dm = stream_apply(DownMove(), a);
  CHECK_NAN(um[0]);
  CHECK_NEAR(um[1], 1.0, 1e-15);
  CHECK_NEAR(dm[4], 1.0, 1e-15);
}

TEST(cumulative_basics_skip_nan_rows) {
  const std::vector<double> x = {3, 1, nan_, 4};
  const auto s = stream_apply(CumSum(), x);
  CHECK_NEAR(s[0], 3.0, 1e-15);
  CHECK_NAN(s[2]);
  CHECK_NEAR(s[3], 8.0, 1e-15);
  const auto m = stream_apply(CumMax(), x);
  CHECK_NEAR(m[3], 4.0, 1e-15);
  const auto cnt = stream_apply(CumCount(), x);
  CHECK_NEAR(cnt[2], 2.0, 1e-15);  // never NaN
  const auto ff = stream_apply(Ffill(), x);
  CHECK_NEAR(ff[2], 1.0, 1e-15);
  const auto e = stream_apply(EquityCurve(100.0), std::vector<double>{0.1, -0.1});
  CHECK_NEAR(e[1], 99.0, 1e-12);
}
