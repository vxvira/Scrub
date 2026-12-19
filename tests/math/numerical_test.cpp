// Tests for numerical_roots / numerical_integrate / numerical_diff / numerical_series (catalog: stdlib/math/numerical.toml).
// Reference values come from numpy 2.4 / scipy 1.17 / python math and Fraction; identities are exact.
#include <scrub/math/numerical_diff.hpp>
#include <scrub/math/numerical_integrate.hpp>
#include <scrub/math/numerical_roots.hpp>
#include <scrub/math/numerical_series.hpp>

#include <initializer_list>
#include <utility>

#include "check.hpp"

using namespace scrub;
using namespace scrub::math;

static const double PI = 3.14159265358979323846;

// element-wise comparison with a mixed relative/absolute tolerance
static bool near_vec(const Vec& a, std::initializer_list<double> e, double tol) {
  if (a.size() != e.size()) {
    std::printf("  size mismatch: got %zu expected %zu\n", a.size(), e.size());
    return false;
  }
  std::size_t i = 0;
  for (double x : e) {
    double d = std::fabs(a[i] - x);
    bool ok = (std::isnan(a[i]) && std::isnan(x)) || d <= tol * std::fmax(1.0, std::fabs(x));
    if (!ok) {
      std::printf("  element %zu: got %.17g expected %.17g\n", i, a[i], x);
      return false;
    }
    ++i;
  }
  return true;
}
#define CHECK_VEC(actual, tol, ...) CHECK(near_vec((actual), {__VA_ARGS__}, (tol)))

using Root = std::pair<double, double>;
static bool roots_match(const std::tuple<Vec, Vec>& r, std::vector<Root> expected, double tol) {
  const auto& re = std::get<0>(r);
  const auto& im = std::get<1>(r);
  if (re.size() != expected.size() || im.size() != expected.size()) {
    std::printf("  root count: got %zu expected %zu\n", re.size(), expected.size());
    return false;
  }
  std::vector<bool> used(re.size(), false);
  for (auto& e : expected) {
    bool found = false;
    for (std::size_t i = 0; i < re.size() && !found; ++i) {
      if (used[i]) continue;
      if (std::fabs(re[i] - e.first) <= tol * std::fmax(1.0, std::fabs(e.first)) &&
          std::fabs(im[i] - e.second) <= tol * std::fmax(1.0, std::fabs(e.second))) {
        used[i] = found = true;
      }
    }
    if (!found) {
      std::printf("  root (%.15g, %.15g) not found\n", e.first, e.second);
      return false;
    }
  }
  return true;
}

// ----------------------------------------------------------------------------- root finding templates

static double cubic_f(double x) { return x * x * x - 2 * x - 5; }
static double cubic_df(double x) { return 3 * x * x - 2; }
static double cubic_d2f(double x) { return 6 * x; }
static const double CUBIC_ROOT = 2.094551481542327;  // scipy.optimize.brentq

TEST(root_templates_bracketing) {
  CHECK_NEAR(bisection(cubic_f, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(regula_falsi_root(cubic_f, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(ridder_root(cubic_f, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(brent_root(cubic_f, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(brent_root([](double x) { return std::cos(x) - x; }, 0, 1), 0.7390851332151607, 1e-12);
  CHECK_NEAR(brent_root([](double x) { return std::exp(x) - 10; }, 0, 5), std::log(10.0), 1e-12);
  // steep and flat functions
  CHECK_NEAR(brent_root([](double x) { return std::pow(x, 9); }, -1, 1.5, 1e-15), 0.0, 1.0);
  CHECK_ABS(brent_root([](double x) { return x * x * x - 1e-9; }, 0, 1, 1e-15), 1e-3, 1e-9);
  // exact zero at an endpoint
  CHECK(bisection([](double x) { return x - 1; }, 1, 2) == 1.0);
  CHECK(brent_root([](double x) { return x - 2; }, 1, 2) == 2.0);
  // invalid brackets, non-finite input, iteration cap
  CHECK_NAN(bisection(cubic_f, 3, 4));
  CHECK_NAN(brent_root(cubic_f, 3, 4));
  CHECK_NAN(ridder_root(cubic_f, 3, 4));
  CHECK_NAN(regula_falsi_root(cubic_f, 3, 4));
  CHECK_NAN(brent_root(cubic_f, NaN, 3));
  CHECK_NAN(bisection(cubic_f, 2, 3, 1e-300, 5));
}

TEST(root_templates_open) {
  CHECK_NEAR(newton_root(cubic_f, cubic_df, 2.0, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(newton_bracketed(cubic_f, cubic_df, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(secant_root(cubic_f, 2, 3, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(halley_root(cubic_f, cubic_df, cubic_d2f, 2.0, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(steffensen_root(cubic_f, 2.0, 1e-14), CUBIC_ROOT, 1e-12);
  CHECK_NEAR(fixed_point_iteration([](double x) { return std::cos(x); }, 1.0, 1e-14), 0.7390851332151607, 1e-12);
  CHECK_NEAR(newton_root([](double x) { return x * x - 2; }, [](double x) { return 2 * x; }, 1.0), std::sqrt(2.0), 1e-14);
  // zero derivative, divergence
  CHECK_NAN(newton_root([](double x) { return x * x + 1; }, [](double x) { return 2 * x; }, 0.0));
  CHECK_NAN(fixed_point_iteration([](double x) { return 2 * x; }, 1.0, 1e-12, 100));
  CHECK_NAN(secant_root([](double) { return 1.0; }, 0, 1));
  CHECK_NAN(newton_root(cubic_f, cubic_df, NaN));
  CHECK_NAN(newton_bracketed(cubic_f, cubic_df, 3, 4));
}

TEST(root_scanning) {
  Vec r = find_roots_in_interval([](double x) { return std::sin(x); }, 0.0, 10.0, 400, 1e-13);
  CHECK(r.size() == 4);
  if (r.size() == 4) {
    CHECK_ABS(r[0], 0.0, 1e-12);
    CHECK_NEAR(r[1], PI, 1e-12);
    CHECK_NEAR(r[2], 2 * PI, 1e-12);
    CHECK_NEAR(r[3], 3 * PI, 1e-12);
  }
  auto sq = [](double x) { return x * x - 2; };
  auto br = bracket_roots(sq, 0.0, 4.0, 8);
  CHECK(br.size() == 1);
  if (br.size() == 1) CHECK(br[0].first <= std::sqrt(2.0) && br[0].second >= std::sqrt(2.0));
  CHECK(find_roots_in_interval(sq, 2.0, 4.0).empty());
  CHECK(find_roots_in_interval(sq, 4.0, 0.0).empty());
  auto bk = find_bracket([](double x) { return x - 10; }, 0.0, 1.0);
  CHECK(bk.first <= 10 && bk.second >= 10);
  auto nb = find_bracket([](double x) { return x * x + 1; }, 0.0, 1.0, 10);
  CHECK_NAN(nb.first);
}

// ----------------------------------------------------------------------------- catalogued root helpers

TEST(root_steps) {
  CHECK_NEAR(newton_step(2, -1, 10), 2.1, 1e-15);
  CHECK_NEAR(halley_step(2, -1, 10, 12), 2.0943396226415096, 1e-14);
  CHECK_NEAR(secant_step(2, 3, -1, 16), 3 - 16.0 / 17.0, 1e-15);
  CHECK_NEAR(ridder_step(2, 3, cubic_f(2), cubic_f(3), cubic_f(2.5)), 2.0925223377156223, 1e-14);
  CHECK_NEAR(inverse_quadratic_step(2, 2.5, 3, cubic_f(2), cubic_f(2.5), cubic_f(3)), 2.084497813674231, 1e-14);
  CHECK_NAN(ridder_step(0, 1, 1, 1, 0));
  CHECK(bisection_step_count(0, 1, 1e-6) == 20);
  CHECK(bisection_step_count(2, 3, 1e-12) == 40);
  CHECK(bisection_step_count(1, 1, 1e-3) == 0);
  CHECK(bisection_step_count(0, 1, 0) == -1);
  CHECK_NEAR(newton_sqrt(2, 6), 1.4142135623730951, 1e-15);
  CHECK_NEAR(newton_sqrt(2, 1), 1.5, 1e-15);
  CHECK_NEAR(newton_sqrt(0.25, 10), 0.5, 1e-15);
  CHECK(newton_sqrt(0, 5) == 0.0);
  CHECK_NAN(newton_sqrt(-1, 5));
  CHECK_NEAR(kepler_solve(1.0, 0.5), 1.4987011335178484, 1e-14);
  CHECK_NEAR(kepler_solve(-2.5, 0.9), -2.8008058643031317, 1e-13);
  CHECK_NEAR(kepler_solve(7.0, 0.3), 7.246290562569086, 1e-14);
  CHECK_NEAR(kepler_solve(0.7, 0.0), 0.7, 1e-15);
  CHECK_NAN(kepler_solve(1.0, 1.0));
  CHECK_NAN(kepler_solve(1.0, -0.1));
  CHECK_NAN(kepler_solve(NaN, 0.5));
}

TEST(sampled_zero_crossings) {
  Vec x{0, 1, 2, 3, 4}, y{-1, 1, 2, -1, -3};
  CHECK_VEC(zero_crossings(x, y), 1e-15, 0.5, 2.0 + 2.0 / 3.0);
  CHECK_NEAR(first_zero_crossing(x, y), 0.5, 1e-15);
  CHECK_VEC(zero_crossings(Vec{0, 1, 2, 3}, Vec{1, 0, 1, -1}), 1e-15, 1.0, 2.5);  // touching zero counts once
  CHECK_VEC(zero_crossings(Vec{0, 1, 2}, Vec{0, 1, 2}), 1e-15, 0.0);
  CHECK(zero_crossings(Vec{0, 1}, Vec{1, 2}).empty());
  CHECK_NAN(first_zero_crossing(Vec{0, 1}, Vec{1, 2}));
  CHECK(zero_crossings(Vec{0, 1}, Vec{1, 2, 3}).empty());
  CHECK_VEC(zero_crossings(Vec{0, 1, 2, 3}, Vec{1, NaN, -1, 1}), 1e-15, 2.5);  // NaN segments skipped
  CHECK_VEC(zero_crossing_positions(Vec{3, 1, -1, -3, 1}), 1e-15, 1.5, 3.75);
  CHECK(zero_crossing_positions(Vec{}).empty());
  CHECK(sign_changes(Vec{1, -2, 0, 3, -1, NaN, 2}) == 4);
  CHECK(sign_changes(Vec{1, 2, 3}) == 0);
  CHECK(sign_changes(Vec{}) == 0);
  CHECK(sign_changes(Vec{0, 0}) == 0);
}

TEST(closed_form_quadratic) {
  CHECK(roots_match(quadratic_roots_complex(1, -3, 2), {{1, 0}, {2, 0}}, 1e-14));
  CHECK(roots_match(quadratic_roots_complex(1, 2, 5), {{-1, -2}, {-1, 2}}, 1e-14));
  CHECK(roots_match(quadratic_roots_complex(2, 3, -1), {{-1.7807764064044151, 0}, {0.28077640640441515, 0}}, 1e-14));
  // no cancellation for a tiny root: numpy.roots gives 1.0000000000000002e-08
  auto big = quadratic_roots_complex(1, -1e8, 1);
  CHECK_NEAR(std::get<0>(big)[0], 1e-8, 1e-15);
  CHECK_NEAR(std::get<0>(big)[1], 1e8 - 1e-8, 1e-15);
  CHECK(roots_match(quadratic_roots_complex(1, 0, 0), {{0, 0}, {0, 0}}, 1e-15));
  CHECK(roots_match(quadratic_roots_complex(0, 2, -4), {{2, 0}}, 1e-15));  // degree drops
  CHECK(std::get<0>(quadratic_roots_complex(0, 0, 3)).empty());
  CHECK(std::get<0>(quadratic_roots_complex(NaN, 1, 1)).empty());
  // sorted by real part then imaginary part
  auto q = quadratic_roots_complex(1, 2, 5);
  CHECK(std::get<1>(q)[0] < std::get<1>(q)[1]);
}

TEST(closed_form_cubic) {
  CHECK(roots_match(cubic_roots(1, -6, 11, -6), {{1, 0}, {2, 0}, {3, 0}}, 1e-13));
  CHECK(roots_match(cubic_roots(1, 0, 0, -1), {{1, 0}, {-0.5, -0.8660254037844386}, {-0.5, 0.8660254037844386}}, 1e-14));
  CHECK(roots_match(cubic_roots(2, -4, -22, 24), {{-3, 0}, {1, 0}, {4, 0}}, 1e-13));
  CHECK(roots_match(cubic_roots(1, 0, 1, 0), {{0, 0}, {0, -1}, {0, 1}}, 1e-14));
  CHECK(roots_match(cubic_roots(1, -2, 3, -4), {{1.6506291914393885, 0}, {0.17468540428030543, -1.5468688872313967}, {0.17468540428030543, 1.5468688872313967}}, 1e-13));
  CHECK(roots_match(cubic_roots(3, 1, -4, 2), {{-1.5093512804687712, 0}, {0.5880089735677178, -0.3097358681742053}, {0.5880089735677178, 0.3097358681742053}}, 1e-13));
  CHECK(roots_match(cubic_roots(1, -5, 8, -4), {{1, 0}, {2, 0}, {2, 0}}, 1e-6));  // double root: ~sqrt(eps)
  CHECK(roots_match(cubic_roots(1, 0, 0, 0), {{0, 0}, {0, 0}, {0, 0}}, 1e-14));
  CHECK(roots_match(cubic_roots(1, -3, 3, -1), {{1, 0}, {1, 0}, {1, 0}}, 1e-4));  // triple root
  CHECK(roots_match(cubic_roots(0, 1, -3, 2), {{1, 0}, {2, 0}}, 1e-14));          // degree drops to quadratic
  CHECK(std::get<0>(cubic_roots(1, NaN, 0, 1)).empty());
  CHECK_NEAR(cubic_discriminant(1, -6, 11, -6), 4, 1e-13);
  CHECK_NEAR(cubic_discriminant(2, -12, 22, -12), 64, 1e-12);  // 2(x-1)(x-2)(x-3): a^4 * 4
  CHECK_NEAR(cubic_discriminant(1, 0, 0, -1), -27, 1e-14);
}

TEST(closed_form_quartic) {
  CHECK(roots_match(quartic_roots(1, -10, 35, -50, 24), {{1, 0}, {2, 0}, {3, 0}, {4, 0}}, 1e-12));
  CHECK(roots_match(quartic_roots(1, 0, 0, 0, -1), {{-1, 0}, {1, 0}, {0, -1}, {0, 1}}, 1e-14));
  CHECK(roots_match(quartic_roots(1, 0, -5, 0, 4), {{-2, 0}, {-1, 0}, {1, 0}, {2, 0}}, 1e-14));
  CHECK(roots_match(quartic_roots(1, 2, 3, 4, 5),
                    {{-1.287815479557648, -0.8578967583284908}, {-1.287815479557648, 0.8578967583284908},
                     {0.28781547955764797, -1.4160930801719085}, {0.28781547955764797, 1.4160930801719085}},
                    1e-13));
  CHECK(roots_match(quartic_roots(3, -2, 0, 1, -7),
                    {{-1.144452724055202, 0}, {1.3798069654610137, 0}, {0.21565621263042958, -1.1962880211679487}, {0.21565621263042958, 1.1962880211679487}},
                    1e-13));
  CHECK(roots_match(quartic_roots(2, -1, 3, -5, 1),
                    {{-0.3652894045155135, -1.4265411464932876}, {-0.3652894045155135, 1.4265411464932876}, {0.23057880903102645, 0}, {1.0, 0}},
                    1e-13));
  CHECK(roots_match(quartic_roots(1, 0, 0, 0, 0), {{0, 0}, {0, 0}, {0, 0}, {0, 0}}, 1e-14));
  CHECK(roots_match(quartic_roots(1, 0, 4, 0, 0), {{0, 0}, {0, 0}, {0, -2}, {0, 2}}, 1e-7));  // y^2 (y^2 + 4)
  CHECK(roots_match(quartic_roots(0, 1, -6, 11, -6), {{1, 0}, {2, 0}, {3, 0}}, 1e-13));       // degree drops
  CHECK(roots_match(quartic_roots(1, -4, 6, -4, 1), {{1, 0}, {1, 0}, {1, 0}, {1, 0}}, 1e-3));  // quadruple root
  CHECK(std::get<0>(quartic_roots(1, 2, 3, 4, Inf)).empty());
  CHECK_NEAR(quartic_discriminant(1, -10, 35, -50, 24), 144, 1e-12);
  CHECK_NEAR(quartic_discriminant(2, -20, 70, -100, 48), 9216, 1e-11);  // a^6 * 144
  CHECK_NEAR(quartic_discriminant(1, 0, 0, 0, -1), -256, 1e-14);
  CHECK_NEAR(quartic_discriminant(1, 0, 0, 0, 0), 0, 1e-300);
}

TEST(cramer_rule) {
  CHECK_VEC(cramer_2x2(2, 1, 1, 3, 5, 10), 1e-14, 1, 3);
  CHECK_VEC(cramer_3x3(2, 1, -1, -3, -1, 2, -2, 1, 2, 8, -11, -3), 1e-13, 2, 3, -1);
  CHECK_VEC(cramer_2x2(1, 2, 2, 4, 1, 1), 1e-14, NaN, NaN);
  CHECK_VEC(cramer_3x3(1, 2, 3, 4, 5, 6, 7, 8, 9, 1, 2, 3), 1e-14, NaN, NaN, NaN);
}

// ----------------------------------------------------------------------------- integration: rules

TEST(quadrature_nodes_weights) {
  CHECK_VEC(gauss_legendre_nodes(3), 1e-15, -0.7745966692414834, 0.0, 0.7745966692414834);
  CHECK_VEC(gauss_legendre_weights(3), 1e-15, 0.5555555555555557, 0.8888888888888888, 0.5555555555555557);
  CHECK_VEC(gauss_legendre_nodes(5), 1e-15, -0.906179845938664, -0.5384693101056831, 0.0, 0.5384693101056831, 0.906179845938664);
  CHECK_VEC(gauss_legendre_weights(5), 1e-15, 0.23692688505618928, 0.4786286704993663, 0.5688888888888887, 0.4786286704993663, 0.23692688505618928);
  Vec x64 = gauss_legendre_nodes(64), w64 = gauss_legendre_weights(64);
  CHECK(x64.size() == 64 && w64.size() == 64);
  CHECK_NEAR(x64[0], -0.9993050417357722, 1e-14);
  CHECK_NEAR(x64[10], -0.8659993981540928, 1e-14);
  CHECK_NEAR(x64[63], 0.9993050417357722, 1e-14);
  CHECK_NEAR(w64[0], 0.0017832807216964329, 1e-12);  // tabulated value (numpy's leggauss is less accurate here)
  CHECK_NEAR(w64[10], 0.0243527025687112, 1e-12);
  CHECK_NEAR(sum_exact(w64), 2.0, 1e-14);
  CHECK(gauss_legendre_nodes(1).size() == 1 && gauss_legendre_nodes(1)[0] == 0.0);
  CHECK_NEAR(gauss_legendre_weights(1)[0], 2.0, 1e-15);
  CHECK(gauss_legendre_nodes(0).empty());
  CHECK(gauss_legendre_nodes(5000).empty());

  CHECK_VEC(gauss_hermite_nodes(5), 1e-14, -2.0201828704560856, -0.9585724646138185, 0.0, 0.9585724646138185, 2.0201828704560856);
  CHECK_VEC(gauss_hermite_weights(5), 1e-14, 0.019953242059045917, 0.3936193231522411, 0.9453087204829418, 0.3936193231522411, 0.019953242059045917);
  Vec xh = gauss_hermite_nodes(40), wh = gauss_hermite_weights(40);
  CHECK(xh.size() == 40);
  CHECK_NEAR(xh[0], -8.09876113925085, 1e-13);
  CHECK_NEAR(xh[1], -7.411582531485469, 1e-13);
  CHECK_NEAR(xh[20], 0.17453721459758237, 1e-12);
  CHECK_NEAR(wh[0], 2.591043713847034e-29, 1e-10);
  CHECK_NEAR(wh[1], 8.544056963775431e-25, 1e-10);
  CHECK_NEAR(wh[20], 0.338643277425589, 1e-12);
  CHECK_NEAR(sum_exact(wh), std::sqrt(PI), 1e-13);

  CHECK_VEC(gauss_laguerre_nodes(5), 1e-13, 0.26356031971814087, 1.4134030591065168, 3.596425771040722, 7.085810005858837, 12.640800844275782);
  Vec wl5 = gauss_laguerre_weights(5);
  CHECK_NEAR(wl5[0], 0.5217556105828085, 1e-13);
  CHECK_NEAR(wl5[1], 0.398666811083176, 1e-13);
  CHECK_NEAR(wl5[2], 0.07594244968170769, 1e-13);
  CHECK_NEAR(wl5[3], 0.0036117586799220545, 1e-12);
  CHECK_NEAR(wl5[4], 2.3369972385776248e-05, 1e-11);
  Vec xl = gauss_laguerre_nodes(40), wl = gauss_laguerre_weights(40);
  CHECK_NEAR(xl[0], 0.0357003943088885, 1e-12);
  CHECK_NEAR(xl[20], 27.847480009168862, 1e-12);
  CHECK_NEAR(xl[39], 142.28004446916, 1e-12);
  CHECK_NEAR(wl[0], 0.0884121061904286, 1e-12);
  CHECK_NEAR(wl[20], 2.3053815449165996e-12, 1e-9);
  CHECK_NEAR(wl[39], 2.7003609402167674e-61, 1e-8);
  CHECK(gauss_hermite_nodes(101).empty() && gauss_laguerre_nodes(0).empty());

  // Gauss-Lobatto: n = 4 -> nodes +-1, +-1/sqrt(5); weights 1/6, 5/6
  CHECK_VEC(gauss_lobatto_nodes(4), 1e-15, -1.0, -std::sqrt(0.2), std::sqrt(0.2), 1.0);
  CHECK_VEC(gauss_lobatto_weights(4), 1e-15, 1.0 / 6, 5.0 / 6, 5.0 / 6, 1.0 / 6);
  CHECK_VEC(gauss_lobatto_nodes(3), 1e-15, -1.0, 0.0, 1.0);
  CHECK_VEC(gauss_lobatto_weights(3), 1e-15, 1.0 / 3, 4.0 / 3, 1.0 / 3);
  CHECK_VEC(gauss_lobatto_nodes(2), 1e-15, -1.0, 1.0);
  CHECK_NEAR(sum_exact(gauss_lobatto_weights(12)), 2.0, 1e-14);
  CHECK(gauss_lobatto_nodes(1).empty());

  // Clenshaw-Curtis: n = 2 is Simpson, n = 4 weights known
  CHECK_VEC(clenshaw_curtis_nodes(2), 1e-15, -1.0, 0.0, 1.0);
  CHECK_VEC(clenshaw_curtis_weights(2), 1e-15, 1.0 / 3, 4.0 / 3, 1.0 / 3);
  CHECK_VEC(clenshaw_curtis_weights(4), 1e-14, 1.0 / 15, 8.0 / 15, 12.0 / 15, 8.0 / 15, 1.0 / 15);
  CHECK_VEC(clenshaw_curtis_weights(1), 1e-15, 1.0, 1.0);
  CHECK_NEAR(sum_exact(clenshaw_curtis_weights(33)), 2.0, 1e-14);
  CHECK(clenshaw_curtis_nodes(0).empty());

  // Newton-Cotes (scipy.integrate.newton_cotes, normalised to sum n)
  CHECK_VEC(newton_cotes_weights(1), 1e-15, 0.5, 0.5);
  CHECK_VEC(newton_cotes_weights(2), 1e-15, 1.0 / 3, 4.0 / 3, 1.0 / 3);
  CHECK_VEC(newton_cotes_weights(3), 1e-15, 0.375, 1.125, 1.125, 0.375);
  CHECK_VEC(newton_cotes_weights(4), 1e-14, 0.3111111111111111, 1.4222222222222223, 0.5333333333333333, 1.4222222222222223, 0.3111111111111111);
  CHECK_VEC(newton_cotes_weights(6), 1e-13, 0.29285714285714287, 1.542857142857143, 0.19285714285714287, 1.9428571428571428, 0.19285714285714287, 1.542857142857143, 0.29285714285714287);
  CHECK_VEC(newton_cotes_weights(8), 1e-11, 0.27908289241622575, 1.6615167548500882, -0.2618694885361552, 2.9618342151675483,
            -1.2811287477954145, 2.9618342151675483, -0.2618694885361552, 1.6615167548500882, 0.27908289241622575);
  CHECK(newton_cotes_weights(0).empty() && newton_cotes_weights(21).empty());
}

TEST(sampled_integrators) {
  Vec y9(9), y8(8);
  for (int i = 0; i < 9; ++i) y9[i] = std::exp(0.25 * i);
  for (int i = 0; i < 8; ++i) y8[i] = std::exp(2.0 / 7.0 * i);
  CHECK_NEAR(integrate_trapezoid(y9, 0.25), 6.422297821432638, 1e-14);
  CHECK_NEAR(integrate_simpson(y9, 0.25), 6.3891937254164235, 1e-14);
  CHECK_NEAR(integrate_simpson(y8, 2.0 / 7.0), 6.390832171934064, 1e-13);  // even sample count: Cartwright end correction
  CHECK_NEAR(integrate_romberg(y9, 0.25), 6.389056389097693, 1e-13);
  CHECK_NEAR(integrate_trapezoid(Vec{4.0}, 1.0), 0.0, 1e-300);
  CHECK_NEAR(integrate_simpson(Vec{1.0, 3.0}, 2.0), 4.0, 1e-15);
  CHECK_NAN(integrate_trapezoid(Vec{}, 1.0));
  CHECK_NAN(integrate_trapezoid(Vec{1, 2, NaN}, 1.0));
  CHECK_NAN(integrate_simpson(Vec{}, 1.0));
  CHECK_NAN(integrate_romberg(Vec{1, 2, 3, 4}, 1.0));  // 4 samples is not 2^k + 1
  CHECK_NEAR(integrate_romberg(Vec{2.0, 4.0}, 0.5), 1.5, 1e-15);

  Vec xx{0, 0.3, 0.7, 1.2, 1.5, 2.4, 3.0}, yy(7);
  for (int i = 0; i < 7; ++i) yy[i] = std::sin(xx[i]) + xx[i] * xx[i];
  CHECK_NEAR(integrate_trapezoid_xy(xx, yy), 11.111576045769077, 1e-13);
  CHECK_NEAR(integrate_simpson_xy(xx, yy), 10.983290524051071, 1e-13);
  CHECK_NEAR(integrate_simpson_xy(Vec(xx.begin(), xx.begin() + 6), Vec(yy.begin(), yy.begin() + 6)), 6.348695834300512, 1e-13);
  CHECK_NAN(integrate_trapezoid_xy(Vec{0, 1}, Vec{1}));
  CHECK_NAN(integrate_simpson_xy(Vec{}, Vec{}));
  // uniform xy agrees with dx version
  Vec ux{0, 0.25, 0.5, 0.75, 1.0, 1.25};
  Vec uy{1, 2, 0, -1, 4, 2};
  CHECK_NEAR(integrate_simpson_xy(ux, uy), integrate_simpson(uy, 0.25), 1e-14);

  // exactness of the higher-order rules
  Vec q4(5), c3(4), c3b(7), p5(9);
  for (int i = 0; i < 5; ++i) q4[i] = std::pow(0.25 * i, 4);
  for (int i = 0; i < 4; ++i) c3[i] = std::pow(1.0 * i, 3);
  for (int i = 0; i < 7; ++i) c3b[i] = std::pow(1.0 * i, 3);
  for (int i = 0; i < 9; ++i) p5[i] = std::pow(0.125 * i, 5);
  CHECK_NEAR(integrate_boole(q4, 0.25), 0.2, 1e-14);
  CHECK_NEAR(integrate_boole(p5, 0.125), 1.0 / 6.0, 1e-14);  // degree 5 exact
  CHECK_NAN(integrate_boole(Vec{1, 2, 3}, 1.0));
  CHECK_NEAR(integrate_simpson_38(c3, 1.0), 20.25, 1e-14);
  CHECK_NEAR(integrate_simpson_38(c3b, 1.0), 324.0, 1e-13);  // x^3 from 0 to 6
  CHECK_NAN(integrate_simpson_38(Vec{1, 2, 3, 4, 5}, 1.0));
  CHECK_NEAR(integrate_left_riemann(Vec{1, 2, 3, 4}, 0.5), 3.0, 1e-15);
  CHECK_NEAR(integrate_right_riemann(Vec{1, 2, 3, 4}, 0.5), 4.5, 1e-15);
  CHECK_NEAR(integrate_midpoint_cells(Vec{1, 2, 3, 4}, 0.5), 5.0, 1e-15);
  CHECK_NAN(integrate_left_riemann(Vec{}, 1.0));
  CHECK_NAN(integrate_midpoint_cells(Vec{}, 1.0));
}

TEST(sampled_cumulative) {
  Vec y9(9), y8(8);
  for (int i = 0; i < 9; ++i) y9[i] = std::exp(0.25 * i);
  for (int i = 0; i < 8; ++i) y8[i] = std::exp(2.0 / 7.0 * i);
  CHECK_VEC(cumulative_trapezoid(y9, 0.25), 1e-13, 0.0, 0.2855031770859677, 0.6520965130094514, 1.1228116739235516, 1.7272219045575166,
            2.5033000027976273, 3.4998040062726155, 4.77934047456559, 6.422297821432638);
  CHECK_VEC(cumulative_simpson(y9, 0.25), 1e-13, 0.0, 0.2838225429750375, 0.6487352447875911, 1.116679508494737, 1.7183188419217472,
            2.4898285029978284, 3.481764069308787, 4.753768458075569, 6.3891937254164235);
  CHECK_VEC(cumulative_simpson(y8, 2.0 / 7.0), 1e-13, 0.0, 0.33035482445580105, 0.7708232135451957, 1.35581386920413, 2.135793069310874,
            3.1716915695734462, 4.552874800126878, 6.390832171934065);
  Vec xx{0, 0.3, 0.7, 1.2, 1.5, 2.4, 3.0}, yy(7);
  for (int i = 0; i < 7; ++i) yy[i] = std::sin(xx[i]) + xx[i] * xx[i];
  CHECK_VEC(cumulative_trapezoid_xy(xx, yy), 1e-13, 0.0, 0.05782803099920093, 0.36177560977900697, 1.2383398030802364, 2.0812699139659285,
            6.43860108918577, 11.111576045769077);
  CHECK(cumulative_trapezoid_xy(Vec{0, 1}, Vec{1}).empty());
  CHECK(cumulative_trapezoid(Vec{}, 1.0).empty());
  CHECK_VEC(cumulative_simpson(Vec{2.0, 4.0}, 1.0), 1e-15, 0.0, 3.0);  // two samples: trapezoid
  // cumulative Simpson is exact for quadratics at every point
  Vec q(7);
  for (int i = 0; i < 7; ++i) q[i] = 3.0 * (0.5 * i) * (0.5 * i) + 1.0;
  Vec cq = cumulative_simpson(q, 0.5);
  for (int i = 0; i < 7; ++i) CHECK_NEAR(cq[i], std::pow(0.5 * i, 3) + 0.5 * i, 1e-13);
}

TEST(sampled_geometry_and_bounds) {
  CHECK_NEAR(arc_length(Vec{0, 3}, Vec{0, 4}), 5.0, 1e-15);
  CHECK_NEAR(arc_length(Vec{0, 1, 2}, Vec{0, 1, 0}), 2.0 * std::sqrt(2.0), 1e-15);
  CHECK_NAN(arc_length(Vec{0, 1}, Vec{0}));
  CHECK_NEAR(average_value_xy(Vec{0, 1, 2}, Vec{0, 1, 2}), 1.0, 1e-15);
  CHECK_NEAR(average_value_xy(Vec{0, 1, 3}, Vec{2, 2, 2}), 2.0, 1e-15);
  CHECK_NAN(average_value_xy(Vec{1, 1}, Vec{2, 2}));
  CHECK_NEAR(area_between_curves(Vec{-1, 1}, Vec{-1, 1}, Vec{0, 0}), 1.0, 1e-15);
  CHECK_NEAR(area_between_curves(Vec{0, 2}, Vec{3, 3}, Vec{1, 1}), 4.0, 1e-15);
  CHECK_NEAR(area_between_curves(Vec{0, 1, 2}, Vec{0, 2, 0}, Vec{1, 1, 1}), 1.0, 1e-15);
  CHECK_NAN(area_between_curves(Vec{0}, Vec{1}, Vec{2}));
  CHECK_NEAR(trapezoid_error_bound(1, 0, 1, 10), 1.0 / 1200, 1e-15);
  CHECK_NEAR(midpoint_error_bound(1, 0, 1, 10), 1.0 / 2400, 1e-15);
  CHECK_NEAR(simpson_error_bound(1, 0, 2, 4), 32.0 / (180.0 * 256.0), 1e-15);
  CHECK_NAN(simpson_error_bound(1, 0, 2, 3));
  CHECK_NAN(trapezoid_error_bound(1, 0, 1, 0));
}

// ----------------------------------------------------------------------------- integration: callable templates

TEST(integration_templates_composite) {
  auto sn = [](double x) { return std::sin(x); };
  CHECK_ABS(trapezoid_f(sn, 0, PI, 1000), 2.0, 2e-6);
  CHECK_ABS(midpoint_f(sn, 0, PI, 1000), 2.0, 2e-6);
  CHECK_ABS(simpson_f(sn, 0, PI, 100), 2.0, 2e-8);
  CHECK_ABS(simpson_f(sn, 0, PI, 101), 2.0, 2e-8);  // odd n rounds up
  CHECK_ABS(boole_f(sn, 0, PI, 40), 2.0, 5e-9);
  CHECK_NEAR(simpson_f([](double x) { return x * x * x; }, 0, 2, 2), 4.0, 1e-14);  // cubic exact
  CHECK_NEAR(trapezoid_f(sn, PI, 0, 1000), -trapezoid_f(sn, 0, PI, 1000), 1e-14);
  CHECK_ABS(romberg_f(sn, 0, PI, 1e-12), 2.0, 1e-11);
  CHECK_ABS(romberg_f([](double x) { return std::exp(x); }, 0, 1, 1e-13), std::exp(1.0) - 1, 1e-12);
  CHECK_ABS(adaptive_simpson(sn, 0, PI, 1e-10), 2.0, 1e-9);
  CHECK_ABS(adaptive_simpson([](double x) { return std::sin(10 * x); }, 0, 2 * PI, 1e-9), 0.0, 1e-8);
  CHECK_ABS(adaptive_simpson([](double x) { return std::sqrt(x); }, 0, 1, 1e-8), 2.0 / 3.0, 1e-6);
  CHECK_NAN(trapezoid_f(sn, 0, PI, 0));
  CHECK_NAN(simpson_f(sn, NaN, 1, 10));
  CHECK_NAN(adaptive_simpson(sn, 0, Inf, 1e-8));
  CHECK_NAN(romberg_f(sn, 0, 1, 1e-8, 0));
}

TEST(integration_templates_gauss) {
  auto ex = [](double x) { return std::exp(x); };
  CHECK_NEAR(gauss_legendre_f(ex, 0, 1, 8), std::exp(1.0) - 1, 1e-14);
  CHECK_NEAR(gauss_legendre_f([](double x) { return std::pow(x, 5); }, 0, 2, 3), 64.0 / 6.0, 1e-14);   // exact to degree 5
  CHECK(std::fabs(gauss_legendre_f([](double x) { return std::pow(x, 6); }, 0, 2, 3) - 128.0 / 7.0) > 1e-3);  // not degree 6
  CHECK_NEAR(gauss_legendre_f([](double x) { return std::cos(x); }, 1, 0, 10), -std::sin(1.0), 1e-14);
  CHECK_NEAR(gauss_legendre_panels_f([](double x) { return std::sin(x); }, 0, 20, 10, 8), 1 - std::cos(20.0), 1e-12);
  CHECK_NEAR(gauss_lobatto_f([](double x) { return std::pow(x, 5); }, 0, 1, 4), 1.0 / 6.0, 1e-14);  // degree 2n-3
  CHECK_NEAR(clenshaw_curtis_f(ex, -1, 1, 16), std::exp(1.0) - std::exp(-1.0), 1e-14);
  CHECK_NEAR(gauss_laguerre_f([](double x) { return x * x; }, 3), 2.0, 1e-13);
  CHECK_NEAR(gauss_laguerre_f([](double x) { return std::pow(x, 4); }, 3), 24.0, 1e-12);
  CHECK_NEAR(gauss_hermite_f([](double x) { return x * x; }, 3), std::sqrt(PI) / 2, 1e-14);
  CHECK_NEAR(gauss_hermite_f([](double x) { return std::pow(x, 4); }, 3), 0.75 * std::sqrt(PI), 1e-14);
  CHECK_NEAR(gauss_chebyshev_f([](double) { return 1.0; }, 5), PI, 1e-14);
  CHECK_NEAR(gauss_chebyshev_f([](double x) { return x * x; }, 5), PI / 2, 1e-14);
  CHECK_NEAR(gauss_legendre_2d_f([](double x, double y) { return x * y * y; }, 0, 1, 0, 2, 3), 4.0 / 3.0, 1e-14);
  CHECK_NEAR(gauss_legendre_2d_f([](double x, double y) { return std::exp(x + y); }, 0, 1, 0, 1, 8), (std::exp(1.0) - 1) * (std::exp(1.0) - 1), 1e-13);
  CHECK_NAN(gauss_legendre_f(ex, 0, 1, 0));
  CHECK_NAN(gauss_laguerre_f(ex, 200));
  CHECK_NAN(gauss_chebyshev_f(ex, 0));
  CHECK_NAN(gauss_legendre_2d_f([](double, double) { return 1.0; }, 0, NaN, 0, 1, 3));
}

TEST(integration_templates_adaptive) {
  auto g1 = tanh_sinh_f([](double x) { return 1.0 / std::sqrt(x); }, 0, 1);
  CHECK(g1.converged);
  CHECK_NEAR(g1.value, 2.0, 1e-10);
  auto g2 = tanh_sinh_f([](double x) { return std::log(x); }, 0, 1);
  CHECK_NEAR(g2.value, -1.0, 1e-10);
  auto g3 = tanh_sinh_f([](double x) { return std::sqrt(1 - x * x); }, -1, 1);
  CHECK_NEAR(g3.value, PI / 2, 1e-10);
  auto g4 = tanh_sinh_f([](double x) { return std::exp(x); }, 0, 1);
  CHECK_NEAR(g4.value, std::exp(1.0) - 1, 1e-12);
  CHECK_NAN(tanh_sinh_f([](double x) { return x; }, NaN, 1).value);

  auto k1 = gk15_adaptive([](double x) { return std::exp(-x * x); }, 0, 1);
  CHECK(k1.converged);
  CHECK_NEAR(k1.value, 0.7468241328124270, 1e-12);
  CHECK(k1.error < 1e-9 && k1.evaluations == 15);
  auto k2 = gk15_adaptive([](double x) { return std::sqrt(x); }, 0, 1, 1e-10, 1e-10);
  CHECK_NEAR(k2.value, 2.0 / 3.0, 1e-9);
  auto k3 = gk15_adaptive([](double x) { return std::sin(x); }, PI, 0);
  CHECK_NEAR(k3.value, -2.0, 1e-12);
  CHECK(gk15_adaptive([](double x) { return x; }, 1, 1).value == 0.0);
  CHECK(!gk15_adaptive([](double x) { return std::sin(1000 * x) / (x + 1e-3); }, 0, 10, 1e-14, 0, 3).converged);  // subdivision cap

  auto q1 = quad([](double x) { return std::exp(-x * x); }, 0, Inf);
  CHECK(q1.converged);
  CHECK_NEAR(q1.value, 0.8862269254527579, 1e-9);
  CHECK_NEAR(quad([](double x) { return 1 / (1 + x * x); }, -Inf, Inf).value, PI, 1e-9);
  CHECK_NEAR(quad([](double x) { return std::exp(x); }, -Inf, 0).value, 1.0, 1e-9);
  CHECK_NEAR(quad([](double x) { return std::exp(-x); }, Inf, 0).value, -1.0, 1e-9);  // reversed limits
  CHECK_NEAR(quad([](double x) { return std::log(x); }, 0, 1).value, -1.0, 1e-9);
  CHECK_NEAR(quad([](double x) { return x == 0 ? 1.0 : std::sin(x) / x; }, 0, 50, 1e-10, 1e-10, 500).value, 1.5516170724859364, 1e-8);
  CHECK_NAN(quad([](double x) { return x; }, NaN, 1).value);
  CHECK_NAN(quad([](double x) { return x; }, -Inf, -Inf).value);
}

// ----------------------------------------------------------------------------- differentiation

TEST(sampled_differentiation) {
  Vec y{1, 4, 9, 16, 26, 37};
  CHECK_VEC(diff_forward(y, 0.5), 1e-14, 6, 10, 14, 20, 22, NaN);
  CHECK_VEC(diff_backward(y, 0.5), 1e-14, NaN, 6, 10, 14, 20, 22);
  CHECK_VEC(diff_central(y, 0.5), 1e-14, NaN, 8, 12, 17, 21, NaN);
  CHECK_VEC(gradient(y, 0.5), 1e-14, 6, 8, 12, 17, 21, 22);          // numpy.gradient(y, 0.5)
  CHECK_VEC(gradient(y, 0.5, 2), 1e-14, 4, 8, 12, 17, 21, 23);        // edge_order=2
  Vec xs{0, 0.5, 1.5, 2.0, 3.5, 4.0};
  CHECK_VEC(gradient_xy(xs, y), 1e-13, 6, 5.666666666666667, 10.999999999999998, 12.166666666666664, 18.16666666666667, 22);
  CHECK_VEC(gradient_xy(xs, y, 2), 1e-13, 6.333333333333334, 5.666666666666667, 10.999999999999998, 12.166666666666664, 18.16666666666667, 25.833333333333343);
  CHECK_VEC(gradient(Vec{3.0}, 1.0), 1e-14, NaN);
  CHECK_VEC(gradient(Vec{1, 2}, 1.0, 2), 1e-14, NaN, NaN);
  CHECK(gradient(Vec{1, 2, 3}, 1.0, 3).size() == 3);
  CHECK_VEC(gradient(Vec{1, 2, 3}, 1.0, 3), 1e-14, NaN, NaN, NaN);
  CHECK_VEC(gradient_xy(Vec{0, 1}, Vec{1, 2, 3}), 1e-14, NaN, NaN, NaN);

  // polynomial exactness of the stencils (dx = 0.25)
  const double dx = 0.25;
  Vec c(8), q4(9), q5(9);
  for (int i = 0; i < 8; ++i) c[i] = std::pow(dx * i, 3);
  for (int i = 0; i < 9; ++i) {
    q4[i] = std::pow(dx * i, 4);
    q5[i] = std::pow(dx * i, 5);
  }
  Vec d2 = second_derivative(c, dx);
  for (int i = 0; i < 8; ++i) CHECK_NEAR(d2[i], 6 * dx * i, 1e-12);  // exact on cubics, edges included
  Vec d5 = diff_five_point(q4, dx);
  CHECK(is_nan(d5[0]) && is_nan(d5[1]) && is_nan(d5[7]) && is_nan(d5[8]));
  for (int i = 2; i < 7; ++i) CHECK_NEAR(d5[i], 4 * std::pow(dx * i, 3), 1e-12);
  Vec d3 = third_derivative(q4, dx);
  for (int i = 2; i < 7; ++i) CHECK_NEAR(d3[i], 24 * dx * i, 1e-10);
  CHECK(is_nan(d3[0]) && is_nan(d3[8]));
  Vec d4 = fourth_derivative(q5, dx);
  for (int i = 2; i < 7; ++i) CHECK_NEAR(d4[i], 120 * dx * i, 1e-9);
  CHECK(is_nan(d4[1]));
  CHECK_VEC(second_derivative(Vec{1, 4, 9}, 1.0), 1e-14, 2, 2, 2);
  CHECK_VEC(second_derivative(Vec{1, 4}, 1.0), 1e-14, NaN, NaN);
  CHECK(diff_central(Vec{}, 1.0).empty());

  // numpy.diff
  CHECK_VEC(finite_difference(y, 1), 1e-14, 3, 5, 7, 10, 11);
  CHECK_VEC(finite_difference(y, 2), 1e-14, 2, 2, 3, 1);
  CHECK_VEC(finite_difference(y, 3), 1e-14, 0, 1, -2);
  CHECK_VEC(finite_difference(y, 0), 1e-14, 1, 4, 9, 16, 26, 37);
  CHECK(finite_difference(y, 6).empty());
  CHECK(finite_difference(y, 9).empty());
  CHECK(finite_difference(y, -1).empty());
}

TEST(fornberg_weights) {
  CHECK_VEC(fd_weights(1, 0, Vec{-1, 0, 1}), 1e-14, -0.5, 0, 0.5);
  CHECK_VEC(fd_weights(2, 0, Vec{-1, 0, 1}), 1e-14, 1, -2, 1);
  CHECK_VEC(fd_weights(1, 0, Vec{0, 1, 2}), 1e-14, -1.5, 2, -0.5);
  CHECK_VEC(fd_weights(2, 0, Vec{-2, -1, 0, 1, 2}), 1e-14, -1.0 / 12, 4.0 / 3, -2.5, 4.0 / 3, -1.0 / 12);
  CHECK_VEC(fd_weights(1, 0, Vec{-2, -1, 0, 1, 2}), 1e-14, 1.0 / 12, -2.0 / 3, 0, 2.0 / 3, -1.0 / 12);
  CHECK_VEC(fd_weights(0, 0.5, Vec{0, 1}), 1e-14, 0.5, 0.5);  // interpolation weights
  // non-uniform grid: exact for polynomials up to degree n-1
  Vec pts{0, 0.5, 1.5, 2.25};
  Vec w = fd_weights(1, 0.3, pts);
  double s1 = 0, sx = 0, sx2 = 0, sx3 = 0;
  for (std::size_t i = 0; i < pts.size(); ++i) {
    s1 += w[i];
    sx += w[i] * pts[i];
    sx2 += w[i] * pts[i] * pts[i];
    sx3 += w[i] * pts[i] * pts[i] * pts[i];
  }
  CHECK_ABS(s1, 0.0, 1e-13);
  CHECK_NEAR(sx, 1.0, 1e-13);
  CHECK_NEAR(sx2, 0.6, 1e-13);
  CHECK_NEAR(sx3, 3 * 0.3 * 0.3, 1e-13);
  CHECK(fd_weights(3, 0, Vec{0, 1, 2}).empty());
  CHECK(fd_weights(1, 0, Vec{}).empty());
  CHECK_VEC(fd_weights(1, 0, Vec{0, 1, 1}), 1e-14, NaN, NaN, NaN);
  CHECK(fd_weights(1, NaN, Vec{0, 1}).empty());
}

TEST(differentiation_templates) {
  auto sn = [](double x) { return std::sin(x); };
  CHECK_NEAR(derivative_central(sn, 1.0, 1e-5), std::cos(1.0), 1e-9);
  CHECK_NEAR(derivative_forward(sn, 1.0, 1e-7), std::cos(1.0), 1e-6);
  CHECK_NEAR(derivative_five_point_f(sn, 1.0, 1e-2), std::cos(1.0), 1e-9);
  double err = -1;
  CHECK_NEAR(derivative_richardson(sn, 1.0, 0.1, &err), std::cos(1.0), 1e-12);
  CHECK(err >= 0 && err < 1e-9);
  CHECK_NEAR(derivative_richardson([](double x) { return std::exp(2 * x); }, 0.5, 0.2), 2 * std::exp(1.0), 1e-11);
  CHECK_NAN(derivative_richardson(sn, 1.0, -1.0));
  CHECK_NEAR(second_derivative_f(sn, 1.0, 1e-4), -std::sin(1.0), 1e-7);
  Vec x0{1.0, 2.0};
  auto fxy = [](std::span<const double> v) { return v[0] * v[0] + 3 * v[1]; };
  CHECK_VEC(gradient_f(fxy, x0), 1e-8, 2.0, 3.0);
  auto F = [](std::span<const double> v) { return Vec{v[0] * v[1], v[0] + v[1] * v[1]}; };
  Matrix J = jacobian_f(F, Vec{2.0, 3.0});
  CHECK(J.rows == 2 && J.cols == 2);
  CHECK_NEAR(J(0, 0), 3.0, 1e-8);
  CHECK_NEAR(J(0, 1), 2.0, 1e-8);
  CHECK_NEAR(J(1, 0), 1.0, 1e-8);
  CHECK_NEAR(J(1, 1), 6.0, 1e-8);
  auto G = [](std::span<const double> v) { return v[0] * v[0] * v[1] + v[1] * v[1] * v[1]; };
  Matrix H = hessian_f(G, Vec{1.0, 2.0}, 1e-3);
  CHECK_NEAR(H(0, 0), 4.0, 1e-5);
  CHECK_NEAR(H(0, 1), 2.0, 1e-5);
  CHECK_NEAR(H(1, 0), 2.0, 1e-5);
  CHECK_NEAR(H(1, 1), 12.0, 1e-5);
}

// ----------------------------------------------------------------------------- summation

TEST(compensated_summation) {
  Vec cancel{1.0, 1e100, 1.0, -1e100};
  CHECK(sum_neumaier(cancel) == 2.0);
  CHECK(sum_klein(cancel) == 2.0);
  CHECK(sum_exact(cancel) == 2.0);
  CHECK(sum_kahan(cancel) != 2.0);  // classic Kahan loses the 1.0s here: that is why Neumaier exists
  Vec tenth(10, 0.1);
  CHECK(sum_exact(tenth) == 1.0);
  CHECK(sum_neumaier(tenth) == 1.0);
  CHECK(sum_kahan(tenth) == 1.0);
  CHECK(sum_klein(tenth) == 1.0);
  Vec big(100000, 0.1);
  CHECK(sum_exact(big) == 10000.0);  // math.fsum
  CHECK_NEAR(sum_neumaier(big), 10000.0, 1e-15);
  CHECK_NEAR(sum_kahan(big), 10000.0, 1e-15);
  CHECK_NEAR(sum_pairwise(big), 10000.0, 1e-13);
  CHECK_NEAR(sum_klein(big), 10000.0, 1e-15);
  // NaN skipped, empty is zero, infinities propagate
  Vec withnan{1.0, NaN, 2.0};
  CHECK(sum_neumaier(withnan) == 3.0 && sum_kahan(withnan) == 3.0 && sum_exact(withnan) == 3.0 && sum_pairwise(withnan) == 3.0 && sum_klein(withnan) == 3.0);
  CHECK(sum_exact(Vec{}) == 0.0 && sum_neumaier(Vec{}) == 0.0 && sum_pairwise(Vec{}) == 0.0);
  CHECK(sum_neumaier(Vec{Inf, 1.0}) == Inf);
  CHECK_NAN(sum_exact(Vec{Inf, -Inf}));
  CHECK(sum_exact(Vec{1e308, 1e308}) == Inf);
  // fsum half-even rounding across partials
  CHECK(sum_exact(Vec{1.0, 1e-16, 1e-16}) == 1.0000000000000002);
  Vec cs = cumsum_kahan(Vec{0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1, 0.1});
  CHECK(cs.size() == 10 && cs[9] == 1.0 && cs[0] == 0.1);
  CHECK_VEC(cumsum_kahan(Vec{1, NaN, 2, 3}), 1e-15, 1, 1, 3, 6);
  CHECK(cumsum_kahan(Vec{}).empty());
  // Ogita-Rump dot product with catastrophic cancellation: exact answer 1.0
  CHECK(dot_compensated(Vec{1e16, 1.0, -1e16}, Vec{1.0, 1.0, 1.0}) == 1.0);
  CHECK(dot_compensated(Vec{1e8 + 1, 1e8 - 1}, Vec{1e8 - 1, -(1e8 + 1)}) == 0.0);  // (a^2 - 1) - (a^2 - 1)
  CHECK_NEAR(dot_compensated(Vec{1, 2, 3}, Vec{4, 5, 6}), 32.0, 1e-15);
  CHECK_NAN(dot_compensated(Vec{1, 2}, Vec{1}));
  CHECK_NEAR(mean_compensated(Vec{0.1, 0.2, 0.3}), 0.2, 1e-15);
  CHECK_NEAR(mean_compensated(Vec{1, NaN, 3}), 2.0, 1e-15);
  CHECK_NAN(mean_compensated(Vec{}));
  CHECK_NAN(mean_compensated(Vec{NaN}));
}

// ----------------------------------------------------------------------------- acceleration, continued fractions, errors

TEST(sequence_acceleration) {
  Vec geo(8);
  for (int n = 0; n < 8; ++n) geo[n] = 2 - std::pow(0.5, n);
  Vec ag = aitken_delta2(geo);
  CHECK(ag.size() == 6);
  for (double v : ag) CHECK_NEAR(v, 2.0, 1e-14);
  CHECK_NEAR(aitken_limit(geo), 2.0, 1e-14);
  Vec basel(10);
  double s = 0;
  for (int k = 1; k <= 10; ++k) basel[k - 1] = (s += 1.0 / (k * k));
  CHECK_VEC(aitken_delta2(basel), 1e-14, 1.4500000000000002, 1.503968253968254, 1.5347222222222225, 1.554520202020201, 1.5683119658119669,
            1.5784637188208614, 1.586245581565961, 1.5923993101139085);
  CHECK_NEAR(aitken_limit(basel), 1.63575020412567, 1e-12);
  CHECK(aitken_delta2(Vec{1, 2}).empty());
  CHECK(aitken_delta2(Vec{1, NaN, 3}).empty());
  CHECK_VEC(aitken_delta2(Vec{5, 5, 5, 5}), 1e-15, 5, 5);  // converged: newest term
  CHECK_NAN(aitken_limit(Vec{}));
  CHECK_NEAR(aitken_limit(Vec{3.0}), 3.0, 1e-15);

  CHECK_VEC(shanks_transformation(basel, 1), 1e-14, 1.4500000000000002, 1.503968253968254, 1.5347222222222225, 1.554520202020201,
            1.5683119658119669, 1.5784637188208614, 1.586245581565961, 1.5923993101139085);
  Vec two(7);  // L + a r1^n + b r2^n is annihilated exactly by Shanks order 2
  for (int n = 0; n < 7; ++n) two[n] = 3 + std::pow(0.5, n) + 2 * std::pow(0.3, n);
  Vec sh2 = shanks_transformation(two, 2);
  CHECK(sh2.size() == 3);
  for (double v : sh2) CHECK_NEAR(v, 3.0, 1e-12);
  CHECK(shanks_transformation(Vec{1, 2, 3, 4}, 2).empty());  // needs 2k+1 terms
  CHECK(shanks_transformation(basel, 0).empty());

  Vec ln2(12), ln2b(20);
  s = 0;
  for (int k = 0; k < 12; ++k) ln2[k] = (s += ((k % 2) ? -1.0 : 1.0) / (k + 1));
  s = 0;
  for (int k = 0; k < 20; ++k) ln2b[k] = (s += ((k % 2) ? -1.0 : 1.0) / (k + 1));
  CHECK_ABS(wynn_epsilon(ln2), std::log(2.0), 2e-9);
  CHECK_ABS(wynn_epsilon(ln2b), std::log(2.0), 1e-13);
  auto [lim, err] = limit_estimate(ln2b);
  CHECK_ABS(lim, std::log(2.0), 1e-13);
  CHECK(err >= 0 && err < 1e-11);
  CHECK_NAN(wynn_epsilon(Vec{}));
  CHECK_NEAR(wynn_epsilon(Vec{4.0}), 4.0, 1e-15);
  CHECK_NAN(std::get<0>(limit_estimate(Vec{1, NaN})));
  auto [l3, e3] = limit_estimate(Vec{2, 2, 2, 2});
  CHECK_NEAR(l3, 2.0, 1e-15);
  CHECK_ABS(e3, 0.0, 1e-15);
}

TEST(richardson_and_series_sums) {
  Vec est{1.8591409142295225, 1.7539310924648255, 1.7272219045575166, 1.7205185921643018};  // trapezoid, 1/2/4/8 panels of exp on [0,1]
  CHECK_NEAR(richardson_step(est[0], est[1], 2, 2), 1.7188611518765933, 1e-14);
  CHECK_NEAR(richardson_limit(est, 2, 2), 1.7182818287945305, 1e-13);
  CHECK_ABS(richardson_limit(est, 2, 2), std::exp(1.0) - 1, 1e-9);
  CHECK_NEAR(richardson_limit(Vec{5.0}, 2, 2), 5.0, 1e-15);
  CHECK_NAN(richardson_limit(Vec{}, 2, 2));
  CHECK_NAN(richardson_limit(est, 1, 2));
  CHECK_NAN(richardson_step(1, 2, 2, 0.5));

  Vec terms(20);
  for (int k = 0; k < 20; ++k) terms[k] = 1.0 / (k + 1);
  CHECK_NEAR(euler_transform_sum(terms), 0.6931471806152316, 1e-13);
  CHECK_ABS(euler_transform_sum(terms), std::log(2.0), 1e-10);
  CHECK_NAN(euler_transform_sum(Vec{}));
  auto [av, ae] = alternating_series_estimate(Vec{1, 0.5, 1.0 / 3, 0.25, 0.2});
  CHECK_NEAR(av, 0.5 * (1 - 0.5 + 1.0 / 3 - 0.25 + 0.2 + (1 - 0.5 + 1.0 / 3 - 0.25)), 1e-15);
  CHECK_NEAR(ae, 0.1, 1e-15);
  CHECK(std::fabs(av - std::log(2.0)) <= ae);
  CHECK_NAN(std::get<0>(alternating_series_estimate(Vec{1, 2, 3})));   // not decreasing
  CHECK_NAN(std::get<0>(alternating_series_estimate(Vec{1})));
  Vec ln2t(12), z2(12);
  for (int k = 0; k < 12; ++k) {
    ln2t[k] = ((k % 2) ? -1.0 : 1.0) / (k + 1);
    z2[k] = 1.0 / ((k + 1.0) * (k + 1.0));
  }
  CHECK_ABS(levin_u_sum(ln2t, 1.0), std::log(2.0), 1e-12);
  CHECK_NEAR(levin_u_sum(ln2t, 1.0), 0.6931471805599309, 1e-10);
  CHECK_ABS(levin_u_sum(z2, 1.0), PI * PI / 6, 2e-10);
  CHECK_NAN(levin_u_sum(Vec{1.0}, 1.0));
  CHECK_NAN(levin_u_sum(Vec{1.0, 0.0, 1.0}, 1.0));
  CHECK_NAN(levin_u_sum(ln2t, 0.0));
}

TEST(convergence_measures) {
  Vec newton{2.0, 1.5, 1.4166666666666667, 1.4142156862745099, 1.4142135623746899};
  CHECK_ABS(convergence_order_estimate(newton), 2.0, 0.1);
  Vec lin(8);
  for (int k = 0; k < 8; ++k) lin[k] = 1 + std::pow(0.5, k);
  CHECK_NEAR(convergence_order_estimate(lin), 1.0, 1e-9);
  CHECK_NEAR(convergence_ratio(lin), 0.5, 1e-12);
  CHECK_NAN(convergence_order_estimate(Vec{1, 2, 3}));
  CHECK_NAN(convergence_order_estimate(Vec{1, 1, 1, 1}));
  CHECK_NAN(convergence_ratio(Vec{1, 1, 1}));
  CHECK_NAN(convergence_ratio(Vec{1, 2}));
}

TEST(continued_fractions_and_rationals) {
  CHECK_NEAR(continued_fraction_simple(Vec{1, 1, 1, 1, 1, 1, 1, 1}), 34.0 / 21.0, 1e-15);
  CHECK_NEAR(continued_fraction_simple(Vec{3, 7, 15, 1, 292}), 103993.0 / 33102.0, 1e-14);
  CHECK_NEAR(continued_fraction_simple(Vec{2.5}), 2.5, 1e-15);
  CHECK_NAN(continued_fraction_simple(Vec{}));
  auto [h, k] = cf_convergents(Vec{3, 7, 15, 1});
  CHECK_VEC(h, 1e-15, 3, 22, 333, 355);
  CHECK_VEC(k, 1e-15, 1, 7, 106, 113);
  CHECK(std::get<0>(cf_convergents(Vec{})).empty());
  // sqrt(2) = 1 + 1/(2 + 1/(2 + ...)) as a generalised fraction
  Vec a12(12, 1.0), b13(13, 2.0);
  b13[0] = 1.0;
  CHECK_NEAR(continued_fraction_eval(a12, b13), std::sqrt(2.0), 1e-9);
  // tan(1) = 1 / (1 - 1/(3 - 1/(5 - 1/(7 - ...))))  with b0 = 0, a1 = x, a_j = -x^2
  Vec at(14, -1.0), bt(15);
  at[0] = 1.0;
  for (int j = 0; j < 15; ++j) bt[j] = j == 0 ? 0.0 : 2.0 * j - 1.0;
  CHECK_NEAR(continued_fraction_eval(at, bt), std::tan(1.0), 1e-15);
  CHECK_NEAR(continued_fraction_eval(Vec{}, Vec{4.0}), 4.0, 1e-15);
  CHECK_NAN(continued_fraction_eval(Vec{1.0}, Vec{1.0}));  // size mismatch
  CHECK_NAN(continued_fraction_eval(Vec{NaN}, Vec{1.0, 1.0}));

  CHECK_VEC(cf_expansion(PI, 5), 1e-15, 3, 7, 15, 1, 292);
  CHECK_VEC(cf_expansion(0.5, 5), 1e-15, 0, 2);
  CHECK_VEC(cf_expansion(std::sqrt(2.0), 6), 1e-15, 1, 2, 2, 2, 2, 2);
  CHECK_VEC(cf_expansion(-0.75, 4), 1e-15, -1, 4);
  CHECK(cf_expansion(1.0, 0).empty() && cf_expansion(NaN, 3).empty());

  using R = std::tuple<std::int64_t, std::int64_t>;
  CHECK(rational_approximation(PI, 1000) == (R{355, 113}));
  CHECK(rational_approximation(PI, 10) == (R{22, 7}));
  CHECK(rational_approximation(-PI, 1000) == (R{-355, 113}));
  CHECK(rational_approximation(std::sqrt(2.0), 100) == (R{140, 99}));
  CHECK(rational_approximation(0.333333, 100) == (R{1, 3}));
  CHECK(rational_approximation(0.1, 1000) == (R{1, 10}));
  CHECK(rational_approximation(2.5, 2) == (R{5, 2}));
  CHECK(rational_approximation(0.001, 100) == (R{0, 1}));
  CHECK(rational_approximation(123.456, 50) == (R{5679, 46}));
  CHECK(rational_approximation(0.75, 100) == (R{3, 4}));
  CHECK(rational_approximation(0.0, 10) == (R{0, 1}));
  CHECK(rational_approximation(NaN, 10) == (R{0, 0}));
  CHECK(rational_approximation(1.5, 0) == (R{0, 0}));
  CHECK(rational_approximation(Inf, 10) == (R{0, 0}));
}

TEST(error_measures) {
  CHECK_NEAR(absolute_error(3.14, PI), 0.0015926535897931, 1e-12);
  CHECK_NEAR(relative_error(3.14, PI), 5.069573828972128e-4, 1e-12);
  CHECK_NAN(relative_error(1.0, 0.0));
  CHECK(is_close(1.0, 1.0 + 1e-10, 1e-9, 0.0));
  CHECK(!is_close(1.0, 1.0 + 1e-8, 1e-9, 0.0));
  CHECK(is_close(0.0, 1e-12, 0.0, 1e-9));
  CHECK(!is_close(0.0, 1e-12, 1e-9, 0.0));
  CHECK(is_close(Inf, Inf, 1e-9, 0.0) && !is_close(Inf, -Inf, 1e-9, 0.0) && !is_close(NaN, NaN, 1e-9, 1.0));
  CHECK(ulp_distance(1.0, std::nextafter(1.0, 2.0)) == 1);
  CHECK(ulp_distance(1.0, 1.0) == 0);
  CHECK(ulp_distance(-0.0, 0.0) == 0);
  CHECK(ulp_distance(0.0, 5e-324) == 1);
  CHECK(ulp_distance(-5e-324, 5e-324) == 2);
  CHECK(ulp_distance(1.0, 1.0 + 3 * 2.220446049250313e-16) == 3);
  CHECK(ulp_distance(NaN, 1.0) == -1 && ulp_distance(Inf, 1.0) == -1);
  CHECK_NEAR(ulp_spacing(1.0), 2.220446049250313e-16, 1e-15);
  CHECK_NEAR(ulp_spacing(-1024.0), 2.2737367544323206e-13, 1e-15);
  CHECK_NEAR(ulp_spacing(0.0), 5e-324, 1e-10);
  CHECK_NAN(ulp_spacing(Inf));
  CHECK_NEAR(significant_digits_agree(3.14159, PI), 6.0733160846496, 1e-10);
  CHECK(significant_digits_agree(1.0, 1.0) == 17.0);
  CHECK_NAN(significant_digits_agree(NaN, 1.0));
  CHECK_NEAR(fixed_point_error_bound(0.5, 1.0, 10), 0.001953125, 1e-15);
  CHECK_NAN(fixed_point_error_bound(1.0, 1.0, 10));
  CHECK(fixed_point_iterations_needed(0.5, 1.0, 1e-6) == 21);
  CHECK(fixed_point_iterations_needed(0.0, 1.0, 1e-6) == 1);
  CHECK(fixed_point_iterations_needed(0.5, 0.0, 1e-6) == 0);
  CHECK(fixed_point_iterations_needed(1.5, 1.0, 1e-6) == -1);
  CHECK(fixed_point_iterations_needed(0.5, 1.0, 0) == -1);
}
