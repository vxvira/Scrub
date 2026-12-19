// Tests for scrub/math/interpolation.hpp. Generated reference values come from numpy 2.4 / scipy 1.17
// (scipy.interpolate: interp1d, BarycentricInterpolator, CubicSpline, PchipInterpolator, Akima1DInterpolator,
// CubicHermiteSpline, PPoly, BSpline, make_smoothing_spline, RBFInterpolator, RegularGridInterpolator) plus identities.
#include <scrub/math/interpolation.hpp>
#include <cmath>
#include "check.hpp"
using namespace scrub;
using namespace scrub::math;

static void check_vec(const Vec& a, const Vec& e, double tol, int line) {
  ++scrub_test::checks();
  if (a.size() != e.size()) {
    ++scrub_test::failures();
    std::printf("  line %d: size %zu, expected %zu\n", line, a.size(), e.size());
    return;
  }
  for (std::size_t i = 0; i < a.size(); ++i) {
    bool both_nan = std::isnan(a[i]) && std::isnan(e[i]);
    bool ok = both_nan || (std::isfinite(a[i]) && std::isfinite(e[i]) && std::fabs(a[i] - e[i]) <= tol * std::fmax(1.0, std::fabs(e[i])));
    if (!ok) {
      ++scrub_test::failures();
      std::printf("  line %d: [%zu] = %.17g, expected %.17g (tol %g)\n", line, i, a[i], e[i], tol);
      return;
    }
  }
}
#define CHECK_VEC(actual, expected, tol) check_vec((actual), (expected), (tol), __LINE__)

TEST(interp_linear_step) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec XT = {0.35, 0.7, 1.1, 1.4, 3.0, 3.05, 4.0};
  { const Vec e_ = {1.0, 1.55, 1.95, 1.7, 3.0777777777777775, 3.955555555555555, 3.9, 4.033333333333333}; CHECK_VEC(interp_linear(X, Y, XQ, 0), e_, 1e-14); }
  { const Vec e_ = {1.0, 1.0, 1.55, 1.95, 1.7, 3.0777777777777775, 3.955555555555555, 3.9, 4.033333333333333, 3.9}; CHECK_VEC(interp_linear(X, Y, XQO, 1), e_, 1e-14); }
  { const Vec e_ = {0.2142857142857142, 1.0, 1.55, 1.95, 1.7, 3.0777777777777775, 3.955555555555555, 3.9, 4.033333333333333, 3.816666666666667}; CHECK_VEC(interp_linear(X, Y, XQO, 2), e_, 1e-13); }
  { const Vec e_ = {0.2142857142857142, 1.0, 1.55, 1.95, 1.7, 3.0777777777777775, 3.955555555555555, 3.9, 4.033333333333333, 3.816666666666667}; CHECK_VEC(interp_linear(X, Y, XQO, 3), e_, 1e-13); }
  { Vec r = interp_linear(X, Y, XQO, 0); CHECK_NAN(r[0]); CHECK_NAN(r.back()); CHECK_NEAR(r[1], Y[0], 1e-15); }
  { const Vec e_ = {1.0, 2.1, 2.1, 1.7, 2.8, 2.8, 4.1}; CHECK_VEC(interp_nearest(X, Y, XT, 0), e_, 1e-15); }
  { const Vec e_ = {1.0, 2.1, 2.1, 2.1, 3.3, 3.3, 4.1}; CHECK_VEC(interp_previous(X, Y, XT, 0), e_, 1e-15); }
  { const Vec e_ = {2.1, 2.1, 1.7, 1.7, 2.8, 2.8, 4.1}; CHECK_VEC(interp_next(X, Y, XT, 0), e_, 1e-15); }
  { const Vec e_ = {1.0, 1.0, 2.1, 1.7, 3.3, 4.1, 3.9, 4.1}; CHECK_VEC(interp_nearest(X, Y, XQ, 0), e_, 1e-15); }
  { const Vec e_ = {1.0, 1.0, 2.1, 1.7, 3.3, 2.8, 3.9, 4.1}; CHECK_VEC(interp_previous(X, Y, XQ, 0), e_, 1e-15); }
  { const Vec e_ = {1.0, 2.1, 1.7, 1.7, 2.8, 4.1, 3.9, 3.9}; CHECK_VEC(interp_next(X, Y, XQ, 0), e_, 1e-15); }
  // outside: step methods clamp for any non-zero mode, NaN for mode 0
  { Vec r = interp_previous(X, Y, XO, 1); CHECK(r[0] == Y[0] && r[1] == Y.back()); r = interp_next(X, Y, XO, 3); CHECK(r[0] == Y[0] && r[1] == Y.back()); r = interp_nearest(X, Y, XO, 2); CHECK(r[0] == Y[0] && r[1] == Y.back()); r = interp_nearest(X, Y, XO, 0); CHECK_NAN(r[0]); }
  // NaN query, bad knots, size mismatch, too few points, invalid mode
  { const Vec q = {NaN, 1.0}; Vec r = interp_linear(X, Y, q, 0); CHECK_NAN(r[0]); CHECK(!is_nan(r[1])); }
  { const Vec xb = {0.0, 2.0, 1.0}, yb = {1.0, 2.0, 3.0}, q = {0.5}; CHECK_NAN(interp_linear(xb, yb, q, 0)[0]); CHECK_NAN(interp_nearest(xb, yb, q, 0)[0]); CHECK_NAN(interp_previous(xb, yb, q, 0)[0]); CHECK_NAN(interp_next(xb, yb, q, 0)[0]); }
  { const Vec x1 = {1.0}, y1 = {1.0}, q = {1.0}; CHECK_NAN(interp_linear(x1, y1, q, 0)[0]); }
  { const Vec y3 = {1.0, 2.0}; Vec r = interp_linear(X, y3, XQ, 0); CHECK(r.size() == XQ.size()); CHECK_NAN(r[0]); }
  { const Vec q = {-0.5}; CHECK_NAN(interp_linear(X, Y, q, 7)[0]); }
  CHECK(interp_linear(X, Y, Vec{}, 0).empty());
  // NaN in y only affects the adjacent intervals
  { Vec yn = Y; yn[3] = NaN; const Vec q = {0.35, 1.5, 2.2, 3.9}; Vec r = interp_linear(X, yn, q, 0); CHECK(!is_nan(r[0])); CHECK(!is_nan(r[1])); CHECK_NAN(r[2]); CHECK(!is_nan(r[3])); }

}

TEST(polynomial_interp) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec XP = {2.2, 0.0, 5.2, 1.5, 4.0, 0.7, 3.1}; const Vec YP = {3.3, 1.0, 3.9, 1.7, 4.1, 2.1, 2.8}; const Vec XQP = {0.3, 1.2, 2.0, 2.9, 3.5, 4.7, 5.0};
  { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(lagrange_interp(X, Y, XQP, 0), e_, 1e-11); }
  { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(lagrange_interp(XP, YP, XQP, 0), e_, 1e-11); }
  { const Vec e_ = {NaN, NaN}; CHECK_VEC(lagrange_interp(X, Y, XO, 0), e_, 1e-12); }
  { const Vec e_ = {-18.0316108107237, -34.04509473733276}; CHECK_VEC(lagrange_interp(X, Y, XO, 3), e_, 1e-10); }
  { const Vec e_ = {1.0, 3.9}; CHECK_VEC(lagrange_interp(X, Y, XO, 1), e_, 1e-11); }
  { const Vec e_ = {1.0, 1.5714285714285716, -1.3809523809523812, 1.4718614718614715, -0.9630919409145212, 0.4429309738449522, -0.1403049566132003}; CHECK_VEC(newton_divided_differences(X, Y), e_, 1e-12); }
  { Vec c = newton_divided_differences(X, Y); { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(newton_interp(X, c, XQP, 0), e_, 1e-11); } }
  { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(neville_interp(X, Y, XQP, 0), e_, 1e-11); }
  { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(neville_interp(XP, YP, XQP, 0), e_, 1e-11); }
  { Vec w = barycentric_weights(X); { const Vec e_ = {2.849607262868552, 1.333012823335404, 2.9231374641410484, 3.1248275614255, 2.50491540497813, 9.074787971920586, 8.151043951940009}; CHECK_VEC(barycentric_interp(X, Y, w, XQP, 0), e_, 1e-11); } }
  // weights are proportional to 1 / prod(x_j - x_k)
  { const Vec x4 = {0.0, 1.0, 3.0, 4.0}; Vec w = barycentric_weights(x4); double r0 = 1.0 / ((0 - 1.0) * (0 - 3.0) * (0 - 4.0)); double r1 = 1.0 / ((1.0 - 0) * (1.0 - 3.0) * (1.0 - 4.0)); CHECK_NEAR(w[1] / w[0], r1 / r0, 1e-13); }
  // cubic reproduced exactly from 4 points
  { const Vec x4 = {-1.0, 0.5, 2.0, 3.5}; Vec y4(4); for (int i = 0; i < 4; ++i) y4[i] = 2 * x4[i] * x4[i] * x4[i] - x4[i] * x4[i] + 3 * x4[i] - 5; const Vec q = {-0.7, 0.0, 1.3, 3.1};
    Vec r = lagrange_interp(x4, y4, q, 0), r2 = neville_interp(x4, y4, q, 0); Vec c = newton_divided_differences(x4, y4); Vec r3 = newton_interp(x4, c, q, 0);
    for (int i = 0; i < 4; ++i) { double t = q[i], e = 2 * t * t * t - t * t + 3 * t - 5; CHECK_NEAR(r[i], e, 1e-12); CHECK_NEAR(r2[i], e, 1e-12); CHECK_NEAR(r3[i], e, 1e-12); } }
  // exact at nodes
  { Vec r = lagrange_interp(X, Y, X, 0); for (std::size_t i = 0; i < X.size(); ++i) CHECK(r[i] == Y[i]); }
  // duplicates, NaN, mismatches
  { const Vec xd = {1.0, 1.0, 2.0}, yd = {1.0, 2.0, 3.0}, q = {1.5}; CHECK_NAN(lagrange_interp(xd, yd, q, 0)[0]); CHECK_NAN(neville_interp(xd, yd, q, 0)[0]); CHECK_NAN(newton_divided_differences(xd, yd)[0]); CHECK_NAN(barycentric_weights(xd)[0]); }
  { const Vec q = {NaN}; CHECK_NAN(lagrange_interp(X, Y, q, 0)[0]); CHECK_NAN(neville_interp(X, Y, q, 0)[0]); }
  { const Vec y2 = {1.0}; const Vec q = {1.0}; CHECK_NAN(lagrange_interp(X, y2, q, 0)[0]); CHECK_NAN(barycentric_interp(X, Y, y2, q, 0)[0]); CHECK_NAN(newton_interp(X, y2, q, 0)[0]); }
  CHECK(newton_divided_differences(Vec{}, Vec{}).empty());

}

TEST(chebyshev) {

  { const Vec e_ = {0.01921471959676957, 0.16853038769745476, 0.4444297669803978, 0.8049096779838718, 1.1950903220161282, 1.5555702330196022, 1.8314696123025453, 1.9807852804032304}; CHECK_VEC(chebyshev_nodes(8, 0.0, 2.0, 1), e_, 1e-13); }
  { const Vec e_ = {0.0, 0.09903113209758097, 0.3765101981412665, 0.7774790660436857, 1.2225209339563143, 1.6234898018587336, 1.900968867902419, 2.0}; CHECK_VEC(chebyshev_nodes(8, 0.0, 2.0, 2), e_, 1e-13); }
  { const Vec e_ = {1.0}; CHECK_VEC(chebyshev_nodes(1, -1.0, 3.0, 1), e_, 1e-12); }
  CHECK(chebyshev_nodes(0, 0.0, 1.0, 1).empty() && chebyshev_nodes(5, 1.0, 1.0, 1).empty() && chebyshev_nodes(5, 0.0, 1.0, 3).empty() && chebyshev_nodes(1, 0.0, 1.0, 2).empty());
  const Vec XCQ = {0.0, 0.1, 0.77, 1.0, 1.5, 1.93, 2.0}; const Vec Y1 = {1.0194005103861485, 1.183564192088993, 1.5596006064569607, 2.2364944850060313, 3.303856167975627, 4.737787397836948, 6.243054790200229, 7.248432803051744}; const Vec Y2 = {1.0, 1.1041006719936959, 1.4571903999819857, 2.1759798439141296, 3.3957373822173342, 5.0707554064465405, 6.692375329858363, 7.38905609893065};
  { const Vec e_ = {0.9999995156234933, 1.1051713551010416, 2.1597664018445744, 2.7182812899310527, 4.481689355278842, 6.889510836041762, 7.389055494277876}; CHECK_VEC(chebyshev_interp(Y1, 0.0, 2.0, XCQ, 1, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.105170911404373, 2.1597663088467964, 2.718280748415387, 4.481689927507064, 6.889510456136103, 7.38905609893065}; CHECK_VEC(chebyshev_interp(Y2, 0.0, 2.0, XCQ, 2, 0), e_, 1e-12); }
  { Vec r = chebyshev_interp(Y1, 0.0, 2.0, XCQ, 1, 0); for (std::size_t i = 0; i < XCQ.size(); ++i) CHECK_ABS(r[i], std::exp(XCQ[i]), 1e-5); }
  { const Vec q = {-0.1, 2.1}; Vec r = chebyshev_interp(Y1, 0.0, 2.0, q, 1, 0); CHECK_NAN(r[0]); CHECK_NAN(r[1]); r = chebyshev_interp(Y1, 0.0, 2.0, q, 1, 1); const Vec q0 = {0.0, 2.0}; Vec r0 = chebyshev_interp(Y1, 0.0, 2.0, q0, 1, 0); CHECK_NEAR(r[0], r0[0], 1e-14); CHECK_NEAR(r[1], r0[1], 1e-14); }
  { const Vec y1 = {4.0}; const Vec q = {0.2, 0.9}; Vec r = chebyshev_interp(y1, 0.0, 1.0, q, 1, 0); CHECK(r[0] == 4.0 && r[1] == 4.0); }
  { const Vec q = {0.5}; CHECK_NAN(chebyshev_interp(Vec{}, 0.0, 1.0, q, 1, 0)[0]); CHECK_NAN(chebyshev_interp(Y1, 1.0, 0.0, q, 1, 0)[0]); CHECK_NAN(chebyshev_interp(Y1, 0.0, 1.0, q, 4, 0)[0]); }

}

TEST(splines) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec XQP = {0.0, 0.35, 1.0, 2.6, 4.4, 5.2, 5.6, 7.3, -1.0, -6.0}; const Vec YPER = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 1.0};
  { const Vec e_ = {0.02344014334417277, 1.0, 1.7545625963529645, 1.8943571839825262, 1.7, 3.241210038071035, 3.951594504722627, 3.9, 4.363164394665571, 3.510026851834351}; CHECK_VEC(spline_natural(X, Y, XQO, 3), e_, 1e-12); }
  { const Vec e_ = {NaN, 1.0, 1.7545625963529645, 1.8943571839825262, 1.7, 3.241210038071035, 3.951594504722627, 3.9, 4.363164394665571, NaN}; CHECK_VEC(spline_natural(X, Y, XQO, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.0, 1.7545625963529645, 1.8943571839825262, 1.7, 3.241210038071035, 3.951594504722627, 3.9, 4.363164394665571, 3.9}; CHECK_VEC(spline_natural(X, Y, XQO, 1), e_, 1e-12); }
  { const Vec e_ = {-0.17535732638659907, 1.0, 1.7545625963529645, 1.8943571839825262, 1.7, 3.241210038071035, 3.951594504722627, 3.9, 4.363164394665571, 3.4456067226678995}; CHECK_VEC(spline_natural(X, Y, XQO, 2), e_, 1e-12); }
  { const Vec e_ = {-3.549879073653556, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, 0.4871274257246272}; CHECK_VEC(spline_not_a_knot(X, Y, XQO, 3), e_, 1e-12); }
  { const Vec e_ = {NaN, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, NaN}; CHECK_VEC(spline_not_a_knot(X, Y, XQO, 0), e_, 1e-12); }
  { const Vec e_ = {-1.5533697137710498, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, 1.8298547371544989}; CHECK_VEC(spline_not_a_knot(X, Y, XQO, 2), e_, 1e-12); }
  { const Vec e_ = {2.03271300359929, 1.0, 1.5803835667643986, 1.9538573018284509, 1.7, 3.249295822968444, 3.943897334431727, 3.9000000000000004, 4.414522476004875, 3.1449863154160798}; CHECK_VEC(spline_clamped(X, Y, 0.8, -1.3, XQO, 3), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.0, 1.5803835667643986, 1.9538573018284509, 1.7, 3.249295822968444, 3.943897334431727, 3.9000000000000004, 4.414522476004875, 3.9}; CHECK_VEC(spline_clamped(X, Y, 0.8, -1.3, XQO, 1), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.485329578678501, 1.983065158178819, 3.1849557297620366, 3.2017548083524225, 1.0, 1.595947881125639, 3.1378624894284615, 3.794309609632721, 3.2017548083524225}; CHECK_VEC(spline_periodic(X, YPER, XQP), e_, 1e-12); }
  // derivatives: bc 0 natural, 1 not-a-knot, 2 periodic
  { const Vec e_ = {13.704358816940424, 5.1067394275421, 1.271753415993104, -1.080024253625144, 1.3308314546059354, -1.0037573317955477, 2.106795918917536, -4.140290525691002, 1.1578746196747778, -9.814075658155472}; CHECK_VEC(spline_derivative(X, Y, XQO, 1, 1, 3), e_, 1e-12); }
  { const Vec e_ = {-20.86473047800645, -13.525747079586848, -8.388458700693127, 1.1522197172523594, 8.491203115671954, -2.3388846957915437, -0.08058727801562071, -9.53031494445905, -3.7150979189554043, -13.164825585398827}; CHECK_VEC(spline_derivative(X, Y, XQO, 2, 1, 3), e_, 1e-12); }
  { const Vec e_ = {14.677966796839208, 14.677966796839208, 14.677966796839208, 14.677966796839197, -24.69842766583878, 16.14702888655914, -7.269021281879563, -7.269021281879557, -7.269021281879557, -7.269021281879557}; CHECK_VEC(spline_derivative(X, Y, XQO, 3, 1, 3), e_, 1e-12); }
  { const Vec e_ = {NaN, 2.350714652773198, 1.7662500917647281, -1.0802017302102858, 1.1461251757029371, -1.0602474669899475, 1.6314886676650047, -0.9087865546642004, 0.08070662933251055, NaN}; CHECK_VEC(spline_derivative(X, Y, XQO, 1, 0, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 2.350714652773198, 1.7662500917647281, -1.0802017302102858, 1.1461251757029371, -1.0602474669899475, 1.6314886676650047, -0.9087865546642004, 0.08070662933251055, 0.0}; CHECK_VEC(spline_derivative(X, Y, XQO, 1, 0, 1), e_, 1e-12); }
  { const Vec e_ = {2.350714652773198, 2.350714652773198, 1.7662500917647281, -1.0802017302102858, 1.1461251757029371, -1.0602474669899475, 1.6314886676650047, -0.9087865546642004, 0.08070662933251055, -0.9087865546642004}; CHECK_VEC(spline_derivative(X, Y, XQO, 1, 0, 2), e_, 1e-12); }
  { const Vec e_ = {0.0, -1.3322676295501878e-15, -3.3397974914769706, -0.6074592767100908, 9.512766900362978, -2.220730644513594, -2.5677117267444, -1.3322676295501878e-15, -2.473732959991778, 0.0}; CHECK_VEC(spline_derivative(X, Y, XQO, 2, 0, 2), e_, 1e-12); }
  { const Vec e_ = {-0.05280535875596508, 2.1987729041737003, -1.0871241601442156, -1.1917392967202964, -3.4268426581924563, -0.05280535875596508, 2.213156248145631, 2.025511836490068, -2.372159166864731, -3.4268426581924563}; CHECK_VEC(spline_derivative(X, YPER, XQP, 1, 2, 0), e_, 1e-12); }
  { const Vec e_ = {11.810317889043002, 1.0558436134122289, -2.124098209626853, -1.7615522369994618, -3.3752246404517727, 11.810317889043002, -0.4805098545350077, -7.104689501799822, -7.17161027282547, -3.3752246404517727}; CHECK_VEC(spline_derivative(X, YPER, XQP, 2, 2, 0), e_, 1e-12); }
  // integrals and coefficients
  CHECK_NEAR(spline_integral(X, Y, 0.4, 4.7, 0), 12.664568727658045, 1e-12);
  CHECK_NEAR(spline_integral(X, Y, 0.4, 4.7, 1), 12.857224865822733, 1e-12);
  CHECK_NEAR(spline_integral(X, YPER, 0.4, 4.7, 2), 12.0748295614324, 1e-12);
  CHECK_NEAR(spline_integral(X, Y, 4.7, 0.4, 0), -12.664568727658045, 1e-12);
  CHECK_NEAR(spline_integral(X, Y, 0.0, 5.2, 1), 15.825063713050508, 1e-12);
  CHECK_NAN(spline_integral(X, Y, -0.1, 2.0, 0)); CHECK_NAN(spline_integral(X, Y, 1.0, 5.3, 0)); CHECK_NAN(spline_integral(X, Y, 1.0, 2.0, 5));
  { const Vec e_ = {0.0, 1.1804625449647168, 2.640021544059991, 4.386375171701289, 7.212848125566419, 10.230830112937792, 15.297993272616903}; CHECK_VEC(spline_cumulative_integral(X, Y, 0), e_, 1e-12); }
  { Matrix m_ = spline_coefficients(X, Y, 0); CHECK(m_.rows == 6 && m_.cols == 4); const Vec e_ = {-1.590379757846176, -6.661338147750939e-16, 2.350714652773198, 1.0, 3.373408725691025, -3.339797491476969, 0.012856408739319036, 2.1, -4.46914143901162, 4.756383450181489, 1.1461251757029371, 1.7, 2.932040207905101, -4.628813571742917, 1.2354240906099379, 3.3, -1.90481285540544, 3.2876949896008543, 0.028417366682081953, 2.8, 0.5153610333316203, -1.855299719993834, 1.3175731093284009, 4.1}; CHECK_VEC(m_.a, e_, 1e-12); }
  { Matrix m_ = spline_coefficients(X, Y, 1); CHECK(m_.rows == 6 && m_.cols == 4); const Vec e_ = {2.446327799473201, -6.762873539793424, 5.1067394275421, 1.0, 2.4463277994731993, -1.6255851608997003, -0.7651816629430878, 2.1, -4.11640461097313, 4.245601557835977, 1.3308314546059354, 1.7, 2.69117148109319, -4.398848125207599, 1.2235588574457996, 3.3, -1.2115035469799271, 2.867314873744014, -0.1548210688714271, 2.8, -1.2115035469799262, -0.40374470310178934, 2.062392084706575, 4.1}; CHECK_VEC(m_.a, e_, 1e-12); }
  { Matrix m_ = spline_coefficients(X, YPER, 2); CHECK(m_.rows == 6 && m_.cols == 4); const Vec e_ = {-5.121178226490845, 5.905158944521501, -0.05280535875596508, 1.0, 4.208073584773161, -4.849315331109272, 0.6862851706325944, 2.1, -4.890225568470128, 5.250061272346313, 1.0068819236222288, 1.7, 3.448863585784356, -5.019412421440957, 1.1683361192559776, 3.3, -3.620932301028292, 4.292519260176802, 0.5141322741182386, 2.8, 3.1636546936447454, -5.483997952599584, -0.5581985490622655, 4.1}; CHECK_VEC(m_.a, e_, 1e-12); }
  // few points
  const Vec Q2 = {0.0, 0.5, 2.0};
  const Vec X3 = {0.0, 1.0, 2.5}; const Vec Y3 = {1.0, 3.0, 2.0}; const Vec Q3 = {0.0, 0.5, 1.7, 2.5}; const Vec X2 = {0.0, 2.0}; const Vec Y2 = {1.0, 4.0};
  { const Vec e_ = {1.0, 2.2666666666666666, 3.1306666666666665, 2.0}; CHECK_VEC(spline_not_a_knot(X3, Y3, Q3, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 2.2, 2.991288888888889, 2.0000000000000004}; CHECK_VEC(spline_natural(X3, Y3, Q3, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.75, 4.0}; CHECK_VEC(spline_natural(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.75, 4.0}; CHECK_VEC(spline_not_a_knot(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.65625, 4.0}; CHECK_VEC(spline_clamped(X2, Y2, 0.5, -0.5, Q2, 0), e_, 1e-12); }
  // exact for cubics when the end conditions match; not-a-knot reproduces any cubic exactly
  { Vec yc(X.size()); for (std::size_t i = 0; i < X.size(); ++i) yc[i] = 0.5 * X[i] * X[i] * X[i] - X[i] * X[i] + 2.0; Vec r = spline_not_a_knot(X, yc, XQ, 0); for (std::size_t i = 0; i < XQ.size(); ++i) CHECK_NEAR(r[i], 0.5 * XQ[i] * XQ[i] * XQ[i] - XQ[i] * XQ[i] + 2.0, 1e-12);
    Vec r2 = spline_clamped(X, yc, 0.0, 0.5 * 3 * 5.2 * 5.2 - 2 * 5.2, XQ, 0); for (std::size_t i = 0; i < XQ.size(); ++i) CHECK_NEAR(r2[i], 0.5 * XQ[i] * XQ[i] * XQ[i] - XQ[i] * XQ[i] + 2.0, 1e-12); }
  // interpolates the data and is C2 at knots
  { Vec r = spline_natural(X, Y, X, 0); for (std::size_t i = 0; i < X.size(); ++i) CHECK_NEAR(r[i], Y[i], 1e-13); }
  // periodic wraps and matches the endpoints
  { Vec q = {0.35, 0.35 + 5.2, 0.35 - 5.2}; Vec r = spline_periodic(X, YPER, q); CHECK_NEAR(r[1], r[0], 1e-12); CHECK_NEAR(r[2], r[0], 1e-12); }
  // failure behaviour
  { CHECK_NAN(spline_periodic(X, Y, XQ)[0]); const Vec q = {NaN, 1.0}; Vec r = spline_natural(X, Y, q, 0); CHECK_NAN(r[0]); CHECK(!is_nan(r[1])); }
  { const Vec xb = {0.0, 1.0, 1.0, 2.0}, yb = {1.0, 2.0, 3.0, 4.0}, q = {0.5}; CHECK_NAN(spline_natural(xb, yb, q, 0)[0]); CHECK_NAN(spline_not_a_knot(xb, yb, q, 0)[0]); CHECK_NAN(spline_derivative(xb, yb, q, 1, 0, 0)[0]); CHECK(spline_coefficients(xb, yb, 0).empty()); CHECK_NAN(spline_integral(xb, yb, 0.0, 1.0, 0)); CHECK_NAN(spline_cumulative_integral(xb, yb, 0)[0]); }
  { Vec yn = Y; yn[2] = NaN; const Vec q = {1.0}; CHECK_NAN(spline_natural(X, yn, q, 0)[0]); CHECK_NAN(spline_clamped(X, Y, NaN, 0.0, q, 0)[0]); CHECK_NAN(spline_derivative(X, Y, q, 4, 0, 0)[0]); CHECK_NAN(spline_derivative(X, Y, q, 1, 3, 0)[0]); const Vec qo = {-0.5}; CHECK_NAN(spline_natural(X, Y, qo, 9)[0]); CHECK_NAN(spline_natural(X, Y, qo, -1)[0]); }

}

TEST(splines_small_n) {

  const Vec X4 = {0.0, 1.0, 2.5, 4.0}; const Vec Y4 = {1.0, 3.0, 2.0, 2.5}; const Vec Q4 = {0.0, 0.4, 1.0, 1.9, 3.3, 4.0};
  { const Vec e_ = {1.0, 2.0118918918918918, 3.0, 2.5965405405405404, 2.000288288288288, 2.4999999999999996}; CHECK_VEC(spline_natural(X4, Y4, Q4, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 2.2323999999999997, 3.0, 2.6169000000000002, 1.6292, 2.5}; CHECK_VEC(spline_not_a_knot(X4, Y4, Q4, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.552421052631579, 3.0, 2.7726315789473683, 1.9199688109161792, 2.4999999999999996}; CHECK_VEC(spline_clamped(X4, Y4, 0.0, 1.0, Q4, 0), e_, 1e-12); }
  const Vec X3P = {0.0, 1.0, 3.0}; const Vec Y3P = {2.0, 5.0, 2.0}; const Vec Q3P = {0.0, 0.5, 1.5, 2.9, 3.5, -0.5}; const Vec X4P = {0.0, 1.0, 2.0, 4.0}; const Vec Y4P = {1.0, 3.0, 2.0, 1.0}; const Vec Q4P = {0.0, 0.5, 1.5, 3.0, 4.5, -1.0};
  { const Vec e_ = {2.0, 3.5, 4.8125, 1.8934999999999977, 3.5, 2.1875}; CHECK_VEC(spline_periodic(X3P, Y3P, Q3P), e_, 1e-12); }
  { const Vec e_ = {1.0, 2.13125, 2.81875, 0.6000000000000001, 2.13125, 0.6000000000000001}; CHECK_VEC(spline_periodic(X4P, Y4P, Q4P), e_, 1e-12); }
  { const Vec xx = {0.0, 1.0}, yy = {2.0, 2.0}, q = {0.3, 1.7}; Vec r = spline_periodic(xx, yy, q); CHECK_NEAR(r[0], 2.0, 1e-14); CHECK_NEAR(r[1], 2.0, 1e-14); }

}

TEST(pchip_akima_hermite) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec X2 = {0.0, 1.0, 2.0, 3.5, 4.0, 5.5, 6.0}; const Vec Y2 = {0.0, 0.0, 1.0, 1.0, 3.0, 3.5, 3.5}; const Vec Q2 = {0.0, 0.5, 1.5, 2.5, 3.0, 3.8, 4.5, 5.9, 6.0}; const Vec XO2 = {-1.0, 7.0}; const Vec DY = {0.5, -1.0, 2.0, 0.0, 1.0, -0.5, 0.3};
  { const Vec e_ = {1.0, 1.7720833333333335, 1.9734375, 1.7, 3.091495198902606, 4.055418381344307, 3.9, 4.092592592592593}; CHECK_VEC(pchip(X, Y, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 0.5, 1.0, 1.0, 2.24441791044776, 3.2888336097291324, 3.5, 3.5}; CHECK_VEC(pchip(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {2.5380952380952384, 1.7226190476190477, -0.7031250000000002, 0.0, -0.8230452674897121, 0.8559670781893027, -0.49999999999999917, -0.055555555555555546}; CHECK_VEC(pchip_derivative(X, Y, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 1.5, 0.0, 0.0, 5.67402985074627, 0.4444444444444444, 0.0, 0.0}; CHECK_VEC(pchip_derivative(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {2.5380952380952384, 0.0, 0.0, 0.0, 0.0, 0.0, -0.49999999999999917}; CHECK_VEC(pchip_slopes(X, Y), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 0.0, 0.0, 0.7164179104477613, 0.0, 0.0}; CHECK_VEC(pchip_slopes(X2, Y2), e_, 1e-12); }
  { const Vec e_ = {-0.2440233236151605, 3.5313657407407413}; CHECK_VEC(pchip(X, Y, XO, 3), e_, 1e-12); }
  { const Vec e_ = {1.0, 3.9}; CHECK_VEC(pchip(X, Y, XO, 1), e_, 1e-12); }
  { const Vec e_ = {NaN, NaN}; CHECK_VEC(pchip(X, Y, XO, 0), e_, 1e-12); }
  { const Vec e_ = {-0.2690476190476192, 3.6500000000000004}; CHECK_VEC(pchip(X, Y, XO, 2), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.7179227941176471, 2.0066333201040916, 1.7, 3.098316355985526, 4.018911149368665, 3.8999999999999995, 4.232725546058879}; CHECK_VEC(akima(X, Y, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, -0.125, 0.4625, 1.0825396825396825, 0.8984126984126986, 2.2928351648351644, 3.26329534662868, 3.511111111111111, 3.4999999999999996}; CHECK_VEC(akima(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.7019699712924905, 1.9759652176894182, 1.7, 3.094900658417889, 4.009984442286159, 3.9, 4.230499283814201}; CHECK_VEC(makima(X, Y, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, -0.109375, 0.4625, 1.0868686868686868, 0.907070707070707, 2.290965034965034, 3.2634577897735793, 3.508421052631579, 3.5}; CHECK_VEC(makima(X2, Y2, Q2, 0), e_, 1e-12); }
  { const Vec e_ = {2.6071428571428577, 0.6880252100840335, 0.6745903531040846, 0.6318407960199002, 0.720736779560309, 0.5521367521367523, -0.9722222222222218}; CHECK_VEC(akima_slopes(X, Y, false), e_, 1e-12); }
  { const Vec e_ = {2.1485823336968375, 0.4117826617826619, 0.6503546736104876, 0.578742709008425, 0.6889481086682951, 0.6611418047882136, -0.7291666666666664}; CHECK_VEC(akima_slopes(X, Y, true), e_, 1e-12); }
  { const Vec e_ = {-0.5, 0.5, 0.8, 0.8571428571428572, 0.6153846153846154, 0.02777777777777779, -0.16666666666666669}; CHECK_VEC(akima_slopes(X2, Y2, false), e_, 1e-12); }
  { const Vec e_ = {-0.7667209741039277, 3.220460885565052}; CHECK_VEC(akima(X, Y, XO, 3), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.68125, 1.7156250000000002, 1.7, 2.9927297668038406, 4.10480109739369, 3.9, 3.9325925925925924}; CHECK_VEC(cubic_hermite(X, Y, DY, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {3.362973760932945, 1.0, 1.68125, 1.7156250000000002, 1.7, 2.9927297668038406, 4.10480109739369, 3.9, 3.9325925925925924, 4.186574074074074}; CHECK_VEC(cubic_hermite(X, Y, DY, XQO, 3), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.68125, 1.7156250000000002, 1.7, 2.9927297668038406, 4.10480109739369, 3.9, 3.9325925925925924}; CHECK_VEC(cubic_hermite(X, Y, DY, XQ, 0), e_, 1e-12); }
  // PCHIP preserves monotonicity of monotone data and never overshoots the data range
  { Vec xm(40), ym(40); for (int i = 0; i < 40; ++i) { xm[i] = i * 0.25; ym[i] = std::floor(i / 8.0) + (i % 8 == 0 ? 0.0 : 0.1 * (i % 8)); }
    Vec qq(400); for (int i = 0; i < 400; ++i) qq[i] = i * 0.0243; Vec r = pchip(xm, ym, qq, 0); for (std::size_t i = 1; i < r.size(); ++i) CHECK(r[i] >= r[i - 1] - 1e-12); }
  // exact for linear data
  { Vec yl(X.size()); for (std::size_t i = 0; i < X.size(); ++i) yl[i] = 2.0 * X[i] - 1.0; Vec a = pchip(X, yl, XQ, 0), b = akima(X, yl, XQ, 0), c = makima(X, yl, XQ, 0); for (std::size_t i = 0; i < XQ.size(); ++i) { CHECK_NEAR(a[i], 2.0 * XQ[i] - 1.0, 1e-12); CHECK_NEAR(b[i], 2.0 * XQ[i] - 1.0, 1e-12); CHECK_NEAR(c[i], 2.0 * XQ[i] - 1.0, 1e-12); } }
  // two points = line, three points work
  { const Vec x2 = {0.0, 2.0}, y2 = {1.0, 5.0}, q = {0.5, 1.5}; Vec r = pchip(x2, y2, q, 0); CHECK_NEAR(r[0], 2.0, 1e-14); Vec s = akima(x2, y2, q, 0); CHECK_NEAR(s[1], 4.0, 1e-14); }
  // failure behaviour
  { const Vec xb = {0.0, 0.0, 1.0}, yb = {1.0, 2.0, 3.0}, q = {0.5}; CHECK_NAN(pchip(xb, yb, q, 0)[0]); CHECK_NAN(akima(xb, yb, q, 0)[0]); CHECK_NAN(makima(xb, yb, q, 0)[0]); CHECK_NAN(cubic_hermite(xb, yb, yb, q, 0)[0]); CHECK_NAN(pchip_slopes(xb, yb)[0]); CHECK_NAN(akima_slopes(xb, yb, false)[0]); CHECK_NAN(pchip_derivative(xb, yb, q, 0)[0]); }
  { const Vec dyb = {1.0, 2.0}, q = {0.5}; CHECK_NAN(cubic_hermite(X, Y, dyb, q, 0)[0]); Vec yn = Y; yn[1] = NaN; CHECK_NAN(pchip(X, yn, q, 0)[0]); CHECK_NAN(akima(X, yn, q, 0)[0]); }
  { const Vec q = {NaN}; CHECK_NAN(pchip(X, Y, q, 0)[0]); CHECK_NAN(akima(X, Y, q, 0)[0]); }

}

TEST(piecewise_poly) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Matrix C = spline_coefficients(X, Y, 1);
  { const Vec e_ = {1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628}; CHECK_VEC(piecewise_poly_eval(X, C, XQ, 0), e_, 1e-12); }
  { const Vec e_ = {-3.549879073653556, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, 0.4871274257246272}; CHECK_VEC(piecewise_poly_eval(X, C, XQO, 3), e_, 1e-12); }
  { const Vec e_ = {-3.549879073653556, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, 0.4871274257246272}; CHECK_VEC(piecewise_poly_eval(X, C, XQO, 2), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, 3.9}; CHECK_VEC(piecewise_poly_eval(X, C, XQO, 1), e_, 1e-12); }
  { const Vec e_ = {NaN, 1.0, 2.063793095417454, 1.790193687221877, 1.7, 3.257842817735068, 3.8909348480453048, 3.9, 4.782821454379628, NaN}; CHECK_VEC(piecewise_poly_eval(X, C, XQO, 0), e_, 1e-12); }
  { Matrix m_ = piecewise_poly_derivative(X, C); CHECK(m_.rows == 6 && m_.cols == 3); const Vec e_ = {7.338983398419604, -13.525747079586848, 5.1067394275421, 7.3389833984195985, -3.2511703217994006, -0.7651816629430878, -12.34921383291939, 8.491203115671954, 1.3308314546059354, 8.07351444327957, -8.797696250415198, 1.2235588574457996, -3.6345106409397814, 5.734629747488028, -0.1548210688714271, -3.6345106409397787, -0.8074894062035787, 2.062392084706575}; CHECK_VEC(m_.a, e_, 1e-12); }
  { const Matrix D = piecewise_poly_derivative(X, C); { const Vec e_ = {5.1067394275421, 1.2717534159931043, -1.080024253625144, 1.3308314546059354, -1.0037573317955477, 2.106795918917536, -4.140290525691002, 1.1578746196747778}; CHECK_VEC(piecewise_poly_eval(X, D, XQ, 0), e_, 1e-12); } }
  CHECK_NEAR(piecewise_poly_integral(X, C, 0.4, 4.7), 12.857224865822733, 1e-12);
  CHECK_NEAR(piecewise_poly_integral(X, C, 4.7, 0.4), -12.857224865822733, 1e-12);
  CHECK_NEAR(piecewise_poly_integral(X, C, 0.0, 5.2), 15.825063713050508, 1e-12);
  // degree 0 and 1 pieces: step and linear
  { const Vec b = {0.0, 1.0, 3.0}; Matrix c0(2, 1); c0(0, 0) = 5.0; c0(1, 0) = 7.0; const Vec q = {0.5, 1.0, 2.9}; Vec r = piecewise_poly_eval(b, c0, q, 0); CHECK(r[0] == 5.0 && r[1] == 7.0 && r[2] == 7.0);
    CHECK_NEAR(piecewise_poly_integral(b, c0, 0.0, 3.0), 5.0 + 14.0, 1e-14); Matrix d0 = piecewise_poly_derivative(b, c0); CHECK(d0.rows == 2 && d0.cols == 1 && d0(0, 0) == 0.0);
    Matrix c1(2, 2); c1(0, 0) = 2.0; c1(0, 1) = 1.0; c1(1, 0) = -1.0; c1(1, 1) = 3.0; Vec r1 = piecewise_poly_eval(b, c1, q, 0); CHECK_NEAR(r1[0], 2.0, 1e-14); CHECK_NEAR(r1[2], -1.9 + 3.0, 1e-13);
    CHECK_NEAR(piecewise_poly_integral(b, c1, 0.0, 3.0), (1.0 + 1.0) + (-2.0 + 6.0), 1e-13); }
  { const Vec b = {0.0, 1.0}; Matrix bad(3, 2); const Vec q = {0.5}; CHECK_NAN(piecewise_poly_eval(b, bad, q, 0)[0]); CHECK(piecewise_poly_derivative(b, bad).empty()); CHECK_NAN(piecewise_poly_integral(b, bad, 0.0, 1.0)); CHECK_NAN(piecewise_poly_integral(X, C, -1.0, 1.0)); }

}

TEST(grid_2d) {

  const Vec XS = {0.0, 1.0, 2.5, 4.0}; const Vec YS = {0.0, 2.0, 3.0, 5.0, 6.0}; const Vec QX = {0.0, 0.4, 1.0, 1.7, 3.2, 4.0, 2.4, 3.9}; const Vec QY = {0.0, 0.5, 2.0, 2.5, 5.5, 6.0, 3.9, 0.1}; const Vec QXE = {0.0, 0.4, 1.0, 1.7, 3.2, 4.0, 2.4, 3.9, -1.0, 5.0, 2.0, 1.0}; const Vec QYE = {0.0, 0.5, 2.0, 2.5, 5.5, 6.0, 3.9, 0.1, 1.0, 3.0, 7.0, -2.0};
  Matrix Z(5, 4), Zp(5, 4);
  { const Vec zv = {0.0, 0.8414709848078965, 0.5984721441039564, -0.7568024953079282, 1.2, 2.4414709848078964, 2.7984721441039566, 2.043197504692072, 2.6999999999999997, 4.141470984807896, 4.798472144103956, 4.343197504692072, 7.5, 9.341470984807897, 10.598472144103956, 10.743197504692072, 10.799999999999999, 12.841470984807895, 14.398472144103955, 14.843197504692071}; const Vec zp = {2.0, 3.5, 5.75, 8.0, 0.6000000000000001, 2.1, 4.35, 6.6, -0.09999999999999964, 1.4000000000000004, 3.6500000000000004, 5.9, -1.5, 0.0, 2.25, 4.5, -2.1999999999999993, -0.6999999999999993, 1.5500000000000007, 3.8000000000000007}; for (int r = 0; r < 5; ++r) for (int c = 0; c < 4; ++c) { Z(r, c) = zv[r * 4 + c]; Zp(r, c) = zp[r * 4 + c]; } }
  { const Vec e_ = {0.0, 0.6765883939231585, 2.4414709848078964, 3.528071525812724, 12.636010645711742, 14.843197504692071, 7.346672066817552, -0.5284508526804691}; CHECK_VEC(bilinear(Z, XS, YS, QX, QY, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 2.4414709848078964, 2.4414709848078964, 10.598472144103956, 14.843197504692071, 4.798472144103956, -0.7568024953079282}; CHECK_VEC(nearest_2d(Z, XS, YS, QX, QY, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.6765883939231585, 2.4414709848078964, 3.528071525812724, 12.636010645711742, 14.843197504692071, 7.346672066817552, -0.5284508526804691, NaN, NaN, NaN, NaN}; CHECK_VEC(bilinear(Z, XS, YS, QXE, QYE, 0), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.6765883939231585, 2.4414709848078964, 3.528071525812724, 12.636010645711742, 14.843197504692071, 7.346672066817552, -0.5284508526804691, 0.6, 4.343197504692072, 13.879471757671936, 0.8414709848078965}; CHECK_VEC(bilinear(Z, XS, YS, QXE, QYE, 1), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 2.4414709848078964, 2.4414709848078964, 10.598472144103956, 14.843197504692071, 4.798472144103956, -0.7568024953079282, 0.0, 4.343197504692072, 14.398472144103955, 0.8414709848078965}; CHECK_VEC(nearest_2d(Z, XS, YS, QXE, QYE, 1), e_, 1e-12); }
  // planes are reproduced exactly (also by extending the end cell); bicubic too
  { Vec exp_; for (std::size_t i = 0; i < QXE.size(); ++i) exp_.push_back(1.5 * QXE[i] - 0.7 * QYE[i] + 2.0);
    Vec a = bilinear(Zp, XS, YS, QXE, QYE, 3), b = bicubic(Zp, XS, YS, QXE, QYE, 3), c = bicubic(Zp, XS, YS, QX, QY, 0); for (std::size_t i = 0; i < QXE.size(); ++i) { CHECK_NEAR(a[i], exp_[i], 1e-12); CHECK_NEAR(b[i], exp_[i], 1e-12); }
    for (std::size_t i = 0; i < QX.size(); ++i) CHECK_NEAR(c[i], 1.5 * QX[i] - 0.7 * QY[i] + 2.0, 1e-12); }
  // bicubic passes through the nodes
  { Vec gx, gy, ex; for (int r = 0; r < 5; ++r) for (int c = 0; c < 4; ++c) { gx.push_back(XS[c]); gy.push_back(YS[r]); ex.push_back(Z(r, c)); } Vec b = bicubic(Z, XS, YS, gx, gy, 0); for (std::size_t i = 0; i < ex.size(); ++i) CHECK_NEAR(b[i], ex[i], 1e-12); Vec l = bilinear(Z, XS, YS, gx, gy, 0); for (std::size_t i = 0; i < ex.size(); ++i) CHECK_NEAR(l[i], ex[i], 1e-12); }
  // uniform grid, interior cells: equals Keys cubic convolution (Catmull-Rom)
  const Vec XU = {0.0, 1.0, 2.0, 3.0, 4.0, 5.0}; const Vec YU = {0.0, 1.0, 2.0, 3.0, 4.0}; const Vec KX = {1.2, 2.5, 1.0, 2.9, 3.3}; const Vec KY = {1.4, 1.5, 2.0, 1.1, 2.7};
  { const Vec zu = {0.0, 0.644217687237691, 0.9854497299884601, 0.8632093666488739, 0.3349881501559051, -0.35078322768961984, 0.0, 0.6653542083811438, 1.064813498657449, 1.057537487431485, 0.693979759016736, 0.19215875637596946, 0.0, 0.7480723018955646, 1.3324407614299008, 1.6663940112473632, 1.7809948699677383, 1.8104710132194297, 0.0, 0.9455701564600337, 1.8697079562835772, 2.7610610150500916, 3.6236961243338692, 4.4751865760812715, 0.0, 1.3319108474083186, 2.789908212289067, 4.44077815279121, 6.260595741031842, 8.145977330516832}; Matrix Zu(5, 6); for (int r = 0; r < 5; ++r) for (int c = 0; c < 6; ++c) Zu(r, c) = zu[r * 6 + c];
    { const Vec e_ = {0.80036527318315, 1.2775549051295307, 0.7480723018955646, 1.1135846186723097, 2.5662158549083647}; CHECK_VEC(bicubic(Zu, XU, YU, KX, KY, 0), e_, 1e-12); } }
  // failure behaviour
  { Matrix bad(3, 3); const Vec q = {0.5}; CHECK_NAN(bilinear(bad, XS, YS, q, q, 0)[0]); CHECK_NAN(bicubic(bad, XS, YS, q, q, 0)[0]); CHECK_NAN(nearest_2d(bad, XS, YS, q, q, 0)[0]); }
  { const Vec q1 = {0.5, 1.0}, q2 = {0.5}; Vec r = bilinear(Z, XS, YS, q1, q2, 0); CHECK(r.size() == 2 && is_nan(r[0])); }
  { const Vec q = {NaN}, q2 = {1.0}; CHECK_NAN(bilinear(Z, XS, YS, q, q2, 0)[0]); CHECK_NAN(bicubic(Z, XS, YS, q, q2, 0)[0]); CHECK_NAN(nearest_2d(Z, XS, YS, q2, q, 0)[0]); }
  { const Vec xb = {0.0, 0.0, 1.0, 2.0}, q = {0.5}; CHECK_NAN(bilinear(Z, xb, YS, q, q, 0)[0]); }

}

TEST(resample_inverse_monotone) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec YM = {0.5, 1.0, 2.5, 2.7, 4.0, 6.0, 9.0}; const Vec YD = {9.0, 6.0, 4.0, 2.7, 2.5, 1.0, 0.5}; const Vec YQ = {0.5, 0.75, 1.0, 2.6, 3.0, 5.0, 8.99, 9.0, 0.4, 9.5};
  { const Vec e_ = {1.0, 1.8171428571428572, 1.93, 1.8371428571428572, 3.025714285714286, 3.0777777777777775, 2.828888888888889, 3.58, 4.073333333333333, 3.9866666666666664, 3.9}; CHECK_VEC(resample_uniform(X, Y, 11), e_, 1e-13); }
  { const Vec e_ = {1.0, 3.9}; CHECK_VEC(resample_uniform(X, Y, 2), e_, 1e-12); }
  { const Vec e_ = {1.0}; CHECK_VEC(resample_uniform(X, Y, 1), e_, 1e-12); }
  { const Vec e_ = {1.0, 1.7857142857142858, 1.95, 1.7, 2.8428571428571425, 3.1333333333333333, 2.8555555555555556, 3.3777777777777773, 4.1, 4.016666666666667, 3.933333333333333}; CHECK_VEC(resample_step(X, Y, 0.5), e_, 1e-13); }
  { const Vec e_ = {1.0, 1.8, 3.0777777777777775, 3.9555555555555557, 3.9}; CHECK_VEC(resample_step(X, Y, 1.3), e_, 1e-13); }
  CHECK(resample_uniform(X, Y, 0).empty() && resample_step(X, Y, 0.0).empty() && resample_step(X, Y, -1.0).empty() && resample_step(X, Y, NaN).empty());
  { const Vec xb = {1.0, 0.0}, yb = {1.0, 2.0}; CHECK(resample_uniform(xb, yb, 5).empty() && resample_step(xb, yb, 0.1).empty()); }
  { const Vec e_ = {0.0, 0.35, 0.7, 1.85, 2.4076923076923076, 3.55, 5.196000000000001, 5.2, NaN, NaN}; CHECK_VEC(inverse_interp(X, YM, YQ, 0), e_, 1e-13); }
  { const Vec e_ = {0.0, 0.4405044643569142, 0.7, 1.839097324427357, 2.5131252921870906, 3.578899920642214, 5.196238079341938, 5.2, NaN, NaN}; CHECK_VEC(inverse_interp(X, YM, YQ, 1), e_, 1e-11); }
  { const Vec q = {0.75, 3.0, 8.0}; Vec r = inverse_interp(X, YM, q, 1); Vec back = pchip(X, YM, r, 0); for (int i = 0; i < 3; ++i) CHECK_NEAR(back[i], q[i], 1e-11); }
  { Vec xr(X.rbegin(), X.rend()); const Vec q = {2.0}; Vec r = inverse_interp(X, YD, q, 0); CHECK_NEAR(r[0], 3.4, 1e-13); }
  { const Vec q = {2.0}; CHECK_NAN(inverse_interp(X, Y, q, 0)[0]); CHECK_NAN(inverse_interp(X, YM, q, 2)[0]); const Vec qn = {NaN}; CHECK_NAN(inverse_interp(X, YM, qn, 0)[0]); }
  CHECK(interp_monotone_check(YM) == 1); CHECK(interp_monotone_check(YD) == -1); CHECK(interp_monotone_check(Y) == 0);
  { const Vec a = {1.0, 1.0, 2.0}, b = {3.0, 2.0, 2.0}, c = {4.0, 4.0}, d = {1.0, NaN, 2.0}, e = {1.0}; CHECK(interp_monotone_check(a) == 2); CHECK(interp_monotone_check(b) == -2); CHECK(interp_monotone_check(c) == 2); CHECK(interp_monotone_check(d) == 0); CHECK(interp_monotone_check(e) == 0); CHECK(interp_monotone_check(Vec{}) == 0); }

}

TEST(bspline) {

  const Vec TK = {0.0, 0.0, 0.0, 0.0, 1.0, 2.5, 3.0, 4.0, 4.0, 4.0, 4.0}; const Vec CF = {1.0, -0.5, 2.0, 0.7, -1.2, 0.3, 2.2}; const Vec XB = {0.0, 0.3, 1.0, 1.7, 2.5, 2.6, 3.9, 4.0}; const Vec XBO = {-0.5, 4.5}; const Vec TU = {0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0}; const Vec CU = {0.5, 1.0, -1.0, 2.0, 0.0}; const Vec XBU = {3.0, 3.4, 4.0, 4.9, 5.0};
  { const Vec e_ = {1.0, 0.24201999999999993, 0.9266666666666667, 1.0881022222222219, 0.04166666666666663, -0.1339555555555557, 1.6571888888888886, 2.2}; CHECK_VEC(bspline_eval(TK, CF, 3, XB, 0), e_, 1e-12); }
  { const Vec e_ = {5.509166666666667, 5.70138888888889}; CHECK_VEC(bspline_eval(TK, CF, 3, XBO, 3), e_, 1e-12); }
  { const Vec e_ = {1.0, 2.2}; CHECK_VEC(bspline_eval(TK, CF, 3, XBO, 1), e_, 1e-12); }
  { const Vec e_ = {NaN, NaN}; CHECK_VEC(bspline_eval(TK, CF, 3, XBO, 0), e_, 1e-12); }
  { const Vec e_ = {0.5833333333333334, 0.16333333333333344, -0.16666666666666669, 1.0933333333333335, 1.1666666666666665}; CHECK_VEC(bspline_eval(TU, CU, 3, XBU, 0), e_, 1e-12); }
  { const Vec e_ = {1.0, 0.3429999999999999, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}; CHECK_VEC(bspline_basis(TK, 3, 0, XB), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.08928, 0.5066666666666667, 0.4046533333333333, 0.041666666666666664, 0.02133333333333332, 0.0, 0.0}; CHECK_VEC(bspline_basis(TK, 3, 2, XB), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0035999999999999995, 0.13333333333333333, 0.5026222222222221, 0.5833333333333333, 0.5244444444444444, 0.0002222222222222228, 0.0}; CHECK_VEC(bspline_basis(TK, 3, 3, XB), e_, 1e-12); }
  { const Vec e_ = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.7289999999999998, 1.0}; CHECK_VEC(bspline_basis(TK, 3, 6, XB), e_, 1e-12); }
  
  // partition of unity inside the clamped domain
  { Vec s(XB.size(), 0.0); for (int i = 0; i < 7; ++i) { Vec b = bspline_basis(TK, 3, i, XB); for (std::size_t j = 0; j < s.size(); ++j) s[j] += b[j]; } for (double v : s) CHECK_NEAR(v, 1.0, 1e-13); }
  // degree 0 and 1
  { const Vec t0 = {0.0, 1.0, 2.0, 3.0}, c0 = {4.0, 5.0, 6.0}, q = {0.5, 1.0, 2.5, 3.0}; Vec r = bspline_eval(t0, c0, 0, q, 0); CHECK(r[0] == 4.0 && r[1] == 5.0 && r[2] == 6.0 && r[3] == 6.0); }
  { const Vec t1 = {0.0, 0.0, 1.0, 2.0, 2.0}, c1 = {0.0, 2.0, 1.0}, q = {0.5, 1.0, 1.5, 2.0}; Vec r = bspline_eval(t1, c1, 1, q, 0); CHECK_NEAR(r[0], 1.0, 1e-14); CHECK_NEAR(r[1], 2.0, 1e-14); CHECK_NEAR(r[2], 1.5, 1e-14); CHECK_NEAR(r[3], 1.0, 1e-14); }
  // clamped knot vector helper
  { const Vec e_ = {0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0}; CHECK_VEC(bspline_clamped_knots(7, 3, 0.0, 4.0), e_, 1e-14); }
  { const Vec e_ = {-1.0, -1.0, -1.0, -1.0, 2.0, 2.0, 2.0, 2.0}; CHECK_VEC(bspline_clamped_knots(4, 3, -1.0, 2.0), e_, 1e-12); }
  CHECK(bspline_clamped_knots(3, 3, 0.0, 1.0).empty() && bspline_clamped_knots(5, 3, 1.0, 1.0).empty() && bspline_clamped_knots(5, -1, 0.0, 1.0).empty());
  // failure behaviour
  { const Vec q = {1.0}; const Vec bad = {0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 6.0, 7.0}; CHECK_NAN(bspline_eval(bad, Vec(4, 1.0), 3, q, 0)[0]); CHECK_NAN(bspline_eval(TK, Vec(3, 1.0), 3, q, 0)[0]); CHECK_NAN(bspline_eval(TK, CF, -1, q, 0)[0]); const Vec qn = {NaN}; CHECK_NAN(bspline_eval(TK, CF, 3, qn, 0)[0]); CHECK_NAN(bspline_basis(TK, 3, 7, q)[0]); CHECK_NAN(bspline_basis(TK, 3, -1, q)[0]); CHECK_NAN(bspline_basis(TK, 3, 0, qn)[0]); CHECK(bspline_basis(TK, 3, 0, Vec{-1.0})[0] == 0.0); }

}

TEST(smoothing_spline) {

  const Vec XS = {0.0, 1.1, 1.9, 3.2, 4.0, 5.0, 6.15, 6.8, 8.0, 9.0}; const Vec YS = {0.3, 0.6912073600614355, 1.0463000876874144, 0.19162585657241993, -1.0568024953079282, -0.7589242746631384, -0.23279190885251674, 0.6441133511386081, 0.7393582466233818, 0.4621184852417566}; const Vec QS = {0.0, 0.5, 1.7, 3.3, 4.5, 6.2, 8.0, 9.0};
  { const Vec e_ = {0.31859610845988434, 0.5407943691069329, 0.904912825844193, -0.08736047302696409, -0.9075870244092407, -0.04678514167197773, 0.7324751759011384, 0.5038299828453746}; CHECK_VEC(smoothing_spline(XS, YS, 0.1, QS, 0), e_, 1e-09); }
  { const Vec e_ = {0.6341182987230067, 0.5657518008958099, 0.3532667541304234, -0.06269931086224428, -0.2498930547966918, -0.047791065115197325, 0.41196188782981147, 0.6413334519058436}; CHECK_VEC(smoothing_spline(XS, YS, 5.0, QS, 0), e_, 1e-09); }
  { const Vec e_ = {0.2996640265873123, 0.4517746219878864, 0.9878214701932186, 0.01723702825237843, -1.0638168122695646, -0.16499064949520056, 0.7416879646619202, 0.46195630037743013}; CHECK_VEC(smoothing_spline(XS, YS, 0.001, QS, 0), e_, 1e-09); }
  { const Vec e_ = {0.31859610845988434, 0.7747031309939945, 0.8938371803763819, 0.01937543911820394, -0.7501211262018407, -0.8165021528517886, -0.08936379512908776, 0.4393747649891715, 0.7324751759011384, 0.5038299828453746}; CHECK_VEC(smoothing_spline_fit(XS, YS, 0.1), e_, 1e-09); }
  { const Vec e_ = {0.24632110270426352, 0.23567037107908712, 0.22792446411104686, 0.21533841745908194, 0.20759481161697196, 0.19791808366664337, 0.18679365498668937, 0.18050730331277925, 0.16890309193331263, 0.15923340807815142}; CHECK_VEC(smoothing_spline_fit(XS, YS, 1e6), e_, 1e-08); }
  { Vec g = smoothing_spline_fit(XS, YS, 1e9); { const Vec e_ = {0.24630987652448164, 0.23566572453294848, 0.22792452308456074, 0.21534507073093065, 0.2076038692825429, 0.19792736747205822, 0.18679939039000085, 0.18050966421318582, 0.1688978620406042, 0.1592213602301195}; CHECK_VEC(g, e_, 0.0001); } }
  { Vec a = smoothing_spline(XS, YS, 0.0, QS, 0), b = spline_natural(XS, YS, QS, 0); for (std::size_t i = 0; i < a.size(); ++i) CHECK_NEAR(a[i], b[i], 1e-9); }
  { const Vec x2 = {0.0, 1.0}, y2 = {1.0, 3.0}; Vec r = smoothing_spline_fit(x2, y2, 2.0); CHECK(r[0] == 1.0 && r[1] == 3.0); }
  { const Vec q = {1.0}; CHECK_NAN(smoothing_spline(XS, YS, -1.0, q, 0)[0]); CHECK_NAN(smoothing_spline(XS, YS, NaN, q, 0)[0]); const Vec xb = {0.0, 0.0, 1.0}, yb = {1.0, 2.0, 3.0}; CHECK_NAN(smoothing_spline(xb, yb, 1.0, q, 0)[0]); CHECK_NAN(smoothing_spline_fit(xb, yb, 1.0)[0]); }

}

TEST(rbf) {

  const Vec XR = {0.0, 0.8, 1.5, 2.1, 3.4, 4.0, 5.5}; const Vec YR = {1.0, 0.2, -0.5, 0.9, 1.4, 0.3, -0.8}; const Vec QR = {0.2, 1.0, 1.8, 2.5, 3.7, 4.8, 5.5};
  { const Vec e_ = {0.9537299338748589, -0.18052930453150706, 0.1519077163985556, 1.2096698734028284, 0.9068821355194704, -0.15850617642832934, -0.7999999999999998}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 0, 1.5, 0), e_, 1e-08); }
  { const Vec e_ = {0.8911482828292501, -0.15048940630891217, 0.0773236075587751, 1.609987111719641, 0.8680977181089755, -0.5265778699374337, -0.79999999999999}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 1, 1.5, 0), e_, 1e-08); }
  { const Vec e_ = {0.9016221025196081, -0.12549796861338391, 0.12623095621813407, 1.3115120605115276, 0.8904209360111304, -0.37344544966017557, -0.8000000000000005}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 2, 1.5, 0), e_, 1e-08); }
  { const Vec e_ = {0.8277068658252184, -0.10410616574387037, 0.11953938776644876, 1.4196752149032401, 0.8745630489524037, -0.4252253542676733, -0.8000000000000003}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 3, 1.5, 0), e_, 1e-08); }
  { const Vec e_ = {0.7999999999999996, -4.440892098500626e-16, 0.19999999999999996, 1.0538461538461537, 0.8499999999999988, -0.2866666666666666, -0.7999999999999998}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 4, 1.5, 0), e_, 1e-08); }
  { const Vec e_ = {0.853104189489469, -0.13438611217743918, 0.07700875161497603, 1.624318287761359, 0.8640843356379474, -0.5519110300460445, -0.799999999999959}; CHECK_VEC(rbf_interp_1d(XR, YR, QR, 5, 1.5, 0), e_, 1e-08); }
  // interpolates the data
  { for (int k = 0; k < 6; ++k) { Vec r = rbf_interp_1d(XR, YR, XR, k, 1.0, 0); for (std::size_t i = 0; i < XR.size(); ++i) CHECK_NEAR(r[i], YR[i], 1e-8); } }
  // unsorted nodes give the same answer
  { const Vec xu = {4.0, 0.0, 5.5, 1.5, 0.8, 3.4, 2.1}, yu = {0.3, 1.0, -0.8, -0.5, 0.2, 1.4, 0.9}; Vec a = rbf_interp_1d(xu, yu, QR, 3, 1.0, 0), b = rbf_interp_1d(XR, YR, QR, 3, 1.0, 0); for (std::size_t i = 0; i < a.size(); ++i) CHECK_NEAR(a[i], b[i], 1e-9); }
  { const Vec q = {-1.0, 6.0}; Vec r = rbf_interp_1d(XR, YR, q, 3, 1.0, 0); CHECK_NAN(r[0]); r = rbf_interp_1d(XR, YR, q, 3, 1.0, 1); CHECK_NEAR(r[0], YR[0], 1e-8); r = rbf_interp_1d(XR, YR, q, 3, 1.0, 3); CHECK(!is_nan(r[1])); }
  { const Vec q = {1.0}; CHECK_NAN(rbf_interp_1d(XR, YR, q, 6, 1.0, 0)[0]); CHECK_NAN(rbf_interp_1d(XR, YR, q, 0, 0.0, 0)[0]); CHECK_NAN(rbf_interp_1d(XR, YR, q, 0, NaN, 0)[0]); const Vec xd = {1.0, 1.0, 2.0}, yd = {1.0, 2.0, 3.0}; CHECK_NAN(rbf_interp_1d(xd, yd, q, 0, 1.0, 0)[0]); CHECK_NAN(rbf_interp_1d(XR, Vec(3, 1.0), q, 0, 1.0, 0)[0]); const Vec qn = {NaN}; CHECK_NAN(rbf_interp_1d(XR, YR, qn, 0, 1.0, 0)[0]); }

}

TEST(fill_nan) {

  const Vec YF = {NaN, NaN, 2.0, NaN, NaN, 5.0, 6.0, NaN, 8.0, NaN}; const Vec XF = {0.0, 1.0, 2.0, 4.0, 5.0, 6.0, 7.0, 8.0, 10.0, 11.0};
  { const Vec e_ = {NaN, NaN, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, NaN}; CHECK_VEC(fill_nan_linear(YF, 0), e_, 1e-12); }
  { const Vec e_ = {2.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}; CHECK_VEC(fill_nan_linear(YF, 1), e_, 1e-12); }
  { const Vec e_ = {NaN, NaN, 2.0, 3.5, 4.25, 5.0, 6.0, 6.666666666666667, 8.0, NaN}; CHECK_VEC(fill_nan_interp(XF, YF, 0), e_, 1e-12); }
  { const Vec e_ = {2.0, 2.0, 2.0, 3.5, 4.25, 5.0, 6.0, 6.666666666666667, 8.0, 8.0}; CHECK_VEC(fill_nan_interp(XF, YF, 1), e_, 1e-12); }
  { const Vec all = {NaN, NaN}; Vec r = fill_nan_linear(all, 1); CHECK(is_nan(r[0]) && is_nan(r[1])); const Vec none = {1.0, 2.0}; r = fill_nan_linear(none, 0); CHECK(r[0] == 1.0 && r[1] == 2.0); CHECK(fill_nan_linear(Vec{}, 0).empty()); }
  { const Vec xb = {0.0, 2.0, 1.0}, yb = {1.0, NaN, 3.0}; Vec r = fill_nan_interp(xb, yb, 0); CHECK_NAN(r[0]); CHECK_NAN(fill_nan_interp(XF, YF, 5)[0]); CHECK_NAN(fill_nan_interp(Vec(3, 1.0), YF, 0)[0]); }

}

TEST(single_query) {
const Vec X = {0.0, 0.7, 1.5, 2.2, 3.1, 4.0, 5.2};
const Vec Y = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 3.9};
const Vec XQ = {0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4};
const Vec XO = {-0.5, 5.7};
const Vec XQO = {-0.5, 0.0, 0.35, 1.0, 1.5, 2.6, 3.9, 5.2, 4.4, 5.7};
  const Vec YPER = {1.0, 2.1, 1.7, 3.3, 2.8, 4.1, 1.0};
  CHECK_NEAR(interp_linear_at(X, Y, 1.0, 0), 1.95, 1e-12);
  CHECK_NEAR(interp_linear_at(X, Y, 2.9, 0), 2.911111111111111, 1e-12);
  CHECK_NEAR(interp_linear_at(X, Y, 6.0, 2), 3.7666666666666666, 1e-12);
  CHECK_NAN(interp_linear_at(X, Y, 6.0, 0)); CHECK_NAN(interp_linear_at(X, Y, NaN, 0));
  CHECK_NEAR(spline_at(X, Y, 2.9, 0, 0), 2.9023680045843765, 1e-12);
  CHECK_NEAR(spline_at(X, Y, 2.9, 1, 0), 2.9241274368753007, 1e-12);
  CHECK_NEAR(spline_at(X, YPER, 6.0, 2, 0), 2.12434343733694, 1e-12);
  CHECK_NAN(spline_at(X, Y, 2.9, 3, 0)); CHECK_NAN(spline_at(X, Y, 9.0, 1, 0)); CHECK_NAN(spline_at(X, Y, 1.0, -1, 0));
  CHECK_NEAR(pchip_at(X, Y, 2.9, 0), 2.8631001371742113, 1e-12);
  CHECK_NAN(pchip_at(X, Y, -1.0, 0)); CHECK_NEAR(pchip_at(X, Y, -1.0, 1), 1.0, 1e-12);

}

TEST(scalar_helpers) {

  CHECK_NEAR(cosine_interp(0.0, 10.0, 0.5), 5.0, 1e-14); CHECK_NEAR(cosine_interp(0.0, 10.0, 0.25), 10.0 * (1.0 - std::cos(3.14159265358979323846 * 0.25)) / 2.0, 1e-14); CHECK(cosine_interp(1.0, 2.0, 0.0) == 1.0);
  CHECK_NEAR(catmull_rom_scalar(0.0, 1.0, 4.0, 9.0, 0.5), 2.25, 1e-14); CHECK_NEAR(catmull_rom_scalar(1.0, 2.0, 3.0, 4.0, 0.3), 2.3, 1e-14); CHECK(catmull_rom_scalar(5.0, 2.0, 7.0, 1.0, 0.0) == 2.0); CHECK_NEAR(catmull_rom_scalar(5.0, 2.0, 7.0, 1.0, 1.0), 7.0, 1e-14);
  CHECK_NEAR(hermite_scalar(2.0, 0.5, -1.0, 3.0, 0.3), 1.2365, 1e-14);
  CHECK_NEAR(hermite_scalar(2.0, 0.5, -1.0, 3.0, 0.9), -1.1545000000000005, 1e-14);
  CHECK_NEAR(bilinear_scalar(1.0, 2.0, 3.0, 5.0, 0.5, 0.5), 2.75, 1e-15); CHECK_NEAR(bilinear_scalar(1.0, 2.0, 3.0, 5.0, 1.0, 0.0), 2.0, 1e-15); CHECK_NEAR(bilinear_scalar(1.0, 2.0, 3.0, 5.0, 0.25, 0.75), 0.75 * (0.75 * 3.0 + 0.25 * 5.0) + 0.25 * (0.75 * 1.0 + 0.25 * 2.0), 1e-14);

}
