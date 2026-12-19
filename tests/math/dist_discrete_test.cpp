// Tests for dist_discrete.hpp. Expected values were computed independently with scipy 1.18.1, numpy 2.5.4; no value comes from this C++ code.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/dist_discrete.hpp>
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

TEST(binompmf) {
  CK(binompmf(-1, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binompmf(0, 10, 0.3), 0.02824752490000002, 1e-12, 1e-300);
  CK(binompmf(1, 10, 0.3), 0.12106082099999992, 1e-12, 1e-300);
  CK(binompmf(3, 10, 0.3), 0.2668279319999998, 1e-12, 1e-300);
  CK(binompmf(3.5, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binompmf(10, 10, 0.3), 5.904899999999999e-06, 1e-12, 1e-300);
  CK(binompmf(11, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binompmf(0, 100, 0.9), 9.999999999999773e-101, 1e-12, 1e-300);
  CK(binompmf(50, 100, 0.9), 5.1997131015211576e-24, 1e-12, 1e-300);
  CK(binompmf(85, 100, 0.9), 0.03268243815379739, 1e-12, 1e-300);
  CK(binompmf(90, 100, 0.9), 0.13186534682448822, 1e-12, 1e-300);
  CK(binompmf(95, 100, 0.9), 0.03386580382355708, 1e-12, 1e-300);
  CK(binompmf(100, 100, 0.9), 2.6561398887587605e-05, 1e-12, 1e-300);
  CK(binompmf(399000, 1000000, 0.4), 0.00010138040808866336, 1e-12, 1e-300);
  CK(binompmf(400000, 1000000, 0.4), 0.0008143373049436057, 1e-12, 1e-300);
  CK(binompmf(400500, 1000000, 0.4), 0.0004836714189551971, 1e-12, 1e-300);
  CK(binompmf(402000, 1000000, 0.4), 1.964828124788057e-07, 1e-12, 1e-300);
  CK(binompmf(1000000, 1000000, 0.4), 0.0, 1e-12, 1e-300);
  CK(binompmf(0, 30, 0.0), 1.0, 1e-12, 1e-300);
  CK(binompmf(1, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binompmf(30, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binompmf(0, 12, 1.0), 0.0, 1e-12, 1e-300);
  CK(binompmf(11, 12, 1.0), 0.0, 1e-12, 1e-300);
  CK(binompmf(12, 12, 1.0), 1.0, 1e-12, 1e-300);
  CK(binompmf(-1, 10, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(binompmf(NaN, 10, 0.3));
}

TEST(binomlogpmf) {
  CK(binomlogpmf(-1, 10, 0.3), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(0, 10, 0.3), -3.5667494393873236, 1e-11, 1e-300);
  CK(binomlogpmf(1, 10, 0.3), -2.1114622067804816, 1e-11, 1e-300);
  CK(binomlogpmf(3, 10, 0.3), -1.3211512777668886, 1e-11, 1e-300);
  CK(binomlogpmf(3.5, 10, 0.3), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(10, 10, 0.3), -12.03972804325936, 1e-11, 1e-300);
  CK(binomlogpmf(11, 10, 0.3), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(0, 100, 0.9), -230.25850929940458, 1e-11, 1e-300);
  CK(binomlogpmf(50, 100, 0.9), -53.61343878057618, 1e-11, 1e-300);
  CK(binomlogpmf(85, 100, 0.9), -3.4209174048639475, 1e-11, 1e-300);
  CK(binomlogpmf(90, 100, 0.9), -2.025973976866176, 1e-11, 1e-300);
  CK(binomlogpmf(95, 100, 0.9), -3.3853495104812996, 1e-11, 1e-300);
  CK(binomlogpmf(100, 100, 0.9), -10.536051565782628, 1e-11, 1e-300);
  CK(binomlogpmf(399000, 1000000, 0.4), -9.196630699591083, 1e-11, 1e-300);
  CK(binomlogpmf(400000, 1000000, 0.4), -7.113135898255626, 1e-11, 1e-300);
  CK(binomlogpmf(400500, 1000000, 0.4), -7.634104768251564, 1e-11, 1e-300);
  CK(binomlogpmf(402000, 1000000, 0.4), -15.442690877763544, 1e-11, 1e-300);
  CK(binomlogpmf(1000000, 1000000, 0.4), -916290.731874155, 1e-11, 1e-300);
  CK(binomlogpmf(0, 30, 0.0), 0.0, 1e-11, 1e-300);
  CK(binomlogpmf(1, 30, 0.0), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(30, 30, 0.0), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(0, 12, 1.0), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(11, 12, 1.0), -Inf, 1e-11, 1e-300);
  CK(binomlogpmf(12, 12, 1.0), 0.0, 1e-11, 1e-300);
  CK(binomlogpmf(-1, 10, 1.5), NaN, 1e-11, 1e-300);
  CHECK_NAN(binomlogpmf(NaN, 10, 0.3));
}

TEST(binomcdf) {
  CK(binomcdf(-1, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binomcdf(0, 10, 0.3), 0.02824752489999999, 1e-12, 1e-300);
  CK(binomcdf(1, 10, 0.3), 0.1493083458999999, 1e-12, 1e-300);
  CK(binomcdf(3, 10, 0.3), 0.6496107184000001, 1e-12, 1e-300);
  CK(binomcdf(3.5, 10, 0.3), 0.6496107184000001, 1e-12, 1e-300);
  CK(binomcdf(10, 10, 0.3), 1.0, 1e-12, 1e-300);
  CK(binomcdf(11, 10, 0.3), 1.0, 1e-12, 1e-300);
  CK(binomcdf(0, 100, 0.9), 9.999999999999736e-101, 1e-12, 1e-300);
  CK(binomcdf(50, 100, 0.9), 5.832038785734282e-24, 1e-12, 1e-300);
  CK(binomcdf(85, 100, 0.9), 0.07257296526488091, 1e-12, 1e-300);
  CK(binomcdf(90, 100, 0.9), 0.548709834557995, 1e-12, 1e-300);
  CK(binomcdf(95, 100, 0.9), 0.9762889173365231, 1e-12, 1e-300);
  CK(binomcdf(100, 100, 0.9), 1.0, 1e-12, 1e-300);
  CK(binomcdf(399000, 1000000, 0.4), 0.020653427857575287, 1e-12, 1e-300);
  CK(binomcdf(400000, 1000000, 0.4), 0.5004343132067659, 1e-12, 1e-300);
  CK(binomcdf(400500, 1000000, 0.4), 0.8465239575713489, 1e-12, 1e-300);
  CK(binomcdf(402000, 1000000, 0.4), 0.9999777176344841, 1e-12, 1e-300);
  CK(binomcdf(1000000, 1000000, 0.4), 1.0, 1e-12, 1e-300);
  CK(binomcdf(0, 30, 0.0), 1.0, 1e-12, 1e-300);
  CK(binomcdf(1, 30, 0.0), 1.0, 1e-12, 1e-300);
  CK(binomcdf(30, 30, 0.0), 1.0, 1e-12, 1e-300);
  CK(binomcdf(0, 12, 1.0), 0.0, 1e-12, 1e-300);
  CK(binomcdf(11, 12, 1.0), 0.0, 1e-12, 1e-300);
  CK(binomcdf(12, 12, 1.0), 1.0, 1e-12, 1e-300);
  CK(binomcdf(-1, 10, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(binomcdf(NaN, 10, 0.3));
}

TEST(binomsf) {
  CK(binomsf(-1, 10, 0.3), 1.0, 1e-12, 1e-300);
  CK(binomsf(0, 10, 0.3), 0.9717524751, 1e-12, 1e-300);
  CK(binomsf(1, 10, 0.3), 0.8506916541000001, 1e-12, 1e-300);
  CK(binomsf(3, 10, 0.3), 0.35038928159999994, 1e-12, 1e-300);
  CK(binomsf(3.5, 10, 0.3), 0.35038928159999994, 1e-12, 1e-300);
  CK(binomsf(10, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binomsf(11, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binomsf(0, 100, 0.9), 1.0, 1e-12, 1e-300);
  CK(binomsf(50, 100, 0.9), 1.0, 1e-12, 1e-300);
  CK(binomsf(85, 100, 0.9), 0.9274270347351191, 1e-12, 1e-300);
  CK(binomsf(90, 100, 0.9), 0.451290165442005, 1e-12, 1e-300);
  CK(binomsf(95, 100, 0.9), 0.023711082663476858, 1e-12, 1e-300);
  CK(binomsf(100, 100, 0.9), 0.0, 1e-12, 1e-300);
  CK(binomsf(399000, 1000000, 0.4), 0.9793465721424247, 1e-12, 1e-300);
  CK(binomsf(400000, 1000000, 0.4), 0.4995656867932341, 1e-12, 1e-300);
  CK(binomsf(400500, 1000000, 0.4), 0.15347604242865112, 1e-12, 1e-300);
  CK(binomsf(402000, 1000000, 0.4), 2.2282365515918017e-05, 1e-12, 1e-300);
  CK(binomsf(1000000, 1000000, 0.4), 0.0, 1e-12, 1e-300);
  CK(binomsf(0, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binomsf(1, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binomsf(30, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binomsf(0, 12, 1.0), 1.0, 1e-12, 1e-300);
  CK(binomsf(11, 12, 1.0), 1.0, 1e-12, 1e-300);
  CK(binomsf(12, 12, 1.0), 0.0, 1e-12, 1e-300);
  CK(binomsf(-1, 10, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(binomsf(NaN, 10, 0.3));
}

TEST(binomppf) {
  CK(binomppf(0.0, 10, 0.3), -1.0, 1e-12, 1e-300);
  CK(binomppf(1e-12, 10, 0.3), 0.0, 1e-12, 1e-300);
  CK(binomppf(0.1, 10, 0.3), 1.0, 1e-12, 1e-300);
  CK(binomppf(0.5, 10, 0.3), 3.0, 1e-12, 1e-300);
  CK(binomppf(0.99, 10, 0.3), 7.0, 1e-12, 1e-300);
  CK(binomppf(0.999999999999, 10, 0.3), 10.0, 1e-12, 1e-300);
  CK(binomppf(1.0, 10, 0.3), 10.0, 1e-12, 1e-300);
  CK(binomppf(0.0, 100, 0.9), -1.0, 1e-12, 1e-300);
  CK(binomppf(0.001, 100, 0.9), 80.0, 1e-12, 1e-300);
  CK(binomppf(0.5, 100, 0.9), 90.0, 1e-12, 1e-300);
  CK(binomppf(0.999, 100, 0.9), 98.0, 1e-12, 1e-300);
  CK(binomppf(1e-06, 1000000, 0.4), 397672.0, 1e-12, 1e-300);
  CK(binomppf(0.5, 1000000, 0.4), 400000.0, 1e-12, 1e-300);
  CK(binomppf(0.99, 1000000, 0.4), 401140.0, 1e-12, 1e-300);
  CK(binomppf(0.5, 30, 0.0), 0.0, 1e-12, 1e-300);
  CK(binomppf(0.5, 12, 1.0), 12.0, 1e-12, 1e-300);
  CK(binomppf(1.0, 12, 1.0), 12.0, 1e-12, 1e-300);
  CK(binomppf(0.3, 10, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(binomppf(NaN, 10, 0.3));
}

TEST(binomstats) {
  { auto r = binomstats(10, 0.3); CK(std::get<0>(r), 3.0, 1e-12, 1e-300); CK(std::get<1>(r), 2.1, 1e-12, 1e-300); CK(std::get<2>(r), 0.27602622373694163, 1e-12, 1e-300); CK(std::get<3>(r), -0.12380952380952381, 1e-12, 1e-300); }
  { auto r = binomstats(100, 0.9); CK(std::get<0>(r), 90.0, 1e-12, 1e-300); CK(std::get<1>(r), 9.0, 1e-12, 1e-300); CK(std::get<2>(r), -0.2666666666666667, 1e-12, 1e-300); CK(std::get<3>(r), 0.05111111111111116, 1e-12, 1e-300); }
  { auto r = binomstats(1000000, 0.4); CK(std::get<0>(r), 400000.0, 1e-12, 1e-300); CK(std::get<1>(r), 239999.99999999997, 1e-12, 1e-300); CK(std::get<2>(r), 0.00040824829046386276, 1e-12, 1e-300); CK(std::get<3>(r), -1.8333333333333333e-06, 1e-12, 1e-300); }
  { auto r = binomstats(30, 0.0); CK(std::get<0>(r), 0.0, 1e-12, 1e-300); CK(std::get<1>(r), 0.0, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = binomstats(12, 1.0); CK(std::get<0>(r), 12.0, 1e-12, 1e-300); CK(std::get<1>(r), 0.0, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = binomstats(10, 1.5); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(poissonpmf) {
  CK(poissonpmf(-1, 0.5), 0.0, 1e-12, 1e-300);
  CK(poissonpmf(0, 0.5), 0.6065306597126334, 1e-12, 1e-300);
  CK(poissonpmf(1, 0.5), 0.3032653298563167, 1e-12, 1e-300);
  CK(poissonpmf(2, 0.5), 0.07581633246407918, 1e-12, 1e-300);
  CK(poissonpmf(2.5, 0.5), 0.0, 1e-12, 1e-300);
  CK(poissonpmf(10, 0.5), 1.6322616219566209e-10, 1e-12, 1e-300);
  CK(poissonpmf(0, 4), 0.01831563888873418, 1e-12, 1e-300);
  CK(poissonpmf(3, 4), 0.1953668148131646, 1e-12, 1e-300);
  CK(poissonpmf(4, 4), 0.1953668148131646, 1e-12, 1e-300);
  CK(poissonpmf(12, 4), 0.00064151232441456, 1e-12, 1e-300);
  CK(poissonpmf(30, 4), 7.960892093825626e-17, 1e-12, 1e-300);
  CK(poissonpmf(60, 100), 4.470714742875306e-06, 1e-12, 1e-300);
  CK(poissonpmf(80, 100), 0.00519785412598018, 1e-12, 1e-300);
  CK(poissonpmf(100, 100), 0.039860996809147134, 1e-12, 1e-300);
  CK(poissonpmf(120, 100), 0.005561064886513001, 1e-12, 1e-300);
  CK(poissonpmf(200, 100), 4.7169706027926175e-19, 1e-12, 1e-300);
  CK(poissonpmf(99000, 100000.0), 8.401271933936813e-06, 1e-12, 1e-300);
  CK(poissonpmf(99700, 100000.0), 0.0008052558352773764, 1e-12, 1e-300);
  CK(poissonpmf(100000, 100000.0), 0.0012615652097053005, 1e-12, 1e-300);
  CK(poissonpmf(100500, 100000.0), 0.0003612942896086919, 1e-12, 1e-300);
  CK(poissonpmf(101000, 100000.0), 8.59961239408931e-06, 1e-12, 1e-300);
  CK(poissonpmf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(poissonpmf(NaN, 0.5));
}

TEST(poissonlogpmf) {
  CK(poissonlogpmf(-1, 0.5), -Inf, 1e-11, 1e-300);
  CK(poissonlogpmf(0, 0.5), -0.5, 1e-11, 1e-300);
  CK(poissonlogpmf(1, 0.5), -1.1931471805599454, 1e-11, 1e-300);
  CK(poissonlogpmf(2, 0.5), -2.5794415416798357, 1e-11, 1e-300);
  CK(poissonlogpmf(2.5, 0.5), -Inf, 1e-11, 1e-300);
  CK(poissonlogpmf(10, 0.5), -22.535884378674968, 1e-11, 1e-300);
  CK(poissonlogpmf(0, 4), -4.0, 1e-11, 1e-300);
  CK(poissonlogpmf(3, 4), -1.6328763858683832, 1e-11, 1e-300);
  CK(poissonlogpmf(4, 4), -1.6328763858683832, 1e-11, 1e-300);
  CK(poissonlogpmf(12, 4), -7.351682162223199, 1e-11, 1e-300);
  CK(poissonlogpmf(30, 4), -37.06940551523345, 1e-11, 1e-300);
  CK(poissonlogpmf(60, 100), -12.317962264386109, 1e-11, 1e-300);
  CK(poissonlogpmf(80, 100), -5.259509406646394, 1e-11, 1e-300);
  CK(poissonlogpmf(100, 100), -3.2223569567543535, 1e-11, 1e-300);
  CK(poissonlogpmf(120, 100), -5.191965662707217, 1e-11, 1e-300);
  CK(poissonlogpmf(200, 100), -42.1979499947872, 1e-11, 1e-300);
  CK(poissonlogpmf(99000, 100000.0), -11.687127442871201, 1e-11, 1e-300);
  CK(poissonlogpmf(99700, 100000.0), -7.124350523237928, 1e-11, 1e-300);
  CK(poissonlogpmf(100000, 100000.0), -6.67540209902312, 1e-11, 1e-300);
  CK(poissonlogpmf(100500, 100000.0), -7.925817725059601, 1e-11, 1e-300);
  CK(poissonlogpmf(101000, 100000.0), -11.663793426175246, 1e-11, 1e-300);
  CK(poissonlogpmf(-1, -1.0), NaN, 1e-11, 1e-300);
  CHECK_NAN(poissonlogpmf(NaN, 0.5));
}

TEST(poissoncdf) {
  CK(poissoncdf(-1, 0.5), 0.0, 1e-12, 1e-300);
  CK(poissoncdf(0, 0.5), 0.6065306597126334, 1e-12, 1e-300);
  CK(poissoncdf(1, 0.5), 0.9097959895689501, 1e-12, 1e-300);
  CK(poissoncdf(2, 0.5), 0.9856123220330293, 1e-12, 1e-300);
  CK(poissoncdf(2.5, 0.5), 0.9856123220330293, 1e-12, 1e-300);
  CK(poissoncdf(10, 0.5), 0.9999999999922592, 1e-12, 1e-300);
  CK(poissoncdf(0, 4), 0.018315638888734186, 1e-12, 1e-300);
  CK(poissoncdf(3, 4), 0.43347012036670896, 1e-12, 1e-300);
  CK(poissoncdf(4, 4), 0.6288369351798733, 1e-12, 1e-300);
  CK(poissoncdf(12, 4), 0.9997262831771445, 1e-12, 1e-300);
  CK(poissoncdf(30, 4), 1.0, 1e-12, 1e-300);
  CK(poissoncdf(60, 100), 1.0812218170244004e-05, 1e-12, 1e-300);
  CK(poissoncdf(80, 100), 0.022649176642255638, 1e-12, 1e-300);
  CK(poissoncdf(100, 100), 0.5265621985299985, 1e-12, 1e-300);
  CK(poissoncdf(120, 100), 0.9773306709216473, 1e-12, 1e-300);
  CK(poissoncdf(200, 100), 1.0, 1e-12, 1e-300);
  CK(poissoncdf(99000, 100000.0), 0.0007742008294447384, 1e-12, 1e-300);
  CK(poissoncdf(99700, 100000.0), 0.17180710878311053, 1e-12, 1e-300);
  CK(poissoncdf(100000, 100000.0), 0.5008410430993401, 1e-12, 1e-300);
  CK(poissoncdf(100500, 100000.0), 0.943167118181506, 1e-12, 1e-300);
  CK(poissoncdf(101000, 100000.0), 0.9992087985708396, 1e-12, 1e-300);
  CK(poissoncdf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(poissoncdf(NaN, 0.5));
}

TEST(poissonsf) {
  CK(poissonsf(-1, 0.5), 1.0, 1e-12, 1e-300);
  CK(poissonsf(0, 0.5), 0.3934693402873665, 1e-12, 1e-300);
  CK(poissonsf(1, 0.5), 0.09020401043104986, 1e-12, 1e-300);
  CK(poissonsf(2, 0.5), 0.01438767796697068, 1e-12, 1e-300);
  CK(poissonsf(2.5, 0.5), 0.01438767796697068, 1e-12, 1e-300);
  CK(poissonsf(10, 0.5), 7.740840739228265e-12, 1e-12, 1e-300);
  CK(poissonsf(0, 4), 0.9816843611112658, 1e-12, 1e-300);
  CK(poissonsf(3, 4), 0.566529879633291, 1e-12, 1e-300);
  CK(poissonsf(4, 4), 0.3711630648201267, 1e-12, 1e-300);
  CK(poissonsf(12, 4), 0.000273716822855503, 1e-12, 1e-300);
  CK(poissonsf(30, 4), 1.1732435431464442e-17, 1e-12, 1e-300);
  CK(poissonsf(60, 100), 0.9999891877818298, 1e-12, 1e-300);
  CK(poissonsf(80, 100), 0.9773508233577444, 1e-12, 1e-300);
  CK(poissonsf(100, 100), 0.47343780147000153, 1e-12, 1e-300);
  CK(poissonsf(120, 100), 0.022669329078352663, 1e-12, 1e-300);
  CK(poissonsf(200, 100), 4.62617947019663e-19, 1e-12, 1e-300);
  CK(poissonsf(99000, 100000.0), 0.9992257991705553, 1e-12, 1e-300);
  CK(poissonsf(99700, 100000.0), 0.8281928912168894, 1e-12, 1e-300);
  CK(poissonsf(100000, 100000.0), 0.49915895690065987, 1e-12, 1e-300);
  CK(poissonsf(100500, 100000.0), 0.05683288181849394, 1e-12, 1e-300);
  CK(poissonsf(101000, 100000.0), 0.0007912014291604514, 1e-12, 1e-300);
  CK(poissonsf(-1, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(poissonsf(NaN, 0.5));
}

TEST(poissonppf) {
  CK(poissonppf(0.0, 0.5), -1.0, 1e-12, 1e-300);
  CK(poissonppf(1e-12, 0.5), 0.0, 1e-12, 1e-300);
  CK(poissonppf(0.3, 0.5), 0.0, 1e-12, 1e-300);
  CK(poissonppf(0.9, 0.5), 1.0, 1e-12, 1e-300);
  CK(poissonppf(0.999999999999, 0.5), 11.0, 1e-12, 1e-300);
  CK(poissonppf(1.0, 0.5), Inf, 1e-12, 1e-300);
  CK(poissonppf(1e-09, 4), 0.0, 1e-12, 1e-300);
  CK(poissonppf(0.5, 4), 4.0, 1e-12, 1e-300);
  CK(poissonppf(0.99, 4), 9.0, 1e-12, 1e-300);
  CK(poissonppf(1e-06, 100), 56.0, 1e-12, 1e-300);
  CK(poissonppf(0.5, 100), 100.0, 1e-12, 1e-300);
  CK(poissonppf(0.999, 100), 132.0, 1e-12, 1e-300);
  CK(poissonppf(0.01, 100000.0), 99265.0, 1e-12, 1e-300);
  CK(poissonppf(0.5, 100000.0), 100000.0, 1e-12, 1e-300);
  CK(poissonppf(0.99, 100000.0), 100736.0, 1e-12, 1e-300);
  CK(poissonppf(0.3, -1.0), NaN, 1e-12, 1e-300);
  CHECK_NAN(poissonppf(NaN, 0.5));
}

TEST(poissonstats) {
  { auto r = poissonstats(0.5); CK(std::get<0>(r), 0.5, 1e-12, 1e-300); CK(std::get<1>(r), 0.5, 1e-12, 1e-300); CK(std::get<2>(r), 1.4142135623730951, 1e-12, 1e-300); CK(std::get<3>(r), 2.0, 1e-12, 1e-300); }
  { auto r = poissonstats(4); CK(std::get<0>(r), 4.0, 1e-12, 1e-300); CK(std::get<1>(r), 4.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.5, 1e-12, 1e-300); CK(std::get<3>(r), 0.25, 1e-12, 1e-300); }
  { auto r = poissonstats(100); CK(std::get<0>(r), 100.0, 1e-12, 1e-300); CK(std::get<1>(r), 100.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.1, 1e-12, 1e-300); CK(std::get<3>(r), 0.01, 1e-12, 1e-300); }
  { auto r = poissonstats(100000.0); CK(std::get<0>(r), 100000.0, 1e-12, 1e-300); CK(std::get<1>(r), 100000.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.0031622776601683794, 1e-12, 1e-300); CK(std::get<3>(r), 1e-05, 1e-12, 1e-300); }
  { auto r = poissonstats(-1.0); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = poissonstats(NaN); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(geompmf) {
  CK(geompmf(0, 0.3), 0.0, 1e-12, 1e-300);
  CK(geompmf(1, 0.3), 0.3, 1e-12, 1e-300);
  CK(geompmf(2, 0.3), 0.21, 1e-12, 1e-300);
  CK(geompmf(5, 0.3), 0.07202999999999998, 1e-12, 1e-300);
  CK(geompmf(2.5, 0.3), 0.0, 1e-12, 1e-300);
  CK(geompmf(50, 0.3), 7.707707325631741e-09, 1e-12, 1e-300);
  CK(geompmf(1, 0.001), 0.001, 1e-12, 1e-300);
  CK(geompmf(100, 0.001), 0.0009056978449586677, 1e-12, 1e-300);
  CK(geompmf(1000, 0.001), 0.00036806348825922295, 1e-12, 1e-300);
  CK(geompmf(10000, 0.001), 4.521856454158983e-08, 1e-12, 1e-300);
  CK(geompmf(1, 0.5), 0.5, 1e-12, 1e-300);
  CK(geompmf(2, 0.5), 0.25, 1e-12, 1e-300);
  CK(geompmf(3, 0.5), 0.125, 1e-12, 1e-300);
  CK(geompmf(10, 0.5), 0.0009765625, 1e-12, 1e-300);
  CK(geompmf(0, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(geompmf(NaN, 0.3));
}

TEST(geomlogpmf) {
  CK(geomlogpmf(0, 0.3), -Inf, 1e-11, 1e-300);
  CK(geomlogpmf(1, 0.3), -1.2039728043259361, 1e-11, 1e-300);
  CK(geomlogpmf(2, 0.3), -1.5606477482646686, 1e-11, 1e-300);
  CK(geomlogpmf(5, 0.3), -2.6306725800808657, 1e-11, 1e-300);
  CK(geomlogpmf(2.5, 0.3), -Inf, 1e-11, 1e-300);
  CK(geomlogpmf(50, 0.3), -18.681045057323825, 1e-11, 1e-300);
  CK(geomlogpmf(1, 0.001), -6.907755278982137, 1e-11, 1e-300);
  CK(geomlogpmf(100, 0.001), -7.006804812006907, 1e-11, 1e-300);
  CK(geomlogpmf(1000, 0.001), -7.907255112232087, 1e-11, 1e-300);
  CK(geomlogpmf(10000, 0.001), -16.911758114483888, 1e-11, 1e-300);
  CK(geomlogpmf(1, 0.5), -0.6931471805599453, 1e-11, 1e-300);
  CK(geomlogpmf(2, 0.5), -1.3862943611198906, 1e-11, 1e-300);
  CK(geomlogpmf(3, 0.5), -2.0794415416798357, 1e-11, 1e-300);
  CK(geomlogpmf(10, 0.5), -6.931471805599453, 1e-11, 1e-300);
  CK(geomlogpmf(0, 1.5), NaN, 1e-11, 1e-300);
  CHECK_NAN(geomlogpmf(NaN, 0.3));
}

TEST(geomcdf) {
  CK(geomcdf(0, 0.3), 0.0, 1e-12, 1e-300);
  CK(geomcdf(1, 0.3), 0.3, 1e-12, 1e-300);
  CK(geomcdf(2, 0.3), 0.51, 1e-12, 1e-300);
  CK(geomcdf(5, 0.3), 0.8319300000000001, 1e-12, 1e-300);
  CK(geomcdf(2.5, 0.3), 0.51, 1e-12, 1e-300);
  CK(geomcdf(50, 0.3), 0.9999999820153496, 1e-12, 1e-300);
  CK(geomcdf(1, 0.001), 0.001, 1e-12, 1e-300);
  CK(geomcdf(100, 0.001), 0.09520785288629095, 1e-12, 1e-300);
  CK(geomcdf(1000, 0.001), 0.6323045752290359, 1e-12, 1e-300);
  CK(geomcdf(10000, 0.001), 0.9999548266540229, 1e-12, 1e-300);
  CK(geomcdf(1, 0.5), 0.5, 1e-12, 1e-300);
  CK(geomcdf(2, 0.5), 0.75, 1e-12, 1e-300);
  CK(geomcdf(3, 0.5), 0.875, 1e-12, 1e-300);
  CK(geomcdf(10, 0.5), 0.9990234375, 1e-12, 1e-300);
  CK(geomcdf(0, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(geomcdf(NaN, 0.3));
}

TEST(geomsf) {
  CK(geomsf(0, 0.3), 1.0, 1e-12, 1e-300);
  CK(geomsf(1, 0.3), 0.7, 1e-12, 1e-300);
  CK(geomsf(2, 0.3), 0.49, 1e-12, 1e-300);
  CK(geomsf(5, 0.3), 0.16806999999999997, 1e-12, 1e-300);
  CK(geomsf(2.5, 0.3), 0.49, 1e-12, 1e-300);
  CK(geomsf(50, 0.3), 1.798465042647409e-08, 1e-12, 1e-300);
  CK(geomsf(1, 0.001), 0.999, 1e-12, 1e-300);
  CK(geomsf(100, 0.001), 0.904792147113709, 1e-12, 1e-300);
  CK(geomsf(1000, 0.001), 0.36769542477096406, 1e-12, 1e-300);
  CK(geomsf(10000, 0.001), 4.517334597704865e-05, 1e-12, 1e-300);
  CK(geomsf(1, 0.5), 0.5, 1e-12, 1e-300);
  CK(geomsf(2, 0.5), 0.25, 1e-12, 1e-300);
  CK(geomsf(3, 0.5), 0.12500000000000003, 1e-12, 1e-300);
  CK(geomsf(10, 0.5), 0.0009765625, 1e-12, 1e-300);
  CK(geomsf(0, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(geomsf(NaN, 0.3));
}

TEST(geomppf) {
  CK(geomppf(0.0, 0.3), 0.0, 1e-12, 1e-300);
  CK(geomppf(1e-12, 0.3), 1.0, 1e-12, 1e-300);
  CK(geomppf(0.3, 0.3), 1.0, 1e-12, 1e-300);
  CK(geomppf(0.9, 0.3), 7.0, 1e-12, 1e-300);
  CK(geomppf(0.999999999999, 0.3), 78.0, 1e-12, 1e-300);
  CK(geomppf(1.0, 0.3), Inf, 1e-12, 1e-300);
  CK(geomppf(1e-09, 0.001), 1.0, 1e-12, 1e-300);
  CK(geomppf(0.5, 0.001), 693.0, 1e-12, 1e-300);
  CK(geomppf(0.99, 0.001), 4603.0, 1e-12, 1e-300);
  CK(geomppf(0.4, 0.5), 1.0, 1e-12, 1e-300);
  CK(geomppf(0.8, 0.5), 3.0, 1e-12, 1e-300);
  CK(geomppf(0.99, 0.5), 7.0, 1e-12, 1e-300);
  CK(geomppf(0.3, 1.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(geomppf(NaN, 0.3));
}

TEST(geomstats) {
  { auto r = geomstats(0.3); CK(std::get<0>(r), 3.3333333333333335, 1e-12, 1e-300); CK(std::get<1>(r), 7.777777777777779, 1e-12, 1e-300); CK(std::get<2>(r), 2.031888635868469, 1e-12, 1e-300); CK(std::get<3>(r), 6.128571428571429, 1e-12, 1e-300); }
  { auto r = geomstats(0.001); CK(std::get<0>(r), 1000.0, 1e-12, 1e-300); CK(std::get<1>(r), 999000.0, 1e-12, 1e-300); CK(std::get<2>(r), 2.0000002502502348, 1e-12, 1e-300); CK(std::get<3>(r), 6.000001001001001, 1e-12, 1e-300); }
  { auto r = geomstats(0.5); CK(std::get<0>(r), 2.0, 1e-12, 1e-300); CK(std::get<1>(r), 2.0, 1e-12, 1e-300); CK(std::get<2>(r), 2.1213203435596424, 1e-12, 1e-300); CK(std::get<3>(r), 6.5, 1e-12, 1e-300); }
  { auto r = geomstats(1.5); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = geomstats(NaN); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(nbinompmf) {
  CK(nbinompmf(-1, 5, 0.4), 0.0, 1e-12, 1e-300);
  CK(nbinompmf(0, 5, 0.4), 0.010239999999999996, 1e-12, 1e-300);
  CK(nbinompmf(1, 5, 0.4), 0.030719999999999997, 1e-12, 1e-300);
  CK(nbinompmf(5, 5, 0.4), 0.10032906239999999, 1e-12, 1e-300);
  CK(nbinompmf(10, 5, 0.4), 0.061979281588224085, 1e-12, 1e-300);
  CK(nbinompmf(60, 5, 0.4), 3.179843790915398e-10, 1e-12, 1e-300);
  CK(nbinompmf(2.5, 5, 0.4), 0.0, 1e-12, 1e-300);
  CK(nbinompmf(0, 2.5, 0.1), 0.0031622776601683794, 1e-12, 1e-300);
  CK(nbinompmf(5, 2.5, 0.1), 0.0219042261197857, 1e-12, 1e-300);
  CK(nbinompmf(20, 2.5, 0.1), 0.02832547844186493, 1e-12, 1e-300);
  CK(nbinompmf(100, 2.5, 0.1), 6.437303456049521e-05, 1e-12, 1e-300);
  CK(nbinompmf(300, 2.5, 0.1), 2.3308098328979863e-13, 1e-12, 1e-300);
  CK(nbinompmf(0, 100, 0.9), 2.65613988875875e-05, 1e-12, 1e-300);
  CK(nbinompmf(1, 100, 0.9), 0.0002656139888758756, 1e-12, 1e-300);
  CK(nbinompmf(5, 100, 0.9), 0.024426531764277445, 1e-12, 1e-300);
  CK(nbinompmf(20, 100, 0.9), 0.006521316426647551, 1e-12, 1e-300);
  CK(nbinompmf(0, 1, 0.5), 0.4999999999999998, 1e-12, 1e-300);
  CK(nbinompmf(1, 1, 0.5), 0.25000000000000006, 1e-12, 1e-300);
  CK(nbinompmf(2, 1, 0.5), 0.12499999999999997, 1e-12, 1e-300);
  CK(nbinompmf(10, 1, 0.5), 0.00048828124999999957, 1e-12, 1e-300);
  CK(nbinompmf(40000, 1000, 0.02), 2.0181232369537516e-12, 1e-12, 1e-300);
  CK(nbinompmf(49000, 1000, 0.02), 0.00025485362638047373, 1e-12, 1e-300);
  CK(nbinompmf(50000, 1000, 0.02), 0.00020424350406171625, 1e-12, 1e-300);
  CK(nbinompmf(51000, 1000, 0.02), 0.0001106193487007738, 1e-12, 1e-300);
  CK(nbinompmf(60000, 1000, 0.02), 9.09040377192063e-14, 1e-12, 1e-300);
  CK(nbinompmf(-1, 0, 0.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(nbinompmf(NaN, 5, 0.4));
}

TEST(nbinomlogpmf) {
  CK(nbinomlogpmf(-1, 5, 0.4), -Inf, 1e-11, 1e-300);
  CK(nbinomlogpmf(0, 5, 0.4), -4.581453659370775, 1e-11, 1e-300);
  CK(nbinomlogpmf(1, 5, 0.4), -3.4828413707026655, 1e-11, 1e-300);
  CK(nbinomlogpmf(5, 5, 0.4), -2.299299871249251, 1e-11, 1e-300);
  CK(nbinomlogpmf(10, 5, 0.4), -2.7809551177154592, 1e-11, 1e-300);
  CK(nbinomlogpmf(60, 5, 0.4), -21.869018856708593, 1e-11, 1e-300);
  CK(nbinomlogpmf(2.5, 5, 0.4), -Inf, 1e-11, 1e-300);
  CK(nbinomlogpmf(0, 2.5, 0.1), -5.756462732485113, 1e-11, 1e-300);
  CK(nbinomlogpmf(5, 2.5, 0.1), -3.8210756872704765, 1e-11, 1e-300);
  CK(nbinomlogpmf(20, 2.5, 0.1), -3.5639935810592624, 1e-11, 1e-300);
  CK(nbinomlogpmf(100, 2.5, 0.1), -9.650815730545554, 1e-11, 1e-300);
  CK(nbinomlogpmf(300, 2.5, 0.1), -29.087390433964913, 1e-11, 1e-300);
  CK(nbinomlogpmf(0, 100, 0.9), -10.536051565782628, 1e-11, 1e-300);
  CK(nbinomlogpmf(1, 100, 0.9), -8.233466472788603, 1e-11, 1e-300);
  CK(nbinomlogpmf(5, 100, 0.9), -3.712085370050339, 1e-11, 1e-300);
  CK(nbinomlogpmf(20, 100, 0.9), -5.032679017496321, 1e-11, 1e-300);
  CK(nbinomlogpmf(0, 1, 0.5), -0.6931471805599453, 1e-11, 1e-300);
  CK(nbinomlogpmf(1, 1, 0.5), -1.3862943611198906, 1e-11, 1e-300);
  CK(nbinomlogpmf(2, 1, 0.5), -2.0794415416798357, 1e-11, 1e-300);
  CK(nbinomlogpmf(10, 1, 0.5), -7.6246189861593985, 1e-11, 1e-300);
  CK(nbinomlogpmf(40000, 1000, 0.02), -26.928853126933177, 1e-11, 1e-300);
  CK(nbinomlogpmf(49000, 1000, 0.02), -8.274821191820934, 1e-11, 1e-300);
  CK(nbinomlogpmf(50000, 1000, 0.02), -8.496197628619711, 1e-11, 1e-300);
  CK(nbinomlogpmf(51000, 1000, 0.02), -9.109415541212229, 1e-11, 1e-300);
  CK(nbinomlogpmf(60000, 1000, 0.02), -30.028971975339573, 1e-11, 1e-300);
  CK(nbinomlogpmf(-1, 0, 0.5), NaN, 1e-11, 1e-300);
  CHECK_NAN(nbinomlogpmf(NaN, 5, 0.4));
}

TEST(nbinomcdf) {
  CK(nbinomcdf(-1, 5, 0.4), 0.0, 1e-12, 1e-300);
  CK(nbinomcdf(0, 5, 0.4), 0.010240000000000006, 1e-12, 1e-300);
  CK(nbinomcdf(1, 5, 0.4), 0.04096000000000002, 1e-12, 1e-300);
  CK(nbinomcdf(5, 5, 0.4), 0.36689674240000025, 1e-12, 1e-300);
  CK(nbinomcdf(10, 5, 0.4), 0.782722294349824, 1e-12, 1e-300);
  CK(nbinomcdf(60, 5, 0.4), 0.9999999994388786, 1e-12, 1e-300);
  CK(nbinomcdf(2.5, 5, 0.4), 0.09625600000000005, 1e-12, 1e-300);
  CK(nbinomcdf(0, 2.5, 0.1), 0.003162277660168379, 1e-12, 1e-300);
  CK(nbinomcdf(5, 2.5, 0.1), 0.07723804472829555, 1e-12, 1e-300);
  CK(nbinomcdf(20, 2.5, 0.1), 0.5307055454319093, 1e-12, 1e-300);
  CK(nbinomcdf(100, 2.5, 0.1), 0.9993309514233354, 1e-12, 1e-300);
  CK(nbinomcdf(300, 2.5, 0.1), 0.9999999999977962, 1e-12, 1e-300);
  CK(nbinomcdf(0, 100, 0.9), 2.6561398887587523e-05, 1e-12, 1e-300);
  CK(nbinomcdf(1, 100, 0.9), 0.00029217538776346363, 1e-12, 1e-300);
  CK(nbinomcdf(5, 100, 0.9), 0.04236417487153481, 1e-12, 1e-300);
  CK(nbinomcdf(20, 100, 0.9), 0.992058807751603, 1e-12, 1e-300);
  CK(nbinomcdf(0, 1, 0.5), 0.5, 1e-12, 1e-300);
  CK(nbinomcdf(1, 1, 0.5), 0.75, 1e-12, 1e-300);
  CK(nbinomcdf(2, 1, 0.5), 0.875, 1e-12, 1e-300);
  CK(nbinomcdf(10, 1, 0.5), 0.99951171875, 1e-12, 1e-300);
  CK(nbinomcdf(40000, 1000, 0.02), 4.401538346933535e-10, 1e-12, 1e-300);
  CK(nbinomcdf(49000, 1000, 0.02), 0.504332885093048, 1e-12, 1e-300);
  CK(nbinomcdf(50000, 1000, 0.02), 0.740686475144118, 1e-12, 1e-300);
  CK(nbinomcdf(51000, 1000, 0.02), 0.8982699057827763, 1e-12, 1e-300);
  CK(nbinomcdf(60000, 1000, 0.02), 0.9999999999758729, 1e-12, 1e-300);
  CK(nbinomcdf(-1, 0, 0.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(nbinomcdf(NaN, 5, 0.4));
}

TEST(nbinomsf) {
  CK(nbinomsf(-1, 5, 0.4), 1.0, 1e-12, 1e-300);
  CK(nbinomsf(0, 5, 0.4), 0.98976, 1e-12, 1e-300);
  CK(nbinomsf(1, 5, 0.4), 0.95904, 1e-12, 1e-300);
  CK(nbinomsf(5, 5, 0.4), 0.6331032575999997, 1e-12, 1e-300);
  CK(nbinomsf(10, 5, 0.4), 0.217277705650176, 1e-12, 1e-300);
  CK(nbinomsf(60, 5, 0.4), 5.611213243452209e-10, 1e-12, 1e-300);
  CK(nbinomsf(2.5, 5, 0.4), 0.903744, 1e-12, 1e-300);
  CK(nbinomsf(0, 2.5, 0.1), 0.9968377223398316, 1e-12, 1e-300);
  CK(nbinomsf(5, 2.5, 0.1), 0.9227619552717045, 1e-12, 1e-300);
  CK(nbinomsf(20, 2.5, 0.1), 0.4692944545680907, 1e-12, 1e-300);
  CK(nbinomsf(100, 2.5, 0.1), 0.0006690485766646055, 1e-12, 1e-300);
  CK(nbinomsf(300, 2.5, 0.1), 2.2038023418337447e-12, 1e-12, 1e-300);
  CK(nbinomsf(0, 100, 0.9), 0.9999734386011124, 1e-12, 1e-300);
  CK(nbinomsf(1, 100, 0.9), 0.9997078246122365, 1e-12, 1e-300);
  CK(nbinomsf(5, 100, 0.9), 0.9576358251284652, 1e-12, 1e-300);
  CK(nbinomsf(20, 100, 0.9), 0.00794119224839696, 1e-12, 1e-300);
  CK(nbinomsf(0, 1, 0.5), 0.5, 1e-12, 1e-300);
  CK(nbinomsf(1, 1, 0.5), 0.25, 1e-12, 1e-300);
  CK(nbinomsf(2, 1, 0.5), 0.125, 1e-12, 1e-300);
  CK(nbinomsf(10, 1, 0.5), 0.00048828125, 1e-12, 1e-300);
  CK(nbinomsf(40000, 1000, 0.02), 0.9999999995598462, 1e-12, 1e-300);
  CK(nbinomsf(49000, 1000, 0.02), 0.495667114906952, 1e-12, 1e-300);
  CK(nbinomsf(50000, 1000, 0.02), 0.259313524855882, 1e-12, 1e-300);
  CK(nbinomsf(51000, 1000, 0.02), 0.10173009421722373, 1e-12, 1e-300);
  CK(nbinomsf(60000, 1000, 0.02), 2.4127108441422836e-11, 1e-12, 1e-300);
  CK(nbinomsf(-1, 0, 0.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(nbinomsf(NaN, 5, 0.4));
}

TEST(nbinomppf) {
  CK(nbinomppf(0.0, 5, 0.4), -1.0, 1e-12, 1e-300);
  CK(nbinomppf(1e-12, 5, 0.4), 0.0, 1e-12, 1e-300);
  CK(nbinomppf(0.3, 5, 0.4), 5.0, 1e-12, 1e-300);
  CK(nbinomppf(0.9, 5, 0.4), 13.0, 1e-12, 1e-300);
  CK(nbinomppf(0.999999999999, 5, 0.4), 74.0, 1e-12, 1e-300);
  CK(nbinomppf(1.0, 5, 0.4), Inf, 1e-12, 1e-300);
  CK(nbinomppf(1e-09, 2.5, 0.1), 0.0, 1e-12, 1e-300);
  CK(nbinomppf(0.5, 2.5, 0.1), 19.0, 1e-12, 1e-300);
  CK(nbinomppf(0.99, 2.5, 0.1), 70.0, 1e-12, 1e-300);
  CK(nbinomppf(0.001, 100, 0.9), 2.0, 1e-12, 1e-300);
  CK(nbinomppf(0.5, 100, 0.9), 11.0, 1e-12, 1e-300);
  CK(nbinomppf(0.99, 100, 0.9), 20.0, 1e-12, 1e-300);
  CK(nbinomppf(0.4, 1, 0.5), 0.0, 1e-12, 1e-300);
  CK(nbinomppf(0.8, 1, 0.5), 2.0, 1e-12, 1e-300);
  CK(nbinomppf(1e-06, 1000, 0.02), 41913.0, 1e-12, 1e-300);
  CK(nbinomppf(0.5, 1000, 0.02), 48984.0, 1e-12, 1e-300);
  CK(nbinomppf(0.999, 1000, 0.02), 53978.0, 1e-12, 1e-300);
  CK(nbinomppf(0.3, 0, 0.5), NaN, 1e-12, 1e-300);
  CHECK_NAN(nbinomppf(NaN, 5, 0.4));
}

TEST(nbinomstats) {
  { auto r = nbinomstats(5, 0.4); CK(std::get<0>(r), 7.5, 1e-12, 1e-300); CK(std::get<1>(r), 18.749999999999996, 1e-12, 1e-300); CK(std::get<2>(r), 0.9237604307034013, 1e-12, 1e-300); CK(std::get<3>(r), 1.2533333333333334, 1e-12, 1e-300); }
  { auto r = nbinomstats(2.5, 0.1); CK(std::get<0>(r), 22.5, 1e-12, 1e-300); CK(std::get<1>(r), 224.99999999999994, 1e-12, 1e-300); CK(std::get<2>(r), 1.2666666666666666, 1e-12, 1e-300); CK(std::get<3>(r), 2.4044444444444446, 1e-12, 1e-300); }
  { auto r = nbinomstats(100, 0.9); CK(std::get<0>(r), 11.111111111111109, 1e-12, 1e-300); CK(std::get<1>(r), 12.345679012345675, 1e-12, 1e-300); CK(std::get<2>(r), 0.3478505426185218, 1e-12, 1e-300); CK(std::get<3>(r), 0.14100000000000004, 1e-12, 1e-300); }
  { auto r = nbinomstats(1, 0.5); CK(std::get<0>(r), 1.0, 1e-12, 1e-300); CK(std::get<1>(r), 2.0, 1e-12, 1e-300); CK(std::get<2>(r), 2.1213203435596424, 1e-12, 1e-300); CK(std::get<3>(r), 6.5, 1e-12, 1e-300); }
  { auto r = nbinomstats(1000, 0.02); CK(std::get<0>(r), 49000.0, 1e-12, 1e-300); CK(std::get<1>(r), 2450000.0, 1e-12, 1e-300); CK(std::get<2>(r), 0.06324877993499405, 1e-12, 1e-300); CK(std::get<3>(r), 0.006000408163265306, 1e-12, 1e-300); }
  { auto r = nbinomstats(0, 0.5); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
  { auto r = nbinomstats(NaN, 0.4); CK(std::get<0>(r), NaN, 1e-12, 1e-300); CK(std::get<1>(r), NaN, 1e-12, 1e-300); CK(std::get<2>(r), NaN, 1e-12, 1e-300); CK(std::get<3>(r), NaN, 1e-12, 1e-300); }
}

TEST(hypergeompmf) {
  CK(hypergeompmf(-1, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeompmf(0, 50, 10, 12), 0.04602034214577739, 1e-11, 1e-300);
  CK(hypergeompmf(1, 50, 10, 12), 0.1904290019825271, 1e-11, 1e-300);
  CK(hypergeompmf(3, 50, 10, 12), 0.2702863253945546, 1e-11, 1e-300);
  CK(hypergeompmf(5, 50, 10, 12), 0.038700087499674865, 1e-11, 1e-300);
  CK(hypergeompmf(8, 50, 10, 12), 3.387612701302071e-05, 1e-11, 1e-300);
  CK(hypergeompmf(12, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeompmf(13, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeompmf(0, 1000, 300, 100), 3.211636086017562e-17, 1e-11, 1e-300);
  CK(hypergeompmf(20, 1000, 300, 100), 0.006078028702719331, 1e-11, 1e-300);
  CK(hypergeompmf(30, 1000, 300, 100), 0.09147503923926442, 1e-11, 1e-300);
  CK(hypergeompmf(35, 1000, 300, 100), 0.04639117988050579, 1e-11, 1e-300);
  CK(hypergeompmf(100, 1000, 300, 100), 6.512479442698796e-59, 1e-11, 1e-300);
  CK(hypergeompmf(0, 30, 10, 5), 0.10879541914024672, 1e-11, 1e-300);
  CK(hypergeompmf(1, 30, 10, 5), 0.339985684813271, 1e-11, 1e-300);
  CK(hypergeompmf(2, 30, 10, 5), 0.35998484274346343, 1e-11, 1e-300);
  CK(hypergeompmf(5, 30, 10, 5), 0.0017683465959328027, 1e-11, 1e-300);
  CK(hypergeompmf(39, 200, 50, 190), 0.0, 1e-11, 1e-300);
  CK(hypergeompmf(40, 200, 50, 190), 4.5754203369316737e-07, 1e-11, 1e-300);
  CK(hypergeompmf(45, 200, 50, 190), 0.055830842233618075, 1e-11, 1e-300);
  CK(hypergeompmf(49, 200, 50, 190), 0.1847291822838404, 1e-11, 1e-300);
  CK(hypergeompmf(50, 200, 50, 190), 0.05209362940404299, 1e-11, 1e-300);
  CK(hypergeompmf(450, 1000000, 500000, 1000), 0.00016863586921372757, 1e-11, 1e-300);
  CK(hypergeompmf(500, 1000000, 500000, 1000), 0.025237640148405797, 1e-11, 1e-300);
  CK(hypergeompmf(520, 1000000, 500000, 1000), 0.01133757435016238, 1e-11, 1e-300);
  CK(hypergeompmf(560, 1000000, 500000, 1000), 1.851815831390749e-05, 1e-11, 1e-300);
  CK(hypergeompmf(-1, 10, 11, 3), NaN, 1e-11, 1e-300);
  CHECK_NAN(hypergeompmf(NaN, 50, 10, 12));
}

TEST(hypergeomlogpmf) {
  CK(hypergeomlogpmf(-1, 50, 10, 12), -Inf, 1e-11, 1e-300);
  CK(hypergeomlogpmf(0, 50, 10, 12), -3.078671759683359, 1e-11, 1e-300);
  CK(hypergeomlogpmf(1, 50, 10, 12), -1.658475846887787, 1e-11, 1e-300);
  CK(hypergeomlogpmf(3, 50, 10, 12), -1.308273417454672, 1e-11, 1e-300);
  CK(hypergeomlogpmf(5, 50, 10, 12), -3.2519134179754463, 1e-11, 1e-300);
  CK(hypergeomlogpmf(8, 50, 10, 12), -10.292800009560766, 1e-11, 1e-300);
  CK(hypergeomlogpmf(12, 50, 10, 12), -Inf, 1e-11, 1e-300);
  CK(hypergeomlogpmf(13, 50, 10, 12), -Inf, 1e-11, 1e-300);
  CK(hypergeomlogpmf(0, 1000, 300, 100), -37.977166089484065, 1e-11, 1e-300);
  CK(hypergeomlogpmf(20, 1000, 300, 100), -5.103074862103272, 1e-11, 1e-300);
  CK(hypergeomlogpmf(30, 1000, 300, 100), -2.391689139115336, 1e-11, 1e-300);
  CK(hypergeomlogpmf(35, 1000, 300, 100), -3.070645926601293, 1e-11, 1e-300);
  CK(hypergeomlogpmf(100, 1000, 300, 100), -133.97880023616554, 1e-11, 1e-300);
  CK(hypergeomlogpmf(0, 30, 10, 5), -2.218286048937051, 1e-11, 1e-300);
  CK(hypergeomlogpmf(1, 30, 10, 5), -1.0788517657486862, 1e-11, 1e-300);
  CK(hypergeomlogpmf(2, 30, 10, 5), -1.0216933519087374, 1e-11, 1e-300);
  CK(hypergeomlogpmf(5, 30, 10, 5), -6.3377102955561755, 1e-11, 1e-300);
  CK(hypergeomlogpmf(39, 200, 50, 190), -Inf, 1e-11, 1e-300);
  CK(hypergeomlogpmf(40, 200, 50, 190), -14.597397079526305, 1e-11, 1e-300);
  CK(hypergeomlogpmf(45, 200, 50, 190), -2.885428834091799, 1e-11, 1e-300);
  CK(hypergeomlogpmf(49, 200, 50, 190), -1.6888644059691045, 1e-11, 1e-300);
  CK(hypergeomlogpmf(50, 200, 50, 190), -2.954712614013128, 1e-11, 1e-300);
  CK(hypergeomlogpmf(450, 1000000, 500000, 1000), -8.687768787611658, 1e-11, 1e-300);
  CK(hypergeomlogpmf(500, 1000000, 500000, 1000), -3.679418742177588, 1e-11, 1e-300);
  CK(hypergeomlogpmf(520, 1000000, 500000, 1000), -4.479632905664931, 1e-11, 1e-300);
  CK(hypergeomlogpmf(560, 1000000, 500000, 1000), -10.896758776784582, 1e-11, 1e-300);
  CK(hypergeomlogpmf(-1, 10, 11, 3), NaN, 1e-11, 1e-300);
  CHECK_NAN(hypergeomlogpmf(NaN, 50, 10, 12));
}

TEST(hypergeomcdf) {
  CK(hypergeomcdf(-1, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeomcdf(0, 50, 10, 12), 0.04602034214577739, 1e-11, 1e-300);
  CK(hypergeomcdf(1, 50, 10, 12), 0.2364493441283045, 1e-11, 1e-300);
  CK(hypergeomcdf(3, 50, 10, 12), 0.8209435227940288, 1e-11, 1e-300);
  CK(hypergeomcdf(5, 50, 10, 12), 0.992675161073836, 1e-11, 1e-300);
  CK(hypergeomcdf(8, 50, 10, 12), 0.9999991797340512, 1e-11, 1e-300);
  CK(hypergeomcdf(12, 50, 10, 12), 1.0, 1e-11, 1e-300);
  CK(hypergeomcdf(13, 50, 10, 12), 1.0, 1e-11, 1e-300);
  CK(hypergeomcdf(0, 1000, 300, 100), 3.211636086017562e-17, 1e-11, 1e-300);
  CK(hypergeomcdf(20, 1000, 300, 100), 0.012444265273186704, 1e-11, 1e-300);
  CK(hypergeomcdf(30, 1000, 300, 100), 0.5505633949437034, 1e-11, 1e-300);
  CK(hypergeomcdf(35, 1000, 300, 100), 0.8959510732647952, 1e-11, 1e-300);
  CK(hypergeomcdf(100, 1000, 300, 100), 1.0, 1e-11, 1e-300);
  CK(hypergeomcdf(0, 30, 10, 5), 0.10879541914024672, 1e-11, 1e-300);
  CK(hypergeomcdf(1, 30, 10, 5), 0.4487811039535177, 1e-11, 1e-300);
  CK(hypergeomcdf(2, 30, 10, 5), 0.8087659466969812, 1e-11, 1e-300);
  CK(hypergeomcdf(5, 30, 10, 5), 1.0, 1e-11, 1e-300);
  CK(hypergeomcdf(39, 200, 50, 190), 0.0, 1e-11, 1e-300);
  CK(hypergeomcdf(40, 200, 50, 190), 4.5754203369316737e-07, 1e-11, 1e-300);
  CK(hypergeomcdf(45, 200, 50, 190), 0.07290811515345345, 1e-11, 1e-300);
  CK(hypergeomcdf(49, 200, 50, 190), 0.9479063705959571, 1e-11, 1e-300);
  CK(hypergeomcdf(50, 200, 50, 190), 1.0, 1e-11, 1e-300);
  CK(hypergeomcdf(450, 1000000, 500000, 1000), 0.0008606640423984148, 1e-11, 1e-300);
  CK(hypergeomcdf(500, 1000000, 500000, 1000), 0.5126188200742029, 1e-11, 1e-300);
  CK(hypergeomcdf(520, 1000000, 500000, 1000), 0.902728467811013, 1e-11, 1e-300);
  CK(hypergeomcdf(560, 1000000, 500000, 1000), 0.9999366126688588, 1e-11, 1e-300);
  CK(hypergeomcdf(-1, 10, 11, 3), NaN, 1e-11, 1e-300);
  CHECK_NAN(hypergeomcdf(NaN, 50, 10, 12));
}

TEST(hypergeomsf) {
  CK(hypergeomsf(-1, 50, 10, 12), 1.0, 1e-11, 1e-300);
  CK(hypergeomsf(0, 50, 10, 12), 0.9539796578542226, 1e-11, 1e-300);
  CK(hypergeomsf(1, 50, 10, 12), 0.7635506558716955, 1e-11, 1e-300);
  CK(hypergeomsf(3, 50, 10, 12), 0.17905647720597115, 1e-11, 1e-300);
  CK(hypergeomsf(5, 50, 10, 12), 0.007324838926163932, 1e-11, 1e-300);
  CK(hypergeomsf(8, 50, 10, 12), 8.202659488532912e-07, 1e-11, 1e-300);
  CK(hypergeomsf(12, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeomsf(13, 50, 10, 12), 0.0, 1e-11, 1e-300);
  CK(hypergeomsf(0, 1000, 300, 100), 1.0, 1e-11, 1e-300);
  CK(hypergeomsf(20, 1000, 300, 100), 0.9875557347268134, 1e-11, 1e-300);
  CK(hypergeomsf(30, 1000, 300, 100), 0.4494366050562966, 1e-11, 1e-300);
  CK(hypergeomsf(35, 1000, 300, 100), 0.10404892673520484, 1e-11, 1e-300);
  CK(hypergeomsf(100, 1000, 300, 100), 0.0, 1e-11, 1e-300);
  CK(hypergeomsf(0, 30, 10, 5), 0.8912045808597533, 1e-11, 1e-300);
  CK(hypergeomsf(1, 30, 10, 5), 0.5512188960464822, 1e-11, 1e-300);
  CK(hypergeomsf(2, 30, 10, 5), 0.19123405330301882, 1e-11, 1e-300);
  CK(hypergeomsf(5, 30, 10, 5), 0.0, 1e-11, 1e-300);
  CK(hypergeomsf(39, 200, 50, 190), 1.0, 1e-11, 1e-300);
  CK(hypergeomsf(40, 200, 50, 190), 0.9999995424579663, 1e-11, 1e-300);
  CK(hypergeomsf(45, 200, 50, 190), 0.9270918848465466, 1e-11, 1e-300);
  CK(hypergeomsf(49, 200, 50, 190), 0.05209362940404299, 1e-11, 1e-300);
  CK(hypergeomsf(50, 200, 50, 190), 0.0, 1e-11, 1e-300);
  CK(hypergeomsf(450, 1000000, 500000, 1000), 0.9991393359576016, 1e-11, 1e-300);
  CK(hypergeomsf(500, 1000000, 500000, 1000), 0.4873811799257971, 1e-11, 1e-300);
  CK(hypergeomsf(520, 1000000, 500000, 1000), 0.09727153218898699, 1e-11, 1e-300);
  CK(hypergeomsf(560, 1000000, 500000, 1000), 6.338733114120947e-05, 1e-11, 1e-300);
  CK(hypergeomsf(-1, 10, 11, 3), NaN, 1e-11, 1e-300);
  CHECK_NAN(hypergeomsf(NaN, 50, 10, 12));
}

TEST(hypergeomppf) {
  CK(hypergeomppf(0.0, 50, 10, 12), -1.0, 1e-12, 1e-300);
  CK(hypergeomppf(1e-12, 50, 10, 12), 0.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.3, 50, 10, 12), 2.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.9, 50, 10, 12), 4.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.999999999999, 50, 10, 12), 10.0, 1e-12, 1e-300);
  CK(hypergeomppf(1.0, 50, 10, 12), 10.0, 1e-12, 1e-300);
  CK(hypergeomppf(1e-09, 1000, 300, 100), 7.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.5, 1000, 300, 100), 30.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.99, 1000, 300, 100), 40.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.2, 30, 10, 5), 1.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.9, 30, 10, 5), 3.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.01, 200, 50, 190), 44.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.5, 200, 50, 190), 48.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.99, 200, 50, 190), 50.0, 1e-12, 1e-300);
  CK(hypergeomppf(1e-06, 1000000, 500000, 1000), 425.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.5, 1000000, 500000, 1000), 500.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.999, 1000000, 500000, 1000), 549.0, 1e-12, 1e-300);
  CK(hypergeomppf(0.3, 10, 11, 3), NaN, 1e-12, 1e-300);
  CHECK_NAN(hypergeomppf(NaN, 50, 10, 12));
}

TEST(hypergeomstats) {
  { auto r = hypergeomstats(50, 10, 12); CK(std::get<0>(r), 2.4, 1e-10, 1e-300); CK(std::get<1>(r), 1.4889795918367348, 1e-10, 1e-300); CK(std::get<2>(r), 0.26634159016854425, 1e-10, 1e-300); CK(std::get<3>(r), -0.12090419699514744, 1e-10, 1e-300); }
  { auto r = hypergeomstats(1000, 300, 100); CK(std::get<0>(r), 30.0, 1e-10, 1e-300); CK(std::get<1>(r), 18.91891891891892, 1e-10, 1e-300); CK(std::get<2>(r), 0.07371761552559326, 1e-10, 1e-300); CK(std::get<3>(r), -0.01233043533692977, 1e-10, 1e-300); }
  { auto r = hypergeomstats(30, 10, 5); CK(std::get<0>(r), 1.6666666666666667, 1e-10, 1e-300); CK(std::get<1>(r), 0.9578544061302682, 1e-10, 1e-300); CK(std::get<2>(r), 0.24327694808466285, 1e-10, 1e-300); CK(std::get<3>(r), -0.26571428571428574, 1e-10, 1e-300); }
  { auto r = hypergeomstats(200, 50, 190); CK(std::get<0>(r), 47.5, 1e-10, 1e-300); CK(std::get<1>(r), 1.7902010050251256, 1e-10, 1e-300); CK(std::get<2>(r), -0.3397241501389293, 1e-10, 1e-300); CK(std::get<3>(r), -0.07909714294966766, 1e-10, 1e-300); }
  { auto r = hypergeomstats(1000000, 500000, 1000); CK(std::get<0>(r), 500.0, 1e-10, 1e-300); CK(std::get<1>(r), 249.75024975024974, 1e-10, 1e-300); CK(std::get<2>(r), 0.0, 1e-10, 1e-300); CK(std::get<3>(r), -0.0019960059880179642, 1e-10, 1e-300); }
  { auto r = hypergeomstats(10, 11, 3); CK(std::get<0>(r), NaN, 1e-10, 1e-300); CK(std::get<1>(r), NaN, 1e-10, 1e-300); CK(std::get<2>(r), NaN, 1e-10, 1e-300); CK(std::get<3>(r), NaN, 1e-10, 1e-300); }
}

TEST(dunifpmf) {
  CK(dunifpmf(0, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(1, 1, 6), 0.16666666666666666, 1e-14, 1e-300);
  CK(dunifpmf(3, 1, 6), 0.16666666666666666, 1e-14, 1e-300);
  CK(dunifpmf(3.5, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(6, 1, 6), 0.16666666666666666, 1e-14, 1e-300);
  CK(dunifpmf(7, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(-4, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(-3, -3, 3), 0.14285714285714285, 1e-14, 1e-300);
  CK(dunifpmf(0, -3, 3), 0.14285714285714285, 1e-14, 1e-300);
  CK(dunifpmf(3, -3, 3), 0.14285714285714285, 1e-14, 1e-300);
  CK(dunifpmf(4, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(-1, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(0, 0, 99999), 1e-05, 1e-14, 1e-300);
  CK(dunifpmf(50000, 0, 99999), 1e-05, 1e-14, 1e-300);
  CK(dunifpmf(99999, 0, 99999), 1e-05, 1e-14, 1e-300);
  CK(dunifpmf(100000, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifpmf(0, 5, 1), NaN, 1e-14, 1e-300);
  CHECK_NAN(dunifpmf(NaN, 1, 6));
}

TEST(dunifcdf) {
  CK(dunifcdf(0, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifcdf(1, 1, 6), 0.16666666666666666, 1e-14, 1e-300);
  CK(dunifcdf(3, 1, 6), 0.5, 1e-14, 1e-300);
  CK(dunifcdf(3.5, 1, 6), 0.5, 1e-14, 1e-300);
  CK(dunifcdf(6, 1, 6), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(7, 1, 6), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(-4, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifcdf(-3, -3, 3), 0.14285714285714285, 1e-14, 1e-300);
  CK(dunifcdf(0, -3, 3), 0.5714285714285714, 1e-14, 1e-300);
  CK(dunifcdf(3, -3, 3), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(4, -3, 3), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(-1, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifcdf(0, 0, 99999), 1e-05, 1e-14, 1e-300);
  CK(dunifcdf(50000, 0, 99999), 0.50001, 1e-14, 1e-300);
  CK(dunifcdf(99999, 0, 99999), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(100000, 0, 99999), 1.0, 1e-14, 1e-300);
  CK(dunifcdf(0, 5, 1), NaN, 1e-14, 1e-300);
  CHECK_NAN(dunifcdf(NaN, 1, 6));
}

TEST(dunifsf) {
  CK(dunifsf(0, 1, 6), 1.0, 1e-14, 1e-300);
  CK(dunifsf(1, 1, 6), 0.8333333333333334, 1e-14, 1e-300);
  CK(dunifsf(3, 1, 6), 0.5, 1e-14, 1e-300);
  CK(dunifsf(3.5, 1, 6), 0.5, 1e-14, 1e-300);
  CK(dunifsf(6, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifsf(7, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifsf(-4, -3, 3), 1.0, 1e-14, 1e-300);
  CK(dunifsf(-3, -3, 3), 0.8571428571428572, 1e-14, 1e-300);
  CK(dunifsf(0, -3, 3), 0.4285714285714286, 1e-14, 1e-300);
  CK(dunifsf(3, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifsf(4, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifsf(-1, 0, 99999), 1.0, 1e-14, 1e-300);
  CK(dunifsf(0, 0, 99999), 0.99999, 1e-14, 1e-300);
  CK(dunifsf(50000, 0, 99999), 0.49999000000000005, 1e-14, 1e-300);
  CK(dunifsf(99999, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifsf(100000, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifsf(0, 5, 1), NaN, 1e-14, 1e-300);
  CHECK_NAN(dunifsf(NaN, 1, 6));
}

TEST(dunifppf) {
  CK(dunifppf(0.0, 1, 6), 0.0, 1e-14, 1e-300);
  CK(dunifppf(0.05, 1, 6), 1.0, 1e-14, 1e-300);
  CK(dunifppf(0.4, 1, 6), 3.0, 1e-14, 1e-300);
  CK(dunifppf(0.99, 1, 6), 6.0, 1e-14, 1e-300);
  CK(dunifppf(1.0, 1, 6), 6.0, 1e-14, 1e-300);
  CK(dunifppf(0.0, -3, 3), -4.0, 1e-14, 1e-300);
  CK(dunifppf(0.3, -3, 3), -1.0, 1e-14, 1e-300);
  CK(dunifppf(0.55, -3, 3), 0.0, 1e-14, 1e-300);
  CK(dunifppf(0.99, -3, 3), 3.0, 1e-14, 1e-300);
  CK(dunifppf(1.0, -3, 3), 3.0, 1e-14, 1e-300);
  CK(dunifppf(0.0, 0, 99999), -1.0, 1e-14, 1e-300);
  CK(dunifppf(1e-06, 0, 99999), 0.0, 1e-14, 1e-300);
  CK(dunifppf(0.123456, 0, 99999), 12345.0, 1e-14, 1e-300);
  CK(dunifppf(0.5, 0, 99999), 49999.0, 1e-14, 1e-300);
  CK(dunifppf(1.0, 0, 99999), 99999.0, 1e-14, 1e-300);
  CK(dunifppf(0.3, 5, 1), NaN, 1e-14, 1e-300);
  CHECK_NAN(dunifppf(NaN, 1, 6));
}

TEST(dunifstats) {
  { auto r = dunifstats(1, 6); CK(std::get<0>(r), 3.5, 1e-13, 1e-300); CK(std::get<1>(r), 2.9166666666666665, 1e-13, 1e-300); CK(std::get<2>(r), 0.0, 1e-13, 1e-300); CK(std::get<3>(r), -1.2685714285714285, 1e-13, 1e-300); }
  { auto r = dunifstats(-3, 3); CK(std::get<0>(r), 0.0, 1e-13, 1e-300); CK(std::get<1>(r), 4.0, 1e-13, 1e-300); CK(std::get<2>(r), 0.0, 1e-13, 1e-300); CK(std::get<3>(r), -1.25, 1e-13, 1e-300); }
  { auto r = dunifstats(0, 99999); CK(std::get<0>(r), 49999.5, 1e-13, 1e-300); CK(std::get<1>(r), 833333333.25, 1e-13, 1e-300); CK(std::get<2>(r), 0.0, 1e-13, 1e-300); CK(std::get<3>(r), -1.20000000024, 1e-13, 1e-300); }
  { auto r = dunifstats(5, 1); CK(std::get<0>(r), NaN, 1e-13, 1e-300); CK(std::get<1>(r), NaN, 1e-13, 1e-300); CK(std::get<2>(r), NaN, 1e-13, 1e-300); CK(std::get<3>(r), NaN, 1e-13, 1e-300); }
}

TEST(bernoullipmf) {
  CK(bernoullipmf(-1, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullipmf(0, 0.3), 0.7000000000000002, 1e-14, 1e-300);
  CK(bernoullipmf(0.5, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullipmf(1, 0.3), 0.3, 1e-14, 1e-300);
  CK(bernoullipmf(2, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullipmf(0, 0.9), 0.10000000000000003, 1e-14, 1e-300);
  CK(bernoullipmf(1, 0.9), 0.9, 1e-14, 1e-300);
  CK(bernoullipmf(-1, 1.5), NaN, 1e-14, 1e-300);
  CHECK_NAN(bernoullipmf(NaN, 0.3));
}

TEST(bernoullicdf) {
  CK(bernoullicdf(-1, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullicdf(0, 0.3), 0.7, 1e-14, 1e-300);
  CK(bernoullicdf(0.5, 0.3), 0.7, 1e-14, 1e-300);
  CK(bernoullicdf(1, 0.3), 1.0, 1e-14, 1e-300);
  CK(bernoullicdf(2, 0.3), 1.0, 1e-14, 1e-300);
  CK(bernoullicdf(0, 0.9), 0.09999999999999998, 1e-14, 1e-300);
  CK(bernoullicdf(1, 0.9), 1.0, 1e-14, 1e-300);
  CK(bernoullicdf(-1, 1.5), NaN, 1e-14, 1e-300);
  CHECK_NAN(bernoullicdf(NaN, 0.3));
}

TEST(bernoullisf) {
  CK(bernoullisf(-1, 0.3), 1.0, 1e-14, 1e-300);
  CK(bernoullisf(0, 0.3), 0.3, 1e-14, 1e-300);
  CK(bernoullisf(0.5, 0.3), 0.3, 1e-14, 1e-300);
  CK(bernoullisf(1, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullisf(2, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullisf(0, 0.9), 0.9, 1e-14, 1e-300);
  CK(bernoullisf(1, 0.9), 0.0, 1e-14, 1e-300);
  CK(bernoullisf(-1, 1.5), NaN, 1e-14, 1e-300);
  CHECK_NAN(bernoullisf(NaN, 0.3));
}

TEST(bernoullippf) {
  CK(bernoullippf(0.0, 0.3), -1.0, 1e-14, 1e-300);
  CK(bernoullippf(0.1, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullippf(0.69, 0.3), 0.0, 1e-14, 1e-300);
  CK(bernoullippf(0.71, 0.3), 1.0, 1e-14, 1e-300);
  CK(bernoullippf(1.0, 0.3), 1.0, 1e-14, 1e-300);
  CK(bernoullippf(0.05, 0.9), 0.0, 1e-14, 1e-300);
  CK(bernoullippf(0.095, 0.9), 0.0, 1e-14, 1e-300);
  CK(bernoullippf(0.11, 0.9), 1.0, 1e-14, 1e-300);
  CK(bernoullippf(0.3, 1.5), NaN, 1e-14, 1e-300);
  CHECK_NAN(bernoullippf(NaN, 0.3));
}

TEST(bernoullistats) {
  { auto r = bernoullistats(0.3); CK(std::get<0>(r), 0.3, 1e-13, 1e-300); CK(std::get<1>(r), 0.21, 1e-13, 1e-300); CK(std::get<2>(r), 0.8728715609439694, 1e-13, 1e-300); CK(std::get<3>(r), -1.2380952380952381, 1e-13, 1e-300); }
  { auto r = bernoullistats(0.9); CK(std::get<0>(r), 0.9, 1e-13, 1e-300); CK(std::get<1>(r), 0.08999999999999997, 1e-13, 1e-300); CK(std::get<2>(r), -2.6666666666666705, 1e-13, 1e-300); CK(std::get<3>(r), 5.111111111111155, 1e-13, 1e-300); }
  { auto r = bernoullistats(1.5); CK(std::get<0>(r), NaN, 1e-13, 1e-300); CK(std::get<1>(r), NaN, 1e-13, 1e-300); CK(std::get<2>(r), NaN, 1e-13, 1e-300); CK(std::get<3>(r), NaN, 1e-13, 1e-300); }
  { auto r = bernoullistats(NaN); CK(std::get<0>(r), NaN, 1e-13, 1e-300); CK(std::get<1>(r), NaN, 1e-13, 1e-300); CK(std::get<2>(r), NaN, 1e-13, 1e-300); CK(std::get<3>(r), NaN, 1e-13, 1e-300); }
}

TEST(betabinompmf) {
  CK(betabinompmf(-1, 10, 2, 3), 0.0, 1e-11, 1e-300);
  CK(betabinompmf(0, 10, 2, 3), 0.06593406593406595, 1e-11, 1e-300);
  CK(betabinompmf(1, 10, 2, 3), 0.1098901098901098, 1e-11, 1e-300);
  CK(betabinompmf(4, 10, 2, 3), 0.13986013986013976, 1e-11, 1e-300);
  CK(betabinompmf(10, 10, 2, 3), 0.010989010989010992, 1e-11, 1e-300);
  CK(betabinompmf(11, 10, 2, 3), 0.0, 1e-11, 1e-300);
  CK(betabinompmf(2.5, 10, 2, 3), 0.0, 1e-11, 1e-300);
  CK(betabinompmf(0, 100, 0.5, 0.5), 0.05634847900926023, 1e-11, 1e-300);
  CK(betabinompmf(1, 100, 0.5, 0.5), 0.02831581859761753, 1e-11, 1e-300);
  CK(betabinompmf(50, 100, 0.5, 0.5), 0.006334446707873078, 1e-11, 1e-300);
  CK(betabinompmf(99, 100, 0.5, 0.5), 0.02831581859761753, 1e-11, 1e-300);
  CK(betabinompmf(100, 100, 0.5, 0.5), 0.05634847900926023, 1e-11, 1e-300);
  CK(betabinompmf(30, 50, 20, 5), 0.01142746936043318, 1e-11, 1e-300);
  CK(betabinompmf(40, 50, 20, 5), 0.07978992724497276, 1e-11, 1e-300);
  CK(betabinompmf(45, 50, 20, 5), 0.06267741001930431, 1e-11, 1e-300);
  CK(betabinompmf(50, 50, 20, 5), 0.0026385637035839385, 1e-11, 1e-300);
  CK(betabinompmf(-1, 10, -1.0, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(betabinompmf(NaN, 10, 2, 3));
}

TEST(betabinomcdf) {
  CK(betabinomcdf(-1, 10, 2, 3), 0.0, 1e-11, 1e-300);
  CK(betabinomcdf(0, 10, 2, 3), 0.06593406593406595, 1e-11, 1e-300);
  CK(betabinomcdf(1, 10, 2, 3), 0.17582417582417575, 1e-11, 1e-300);
  CK(betabinomcdf(4, 10, 2, 3), 0.5944055944055944, 1e-11, 1e-300);
  CK(betabinomcdf(10, 10, 2, 3), 1.0, 1e-11, 1e-300);
  CK(betabinomcdf(11, 10, 2, 3), 1.0, 1e-11, 1e-300);
  CK(betabinomcdf(2.5, 10, 2, 3), 0.3106893106893106, 1e-11, 1e-300);
  CK(betabinomcdf(0, 100, 0.5, 0.5), 0.05634847900926023, 1e-11, 1e-300);
  CK(betabinomcdf(1, 100, 0.5, 0.5), 0.08466429760687777, 1e-11, 1e-300);
  CK(betabinomcdf(50, 100, 0.5, 0.5), 0.5031672233539565, 1e-11, 1e-300);
  CK(betabinomcdf(99, 100, 0.5, 0.5), 0.9436515209907798, 1e-11, 1e-300);
  CK(betabinomcdf(100, 100, 0.5, 0.5), 1.0, 1e-11, 1e-300);
  CK(betabinomcdf(30, 50, 20, 5), 0.03789467471537036, 1e-11, 1e-300);
  CK(betabinomcdf(40, 50, 20, 5), 0.49937879358885584, 1e-11, 1e-300);
  CK(betabinomcdf(45, 50, 20, 5), 0.8833846580687679, 1e-11, 1e-300);
  CK(betabinomcdf(50, 50, 20, 5), 1.0, 1e-11, 1e-300);
  CK(betabinomcdf(-1, 10, -1.0, 2), NaN, 1e-11, 1e-300);
  CHECK_NAN(betabinomcdf(NaN, 10, 2, 3));
}

TEST(betabinomstats) {
  { auto r = betabinomstats(10, 2, 3); CK(std::get<0>(r), 4.0, 1e-11, 1e-300); CK(std::get<1>(r), 6.0, 1e-11, 1e-300); CK(std::get<2>(r), 0.2916059217599022, 1e-11, 1e-300); CK(std::get<3>(r), -0.6904761904761907, 1e-11, 1e-300); }
  { auto r = betabinomstats(100, 0.5, 0.5); CK(std::get<0>(r), 50.0, 1e-11, 1e-300); CK(std::get<1>(r), 1262.5, 1e-11, 1e-300); CK(std::get<2>(r), 0.0, 1e-11, 1e-300); CK(std::get<3>(r), -1.50009900990099, 1e-11, 1e-300); }
  { auto r = betabinomstats(50, 20, 5); CK(std::get<0>(r), 40.0, 1e-11, 1e-300); CK(std::get<1>(r), 23.076923076923073, 1e-11, 1e-300); CK(std::get<2>(r), -0.578240555407259, 1e-11, 1e-300); CK(std::get<3>(r), 0.25, 1e-11, 1e-300); }
  { auto r = betabinomstats(10, -1.0, 2); CK(std::get<0>(r), NaN, 1e-11, 1e-300); CK(std::get<1>(r), NaN, 1e-11, 1e-300); CK(std::get<2>(r), NaN, 1e-11, 1e-300); CK(std::get<3>(r), NaN, 1e-11, 1e-300); }
}

TEST(poisson_zero_rate) {  // lambda = 0 is the point mass at 0
  CK(poissonpmf(0.0, 0.0), 1.0, 1e-15, 1e-300);
  CK(poissonpmf(1.0, 0.0), 0.0, 1e-15, 1e-300);
  CK(poissoncdf(0.0, 0.0), 1.0, 1e-15, 1e-300);
  CK(poissonsf(0.0, 0.0), 0.0, 1e-15, 1e-300);
  CK(poissonppf(0.5, 0.0), 0.0, 1e-15, 1e-300);
}
TEST(geom_certain_success) {  // p = 1: the first trial always succeeds
  CK(geompmf(1.0, 1.0), 1.0, 1e-15, 1e-300);
  CK(geompmf(2.0, 1.0), 0.0, 1e-15, 1e-300);
  CK(geomcdf(1.0, 1.0), 1.0, 1e-15, 1e-300);
  CK(geomppf(0.3, 1.0), 1.0, 1e-15, 1e-300);
  CK(geomppf(0.75, 0.5), 2.0, 1e-15, 1e-300);  // exact boundary: cdf(2) = 0.75
}
TEST(bernoulli_degenerate) {
  CK(bernoullipmf(0.0, 0.0), 1.0, 1e-15, 1e-300);
  CK(bernoullipmf(1.0, 1.0), 1.0, 1e-15, 1e-300);
  CK(bernoullippf(0.5, 0.0), 0.0, 1e-15, 1e-300);
  CK(bernoullippf(0.5, 1.0), 1.0, 1e-15, 1e-300);
}
TEST(hypergeom_noninteger_k) {  // non-integer counts: pmf 0, cdf/sf use floor(k)
  CK(hypergeompmf(2.5, 50, 10, 12), 0.0, 1e-15, 1e-300);
  CK(hypergeomcdf(2.5, 50, 10, 12), hypergeomcdf(2.0, 50, 10, 12), 1e-15, 1e-300);
  CK(hypergeomsf(2.5, 50, 10, 12), hypergeomsf(2.0, 50, 10, 12), 1e-15, 1e-300);
}
