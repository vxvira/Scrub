// Tests for scrub/math/polynomial.hpp. Reference values from numpy 2.4 / scipy 1.17 (generated once, pasted as literals),
// exact identities, and property tests. Polynomials are highest-degree-first; orthogonal series are lowest-order-first.
#include <scrub/math/polynomial.hpp>
#include "check.hpp"
using namespace scrub;
using namespace scrub::math;

static void vclose(const Vec& a, std::initializer_list<double> e, double tol, int line) {
  ++scrub_test::checks();
  bool ok = a.size() == e.size();
  std::size_t bad = 0;
  if (ok) {
    std::size_t i = 0;
    for (double ev : e) {
      double av = a[i];
      bool both_nan = std::isnan(av) && std::isnan(ev);
      if (!both_nan && !(std::fabs(av - ev) <= tol * (1.0 + std::fabs(ev)))) { ok = false; bad = i; break; }
      ++i;
    }
  }
  if (!ok) {
    ++scrub_test::failures();
    std::printf("  line %d: vector mismatch (size %zu vs %zu, first bad index %zu)\n", line, a.size(), e.size(), bad);
    for (double v : a) std::printf("    got %.17g\n", v);
  }
}
#define CHECK_VEC(a, tol, ...) vclose((a), std::initializer_list<double>{__VA_ARGS__}, (tol), __LINE__)
#define CHECK_EMPTY(a) CHECK((a).empty())

static Vec V(std::initializer_list<double> l) { return Vec(l); }
static Matrix mk(i64 r, i64 c, const Vec& v) { Matrix m(r, c, 0.0); m.a = v; return m; }
static Vec row_of(const Matrix& m, i64 i) { return Vec(m.a.begin() + i * m.cols, m.a.begin() + (i + 1) * m.cols); }

// deterministic pseudo-random numbers in [-1, 1)
struct Lcg {
  std::uint64_t s = 88172645463325252ULL;
  double next() {
    s ^= s << 13; s ^= s >> 7; s ^= s << 17;
    return static_cast<double>(s >> 11) / 4503599627370496.0 - 1.0;
  }
};

TEST(evaluation) {
  Vec p1 = V({3, 0, -2, 5}), xs = V({-2, -0.5, 0, 1.5, 4});
  CHECK_NEAR(polyval(p1, 2.0), 25, 1e-14);
  CHECK_NAN(polyval(Vec{}, 2.0));
  CHECK_NAN(polyval(p1, NaN));
  CHECK(polyval(V({7}), 123.0) == 7.0);
  CHECK_VEC(polyval_many(p1, xs), 1e-13, -15, 5.625, 5, 12.125, 189);
  CHECK_EMPTY(polyval_many(Vec{}, xs));
  CHECK_EMPTY(polyval_many(p1, Vec{}));
  auto [re, im] = polyval_complex(V({1, 2, 3}), 1.0, 2.0);
  CHECK_NEAR(re, 2, 1e-14);
  CHECK_NEAR(im, 8, 1e-14);
  auto [r0, i0] = polyval_complex(V({1, 0, 1}), 0.0, 1.0);
  CHECK_ABS(r0, 0.0, 1e-15);
  CHECK_ABS(i0, 0.0, 1e-15);
  CHECK_NAN(std::get<0>(polyval_complex(Vec{}, 0.0, 1.0)));
  Vec pd = V({1, -3, 0, 2, 5, -1});
  CHECK_VEC(polyval_derivs(pd, 1.3, 6), 1e-12, 4.0246300000000002, -1.8834999999999997, -12.900000000000002, 7.8000000000000007, 84, 120, 0);
  CHECK_VEC(polyval_derivs(V({1, -3, 0, 2}), 2.0, 5), 1e-14, -2, 0, 6, 6, 0, 0);  // beyond the degree: zeros
  CHECK_EMPTY(polyval_derivs(pd, 1.0, -1));
  CHECK_EMPTY(polyval_derivs(Vec{}, 1.0, 2));
  CHECK_VEC(horner_steps(V({2, -6, 2, -1}), 3.0), 1e-15, 2, 0, 2, 5);
  CHECK_EMPTY(horner_steps(Vec{}, 3.0));
  Matrix A2 = mk(2, 2, V({1, 2, 3, 4}));
  Matrix m1 = polyvalm(V({1, 0, -1}), A2);
  CHECK_VEC(m1.a, 1e-13, 6, 10, 15, 21);
  Matrix m2 = polyvalm(V({2, -3, 1, 4}), A2);
  CHECK_VEC(m2.a, 1e-13, 58, 80, 120, 178);
  Matrix A3 = mk(3, 3, V({1, 0, 2, -1, 3, 1, 0.5, 2, -2}));
  CHECK_VEC(polyvalm(V({1, -2, 0.5, 3}), A3).a, 1e-12, -3.5, 0, 17, -8.5, 13.5, 8.5, 4.25, 17, -29);
  CHECK(polyvalm(V({1, 2}), Matrix(2, 3, 1.0)).empty());
  CHECK(polyvalm(Vec{}, A2).empty());
}

TEST(fitting) {
  Vec x = V({-2, -1.6153846153846154, -1.2307692307692308, -0.84615384615384603, -0.46153846153846145, -0.076923076923076872, 0.30769230769230793, 0.69230769230769251, 1.0769230769230771, 1.4615384615384617, 1.8461538461538463, 2.2307692307692308, 2.6153846153846159, 3}), y = V({3.7002460306714964, 3.2625938958494407, 2.6679307357095317, 2.098690917637712, 1.7911322972214587, 1.3572692324690734, 1.326503003632824, 1.4438054523881028, 1.0580903303361611, 1.1497557255435222, 1.6427567577839675, 2.0577906924831728, 2.6368771147062717, 3.2639063910583594}), w = V({1.2568223884369298, 1.3302460281117388, 1.993250425151589, 1.6889928788206297, 1.433268844161744, 1.9834402215228273, 0.82296304735339842, 0.74031805078676682, 1.4188094064095462, 0.56591301194207499, 0.55352041816039421, 1.2723332304070554, 1.1993090379879336, 1.8757516597892785});
  CHECK_VEC(polyfit(x, y, 1), 1e-9, -0.14414409446624168, 2.176168374196771);
  CHECK_VEC(polyfit(x, y, 2), 1e-9, 0.37154186345849477, -0.51568595792473604, 1.3759243605938587);
  CHECK_VEC(polyfit(x, y, 3), 1e-9, 0.028266632559638991, 0.32914191461903647, -0.61595723733008345, 1.4331266584364417);
  CHECK_VEC(polyfit(x, y, 5), 1e-8, -0.0003665874804145034, -0.0016808600927132782, 0.035391839600208683, 0.33721410251655642, -0.63264874463427956, 1.4275771562527151);
  CHECK_VEC(polyfit_weighted(x, y, w, 3), 1e-9, 0.025065315939920622, 0.34436334397776319, -0.62034042222874219, 1.3831288899910992);
  CHECK_VEC(polyfit_ridge(x, y, 3, 0.5), 1e-9, 0.0095659895554591114, 0.11779133923503338, -0.19988286687275883, 1.855749168319381);
  CHECK_VEC(polyfit_ridge(x, y, 3, 0.0), 1e-9, 0.028266632559638991, 0.32914191461903647, -0.61595723733008345, 1.4331266584364417);
  // invalid input
  CHECK_EMPTY(polyfit(x, V({1, 2}), 2));
  CHECK_EMPTY(polyfit(x, y, -1));
  CHECK_EMPTY(polyfit(V({1, 2}), V({1, 2}), 2));   // underdetermined
  CHECK_EMPTY(polyfit(V({1, 1, 1, 1}), V({1, 2, 3, 4}), 1));  // repeated abscissa: rank deficient
  Vec yn = y; yn[3] = NaN;
  CHECK_EMPTY(polyfit(x, yn, 2));
  CHECK_EMPTY(polyfit_weighted(x, y, V({1, 2}), 2));
  CHECK_EMPTY(polyfit_ridge(x, y, 2, -1.0));
  // stats
  auto [c, r2, rmse] = polyfit_with_stats(x, y, 3);
  CHECK_VEC(c, 1e-9, 0.028266632559638991, 0.32914191461903647, -0.61595723733008345, 1.4331266584364417);
  CHECK_NEAR(r2, 0.98291698553059581, 1e-9);
  CHECK_NEAR(rmse, 0.10909043262168766, 1e-9);
  CHECK_NAN(std::get<1>(polyfit_with_stats(V({0, 1, 2, 3}), V({5, 5, 5, 5}), 1)));  // zero total variance
  CHECK(std::get<0>(polyfit_with_stats(x, V({1}), 1)).empty());
  auto [s_r2, s_adj, s_rse, s_f] = poly_regression_stats(x, y, 3);
  CHECK_NEAR(s_r2, 0.98291698553059581, 1e-9);
  CHECK_NEAR(s_adj, 0.97779208118977456, 1e-9);
  CHECK_NEAR(s_rse, 0.12907754059255144, 1e-9);
  CHECK_NEAR(s_f, 191.79225994549705, 1e-8);
  CHECK_NAN(std::get<0>(poly_regression_stats(V({1, 2, 3}), V({1, 2, 3}), 2)));  // n == number of coefficients
  CHECK_VEC(poly_coeff_errors(x, y, 3), 1e-6, 0.01212542585510783, 0.024336541773094859, 0.051055312748128481, 0.055936277933283568);
  CHECK_EMPTY(poly_coeff_errors(V({1, 2, 3}), V({1, 2, 4}), 2));
  CHECK_VEC(poly_residuals(x, y, polyfit(x, y, 3)), 1e-9, -0.055229700424145989, 0.094726432833760921, 0.030820219909221791, -0.074163482244105072, 0.0063836715289717905, -0.12517347119553035, 0.050916859402372339, 0.26997699456578705, -0.12872882453631918, -0.17445202026970796, 0.047113016707117872, 0.047014041387549277, 0.057621128404434341, -0.046824866069413051);
  CHECK_EMPTY(poly_residuals(x, V({1}), V({1, 2})));
  CHECK_NEAR(poly_r2(x, y, polyfit(x, y, 3)), 0.98291698553059581, 1e-9);
  double ymean = 0;
  for (double v : y) ymean += v;
  ymean /= static_cast<double>(y.size());
  CHECK_ABS(poly_r2(x, y, V({ymean})), 0.0, 1e-12);   // the mean model explains nothing
  CHECK_NAN(poly_r2(x, V({1}), V({1.0})));
  // exact interpolation through 5 points
  Vec ex = V({0, 1, 2, 3, 5}), ey = V({1, 2, 0, 5, -3});
  CHECK_VEC(polyfit_exact(ex, ey), 1e-10, -0.65833333333332711, 5.6166666666666174, -13.741666666666566, 9.7833333333332888, 0.99999999999993927);
  Vec fe = polyfit_exact(ex, ey);
  for (std::size_t i = 0; i < ex.size(); ++i) CHECK_NEAR(polyval(fe, ex[i]), ey[i], 1e-11);
  CHECK_VEC(polyfit_exact(V({2.0}), V({3.0})), 0.0, 3);
  CHECK(std::isnan(polyfit_exact(V({1, 1}), V({2, 3}))[0]));  // repeated abscissa
  CHECK_EMPTY(polyfit_exact(Vec{}, Vec{}));
  // Chebyshev-basis fit equals numpy's Chebyshev.fit coefficients and is the same function as the monomial fit
  CHECK_VEC(polyfit_chebyshev(x, y, 4), 1e-9, 2.3721992758582471, -0.33278877042002375, 1.1596532264573352, 0.11041653343609002, -0.012682269500729931);
  Vec cc = polyfit_chebyshev(x, y, 3), mono = polyfit(x, y, 3);
  for (double xv : {-2.0, -0.3, 1.1, 3.0}) CHECK_NEAR(chebyshev_eval_domain(cc, xv, -2.0, 3.0), polyval(mono, xv), 1e-9);
  CHECK_EMPTY(polyfit_chebyshev(V({1, 1, 1}), V({1, 2, 3}), 1));
  CHECK_EMPTY(polyfit_chebyshev(x, y, 20));
  // best degree
  Vec bx = V({-1, -0.89655172413793105, -0.7931034482758621, -0.68965517241379315, -0.5862068965517242, -0.48275862068965514, -0.37931034482758619, -0.27586206896551724, -0.17241379310344829, -0.068965517241379337, 0.034482758620689724, 0.13793103448275867, 0.24137931034482762, 0.34482758620689657, 0.44827586206896552, 0.55172413793103448, 0.65517241379310343, 0.75862068965517238, 0.86206896551724133, 0.96551724137931028, 1.0689655172413794, 1.1724137931034484, 1.2758620689655173, 1.3793103448275863, 1.4827586206896552, 1.5862068965517242, 1.6896551724137931, 1.7931034482758621, 1.896551724137931, 2}), by = V({3.4995149905459892, 3.1961390351632435, 2.8854120787302016, 2.6123449404857966, 2.3344478651052838, 2.073956811910143, 1.8411678447356443, 1.5816987317246833, 1.3593656271836008, 1.149153054440776, 0.92579300875223391, 0.73253339667538298, 0.54747800647411182, 0.37043567743339484, 0.19167334185472912, 0.049512888629572697, -0.0821311474710507, -0.2449601507051849, -0.34396265350028338, -0.46372917080129805, -0.57300209989826623, -0.63754636961386479, -0.73018953129770225, -0.81936506500202733, -0.86548551547685149, -0.90862073793262033, -0.95373086524875117, -0.97176780577037847, -0.99531440031207685, -0.99332752439165672});
  auto [bd, bcoef, baic] = polyfit_best_degree(bx, by, 7);
  CHECK(bd == 2);
  CHECK_VEC(bcoef, 1e-9, 0.4995952121336113, -1.9967542034617891, 0.99852390001595848);
  CHECK_NEAR(baic, -279.85224329168773, 1e-9);
  CHECK(std::get<0>(polyfit_best_degree(V({1, 2}), V({1, 2}), 3)) == -1);
  // an exact quadratic is detected as quadratic, not a higher degree
  Vec qx, qy;
  for (int i = 0; i < 12; ++i) { qx.push_back(i * 0.5); qy.push_back(2.0 - 3.0 * qx.back() + 0.25 * qx.back() * qx.back()); }
  CHECK(std::get<0>(polyfit_best_degree(qx, qy, 6)) == 2);
}

TEST(arithmetic) {
  Vec a = V({1, 2, 3}), b = V({4, 5});
  CHECK_VEC(polyadd(a, b), 1e-15, 1, 6, 8);
  CHECK_VEC(polysub(a, b), 1e-15, 1, -2, -2);
  CHECK_VEC(polymul(a, b), 1e-15, 4, 13, 22, 15);
  CHECK_VEC(polyadd(V({1, 2}), V({-1, 3})), 0.0, 5);       // leading zero stripped
  CHECK_VEC(polysub(V({1, 2}), V({1, 2})), 0.0, 0);        // zero polynomial
  CHECK_VEC(polyadd(V({0, 0, 1}), V({2})), 0.0, 3);        // leading zeros in the input
  CHECK_EMPTY(polyadd(Vec{}, a));
  CHECK_EMPTY(polymul(a, Vec{}));
  CHECK_VEC(polymul(V({0, 1, 1}), V({1, -1})), 0.0, 1, 0, -1);
  Vec da = V({2, -3, 5, -7, 1}), db = V({1, -2, 1});
  auto [q, r] = polydiv(da, db);
  CHECK_VEC(q, 1e-14, 2, 1, 5);
  CHECK_VEC(r, 1e-14, 2, -4);
  CHECK_VEC(polyquot(da, db), 1e-14, 2, 1, 5);
  CHECK_VEC(polyrem(da, db), 1e-14, 2, -4);
  auto [q2, r2] = polydiv(V({1, 2}), V({1, 0, 3}));  // degree(a) < degree(b)
  CHECK_VEC(q2, 0.0, 0);
  CHECK_VEC(r2, 0.0, 1, 2);
  auto [q3, r3] = polydiv(V({1, 0, -1}), V({1, -1}));  // exact division: remainder {0}
  CHECK_VEC(q3, 1e-15, 1, 1);
  CHECK_VEC(r3, 1e-15, 0);
  CHECK_EMPTY(std::get<0>(polydiv(da, V({0, 0}))));
  CHECK_EMPTY(polyquot(da, Vec{}));
  CHECK_EMPTY(polyrem(Vec{}, db));
  // property: q*d + r = p
  Vec back = polyadd(polymul(q, db), r);
  CHECK_VEC(back, 1e-13, 2, -3, 5, -7, 1);
  CHECK_VEC(polypow(V({1, 1}), 5), 1e-15, 1, 5, 10, 10, 5, 1);
  CHECK_VEC(polypow(V({1, -1, 2}), 3), 1e-14, 1, -3, 9, -13, 18, -12, 8);
  CHECK_VEC(polypow(V({3, 1}), 0), 0.0, 1);
  CHECK_EMPTY(polypow(V({1, 1}), -1));
  CHECK_EMPTY(polypow(Vec{}, 2));
  Vec cp = V({2, -1, 3}), cq = V({1, 1, 0});
  CHECK_VEC(polycompose(cp, cq), 1e-14, 2, 4, 1, -1, 3);
  CHECK_VEC(polycompose(V({5}), cq), 0.0, 5);
  CHECK_EMPTY(polycompose(Vec{}, cq));
  Vec sp4 = V({1, -2, 3, 4});
  CHECK_VEC(polyshift(sp4, 2.0), 1e-13, 1, 4, 7, 10);
  CHECK_VEC(polyscale(sp4, 3.0), 1e-13, 27, -18, 9, 4);
  CHECK_VEC(polyreverse(V({1, 2, 0})), 0.0, 0, 2, 1);
  CHECK_EMPTY(polyreverse(Vec{}));
  CHECK_VEC(polytrim(V({0, 0, 1e-12, 2, 3}), 1e-9), 0.0, 2, 3);
  CHECK_VEC(polytrim(V({0, 0}), 1e-9), 0.0, 0);
  CHECK_VEC(polytrim(V({1e-12}), 1e-9), 0.0, 1e-12);   // never removes the last coefficient
  CHECK_EMPTY(polytrim(Vec{}, 1e-9));
  CHECK(polydegree(V({0, 0, 3, 1})) == 1);
  CHECK(polydegree(V({4})) == 0);
  CHECK(polydegree(V({0, 0})) == -1);
  CHECK(polydegree(Vec{}) == -1);
  CHECK_VEC(polymonic(V({2, 4, 6})), 1e-15, 1, 2, 3);
  CHECK_VEC(polymonic(V({0, -2, 1})), 1e-15, 1, -0.5);
  CHECK_VEC(polymonic(V({0})), 0.0, 0);
  CHECK(poly_is_monic(V({1, 5, 2}), 1e-12));
  CHECK(poly_is_monic(V({0, 1, 5}), 1e-12));
  CHECK(!poly_is_monic(V({2, 1}), 1e-12));
  CHECK(!poly_is_monic(Vec{}, 1e-12));
  // property: product evaluation
  Lcg g;
  for (int t = 0; t < 20; ++t) {
    Vec u, v;
    for (int i = 0; i < 4 + t % 3; ++i) u.push_back(g.next() * 3);
    for (int i = 0; i < 3 + t % 4; ++i) v.push_back(g.next() * 3);
    double xv = g.next() * 2;
    CHECK_NEAR(polyval(polymul(u, v), xv), polyval(u, xv) * polyval(v, xv), 1e-10);
    CHECK_NEAR(polyval(polyadd(u, v), xv), polyval(u, xv) + polyval(v, xv), 1e-10);
    CHECK_NEAR(polyval(polycompose(u, v), xv), polyval(u, polyval(v, xv)), 1e-9);
    CHECK_NEAR(polyval(polyshift(u, 0.7), xv), polyval(u, xv + 0.7), 1e-10);
    CHECK_NEAR(polyval(polyscale(u, 1.7), xv), polyval(u, 1.7 * xv), 1e-10);
    auto [qq, rr] = polydiv(u, v);
    CHECK_NEAR(polyval(qq, xv) * polyval(v, xv) + polyval(rr, xv), polyval(u, xv), 1e-9);
  }
}

TEST(calculus) {
  Vec cp5 = V({1, -3, 0, 2, 5});
  CHECK_VEC(polyder(cp5, 1), 1e-15, 4, -9, 0, 2);
  CHECK_VEC(polyder(cp5, 2), 1e-15, 12, -18, 0);
  CHECK_VEC(polyder(cp5, 0), 1e-15, 1, -3, 0, 2, 5);
  CHECK_VEC(polyder(cp5, 9), 0.0, 0);
  CHECK_VEC(polyder(V({7}), 1), 0.0, 0);
  CHECK_EMPTY(polyder(cp5, -1));
  CHECK_EMPTY(polyder(Vec{}, 1));
  CHECK_VEC(polyint(cp5, 2.5), 1e-15, 0.20000000000000001, -0.75, 0, 1, 5, 2.5);
  CHECK_VEC(polyint(V({0, 0, 6}), 1.0), 0.0, 6, 1);
  CHECK_EMPTY(polyint(Vec{}, 0.0));
  CHECK_VEC(polyint_repeated(cp5, 3), 1e-14, 0.0047619047619047615, -0.024999999999999998, 0, 0.083333333333333329, 0.83333333333333337, 0, 0, 0);
  CHECK_VEC(polyint_repeated(cp5, 0), 0.0, 1, -3, 0, 2, 5);
  CHECK_EMPTY(polyint_repeated(cp5, -2));
  CHECK_NEAR(polyint_definite(cp5, -1.0, 2.0), 13.350000000000001, 1e-13);
  CHECK_NEAR(polyint_definite(V({1, 0}), 0.0, 3.0), 4.5, 1e-15);
  CHECK_NAN(polyint_definite(Vec{}, 0.0, 1.0));
  // d/dx of the antiderivative is the polynomial
  Vec back = polyder(polyint(cp5, 9.0), 1);
  CHECK_VEC(back, 1e-14, 1, -3, 0, 2, 5);
  CHECK_VEC(poly_critical_points(V({1, -6, 9, 1}), 1e-9), 1e-12, 1, 3);
  CHECK_VEC(poly_critical_points(V({1, 0, -3, 0}), 1e-9), 1e-12, -1, 1);
  CHECK_VEC(poly_critical_points(V({1, 0, 1}), 1e-9), 1e-15, 0);   // x^2 + 1: p' = 2x
  CHECK_EMPTY(poly_critical_points(V({3, 1}), 1e-9));              // a line has none
}

static void roots_check(const Vec& p, const Vec& ere, const Vec& eim, double tol, int line) {
  auto [re, im] = polyroots(p);
  ++scrub_test::checks();
  bool ok = re.size() == ere.size() && im.size() == eim.size();
  if (ok)
    for (std::size_t i = 0; i < re.size(); ++i)
      if (!(std::fabs(re[i] - ere[i]) <= tol * (1 + std::fabs(ere[i])) && std::fabs(im[i] - eim[i]) <= tol * (1 + std::fabs(eim[i])))) ok = false;
  if (!ok) {
    ++scrub_test::failures();
    std::printf("  line %d: roots mismatch (%zu roots)\n", line, re.size());
    for (std::size_t i = 0; i < re.size(); ++i) std::printf("    got %.15g %+.15gi\n", re[i], im[i]);
  }
}
#define CHECK_ROOTS(p, ere, eim, tol) roots_check((p), (ere), (eim), (tol), __LINE__)

TEST(roots) {
  CHECK_VEC(poly_from_roots(V({-3, -1, 2, 4})), 1e-14, 1, -2, -13, 14, 24);
  CHECK_VEC(poly_from_roots(Vec{}), 0.0, 1);
  CHECK_VEC(poly_from_complex_roots(V({1, 1, -1}), V({2, -2, 0})), 1e-14, 1, -1, 3, 5);
  CHECK_VEC(poly_from_complex_roots(V({1, 1, -0.5, -0.5, 3}), V({2, -2, 0.5, -0.5, 0})), 1e-13, 1, -4, 6.5, -6.5, -9.5, -7.5);
  CHECK_VEC(poly_from_complex_roots(V({1, 2}), V({1, 0})), 0.0, NaN, NaN, NaN);   // not conjugate pairs
  CHECK_EMPTY(poly_from_complex_roots(V({1, 2}), V({1})));
  CHECK_VEC(poly_from_roots(V({1, 2, 3, 4, 5, 6, 7, 8})), 1e-10, 1, -36, 546, -4536, 22449, -67284, 118124, -109584, 40320);

  CHECK_ROOTS(V({2, -4}), V({2}), V({0}), 1e-15);
  CHECK_ROOTS(V({0, 0, 2, -4}), V({2}), V({0}), 1e-15);                 // leading zeros
  CHECK_ROOTS(V({1, -3, 2}), V({1, 2}), V({0, 0}), 1e-14);
  CHECK_ROOTS(V({1, 0, 4}), V({0, 0}), V({-2, 2}), 1e-14);
  CHECK_ROOTS(V({1, 2, 5}), V({-1, -1}), V({-2, 2}), 1e-14);
  CHECK_ROOTS(V({1, -3, 2, 0, 0}), V({0, 0, 1, 2}), V({0, 0, 0, 0}), 1e-14);   // zero roots split off exactly
  CHECK_ROOTS(V({1, -1, 0, 0}), V({0, 0, 1}), V({0, 0, 0}), 1e-14);
  {
    auto [re, im] = polyroots(V({1, -1e8, 1}));       // no cancellation in the small root
    CHECK_NEAR(re[0], 1e-8, 1e-12);
    CHECK_NEAR(re[1], 1e8, 1e-12);
  }
  CHECK_ROOTS(V({1, -6, 11, -6}), V({1, 2, 3}), V({0, 0, 0}), 1e-12);
  CHECK_ROOTS(V({1, -2, -13, 14, 24}), V({-3, -1, 2, 4}), V({0, 0, 0, 0}), 1e-12);
  CHECK_ROOTS(V({1, -1, 3, 5}), V({-1, 1, 1}), V({0, -2, 2}), 1e-12);
  CHECK_ROOTS(V({1, -4, 6.5, -6.5, -9.5, -7.5}), V({-0.5, -0.5, 1, 1, 3}), V({-0.5, 0.5, -2, 2, 0}), 1e-11);
  CHECK_ROOTS(V({1, -36, 546, -4536, 22449, -67284, 118124, -109584, 40320}), V({1, 2, 3, 4, 5, 6, 7, 8}), V({0, 0, 0, 0, 0, 0, 0, 0}), 1e-8);
  CHECK_ROOTS(V({1, -3.5, 0.5625, 22, -159.09375, 608, -1161.05859375, 1036.1328125, -294.53125}), V({-4, -0.25, -0.25, 0.5, 1.5, 1.5, 2, 2.5}), V({0, -3, 3, 0, -1, 1, 0, 0}), 1e-9);
  // x^2 + 1 has +-i; (x^2+1)(x-2)(x+3) mixes real and complex roots
  CHECK_ROOTS(polymul(V({1, 0, 1}), polymul(V({1, -2}), V({1, 3}))), V({-3, 0, 0, 2}), V({0, -1, 1, 0}), 1e-12);
  // multiple root: accuracy degrades to eps^(1/m) but stays close to the true root
  {
    auto [re, im] = polyroots(V({1, -3, 3, -1}));
    CHECK(re.size() == 3);
    for (std::size_t i = 0; i < re.size(); ++i) { CHECK(std::fabs(re[i] - 1.0) < 1e-4); CHECK(std::fabs(im[i]) < 1e-4); }
  }
  // degenerate input
  CHECK(std::get<0>(polyroots(V({5}))).empty());
  CHECK(std::get<0>(polyroots(V({0, 0}))).empty());
  CHECK(std::get<0>(polyroots(Vec{})).empty());
  CHECK(std::get<0>(polyroots(V({1, NaN, 2}))).empty());
  // property: roots reproduce the polynomial, conjugates exact
  Lcg g;
  for (int t = 0; t < 12; ++t) {
    int n = 3 + t % 7;
    Vec p;
    for (int i = 0; i <= n; ++i) p.push_back(g.next() * 2);
    if (std::fabs(p[0]) < 0.2) p[0] = 1.0;
    auto [re, im] = polyroots(p);
    CHECK(static_cast<int>(re.size()) == n);
    double worst = 0, scale = 0;
    for (double c : p) scale += std::fabs(c);
    for (std::size_t i = 0; i < re.size(); ++i) {
      auto v = polyval_complex(p, re[i], im[i]);
      double mag = 1.0, zr = std::hypot(re[i], im[i]);
      for (int k = 0; k < n; ++k) mag *= std::fmax(1.0, zr);
      worst = std::fmax(worst, std::hypot(std::get<0>(v), std::get<1>(v)) / (scale * mag));
    }
    CHECK(worst < 1e-12);
    // every upper-half-plane root has an exact conjugate partner
    int pos = 0, neg = 0;
    for (double v : im) { pos += v > 0; neg += v < 0; }
    CHECK(pos == neg);
  }
  // real roots only
  CHECK_VEC(polyroots_real(polymul(V({1, 0, 1}), polymul(V({1, -2}), V({1, 3}))), 1e-9), 1e-12, -3, 2);
  CHECK_VEC(polyroots_real(V({1, 0, 1}), 1e-9), 0.0);
  CHECK_VEC(polyroots_real(V({1, -3, 2}), 1e-9), 1e-14, 1, 2);
  CHECK_EMPTY(polyroots_real(V({1, -3, 2}), -1.0));
  CHECK_VEC(polyroots_real(poly_from_roots(V({-2.5, 0.5, 1.5, 7})), 1e-9), 1e-11, -2.5, 0.5, 1.5, 7);
}

TEST(gcd_deflate_squarefree) {
  Vec a = poly_from_roots(V({1, 2, 3})), b = poly_from_roots(V({2, 3, 5}));
  CHECK_VEC(polygcd(a, b, 1e-10), 1e-10, 1, -5, 6);
  CHECK_VEC(polygcd(V({1, 0, -1}), V({1, 1}), 1e-10), 1e-12, 1, 1);
  CHECK_VEC(polygcd(V({1, 0, 1}), V({1, -1}), 1e-10), 1e-12, 1);          // coprime
  CHECK_VEC(polygcd(V({2, 0, 0}), V({0, 0}), 1e-10), 1e-12, 1, 0, 0);     // gcd(p, 0) = monic p
  CHECK_VEC(polygcd(V({0}), V({0}), 1e-10), 0.0, 0);
  CHECK_EMPTY(polygcd(Vec{}, b, 1e-10));
  CHECK_EMPTY(polygcd(a, b, -1.0));
  CHECK_VEC(polylcm(a, b), 1e-9, 1, -11, 41, -61, 30);                    // (x-1)(x-2)(x-3)(x-5)
  CHECK_VEC(polylcm(V({1, 1}), V({1, -1})), 1e-12, 1, 0, -1);
  CHECK_VEC(polylcm(V({0}), V({1, 1})), 0.0, 0);
  CHECK_EMPTY(polylcm(Vec{}, V({1, 1})));
  Vec rep = polymul(V({3.0}), polymul(polymul(V({1, -1}), V({1, -1})), V({1, 2})));  // 3 (x-1)^2 (x+2)
  CHECK_VEC(poly_squarefree(rep, 1e-9), 1e-9, 3, 3, -6);                  // 3 (x-1)(x+2)
  CHECK_VEC(poly_squarefree(V({1, 0, -4}), 1e-9), 1e-12, 1, 0, -4);
  CHECK_VEC(poly_squarefree(V({5}), 1e-9), 0.0, 5);
  CHECK_EMPTY(poly_squarefree(Vec{}, 1e-9));
  CHECK_VEC(poly_deflate(V({1, -6, 11, -6}), 1.0), 1e-15, 1, -5, 6);
  CHECK_VEC(poly_deflate(V({5}), 2.0), 0.0, 0);
  CHECK_VEC(poly_deflate(V({1, 0, -4}), 2.0), 1e-15, 1, 2);
  CHECK_EMPTY(poly_deflate(Vec{}, 2.0));
}

TEST(resultant_discriminant) {
  Vec ra = V({1, -3, 2}), rb = V({2, 0, -5, 1});
  CHECK_NEAR(poly_resultant(ra, rb), -13.999999999999984, 1e-12);
  CHECK_NEAR(poly_resultant(V({1, 0, -1}), V({1, -2})), 3.0, 1e-13);
  CHECK_NEAR(poly_resultant(V({1, -1}), V({1, -2})), -1.0, 1e-13);
  CHECK_NEAR(poly_resultant(V({2, -1, 0.5, 3, -2}), V({1, 4, -1})), -907.74999999999932, 1e-11);
  CHECK_NEAR(poly_resultant(V({1, -1}), V({1, -1})), 0.0, 1e-15);        // common root
  CHECK_NEAR(poly_resultant(V({3}), V({1, 2, 3})), 9.0, 1e-13);           // a_0^deg(b)
  CHECK_NEAR(poly_resultant(V({0}), V({1, 2})), 0.0, 0.0);
  CHECK_NAN(poly_resultant(Vec{}, V({1, 2})));
  CHECK_NEAR(poly_resultant(V({2}), V({5})), 1.0, 0.0);
  CHECK_NEAR(poly_discriminant(V({1, -3, 2})), 1.0, 1e-14);
  CHECK_NEAR(poly_discriminant(V({2, 5, -1})), 25 + 8.0, 1e-13);          // b^2 - 4ac
  CHECK_NEAR(poly_discriminant(V({1, 0, -3, 1})), 81.0, 1e-12);           // -4p^3 - 27q^2
  CHECK_NEAR(poly_discriminant(V({1, 0, 0, -1})), -27.0, 1e-12);
  CHECK_NEAR(poly_discriminant(V({1, 0, 0, 0, -1})), -256.0, 1e-11);
  CHECK_NEAR(poly_discriminant(V({2, -3, -5, 1})), 1765.0000000000111, 1e-10);
  CHECK_NEAR(poly_discriminant(V({2, -3, 5, -7, 1.5, 4})), 34391750.312499888, 1e-9);
  CHECK_NEAR(poly_discriminant(V({1, -2, 1})), 0.0, 1e-14);               // double root
  CHECK_NEAR(poly_discriminant(V({3, 1})), 1.0, 0.0);
  CHECK_NAN(poly_discriminant(V({4})));
  CHECK_NAN(poly_discriminant(Vec{}));
}

TEST(root_counting_and_bounds) {
  Vec p = poly_from_roots(V({1, 2, 3}));
  CHECK(sturm_count(p, 0.0, 2.5) == 2);
  CHECK(sturm_count(p, 0.0, 2.0) == 2);      // interval is (lo, hi]
  CHECK(sturm_count(p, 1.0, 3.0) == 2);      // root at lo excluded, root at hi included
  CHECK(sturm_count(p, 3.5, 9.0) == 0);
  CHECK(sturm_count(p, -Inf, Inf) == 3);
  CHECK(sturm_count(p, 5.0, 4.0) == -1);
  CHECK(sturm_count(p, NaN, 4.0) == -1);
  CHECK(sturm_count(p, 2.0, 2.0) == 0);
  CHECK(sturm_count(V({1, 0, 1}), -Inf, Inf) == 0);
  CHECK(sturm_count(V({1, 0, -5, 0, 4}), -1.5, 1.5) == 2);                // roots +-1, +-2
  CHECK(sturm_count(polymul(polymul(V({1, -1}), V({1, -1})), V({1, -3})), -Inf, Inf) == 2);  // distinct roots only
  CHECK(sturm_count(V({7}), -1.0, 1.0) == 0);
  CHECK(sturm_count(V({0, 0}), -1.0, 1.0) == -1);
  CHECK(sturm_count(Vec{}, -1.0, 1.0) == -1);
  CHECK(count_real_roots(p) == 3);
  CHECK(count_real_roots(V({1, 0, 1})) == 0);
  CHECK(count_real_roots(V({1, 0, 0, 0, 0, -1})) == 1);                   // x^5 = 1
  CHECK(count_real_roots(poly_from_roots(V({-4, -2, 0, 1, 5, 9}))) == 6);
  CHECK(count_real_roots(V({1, 0, 0, 1})) == 1);
  CHECK(count_real_roots(V({1, -2, 1})) == 1);
  CHECK_NEAR(root_bound_cauchy(V({1, -6, 11, -6})), 12.0, 1e-15);
  CHECK_NEAR(root_bound_lagrange(V({1, -6, 11, -6})), 23.0, 1e-15);
  CHECK_NEAR(root_bound_fujiwara(V({1, -6, 11, -6})), 12.0, 1e-14);
  CHECK_NEAR(root_bound_lagrange(V({4, 1})), 1.0, 0.0);                   // floor of 1
  CHECK_NEAR(root_bound_cauchy(V({0, 2, -8})), 5.0, 1e-15);               // leading zero trimmed
  CHECK_NAN(root_bound_cauchy(V({3})));
  CHECK_NAN(root_bound_lagrange(Vec{}));
  CHECK_NAN(root_bound_fujiwara(V({0})));
  // all bounds really bound the roots
  Lcg g;
  for (int t = 0; t < 10; ++t) {
    Vec q;
    for (int i = 0; i < 6; ++i) q.push_back(g.next() * 3);
    if (std::fabs(q[0]) < 0.3) q[0] = 1.0;
    auto [re, im] = polyroots(q);
    double mx = 0;
    for (std::size_t i = 0; i < re.size(); ++i) mx = std::fmax(mx, std::hypot(re[i], im[i]));
    CHECK(mx <= root_bound_cauchy(q) * (1 + 1e-9));
    CHECK(mx <= root_bound_lagrange(q) * (1 + 1e-9));
    CHECK(mx <= root_bound_fujiwara(q) * (1 + 1e-9));
  }
  CHECK(descartes_sign_changes(V({1, -6, 11, -6}), true) == 3);
  CHECK(descartes_sign_changes(V({1, -6, 11, -6}), false) == 0);
  CHECK(descartes_sign_changes(V({1, 0, -1, 0, 3}), true) == 2);
  CHECK(descartes_sign_changes(V({1, 0, 0, 1}), false) == 1);
  CHECK(descartes_sign_changes(V({2}), true) == 0);
  CHECK(descartes_sign_changes(Vec{}, true) == -1);
  CHECK(descartes_sign_changes(V({1, NaN}), true) == -1);
  CHECK_VEC(vieta_symmetric_functions(V({1, -6, 11, -6})), 1e-15, 6, 11, 6);
  CHECK_VEC(vieta_symmetric_functions(V({2, 4, -6})), 1e-15, -2, -3);
  CHECK_EMPTY(vieta_symmetric_functions(V({5})));
  CHECK_EMPTY(vieta_symmetric_functions(Vec{}));
  CHECK_VEC(root_power_sums(V({1, -6, 11, -6}), 5), 1e-13, 6, 14, 36, 98, 276);
  CHECK_VEC(root_power_sums(V({1, 0, -2}), 4), 1e-13, 0, 4, 0, 8);
  CHECK_EMPTY(root_power_sums(V({1, 2}), -1));
  CHECK_EMPTY(root_power_sums(Vec{}, 3));
}

TEST(orthogonal_values) {
  std::int64_t ns[] = {0, 1, 2, 3, 5, 10};
  Vec xg = V({-1.3, -0.40000000000000002, 0, 0.69999999999999996, 2.2000000000000002});
  Vec t = V({1, 1, 1, 1, 1, -1.3, -0.40000000000000002, 0, 0.69999999999999996, 2.2000000000000002, 2.3800000000000003, -0.67999999999999994, -1, -0.020000000000000129, 8.6800000000000015, -4.8880000000000017, 0.94400000000000006, -0, -0.72800000000000009, 35.992000000000004, -21.96688000000001, -0.88383999999999996, 0, -0.67087999999999981, 622.62112000000013, 964.08763386880094, 0.56234629119999968, -1, -0.099840051200000501, 775313.11814010947}), u = V({1, 1, 1, 1, 1, -2.6000000000000001, -0.80000000000000004, 0, 1.3999999999999999, 4.4000000000000004, 5.7600000000000007, -0.35999999999999988, -1, 0.95999999999999974, 18.360000000000003, -12.376000000000003, 1.0880000000000001, -0, -0.056000000000000272, 76.384000000000015, -56.309760000000026, -0.67967999999999984, 0, -1.3977599999999999, 1321.6262400000003, 2472.8994814976022, 0.20145674239999967, -1, 0.8754584575999993, 1645743.8195403789}), lg = V({1, 1, 1, 1, 1, -1.3, -0.40000000000000002, 0, 0.69999999999999996, 2.2000000000000002, 2.0349999999999993, -0.26000000000000012, -0.50000000000000011, 0.23499999999999993, 6.7600000000000007, -3.5424999999999978, 0.44000000000000017, 0, -0.19250000000000006, 23.320000000000007, -12.453073749999987, -0.27064000000000027, 0, -0.36519874999999991, 316.80352000000022, 387.72404520857765, 0.096839064400000119, -0.24609375, 0.085805795531640444, 281928.89808578591});
  Vec hp = V({1, 1, 1, 1, 1, -2.6000000000000005, -0.80000000000000016, 0, 1.4000000000000001, 4.4000000000000012, 4.7600000000000007, -1.3599999999999999, -2, -0.039999999999999813, 17.360000000000007, -1.9760000000000022, 4.2880000000000011, -0, -5.6560000000000006, 58.784000000000042, 76.706240000000037, -38.087680000000006, 0, 34.498240000000003, 209.48224000000064, -66123.413033062418, 8467.690759782412, -30240, 38802.826035097605, 350419.82826741785}), he = V({1, 1, 1, 1, 1, -1.3, -0.40000000000000002, 0, 0.69999999999999996, 2.2000000000000002, 0.69000000000000017, -0.83999999999999997, -1, -0.51000000000000001, 3.8400000000000007, 1.7029999999999998, 1.1360000000000001, -0, -1.7569999999999999, 4.0480000000000018, -1.2429299999999985, -5.3702400000000008, 0, 7.2380700000000004, -21.943680000000001, 731.13169473489984, -267.08890634239998, -945, 685.4879570748999, -2475.4512920575989}), la = V({1, 1, 1, 1, 1, 2.2999999999999998, 1.3999999999999999, 1, 0.30000000000000004, -1.2000000000000002, 4.4450000000000003, 1.8799999999999999, 1, -0.15499999999999992, -0.97999999999999998, 7.801166666666667, 2.4506666666666668, 1, -0.42216666666666658, -0.11466666666666647, 20.237628583333333, 3.9120853333333336, 1, -0.57304641666666667, 0.90419733333333352, 130.31964869071513, 10.126738414871932, 1, -0.054655289956094477, -0.60216392295305843});
  std::size_t k = 0;
  for (std::int64_t n : ns)
    for (double x : xg) {
      CHECK_NEAR(chebyshev_t(n, x), t[k], 1e-12);
      CHECK_NEAR(chebyshev_u(n, x), u[k], 1e-12);
      CHECK_NEAR(legendre_poly(n, x), lg[k], 1e-12);
      CHECK_NEAR(hermite_phys(n, x), hp[k], 1e-12);
      CHECK_NEAR(hermite_prob(n, x), he[k], 1e-12);
      CHECK_NEAR(laguerre_poly(n, x), la[k], 1e-12);
      ++k;
    }
  Vec j1 = V({1, 1, 1, 1, 1, -1.0299999999999998, -0.040000000000000036, 0.39999999999999991, 1.1699999999999999, 2.8200000000000003, 1.5621999999999991, -0.43219999999999992, -0.4449999999999999, 0.82619999999999971, 9.0942000000000025, -2.7209069999999973, 0.31197599999999981, -0.26599999999999985, 0.21503299999999981, 31.846388000000015, 5.0380812899999894, 0.1039865400000002, 0.32958749999999981, -0.34897310999999998, 116.51950134000003, -9.6345372821399735, -0.32321589551999996, 0.21302700000000002, -0.61332840413999989, 437.63452218936015, 18.792585397753133, 0.15025082269679949, -0.27343226249999969, -0.49989044925479992, 1672.4204128990398}), j2 = V({1, 1, 1, 1, 1, -2.75, -0.5, 0.5, 2.25, 6, 6.1724999999999994, -0.51000000000000001, -0.75, 2.8724999999999996, 27.960000000000001, -13.10349999999999, 0.78799999999999981, -0.49999999999999989, 2.3664999999999994, 120.54400000000001, 27.292062499999972, -0.12699999999999975, 0.62499999999999989, 0.88706249999999887, 503.6880000000001, -56.45441906249993, -0.60459000000000007, 0.46874999999999989, -0.85045031250000125, 2074.5811200000007, 116.52254195312477, 0.56612499999999966, -0.54687500000000011, -1.9790799218750008, 8484.6294400000043}), g1 = V({1, 1, 1, 1, 1, -1.9500000000000002, -0.60000000000000009, 0, 1.0499999999999998, 3.3000000000000003, 3.6862499999999998, -0.33000000000000007, -0.75000000000000022, 0.53624999999999989, 11.955000000000002, -7.1605624999999993, 0.74199999999999988, 0, -0.18681250000000008, 45.468500000000006, 14.228402343749995, -0.26774999999999988, 0.65625000000000011, -0.71441015625000004, 177.09693750000002, -28.699647539062482, -0.46431, 0, -0.7820342578124998, 699.3435487500002, 58.467252969726516, 0.60140849999999979, -0.60156250000000011, -0.3943533193359372, 2786.5597711875012}), g2 = V({1, 1, 1, 1, 1, -6.5, -2, 0, 3.5, 11, 27.074999999999999, 0.30000000000000027, -2.5, 6.0749999999999984, 82.200000000000017, -92.592500000000001, 3.6399999999999997, 0, 5.7574999999999967, 520.52000000000021, 283.63693749999999, -4.5289999999999973, 4.375, 0.45193749999999394, 3005.2960000000021, -810.5448487499998, -1.1138400000000035, 0, -8.3894737500000058, 16357.461120000011, 2208.8153521874992, 7.9073399999999987, -6.5625, -15.359485312500002, 85458.092160000073});
  k = 0;
  for (std::int64_t n = 0; n <= 6; ++n)
    for (double x : xg) {
      CHECK_NEAR(jacobi_poly(n, 0.5, -0.3, x), j1[k], 1e-12);
      CHECK_NEAR(jacobi_poly(n, 2.0, 1.0, x), j2[k], 1e-12);
      CHECK_NEAR(gegenbauer_poly(n, 0.75, x), g1[k], 1e-12);
      CHECK_NEAR(gegenbauer_poly(n, 2.5, x), g2[k], 1e-12);
      ++k;
    }
  CHECK_NAN(chebyshev_t(-1, 0.5));
  CHECK_NAN(chebyshev_u(-2, 0.5));
  CHECK_NAN(legendre_poly(-1, 0.5));
  CHECK_NAN(hermite_phys(-1, 0.5));
  CHECK_NAN(hermite_prob(-1, 0.5));
  CHECK_NAN(laguerre_poly(-1, 0.5));
  CHECK_NAN(jacobi_poly(3, -1.0, 0.5, 0.2));      // alpha must exceed -1
  CHECK_NAN(jacobi_poly(-1, 0.5, 0.5, 0.2));
  CHECK_NAN(gegenbauer_poly(3, 0.0, 0.2));
  CHECK_NAN(gegenbauer_poly(3, -0.5, 0.2));
  CHECK_NAN(chebyshev_t(3, NaN));
  // identities: T_n(cos t) = cos(n t); P_n(1) = 1; Gegenbauer(1/2) = Legendre; Jacobi(0,0) = Legendre
  for (int n = 0; n < 12; ++n) {
    CHECK_NEAR(chebyshev_t(n, std::cos(0.7)), std::cos(n * 0.7), 1e-12);
    CHECK_NEAR(legendre_poly(n, 1.0), 1.0, 1e-13);
    CHECK_NEAR(gegenbauer_poly(n, 0.5, 0.3), legendre_poly(n, 0.3), 1e-12);
    CHECK_NEAR(jacobi_poly(n, 0.0, 0.0, 0.3), legendre_poly(n, 0.3), 1e-12);
    CHECK_NEAR(chebyshev_u(n, std::cos(0.9)) * std::sin(0.9), std::sin((n + 1) * 0.9), 1e-12);
  }
}

TEST(orthogonal_coefficients) {
  std::vector<Vec> t = {{1}, {1, 0}, {2, 0, -0.99999999999999978}, {4, 0, -2.9999999999999996, 0}, {8, 0, -8, -2.2204460492503131e-16, 1}, {16, -1.7763568394002505e-15, -19.999999999999993, -2.6645352591003757e-15, 5, 0}, {32, -3.5527136788005009e-15, -47.999999999999993, -3.5527136788005009e-15, 17.999999999999996, -2.2204460492503131e-16, -0.99999999999999978}, {64, 0, -112, 7.1054273576010019e-15, 56, -8.8817841970012523e-16, -7.0000000000000009, 0}}, u = {{1}, {2, 0}, {3.9999999999999996, 0, -0.99999999999999989}, {8, 0, -4.0000000000000009, 0}, {16, 0, -12, -4.4408920985006262e-16, 1.0000000000000002}, {32.000000000000007, 0, -32, 0, 6, 0}, {64, 7.1054273576010019e-15, -80.000000000000014, 0, 24.000000000000007, -2.2204460492503131e-16, -1.0000000000000007}, {128, 0, -192.00000000000009, 2.8421709430404007e-14, 80.000000000000014, -1.7763568394002505e-15, -8, 0}}, lg = {{1}, {1, 0}, {1.5, 0, -0.5}, {2.5, 0, -1.5000000000000002, 0}, {4.375, 4.8572257327350599e-16, -3.7500000000000009, 2.4286128663675299e-16, 0.37500000000000006}, {7.875, 0, -8.75, -4.3715031594615539e-16, 1.8750000000000002, 0}, {14.4375, 0, -19.6875, 1.6028844918025698e-15, 6.5625, 0, -0.31250000000000006}, {26.8125, 5.9535709695524019e-15, -43.3125, 2.976785484776201e-15, 19.6875, -1.1162945567910754e-15, -2.1874999999999991, 0}}, hp = {{1}, {2, 0}, {4, 0, -1.9999999999999996}, {8, 0, -11.999999999999998, 0}, {16, 0, -47.999999999999986, -8.8817841970012523e-16, 11.999999999999996}, {32, 0, -159.99999999999994, 7.1054273576010019e-15, 119.99999999999994, 0}, {64, 0, -479.99999999999989, 2.2737367544323206e-13, 719.99999999999943, 7.1054273576010019e-15, -119.99999999999993}, {128, 5.6843418860808015e-14, -1344, 2.2737367544323206e-13, 3359.9999999999986, -2.2737367544323206e-13, -1679.9999999999991, 0}}, he = {{1}, {1, 0}, {1, 0, -1}, {1, 0, -3.0000000000000004, 0}, {1, 0, -6.0000000000000009, 8.8817841970012523e-16, 3.0000000000000009}, {1, 0, -9.9999999999999982, 0, 14.999999999999995, 0}, {1, 0, -15, 1.7763568394002505e-15, 44.999999999999986, 6.2172489379008766e-15, -14.999999999999998}, {1, -4.4408920985006262e-16, -21, 3.5527136788005009e-15, 105.00000000000001, 2.4868995751603507e-14, -105.00000000000006, 0}}, la = {{1}, {-1, 1}, {0.5, -2, 1.0000000000000002}, {-0.16666666666666666, 1.4999999999999996, -2.9999999999999991, 0.99999999999999978}, {0.041666666666666664, -0.66666666666666663, 3, -3.9999999999999991, 0.99999999999999978}, {-0.0083333333333333332, 0.20833333333333334, -1.6666666666666667, 5, -4.9999999999999991, 1}, {0.0013888888888888889, -0.050000000000000003, 0.625, -3.3333333333333335, 7.4999999999999991, -6, 1.0000000000000004}, {-0.00019841269841269841, 0.0097222222222222224, -0.17499999999999999, 1.4583333333333333, -5.833333333333333, 10.500000000000002, -7.0000000000000018, 1}};
  for (std::int64_t n = 0; n <= 7; ++n) {
    std::size_t i = static_cast<std::size_t>(n);
    auto cmp = [&](const Vec& got, const Vec& want, int line) {
      ++scrub_test::checks();
      bool ok = got.size() == want.size();
      for (std::size_t j = 0; ok && j < got.size(); ++j) ok = std::fabs(got[j] - want[j]) <= 1e-12 * (1 + std::fabs(want[j]));
      if (!ok) { ++scrub_test::failures(); std::printf("  line %d: coefficient table mismatch for n=%lld\n", line, static_cast<long long>(n)); }
    };
    cmp(chebyshev_t_coeffs(n), t[i], __LINE__);
    cmp(chebyshev_u_coeffs(n), u[i], __LINE__);
    cmp(legendre_coeffs(n), lg[i], __LINE__);
    cmp(hermite_phys_coeffs(n), hp[i], __LINE__);
    cmp(hermite_prob_coeffs(n), he[i], __LINE__);
    cmp(laguerre_coeffs(n), la[i], __LINE__);
  }
  CHECK_VEC(legendre_coeffs(10), 1e-12, 180.42578125, 0, -427.32421874999994, 0, 351.9140625, 0, -117.30468749999999, 0, 13.535156249999998, 0, -0.24609375);
  CHECK_VEC(hermite_phys_coeffs(9), 1e-12, 512, 0, -9216, 0, 48384, 0, -80640, 0, 30240, 0);
  CHECK_EMPTY(chebyshev_t_coeffs(-1));
  CHECK_EMPTY(legendre_coeffs(5000));
  // coefficient table agrees with the recurrence value
  for (int n = 0; n < 9; ++n) {
    CHECK_NEAR(polyval(laguerre_coeffs(n), 0.8), laguerre_poly(n, 0.8), 1e-12);
    CHECK_NEAR(polyval(hermite_prob_coeffs(n), 1.3), hermite_prob(n, 1.3), 1e-12);
    CHECK_NEAR(polyval(chebyshev_u_coeffs(n), -0.4), chebyshev_u(n, -0.4), 1e-12);
  }
}

TEST(orthogonal_series) {
  Vec c = V({0.5, -1, 2, 0.25, 1.5}), xe = V({-0.90000000000000002, 0, 0.34999999999999998, 1.7});
  Vec ch = V({2.2392000000000003, 0, -1.3695499999999998, 79.043199999999985}), lgv = V({3.0237812500000016, 0.0625, -0.61503710937499978, 48.020031249999995}), hv = V({-18.551600000000001, 14.5, 5.355900000000001, 31.31639999999998}), hev = V({-0.29310000000000036, 3, 1.5632281250000004, -6.4485999999999999}), lav = V({17.584131250000002, 3.2499999999999996, 0.51346393229166676, -0.94195208333333325});
  for (std::size_t i = 0; i < xe.size(); ++i) {
    CHECK_NEAR(chebyshev_series_eval(c, xe[i]), ch[i], 1e-12);
    CHECK_NEAR(legendre_series_eval(c, xe[i]), lgv[i], 1e-12);
    CHECK_NEAR(hermite_series_eval(c, xe[i]), hv[i], 1e-12);
    CHECK_NEAR(hermite_prob_series_eval(c, xe[i]), hev[i], 1e-12);
    CHECK_NEAR(laguerre_series_eval(c, xe[i]), lav[i], 1e-12);
  }
  CHECK_NEAR(chebyshev_series_eval(V({4.5}), 0.3), 4.5, 0.0);
  CHECK_NAN(chebyshev_series_eval(Vec{}, 0.3));
  CHECK_NAN(legendre_series_eval(Vec{}, 0.3));
  CHECK_NAN(hermite_series_eval(Vec{}, 0.3));
  CHECK_NAN(hermite_prob_series_eval(Vec{}, 0.3));
  CHECK_NAN(laguerre_series_eval(Vec{}, 0.3));
  CHECK_NEAR(chebyshev_eval_domain(c, 3.3, 2.0, 6.0), -0.23030000000000017, 1e-12);
  CHECK_NAN(chebyshev_eval_domain(c, 3.3, 6.0, 2.0));
  // series equals the single basis function for a unit coefficient vector
  CHECK_NEAR(chebyshev_series_eval(V({0, 0, 0, 1}), 0.77), chebyshev_t(3, 0.77), 1e-14);
  CHECK_NEAR(laguerre_series_eval(V({0, 0, 0, 0, 1}), 0.77), laguerre_poly(4, 0.77), 1e-14);
}

TEST(basis_conversions) {
  Vec p = V({2, -1, 0, 3, 1}), c = V({0.5, -1, 2, 0.25, 1.5});
  CHECK_VEC(poly_to_chebyshev(p), 1e-12, 1.75, 2.25, 1, -0.25, 0.25);
  CHECK_VEC(poly_to_legendre(p), 1e-12, 1.3999999999999999, 2.3999999999999999, 1.1428571428571428, -0.40000000000000002, 0.45714285714285718);
  CHECK_VEC(poly_to_hermite(p), 1e-12, 2.5, 0.75, 1.5, -0.125, 0.125);
  CHECK_VEC(poly_to_hermite_prob(p), 1e-12, 7, 0, 12, -1, 2);
  CHECK_VEC(poly_to_laguerre(p), 1e-12, 46, -177, 270, -186, 48);
  CHECK_VEC(chebyshev_to_poly(c), 1e-12, 12, 1, -8, -1.75, 0);
  CHECK_VEC(legendre_to_poly(c), 1e-12, 6.5625, 0.625, -2.625, -1.375, 0.0625);
  CHECK_VEC(hermite_to_poly(c), 1e-12, 24, 2, -64, -5, 14.5);
  CHECK_VEC(hermite_prob_to_poly(c), 1e-12, 1.5, 0.25, -7, -1.75, 3);
  CHECK_VEC(laguerre_to_poly(c), 1e-12, 0.0625, -1.0416666666666665, 5.8750000000000009, -9.7500000000000018, 3.2499999999999996);
  // round trips
  CHECK_VEC(chebyshev_to_poly(poly_to_chebyshev(p)), 1e-11, 2, -1, 0, 3, 1);
  CHECK_VEC(legendre_to_poly(poly_to_legendre(p)), 1e-11, 2, -1, 0, 3, 1);
  CHECK_VEC(hermite_to_poly(poly_to_hermite(p)), 1e-11, 2, -1, 0, 3, 1);
  CHECK_VEC(hermite_prob_to_poly(poly_to_hermite_prob(p)), 1e-11, 2, -1, 0, 3, 1);
  CHECK_VEC(laguerre_to_poly(poly_to_laguerre(p)), 1e-11, 2, -1, 0, 3, 1);
  CHECK_VEC(poly_to_chebyshev(V({0, 0, 2})), 0.0, 2);
  CHECK_VEC(poly_to_chebyshev(V({1, 0, 0})), 1e-15, 0.5, 0, 0.5);  // x^2 = (T0 + T2) / 2
  CHECK_EMPTY(poly_to_chebyshev(Vec{}));
  CHECK_EMPTY(chebyshev_to_poly(Vec{}));
  CHECK(std::isnan(poly_to_laguerre(V({1, NaN}))[0]));
  // evaluations agree across representations
  for (double x : {-0.8, 0.3, 1.4}) {
    CHECK_NEAR(chebyshev_series_eval(poly_to_chebyshev(p), x), polyval(p, x), 1e-12);
    CHECK_NEAR(hermite_series_eval(poly_to_hermite(p), x), polyval(p, x), 1e-11);
  }
}

TEST(chebyshev_calculus) {
  Vec vals = V({2.6665494089554271, 2.2966915074215559, 1.7429345803053586, 1.2154207607856966, 0.82276034132703157, 0.57374499955402936, 0.43540893357622829, 0.3750164900907394});
  CHECK_VEC(chebyshev_coefficients(vals), 1e-12, 1.2660658777520084, 1.1303182079849701, 0.27149533953407518, 0.044336849848623877, 0.0054742404410546008, 0.00054292628693419775, 4.4976772364258011e-05, 3.187399690185444e-06);
  CHECK_EMPTY(chebyshev_coefficients(Vec{}));
  // interpolant reproduces exp at the nodes
  Vec cf = chebyshev_coefficients(vals);
  for (int k = 0; k < 8; ++k) {
    double xk = std::cos(3.14159265358979323846 * (k + 0.5) / 8);
    CHECK_NEAR(chebyshev_series_eval(cf, xk), vals[k], 1e-12);
  }
  Vec c6 = V({1, 2, 3, 4, 5, 6});
  CHECK_VEC(chebyshev_derivative(c6), 1e-13, 44, 52, 84, 40, 60);
  CHECK_VEC(chebyshev_derivative(V({3})), 0.0, 0);
  CHECK_VEC(chebyshev_derivative(V({1, 2})), 0.0, 2);
  CHECK_EMPTY(chebyshev_derivative(Vec{}));
  CHECK_VEC(chebyshev_integrate(c6, 1.5, 0.7), 1e-13, -99.174999999999997, -0.5, -0.5, -0.33333333333333337, -0.25, 0.5, 0.5);
  CHECK_VEC(chebyshev_integrate(c6, 0.0, 0.0), 1e-13, 0.25, -0.5, -0.5, -0.33333333333333337, -0.25, 0.5, 0.5);
  CHECK_EMPTY(chebyshev_integrate(Vec{}, 0.0, 0.0));
  // derivative of the integral is the original, and the integral has the requested value at lbnd
  Vec I = chebyshev_integrate(c6, -0.4, 2.0);
  CHECK_NEAR(chebyshev_series_eval(I, -0.4), 2.0, 1e-13);
  CHECK_VEC(chebyshev_derivative(I), 1e-13, 1, 2, 3, 4, 5, 6);
}

TEST(pade_taylor) {
  auto [pn, qn] = pade_approximant(V({1, 1, 0.5, 0.16666666666666666, 0.041666666666666664, 0.0083333333333333332, 0.0013888888888888889, 0.00019841269841269841}), 2, 2);
  CHECK_VEC(pn, 1e-12, 1.0 / 12, 0.5, 1);
  CHECK_VEC(qn, 1e-12, 1.0 / 12, -0.5, 1);
  auto [pn2, qn2] = pade_approximant(V({1, 1, 0.5, 0.16666666666666666, 0.041666666666666664, 0.0083333333333333332, 0.0013888888888888889, 0.00019841269841269841}), 4, 3);
  CHECK_VEC(pn2, 1e-10, 0.0011904761904761763, 0.019047619047618924, 0.14285714285714235, 0.57142857142857062, 1);
  CHECK_VEC(qn2, 1e-10, -0.0047619047619047988, 0.071428571428571744, -0.42857142857142938, 1);
  auto [pn3, qn3] = pade_approximant(V({0, 1, -0.5, 0.33333333333333331, -0.25, 0.20000000000000001, -0.16666666666666666}), 2, 3);
  CHECK_VEC(pn3, 1e-10, 0.6333333333333333, 1, 0);
  CHECK_VEC(qn3, 1e-10, -0.011111111111111072, 0.23333333333333331, 1.1333333333333333, 1);
  auto [pn4, qn4] = pade_approximant(V({1, 1, 1}), 2, 0);     // n = 0 gives the Taylor polynomial itself
  CHECK_VEC(pn4, 0.0, 1, 1, 1);
  CHECK_VEC(qn4, 0.0, 1);
  CHECK_EMPTY(std::get<0>(pade_approximant(V({1, 1, 1}), 2, 2)));   // not enough Taylor coefficients
  CHECK_EMPTY(std::get<0>(pade_approximant(V({1, 1, 1}), -1, 1)));
  auto [pn5, qn5] = pade_approximant(V({1, 0, 0, 0, 0}), 2, 2);     // singular system for the constant series? 1/1: Hankel is zero
  CHECK(pn5.size() == 3 && std::isnan(pn5[0]));
  // evaluating the approximant of exp near zero
  CHECK_NEAR(polyval(pn2, 0.3) / polyval(qn2, 0.3), std::exp(0.3), 1e-9);

  CHECK_VEC(taylor_series_coeffs("exp", 8), 1e-14, 1, 1, 0.5, 0.16666666666666666, 0.041666666666666664, 0.0083333333333333332, 0.0013888888888888889, 0.00019841269841269841);
  CHECK_VEC(taylor_series_coeffs("expm1", 4), 1e-15, 0, 1, 0.5, 1.0 / 6);
  CHECK_VEC(taylor_series_coeffs("sin", 8), 1e-15, 0, 1, 0, -1.0 / 6, 0, 1.0 / 120, 0, -1.0 / 5040);
  CHECK_VEC(taylor_series_coeffs("cos", 7), 1e-15, 1, 0, -0.5, 0, 1.0 / 24, 0, -1.0 / 720);
  CHECK_VEC(taylor_series_coeffs("sinh", 6), 1e-15, 0, 1, 0, 1.0 / 6, 0, 1.0 / 120);
  CHECK_VEC(taylor_series_coeffs("cosh", 5), 1e-15, 1, 0, 0.5, 0, 1.0 / 24);
  CHECK_VEC(taylor_series_coeffs("tan", 10), 1e-14, 0, 1, 0, 0.33333333333333331, 0, 0.13333333333333333, 0, 0.053968253968253971, 0, 0.021869488536155203);
  CHECK_VEC(taylor_series_coeffs("tanh", 10), 1e-14, 0, 1, 0, -0.33333333333333331, 0, 0.13333333333333333, 0, -0.053968253968253971, 0, 0.021869488536155203);
  CHECK_VEC(taylor_series_coeffs("atan", 8), 1e-15, 0, 1, 0, -0.33333333333333331, 0, 0.20000000000000001, 0, -0.14285714285714285);
  CHECK_VEC(taylor_series_coeffs("atanh", 6), 1e-15, 0, 1, 0, 1.0 / 3, 0, 1.0 / 5);
  CHECK_VEC(taylor_series_coeffs("asin", 9), 1e-14, 0, 1, 0, 0.16666666666666666, 0, 0.074999999999999997, 0, 0.044642857142857144, 0);
  CHECK_VEC(taylor_series_coeffs("log1p", 5), 1e-15, 0, 1, -0.5, 1.0 / 3, -0.25);
  CHECK_VEC(taylor_series_coeffs("geometric", 4), 0.0, 1, 1, 1, 1);
  CHECK_VEC(taylor_series_coeffs("sqrt1p", 7), 1e-14, 1, 0.5, -0.125, 0.0625, -0.0390625, 0.02734375, -0.0205078125);
  CHECK_EMPTY(taylor_series_coeffs("nope", 5));
  CHECK_EMPTY(taylor_series_coeffs("exp", -1));
  CHECK_EMPTY(taylor_series_coeffs("exp", 0));
  // the truncated series evaluates the function
  Vec s = taylor_series_coeffs("exp", 14);
  double acc = 0;
  for (std::size_t k = s.size(); k-- > 0;) acc = acc * 0.5 + s[k];
  CHECK_NEAR(acc, std::exp(0.5), 1e-14);
}

TEST(basis_helpers) {
  Matrix L = lagrange_basis_polys(V({0, 1, 2}));
  CHECK(L.rows == 3 && L.cols == 3);
  CHECK_VEC(L.a, 1e-15, 0.5, -1.5, 1, -1, 2, 0, 0.5, -0.5, 0);
  Matrix L2 = lagrange_basis_polys(V({-1, 0.5, 2, 3.5}));
  for (int i = 0; i < 4; ++i) {   // L_i(x_j) = delta_ij
    Vec row = row_of(L2, i);
    Vec nodes = V({-1, 0.5, 2, 3.5});
    for (int j = 0; j < 4; ++j) CHECK_NEAR(polyval(row, nodes[j]), i == j ? 1.0 : 0.0, 1e-13) ;
  }
  CHECK(lagrange_basis_polys(Vec{}).empty());
  CHECK(std::isnan(lagrange_basis_polys(V({1, 1}))(0, 0)));
  CHECK_VEC(newton_form_to_poly(V({0, 1, 2}), V({1, 2, 3})), 1e-15, 3, -1, 1);
  CHECK_VEC(newton_form_to_poly(V({5}), V({4})), 0.0, 4);
  CHECK_EMPTY(newton_form_to_poly(V({0}), V({1, 2, 3})));
  CHECK_EMPTY(newton_form_to_poly(V({0}), Vec{}));
  CHECK_NEAR(bernstein_basis(4, 2, 0.3), 0.2646, 1e-14);
  CHECK(bernstein_basis(3, 5, 0.3) == 0.0);
  CHECK_NAN(bernstein_basis(-1, 0, 0.3));
  double sum = 0;
  for (int i = 0; i <= 6; ++i) sum += bernstein_basis(6, i, 0.41);
  CHECK_NEAR(sum, 1.0, 1e-14);                                // partition of unity
  Vec bc = V({1, 3, -2, 4, 0.5});
  CHECK_NEAR(bezier_eval(bc, 0.37), 1.1356640150000001, 1e-13);
  CHECK_NEAR(bezier_eval(bc, 0.0), 1.0, 0.0);
  CHECK_NEAR(bezier_eval(bc, 1.0), 0.5, 0.0);
  CHECK_NAN(bezier_eval(Vec{}, 0.5));
  CHECK_VEC(bernstein_to_poly(bc), 1e-10, -38.50000000000027, 72.000000000000512, -42.000000000000327, 8.0000000000000888, 0.99999999999998623);
  CHECK_VEC(poly_to_bernstein(bernstein_to_poly(bc)), 1e-12, 1, 3, -2, 4, 0.5);
  CHECK_VEC(poly_to_bernstein(V({1, 0, 0})), 1e-15, 0, 0, 1);  // t^2 has Bernstein values (0, 0, 1)
  CHECK_VEC(poly_to_bernstein(V({1, 0})), 1e-15, 0, 1);
  CHECK_EMPTY(bernstein_to_poly(Vec{}));
  CHECK_EMPTY(poly_to_bernstein(Vec{}));
}
