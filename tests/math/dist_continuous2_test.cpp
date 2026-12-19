// Tests for dist_continuous2.hpp. Expected values were computed independently with scipy 1.18.1, numpy 2.5.4; no value comes from this C++ code.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/dist_continuous2.hpp>
#include "check.hpp"

using namespace scrub::math::dist;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using V = std::vector<double>;

namespace {
[[maybe_unused]] Matrix M(long r, long c, V v) {
  Matrix m(r, c, 0.0);
  m.a = std::move(v);
  return m;
}
[[maybe_unused]] void chk_vec_impl(int line, const V& a, const V& e, double rel) {
  ++scrub_test::checks();
  if (a.size() != e.size()) { ++scrub_test::failures(); std::printf("  line %d: size %zu expected %zu\n", line, a.size(), e.size()); return; }
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!scrub_test::near(a[i], e[i], rel, 1e-300)) { ++scrub_test::failures(); std::printf("  line %d: [%zu] = %.17g expected %.17g\n", line, i, a[i], e[i]); return; }
}
[[maybe_unused]] void chk_mat_impl(int line, const Matrix& m, long r, long c, const V& e, double rel) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) { ++scrub_test::failures(); std::printf("  line %d: shape %ldx%ld expected %ldx%ld\n", line, (long)m.rows, (long)m.cols, r, c); return; }
  chk_vec_impl(line, m.a, e, rel);
}
}  // namespace
#define chk_vec(a, e, rel) chk_vec_impl(__LINE__, (a), (e), (rel))
#define chk_mat(m, r, c, e, rel) chk_mat_impl(__LINE__, (m), (r), (c), (e), (rel))
#define CK(a, e, rel, atol) do { ++scrub_test::checks(); double a_ = (a), e_ = (e); if (!scrub_test::near(a_, e_, (rel), (atol))) { ++scrub_test::failures(); std::printf("  %s:%d %s = %.17g, expected %.17g (rel %g)\n", __FILE__, __LINE__, #a, a_, e_, (double)(rel)); } } while (0)

TEST(cauchypdf) {
  CK(cauchypdf(-1000000000000.0, 0, 1), 3.183098861837907e-25, 1e-12, 1e-300);
  CK(cauchypdf(-50, 0, 1), 0.00012727304525541412, 1e-12, 1e-300);
  CK(cauchypdf(-1, 0, 1), 0.15915494309189535, 1e-12, 1e-300);
  CK(cauchypdf(0, 0, 1), 0.3183098861837907, 1e-12, 1e-300);
  CK(cauchypdf(0.5, 0, 1), 0.25464790894703254, 1e-12, 1e-300);
  CK(cauchypdf(3, 0, 1), 0.03183098861837907, 1e-12, 1e-300);
  CK(cauchypdf(1000000.0, 0, 1), 3.183098861834724e-13, 1e-12, 1e-300);
  CK(cauchypdf(Inf, 0, 1), 0.0, 1e-12, 1e-300);
  CK(cauchypdf(-5, 2, 0.5), 0.003231572448566403, 1e-12, 1e-300);
  CK(cauchypdf(0, 2, 0.5), 0.03744822190397538, 1e-12, 1e-300);
  CK(cauchypdf(2, 2, 0.5), 0.6366197723675814, 1e-12, 1e-300);
  CK(cauchypdf(2.5, 2, 0.5), 0.3183098861837907, 1e-12, 1e-300);
  CK(cauchypdf(30, 2, 0.5), 0.00020293904123926725, 1e-12, 1e-300);
  CK(cauchypdf(1000000000.0, 2, 0.5), 1.5915494372851513e-19, 1e-12, 1e-300);
  CK(cauchypdf(-1000, -1, 100), 3.157833039687368e-05, 1e-12, 1e-300);
  CK(cauchypdf(-3, -1, 100), 0.003181826131385353, 1e-12, 1e-300);
  CK(cauchypdf(0, -1, 100), 0.003182780583779529, 1e-12, 1e-300);
  CK(cauchypdf(100, -1, 100), 0.001575713510142026, 1e-12, 1e-300);
  CK(cauchypdf(100000.0, -1, 100), 3.183032017847229e-09, 1e-12, 1e-300);
  CK(cauchypdf(-1000000000000.0, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(cauchypdf(NaN, 0, 1));
}

TEST(cauchylogpdf) {
  CK(cauchylogpdf(-1000000000000.0, 0, 1), -56.406772117706495, 1e-11, 1e-300);
  CK(cauchylogpdf(-50, 0, 1), -8.969175816727018, 1e-11, 1e-300);
  CK(cauchylogpdf(-1, 0, 1), -1.8378770664093453, 1e-11, 1e-300);
  CK(cauchylogpdf(0, 0, 1), -1.1447298858494002, 1e-11, 1e-300);
  CK(cauchylogpdf(0.5, 0, 1), -1.3678734371636099, 1e-11, 1e-300);
  CK(cauchylogpdf(3, 0, 1), -3.447314978843446, 1e-11, 1e-300);
  CK(cauchylogpdf(1000000.0, 0, 1), -28.775751001778946, 1e-11, 1e-300);
  CK(cauchylogpdf(Inf, 0, 1), -Inf, 1e-11, 1e-300);
  CK(cauchylogpdf(-5, 2, 0.5), -5.734786434027443, 1e-11, 1e-300);
  CK(cauchylogpdf(0, 2, 0.5), -3.2847960493456707, 1e-11, 1e-300);
  CK(cauchylogpdf(2, 2, 0.5), -0.4515827052894549, 1e-11, 1e-300);
  CK(cauchylogpdf(2.5, 2, 0.5), -1.1447298858494, 1e-11, 1e-300);
  CK(cauchylogpdf(30, 2, 0.5), -8.502604913480134, 1e-11, 1e-300);
  CK(cauchylogpdf(1000000000.0, 2, 0.5), -43.28440873630217, 1e-11, 1e-300);
  CK(cauchylogpdf(-1000, -1, 100), -10.36303941953776, 1e-11, 1e-300);
  CK(cauchylogpdf(-3, -1, 100), -5.750299991858819, 1e-11, 1e-300);
  CK(cauchylogpdf(0, -1, 100), -5.750000066837825, 1e-11, 1e-300);
  CK(cauchylogpdf(100, -1, 100), -6.45304708697577, 1e-11, 1e-300);
  CK(cauchylogpdf(100000.0, -1, 100), -19.565431629681267, 1e-11, 1e-300);
  CK(cauchylogpdf(-1000000000000.0, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(cauchylogpdf(NaN, 0, 1));
}

TEST(cauchycdf) {
  CK(cauchycdf(-1000000000000.0, 0, 1), 3.1830988618379067e-13, 1e-12, 1e-300);
  CK(cauchycdf(-50, 0, 1), 0.006365349100972796, 1e-12, 1e-300);
  CK(cauchycdf(-1, 0, 1), 0.25, 1e-12, 1e-300);
  CK(cauchycdf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(cauchycdf(0.5, 0, 1), 0.6475836176504333, 1e-12, 1e-300);
  CK(cauchycdf(3, 0, 1), 0.8975836176504333, 1e-12, 1e-300);
  CK(cauchycdf(1000000.0, 0, 1), 0.9999996816901139, 1e-12, 1e-300);
  CK(cauchycdf(Inf, 0, 1), 1.0, 1e-12, 1e-300);
  CK(cauchycdf(-5, 2, 0.5), 0.022697870999860426, 1e-12, 1e-300);
  CK(cauchycdf(0, 2, 0.5), 0.07797913037736932, 1e-12, 1e-300);
  CK(cauchycdf(2, 2, 0.5), 0.5, 1e-12, 1e-300);
  CK(cauchycdf(2.5, 2, 0.5), 0.75, 1e-12, 1e-300);
  CK(cauchycdf(30, 2, 0.5), 0.9943164989518454, 1e-12, 1e-300);
  CK(cauchycdf(1000000000.0, 2, 0.5), 0.9999999998408451, 1e-12, 1e-300);
  CK(cauchycdf(-1000, -1, 100), 0.031757064495483364, 1e-12, 1e-300);
  CK(cauchycdf(-3, -1, 100), 0.4936346508990272, 1e-12, 1e-300);
  CK(cauchycdf(0, -1, 100), 0.5031829927649083, 1e-12, 1e-300);
  CK(cauchycdf(100, -1, 100), 0.751583618208799, 1e-12, 1e-300);
  CK(cauchycdf(100000.0, -1, 100), 0.9996816934029833, 1e-12, 1e-300);
  CK(cauchycdf(-1000000000000.0, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(cauchycdf(NaN, 0, 1));
}

TEST(cauchysf) {
  CK(cauchysf(-1000000000000.0, 0, 1), 0.9999999999996817, 1e-12, 1e-300);
  CK(cauchysf(-50, 0, 1), 0.9936346508990272, 1e-12, 1e-300);
  CK(cauchysf(-1, 0, 1), 0.75, 1e-12, 1e-300);
  CK(cauchysf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(cauchysf(0.5, 0, 1), 0.35241638234956674, 1e-12, 1e-300);
  CK(cauchysf(3, 0, 1), 0.10241638234956672, 1e-12, 1e-300);
  CK(cauchysf(1000000.0, 0, 1), 3.1830988618368455e-07, 1e-12, 1e-300);
  CK(cauchysf(Inf, 0, 1), 0.0, 1e-12, 1e-300);
  CK(cauchysf(-5, 2, 0.5), 0.9773021290001396, 1e-12, 1e-300);
  CK(cauchysf(0, 2, 0.5), 0.9220208696226306, 1e-12, 1e-300);
  CK(cauchysf(2, 2, 0.5), 0.5, 1e-12, 1e-300);
  CK(cauchysf(2.5, 2, 0.5), 0.25, 1e-12, 1e-300);
  CK(cauchysf(30, 2, 0.5), 0.005683501048154642, 1e-12, 1e-300);
  CK(cauchysf(1000000000.0, 2, 0.5), 1.5915494341020523e-10, 1e-12, 1e-300);
  CK(cauchysf(-1000, -1, 100), 0.9682429355045167, 1e-12, 1e-300);
  CK(cauchysf(-3, -1, 100), 0.5063653491009728, 1e-12, 1e-300);
  CK(cauchysf(0, -1, 100), 0.4968170072350918, 1e-12, 1e-300);
  CK(cauchysf(100, -1, 100), 0.24841638179120096, 1e-12, 1e-300);
  CK(cauchysf(100000.0, -1, 100), 0.00031830659701671083, 1e-12, 1e-300);
  CK(cauchysf(-1000000000000.0, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(cauchysf(NaN, 0, 1));
}

TEST(cauchyppf) {
  CK(cauchyppf(1e-12, 0, 1), -318309886183.7907, 1e-11, 1e-300);
  CK(cauchyppf(1e-06, 0, 1), -318309.8861827435, 1e-11, 1e-300);
  CK(cauchyppf(0.1, 0, 1), -3.077683537175254, 1e-11, 1e-300);
  CK(cauchyppf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(cauchyppf(0.8, 0, 1), 1.376381920471174, 1e-11, 1e-300);
  CK(cauchyppf(0.999, 0, 1), 318.30883898555015, 1e-11, 1e-300);
  CK(cauchyppf(0.999999999999, 0, 1), 318316927901.77966, 1e-11, 1e-300);
  CK(cauchyppf(0.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(cauchyppf(1.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(cauchyppf(0.01, 2, 0.5), -13.910257976886978, 1e-11, 1e-300);
  CK(cauchyppf(0.5, 2, 0.5), 2.0, 1e-11, 1e-300);
  CK(cauchyppf(0.97, 2, 0.5), 7.289447496702814, 1e-11, 1e-300);
  CK(cauchyppf(1e-09, -1, 100), -31830988619.379066, 1e-11, 1e-300);
  CK(cauchyppf(0.3, -1, 100), -73.6542528005361, 1e-11, 1e-300);
  CK(cauchyppf(0.75, -1, 100), 99.00000000000003, 1e-11, 1e-300);
  CK(cauchyppf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(cauchyppf(NaN, 0, 1));
}

TEST(cauchyisf) {
  CK(cauchyisf(1e-12, 0, 1), 318309886183.7907, 1e-11, 1e-300);
  CK(cauchyisf(1e-06, 0, 1), 318309.8861827435, 1e-11, 1e-300);
  CK(cauchyisf(0.1, 0, 1), 3.077683537175254, 1e-11, 1e-300);
  CK(cauchyisf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(cauchyisf(0.8, 0, 1), -1.376381920471174, 1e-11, 1e-300);
  CK(cauchyisf(0.999, 0, 1), -318.30883898555015, 1e-11, 1e-300);
  CK(cauchyisf(0.999999999999, 0, 1), -318316927901.77966, 1e-11, 1e-300);
  CK(cauchyisf(0.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(cauchyisf(1.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(cauchyisf(0.01, 2, 0.5), 17.910257976886978, 1e-11, 1e-300);
  CK(cauchyisf(0.5, 2, 0.5), 2.0, 1e-11, 1e-300);
  CK(cauchyisf(0.97, 2, 0.5), -3.289447496702814, 1e-11, 1e-300);
  CK(cauchyisf(1e-09, -1, 100), 31830988617.379066, 1e-11, 1e-300);
  CK(cauchyisf(0.3, -1, 100), 71.6542528005361, 1e-11, 1e-300);
  CK(cauchyisf(0.75, -1, 100), -101.00000000000003, 1e-11, 1e-300);
  CK(cauchyisf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(cauchyisf(NaN, 0, 1));
}

TEST(laplacepdf) {
  CK(laplacepdf(-700, 0, 1), 4.929838271879885e-305, 1e-12, 1e-300);
  CK(laplacepdf(-30, 0, 1), 4.6788114844200874e-14, 1e-12, 1e-300);
  CK(laplacepdf(-1, 0, 1), 0.18393972058572117, 1e-12, 1e-300);
  CK(laplacepdf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(laplacepdf(0.7, 0, 1), 0.24829265189570476, 1e-12, 1e-300);
  CK(laplacepdf(5, 0, 1), 0.0033689734995427335, 1e-12, 1e-300);
  CK(laplacepdf(700, 0, 1), 4.929838271879885e-305, 1e-12, 1e-300);
  CK(laplacepdf(Inf, 0, 1), 0.0, 1e-12, 1e-300);
  CK(laplacepdf(-2, 1.5, 0.3), 1.429156517112047e-05, 1e-12, 1e-300);
  CK(laplacepdf(1.4, 1.5, 0.3), 1.1942188509563152, 1e-12, 1e-300);
  CK(laplacepdf(1.5, 1.5, 0.3), 1.6666666666666667, 1e-12, 1e-300);
  CK(laplacepdf(3, 1.5, 0.3), 0.011229911665142445, 1e-12, 1e-300);
  CK(laplacepdf(10, 1.5, 0.3), 8.257306950762334e-13, 1e-12, 1e-300);
  CK(laplacepdf(-100, -4, 20), 0.00020574367622550076, 1e-12, 1e-300);
  CK(laplacepdf(-4, -4, 20), 0.025, 1e-12, 1e-300);
  CK(laplacepdf(0, -4, 20), 0.020468268826949545, 1e-12, 1e-300);
  CK(laplacepdf(60, -4, 20), 0.0010190550994591554, 1e-12, 1e-300);
  CK(laplacepdf(-700, 0, 0.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(laplacepdf(NaN, 0, 1));
}

TEST(laplacelogpdf) {
  CK(laplacelogpdf(-700, 0, 1), -700.6931471805599, 1e-11, 1e-300);
  CK(laplacelogpdf(-30, 0, 1), -30.693147180559944, 1e-11, 1e-300);
  CK(laplacelogpdf(-1, 0, 1), -1.6931471805599452, 1e-11, 1e-300);
  CK(laplacelogpdf(0, 0, 1), -0.6931471805599453, 1e-11, 1e-300);
  CK(laplacelogpdf(0.7, 0, 1), -1.3931471805599454, 1e-11, 1e-300);
  CK(laplacelogpdf(5, 0, 1), -5.693147180559945, 1e-11, 1e-300);
  CK(laplacelogpdf(700, 0, 1), -700.6931471805599, 1e-11, 1e-300);
  CK(laplacelogpdf(Inf, 0, 1), -Inf, 1e-11, 1e-300);
  CK(laplacelogpdf(-2, 1.5, 0.3), -11.155841042900677, 1e-11, 1e-300);
  CK(laplacelogpdf(1.4, 1.5, 0.3), 0.17749229043265724, 1e-11, 1e-300);
  CK(laplacelogpdf(1.5, 1.5, 0.3), 0.5108256237659908, 1e-11, 1e-300);
  CK(laplacelogpdf(3, 1.5, 0.3), -4.4891743762340095, 1e-11, 1e-300);
  CK(laplacelogpdf(10, 1.5, 0.3), -27.822507709567343, 1e-11, 1e-300);
  CK(laplacelogpdf(-100, -4, 20), -8.488879454113937, 1e-11, 1e-300);
  CK(laplacelogpdf(-4, -4, 20), -3.6888794541139363, 1e-11, 1e-300);
  CK(laplacelogpdf(0, -4, 20), -3.888879454113936, 1e-11, 1e-300);
  CK(laplacelogpdf(60, -4, 20), -6.888879454113937, 1e-11, 1e-300);
  CK(laplacelogpdf(-700, 0, 0.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(laplacelogpdf(NaN, 0, 1));
}

TEST(laplacecdf) {
  CK(laplacecdf(-700, 0, 1), 4.929838271879885e-305, 1e-12, 1e-300);
  CK(laplacecdf(-30, 0, 1), 4.6788114844200874e-14, 1e-12, 1e-300);
  CK(laplacecdf(-1, 0, 1), 0.18393972058572117, 1e-12, 1e-300);
  CK(laplacecdf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(laplacecdf(0.7, 0, 1), 0.7517073481042953, 1e-12, 1e-300);
  CK(laplacecdf(5, 0, 1), 0.9966310265004573, 1e-12, 1e-300);
  CK(laplacecdf(700, 0, 1), 1.0, 1e-12, 1e-300);
  CK(laplacecdf(Inf, 0, 1), 1.0, 1e-12, 1e-300);
  CK(laplacecdf(-2, 1.5, 0.3), 4.287469551336141e-06, 1e-12, 1e-300);
  CK(laplacecdf(1.4, 1.5, 0.3), 0.3582656552868945, 1e-12, 1e-300);
  CK(laplacecdf(1.5, 1.5, 0.3), 0.5, 1e-12, 1e-300);
  CK(laplacecdf(3, 1.5, 0.3), 0.9966310265004573, 1e-12, 1e-300);
  CK(laplacecdf(10, 1.5, 0.3), 0.9999999999997523, 1e-12, 1e-300);
  CK(laplacecdf(-100, -4, 20), 0.004114873524510015, 1e-12, 1e-300);
  CK(laplacecdf(-4, -4, 20), 0.5, 1e-12, 1e-300);
  CK(laplacecdf(0, -4, 20), 0.5906346234610091, 1e-12, 1e-300);
  CK(laplacecdf(60, -4, 20), 0.9796188980108169, 1e-12, 1e-300);
  CK(laplacecdf(-700, 0, 0.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(laplacecdf(NaN, 0, 1));
}

TEST(laplacesf) {
  CK(laplacesf(-700, 0, 1), 1.0, 1e-12, 1e-300);
  CK(laplacesf(-30, 0, 1), 0.9999999999999533, 1e-12, 1e-300);
  CK(laplacesf(-1, 0, 1), 0.8160602794142788, 1e-12, 1e-300);
  CK(laplacesf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(laplacesf(0.7, 0, 1), 0.24829265189570476, 1e-12, 1e-300);
  CK(laplacesf(5, 0, 1), 0.0033689734995427335, 1e-12, 1e-300);
  CK(laplacesf(700, 0, 1), 4.929838271879885e-305, 1e-12, 1e-300);
  CK(laplacesf(Inf, 0, 1), 0.0, 1e-12, 1e-300);
  CK(laplacesf(-2, 1.5, 0.3), 0.9999957125304486, 1e-12, 1e-300);
  CK(laplacesf(1.4, 1.5, 0.3), 0.6417343447131054, 1e-12, 1e-300);
  CK(laplacesf(1.5, 1.5, 0.3), 0.5, 1e-12, 1e-300);
  CK(laplacesf(3, 1.5, 0.3), 0.0033689734995427335, 1e-12, 1e-300);
  CK(laplacesf(10, 1.5, 0.3), 2.4771920852287e-13, 1e-12, 1e-300);
  CK(laplacesf(-100, -4, 20), 0.99588512647549, 1e-12, 1e-300);
  CK(laplacesf(-4, -4, 20), 0.5, 1e-12, 1e-300);
  CK(laplacesf(0, -4, 20), 0.4093653765389909, 1e-12, 1e-300);
  CK(laplacesf(60, -4, 20), 0.020381101989183106, 1e-12, 1e-300);
  CK(laplacesf(-700, 0, 0.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(laplacesf(NaN, 0, 1));
}

TEST(laplaceppf) {
  CK(laplaceppf(1e-300, 0, 1), -690.0823807176538, 1e-11, 1e-300);
  CK(laplaceppf(1e-12, 0, 1), -26.937873935368604, 1e-11, 1e-300);
  CK(laplaceppf(0.1, 0, 1), -1.6094379124341003, 1e-11, 1e-300);
  CK(laplaceppf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(laplaceppf(0.7, 0, 1), 0.5108256237659905, 1e-11, 1e-300);
  CK(laplaceppf(0.999, 0, 1), 6.2146080984221905, 1e-11, 1e-300);
  CK(laplaceppf(0.999999999999, 0, 1), 26.937896057333415, 1e-11, 1e-300);
  CK(laplaceppf(0.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(laplaceppf(1.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(laplaceppf(0.01, 1.5, 0.3), 0.32639309837155617, 1e-11, 1e-300);
  CK(laplaceppf(0.5, 1.5, 0.3), 1.5, 1e-11, 1e-300);
  CK(laplaceppf(0.97, 1.5, 0.3), 2.3440232150280105, 1e-11, 1e-300);
  CK(laplaceppf(1e-09, -4, 20), -404.6023731277293, 1e-11, 1e-300);
  CK(laplaceppf(0.3, -4, 20), -14.216512475319814, 1e-11, 1e-300);
  CK(laplaceppf(0.9, -4, 20), 28.188758248682007, 1e-11, 1e-300);
  CK(laplaceppf(0.3, 0, 0.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(laplaceppf(NaN, 0, 1));
}

TEST(laplaceisf) {
  CK(laplaceisf(1e-300, 0, 1), 690.0823807176538, 1e-11, 1e-300);
  CK(laplaceisf(1e-12, 0, 1), 26.937873935368604, 1e-11, 1e-300);
  CK(laplaceisf(0.1, 0, 1), 1.6094379124341003, 1e-11, 1e-300);
  CK(laplaceisf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(laplaceisf(0.7, 0, 1), -0.5108256237659905, 1e-11, 1e-300);
  CK(laplaceisf(0.999, 0, 1), -6.2146080984221905, 1e-11, 1e-300);
  CK(laplaceisf(0.999999999999, 0, 1), -26.937896057333415, 1e-11, 1e-300);
  CK(laplaceisf(0.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(laplaceisf(1.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(laplaceisf(0.01, 1.5, 0.3), 2.673606901628444, 1e-11, 1e-300);
  CK(laplaceisf(0.5, 1.5, 0.3), 1.5, 1e-11, 1e-300);
  CK(laplaceisf(0.97, 1.5, 0.3), 0.6559767849719894, 1e-11, 1e-300);
  CK(laplaceisf(1e-09, -4, 20), 396.6023731277293, 1e-11, 1e-300);
  CK(laplaceisf(0.3, -4, 20), 6.2165124753198135, 1e-11, 1e-300);
  CK(laplaceisf(0.9, -4, 20), -36.18875824868201, 1e-11, 1e-300);
  CK(laplaceisf(0.3, 0, 0.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(laplaceisf(NaN, 0, 1));
}

TEST(laplacestats) {
  { auto r = laplacestats(0, 1); CK(std::get<0>(r), 0.0, 1e-12, 1e-300); CK(std::get<1>(r), 2.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 3.0, 1e-12, 1e-300); }
  { auto r = laplacestats(1.5, 0.3); CK(std::get<0>(r), 1.5, 1e-12, 1e-300); CK(std::get<1>(r), 0.18, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 3.0, 1e-12, 1e-300); }
  { auto r = laplacestats(-4, 20); CK(std::get<0>(r), -4.0, 1e-12, 1e-300); CK(std::get<1>(r), 800.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 3.0, 1e-12, 1e-300); }
  { auto r = laplacestats(0, 0.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = laplacestats(NaN, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(logisticpdf) {
  CK(logisticpdf(-700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(logisticpdf(-40, 0, 1), 4.248354255291589e-18, 1e-12, 1e-300);
  CK(logisticpdf(-3, 0, 1), 0.04517665973091213, 1e-12, 1e-300);
  CK(logisticpdf(0, 0, 1), 0.25, 1e-12, 1e-300);
  CK(logisticpdf(0.5, 0, 1), 0.2350037122015945, 1e-12, 1e-300);
  CK(logisticpdf(8, 0, 1), 0.0003352376707564741, 1e-12, 1e-300);
  CK(logisticpdf(40, 0, 1), 4.248354255291589e-18, 1e-12, 1e-300);
  CK(logisticpdf(700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(logisticpdf(-5, 2, 0.7), 6.485115390850239e-05, 1e-12, 1e-300);
  CK(logisticpdf(1, 2, 0.7), 0.2227831682572396, 1e-12, 1e-300);
  CK(logisticpdf(2, 2, 0.7), 0.35714285714285715, 1e-12, 1e-300);
  CK(logisticpdf(2.5, 2, 0.7), 0.3152000716928338, 1e-12, 1e-300);
  CK(logisticpdf(6, 2, 0.7), 0.00468121809792207, 1e-12, 1e-300);
  CK(logisticpdf(-90, -3, 10), 1.6653032318839375e-05, 1e-12, 1e-300);
  CK(logisticpdf(-3, -3, 10), 0.025, 1e-12, 1e-300);
  CK(logisticpdf(0, -3, 10), 0.024445831169074592, 1e-12, 1e-300);
  CK(logisticpdf(50, -3, 10), 0.0004942132531425952, 1e-12, 1e-300);
  CK(logisticpdf(-700, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(logisticpdf(NaN, 0, 1));
}

TEST(logisticlogpdf) {
  CK(logisticlogpdf(-700, 0, 1), -700.0, 1e-11, 1e-300);
  CK(logisticlogpdf(-40, 0, 1), -40.0, 1e-11, 1e-300);
  CK(logisticlogpdf(-3, 0, 1), -3.097174703147484, 1e-11, 1e-300);
  CK(logisticlogpdf(0, 0, 1), -1.3862943611198906, 1e-11, 1e-300);
  CK(logisticlogpdf(0.5, 0, 1), -1.4481539683602134, 1e-11, 1e-300);
  CK(logisticlogpdf(8, 0, 1), -8.000670812745792, 1e-11, 1e-300);
  CK(logisticlogpdf(40, 0, 1), -40.0, 1e-11, 1e-300);
  CK(logisticlogpdf(700, 0, 1), -700.0, 1e-11, 1e-300);
  CK(logisticlogpdf(-5, 2, 0.7), -9.6434158538597, 1e-11, 1e-300);
  CK(logisticlogpdf(1, 2, 0.7), -1.5015563202045081, 1e-11, 1e-300);
  CK(logisticlogpdf(2, 2, 0.7), -1.0296194171811581, 1e-11, 1e-300);
  CK(logisticlogpdf(2.5, 2, 0.7), -1.1545476935465548, 1e-11, 1e-300);
  CK(logisticlogpdf(6, 2, 0.7), -5.364196925585075, 1e-11, 1e-300);
  CK(logisticlogpdf(-90, -3, 10), -11.002918236868268, 1e-11, 1e-300);
  CK(logisticlogpdf(-3, -3, 10), -3.6888794541139367, 1e-11, 1e-300);
  CK(logisticlogpdf(0, -3, 10), -3.7112955819311, 1e-11, 1e-300);
  CK(logisticlogpdf(50, -3, 10), -7.6125434474027, 1e-11, 1e-300);
  CK(logisticlogpdf(-700, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(logisticlogpdf(NaN, 0, 1));
}

TEST(logisticcdf) {
  CK(logisticcdf(-700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(logisticcdf(-40, 0, 1), 4.24835425529159e-18, 1e-12, 1e-300);
  CK(logisticcdf(-3, 0, 1), 0.04742587317756678, 1e-12, 1e-300);
  CK(logisticcdf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(logisticcdf(0.5, 0, 1), 0.6224593312018546, 1e-12, 1e-300);
  CK(logisticcdf(8, 0, 1), 0.9996646498695336, 1e-12, 1e-300);
  CK(logisticcdf(40, 0, 1), 1.0, 1e-12, 1e-300);
  CK(logisticcdf(700, 0, 1), 1.0, 1e-12, 1e-300);
  CK(logisticcdf(-5, 2, 0.7), 4.5397868702434395e-05, 1e-12, 1e-300);
  CK(logisticcdf(1, 2, 0.7), 0.19332136980230868, 1e-12, 1e-300);
  CK(logisticcdf(2, 2, 0.7), 0.5, 1e-12, 1e-300);
  CK(logisticcdf(2.5, 2, 0.7), 0.6713474534827301, 1e-12, 1e-300);
  CK(logisticcdf(6, 2, 0.7), 0.9967123386140659, 1e-12, 1e-300);
  CK(logisticcdf(-90, -3, 10), 0.00016655806477733606, 1e-12, 1e-300);
  CK(logisticcdf(-3, -3, 10), 0.5, 1e-12, 1e-300);
  CK(logisticcdf(0, -3, 10), 0.574442516811659, 1e-12, 1e-300);
  CK(logisticcdf(50, -3, 10), 0.995033198349943, 1e-12, 1e-300);
  CK(logisticcdf(-700, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(logisticcdf(NaN, 0, 1));
}

TEST(logisticsf) {
  CK(logisticsf(-700, 0, 1), 1.0, 1e-12, 1e-300);
  CK(logisticsf(-40, 0, 1), 1.0, 1e-12, 1e-300);
  CK(logisticsf(-3, 0, 1), 0.9525741268224334, 1e-12, 1e-300);
  CK(logisticsf(0, 0, 1), 0.5, 1e-12, 1e-300);
  CK(logisticsf(0.5, 0, 1), 0.3775406687981454, 1e-12, 1e-300);
  CK(logisticsf(8, 0, 1), 0.0003353501304664781, 1e-12, 1e-300);
  CK(logisticsf(40, 0, 1), 4.24835425529159e-18, 1e-12, 1e-300);
  CK(logisticsf(700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(logisticsf(-5, 2, 0.7), 0.9999546021312976, 1e-12, 1e-300);
  CK(logisticsf(1, 2, 0.7), 0.8066786301976914, 1e-12, 1e-300);
  CK(logisticsf(2, 2, 0.7), 0.5, 1e-12, 1e-300);
  CK(logisticsf(2.5, 2, 0.7), 0.32865254651727005, 1e-12, 1e-300);
  CK(logisticsf(6, 2, 0.7), 0.003287661385934009, 1e-12, 1e-300);
  CK(logisticsf(-90, -3, 10), 0.9998334419352227, 1e-12, 1e-300);
  CK(logisticsf(-3, -3, 10), 0.5, 1e-12, 1e-300);
  CK(logisticsf(0, -3, 10), 0.4255574831883411, 1e-12, 1e-300);
  CK(logisticsf(50, -3, 10), 0.004966801650056961, 1e-12, 1e-300);
  CK(logisticsf(-700, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(logisticsf(NaN, 0, 1));
}

TEST(logisticppf) {
  CK(logisticppf(1e-300, 0, 1), -690.7755278982137, 1e-11, 1e-300);
  CK(logisticppf(1e-12, 0, 1), -27.63102111592755, 1e-11, 1e-300);
  CK(logisticppf(0.1, 0, 1), -2.197224577336219, 1e-11, 1e-300);
  CK(logisticppf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(logisticppf(0.7, 0, 1), 0.8472978603872034, 1e-11, 1e-300);
  CK(logisticppf(0.999, 0, 1), 6.906754778648553, 1e-11, 1e-300);
  CK(logisticppf(0.999999999999, 0, 1), 27.63104323789236, 1e-11, 1e-300);
  CK(logisticppf(0.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(logisticppf(1.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(logisticppf(0.01, 2, 0.7), -1.2165838950942125, 1e-11, 1e-300);
  CK(logisticppf(0.5, 2, 0.7), 2.0, 1e-11, 1e-300);
  CK(logisticppf(0.97, 2, 0.7), 4.43326908288469, 1e-11, 1e-300);
  CK(logisticppf(1e-09, -3, 10), -210.2326583594641, 1e-11, 1e-300);
  CK(logisticppf(0.3, -3, 10), -11.472978603872036, 1e-11, 1e-300);
  CK(logisticppf(0.9, -3, 10), 18.972245773362197, 1e-11, 1e-300);
  CK(logisticppf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(logisticppf(NaN, 0, 1));
}

TEST(logisticisf) {
  CK(logisticisf(1e-300, 0, 1), 690.7755278982137, 1e-11, 1e-300);
  CK(logisticisf(1e-12, 0, 1), 27.63102111592755, 1e-11, 1e-300);
  CK(logisticisf(0.1, 0, 1), 2.197224577336219, 1e-11, 1e-300);
  CK(logisticisf(0.5, 0, 1), 0.0, 1e-11, 1e-300);
  CK(logisticisf(0.7, 0, 1), -0.8472978603872034, 1e-11, 1e-300);
  CK(logisticisf(0.999, 0, 1), -6.906754778648553, 1e-11, 1e-300);
  CK(logisticisf(0.999999999999, 0, 1), -27.63104323789236, 1e-11, 1e-300);
  CK(logisticisf(0.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(logisticisf(1.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(logisticisf(0.01, 2, 0.7), 5.216583895094212, 1e-11, 1e-300);
  CK(logisticisf(0.5, 2, 0.7), 2.0, 1e-11, 1e-300);
  CK(logisticisf(0.97, 2, 0.7), -0.43326908288469035, 1e-11, 1e-300);
  CK(logisticisf(1e-09, -3, 10), 204.2326583594641, 1e-11, 1e-300);
  CK(logisticisf(0.3, -3, 10), 5.472978603872036, 1e-11, 1e-300);
  CK(logisticisf(0.9, -3, 10), -24.972245773362197, 1e-11, 1e-300);
  CK(logisticisf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(logisticisf(NaN, 0, 1));
}

TEST(logisticstats) {
  { auto r = logisticstats(0, 1); CK(std::get<0>(r), 0.0, 1e-12, 1e-300); CK(std::get<1>(r), 3.289868133696453, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 1.2, 1e-12, 1e-300); }
  { auto r = logisticstats(2, 0.7); CK(std::get<0>(r), 2.0, 1e-12, 1e-300); CK(std::get<1>(r), 1.612035385511262, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 1.2, 1e-12, 1e-300); }
  { auto r = logisticstats(-3, 10); CK(std::get<0>(r), -3.0, 1e-12, 1e-300); CK(std::get<1>(r), 328.9868133696453, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 1.2, 1e-12, 1e-300); }
  { auto r = logisticstats(0, -1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = logisticstats(NaN, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(gumbelpdf) {
  CK(gumbelpdf(-3, 0, 1), 3.800542504044357e-08, 1e-12, 1e-300);
  CK(gumbelpdf(-1, 0, 1), 0.1793740787340172, 1e-12, 1e-300);
  CK(gumbelpdf(0, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gumbelpdf(0.5, 0, 1), 0.3307042988904181, 1e-12, 1e-300);
  CK(gumbelpdf(3, 0, 1), 0.04736900967790791, 1e-12, 1e-300);
  CK(gumbelpdf(20, 0, 1), 2.061153618190205e-09, 1e-12, 1e-300);
  CK(gumbelpdf(700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(gumbelpdf(-5, 2, 0.7), 0.0, 1e-12, 1e-300);
  CK(gumbelpdf(1, 2, 0.7), 0.09186019189542396, 1e-12, 1e-300);
  CK(gumbelpdf(2, 2, 0.7), 0.5255420588163462, 1e-12, 1e-300);
  CK(gumbelpdf(2.5, 2, 0.7), 0.4286337604537689, 1e-12, 1e-300);
  CK(gumbelpdf(6, 2, 0.7), 0.004696633628723406, 1e-12, 1e-300);
  CK(gumbelpdf(40, 2, 0.7), 3.7924145098255124e-24, 1e-12, 1e-300);
  CK(gumbelpdf(-60, -3, 10), 4.7754630171663944e-129, 1e-12, 1e-300);
  CK(gumbelpdf(-3, -3, 10), 0.036787944117144235, 1e-12, 1e-300);
  CK(gumbelpdf(0, -3, 10), 0.035316559631200714, 1e-12, 1e-300);
  CK(gumbelpdf(50, -3, 10), 0.0004966739979140962, 1e-12, 1e-300);
  CK(gumbelpdf(300, -3, 10), 6.932297597586055e-15, 1e-12, 1e-300);
  CK(gumbelpdf(-3, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gumbelpdf(NaN, 0, 1));
}

TEST(gumbellogpdf) {
  CK(gumbellogpdf(-3, 0, 1), -17.085536923187668, 1e-11, 1e-300);
  CK(gumbellogpdf(-1, 0, 1), -1.718281828459045, 1e-11, 1e-300);
  CK(gumbellogpdf(0, 0, 1), -1.0, 1e-11, 1e-300);
  CK(gumbellogpdf(0.5, 0, 1), -1.1065306597126334, 1e-11, 1e-300);
  CK(gumbellogpdf(3, 0, 1), -3.049787068367864, 1e-11, 1e-300);
  CK(gumbellogpdf(20, 0, 1), -20.000000002061153, 1e-11, 1e-300);
  CK(gumbellogpdf(700, 0, 1), -700.0, 1e-11, 1e-300);
  CK(gumbellogpdf(-5, 2, 0.7), -22016.10911986278, 1e-11, 1e-300);
  CK(gumbellogpdf(1, 2, 0.7), -2.3874875110879348, 1e-11, 1e-300);
  CK(gumbellogpdf(2, 2, 0.7), -0.6433250560612676, 1e-11, 1e-300);
  CK(gumbellogpdf(2.5, 2, 0.7), -0.847152429903935, 1e-11, 1e-300);
  CK(gumbellogpdf(6, 2, 0.7), -5.360909276102921, 1e-11, 1e-300);
  CK(gumbellogpdf(40, 2, 0.7), -53.92903934177556, 1e-11, 1e-300);
  CK(gumbellogpdf(-60, -3, 10), -295.46998606005434, 1e-11, 1e-300);
  CK(gumbellogpdf(-3, -3, 10), -3.302585092994046, 1e-11, 1e-300);
  CK(gumbellogpdf(0, -3, 10), -3.343403313675764, 1e-11, 1e-300);
  CK(gumbellogpdf(50, -3, 10), -7.607576686900956, 1e-11, 1e-300);
  CK(gumbellogpdf(300, -3, 10), -32.60258509299412, 1e-11, 1e-300);
  CK(gumbellogpdf(-3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gumbellogpdf(NaN, 0, 1));
}

TEST(gumbelcdf) {
  CK(gumbelcdf(-3, 0, 1), 1.8921786948382924e-09, 1e-12, 1e-300);
  CK(gumbelcdf(-1, 0, 1), 0.06598803584531254, 1e-12, 1e-300);
  CK(gumbelcdf(0, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gumbelcdf(0.5, 0, 1), 0.545239211892605, 1e-12, 1e-300);
  CK(gumbelcdf(3, 0, 1), 0.9514319929004534, 1e-12, 1e-300);
  CK(gumbelcdf(20, 0, 1), 0.9999999979388464, 1e-12, 1e-300);
  CK(gumbelcdf(700, 0, 1), 1.0, 1e-12, 1e-300);
  CK(gumbelcdf(-5, 2, 0.7), 0.0, 1e-12, 1e-300);
  CK(gumbelcdf(1, 2, 0.7), 0.015410073136835132, 1e-12, 1e-300);
  CK(gumbelcdf(2, 2, 0.7), 0.36787944117144233, 1e-12, 1e-300);
  CK(gumbelcdf(2.5, 2, 0.7), 0.6129072499962206, 1e-12, 1e-300);
  CK(gumbelcdf(6, 2, 0.7), 0.9967069283377336, 1e-12, 1e-300);
  CK(gumbelcdf(40, 2, 0.7), 1.0, 1e-12, 1e-300);
  CK(gumbelcdf(-60, -3, 10), 1.597853429887048e-130, 1e-12, 1e-300);
  CK(gumbelcdf(-3, -3, 10), 0.36787944117144233, 1e-12, 1e-300);
  CK(gumbelcdf(0, -3, 10), 0.4767236907145941, 1e-12, 1e-300);
  CK(gumbelcdf(50, -3, 10), 0.995020843395363, 1e-12, 1e-300);
  CK(gumbelcdf(300, -3, 10), 0.9999999999999307, 1e-12, 1e-300);
  CK(gumbelcdf(-3, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gumbelcdf(NaN, 0, 1));
}

TEST(gumbelsf) {
  CK(gumbelsf(-3, 0, 1), 0.9999999981078213, 1e-12, 1e-300);
  CK(gumbelsf(-1, 0, 1), 0.9340119641546875, 1e-12, 1e-300);
  CK(gumbelsf(0, 0, 1), 0.6321205588285577, 1e-12, 1e-300);
  CK(gumbelsf(0.5, 0, 1), 0.45476078810739495, 1e-12, 1e-300);
  CK(gumbelsf(3, 0, 1), 0.04856800709954659, 1e-12, 1e-300);
  CK(gumbelsf(20, 0, 1), 2.061153620314381e-09, 1e-12, 1e-300);
  CK(gumbelsf(700, 0, 1), 9.85967654375977e-305, 1e-12, 1e-300);
  CK(gumbelsf(-5, 2, 0.7), 1.0, 1e-12, 1e-300);
  CK(gumbelsf(1, 2, 0.7), 0.9845899268631648, 1e-12, 1e-300);
  CK(gumbelsf(2, 2, 0.7), 0.6321205588285577, 1e-12, 1e-300);
  CK(gumbelsf(2.5, 2, 0.7), 0.3870927500037794, 1e-12, 1e-300);
  CK(gumbelsf(6, 2, 0.7), 0.003293071662266493, 1e-12, 1e-300);
  CK(gumbelsf(40, 2, 0.7), 2.6546901568778585e-24, 1e-12, 1e-300);
  CK(gumbelsf(-60, -3, 10), 1.0, 1e-12, 1e-300);
  CK(gumbelsf(-3, -3, 10), 0.6321205588285577, 1e-12, 1e-300);
  CK(gumbelsf(0, -3, 10), 0.5232763092854059, 1e-12, 1e-300);
  CK(gumbelsf(50, -3, 10), 0.004979156604637014, 1e-12, 1e-300);
  CK(gumbelsf(300, -3, 10), 6.932297597586307e-14, 1e-12, 1e-300);
  CK(gumbelsf(-3, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gumbelsf(NaN, 0, 1));
}

TEST(gumbelppf) {
  CK(gumbelppf(1e-12, 0, 1), -3.318939095035956, 1e-11, 1e-300);
  CK(gumbelppf(0.1, 0, 1), -0.8340324452479557, 1e-11, 1e-300);
  CK(gumbelppf(0.5, 0, 1), 0.36651292058166435, 1e-11, 1e-300);
  CK(gumbelppf(0.7, 0, 1), 1.0309304331587228, 1e-11, 1e-300);
  CK(gumbelppf(0.999, 0, 1), 6.907255070523716, 1e-11, 1e-300);
  CK(gumbelppf(0.999999999999, 0, 1), 27.631043237892857, 1e-11, 1e-300);
  CK(gumbelppf(0.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(gumbelppf(1.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(gumbelppf(0.01, 2, 0.7), 0.9309742619344692, 1e-11, 1e-300);
  CK(gumbelppf(0.5, 2, 0.7), 2.2565590444071653, 1e-11, 1e-300);
  CK(gumbelppf(0.97, 2, 0.7), 4.4439568650586505, 1e-11, 1e-300);
  CK(gumbelppf(1e-09, -3, 10), -33.31257022584175, 1e-11, 1e-300);
  CK(gumbelppf(0.3, -3, 10), -4.856267588623657, 1e-11, 1e-300);
  CK(gumbelppf(0.9, -3, 10), 19.503673273124456, 1e-11, 1e-300);
  CK(gumbelppf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gumbelppf(NaN, 0, 1));
}

TEST(gumbelisf) {
  CK(gumbelisf(1e-12, 0, 1), 27.63102111592805, 1e-11, 1e-300);
  CK(gumbelisf(0.1, 0, 1), 2.2503673273124454, 1e-11, 1e-300);
  CK(gumbelisf(0.5, 0, 1), 0.36651292058166435, 1e-11, 1e-300);
  CK(gumbelisf(0.7, 0, 1), -0.18562675886236557, 1e-11, 1e-300);
  CK(gumbelisf(0.999, 0, 1), -1.9326447339160653, 1e-11, 1e-300);
  CK(gumbelisf(0.999999999999, 0, 1), -3.3189398956562393, 1e-11, 1e-300);
  CK(gumbelisf(0.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(gumbelisf(1.0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(gumbelisf(0.01, 2, 0.7), 5.220104458743606, 1e-11, 1e-300);
  CK(gumbelisf(0.5, 2, 0.7), 2.2565590444071653, 1e-11, 1e-300);
  CK(gumbelisf(0.97, 2, 0.7), 1.1217555697998982, 1e-11, 1e-300);
  CK(gumbelisf(1e-09, -3, 10), 204.23265836446413, 1e-11, 1e-300);
  CK(gumbelisf(0.3, -3, 10), 7.30930433158723, 1e-11, 1e-300);
  CK(gumbelisf(0.9, -3, 10), -11.34032445247956, 1e-11, 1e-300);
  CK(gumbelisf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gumbelisf(NaN, 0, 1));
}

TEST(gumbelstats) {
  { auto r = gumbelstats(0, 1); CK(std::get<0>(r), 0.5772156649015329, 1e-12, 1e-300); CK(std::get<1>(r), 1.6449340668482264, 1e-12, 1e-300); CK(std::get<2>(r), 1.1395470994046486, 1e-12, 1e-300); CK(std::get<3>(r), 2.4, 1e-12, 1e-300); }
  { auto r = gumbelstats(2, 0.7); CK(std::get<0>(r), 2.404050965431073, 1e-12, 1e-300); CK(std::get<1>(r), 0.806017692755631, 1e-12, 1e-300); CK(std::get<2>(r), 1.1395470994046486, 1e-12, 1e-300); CK(std::get<3>(r), 2.4, 1e-12, 1e-300); }
  { auto r = gumbelstats(-3, 10); CK(std::get<0>(r), 2.7721566490153284, 1e-12, 1e-300); CK(std::get<1>(r), 164.49340668482265, 1e-12, 1e-300); CK(std::get<2>(r), 1.1395470994046486, 1e-12, 1e-300); CK(std::get<3>(r), 2.4, 1e-12, 1e-300); }
  { auto r = gumbelstats(0, -1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = gumbelstats(NaN, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(paretopdf) {
  CK(paretopdf(0.5, 1, 3), 0.0, 1e-12, 1e-300);
  CK(paretopdf(1, 1, 3), 3.0, 1e-12, 1e-300);
  CK(paretopdf(1.5, 1, 3), 0.5925925925925926, 1e-12, 1e-300);
  CK(paretopdf(4, 1, 3), 0.01171875, 1e-12, 1e-300);
  CK(paretopdf(100, 1, 3), 3.0000000000000004e-08, 1e-12, 1e-300);
  CK(paretopdf(100000000.0, 1, 3), 3e-32, 1e-12, 1e-300);
  CK(paretopdf(2, 2.5, 1.2), 0.0, 1e-12, 1e-300);
  CK(paretopdf(2.5, 2.5, 1.2), 0.48, 1e-12, 1e-300);
  CK(paretopdf(3, 2.5, 1.2), 0.3213975013342091, 1e-12, 1e-300);
  CK(paretopdf(10, 2.5, 1.2), 0.022735748497655965, 1e-12, 1e-300);
  CK(paretopdf(1000.0, 2.5, 1.2), 9.051264504817735e-07, 1e-12, 1e-300);
  CK(paretopdf(1e+30, 2.5, 1.2), 3.603373301944249e-66, 1e-12, 1e-300);
  CK(paretopdf(0.005, 0.01, 10), 0.0, 1e-12, 1e-300);
  CK(paretopdf(0.01, 0.01, 10), 1000.0, 1e-12, 1e-300);
  CK(paretopdf(0.011, 0.01, 10), 350.493899481393, 1e-12, 1e-300);
  CK(paretopdf(0.02, 0.01, 10), 0.48828125, 1e-12, 1e-300);
  CK(paretopdf(0.1, 0.01, 10), 9.999999999999999e-09, 1e-12, 1e-300);
  CK(paretopdf(0.5, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(paretopdf(NaN, 1, 3));
}

TEST(paretologpdf) {
  CK(paretologpdf(0.5, 1, 3), -Inf, 1e-11, 1e-300);
  CK(paretologpdf(1, 1, 3), 1.0986122886681098, 1e-11, 1e-300);
  CK(paretologpdf(1.5, 1, 3), -0.5232481437645479, 1e-11, 1e-300);
  CK(paretologpdf(4, 1, 3), -4.446565155811453, 1e-11, 1e-300);
  CK(paretologpdf(100, 1, 3), -17.322068455284256, 1e-11, 1e-300);
  CK(paretologpdf(100000000.0, 1, 3), -72.58411068714135, 1e-11, 1e-300);
  CK(paretologpdf(2, 2.5, 1.2), -Inf, 1e-11, 1e-300);
  CK(paretologpdf(2.5, 2.5, 1.2), -0.7339691750802005, 1e-11, 1e-300);
  CK(paretologpdf(3, 2.5, 1.2), -1.1350766000269008, 1e-11, 1e-300);
  CK(paretologpdf(10, 2.5, 1.2), -3.78381676954396, 1e-11, 1e-300);
  CK(paretologpdf(1000.0, 2.5, 1.2), -13.915191178717762, 1e-11, 1e-300);
  CK(paretologpdf(1e+30, 2.5, 1.2), -150.68874570256406, 1e-11, 1e-300);
  CK(paretologpdf(0.005, 0.01, 10), -Inf, 1e-11, 1e-300);
  CK(paretologpdf(0.01, 0.01, 10), 6.907755278982137, 1e-11, 1e-300);
  CK(paretologpdf(0.011, 0.01, 10), 5.859343301134564, 1e-11, 1e-300);
  CK(paretologpdf(0.02, 0.01, 10), -0.7168637071772617, 1e-11, 1e-300);
  CK(paretologpdf(0.1, 0.01, 10), -18.420680743952367, 1e-11, 1e-300);
  CK(paretologpdf(0.5, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(paretologpdf(NaN, 1, 3));
}

TEST(paretocdf) {
  CK(paretocdf(0.5, 1, 3), 0.0, 1e-12, 1e-300);
  CK(paretocdf(1, 1, 3), 0.0, 1e-12, 1e-300);
  CK(paretocdf(1.5, 1, 3), 0.7037037037037037, 1e-12, 1e-300);
  CK(paretocdf(4, 1, 3), 0.984375, 1e-12, 1e-300);
  CK(paretocdf(100, 1, 3), 0.999999, 1e-12, 1e-300);
  CK(paretocdf(100000000.0, 1, 3), 1.0, 1e-12, 1e-300);
  CK(paretocdf(2, 2.5, 1.2), 0.0, 1e-12, 1e-300);
  CK(paretocdf(2.5, 2.5, 1.2), 0.0, 1e-12, 1e-300);
  CK(paretocdf(3, 2.5, 1.2), 0.19650624666447725, 1e-12, 1e-300);
  CK(paretocdf(10, 2.5, 1.2), 0.8105354291862003, 1e-12, 1e-300);
  CK(paretocdf(1000.0, 2.5, 1.2), 0.9992457279579319, 1e-12, 1e-300);
  CK(paretocdf(1e+30, 2.5, 1.2), 1.0, 1e-12, 1e-300);
  CK(paretocdf(0.005, 0.01, 10), 0.0, 1e-12, 1e-300);
  CK(paretocdf(0.01, 0.01, 10), 0.0, 1e-12, 1e-300);
  CK(paretocdf(0.011, 0.01, 10), 0.6144567105704678, 1e-12, 1e-300);
  CK(paretocdf(0.02, 0.01, 10), 0.9990234375, 1e-12, 1e-300);
  CK(paretocdf(0.1, 0.01, 10), 0.9999999999, 1e-12, 1e-300);
  CK(paretocdf(0.5, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(paretocdf(NaN, 1, 3));
}

TEST(paretosf) {
  CK(paretosf(0.5, 1, 3), 1.0, 1e-12, 1e-300);
  CK(paretosf(1, 1, 3), 1.0, 1e-12, 1e-300);
  CK(paretosf(1.5, 1, 3), 0.2962962962962963, 1e-12, 1e-300);
  CK(paretosf(4, 1, 3), 0.015625, 1e-12, 1e-300);
  CK(paretosf(100, 1, 3), 1e-06, 1e-12, 1e-300);
  CK(paretosf(100000000.0, 1, 3), 1e-24, 1e-12, 1e-300);
  CK(paretosf(2, 2.5, 1.2), 1.0, 1e-12, 1e-300);
  CK(paretosf(2.5, 2.5, 1.2), 1.0, 1e-12, 1e-300);
  CK(paretosf(3, 2.5, 1.2), 0.8034937533355228, 1e-12, 1e-300);
  CK(paretosf(10, 2.5, 1.2), 0.18946457081379978, 1e-12, 1e-300);
  CK(paretosf(1000.0, 2.5, 1.2), 0.0007542720420681456, 1e-12, 1e-300);
  CK(paretosf(1e+30, 2.5, 1.2), 3.002811084953587e-36, 1e-12, 1e-300);
  CK(paretosf(0.005, 0.01, 10), 1.0, 1e-12, 1e-300);
  CK(paretosf(0.01, 0.01, 10), 1.0, 1e-12, 1e-300);
  CK(paretosf(0.011, 0.01, 10), 0.3855432894295322, 1e-12, 1e-300);
  CK(paretosf(0.02, 0.01, 10), 0.0009765625, 1e-12, 1e-300);
  CK(paretosf(0.1, 0.01, 10), 1e-10, 1e-12, 1e-300);
  CK(paretosf(0.5, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(paretosf(NaN, 1, 3));
}

TEST(paretoppf) {
  CK(paretoppf(1e-12, 1, 3), 1.0000000000003333, 1e-11, 1e-300);
  CK(paretoppf(0.2, 1, 3), 1.077217345015942, 1e-11, 1e-300);
  CK(paretoppf(0.5, 1, 3), 1.2599210498948732, 1e-11, 1e-300);
  CK(paretoppf(0.99, 1, 3), 4.6415888336127775, 1e-11, 1e-300);
  CK(paretoppf(0.999999999999, 1, 3), 10000.073740154576, 1e-11, 1e-300);
  CK(paretoppf(0.0, 1, 3), 1.0, 1e-11, 1e-300);
  CK(paretoppf(1.0, 1, 3), Inf, 1e-11, 1e-300);
  CK(paretoppf(0.01, 2.5, 1.2), 2.5210261266355793, 1e-11, 1e-300);
  CK(paretoppf(0.5, 2.5, 1.2), 4.454493590701697, 1e-11, 1e-300);
  CK(paretoppf(0.97, 2.5, 1.2), 46.45212967514884, 1e-11, 1e-300);
  CK(paretoppf(1e-09, 0.01, 10), 0.010000000001, 1e-11, 1e-300);
  CK(paretoppf(0.3, 0.01, 10), 0.010363112099103143, 1e-11, 1e-300);
  CK(paretoppf(0.9, 0.01, 10), 0.012589254117941673, 1e-11, 1e-300);
  CK(paretoppf(0.3, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(paretoppf(NaN, 1, 3));
}

TEST(paretoisf) {
  CK(paretoisf(1e-12, 1, 3), 9999.999999999995, 1e-11, 1e-300);
  CK(paretoisf(0.2, 1, 3), 1.7099759466766968, 1e-11, 1e-300);
  CK(paretoisf(0.5, 1, 3), 1.2599210498948732, 1e-11, 1e-300);
  CK(paretoisf(0.99, 1, 3), 1.0033557298479858, 1e-11, 1e-300);
  CK(paretoisf(0.999999999999, 1, 3), 1.0000000000003333, 1e-11, 1e-300);
  CK(paretoisf(0.0, 1, 3), Inf, 1e-11, 1e-300);
  CK(paretoisf(1.0, 1, 3), 1.0, 1e-11, 1e-300);
  CK(paretoisf(0.01, 2.5, 1.2), 116.03972084031949, 1e-11, 1e-300);
  CK(paretoisf(0.5, 2.5, 1.2), 4.454493590701697, 1e-11, 1e-300);
  CK(paretoisf(0.97, 2.5, 1.2), 2.564268889803611, 1e-11, 1e-300);
  CK(paretoisf(1e-09, 0.01, 10), 0.07943282347242817, 1e-11, 1e-300);
  CK(paretoisf(0.3, 0.01, 10), 0.011279448730054993, 1e-11, 1e-300);
  CK(paretoisf(0.9, 0.01, 10), 0.010105917512032913, 1e-11, 1e-300);
  CK(paretoisf(0.3, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(paretoisf(NaN, 1, 3));
}

TEST(paretostats) {
  { auto r = paretostats(1, 3); CK(std::get<0>(r), 1.5, 1e-12, 1e-300); CK(std::get<1>(r), 0.75, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = paretostats(2.5, 1.2); CK(std::get<0>(r), 15.000000000000002, 1e-12, 1e-300); CK(std::get<1>(r), Inf, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = paretostats(0.01, 10); CK(std::get<0>(r), 0.011111111111111112, 1e-12, 1e-300); CK(std::get<1>(r), 1.5432098765432098e-06, 1e-12, 1e-300); CK(std::get<2>(r), 2.8110568859997356, 1e-12, 1e-300); CK(std::get<3>(r), 14.82857142857143, 1e-12, 1e-300); }
  { auto r = paretostats(-1, 2); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = paretostats(NaN, 3); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(rayleighpdf) {
  CK(rayleighpdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighpdf(0, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighpdf(0.5, 1), 0.4412484512922977, 1e-12, 1e-300);
  CK(rayleighpdf(1, 1), 0.6065306597126334, 1e-12, 1e-300);
  CK(rayleighpdf(3, 1), 0.03332698961472693, 1e-12, 1e-300);
  CK(rayleighpdf(12, 1), 6.456223392025375e-31, 1e-12, 1e-300);
  CK(rayleighpdf(40, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighpdf(0, 2.5), 0.0, 1e-12, 1e-300);
  CK(rayleighpdf(1, 2.5), 0.14769861542186175, 1e-12, 1e-300);
  CK(rayleighpdf(2.5, 2.5), 0.24261226388505336, 1e-12, 1e-300);
  CK(rayleighpdf(6, 2.5), 0.05388937232076837, 1e-12, 1e-300);
  CK(rayleighpdf(30, 2.5), 2.58248935681015e-31, 1e-12, 1e-300);
  CK(rayleighpdf(0.001, 0.01), 9.950124791926825, 1e-12, 1e-300);
  CK(rayleighpdf(0.01, 0.01), 60.65306597126334, 1e-12, 1e-300);
  CK(rayleighpdf(0.05, 0.01), 0.001863326586039334, 1e-12, 1e-300);
  CK(rayleighpdf(0.2, 0.01), 2.767793053473454e-84, 1e-12, 1e-300);
  CK(rayleighpdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(rayleighpdf(NaN, 1));
}

TEST(rayleighcdf) {
  CK(rayleighcdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighcdf(0, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighcdf(0.5, 1), 0.1175030974154046, 1e-12, 1e-300);
  CK(rayleighcdf(1, 1), 0.3934693402873666, 1e-12, 1e-300);
  CK(rayleighcdf(3, 1), 0.9888910034617577, 1e-12, 1e-300);
  CK(rayleighcdf(12, 1), 1.0, 1e-12, 1e-300);
  CK(rayleighcdf(40, 1), 1.0, 1e-12, 1e-300);
  CK(rayleighcdf(0, 2.5), 0.0, 1e-12, 1e-300);
  CK(rayleighcdf(1, 2.5), 0.07688365361336426, 1e-12, 1e-300);
  CK(rayleighcdf(2.5, 2.5), 0.3934693402873666, 1e-12, 1e-300);
  CK(rayleighcdf(6, 2.5), 0.9438652371658662, 1e-12, 1e-300);
  CK(rayleighcdf(30, 2.5), 1.0, 1e-12, 1e-300);
  CK(rayleighcdf(0.001, 0.01), 0.004987520807317687, 1e-12, 1e-300);
  CK(rayleighcdf(0.01, 0.01), 0.3934693402873666, 1e-12, 1e-300);
  CK(rayleighcdf(0.05, 0.01), 0.999996273346828, 1e-12, 1e-300);
  CK(rayleighcdf(0.2, 0.01), 1.0, 1e-12, 1e-300);
  CK(rayleighcdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(rayleighcdf(NaN, 1));
}

TEST(rayleighsf) {
  CK(rayleighsf(-1, 1), 1.0, 1e-12, 1e-300);
  CK(rayleighsf(0, 1), 1.0, 1e-12, 1e-300);
  CK(rayleighsf(0.5, 1), 0.8824969025845955, 1e-12, 1e-300);
  CK(rayleighsf(1, 1), 0.6065306597126334, 1e-12, 1e-300);
  CK(rayleighsf(3, 1), 0.011108996538242306, 1e-12, 1e-300);
  CK(rayleighsf(12, 1), 5.380186160021138e-32, 1e-12, 1e-300);
  CK(rayleighsf(40, 1), 0.0, 1e-12, 1e-300);
  CK(rayleighsf(0, 2.5), 1.0, 1e-12, 1e-300);
  CK(rayleighsf(1, 2.5), 0.9231163463866358, 1e-12, 1e-300);
  CK(rayleighsf(2.5, 2.5), 0.6065306597126334, 1e-12, 1e-300);
  CK(rayleighsf(6, 2.5), 0.056134762834133725, 1e-12, 1e-300);
  CK(rayleighsf(30, 2.5), 5.380186160021138e-32, 1e-12, 1e-300);
  CK(rayleighsf(0.001, 0.01), 0.9950124791926823, 1e-12, 1e-300);
  CK(rayleighsf(0.01, 0.01), 0.6065306597126334, 1e-12, 1e-300);
  CK(rayleighsf(0.05, 0.01), 3.726653172078671e-06, 1e-12, 1e-300);
  CK(rayleighsf(0.2, 0.01), 1.3838965267367376e-87, 1e-12, 1e-300);
  CK(rayleighsf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(rayleighsf(NaN, 1));
}

TEST(rayleighppf) {
  CK(rayleighppf(1e-12, 1), 1.4142135623734486e-06, 1e-11, 1e-300);
  CK(rayleighppf(0.2, 1), 0.6680472308365776, 1e-11, 1e-300);
  CK(rayleighppf(0.5, 1), 1.1774100225154747, 1e-11, 1e-300);
  CK(rayleighppf(0.99, 1), 3.0348542587702925, 1e-11, 1e-300);
  CK(rayleighppf(0.999999999999, 1), 7.433847353543569, 1e-11, 1e-300);
  CK(rayleighppf(0.0, 1), 0.0, 1e-11, 1e-300);
  CK(rayleighppf(1.0, 1), Inf, 1e-11, 1e-300);
  CK(rayleighppf(0.01, 2.5), 0.35444209423933837, 1e-11, 1e-300);
  CK(rayleighppf(0.5, 2.5), 2.9435250562886868, 1e-11, 1e-300);
  CK(rayleighppf(0.97, 2.5), 6.620572008255764, 1e-11, 1e-300);
  CK(rayleighppf(1e-09, 0.01), 4.4721359561176135e-07, 1e-11, 1e-300);
  CK(rayleighppf(0.3, 0.01), 0.008446004309005916, 1e-11, 1e-300);
  CK(rayleighppf(0.9, 0.01), 0.021459660262893473, 1e-11, 1e-300);
  CK(rayleighppf(0.3, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(rayleighppf(NaN, 1));
}

TEST(rayleighisf) {
  CK(rayleighisf(1e-12, 1), 7.4338443776996765, 1e-11, 1e-300);
  CK(rayleighisf(0.2, 1), 1.7941225779941015, 1e-11, 1e-300);
  CK(rayleighisf(0.5, 1), 1.1774100225154747, 1e-11, 1e-300);
  CK(rayleighisf(0.99, 1), 0.1417768376957354, 1e-11, 1e-300);
  CK(rayleighisf(0.999999999999, 1), 1.414197919868629e-06, 1e-11, 1e-300);
  CK(rayleighisf(0.0, 1), Inf, 1e-11, 1e-300);
  CK(rayleighisf(1.0, 1), 0.0, 1e-11, 1e-300);
  CK(rayleighisf(0.01, 2.5), 7.587135646925731, 1e-11, 1e-300);
  CK(rayleighisf(0.5, 2.5), 2.9435250562886868, 1e-11, 1e-300);
  CK(rayleighisf(0.97, 2.5), 0.6170414034397183, 1e-11, 1e-300);
  CK(rayleighisf(1e-09, 0.01), 0.06437898078868041, 1e-11, 1e-300);
  CK(rayleighisf(0.3, 0.01), 0.015517556536555207, 1e-11, 1e-300);
  CK(rayleighisf(0.9, 0.01), 0.0045904360502642075, 1e-11, 1e-300);
  CK(rayleighisf(0.3, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(rayleighisf(NaN, 1));
}

TEST(rayleighstats) {
  { auto r = rayleighstats(1); CK(std::get<0>(r), 1.2533141373155001, 1e-12, 1e-300); CK(std::get<1>(r), 0.42920367320510344, 1e-12, 1e-300); CK(std::get<2>(r), 0.6311106578189364, 1e-12, 1e-300); CK(std::get<3>(r), 0.24508930068763846, 1e-12, 1e-300); }
  { auto r = rayleighstats(2.5); CK(std::get<0>(r), 3.13328534328875, 1e-12, 1e-300); CK(std::get<1>(r), 2.6825229575318965, 1e-12, 1e-300); CK(std::get<2>(r), 0.6311106578189364, 1e-12, 1e-300); CK(std::get<3>(r), 0.24508930068763846, 1e-12, 1e-300); }
  { auto r = rayleighstats(0.01); CK(std::get<0>(r), 0.012533141373155001, 1e-12, 1e-300); CK(std::get<1>(r), 4.292036732051034e-05, 1e-12, 1e-300); CK(std::get<2>(r), 0.6311106578189364, 1e-12, 1e-300); CK(std::get<3>(r), 0.24508930068763846, 1e-12, 1e-300); }
  { auto r = rayleighstats(-1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = rayleighstats(NaN); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(triangularpdf) {
  CK(triangularpdf(-1, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(0, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(0.1, 0, 0.3, 1), 0.6666666666666667, 1e-12, 1e-300);
  CK(triangularpdf(0.3, 0, 0.3, 1), 2.0, 1e-12, 1e-300);
  CK(triangularpdf(0.8, 0, 0.3, 1), 0.5714285714285713, 1e-12, 1e-300);
  CK(triangularpdf(1, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(2, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(-2, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(-1, -2, 1, 5), 0.09523809523809523, 1e-12, 1e-300);
  CK(triangularpdf(1, -2, 1, 5), 0.2857142857142857, 1e-12, 1e-300);
  CK(triangularpdf(3, -2, 1, 5), 0.14285714285714285, 1e-12, 1e-300);
  CK(triangularpdf(5, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(9, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(0, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(1, 1, 1, 4), 0.6666666666666666, 1e-12, 1e-300);
  CK(triangularpdf(1.5, 1, 1, 4), 0.5555555555555556, 1e-12, 1e-300);
  CK(triangularpdf(3.9, 1, 1, 4), 0.022222222222222216, 1e-12, 1e-300);
  CK(triangularpdf(4, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(5, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(1.5, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(2, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(3.7, 2, 5, 5), 0.3777777777777778, 1e-12, 1e-300);
  CK(triangularpdf(5, 2, 5, 5), 0.6666666666666666, 1e-12, 1e-300);
  CK(triangularpdf(6, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularpdf(-1, 5, 2, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(triangularpdf(NaN, 0, 0.3, 1));
}

TEST(triangularcdf) {
  CK(triangularcdf(-1, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(0, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(0.1, 0, 0.3, 1), 0.03333333333333334, 1e-12, 1e-300);
  CK(triangularcdf(0.3, 0, 0.3, 1), 0.30000000000000004, 1e-12, 1e-300);
  CK(triangularcdf(0.8, 0, 0.3, 1), 0.9428571428571428, 1e-12, 1e-300);
  CK(triangularcdf(1, 0, 0.3, 1), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(2, 0, 0.3, 1), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(-2, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(-1, -2, 1, 5), 0.047619047619047616, 1e-12, 1e-300);
  CK(triangularcdf(1, -2, 1, 5), 0.4285714285714286, 1e-12, 1e-300);
  CK(triangularcdf(3, -2, 1, 5), 0.8571428571428573, 1e-12, 1e-300);
  CK(triangularcdf(5, -2, 1, 5), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(9, -2, 1, 5), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(0, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(1, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(1.5, 1, 1, 4), 0.3055555555555555, 1e-12, 1e-300);
  CK(triangularcdf(3.9, 1, 1, 4), 0.9988888888888889, 1e-12, 1e-300);
  CK(triangularcdf(4, 1, 1, 4), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(5, 1, 1, 4), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(1.5, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(2, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularcdf(3.7, 2, 5, 5), 0.32111111111111124, 1e-12, 1e-300);
  CK(triangularcdf(5, 2, 5, 5), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(6, 2, 5, 5), 1.0, 1e-12, 1e-300);
  CK(triangularcdf(-1, 5, 2, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(triangularcdf(NaN, 0, 0.3, 1));
}

TEST(triangularsf) {
  CK(triangularsf(-1, 0, 0.3, 1), 1.0, 1e-12, 1e-300);
  CK(triangularsf(0, 0, 0.3, 1), 1.0, 1e-12, 1e-300);
  CK(triangularsf(0.1, 0, 0.3, 1), 0.9666666666666667, 1e-12, 1e-300);
  CK(triangularsf(0.3, 0, 0.3, 1), 0.7, 1e-12, 1e-300);
  CK(triangularsf(0.8, 0, 0.3, 1), 0.05714285714285716, 1e-12, 1e-300);
  CK(triangularsf(1, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularsf(2, 0, 0.3, 1), 0.0, 1e-12, 1e-300);
  CK(triangularsf(-2, -2, 1, 5), 1.0, 1e-12, 1e-300);
  CK(triangularsf(-1, -2, 1, 5), 0.9523809523809523, 1e-12, 1e-300);
  CK(triangularsf(1, -2, 1, 5), 0.5714285714285714, 1e-12, 1e-300);
  CK(triangularsf(3, -2, 1, 5), 0.14285714285714268, 1e-12, 1e-300);
  CK(triangularsf(5, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularsf(9, -2, 1, 5), 0.0, 1e-12, 1e-300);
  CK(triangularsf(0, 1, 1, 4), 1.0, 1e-12, 1e-300);
  CK(triangularsf(1, 1, 1, 4), 1.0, 1e-12, 1e-300);
  CK(triangularsf(1.5, 1, 1, 4), 0.6944444444444444, 1e-12, 1e-300);
  CK(triangularsf(3.9, 1, 1, 4), 0.0011111111111110628, 1e-12, 1e-300);
  CK(triangularsf(4, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularsf(5, 1, 1, 4), 0.0, 1e-12, 1e-300);
  CK(triangularsf(1.5, 2, 5, 5), 1.0, 1e-12, 1e-300);
  CK(triangularsf(2, 2, 5, 5), 1.0, 1e-12, 1e-300);
  CK(triangularsf(3.7, 2, 5, 5), 0.6788888888888888, 1e-12, 1e-300);
  CK(triangularsf(5, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularsf(6, 2, 5, 5), 0.0, 1e-12, 1e-300);
  CK(triangularsf(-1, 5, 2, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(triangularsf(NaN, 0, 0.3, 1));
}

TEST(triangularppf) {
  CK(triangularppf(1e-12, 0, 0.3, 1), 5.47722557505166e-07, 1e-11, 1e-300);
  CK(triangularppf(0.2, 0, 0.3, 1), 0.2449489742783178, 1e-11, 1e-300);
  CK(triangularppf(0.3, 0, 0.3, 1), 0.30000000000000004, 1e-11, 1e-300);
  CK(triangularppf(0.5, 0, 0.3, 1), 0.4083920216900384, 1e-11, 1e-300);
  CK(triangularppf(0.99, 0, 0.3, 1), 0.9163339973465924, 1e-11, 1e-300);
  CK(triangularppf(0.0, 0, 0.3, 1), 0.0, 1e-11, 1e-300);
  CK(triangularppf(1.0, 0, 0.3, 1), 1.0, 1e-11, 1e-300);
  CK(triangularppf(0.01, -2, 1, 5), -1.541742430504416, 1e-11, 1e-300);
  CK(triangularppf(0.5, -2, 1, 5), 1.2583426132260582, 1e-11, 1e-300);
  CK(triangularppf(0.97, -2, 1, 5), 4.083484861008832, 1e-11, 1e-300);
  CK(triangularppf(0.2, 1, 1, 4), 1.3167184270002523, 1e-11, 1e-300);
  CK(triangularppf(0.9, 1, 1, 4), 3.0513167019494865, 1e-11, 1e-300);
  CK(triangularppf(0.1, 2, 5, 5), 2.948683298050514, 1e-11, 1e-300);
  CK(triangularppf(0.6, 2, 5, 5), 4.32379000772445, 1e-11, 1e-300);
  CK(triangularppf(0.3, 5, 2, 1), NaN, 1e-11, 1e-300);
  CHECK_NAN(triangularppf(NaN, 0, 0.3, 1));
}

TEST(triangularstats) {
  { auto r = triangularstats(0, 0.3, 1); CK(std::get<0>(r), 0.43333333333333335, 1e-12, 1e-300); CK(std::get<1>(r), 0.04388888888888889, 1e-12, 1e-300); CK(std::get<2>(r), 0.3560874122589092, 1e-12, 1e-300); CK(std::get<3>(r), -0.6, 1e-12, 1e-300); }
  { auto r = triangularstats(-2, 1, 5); CK(std::get<0>(r), 1.3333333333333335, 1e-12, 1e-300); CK(std::get<1>(r), 2.0555555555555554, 1e-12, 1e-300); CK(std::get<2>(r), 0.1382404352629203, 1e-12, 1e-300); CK(std::get<3>(r), -0.6, 1e-12, 1e-300); }
  { auto r = triangularstats(1, 1, 4); CK(std::get<0>(r), 2.0, 1e-12, 1e-300); CK(std::get<1>(r), 0.5, 1e-12, 1e-300); CK(std::get<2>(r), 0.565685424949238, 1e-12, 1e-300); CK(std::get<3>(r), -0.6, 1e-12, 1e-300); }
  { auto r = triangularstats(2, 5, 5); CK(std::get<0>(r), 4.0, 1e-12, 1e-300); CK(std::get<1>(r), 0.5, 1e-12, 1e-300); CK(std::get<2>(r), -0.565685424949238, 1e-12, 1e-300); CK(std::get<3>(r), -0.6, 1e-12, 1e-300); }
  { auto r = triangularstats(5, 2, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = triangularstats(NaN, 0.3, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(gevpdf) {
  CK(gevpdf(-6, 0.2, 0, 1), 0.0, 1e-12, 1e-300);
  CK(gevpdf(-5, 0.2, 0, 1), 0.0, 1e-12, 1e-300);
  CK(gevpdf(-2, 0.2, 0, 1), 5.5722387492778546e-05, 1e-12, 1e-300);
  CK(gevpdf(0, 0.2, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gevpdf(1, 0.2, 0, 1), 0.22406772865086308, 1e-12, 1e-300);
  CK(gevpdf(5, 0.2, 0, 1), 0.015144269288692882, 1e-12, 1e-300);
  CK(gevpdf(40, 0.2, 0, 1), 1.881644557073295e-06, 1e-12, 1e-300);
  CK(gevpdf(10000.0, 0.2, 0, 1), 1.557820692199798e-20, 1e-12, 1e-300);
  CK(gevpdf(-3, -0.3, 1, 2), 0.012435714955776233, 1e-12, 1e-300);
  CK(gevpdf(-1, -0.3, 1, 2), 0.08384762957934955, 1e-12, 1e-300);
  CK(gevpdf(0, -0.3, 1, 2), 0.1407963398662056, 1e-12, 1e-300);
  CK(gevpdf(1.5, -0.3, 1, 2), 0.19277956729837142, 1e-12, 1e-300);
  CK(gevpdf(3, -0.3, 1, 2), 0.16042322672492856, 1e-12, 1e-300);
  CK(gevpdf(4, -0.3, 1, 2), 0.10813068265987313, 1e-12, 1e-300);
  CK(gevpdf(5, -0.3, 1, 2), 0.05622945823944346, 1e-12, 1e-300);
  CK(gevpdf(9, -0.3, 1, 2), 0.0, 1e-12, 1e-300);
  CK(gevpdf(-4, 0, 0, 1), 1.0604803997042797e-22, 1e-12, 1e-300);
  CK(gevpdf(-1, 0, 0, 1), 0.1793740787340172, 1e-12, 1e-300);
  CK(gevpdf(0, 0, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gevpdf(1, 0, 0, 1), 0.2546463800435825, 1e-12, 1e-300);
  CK(gevpdf(6, 0, 0, 1), 0.0024726155730149077, 1e-12, 1e-300);
  CK(gevpdf(-3, 0.3, -1, 0.5), 0.0, 1e-12, 1e-300);
  CK(gevpdf(-1.5, 0.3, -1, 0.5), 0.3517681753758029, 1e-12, 1e-300);
  CK(gevpdf(-1, 0.3, -1, 0.5), 0.7357588823428847, 1e-12, 1e-300);
  CK(gevpdf(0, 0.3, -1, 0.5), 0.21176618560983837, 1e-12, 1e-300);
  CK(gevpdf(4, 0.3, -1, 0.5), 0.004873360603771053, 1e-12, 1e-300);
  CK(gevpdf(1000.0, 0.3, -1, 0.5), 1.8086841908410503e-12, 1e-12, 1e-300);
  CK(gevpdf(-6, 0.1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gevpdf(NaN, 0.2, 0, 1));
}

TEST(gevlogpdf) {
  CK(gevlogpdf(-6, 0.2, 0, 1), -Inf, 1e-11, 1e-300);
  CK(gevlogpdf(-5, 0.2, 0, 1), -Inf, 1e-11, 1e-300);
  CK(gevlogpdf(-2, 0.2, 0, 1), -9.795128561930804, 1e-11, 1e-300);
  CK(gevlogpdf(0, 0.2, 0, 1), -1.0, 1e-11, 1e-300);
  CK(gevlogpdf(1, 0.2, 0, 1), -1.4958069127801887, 1e-11, 1e-300);
  CK(gevlogpdf(5, 0.2, 0, 1), -4.1901330833596715, 1e-11, 1e-300);
  CK(gevlogpdf(40, 0.2, 0, 1), -13.183364399105125, 1e-11, 1e-300);
  CK(gevlogpdf(10000.0, 0.2, 0, 1), -45.6084140075024, 1e-11, 1e-300);
  CK(gevlogpdf(-3, -0.3, 1, 2), -4.38718270794119, 1e-11, 1e-300);
  CK(gevlogpdf(-1, -0.3, 1, 2), -2.478754060887716, 1e-11, 1e-300);
  CK(gevlogpdf(0, -0.3, 1, 2), -1.960440830864504, 1e-11, 1e-300);
  CK(gevlogpdf(1.5, -0.3, 1, 2), -1.6462078811647225, 1e-11, 1e-300);
  CK(gevlogpdf(3, -0.3, 1, 2), -1.8299397890146998, 1e-11, 1e-300);
  CK(gevlogpdf(4, -0.3, 1, 2), -2.224414758719242, 1e-11, 1e-300);
  CK(gevlogpdf(5, -0.3, 1, 2), -2.878314491448904, 1e-11, 1e-300);
  CK(gevlogpdf(9, -0.3, 1, 2), -Inf, 1e-11, 1e-300);
  CK(gevlogpdf(-4, 0, 0, 1), -50.598150033144236, 1e-11, 1e-300);
  CK(gevlogpdf(-1, 0, 0, 1), -1.718281828459045, 1e-11, 1e-300);
  CK(gevlogpdf(0, 0, 0, 1), -1.0, 1e-11, 1e-300);
  CK(gevlogpdf(1, 0, 0, 1), -1.3678794411714423, 1e-11, 1e-300);
  CK(gevlogpdf(6, 0, 0, 1), -6.002478752176667, 1e-11, 1e-300);
  CK(gevlogpdf(-3, 0.3, -1, 0.5), -Inf, 1e-11, 1e-300);
  CK(gevlogpdf(-1.5, 0.3, -1, 0.5), -1.044782913033846, 1e-11, 1e-300);
  CK(gevlogpdf(-1, 0.3, -1, 0.5), -0.3068528194400547, 1e-11, 1e-300);
  CK(gevlogpdf(0, 0.3, -1, 0.5), -1.5522725110165503, 1e-11, 1e-300);
  CK(gevlogpdf(4, 0.3, -1, 0.5), -5.323971517495218, 1e-11, 1e-300);
  CK(gevlogpdf(1000.0, 0.3, -1, 0.5), -27.03842150140517, 1e-11, 1e-300);
  CK(gevlogpdf(-6, 0.1, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gevlogpdf(NaN, 0.2, 0, 1));
}

TEST(gevcdf) {
  CK(gevcdf(-6, 0.2, 0, 1), 0.0, 1e-12, 1e-300);
  CK(gevcdf(-5, 0.2, 0, 1), 0.0, 1e-12, 1e-300);
  CK(gevcdf(-2, 0.2, 0, 1), 2.599783710863074e-06, 1e-12, 1e-300);
  CK(gevcdf(0, 0.2, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gevcdf(1, 0.2, 0, 1), 0.6690626526678188, 1e-12, 1e-300);
  CK(gevcdf(5, 0.2, 0, 1), 0.969233234476344, 1e-12, 1e-300);
  CK(gevcdf(40, 0.2, 0, 1), 0.9999830650555893, 1e-12, 1e-300);
  CK(gevcdf(10000.0, 0.2, 0, 1), 1.0, 1e-12, 1e-300);
  CK(gevcdf(-3, -0.3, 1, 2), 0.008306552130509775, 1e-12, 1e-300);
  CK(gevcdf(-1, -0.3, 1, 2), 0.09091864674883954, 1e-12, 1e-300);
  CK(gevcdf(0, -0.3, 1, 2), 0.20323245649650049, 1e-12, 1e-300);
  CK(gevcdf(1.5, -0.3, 1, 2), 0.4624807071474759, 1e-12, 1e-300);
  CK(gevcdf(3, -0.3, 1, 2), 0.7374543635627547, 1e-12, 1e-300);
  CK(gevcdf(4, -0.3, 1, 2), 0.8725680999819438, 1e-12, 1e-300);
  CK(gevcdf(5, -0.3, 1, 2), 0.9539389501045805, 1e-12, 1e-300);
  CK(gevcdf(9, -0.3, 1, 2), 1.0, 1e-12, 1e-300);
  CK(gevcdf(-4, 0, 0, 1), 1.9423376049564073e-24, 1e-12, 1e-300);
  CK(gevcdf(-1, 0, 0, 1), 0.06598803584531254, 1e-12, 1e-300);
  CK(gevcdf(0, 0, 0, 1), 0.36787944117144233, 1e-12, 1e-300);
  CK(gevcdf(1, 0, 0, 1), 0.6922006275553464, 1e-12, 1e-300);
  CK(gevcdf(6, 0, 0, 1), 0.9975243173927525, 1e-12, 1e-300);
  CK(gevcdf(-3, 0.3, -1, 0.5), 0.0, 1e-12, 1e-300);
  CK(gevcdf(-1.5, 0.3, -1, 0.5), 0.03749598129075428, 1e-12, 1e-300);
  CK(gevcdf(-1, 0.3, -1, 0.5), 0.36787944117144233, 1e-12, 1e-300);
  CK(gevcdf(0, 0.3, -1, 0.5), 0.8116084186504836, 1e-12, 1e-300);
  CK(gevcdf(4, 0.3, -1, 0.5), 0.9902051518779583, 1e-12, 1e-300);
  CK(gevcdf(1000.0, 0.3, -1, 0.5), 0.9999999994559478, 1e-12, 1e-300);
  CK(gevcdf(-6, 0.1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gevcdf(NaN, 0.2, 0, 1));
}

TEST(gevsf) {
  CK(gevsf(-6, 0.2, 0, 1), 1.0, 1e-12, 1e-300);
  CK(gevsf(-5, 0.2, 0, 1), 1.0, 1e-12, 1e-300);
  CK(gevsf(-2, 0.2, 0, 1), 0.9999974002162891, 1e-12, 1e-300);
  CK(gevsf(0, 0.2, 0, 1), 0.6321205588285577, 1e-12, 1e-300);
  CK(gevsf(1, 0.2, 0, 1), 0.3309373473321813, 1e-12, 1e-300);
  CK(gevsf(5, 0.2, 0, 1), 0.030766765523655926, 1e-12, 1e-300);
  CK(gevsf(40, 0.2, 0, 1), 1.6934944410640238e-05, 1e-12, 1e-300);
  CK(gevsf(10000.0, 0.2, 0, 1), 3.1171992050917906e-17, 1e-12, 1e-300);
  CK(gevsf(-3, -0.3, 1, 2), 0.9916934478694902, 1e-12, 1e-300);
  CK(gevsf(-1, -0.3, 1, 2), 0.9090813532511605, 1e-12, 1e-300);
  CK(gevsf(0, -0.3, 1, 2), 0.7967675435034995, 1e-12, 1e-300);
  CK(gevsf(1.5, -0.3, 1, 2), 0.5375192928525241, 1e-12, 1e-300);
  CK(gevsf(3, -0.3, 1, 2), 0.26254563643724527, 1e-12, 1e-300);
  CK(gevsf(4, -0.3, 1, 2), 0.12743190001805613, 1e-12, 1e-300);
  CK(gevsf(5, -0.3, 1, 2), 0.04606104989541944, 1e-12, 1e-300);
  CK(gevsf(9, -0.3, 1, 2), 0.0, 1e-12, 1e-300);
  CK(gevsf(-4, 0, 0, 1), 1.0, 1e-12, 1e-300);
  CK(gevsf(-1, 0, 0, 1), 0.9340119641546875, 1e-12, 1e-300);
  CK(gevsf(0, 0, 0, 1), 0.6321205588285577, 1e-12, 1e-300);
  CK(gevsf(1, 0, 0, 1), 0.30779937244465366, 1e-12, 1e-300);
  CK(gevsf(6, 0, 0, 1), 0.0024756826072474592, 1e-12, 1e-300);
  CK(gevsf(-3, 0.3, -1, 0.5), 1.0, 1e-12, 1e-300);
  CK(gevsf(-1.5, 0.3, -1, 0.5), 0.9625040187092457, 1e-12, 1e-300);
  CK(gevsf(-1, 0.3, -1, 0.5), 0.6321205588285577, 1e-12, 1e-300);
  CK(gevsf(0, 0.3, -1, 0.5), 0.1883915813495164, 1e-12, 1e-300);
  CK(gevsf(4, 0.3, -1, 0.5), 0.009794848122041708, 1e-12, 1e-300);
  CK(gevsf(1000.0, 0.3, -1, 0.5), 5.440522047529833e-10, 1e-12, 1e-300);
  CK(gevsf(-6, 0.1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(gevsf(NaN, 0.2, 0, 1));
}

TEST(gevppf) {
  CK(gevppf(1e-12, 0.2, 0, 1), -2.4255135085646815, 1e-11, 1e-300);
  CK(gevppf(0.01, 0.2, 0, 1), -1.31598943103291, 1e-11, 1e-300);
  CK(gevppf(0.5, 0.2, 0, 1), 0.38028042569502574, 1e-11, 1e-300);
  CK(gevppf(0.95, 0.2, 0, 1), 4.056447746787513, 1e-11, 1e-300);
  CK(gevppf(0.999999999999, 0.2, 0, 1), 1250.9487725532817, 1e-11, 1e-300);
  CK(gevppf(0.0, 0.2, 0, 1), -5.0, 1e-11, 1e-300);
  CK(gevppf(1.0, 0.2, 0, 1), Inf, 1e-11, 1e-300);
  CK(gevppf(0.01, -0.3, 1, 2), -2.8743486953256854, 1e-11, 1e-300);
  CK(gevppf(0.5, -0.3, 1, 2), 1.6941636296881406, 1e-11, 1e-300);
  CK(gevppf(0.97, -0.3, 1, 2), 5.327698448177639, 1e-11, 1e-300);
  CK(gevppf(0.0, -0.3, 1, 2), -Inf, 1e-11, 1e-300);
  CK(gevppf(1.0, -0.3, 1, 2), 7.666666666666667, 1e-11, 1e-300);
  CK(gevppf(1e-09, 0, 0, 1), -3.031257022584175, 1e-11, 1e-300);
  CK(gevppf(0.3, 0, 0, 1), -0.18562675886236574, 1e-11, 1e-300);
  CK(gevppf(0.9, 0, 0, 1), 2.2503673273124454, 1e-11, 1e-300);
  CK(gevppf(0.01, 0.3, -1, 0.5), -1.6125830960104328, 1e-11, 1e-300);
  CK(gevppf(0.5, 0.3, -1, 0.5), -0.8062890256144833, 1e-11, 1e-300);
  CK(gevppf(0.99, 0.3, -1, 0.5), 3.958465966675229, 1e-11, 1e-300);
  CK(gevppf(0.0, 0.3, -1, 0.5), -2.666666666666667, 1e-11, 1e-300);
  CK(gevppf(1.0, 0.3, -1, 0.5), Inf, 1e-11, 1e-300);
  CK(gevppf(0.3, 0.1, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gevppf(NaN, 0.2, 0, 1));
}

TEST(gevisf) {
  CK(gevisf(1e-12, 0.2, 0, 1), 1250.9432157546653, 1e-11, 1e-300);
  CK(gevisf(0.01, 0.2, 0, 1), 7.546826408585782, 1e-11, 1e-300);
  CK(gevisf(0.5, 0.2, 0, 1), 0.38028042569502574, 1e-11, 1e-300);
  CK(gevisf(0.95, 0.2, 0, 1), -0.985149255001724, 1e-11, 1e-300);
  CK(gevisf(0.999999999999, 0.2, 0, 1), -2.42551392080187, 1e-11, 1e-300);
  CK(gevisf(0.0, 0.2, 0, 1), Inf, 1e-11, 1e-300);
  CK(gevisf(1.0, 0.2, 0, 1), -5.0, 1e-11, 1e-300);
  CK(gevisf(0.01, -0.3, 1, 2), 5.989551395767348, 1e-11, 1e-300);
  CK(gevisf(0.5, -0.3, 1, 2), 1.6941636296881406, 1e-11, 1e-300);
  CK(gevisf(0.97, -0.3, 1, 2), -2.0467729590183, 1e-11, 1e-300);
  CK(gevisf(0.0, -0.3, 1, 2), 7.666666666666667, 1e-11, 1e-300);
  CK(gevisf(1.0, -0.3, 1, 2), -Inf, 1e-11, 1e-300);
  CK(gevisf(1e-09, 0, 0, 1), 20.723265836446412, 1e-11, 1e-300);
  CK(gevisf(0.3, 0, 0, 1), 1.0309304331587228, 1e-11, 1e-300);
  CK(gevisf(0.9, 0, 0, 1), -0.834032445247956, 1e-11, 1e-300);
  CK(gevisf(0.01, 0.3, -1, 0.5), 3.958465966675231, 1e-11, 1e-300);
  CK(gevisf(0.5, 0.3, -1, 0.5), -0.8062890256144833, 1e-11, 1e-300);
  CK(gevisf(0.99, 0.3, -1, 0.5), -1.6125830960104328, 1e-11, 1e-300);
  CK(gevisf(0.0, 0.3, -1, 0.5), Inf, 1e-11, 1e-300);
  CK(gevisf(1.0, 0.3, -1, 0.5), -2.666666666666667, 1e-11, 1e-300);
  CK(gevisf(0.3, 0.1, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(gevisf(NaN, 0.2, 0, 1));
}

TEST(gevstats) {
  { auto r = gevstats(0.2, 0, 1); CK(std::get<0>(r), 0.8211485686265164, 1e-10, 1e-300); CK(std::get<1>(r), 3.344035562297887, 1e-10, 1e-300); CK(std::get<2>(r), 3.535071604621334, 1e-10, 1e-300); CK(std::get<3>(r), 45.091512125815335, 1e-10, 1e-300); }
  { auto r = gevstats(-0.3, 1, 2); CK(std::get<0>(r), 1.6835286912914855, 1e-10, 1e-300); CK(std::get<1>(r), 3.913853269298503, 1e-10, 1e-300); CK(std::get<2>(r), -0.06874209942094471, 1e-10, 1e-300); CK(std::get<3>(r), -0.28939916210776717, 1e-10, 1e-300); }
  { auto r = gevstats(0, 0, 1); CK(std::get<0>(r), 0.5772156649015329, 1e-10, 1e-300); CK(std::get<1>(r), 1.6449340668482264, 1e-10, 1e-300); CK(std::get<2>(r), 1.1395470994046488, 1e-10, 1e-300); CK(std::get<3>(r), 2.4, 1e-10, 1e-300); }
  { auto r = gevstats(0.3, -1, 0.5); CK(std::get<0>(r), -0.5032411122540705, 1e-10, 1e-300); CK(std::get<1>(r), 1.4811441587303524, 1e-10, 1e-300); CK(std::get<2>(r), 13.483552403221175, 1e-10, 1e-300); CK(std::get<3>(r), NaN, 1e-10, 1e-300); }
  { auto r = gevstats(0.1, 0, -1.0); CK(std::get<0>(r), NaN, 1e-10, 1e-300); CK(std::get<1>(r), NaN, 1e-10, 1e-300); CK(std::get<2>(r), NaN, 1e-10, 1e-300); CK(std::get<3>(r), NaN, 1e-10, 1e-300); }
  { auto r = gevstats(NaN, 0, 1); CK(std::get<0>(r), NaN, 1e-10, 1e-300); CK(std::get<1>(r), NaN, 1e-10, 1e-300); CK(std::get<2>(r), NaN, 1e-10, 1e-300); CK(std::get<3>(r), NaN, 1e-10, 1e-300); }
}

TEST(invgammapdf) {
  CK(invgammapdf(-1, 3, 1), 0.0, 1e-12, 1e-300);
  CK(invgammapdf(0, 3, 1), 0.0, 1e-12, 1e-300);
  CK(invgammapdf(0.1, 3, 1), 0.22699964881242404, 1e-12, 1e-300);
  CK(invgammapdf(0.5, 3, 1), 1.0826822658929014, 1e-12, 1e-300);
  CK(invgammapdf(2, 3, 1), 0.018954083116019795, 1e-12, 1e-300);
  CK(invgammapdf(100, 3, 1), 4.950249168745832e-09, 1e-12, 1e-300);
  CK(invgammapdf(100000000.0, 3, 1), 4.999999949999988e-33, 1e-12, 1e-300);
  CK(invgammapdf(0.001, 0.5, 2), 0.0, 1e-12, 1e-300);
  CK(invgammapdf(0.5, 0.5, 2), 0.041333970708184106, 1e-12, 1e-300);
  CK(invgammapdf(1, 0.5, 2), 0.10798193302637611, 1e-12, 1e-300);
  CK(invgammapdf(20, 0.5, 2), 0.008071711293576811, 1e-12, 1e-300);
  CK(invgammapdf(500, 0.5, 2), 7.108007494677795e-05, 1e-12, 1e-300);
  CK(invgammapdf(0.8, 20, 30), 0.01608413371632336, 1e-12, 1e-300);
  CK(invgammapdf(1.2, 20, 30), 0.8652911434748457, 1e-12, 1e-300);
  CK(invgammapdf(1.5, 20, 30), 1.1844708985611294, 1e-12, 1e-300);
  CK(invgammapdf(3, 20, 30), 0.012440542093325036, 1e-12, 1e-300);
  CK(invgammapdf(6, 20, 30), 8.804035916418758e-07, 1e-12, 1e-300);
  CK(invgammapdf(0.0001, 2.5, 0.01), 2.798437487569619e-35, 1e-12, 1e-300);
  CK(invgammapdf(0.003, 2.5, 0.01), 181.46427408316706, 1e-12, 1e-300);
  CK(invgammapdf(0.01, 2.5, 0.01), 27.67383316137298, 1e-12, 1e-300);
  CK(invgammapdf(0.1, 2.5, 0.01), 0.021524563449538167, 1e-12, 1e-300);
  CK(invgammapdf(5, 2.5, 0.01), 2.685964053203913e-08, 1e-12, 1e-300);
  CK(invgammapdf(-1, -1, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(invgammapdf(NaN, 3, 1));
}

TEST(invgammalogpdf) {
  CK(invgammalogpdf(-1, 3, 1), -Inf, 1e-11, 1e-300);
  CK(invgammalogpdf(0, 3, 1), -Inf, 1e-11, 1e-300);
  CK(invgammalogpdf(0.1, 3, 1), -1.4828068085837636, 1e-11, 1e-300);
  CK(invgammalogpdf(0.5, 3, 1), 0.07944154167983575, 1e-11, 1e-300);
  CK(invgammalogpdf(2, 3, 1), -3.9657359027997265, 1e-11, 1e-300);
  CK(invgammalogpdf(100, 3, 1), -19.123827924512312, 1e-11, 1e-300);
  CK(invgammalogpdf(100000000.0, 3, 1), -74.37587016636941, 1e-11, 1e-300);
  CK(invgammalogpdf(0.001, 0.5, 2), -1989.8641584341715, 1e-11, 1e-300);
  CK(invgammalogpdf(0.5, 0.5, 2), -3.1860705818048096, 1e-11, 1e-300);
  CK(invgammalogpdf(1, 0.5, 2), -2.2257913526447273, 1e-11, 1e-300);
  CK(invgammalogpdf(20, 0.5, 2), -4.819389762975714, 1e-11, 1e-300);
  CK(invgammalogpdf(500, 0.5, 2), -9.551703500278014, 1e-11, 1e-300);
  CK(invgammalogpdf(0.8, 20, 30), -4.129921976357982, 1e-11, 1e-300);
  CK(invgammalogpdf(1.2, 20, 30), -0.14468924662944493, 1e-11, 1e-300);
  CK(invgammalogpdf(1.5, 20, 30), 0.1692961757721556, 1e-11, 1e-300);
  CK(invgammalogpdf(3, 20, 30), -4.386794615986693, 1e-11, 1e-300);
  CK(invgammalogpdf(6, 20, 30), -13.942885407745548, 1e-11, 1e-300);
  CK(invgammalogpdf(0.0001, 2.5, 0.01), -79.56141703352651, 1e-11, 1e-300);
  CK(invgammalogpdf(0.003, 2.5, 0.01), 5.201058797322615, 1e-11, 1e-300);
  CK(invgammalogpdf(0.01, 2.5, 0.01), 3.3204873155151717, 1e-11, 1e-300);
  CK(invgammalogpdf(0.1, 2.5, 0.01), -3.8385605099639877, 1e-11, 1e-300);
  CK(invgammalogpdf(5, 2.5, 0.01), -17.4326410289625, 1e-11, 1e-300);
  CK(invgammalogpdf(-1, -1, 1), NaN, 1e-11, 1e-300);
  CHECK_NAN(invgammalogpdf(NaN, 3, 1));
}

TEST(invgammacdf) {
  CK(invgammacdf(-1, 3, 1), 0.0, 1e-12, 1e-300);
  CK(invgammacdf(0, 3, 1), 0.0, 1e-12, 1e-300);
  CK(invgammacdf(0.1, 3, 1), 0.0027693957155115775, 1e-12, 1e-300);
  CK(invgammacdf(0.5, 3, 1), 0.6766764161830634, 1e-12, 1e-300);
  CK(invgammacdf(2, 3, 1), 0.9856123220330293, 1e-12, 1e-300);
  CK(invgammacdf(100, 3, 1), 0.9999998345783472, 1e-12, 1e-300);
  CK(invgammacdf(100000000.0, 3, 1), 1.0, 1e-12, 1e-300);
  CK(invgammacdf(0.001, 0.5, 2), 0.0, 1e-12, 1e-300);
  CK(invgammacdf(0.5, 0.5, 2), 0.004677734981047276, 1e-12, 1e-300);
  CK(invgammacdf(1, 0.5, 2), 0.04550026389635857, 1e-12, 1e-300);
  CK(invgammacdf(20, 0.5, 2), 0.6547208460185768, 1e-12, 1e-300);
  CK(invgammacdf(500, 0.5, 2), 0.9287300745648026, 1e-12, 1e-300);
  CK(invgammacdf(0.8, 20, 30), 0.0006644749005561006, 1e-12, 1e-300);
  CK(invgammacdf(1.2, 20, 30), 0.13357483408565032, 1e-12, 1e-300);
  CK(invgammacdf(1.5, 20, 30), 0.47025726683924035, 1e-12, 1e-300);
  CK(invgammacdf(3, 20, 30), 0.9965456580241432, 1e-12, 1e-300);
  CK(invgammacdf(6, 20, 30), 0.999999654786418, 1e-12, 1e-300);
  CK(invgammacdf(0.0001, 2.5, 0.01), 2.840622898641554e-41, 1e-12, 1e-300);
  CK(invgammacdf(0.003, 2.5, 0.01), 0.24663415218605245, 1e-12, 1e-300);
  CK(invgammacdf(0.01, 2.5, 0.01), 0.8491450360846096, 1e-12, 1e-300);
  CK(invgammacdf(0.1, 2.5, 0.01), 0.9991138612111875, 1e-12, 1e-300);
  CK(invgammacdf(5, 2.5, 0.01), 0.9999999462500085, 1e-12, 1e-300);
  CK(invgammacdf(-1, -1, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(invgammacdf(NaN, 3, 1));
}

TEST(invgammasf) {
  CK(invgammasf(-1, 3, 1), 1.0, 1e-12, 1e-300);
  CK(invgammasf(0, 3, 1), 1.0, 1e-12, 1e-300);
  CK(invgammasf(0.1, 3, 1), 0.9972306042844884, 1e-12, 1e-300);
  CK(invgammasf(0.5, 3, 1), 0.32332358381693654, 1e-12, 1e-300);
  CK(invgammasf(2, 3, 1), 0.01438767796697068, 1e-12, 1e-300);
  CK(invgammasf(100, 3, 1), 1.6542165280748778e-07, 1e-12, 1e-300);
  CK(invgammasf(100000000.0, 3, 1), 1.6666666541666534e-25, 1e-12, 1e-300);
  CK(invgammasf(0.001, 0.5, 2), 1.0, 1e-12, 1e-300);
  CK(invgammasf(0.5, 0.5, 2), 0.9953222650189527, 1e-12, 1e-300);
  CK(invgammasf(1, 0.5, 2), 0.9544997361036415, 1e-12, 1e-300);
  CK(invgammasf(20, 0.5, 2), 0.34527915398142317, 1e-12, 1e-300);
  CK(invgammasf(500, 0.5, 2), 0.07126992543519739, 1e-12, 1e-300);
  CK(invgammasf(0.8, 20, 30), 0.9993355250994439, 1e-12, 1e-300);
  CK(invgammasf(1.2, 20, 30), 0.8664251659143497, 1e-12, 1e-300);
  CK(invgammasf(1.5, 20, 30), 0.529742733160761, 1e-12, 1e-300);
  CK(invgammasf(3, 20, 30), 0.0034543419758568334, 1e-12, 1e-300);
  CK(invgammasf(6, 20, 30), 3.452135820914455e-07, 1e-12, 1e-300);
  CK(invgammasf(0.0001, 2.5, 0.01), 1.0, 1e-12, 1e-300);
  CK(invgammasf(0.003, 2.5, 0.01), 0.7533658478139476, 1e-12, 1e-300);
  CK(invgammasf(0.01, 2.5, 0.01), 0.15085496391539038, 1e-12, 1e-300);
  CK(invgammasf(0.1, 2.5, 0.01), 0.0008861387888124438, 1e-12, 1e-300);
  CK(invgammasf(5, 2.5, 0.01), 5.374999144406959e-08, 1e-12, 1e-300);
  CK(invgammasf(-1, -1, 1), NaN, 1e-12, 1e-300);
  CHECK_NAN(invgammasf(NaN, 3, 1));
}

TEST(invgammappf) {
  CK(invgammappf(1e-12, 3, 1), 0.02936652799649554, 1e-10, 1e-300);
  CK(invgammappf(0.2, 3, 1), 0.2336978316787698, 1e-10, 1e-300);
  CK(invgammappf(0.5, 3, 1), 0.3739631431901123, 1e-10, 1e-300);
  CK(invgammappf(0.99, 3, 1), 2.293340415368318, 1e-10, 1e-300);
  CK(invgammappf(0.999999999999, 3, 1), 5503.002657719007, 1e-10, 1e-300);
  CK(invgammappf(0.0, 3, 1), 0.0, 1e-10, 1e-300);
  CK(invgammappf(1.0, 3, 1), Inf, 1e-10, 1e-300);
  CK(invgammappf(1e-09, 0.5, 2), 0.10716708536835322, 1e-10, 1e-300);
  CK(invgammappf(0.1, 0.5, 2), 1.4784460378727766, 1e-10, 1e-300);
  CK(invgammappf(0.5, 0.5, 2), 8.792437353270937, 1e-10, 1e-300);
  CK(invgammappf(0.99, 0.5, 2), 25463.457540424864, 1e-10, 1e-300);
  CK(invgammappf(0.01, 20, 30), 0.9420521764080498, 1e-10, 1e-300);
  CK(invgammappf(0.5, 20, 30), 1.5253457223769291, 1e-10, 1e-300);
  CK(invgammappf(0.95, 20, 30), 2.2633563603997198, 1e-10, 1e-300);
  CK(invgammappf(0.001, 2.5, 0.01), 0.0009748961486456231, 1e-10, 1e-300);
  CK(invgammappf(0.5, 2.5, 0.01), 0.00459615832885852, 1e-10, 1e-300);
  CK(invgammappf(0.97, 2.5, 0.01), 0.022147021052236614, 1e-10, 1e-300);
  CK(invgammappf(0.3, -1, 1), NaN, 1e-10, 1e-300);
  CHECK_NAN(invgammappf(NaN, 3, 1));
}

TEST(invgammaisf) {
  CK(invgammaisf(1e-12, 3, 1), 5502.96207694802, 1e-10, 1e-300);
  CK(invgammaisf(0.2, 3, 1), 0.6514470386436786, 1e-10, 1e-300);
  CK(invgammaisf(0.5, 3, 1), 0.3739631431901123, 1e-10, 1e-300);
  CK(invgammaisf(0.99, 3, 1), 0.11896339700042297, 1e-10, 1e-300);
  CK(invgammaisf(0.999999999999, 3, 1), 0.02936650776527879, 1e-10, 1e-300);
  CK(invgammaisf(0.0, 3, 1), Inf, 1e-10, 1e-300);
  CK(invgammaisf(1.0, 3, 1), 0.0, 1e-10, 1e-300);
  CK(invgammaisf(1e-09, 0.5, 2), 2.546479089470324e+18, 1e-10, 1e-300);
  CK(invgammaisf(0.1, 0.5, 2), 253.31247070806702, 1e-10, 1e-300);
  CK(invgammaisf(0.5, 0.5, 2), 8.792437353270945, 1e-10, 1e-300);
  CK(invgammaisf(0.99, 0.5, 2), 0.6028729972045589, 1e-10, 1e-300);
  CK(invgammaisf(0.01, 20, 30), 2.707060673720676, 1e-10, 1e-300);
  CK(invgammaisf(0.5, 20, 30), 1.5253457223769291, 1e-10, 1e-300);
  CK(invgammaisf(0.95, 20, 30), 1.0760695193980843, 1e-10, 1e-300);
  CK(invgammaisf(0.001, 2.5, 0.01), 0.09514177432680734, 1e-10, 1e-300);
  CK(invgammaisf(0.5, 2.5, 0.01), 0.00459615832885852, 1e-10, 1e-300);
  CK(invgammaisf(0.97, 2.5, 0.01), 0.0016162114437240594, 1e-10, 1e-300);
  CK(invgammaisf(0.3, -1, 1), NaN, 1e-10, 1e-300);
  CHECK_NAN(invgammaisf(NaN, 3, 1));
}

TEST(invgammastats) {
  { auto r = invgammastats(3, 1); CK(std::get<0>(r), 0.5, 1e-12, 1e-300); CK(std::get<1>(r), 0.25, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = invgammastats(0.5, 2); CK(std::get<0>(r), Inf, 1e-12, 1e-300); CK(std::get<1>(r), Inf, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = invgammastats(20, 30); CK(std::get<0>(r), 1.5789473684210527, 1e-12, 1e-300); CK(std::get<1>(r), 0.13850415512465375, 1e-12, 1e-300); CK(std::get<2>(r), 0.9982683969692435, 1e-12, 1e-300); CK(std::get<3>(r), 1.963235294117647, 1e-12, 1e-300); }
  { auto r = invgammastats(2.5, 0.01); CK(std::get<0>(r), 0.006666666666666666, 1e-12, 1e-300); CK(std::get<1>(r), 8.888888888888889e-05, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = invgammastats(-1, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = invgammastats(NaN, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(skewnormpdf) {
  CK(skewnormpdf(-3, 4, 0, 1), 1.5746198854495248e-35, 1e-12, 1e-300);
  CK(skewnormpdf(-0.5, 4, 0, 1), 0.01601906527653328, 1e-12, 1e-300);
  CK(skewnormpdf(0, 4, 0, 1), 0.3989422804014327, 1e-12, 1e-300);
  CK(skewnormpdf(0.3, 4, 0, 1), 0.6750032906178078, 1e-12, 1e-300);
  CK(skewnormpdf(1, 4, 0, 1), 0.48392612201162116, 1e-12, 1e-300);
  CK(skewnormpdf(3, 4, 0, 1), 0.008863696823876015, 1e-12, 1e-300);
  CK(skewnormpdf(6, 4, 0, 1), 1.2151765699646572e-08, 1e-12, 1e-300);
  CK(skewnormpdf(-8, -2, 1, 2), 1.5983741106905478e-05, 1e-12, 1e-300);
  CK(skewnormpdf(-2, -2, 1, 2), 0.1293427601184409, 1e-12, 1e-300);
  CK(skewnormpdf(1, -2, 1, 2), 0.19947114020071635, 1e-12, 1e-300);
  CK(skewnormpdf(3, -2, 1, 2), 0.005504865910407032, 1e-12, 1e-300);
  CK(skewnormpdf(7, -2, 1, 2), 4.3724068878979665e-12, 1e-12, 1e-300);
  CK(skewnormpdf(-3, 0, 0, 1), 0.0044318484119380075, 1e-12, 1e-300);
  CK(skewnormpdf(0, 0, 0, 1), 0.3989422804014327, 1e-12, 1e-300);
  CK(skewnormpdf(2, 0, 0, 1), 0.05399096651318806, 1e-12, 1e-300);
  CK(skewnormpdf(-2, 0.5, -1, 0.3), 0.0004913737102381001, 1e-12, 1e-300);
  CK(skewnormpdf(-1.2, 0.5, -1, 0.3), 0.7867819951904619, 1e-12, 1e-300);
  CK(skewnormpdf(-1, 0.5, -1, 0.3), 1.329807601338109, 1e-12, 1e-300);
  CK(skewnormpdf(-0.5, 0.5, -1, 0.3), 0.5290006023861081, 1e-12, 1e-300);
  CK(skewnormpdf(-0.5, 25, 0, 1), 2.6282129391062816e-36, 1e-12, 1e-300);
  CK(skewnormpdf(0, 25, 0, 1), 0.3989422804014327, 1e-12, 1e-300);
  CK(skewnormpdf(0.5, 25, 0, 1), 0.704130653528599, 1e-12, 1e-300);
  CK(skewnormpdf(2, 25, 0, 1), 0.10798193302637613, 1e-12, 1e-300);
  CK(skewnormpdf(5, 25, 0, 1), 2.9734390294685958e-06, 1e-12, 1e-300);
  CK(skewnormpdf(-3, 1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(skewnormpdf(NaN, 4, 0, 1));
}

TEST(skewnormlogpdf) {
  CK(skewnormlogpdf(-3, 4, 0, 1), -80.13646435421353, 1e-10, 1e-300);
  CK(skewnormlogpdf(-0.5, 4, 0, 1), -4.133975686326759, 1e-10, 1e-300);
  CK(skewnormlogpdf(0, 4, 0, 1), -0.9189385332046727, 1e-10, 1e-300);
  CK(skewnormlogpdf(0.3, 4, 0, 1), -0.39303771313214514, 1e-10, 1e-300);
  CK(skewnormlogpdf(1, 4, 0, 1), -0.7258230243881049, 1e-10, 1e-300);
  CK(skewnormlogpdf(3, 4, 0, 1), -4.725791352644727, 1e-10, 1e-300);
  CK(skewnormlogpdf(6, 4, 0, 1), -18.22579135264473, 1e-10, 1e-300);
  CK(skewnormlogpdf(-8, -2, 1, 2), -11.043938533204672, 1e-10, 1e-300);
  CK(skewnormlogpdf(-2, -2, 1, 2), -2.045289343169421, 1e-10, 1e-300);
  CK(skewnormlogpdf(1, -2, 1, 2), -1.612085713764618, 1e-10, 1e-300);
  CK(skewnormlogpdf(3, -2, 1, 2), -5.202122866886705, 1e-10, 1e-300);
  CK(skewnormlogpdf(7, -2, 1, 2), -26.15570748317938, 1e-10, 1e-300);
  CK(skewnormlogpdf(-3, 0, 0, 1), -5.418938533204672, 1e-10, 1e-300);
  CK(skewnormlogpdf(0, 0, 0, 1), -0.9189385332046727, 1e-10, 1e-300);
  CK(skewnormlogpdf(2, 0, 0, 1), -2.9189385332046727, 1e-10, 1e-300);
  CK(skewnormlogpdf(-2, 0.5, -1, 0.3), -7.618305599027323, 1e-10, 1e-300);
  CK(skewnormlogpdf(-1.2, 0.5, -1, 0.3), -0.2398040763202436, 1e-10, 1e-300);
  CK(skewnormlogpdf(-1, 0.5, -1, 0.3), 0.28503427112126345, 1e-10, 1e-300);
  CK(skewnormlogpdf(-0.5, 0.5, -1, 0.3), -0.6367657083983833, 1e-10, 1e-300);
  CK(skewnormlogpdf(-0.5, 25, 0, 1), -81.92675922338861, 1e-10, 1e-300);
  CK(skewnormlogpdf(0, 25, 0, 1), -0.9189385332046727, 1e-10, 1e-300);
  CK(skewnormlogpdf(0.5, 25, 0, 1), -0.3507913526447274, 1e-10, 1e-300);
  CK(skewnormlogpdf(2, 25, 0, 1), -2.2257913526447273, 1e-10, 1e-300);
  CK(skewnormlogpdf(5, 25, 0, 1), -12.725791352644727, 1e-10, 1e-300);
  CK(skewnormlogpdf(-3, 1, 0, -1.0), NaN, 1e-10, 1e-300);
  CHECK_NAN(skewnormlogpdf(NaN, 4, 0, 1));
}

TEST(skewnormcdf) {
  CK(skewnormcdf(-3, 4, 0, 1), 3.048404170420488e-37, 1e-9, 1e-300);
  CK(skewnormcdf(-0.5, 4, 0, 1), 0.0014247560401109286, 1e-9, 1e-300);
  CK(skewnormcdf(0, 4, 0, 1), 0.07797913037736934, 1e-9, 1e-300);
  CK(skewnormcdf(0.3, 4, 0, 1), 0.2460905781401337, 1e-9, 1e-300);
  CK(skewnormcdf(1, 4, 0, 1), 0.6826903101061198, 1e-9, 1e-300);
  CK(skewnormcdf(3, 4, 0, 1), 0.9973002039367398, 1e-9, 1e-300);
  CK(skewnormcdf(6, 4, 0, 1), 0.9999999980268247, 1e-9, 1e-300);
  CK(skewnormcdf(-8, -2, 1, 2), 6.795346249460123e-06, 1e-9, 1e-300);
  CK(skewnormcdf(-2, -2, 1, 2), 0.13357369199319277, 1e-9, 1e-300);
  CK(skewnormcdf(1, -2, 1, 2), 0.852416382349567, 1e-9, 1e-300);
  CK(skewnormcdf(3, -2, 1, 2), 0.9982811200547111, 1e-9, 1e-300);
  CK(skewnormcdf(7, -2, 1, 2), 0.9999999999994403, 1e-9, 1e-300);
  CK(skewnormcdf(-3, 0, 0, 1), 0.0013498980316300946, 1e-9, 1e-300);
  CK(skewnormcdf(0, 0, 0, 1), 0.5, 1e-9, 1e-300);
  CK(skewnormcdf(2, 0, 0, 1), 0.9772498680518208, 1e-9, 1e-300);
  CK(skewnormcdf(-2, 0.5, -1, 0.3), 3.187357116291997e-05, 1e-9, 1e-300);
  CK(skewnormcdf(-1.2, 0.5, -1, 0.3), 0.1363428222527807, 1e-9, 1e-300);
  CK(skewnormcdf(-1, 0.5, -1, 0.3), 0.35241638234956674, 1e-9, 1e-300);
  CK(skewnormcdf(-0.5, 0.5, -1, 0.3), 0.9190409914528785, 1e-9, 1e-300);
  CK(skewnormcdf(-0.5, 25, 0, 1), 8.2928149618996e-39, 1e-9, 1e-300);
  CK(skewnormcdf(0, 25, 0, 1), 0.012725611347991831, 1e-9, 1e-300);
  CK(skewnormcdf(0.5, 25, 0, 1), 0.382924922548026, 1e-9, 1e-300);
  CK(skewnormcdf(2, 25, 0, 1), 0.9544997361036416, 1e-9, 1e-300);
  CK(skewnormcdf(5, 25, 0, 1), 0.9999994266968563, 1e-9, 1e-300);
  CK(skewnormcdf(-3, 1, 0, -1.0), NaN, 1e-9, 1e-300);
  CHECK_NAN(skewnormcdf(NaN, 4, 0, 1));
}

TEST(skewnormsf) {
  CK(skewnormsf(-3, 4, 0, 1), 1.0, 1e-9, 1e-300);
  CK(skewnormsf(-0.5, 4, 0, 1), 0.9985752439598891, 1e-9, 1e-300);
  CK(skewnormsf(0, 4, 0, 1), 0.9220208696226309, 1e-9, 1e-300);
  CK(skewnormsf(0.3, 4, 0, 1), 0.7539094218598663, 1e-9, 1e-300);
  CK(skewnormsf(1, 4, 0, 1), 0.3173096898938802, 1e-9, 1e-300);
  CK(skewnormsf(3, 4, 0, 1), 0.0026997960632601896, 1e-9, 1e-300);
  CK(skewnormsf(6, 4, 0, 1), 1.9731752900753937e-09, 1e-9, 1e-300);
  CK(skewnormsf(-8, -2, 1, 2), 0.9999932046537505, 1e-9, 1e-300);
  CK(skewnormsf(-2, -2, 1, 2), 0.8664263080068072, 1e-9, 1e-300);
  CK(skewnormsf(1, -2, 1, 2), 0.1475836176504333, 1e-9, 1e-300);
  CK(skewnormsf(3, -2, 1, 2), 0.0017188799452888578, 1e-9, 1e-300);
  CK(skewnormsf(7, -2, 1, 2), 5.59662228783635e-13, 1e-9, 1e-300);
  CK(skewnormsf(-3, 0, 0, 1), 0.9986501019683699, 1e-9, 1e-300);
  CK(skewnormsf(0, 0, 0, 1), 0.5, 1e-9, 1e-300);
  CK(skewnormsf(2, 0, 0, 1), 0.02275013194817921, 1e-9, 1e-300);
  CK(skewnormsf(-2, 0.5, -1, 0.3), 0.999968126428837, 1e-9, 1e-300);
  CK(skewnormsf(-1.2, 0.5, -1, 0.3), 0.8636571777472193, 1e-9, 1e-300);
  CK(skewnormsf(-1, 0.5, -1, 0.3), 0.6475836176504334, 1e-9, 1e-300);
  CK(skewnormsf(-0.5, 0.5, -1, 0.3), 0.0809590085471215, 1e-9, 1e-300);
  CK(skewnormsf(-0.5, 25, 0, 1), 1.0, 1e-9, 1e-300);
  CK(skewnormsf(0, 25, 0, 1), 0.9872743886520081, 1e-9, 1e-300);
  CK(skewnormsf(0.5, 25, 0, 1), 0.617075077451974, 1e-9, 1e-300);
  CK(skewnormsf(2, 25, 0, 1), 0.04550026389635842, 1e-9, 1e-300);
  CK(skewnormsf(5, 25, 0, 1), 5.733031437583879e-07, 1e-9, 1e-300);
  CK(skewnormsf(-3, 1, 0, -1.0), NaN, 1e-9, 1e-300);
  CHECK_NAN(skewnormsf(NaN, 4, 0, 1));
}

TEST(skewnormppf) {
  CK(skewnormppf(1e-06, 4, 0, 1), -0.9892283250858633, 1e-8, 1e-300);
  CK(skewnormppf(0.1, 4, 0, 1), 0.05107468964342361, 1e-8, 1e-300);
  CK(skewnormppf(0.5, 4, 0, 1), 0.6742354765650023, 1e-8, 1e-300);
  CK(skewnormppf(0.9, 4, 0, 1), 1.6448536269506615, 1e-8, 1e-300);
  CK(skewnormppf(0.999999, 4, 0, 1), 4.891638475692932, 1e-8, 1e-300);
  CK(skewnormppf(0.0, 4, 0, 1), -Inf, 1e-8, 1e-300);
  CK(skewnormppf(1.0, 4, 0, 1), Inf, 1e-8, 1e-300);
  CK(skewnormppf(0.01, -2, 1, 2), -4.151658588103151, 1e-8, 1e-300);
  CK(skewnormppf(0.5, -2, 1, 2), -0.3107408005361345, 1e-8, 1e-300);
  CK(skewnormppf(0.97, -2, 1, 2), 1.922689786015193, 1e-8, 1e-300);
  CK(skewnormppf(0.3, 0, 0, 1), -0.5244005127080409, 1e-8, 1e-300);
  CK(skewnormppf(0.8, 0, 0, 1), 0.8416212335729144, 1e-8, 1e-300);
  CK(skewnormppf(0.01, 0.5, -1, 0.3), -1.5403397486890877, 1e-8, 1e-300);
  CK(skewnormppf(0.5, 0.5, -1, 0.3), -0.894072635810151, 1e-8, 1e-300);
  CK(skewnormppf(0.99, 0.5, -1, 0.3), -0.23571291931181426, 1e-8, 1e-300);
  CK(skewnormppf(0.05, 25, 0, 1), 0.061641078530512074, 1e-8, 1e-300);
  CK(skewnormppf(0.5, 25, 0, 1), 0.6744897501960818, 1e-8, 1e-300);
  CK(skewnormppf(0.99, 25, 0, 1), 2.5758293035489035, 1e-8, 1e-300);
  CK(skewnormppf(0.3, 1, 0, -1.0), NaN, 1e-8, 1e-300);
  CHECK_NAN(skewnormppf(NaN, 4, 0, 1));
}

TEST(skewnormstats) {
  { auto r = skewnormstats(4, 0, 1); CK(std::get<0>(r), 0.7740617226446519, 1e-12, 1e-300); CK(std::get<1>(r), 0.40082844953639396, 1e-12, 1e-300); CK(std::get<2>(r), 0.7844267553823128, 1e-12, 1e-300); CK(std::get<3>(r), 0.6327847548211796, 1e-12, 1e-300); }
  { auto r = skewnormstats(-2, 1, 2); CK(std::get<0>(r), -0.427299292922217, 1e-12, 1e-300); CK(std::get<1>(r), 1.9628167284237392, 1e-12, 1e-300); CK(std::get<2>(r), -0.45382556395938217, 1e-12, 1e-300); CK(std::get<3>(r), 0.3050502729027925, 1e-12, 1e-300); }
  { auto r = skewnormstats(0, 0, 1); CK(std::get<0>(r), 0.0, 1e-12, 1e-300); CK(std::get<1>(r), 1.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.0, 1e-12, 1e-300); CK(std::get<3>(r), 0.0, 1e-12, 1e-300); }
  { auto r = skewnormstats(0.5, -1, 0.3); CK(std::get<0>(r), -0.8929525530308338, 1e-12, 1e-300); CK(std::get<1>(r), 0.07854084409738353, 1e-12, 1e-300); CK(std::get<2>(r), 0.023919330826654192, 1e-12, 1e-300); CK(std::get<3>(r), 0.006028161013632157, 1e-12, 1e-300); }
  { auto r = skewnormstats(25, 0, 1); CK(std::get<0>(r), 0.7972470181035369, 1e-12, 1e-300); CK(std::get<1>(r), 0.36439719212501864, 1e-12, 1e-300); CK(std::get<2>(r), 0.9887343171346817, 1e-12, 1e-300); CK(std::get<3>(r), 0.86157340979609, 1e-12, 1e-300); }
  { auto r = skewnormstats(1, 0, -1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = skewnormstats(NaN, 0, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(vonmisespdf) {
  CK(vonmisespdf(-3.1, 1, 0), 0.046285498458492176, 1e-12, 1e-300);
  CK(vonmisespdf(-1, 1, 0), 0.21578146511029628, 1e-12, 1e-300);
  CK(vonmisespdf(0, 1, 0), 0.3417104886234632, 1e-12, 1e-300);
  CK(vonmisespdf(0.7, 1, 0), 0.2701037221526153, 1e-12, 1e-300);
  CK(vonmisespdf(2, 1, 0), 0.08291508547317152, 1e-12, 1e-300);
  CK(vonmisespdf(3.1, 1, 0), 0.046285498458492176, 1e-12, 1e-300);
  CK(vonmisespdf(-2.5, 0.1, 0.5), 0.14379382800521567, 1e-12, 1e-300);
  CK(vonmisespdf(0.5, 0.1, 0.5), 0.17545450408909805, 1e-12, 1e-300);
  CK(vonmisespdf(1, 0.1, 0.5), 0.17331972834819315, 1e-12, 1e-300);
  CK(vonmisespdf(3.5, 0.1, 0.5), 0.14379382800521567, 1e-12, 1e-300);
  CK(vonmisespdf(-3.5, 8, -1), 6.128594275113405e-07, 1e-12, 1e-300);
  CK(vonmisespdf(-1.2, 8, -1), 0.9460605561766933, 1e-12, 1e-300);
  CK(vonmisespdf(-1, 8, -1), 1.1096211804071239, 1e-12, 1e-300);
  CK(vonmisespdf(-0.5, 8, -1), 0.4167283006579336, 1e-12, 1e-300);
  CK(vonmisespdf(2, 8, -1), 1.3527970748645065e-07, 1e-12, 1e-300);
  CK(vonmisespdf(-0.5, 100, 0.2), 2.4411272053537623e-10, 1e-12, 1e-300);
  CK(vonmisespdf(0, 100, 0.2), 0.542833860265267, 1e-12, 1e-300);
  CK(vonmisespdf(0.2, 100, 0.2), 3.984413974746493, 1e-12, 1e-300);
  CK(vonmisespdf(0.4, 100, 0.2), 0.542833860265267, 1e-12, 1e-300);
  CK(vonmisespdf(0.6, 100, 0.2), 0.0014862332855717138, 1e-12, 1e-300);
  CK(vonmisespdf(-0.1, 1000, 0), 0.08534779385807324, 1e-12, 1e-300);
  CK(vonmisespdf(0, 1000, 0), 12.61408496162745, 1e-12, 1e-300);
  CK(vonmisespdf(0.05, 1000, 0), 3.6149370383707327, 1e-12, 1e-300);
  CK(vonmisespdf(-3.1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(vonmisespdf(NaN, 1, 0));
}

TEST(vonmiseslogpdf) {
  CK(vonmiseslogpdf(-3.1, 1, 0), -3.072926575189803, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-1, 1, 0), -1.5334891190483841, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0, 1, 0), -1.073791424916524, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.7, 1, 0), -1.3089492376320355, 1e-11, 1e-300);
  CK(vonmiseslogpdf(2, 1, 0), -2.4899382614636663, 1e-11, 1e-300);
  CK(vonmiseslogpdf(3.1, 1, 0), -3.072926575189803, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-2.5, 0.1, 0.5), -1.939374755303266, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.5, 0.1, 0.5), -1.7403755056432215, 1e-11, 1e-300);
  CK(vonmiseslogpdf(1, 0.1, 0.5), -1.7526172494541843, 1e-11, 1e-300);
  CK(vonmiseslogpdf(3.5, 0.1, 0.5), -1.939374755303266, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-3.5, 8, -1), -14.305130246212627, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-1.2, 8, -1), -0.055448699107226426, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-1, 8, -1), 0.10401867816284056, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-0.5, 8, -1), -0.8753208267141773, 1e-11, 1e-300);
  CK(vonmiseslogpdf(2, 8, -1), -15.815921294640722, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-0.5, 100, 0.2), -22.13339102790308, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0, 100, 0.2), -0.6109519722277665, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.2, 100, 0.2), 1.3823902436480708, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.4, 100, 0.2), -0.6109519722277665, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.6, 100, 0.2), -6.511510356063419, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-0.1, 1000, 0), -2.4610206782529893, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0, 1000, 0), 2.53481404372119, 1e-11, 1e-300);
  CK(vonmiseslogpdf(0.05, 1000, 0), 1.2850744386874728, 1e-11, 1e-300);
  CK(vonmiseslogpdf(-3.1, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(vonmiseslogpdf(NaN, 1, 0));
}

TEST(vonmisescdf) {
  CK(vonmisescdf(-3.1, 1, 0), 0.0019240271501907455, 1e-10, 1e-300);
  CK(vonmisescdf(-1, 1, 0), 0.20564469256531653, 1e-10, 1e-300);
  CK(vonmisescdf(0, 1, 0), 0.5, 1e-10, 1e-300);
  CK(vonmisescdf(0.7, 1, 0), 0.7214175439023047, 1e-10, 1e-300);
  CK(vonmisescdf(2, 1, 0), 0.9342409558899832, 1e-10, 1e-300);
  CK(vonmisescdf(3.1, 1, 0), 0.9980759728498093, 1e-10, 1e-300);
  CK(vonmisescdf(-2.5, 0.1, 0.5), 0.02034657603475931, 1e-10, 1e-300);
  CK(vonmisescdf(0.5, 0.1, 0.5), 0.5000000000000001, 1e-10, 1e-300);
  CK(vonmisescdf(1, 0.1, 0.5), 0.5873675905077869, 1e-10, 1e-300);
  CK(vonmisescdf(3.5, 0.1, 0.5), 0.9796534239652408, 1e-10, 1e-300);
  CK(vonmisescdf(-3.5, 8, -1), 1.549829552516278e-07, 1e-10, 1e-300);
  CK(vonmisescdf(-1.2, 8, -1), 0.2893434729793853, 1e-10, 1e-300);
  CK(vonmisescdf(-1, 8, -1), 0.5000000000000001, 1e-10, 1e-300);
  CK(vonmisescdf(-0.5, 8, -1), 0.9155044168158852, 1e-10, 1e-300);
  CK(vonmisescdf(2, 8, -1), 0.9999999818354027, 1e-10, 1e-300);
  CK(vonmisescdf(-0.5, 100, 0.2), 3.723786454018454e-12, 1e-10, 1e-300);
  CK(vonmisescdf(0, 100, 0.2), 0.023067896788343034, 1e-10, 1e-300);
  CK(vonmisescdf(0.2, 100, 0.2), 0.5000000000000003, 1e-10, 1e-300);
  CK(vonmisescdf(0.4, 100, 0.2), 0.9769321032116581, 1e-10, 1e-300);
  CK(vonmisescdf(0.6, 100, 0.2), 0.9999638058445358, 1e-10, 1e-300);
  CK(vonmisescdf(-0.1, 1000, 0), 0.0007873188994262346, 1e-10, 1e-300);
  CK(vonmisescdf(0, 1000, 0), 0.5000000000000105, 1e-10, 1e-300);
  CK(vonmisescdf(0.05, 1000, 0), 0.9430354095568706, 1e-10, 1e-300);
  CK(vonmisescdf(-3.1, -1.0), NaN, 1e-10, 1e-300);
  CHECK_NAN(vonmisescdf(NaN, 1, 0));
}

TEST(vonmisessf) {
  CK(vonmisessf(-3.1, 1, 0), 0.9980759728498093, 1e-10, 1e-300);
  CK(vonmisessf(-1, 1, 0), 0.7943553074346836, 1e-10, 1e-300);
  CK(vonmisessf(0, 1, 0), 0.5, 1e-10, 1e-300);
  CK(vonmisessf(0.7, 1, 0), 0.2785824560976954, 1e-10, 1e-300);
  CK(vonmisessf(2, 1, 0), 0.06575904411001683, 1e-10, 1e-300);
  CK(vonmisessf(3.1, 1, 0), 0.0019240271501907455, 1e-10, 1e-300);
  CK(vonmisessf(-2.5, 0.1, 0.5), 0.9796534239652408, 1e-10, 1e-300);
  CK(vonmisessf(0.5, 0.1, 0.5), 0.5000000000000001, 1e-10, 1e-300);
  CK(vonmisessf(1, 0.1, 0.5), 0.41263240949221336, 1e-10, 1e-300);
  CK(vonmisessf(3.5, 0.1, 0.5), 0.02034657603475931, 1e-10, 1e-300);
  CK(vonmisessf(-3.5, 8, -1), 0.9999998450170446, 1e-10, 1e-300);
  CK(vonmisessf(-1.2, 8, -1), 0.7106565270206147, 1e-10, 1e-300);
  CK(vonmisessf(-1, 8, -1), 0.5000000000000001, 1e-10, 1e-300);
  CK(vonmisessf(-0.5, 8, -1), 0.08449558318411468, 1e-10, 1e-300);
  CK(vonmisessf(2, 8, -1), 1.816459735903629e-08, 1e-10, 1e-300);
  CK(vonmisessf(-0.5, 100, 0.2), 0.9999999999962775, 1e-10, 1e-300);
  CK(vonmisessf(0, 100, 0.2), 0.9769321032116584, 1e-10, 1e-300);
  CK(vonmisessf(0.2, 100, 0.2), 0.5000000000000003, 1e-10, 1e-300);
  CK(vonmisessf(0.4, 100, 0.2), 0.023067896788343013, 1e-10, 1e-300);
  CK(vonmisessf(0.6, 100, 0.2), 3.619415546543446e-05, 1e-10, 1e-300);
  CK(vonmisessf(-0.1, 1000, 0), 0.9992126811005974, 1e-10, 1e-300);
  CK(vonmisessf(0, 1000, 0), 0.5000000000000105, 1e-10, 1e-300);
  CK(vonmisessf(0.05, 1000, 0), 0.05696459044314514, 1e-10, 1e-300);
  CK(vonmisessf(-3.1, -1.0), NaN, 1e-10, 1e-300);
  CHECK_NAN(vonmisessf(NaN, 1, 0));
}

TEST(levypdf) {
  CK(levypdf(-1, 0, 1), 0.0, 1e-12, 1e-300);
  CK(levypdf(0, 0, 1), 0.0, 1e-12, 1e-300);
  CK(levypdf(0.01, 0, 1), 7.69459862670642e-20, 1e-12, 1e-300);
  CK(levypdf(0.5, 0, 1), 0.4151074974205947, 1e-12, 1e-300);
  CK(levypdf(2, 0, 1), 0.1098478223669306, 1e-12, 1e-300);
  CK(levypdf(1000.0, 0, 1), 1.2609356355490783e-05, 1e-12, 1e-300);
  CK(levypdf(10000000000.0, 0, 1), 3.9894228038148555e-16, 1e-12, 1e-300);
  CK(levypdf(-2, -1, 3), 0.0, 1e-12, 1e-300);
  CK(levypdf(-1, -1, 3), 0.0, 1e-12, 1e-300);
  CK(levypdf(-0.5, -1, 3), 0.09730434665928293, 1e-12, 1e-300);
  CK(levypdf(2, -1, 3), 0.08065690817304778, 1e-12, 1e-300);
  CK(levypdf(100, -1, 3), 0.0006707160739054795, 1e-12, 1e-300);
  CK(levypdf(1.9, 2, 0.01), 0.0, 1e-12, 1e-300);
  CK(levypdf(2, 2, 0.01), 0.0, 1e-12, 1e-300);
  CK(levypdf(2.001, 2, 0.01), 8.500366602517065, 1e-12, 1e-300);
  CK(levypdf(2.5, 2, 0.01), 0.11171516067889369, 1e-12, 1e-300);
  CK(levypdf(5, 2, 0.01), 0.007664862343897659, 1e-12, 1e-300);
  CK(levypdf(-1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(levypdf(NaN, 0, 1));
}

TEST(levylogpdf) {
  CK(levylogpdf(-1, 0, 1), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(0, 0, 1), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(0.01, 0, 1), -44.01118325422254, 1e-11, 1e-300);
  CK(levylogpdf(0.5, 0, 1), -0.8792177623647548, 1e-11, 1e-300);
  CK(levylogpdf(2, 0, 1), -2.2086593040445908, 1e-11, 1e-300);
  CK(levylogpdf(1000.0, 0, 1), -11.281071451677878, 1e-11, 1e-300);
  CK(levylogpdf(10000000000.0, 0, 1), -35.45771492816536, 1e-11, 1e-300);
  CK(levylogpdf(-2, -1, 3), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(-1, -1, 3), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(-0.5, -1, 3), -2.3299116180307, 1e-11, 1e-300);
  CK(levylogpdf(2, -1, 3), -2.5175508218727822, 1e-11, 1e-300);
  CK(levylogpdf(100, -1, 3), -7.307164649281022, 1e-11, 1e-300);
  CK(levylogpdf(1.9, 2, 0.01), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(2, 2, 0.01), -Inf, 1e-11, 1e-300);
  CK(levylogpdf(2.001, 2, 0.01), 2.140109292274101, 1e-11, 1e-300);
  CK(levylogpdf(2.5, 2, 0.01), -2.1918028553588007, 1e-11, 1e-300);
  CK(levylogpdf(5, 2, 0.01), -4.87110872586755, 1e-11, 1e-300);
  CK(levylogpdf(-1, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(levylogpdf(NaN, 0, 1));
}

TEST(levycdf) {
  CK(levycdf(-1, 0, 1), 0.0, 1e-12, 1e-300);
  CK(levycdf(0, 0, 1), 0.0, 1e-12, 1e-300);
  CK(levycdf(0.01, 0, 1), 1.523970604832094e-23, 1e-12, 1e-300);
  CK(levycdf(0.5, 0, 1), 0.15729920705028516, 1e-12, 1e-300);
  CK(levycdf(2, 0, 1), 0.4795001221869535, 1e-12, 1e-300);
  CK(levycdf(1000.0, 0, 1), 0.9747728793699604, 1e-12, 1e-300);
  CK(levycdf(10000000000.0, 0, 1), 0.9999920211543921, 1e-12, 1e-300);
  CK(levycdf(-2, -1, 3), 0.0, 1e-12, 1e-300);
  CK(levycdf(-1, -1, 3), 0.0, 1e-12, 1e-300);
  CK(levycdf(-0.5, -1, 3), 0.014305878435429648, 1e-12, 1e-300);
  CK(levycdf(2, -1, 3), 0.31731050786291415, 1e-12, 1e-300);
  CK(levycdf(100, -1, 3), 0.8631659180932314, 1e-12, 1e-300);
  CK(levycdf(1.9, 2, 0.01), 0.0, 1e-12, 1e-300);
  CK(levycdf(2, 2, 0.01), 0.0, 1e-12, 1e-300);
  CK(levycdf(2.001, 2, 0.01), 0.0015654022580016136, 1e-12, 1e-300);
  CK(levycdf(2.5, 2, 0.01), 0.8875370839817152, 1e-12, 1e-300);
  CK(levycdf(5, 2, 0.01), 0.9539596927720386, 1e-12, 1e-300);
  CK(levycdf(-1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(levycdf(NaN, 0, 1));
}

TEST(levysf) {
  CK(levysf(-1, 0, 1), 1.0, 1e-12, 1e-300);
  CK(levysf(0, 0, 1), 1.0, 1e-12, 1e-300);
  CK(levysf(0.01, 0, 1), 1.0, 1e-12, 1e-300);
  CK(levysf(0.5, 0, 1), 0.8427007929497148, 1e-12, 1e-300);
  CK(levysf(2, 0, 1), 0.5204998778130465, 1e-12, 1e-300);
  CK(levysf(1000.0, 0, 1), 0.02522712063003961, 1e-12, 1e-300);
  CK(levysf(10000000000.0, 0, 1), 7.978845607895674e-06, 1e-12, 1e-300);
  CK(levysf(-2, -1, 3), 1.0, 1e-12, 1e-300);
  CK(levysf(-1, -1, 3), 1.0, 1e-12, 1e-300);
  CK(levysf(-0.5, -1, 3), 0.9856941215645704, 1e-12, 1e-300);
  CK(levysf(2, -1, 3), 0.6826894921370859, 1e-12, 1e-300);
  CK(levysf(100, -1, 3), 0.1368340819067686, 1e-12, 1e-300);
  CK(levysf(1.9, 2, 0.01), 1.0, 1e-12, 1e-300);
  CK(levysf(2, 2, 0.01), 1.0, 1e-12, 1e-300);
  CK(levysf(2.001, 2, 0.01), 0.9984345977419984, 1e-12, 1e-300);
  CK(levysf(2.5, 2, 0.01), 0.1124629160182849, 1e-12, 1e-300);
  CK(levysf(5, 2, 0.01), 0.04604030722796141, 1e-12, 1e-300);
  CK(levysf(-1, 0, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(levysf(NaN, 0, 1));
}

TEST(levyppf) {
  CK(levyppf(1e-12, 0, 1), 0.01966795461089148, 1e-11, 1e-300);
  CK(levyppf(0.1, 0, 1), 0.3696115094681948, 1e-11, 1e-300);
  CK(levyppf(0.5, 0, 1), 2.1981093383177326, 1e-11, 1e-300);
  CK(levyppf(0.99, 0, 1), 6365.864385106218, 1e-11, 1e-300);
  CK(levyppf(0.999999999999, 0, 1), 6.366479395510938e+23, 1e-11, 1e-300);
  CK(levyppf(0.0, 0, 1), 0.0, 1e-11, 1e-300);
  CK(levyppf(1.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(levyppf(1e-09, -1, 3), -0.9196246859737351, 1e-11, 1e-300);
  CK(levyppf(0.3, -1, 3), 1.792791174434452, 1e-11, 1e-300);
  CK(levyppf(0.9, -1, 3), 188.98435303105026, 1e-11, 1e-300);
  CK(levyppf(0.01, 2, 0.01), 2.0015071824930115, 1e-11, 1e-300);
  CK(levyppf(0.5, 2, 0.01), 2.0219810933831774, 1e-11, 1e-300);
  CK(levyppf(0.97, 2, 0.01), 9.070219221522603, 1e-11, 1e-300);
  CK(levyppf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(levyppf(NaN, 0, 1));
}

TEST(levyisf) {
  CK(levyisf(1e-12, 0, 1), 6.366197723675814e+23, 1e-11, 1e-300);
  CK(levyisf(0.1, 0, 1), 63.32811767701674, 1e-11, 1e-300);
  CK(levyisf(0.5, 0, 1), 2.198109338317732, 1e-11, 1e-300);
  CK(levyisf(0.99, 0, 1), 0.15071824930113972, 1e-11, 1e-300);
  CK(levyisf(0.999999999999, 0, 1), 0.019667937814570925, 1e-11, 1e-300);
  CK(levyisf(0.0, 0, 1), Inf, 1e-11, 1e-300);
  CK(levyisf(1.0, 0, 1), 0.0, 1e-11, 1e-300);
  CK(levyisf(1e-09, -1, 3), 1.909859317102744e+18, 1e-11, 1e-300);
  CK(levyisf(0.3, -1, 3), 19.20584885898152, 1e-11, 1e-300);
  CK(levyisf(0.9, -1, 3), 0.10883452840458441, 1e-11, 1e-300);
  CK(levyisf(0.01, 2, 0.01), 65.65864385106234, 1e-11, 1e-300);
  CK(levyisf(0.5, 2, 0.01), 2.0219810933831774, 1e-11, 1e-300);
  CK(levyisf(0.97, 2, 0.01), 2.0021234613346865, 1e-11, 1e-300);
  CK(levyisf(0.3, 0, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(levyisf(NaN, 0, 1));
}

TEST(halfnormpdf) {
  CK(halfnormpdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(halfnormpdf(0, 1), 0.7978845608028654, 1e-12, 1e-300);
  CK(halfnormpdf(0.1, 1), 0.7939050949540236, 1e-12, 1e-300);
  CK(halfnormpdf(1, 1), 0.48394144903828673, 1e-12, 1e-300);
  CK(halfnormpdf(3, 1), 0.008863696823876015, 1e-12, 1e-300);
  CK(halfnormpdf(12, 1), 4.292767471326121e-32, 1e-12, 1e-300);
  CK(halfnormpdf(38, 1), 2.194442104e-314, 1e-12, 1e-300);
  CK(halfnormpdf(0, 2.5), 0.31915382432114614, 1e-12, 1e-300);
  CK(halfnormpdf(1, 2.5), 0.29461611224265866, 1e-12, 1e-300);
  CK(halfnormpdf(2.5, 2.5), 0.1935765796153147, 1e-12, 1e-300);
  CK(halfnormpdf(6, 2.5), 0.017915624235874318, 1e-12, 1e-300);
  CK(halfnormpdf(30, 2.5), 1.7171069885304485e-32, 1e-12, 1e-300);
  CK(halfnormpdf(0.001, 0.01), 79.39050949540236, 1e-12, 1e-300);
  CK(halfnormpdf(0.01, 0.01), 48.394144903828675, 1e-12, 1e-300);
  CK(halfnormpdf(0.05, 0.01), 0.0002973439029468595, 1e-12, 1e-300);
  CK(halfnormpdf(0.2, 0.01), 1.1041896724319527e-85, 1e-12, 1e-300);
  CK(halfnormpdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(halfnormpdf(NaN, 1));
}

TEST(halfnormcdf) {
  CK(halfnormcdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(halfnormcdf(0, 1), 0.0, 1e-12, 1e-300);
  CK(halfnormcdf(0.1, 1), 0.07965567455405796, 1e-12, 1e-300);
  CK(halfnormcdf(1, 1), 0.6826894921370859, 1e-12, 1e-300);
  CK(halfnormcdf(3, 1), 0.9973002039367398, 1e-12, 1e-300);
  CK(halfnormcdf(12, 1), 1.0, 1e-12, 1e-300);
  CK(halfnormcdf(38, 1), 1.0, 1e-12, 1e-300);
  CK(halfnormcdf(0, 2.5), 0.0, 1e-12, 1e-300);
  CK(halfnormcdf(1, 2.5), 0.31084348322064836, 1e-12, 1e-300);
  CK(halfnormcdf(2.5, 2.5), 0.6826894921370859, 1e-12, 1e-300);
  CK(halfnormcdf(6, 2.5), 0.9836049281508077, 1e-12, 1e-300);
  CK(halfnormcdf(30, 2.5), 1.0, 1e-12, 1e-300);
  CK(halfnormcdf(0.001, 0.01), 0.07965567455405796, 1e-12, 1e-300);
  CK(halfnormcdf(0.01, 0.01), 0.6826894921370859, 1e-12, 1e-300);
  CK(halfnormcdf(0.05, 0.01), 0.9999994266968563, 1e-12, 1e-300);
  CK(halfnormcdf(0.2, 0.01), 1.0, 1e-12, 1e-300);
  CK(halfnormcdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(halfnormcdf(NaN, 1));
}

TEST(halfnormsf) {
  CK(halfnormsf(-1, 1), 1.0, 1e-12, 1e-300);
  CK(halfnormsf(0, 1), 1.0, 1e-12, 1e-300);
  CK(halfnormsf(0.1, 1), 0.920344325445942, 1e-12, 1e-300);
  CK(halfnormsf(1, 1), 0.31731050786291415, 1e-12, 1e-300);
  CK(halfnormsf(3, 1), 0.002699796063260186, 1e-12, 1e-300);
  CK(halfnormsf(12, 1), 3.552964224155306e-33, 1e-12, 1e-300);
  CK(halfnormsf(38, 1), 0.0, 1e-12, 1e-300);
  CK(halfnormsf(0, 2.5), 1.0, 1e-12, 1e-300);
  CK(halfnormsf(1, 2.5), 0.6891565167793516, 1e-12, 1e-300);
  CK(halfnormsf(2.5, 2.5), 0.31731050786291415, 1e-12, 1e-300);
  CK(halfnormsf(6, 2.5), 0.016395071849192262, 1e-12, 1e-300);
  CK(halfnormsf(30, 2.5), 3.552964224155306e-33, 1e-12, 1e-300);
  CK(halfnormsf(0.001, 0.01), 0.920344325445942, 1e-12, 1e-300);
  CK(halfnormsf(0.01, 0.01), 0.31731050786291415, 1e-12, 1e-300);
  CK(halfnormsf(0.05, 0.01), 5.733031437583867e-07, 1e-12, 1e-300);
  CK(halfnormsf(0.2, 0.01), 5.507248237212311e-89, 1e-12, 1e-300);
  CK(halfnormsf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(halfnormsf(NaN, 1));
}

TEST(halfnormppf) {
  CK(halfnormppf(1e-12, 1), 1.2533141373155004e-12, 1e-11, 1e-300);
  CK(halfnormppf(0.2, 1), 0.25334710313579983, 1e-11, 1e-300);
  CK(halfnormppf(0.5, 1), 0.6744897501960818, 1e-11, 1e-300);
  CK(halfnormppf(0.99, 1), 2.575829303548901, 1e-11, 1e-300);
  CK(halfnormppf(0.999999999999, 1), 7.130509892879274, 1e-11, 1e-300);
  CK(halfnormppf(0.0, 1), 0.0, 1e-11, 1e-300);
  CK(halfnormppf(1.0, 1), Inf, 1e-11, 1e-300);
  CK(halfnormppf(0.01, 2.5), 0.031333673770173154, 1e-11, 1e-300);
  CK(halfnormppf(0.5, 2.5), 1.6862243754902044, 1e-11, 1e-300);
  CK(halfnormppf(0.97, 2.5), 5.425225943961401, 1e-11, 1e-300);
  CK(halfnormppf(1e-09, 0.01), 1.2533141373155005e-11, 1e-11, 1e-300);
  CK(halfnormppf(0.3, 0.01), 0.003853204664075677, 1e-11, 1e-300);
  CK(halfnormppf(0.9, 0.01), 0.016448536269514733, 1e-11, 1e-300);
  CK(halfnormppf(0.3, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(halfnormppf(NaN, 1));
}

TEST(halfnormisf) {
  CK(halfnormisf(1e-12, 1), 7.130506848171325, 1e-11, 1e-300);
  CK(halfnormisf(0.2, 1), 1.2815515655446006, 1e-11, 1e-300);
  CK(halfnormisf(0.5, 1), 0.6744897501960818, 1e-11, 1e-300);
  CK(halfnormisf(0.99, 1), 0.012533469508069274, 1e-11, 1e-300);
  CK(halfnormisf(0.999999999999, 1), 1.2532864118509303e-12, 1e-11, 1e-300);
  CK(halfnormisf(0.0, 1), Inf, 1e-11, 1e-300);
  CK(halfnormisf(1.0, 1), 0.0, 1e-11, 1e-300);
  CK(halfnormisf(0.01, 2.5), 6.439573258872253, 1e-11, 1e-300);
  CK(halfnormisf(0.5, 2.5), 1.6862243754902044, 1e-11, 1e-300);
  CK(halfnormisf(0.97, 2.5), 0.09402071915313982, 1e-11, 1e-300);
  CK(halfnormisf(1e-09, 0.01), 0.06109410204869399, 1e-11, 1e-300);
  CK(halfnormisf(0.3, 0.01), 0.0103643338949379, 1e-11, 1e-300);
  CK(halfnormisf(0.9, 0.01), 0.0012566134685507403, 1e-11, 1e-300);
  CK(halfnormisf(0.3, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(halfnormisf(NaN, 1));
}

TEST(halfnormstats) {
  { auto r = halfnormstats(1); CK(std::get<0>(r), 0.7978845608028654, 1e-12, 1e-300); CK(std::get<1>(r), 0.3633802276324186, 1e-12, 1e-300); CK(std::get<2>(r), 0.9952717464311565, 1e-12, 1e-300); CK(std::get<3>(r), 0.8691773036059736, 1e-12, 1e-300); }
  { auto r = halfnormstats(2.5); CK(std::get<0>(r), 1.9947114020071635, 1e-12, 1e-300); CK(std::get<1>(r), 2.271126422702616, 1e-12, 1e-300); CK(std::get<2>(r), 0.9952717464311565, 1e-12, 1e-300); CK(std::get<3>(r), 0.8691773036059736, 1e-12, 1e-300); }
  { auto r = halfnormstats(0.01); CK(std::get<0>(r), 0.007978845608028654, 1e-12, 1e-300); CK(std::get<1>(r), 3.633802276324186e-05, 1e-12, 1e-300); CK(std::get<2>(r), 0.9952717464311565, 1e-12, 1e-300); CK(std::get<3>(r), 0.8691773036059736, 1e-12, 1e-300); }
  { auto r = halfnormstats(-1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = halfnormstats(NaN); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(maxwellpdf) {
  CK(maxwellpdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(maxwellpdf(0, 1), 0.0, 1e-12, 1e-300);
  CK(maxwellpdf(0.1, 1), 0.007939050949540238, 1e-12, 1e-300);
  CK(maxwellpdf(1, 1), 0.48394144903828673, 1e-12, 1e-300);
  CK(maxwellpdf(3, 1), 0.07977327141488413, 1e-12, 1e-300);
  CK(maxwellpdf(8, 1), 6.466906986927223e-13, 1e-12, 1e-300);
  CK(maxwellpdf(30, 1), 2.6525630427813857e-193, 1e-12, 1e-300);
  CK(maxwellpdf(0, 2.5), 0.0, 1e-12, 1e-300);
  CK(maxwellpdf(1, 2.5), 0.04713857795882539, 1e-12, 1e-300);
  CK(maxwellpdf(2.5, 2.5), 0.1935765796153147, 1e-12, 1e-300);
  CK(maxwellpdf(6, 2.5), 0.10319399559863607, 1e-12, 1e-300);
  CK(maxwellpdf(30, 2.5), 2.472634063483846e-30, 1e-12, 1e-300);
  CK(maxwellpdf(0.001, 0.01), 0.7939050949540237, 1e-12, 1e-300);
  CK(maxwellpdf(0.01, 0.01), 48.394144903828675, 1e-12, 1e-300);
  CK(maxwellpdf(0.05, 0.01), 0.007433597573671488, 1e-12, 1e-300);
  CK(maxwellpdf(0.2, 0.01), 4.41675868972781e-83, 1e-12, 1e-300);
  CK(maxwellpdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(maxwellpdf(NaN, 1));
}

TEST(maxwellcdf) {
  CK(maxwellcdf(-1, 1), 0.0, 1e-12, 1e-300);
  CK(maxwellcdf(0, 1), 0.0, 1e-12, 1e-300);
  CK(maxwellcdf(0.1, 1), 0.0002651650586556101, 1e-12, 1e-300);
  CK(maxwellcdf(1, 1), 0.19874804309879915, 1e-12, 1e-300);
  CK(maxwellcdf(3, 1), 0.9707091134651118, 1e-12, 1e-300);
  CK(maxwellcdf(8, 1), 0.999999999999918, 1e-12, 1e-300);
  CK(maxwellcdf(30, 1), 1.0, 1e-12, 1e-300);
  CK(maxwellcdf(0, 2.5), 0.0, 1e-12, 1e-300);
  CK(maxwellcdf(1, 2.5), 0.016227370977989698, 1e-12, 1e-300);
  CK(maxwellcdf(2.5, 2.5), 0.19874804309879915, 1e-12, 1e-300);
  CK(maxwellcdf(6, 2.5), 0.876111182735562, 1e-12, 1e-300);
  CK(maxwellcdf(30, 2.5), 1.0, 1e-12, 1e-300);
  CK(maxwellcdf(0.001, 0.01), 0.0002651650586556101, 1e-12, 1e-300);
  CK(maxwellcdf(0.01, 0.01), 0.19874804309879915, 1e-12, 1e-300);
  CK(maxwellcdf(0.05, 0.01), 0.999984559501709, 1e-12, 1e-300);
  CK(maxwellcdf(0.2, 0.01), 1.0, 1e-12, 1e-300);
  CK(maxwellcdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(maxwellcdf(NaN, 1));
}

TEST(maxwellsf) {
  CK(maxwellsf(-1, 1), 1.0, 1e-12, 1e-300);
  CK(maxwellsf(0, 1), 1.0, 1e-12, 1e-300);
  CK(maxwellsf(0.1, 1), 0.9997348349413444, 1e-12, 1e-300);
  CK(maxwellsf(1, 1), 0.8012519569012009, 1e-12, 1e-300);
  CK(maxwellsf(3, 1), 0.02929088653488826, 1e-12, 1e-300);
  CK(maxwellsf(8, 1), 8.208052945144475e-14, 1e-12, 1e-300);
  CK(maxwellsf(30, 1), 8.851690237125443e-195, 1e-12, 1e-300);
  CK(maxwellsf(0, 2.5), 1.0, 1e-12, 1e-300);
  CK(maxwellsf(1, 2.5), 0.9837726290220103, 1e-12, 1e-300);
  CK(maxwellsf(2.5, 2.5), 0.8012519569012009, 1e-12, 1e-300);
  CK(maxwellsf(6, 2.5), 0.12388881726443804, 1e-12, 1e-300);
  CK(maxwellsf(30, 2.5), 5.186850607832877e-31, 1e-12, 1e-300);
  CK(maxwellsf(0.001, 0.01), 0.9997348349413444, 1e-12, 1e-300);
  CK(maxwellsf(0.01, 0.01), 0.8012519569012009, 1e-12, 1e-300);
  CK(maxwellsf(0.05, 0.01), 1.5440498291101365e-05, 1e-12, 1e-300);
  CK(maxwellsf(0.2, 0.01), 2.2138865931011115e-86, 1e-12, 1e-300);
  CK(maxwellsf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(maxwellsf(NaN, 1));
}

TEST(maxwellppf) {
  CK(maxwellppf(1e-12, 1), 0.00015549880844295996, 1e-11, 1e-300);
  CK(maxwellppf(0.2, 1), 1.0025836688538015, 1e-11, 1e-300);
  CK(maxwellppf(0.5, 1), 1.5381722544550518, 1e-11, 1e-300);
  CK(maxwellppf(0.99, 1), 3.3682141752187276, 1e-11, 1e-300);
  CK(maxwellppf(0.999999999999, 1), 7.6759234405968835, 1e-11, 1e-300);
  CK(maxwellppf(0.0, 1), 0.0, 1e-11, 1e-300);
  CK(maxwellppf(1.0, 1), Inf, 1e-11, 1e-300);
  CK(maxwellppf(0.01, 2.5), 0.8471710346025068, 1e-11, 1e-300);
  CK(maxwellppf(0.5, 2.5), 3.8454306361376296, 1e-11, 1e-300);
  CK(maxwellppf(0.97, 2.5), 7.478004203528943, 1e-11, 1e-300);
  CK(maxwellppf(1e-09, 0.01), 1.5549884566641008e-05, 1e-11, 1e-300);
  CK(maxwellppf(0.3, 0.01), 0.011931689918177056, 1e-11, 1e-300);
  CK(maxwellppf(0.9, 0.01), 0.025002777108094065, 1e-11, 1e-300);
  CK(maxwellppf(0.3, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(maxwellppf(NaN, 1));
}

TEST(maxwellstats) {
  { auto r = maxwellstats(1); CK(std::get<0>(r), 1.5957691216057308, 1e-12, 1e-300); CK(std::get<1>(r), 0.45352091052967447, 1e-12, 1e-300); CK(std::get<2>(r), 0.4856928280495921, 1e-12, 1e-300); CK(std::get<3>(r), 0.10816384281629526, 1e-12, 1e-300); }
  { auto r = maxwellstats(2.5); CK(std::get<0>(r), 3.989422804014327, 1e-12, 1e-300); CK(std::get<1>(r), 2.8345056908104653, 1e-12, 1e-300); CK(std::get<2>(r), 0.4856928280495921, 1e-12, 1e-300); CK(std::get<3>(r), 0.10816384281629526, 1e-12, 1e-300); }
  { auto r = maxwellstats(0.01); CK(std::get<0>(r), 0.015957691216057307, 1e-12, 1e-300); CK(std::get<1>(r), 4.535209105296745e-05, 1e-12, 1e-300); CK(std::get<2>(r), 0.4856928280495921, 1e-12, 1e-300); CK(std::get<3>(r), 0.10816384281629526, 1e-12, 1e-300); }
  { auto r = maxwellstats(-1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = maxwellstats(NaN); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(waldpdf) {
  CK(waldpdf(-1, 1, 1), 0.0, 1e-12, 1e-300);
  CK(waldpdf(0, 1, 1), 0.0, 1e-12, 1e-300);
  CK(waldpdf(0.1, 1, 1), 0.21979480031862658, 1e-12, 1e-300);
  CK(waldpdf(0.5, 1, 1), 0.8787825789354448, 1e-12, 1e-300);
  CK(waldpdf(1, 1, 1), 0.3989422804014327, 1e-12, 1e-300);
  CK(waldpdf(3, 1, 1), 0.03941835796981974, 1e-12, 1e-300);
  CK(waldpdf(40, 1, 1), 8.72561891642828e-12, 1e-12, 1e-300);
  CK(waldpdf(0.1, 2, 5), 4.483589258585334e-09, 1e-12, 1e-300);
  CK(waldpdf(1, 2, 5), 0.4774864115335566, 1e-12, 1e-300);
  CK(waldpdf(2, 2, 5), 0.31539156525252, 1e-12, 1e-300);
  CK(waldpdf(5, 2, 5), 0.02590351913317835, 1e-12, 1e-300);
  CK(waldpdf(25, 2, 5), 1.2880731630284816e-08, 1e-12, 1e-300);
  CK(waldpdf(0.01, 0.5, 0.2), 0.01203540916455117, 1e-12, 1e-300);
  CK(waldpdf(0.1, 0.5, 0.2), 2.9749289312873444, 1e-12, 1e-300);
  CK(waldpdf(0.5, 0.5, 0.2), 0.504626504404032, 1e-12, 1e-300);
  CK(waldpdf(2, 0.5, 0.2), 0.040220508157812446, 1e-12, 1e-300);
  CK(waldpdf(20, 0.5, 0.2), 9.932773569638626e-07, 1e-12, 1e-300);
  CK(waldpdf(2, 10, 100), 1.5872793339833142e-07, 1e-12, 1e-300);
  CK(waldpdf(8, 10, 100), 0.13730977795866323, 1e-12, 1e-300);
  CK(waldpdf(10, 10, 100), 0.126156626101008, 1e-12, 1e-300);
  CK(waldpdf(12, 10, 100), 0.08123735655114216, 1e-12, 1e-300);
  CK(waldpdf(30, 10, 100), 3.089809027493873e-05, 1e-12, 1e-300);
  CK(waldpdf(-1, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(waldpdf(NaN, 1, 1));
}

TEST(waldcdf) {
  CK(waldcdf(-1, 1, 1), 0.0, 1e-11, 1e-300);
  CK(waldcdf(0, 1, 1), 0.0, 1e-11, 1e-300);
  CK(waldcdf(0.1, 1, 1), 0.0040761113207110145, 1e-11, 1e-300);
  CK(waldcdf(0.5, 1, 1), 0.36497554817295996, 1e-11, 1e-300);
  CK(waldcdf(1, 1, 1), 0.6681020012231706, 1e-11, 1e-300);
  CK(waldcdf(3, 1, 1), 0.9531879207427884, 1e-11, 1e-300);
  CK(waldcdf(40, 1, 1), 0.9999999999837088, 1e-11, 1e-300);
  CK(waldcdf(0.1, 2, 5), 1.763552047263511e-11, 1e-11, 1e-300);
  CK(waldcdf(1, 2, 5), 0.1908617551718835, 1e-11, 1e-300);
  CK(waldcdf(2, 2, 5), 0.6161631471882326, 1e-11, 1e-300);
  CK(waldcdf(5, 2, 5), 0.9677180152499272, 1e-11, 1e-300);
  CK(waldcdf(25, 2, 5), 0.9999999810078481, 1e-11, 1e-300);
  CK(waldcdf(0.01, 0.5, 0.2), 1.1510640980175031e-05, 1e-11, 1e-300);
  CK(waldcdf(0.1, 0.5, 0.2), 0.22874947372797627, 1e-11, 1e-300);
  CK(waldcdf(0.5, 0.5, 0.2), 0.7291230113961138, 1e-11, 1e-300);
  CK(waldcdf(2, 0.5, 0.2), 0.9552939423116282, 1e-11, 1e-300);
  CK(waldcdf(20, 0.5, 0.2), 0.9999978777830969, 1e-11, 1e-300);
  CK(waldcdf(2, 10, 100), 1.2928942583783367e-08, 1e-11, 1e-300);
  CK(waldcdf(8, 10, 100), 0.28744569183488444, 1e-11, 1e-300);
  CK(waldcdf(10, 10, 100), 0.5616069700439458, 1e-11, 1e-300);
  CK(waldcdf(12, 10, 100), 0.7700913994196538, 1e-11, 1e-300);
  CK(waldcdf(30, 10, 100), 0.9999379195974828, 1e-11, 1e-300);
  CK(waldcdf(-1, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(waldcdf(NaN, 1, 1));
}

TEST(waldsf) {
  CK(waldsf(-1, 1, 1), 1.0, 1e-9, 1e-300);
  CK(waldsf(0, 1, 1), 1.0, 1e-9, 1e-300);
  CK(waldsf(0.1, 1, 1), 0.9959238886792889, 1e-9, 1e-300);
  CK(waldsf(0.5, 1, 1), 0.63502445182704, 1e-9, 1e-300);
  CK(waldsf(1, 1, 1), 0.33189799877682935, 1e-9, 1e-300);
  CK(waldsf(3, 1, 1), 0.046812079257211585, 1e-9, 1e-300);
  CK(waldsf(40, 1, 1), 1.6291201795965102e-11, 1e-9, 1e-300);
  CK(waldsf(0.1, 2, 5), 0.9999999999823644, 1e-9, 1e-300);
  CK(waldsf(1, 2, 5), 0.8091382448281165, 1e-9, 1e-300);
  CK(waldsf(2, 2, 5), 0.3838368528117675, 1e-9, 1e-300);
  CK(waldsf(5, 2, 5), 0.032281984750072865, 1e-9, 1e-300);
  CK(waldsf(25, 2, 5), 1.899215180062244e-08, 1e-9, 1e-300);
  CK(waldsf(0.01, 0.5, 0.2), 0.9999884893590198, 1e-9, 1e-300);
  CK(waldsf(0.1, 0.5, 0.2), 0.7712505262720238, 1e-9, 1e-300);
  CK(waldsf(0.5, 0.5, 0.2), 0.2708769886038863, 1e-9, 1e-300);
  CK(waldsf(2, 0.5, 0.2), 0.04470605768837174, 1e-9, 1e-300);
  CK(waldsf(20, 0.5, 0.2), 2.1222169031138973e-06, 1e-9, 1e-300);
  CK(waldsf(2, 10, 100), 0.9999999870710573, 1e-9, 1e-300);
  CK(waldsf(8, 10, 100), 0.7125543081651156, 1e-9, 1e-300);
  CK(waldsf(10, 10, 100), 0.43839302995605417, 1e-9, 1e-300);
  CK(waldsf(12, 10, 100), 0.2299086005803463, 1e-9, 1e-300);
  CK(waldsf(30, 10, 100), 6.208040251725615e-05, 1e-9, 1e-300);
  CK(waldsf(-1, -1, 2), NaN, 1e-9, 1e-300);
  CHECK_NAN(waldsf(NaN, 1, 1));
}

TEST(waldppf) {
  CK(waldppf(1e-12, 1, 1), 0.01894311817192387, 1e-8, 1e-300);
  CK(waldppf(0.2, 1, 1), 0.3320173979196948, 1e-8, 1e-300);
  CK(waldppf(0.5, 1, 1), 0.6758413056952389, 1e-8, 1e-300);
  CK(waldppf(0.99, 1, 1), 4.984094843405667, 1e-8, 1e-300);
  CK(waldppf(0.999999999, 1, 1), 32.365792265366586, 1e-8, 1e-300);
  CK(waldppf(0.0, 1, 1), 0.0, 1e-8, 1e-300);
  CK(waldppf(1.0, 1, 1), Inf, 1e-8, 1e-300);
  CK(waldppf(0.01, 2, 5), 0.4661495617232373, 1e-8, 1e-300);
  CK(waldppf(0.5, 2, 5), 1.6731165396526309, 1e-8, 1e-300);
  CK(waldppf(0.97, 2, 5), 5.0914583829381845, 1e-8, 1e-300);
  CK(waldppf(1e-06, 0.5, 0.2), 0.008099524976972354, 1e-8, 1e-300);
  CK(waldppf(0.3, 0.5, 0.2), 0.12574925877876653, 1e-8, 1e-300);
  CK(waldppf(0.9, 0.5, 0.2), 1.2006040467413188, 1e-8, 1e-300);
  CK(waldppf(0.05, 10, 100), 5.741326537722768, 1e-8, 1e-300);
  CK(waldppf(0.5, 10, 100), 9.52719582967832, 1e-8, 1e-300);
  CK(waldppf(0.97, 10, 100), 17.050685715069434, 1e-8, 1e-300);
  CK(waldppf(0.3, -1, 2), NaN, 1e-8, 1e-300);
  CHECK_NAN(waldppf(NaN, 1, 1));
}

TEST(waldstats) {
  { auto r = waldstats(1, 1); CK(std::get<0>(r), 1.0, 1e-12, 1e-300); CK(std::get<1>(r), 1.0, 1e-12, 1e-300); CK(std::get<2>(r), 3.0, 1e-12, 1e-300); CK(std::get<3>(r), 15.0, 1e-12, 1e-300); }
  { auto r = waldstats(2, 5); CK(std::get<0>(r), 2.0, 1e-12, 1e-300); CK(std::get<1>(r), 1.6000000000000003, 1e-12, 1e-300); CK(std::get<2>(r), 1.8973665961010275, 1e-12, 1e-300); CK(std::get<3>(r), 6.0, 1e-12, 1e-300); }
  { auto r = waldstats(0.5, 0.2); CK(std::get<0>(r), 0.5, 1e-12, 1e-300); CK(std::get<1>(r), 0.625, 1e-12, 1e-300); CK(std::get<2>(r), 4.743416490252569, 1e-12, 1e-300); CK(std::get<3>(r), 37.5, 1e-12, 1e-300); }
  { auto r = waldstats(10, 100); CK(std::get<0>(r), 10.0, 1e-12, 1e-300); CK(std::get<1>(r), 10.000000000000002, 1e-12, 1e-300); CK(std::get<2>(r), 0.9486832980505138, 1e-12, 1e-300); CK(std::get<3>(r), 1.5, 1e-12, 1e-300); }
  { auto r = waldstats(-1, 2); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = waldstats(NaN, 1); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(loglogisticpdf) {
  CK(loglogisticpdf(-1, 1, 2), 0.0, 1e-12, 1e-300);
  CK(loglogisticpdf(0, 1, 2), 0.0, 1e-12, 1e-300);
  CK(loglogisticpdf(0.1, 1, 2), 0.19605920988138423, 1e-12, 1e-300);
  CK(loglogisticpdf(1, 1, 2), 0.5, 1e-12, 1e-300);
  CK(loglogisticpdf(2.5, 1, 2), 0.09512485136741974, 1e-12, 1e-300);
  CK(loglogisticpdf(100, 1, 2), 1.999600059992001e-06, 1e-12, 1e-300);
  CK(loglogisticpdf(1000000.0, 1, 2), 1.9999999999959996e-18, 1e-12, 1e-300);
  CK(loglogisticpdf(0.001, 3, 0.8), 1.3181301428234802, 1e-12, 1e-300);
  CK(loglogisticpdf(0.5, 3, 0.8), 0.2487771994454826, 1e-12, 1e-300);
  CK(loglogisticpdf(3, 3, 0.8), 0.06666666666666667, 1e-12, 1e-300);
  CK(loglogisticpdf(20, 3, 0.8), 0.005898905232650654, 1e-12, 1e-300);
  CK(loglogisticpdf(10000.0, 3, 0.8), 1.2119038992087442e-07, 1e-12, 1e-300);
  CK(loglogisticpdf(0.1, 0.5, 6), 0.003839508527181895, 1e-12, 1e-300);
  CK(loglogisticpdf(0.4, 0.5, 6), 2.4683876613415645, 1e-12, 1e-300);
  CK(loglogisticpdf(0.5, 0.5, 6), 3.0, 1e-12, 1e-300);
  CK(loglogisticpdf(0.7, 0.5, 6), 0.8870959803803572, 1e-12, 1e-300);
  CK(loglogisticpdf(2, 0.5, 6), 0.0007320643780559652, 1e-12, 1e-300);
  CK(loglogisticpdf(-1, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(loglogisticpdf(NaN, 1, 2));
}

TEST(loglogisticcdf) {
  CK(loglogisticcdf(-1, 1, 2), 0.0, 1e-12, 1e-300);
  CK(loglogisticcdf(0, 1, 2), 0.0, 1e-12, 1e-300);
  CK(loglogisticcdf(0.1, 1, 2), 0.009900990099009903, 1e-12, 1e-300);
  CK(loglogisticcdf(1, 1, 2), 0.5, 1e-12, 1e-300);
  CK(loglogisticcdf(2.5, 1, 2), 0.8620689655172414, 1e-12, 1e-300);
  CK(loglogisticcdf(100, 1, 2), 0.9999000099990001, 1e-12, 1e-300);
  CK(loglogisticcdf(1000000.0, 1, 2), 0.9999999999989999, 1e-12, 1e-300);
  CK(loglogisticcdf(0.001, 3, 0.8), 0.0016503864539768203, 1e-12, 1e-300);
  CK(loglogisticcdf(0.5, 3, 0.8), 0.1925682997045142, 1e-12, 1e-300);
  CK(loglogisticcdf(3, 3, 0.8), 0.5, 1e-12, 1e-300);
  CK(loglogisticcdf(20, 3, 0.8), 0.8201989525025554, 1e-12, 1e-300);
  CK(loglogisticcdf(10000.0, 3, 0.8), 0.9984828182856347, 1e-12, 1e-300);
  CK(loglogisticcdf(0.1, 0.5, 6), 6.399590426212724e-05, 1e-12, 1e-300);
  CK(loglogisticcdf(0.4, 0.5, 6), 0.2076973784290858, 1e-12, 1e-300);
  CK(loglogisticcdf(0.5, 0.5, 6), 0.5, 1e-12, 1e-300);
  CK(loglogisticcdf(0.7, 0.5, 6), 0.882760328346114, 1e-12, 1e-300);
  CK(loglogisticcdf(2, 0.5, 6), 0.9997559189650964, 1e-12, 1e-300);
  CK(loglogisticcdf(-1, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(loglogisticcdf(NaN, 1, 2));
}

TEST(loglogisticsf) {
  CK(loglogisticsf(-1, 1, 2), 1.0, 1e-12, 1e-300);
  CK(loglogisticsf(0, 1, 2), 1.0, 1e-12, 1e-300);
  CK(loglogisticsf(0.1, 1, 2), 0.9900990099009901, 1e-12, 1e-300);
  CK(loglogisticsf(1, 1, 2), 0.5, 1e-12, 1e-300);
  CK(loglogisticsf(2.5, 1, 2), 0.13793103448275862, 1e-12, 1e-300);
  CK(loglogisticsf(100, 1, 2), 9.999000099990002e-05, 1e-12, 1e-300);
  CK(loglogisticsf(1000000.0, 1, 2), 9.99999999999e-13, 1e-12, 1e-300);
  CK(loglogisticsf(0.001, 3, 0.8), 0.9983496135460231, 1e-12, 1e-300);
  CK(loglogisticsf(0.5, 3, 0.8), 0.8074317002954858, 1e-12, 1e-300);
  CK(loglogisticsf(3, 3, 0.8), 0.5, 1e-12, 1e-300);
  CK(loglogisticsf(20, 3, 0.8), 0.17980104749744472, 1e-12, 1e-300);
  CK(loglogisticsf(10000.0, 3, 0.8), 0.0015171817143653345, 1e-12, 1e-300);
  CK(loglogisticsf(0.1, 0.5, 6), 0.9999360040957378, 1e-12, 1e-300);
  CK(loglogisticsf(0.4, 0.5, 6), 0.7923026215709141, 1e-12, 1e-300);
  CK(loglogisticsf(0.5, 0.5, 6), 0.5, 1e-12, 1e-300);
  CK(loglogisticsf(0.7, 0.5, 6), 0.11723967165388602, 1e-12, 1e-300);
  CK(loglogisticsf(2, 0.5, 6), 0.000244081034903588, 1e-12, 1e-300);
  CK(loglogisticsf(-1, -1, 2), NaN, 1e-12, 1e-300);
  CHECK_NAN(loglogisticsf(NaN, 1, 2));
}

TEST(loglogisticppf) {
  CK(loglogisticppf(1e-12, 1, 2), 1.0000000000005e-06, 1e-11, 1e-300);
  CK(loglogisticppf(0.2, 1, 2), 0.5, 1e-11, 1e-300);
  CK(loglogisticppf(0.5, 1, 2), 1.0, 1e-11, 1e-300);
  CK(loglogisticppf(0.99, 1, 2), 9.949874371066196, 1e-11, 1e-300);
  CK(loglogisticppf(0.999999999999, 1, 2), 1000011.0610430781, 1e-11, 1e-300);
  CK(loglogisticppf(0.0, 1, 2), 0.0, 1e-11, 1e-300);
  CK(loglogisticppf(1.0, 1, 2), Inf, 1e-11, 1e-300);
  CK(loglogisticppf(0.01, 3, 0.8), 0.00960676708643464, 1e-11, 1e-300);
  CK(loglogisticppf(0.5, 3, 0.8), 3.0, 1e-11, 1e-300);
  CK(loglogisticppf(0.97, 3, 0.8), 231.30464494958693, 1e-11, 1e-300);
  CK(loglogisticppf(1e-09, 0.5, 6), 0.01581138830347713, 1e-11, 1e-300);
  CK(loglogisticppf(0.3, 0.5, 6), 0.43415073451773456, 1e-11, 1e-300);
  CK(loglogisticppf(0.9, 0.5, 6), 0.7211247851537042, 1e-11, 1e-300);
  CK(loglogisticppf(0.3, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(loglogisticppf(NaN, 1, 2));
}

TEST(loglogisticisf) {
  CK(loglogisticisf(1e-12, 1, 2), 999999.9999995, 1e-11, 1e-300);
  CK(loglogisticisf(0.2, 1, 2), 2.0, 1e-11, 1e-300);
  CK(loglogisticisf(0.5, 1, 2), 1.0, 1e-11, 1e-300);
  CK(loglogisticisf(0.99, 1, 2), 0.10050378152592125, 1e-11, 1e-300);
  CK(loglogisticisf(0.999999999999, 1, 2), 9.999889390792672e-07, 1e-11, 1e-300);
  CK(loglogisticisf(0.0, 1, 2), Inf, 1e-11, 1e-300);
  CK(loglogisticisf(1.0, 1, 2), 0.0, 1e-11, 1e-300);
  CK(loglogisticisf(0.01, 3, 0.8), 936.8396172223815, 1e-11, 1e-300);
  CK(loglogisticisf(0.5, 3, 0.8), 3.0, 1e-11, 1e-300);
  CK(loglogisticisf(0.97, 3, 0.8), 0.03890972445435137, 1e-11, 1e-300);
  CK(loglogisticisf(1e-09, 0.5, 6), 15.811388298206662, 1e-11, 1e-300);
  CK(loglogisticisf(0.3, 0.5, 6), 0.5758368698321016, 1e-11, 1e-300);
  CK(loglogisticisf(0.9, 0.5, 6), 0.34668063717531733, 1e-11, 1e-300);
  CK(loglogisticisf(0.3, -1, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(loglogisticisf(NaN, 1, 2));
}

TEST(nctpdf) {
  CK(nctpdf(0.5, 10, 1), 0.3439157304199539, 1e-8, 1e-300);
  CK(nctpdf(-2, 5, -1), 0.2114064346912971, 1e-8, 1e-300);
  CK(nctpdf(3, 30, 4.5), 0.14299459370176884, 1e-8, 1e-300);
  CK(nctpdf(0, 10, 1.5), 0.1263249969243921, 1e-8, 1e-300);
  CK(nctpdf(1e-09, 8, 0.7), 0.3026710786401698, 1e-8, 1e-300);
  CK(nctpdf(6, 2.5, 2), 0.033378778479197804, 1e-8, 1e-300);
  CK(nctpdf(-4, 12, 0.5), 0.00038026077372417294, 1e-8, 1e-300);
  CK(nctpdf(1, 0, 1), NaN, 1e-8, 1e-300);
  CHECK_NAN(nctpdf(NaN, 10, 1));
}

TEST(nctcdf) {
  CK(nctcdf(0.5, 10, 1), 0.3052802326217437, 1e-9, 1e-300);
  CK(nctcdf(-2, 5, -1), 0.22192533738378514, 1e-9, 1e-300);
  CK(nctcdf(3, 30, 4.5), 0.07755559445308056, 1e-9, 1e-300);
  CK(nctcdf(0, 10, 1.5), 0.06680720126885809, 1e-9, 1e-300);
  CK(nctcdf(-6, 2.5, 2), 6.990807117492176e-05, 1e-9, 1e-300);
  CK(nctcdf(2.2281388519649385, 10, 2), 0.5604479364177095, 1e-9, 1e-300);
  CK(nctcdf(1, 20, 0), 0.8353717114141453, 1e-9, 1e-300);
  CK(nctcdf(40, 7, 3), 0.9999995764965561, 1e-9, 1e-300);
  CK(nctcdf(Inf, 3, 1), 1.0, 1e-9, 1e-300);
  CK(nctcdf(-Inf, 3, 1), 0.0, 1e-9, 1e-300);
  CK(nctcdf(1, 0, 1), NaN, 1e-9, 1e-300);
  CHECK_NAN(nctcdf(NaN, 10, 1));
}

TEST(nctsf) {
  CK(nctsf(0.5, 10, 1), 0.6947197673782562, 1e-8, 1e-300);
  CK(nctsf(-2, 5, -1), 0.7780746626162148, 1e-8, 1e-300);
  CK(nctsf(3, 30, 4.5), 0.9224444055469194, 1e-8, 1e-300);
  CK(nctsf(0, 10, 1.5), 0.9331927987311419, 1e-8, 1e-300);
  CK(nctsf(2.2281388519649385, 10, 2), 0.4395520635822905, 1e-8, 1e-300);
  CK(nctsf(6, 2.5, 2), 0.09204604869038338, 1e-8, 1e-300);
  CK(nctsf(1, 20, 0), 0.16462828858585468, 1e-8, 1e-300);
  CK(nctsf(Inf, 3, 1), 0.0, 1e-8, 1e-300);
  CHECK_NAN(nctsf(NaN, 10, 1));
}

TEST(nctppf) {
  CK(nctppf(0.5, 10, 1), 1.025720922828003, 1e-8, 1e-300);
  CK(nctppf(0.025, 5, -1), -4.313082542384256, 1e-8, 1e-300);
  CK(nctppf(0.975, 30, 4.5), 7.204044019595468, 1e-8, 1e-300);
  CK(nctppf(0.9, 10, 1.5), 3.1287361212532225, 1e-8, 1e-300);
  CK(nctppf(0.0, 10, 1), -Inf, 1e-8, 1e-300);
  CK(nctppf(1.0, 10, 1), Inf, 1e-8, 1e-300);
  CK(nctppf(0.3, 2.5, 2), 1.5316546834327998, 1e-8, 1e-300);
  CK(nctppf(1.5, 10, 1), NaN, 1e-8, 1e-300);
  CK(nctppf(0.5, 10, 0), 0.0, 1e-8, 1e-12);
  CHECK_NAN(nctppf(NaN, 10, 1));
}

TEST(ncx2pdf) {
  CK(ncx2pdf(3, 4, 2), 0.12083649092711131, 1e-10, 1e-300);
  CK(ncx2pdf(0.1, 1, 0.5), 0.9580535702303734, 1e-10, 1e-300);
  CK(ncx2pdf(20, 6, 15), 0.047773603021996194, 1e-10, 1e-300);
  CK(ncx2pdf(50, 3, 100), 0.00027355915022287064, 1e-10, 1e-300);
  CK(ncx2pdf(-1, 4, 2), 0.0, 1e-10, 1e-300);
  CK(ncx2pdf(5, 4, 0), 0.10260624827987348, 1e-10, 1e-300);
  CK(ncx2pdf(100, 10, 3), 4.785152840987735e-14, 1e-10, 1e-300);
  CHECK_NAN(ncx2pdf(NaN, 4, 2));
}

TEST(ncx2cdf) {
  CK(ncx2cdf(3, 4, 2), 0.24627270146198138, 1e-10, 1e-300);
  CK(ncx2cdf(0.1, 1, 0.5), 0.19486848561319928, 1e-10, 1e-300);
  CK(ncx2cdf(20, 6, 15), 0.49764786239888564, 1e-10, 1e-300);
  CK(ncx2cdf(0, 1, 1), 0.0, 1e-10, 1e-300);
  CK(ncx2cdf(50, 3, 100), 0.0011535247854982166, 1e-10, 1e-300);
  CK(ncx2cdf(-1, 4, 2), 0.0, 1e-10, 1e-300);
  CK(ncx2cdf(5, 4, 0), 0.7127025048163542, 1e-10, 1e-300);
  CK(ncx2cdf(100, 10, 3), 0.9999999999998789, 1e-10, 1e-300);
  CK(ncx2cdf(0.001, 10, 4), 3.5234753500873465e-20, 1e-10, 1e-300);
  CK(ncx2cdf(200, 20, 300), 7.688412328434509e-05, 1e-10, 1e-300);
  CHECK_NAN(ncx2cdf(NaN, 4, 2));
}

TEST(ncx2sf) {
  CK(ncx2sf(3, 4, 2), 0.7537272985380187, 1e-10, 1e-300);
  CK(ncx2sf(0.1, 1, 0.5), 0.8051315143868008, 1e-10, 1e-300);
  CK(ncx2sf(20, 6, 15), 0.5023521376011145, 1e-10, 1e-300);
  CK(ncx2sf(50, 3, 100), 0.9988464752145013, 1e-10, 1e-300);
  CK(ncx2sf(-1, 4, 2), 1.0, 1e-10, 1e-300);
  CK(ncx2sf(5, 4, 0), 0.2872974951836458, 1e-10, 1e-300);
  CK(ncx2sf(100, 10, 3), 1.211195981722855e-13, 1e-10, 1e-300);
  CK(ncx2sf(60, 4, 2), 1.5440478883813262e-09, 1e-10, 1e-300);
  CK(ncx2sf(3.841458820694124, 1, 5), 0.6087794846454571, 1e-10, 1e-300);
  CHECK_NAN(ncx2sf(NaN, 4, 2));
}

TEST(ncfcdf) {
  CK(ncfcdf(2, 3, 20, 4), 0.4790695472170335, 1e-10, 1e-300);
  CK(ncfcdf(0.5, 5, 10, 1), 0.17021398519857084, 1e-10, 1e-300);
  CK(ncfcdf(10, 2, 30, 12), 0.7658936789382749, 1e-10, 1e-300);
  CK(ncfcdf(0, 3, 10, 2), 0.0, 1e-10, 1e-300);
  CK(ncfcdf(3, 4, 25, 0), 0.9623843613302447, 1e-10, 1e-300);
  CK(ncfcdf(-1, 4, 8, 2), 0.0, 1e-10, 1e-300);
  CK(ncfcdf(1, 10, 100, 25), 0.0019462472630085695, 1e-10, 1e-300);
  CK(ncfcdf(50, 3, 7, 5), 0.9993746738099843, 1e-10, 1e-300);
  CHECK_NAN(ncfcdf(NaN, 3, 20, 4));
}

TEST(ncfsf) {
  CK(ncfsf(2, 3, 20, 4), 0.5209304527829663, 1e-10, 1e-300);
  CK(ncfsf(0.5, 5, 10, 1), 0.8297860148014292, 1e-10, 1e-300);
  CK(ncfsf(10, 2, 30, 12), 0.23410632106172505, 1e-10, 1e-300);
  CK(ncfsf(3, 4, 25, 0), 0.037615638669755286, 1e-10, 1e-300);
  CK(ncfsf(-1, 4, 8, 2), 1.0, 1e-10, 1e-300);
  CK(ncfsf(1, 10, 100, 25), 0.9980537527369914, 1e-10, 1e-300);
  CK(ncfsf(50, 3, 7, 5), 0.0006253261900153181, 1e-10, 1e-300);
  CK(ncfsf(3.0984, 2, 27, 8), 0.7007597271759693, 1e-10, 1e-300);
  CHECK_NAN(ncfsf(NaN, 3, 20, 4));
}

TEST(gevstats_heavy_tails) {  // exact moment conditions: xi >= 1/2 infinite variance, xi >= 1 infinite mean, xi >= 1/3 no skewness
  { auto r = gevstats(0.8, 0.0, 1.0); CHECK(std::isinf(std::get<1>(r))); CHECK(std::isfinite(std::get<0>(r))); CHECK(std::isnan(std::get<2>(r))); CHECK(std::isnan(std::get<3>(r))); }
  { auto r = gevstats(1.2, 0.0, 1.0); CHECK(std::isinf(std::get<0>(r))); CHECK(std::isinf(std::get<1>(r))); }
  { auto r = gevstats(0.0, 2.0, 3.0); CK(std::get<0>(r), 2.0 + 3.0 * 0.5772156649015329, 1e-14, 1e-300); CK(std::get<1>(r), 9.0 * 1.6449340668482264, 1e-14, 1e-300); }
}
TEST(ncx2pdf_at_zero) {  // exact limits: infinite for df < 2, 0.5 exp(-nc/2) for df = 2, zero for df > 2
  CHECK(std::isinf(ncx2pdf(0.0, 1.0, 1.0)));
  CK(ncx2pdf(0.0, 2.0, 3.0), 0.11156508007421491, 1e-13, 1e-300);
  CHECK(ncx2pdf(0.0, 4.0, 3.0) == 0.0);
}
