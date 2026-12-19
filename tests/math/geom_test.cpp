// Tests for geom.hpp: haversine / bearing / destination, polygon area-centroid-containment, convex hull, segments, 2D-3D rotations, quaternions, slerp.
// Expected values come from shapely / scipy.spatial.transform / scikit-learn / numpy (reference source at the end of this file); none from this C++.
#include <scrub/math/geom.hpp>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>
#include "check.hpp"
using V = std::vector<double>;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;

namespace {
[[maybe_unused]] std::vector<std::int64_t> IV(const V& v) { return std::vector<std::int64_t>(v.begin(), v.end()); }
[[maybe_unused]] Matrix MR(const V& flat, long cols) {
  Matrix m;
  if (cols <= 0) return m;
  m.rows = static_cast<long>(flat.size()) / cols; m.cols = cols; m.a = flat;
  return m;
}
void fail(int line, const char* what, const char* msg) { ++scrub_test::failures(); std::printf("  line %d: %s: %s\n", line, what, msg); }
[[maybe_unused]] void chk_d(int line, const char* what, double a, double e, double tol) {
  ++scrub_test::checks();
  if (!scrub_test::near(a, e, tol, tol * 1e-3 * (std::fabs(e) > 1 ? std::fabs(e) : 1.0) * 1e-6 + 1e-300)) {
    ++scrub_test::failures(); std::printf("  line %d: %s = %.17g, expected %.17g (tol %g)\n", line, what, a, e, tol); }
}
[[maybe_unused]] void chk_da(int line, const char* what, double a, double e, double tol, double atol) {
  ++scrub_test::checks();
  if (!scrub_test::near(a, e, tol, atol)) {
    ++scrub_test::failures(); std::printf("  line %d: %s = %.17g, expected %.17g (tol %g, abs %g)\n", line, what, a, e, tol, atol); }
}
template <class A> void chk_v(int line, const char* what, const std::vector<A>& a, const V& e, double tol, double extra = 0.0) {
  ++scrub_test::checks();
  if (a.size() != e.size()) { ++scrub_test::failures(); std::printf("  line %d: %s has %zu elements, expected %zu\n", line, what, a.size(), e.size()); return; }
  double scale = extra;
  for (double x : e) if (x == x && std::fabs(x) < 1e300) scale = std::fmax(scale, std::fabs(x));
  for (std::size_t i = 0; i < a.size(); ++i) {
    double x = static_cast<double>(a[i]);
    if (!scrub_test::near(x, e[i], tol, tol * 1e-2 * scale)) {
      ++scrub_test::failures(); std::printf("  line %d: %s[%zu] = %.17g, expected %.17g (tol %g)\n", line, what, i, x, e[i], tol); return; }
  }
}
[[maybe_unused]] void chk_m(int line, const char* what, const Matrix& m, long r, long c, const V& e, double tol, double extra = 0.0) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) { ++scrub_test::failures(); std::printf("  line %d: %s is %ldx%ld, expected %ldx%ld\n", line, what, (long)m.rows, (long)m.cols, r, c); return; }
  chk_v(line, what, m.a, e, tol, extra);
}
[[maybe_unused]] void chk_i(int line, const char* what, long long a, long long e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = %lld, expected %lld\n", line, what, a, e); }
}
[[maybe_unused]] void chk_b(int line, const char* what, bool a, bool e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = %d, expected %d\n", line, what, (int)a, (int)e); }
}
[[maybe_unused]] void chk_t(int line, const char* what, const std::vector<std::string>& a, const std::vector<std::string>& e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s has %zu entries (first '%s'), expected %zu (first '%s')\n", line, what, a.size(), a.empty() ? "" : a[0].c_str(), e.size(), e.empty() ? "" : e[0].c_str()); }
}
[[maybe_unused]] void chk_s(int line, const char* what, const std::string& a, const std::string& e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = '%s', expected '%s'\n", line, what, a.c_str(), e.c_str()); }
}
}  // namespace
#define CD(a, e, tol) chk_d(__LINE__, #a, (a), (e), (tol))
#define CDA(a, e, tol, atol) chk_da(__LINE__, #a, (a), (e), (tol), (atol))
#define CV(a, ...) chk_v(__LINE__, #a, (a), __VA_ARGS__)
#define CM(a, r, c, ...) chk_m(__LINE__, #a, (a), (r), (c), __VA_ARGS__)
#define CI(a, e) chk_i(__LINE__, #a, (a), (e))
#define CB(a, e) chk_b(__LINE__, #a, (a), (e))
#define CS(a, e) chk_s(__LINE__, #a, (a), (e))
#define CT(a, ...) chk_t(__LINE__, #a, (a), __VA_ARGS__)
using namespace scrub::math::geom;

namespace {
const V sx5{6.68, -0.331, -2.848, 9.494, 6.04};
const V sy5{2.693, 6.139, -2.435, -4.171, -2.978};
const V sx9{10.15, 8.811, 4.541, 2.561, 1.799, 1.212, -3.01, 1.688, 6.056};
const V sy9{0.582, 1.787, 1.746, 4.012, 5.591, 3.685, -6.372, -11.684, -9.156};
const V sx30{8.619, 6.57, 9.546, 10.903, 6.363, 6.981, 3.421, 1.253, 0.864, 1.643, -0.447, -2.896, -4.052, -4.98, -2.903, -5.239, -6.099, -0.232, -4.698, -1.922, -0.784, 1.666, 0.893, 2.512, 2.305, 3.718, 5.195, 7.507, 10.017, 7.316};
const V sy30{-1.947, -1.311, 1.907, 3.308, 0.915, 4.25, 3.07, 6.004, 5.767, 2.323, 6.107, 2.801, 1.285, 1.565, -0.924, -0.909, -2.961, -3.834, -6.563, -4.987, -7.109, -5.797, -9.602, -7.02, -11.071, -6.875, -8.576, -5.647, -3.978, -2.726};
const V cx8{6.1163, 3.1964, -4.9958, -6.9823, -5.467, 2.2425, 6.5567, 6.9222};
const V cy8{2.4318, 4.4483, 3.5024, -0.3556, -3.1227, -4.7365, -1.751, -0.7436};
const V hx60{-5.7, -0.9, -1.8, 3.2, -2.0, -1.0, -7.2, -0.9, -3.8, -3.2, 4.2, 1.4, 5.5, -2.6, -3.7, -3.1, 5.3, 3.2, -4.7, -7.1, 8.6, -5.8, 6.2, 11.5, 2.0, 7.2, 5.4, -9.3, 5.8, 0.2, 2.3, 0.2, 4.9, -3.8, 5.2, 7.9, 10.5, 4.8, 14.6, 4.0, 0.5, 0.7, -3.2, 2.4, -4.3, 16.2, -7.5, 3.0, -4.4, -1.7, -14.0, 1.7, -8.0, -8.0, -3.2, 9.9, 10.2, 10.0, -7.7, 5.4};
const V hy60{11.4, 11.9, 8.1, -2.4, 1.7, -3.0, -4.2, -1.6, 0.8, -3.1, -5.1, -7.8, -0.2, -7.3, 6.5, -4.5, 3.0, -0.5, -5.0, 2.1, -2.6, 1.7, 1.1, -2.6, -2.3, 5.9, 1.0, -13.2, -3.9, -3.3, -1.2, 5.9, 1.0, -7.2, 4.8, 0.9, 2.0, 3.0, 2.5, -5.0, -0.1, -5.6, -1.0, 4.5, 2.6, 1.4, 4.6, -8.3, 0.9, -4.3, -7.4, 0.9, -4.6, 1.3, -3.3, 2.2, -6.9, -6.0, 1.1, 0.1};
const V hx120{5.0, 3.0, 5.0, -3.0, -5.0, 0.0, 4.0, 0.0, 5.0, 0.0, -1.0, 4.0, -5.0, 5.0, -2.0, -1.0, -2.0, -1.0, 0.0, -1.0, 3.0, -1.0, 0.0, -5.0, -4.0, 2.0, 1.0, 2.0, -4.0, 0.0, 3.0, -5.0, 0.0, 0.0, 0.0, 2.0, 1.0, 3.0, 2.0, -4.0, -4.0, 5.0, 5.0, -4.0, 0.0, -4.0, 4.0, 2.0, -1.0, 1.0, 4.0, 1.0, -4.0, 1.0, -2.0, 2.0, 0.0, 5.0, 2.0, -3.0, 5.0, 3.0, 2.0, -3.0, 0.0, 5.0, -4.0, 5.0, 4.0, 2.0, -1.0, -5.0, -2.0, 5.0, 1.0, -4.0, 1.0, -1.0, 2.0, -4.0, -4.0, -5.0, -1.0, 3.0, 2.0, 0.0, -4.0, -1.0, 1.0, 5.0, -4.0, 0.0, -4.0, 2.0, 4.0, 2.0, -5.0, 3.0, 1.0, -1.0, -1.0, 5.0, -4.0, 3.0, 2.0, -2.0, -2.0, 2.0, 4.0, -3.0, -1.0, 4.0, 2.0, -1.0, 0.0, 2.0, -5.0, -1.0, 4.0, -4.0};
const V hy120{1.0, -5.0, 2.0, -5.0, 0.0, 3.0, -5.0, -5.0, 0.0, 5.0, -5.0, 2.0, -4.0, -4.0, -3.0, 1.0, -2.0, -5.0, -2.0, 0.0, -4.0, -1.0, 2.0, 4.0, -3.0, 1.0, -4.0, 4.0, 4.0, -4.0, -1.0, 0.0, -4.0, -5.0, -2.0, 3.0, -1.0, 5.0, -1.0, 0.0, 5.0, -5.0, 2.0, -3.0, 3.0, -1.0, -2.0, -5.0, -3.0, 2.0, 3.0, 3.0, 5.0, 0.0, -3.0, -1.0, 3.0, 4.0, 2.0, 2.0, 0.0, -4.0, 5.0, -2.0, 2.0, 5.0, 5.0, 0.0, -4.0, -4.0, -4.0, -4.0, -3.0, -5.0, -4.0, -2.0, 2.0, 0.0, -4.0, -4.0, -1.0, -1.0, 1.0, -1.0, 4.0, -5.0, -2.0, -2.0, -3.0, 0.0, -3.0, -1.0, -2.0, -1.0, -3.0, 5.0, -3.0, -4.0, -2.0, -1.0, 3.0, 3.0, 3.0, 2.0, -3.0, -5.0, 4.0, 3.0, -3.0, 3.0, 4.0, 1.0, 4.0, 1.0, 2.0, 5.0, -1.0, 1.0, 1.0, 2.0};
const V rx{0.0, 4.0, 4.0, 0.0};
const V ry{0.0, 0.0, 4.0, 4.0};
const V rxc{0.0, 0.0, 4.0, 4.0};
const V ryc{0.0, 4.0, 4.0, 0.0};
const V Lx{0.0, 6.0, 6.0, 3.0, 3.0, 0.0};
const V Ly{0.0, 0.0, 6.0, 6.0, 3.0, 3.0};
const V Cx{0.0, 4.0, 4.0, 2.0, 0.0};
const V Cy{0.0, 0.0, 4.0, 1.0, 4.0};
}  // namespace

TEST(geography) {
  CD(haversine_distance(51.5074, -0.1278, 48.8566, 2.3522), 343556.5348808832, 1e-09);
  CD(haversine_distance(51.5074, -0.1278, 48.8566, 2.3522, 1.0), 0.053924982002988786, 1e-09);
  CD(haversine_distance(51.5074, -0.1278, 48.8566, 2.3522, 3389500.0), 182778.72649913048, 1e-09);
  CD(initial_bearing(51.5074, -0.1278, 48.8566, 2.3522), 148.11561687105336, 1e-09);
  { auto r_ = geo_midpoint(51.5074, -0.1278, 48.8566, 2.3522);
    CDA(std::get<0>(r_), 50.18859487756829, 1e-09, 5.0188594877568296e-08);
    CDA(std::get<1>(r_), 1.1466176290303252, 1e-09, 5.0188594877568296e-08);
  }
  CD(haversine_distance(40.7128, -74.006, 34.0522, -118.2437), 3935751.690893986, 1e-09);
  CD(haversine_distance(40.7128, -74.006, 34.0522, -118.2437, 1.0), 0.6177595753586129, 1e-09);
  CD(haversine_distance(40.7128, -74.006, 34.0522, -118.2437, 3389500.0), 2093896.0806780185, 1e-09);
  CD(initial_bearing(40.7128, -74.006, 34.0522, -118.2437), 273.6871323393308, 1e-09);
  { auto r_ = geo_midpoint(40.7128, -74.006, 34.0522, -118.2437);
    CDA(std::get<0>(r_), 39.510307565757, 1e-09, 9.716013188872248e-08);
    CDA(std::get<1>(r_), -97.16013188872247, 1e-09, 9.716013188872248e-08);
  }
  CD(haversine_distance(-33.8688, 151.2093, 35.6762, 139.6503), 7825829.425997216, 1e-09);
  CD(haversine_distance(-33.8688, 151.2093, 35.6762, 139.6503, 1.0), 1.2283501203133194, 1e-09);
  CD(haversine_distance(-33.8688, 151.2093, 35.6762, 139.6503, 3389500.0), 4163492.732801996, 1e-09);
  CD(initial_bearing(-33.8688, 151.2093, 35.6762, 139.6503), 350.0490474978279, 1e-09);
  { auto r_ = geo_midpoint(-33.8688, 151.2093, 35.6762, 139.6503);
    CDA(std::get<0>(r_), 0.9083158261023389, 1e-09, 1.454933119574032e-07);
    CDA(std::get<1>(r_), 145.4933119574032, 1e-09, 1.454933119574032e-07);
  }
  CD(haversine_distance(0.0, 0.0, 0.0, 90.0), 10007557.221017962, 1e-09);
  CD(haversine_distance(0.0, 0.0, 0.0, 90.0, 1.0), 1.5707963267948968, 1e-09);
  CD(haversine_distance(0.0, 0.0, 0.0, 90.0, 3389500.0), 5324214.149671302, 1e-09);
  CD(initial_bearing(0.0, 0.0, 0.0, 90.0), 90.0, 1e-09);
  { auto r_ = geo_midpoint(0.0, 0.0, 0.0, 90.0);
    CDA(std::get<0>(r_), 0.0, 1e-09, 4.5000000000000006e-08);
    CDA(std::get<1>(r_), 45.0, 1e-09, 4.5000000000000006e-08);
  }
  CD(haversine_distance(0.0, 0.0, 0.0, 180.0), 20015114.442035925, 1e-09);
  CD(haversine_distance(0.0, 0.0, 0.0, 180.0, 1.0), 3.141592653589793, 1e-09);
  CD(haversine_distance(0.0, 0.0, 0.0, 180.0, 3389500.0), 10648428.299342604, 1e-09);
  CD(initial_bearing(0.0, 0.0, 0.0, 180.0), 90.0, 1e-09);
  CD(haversine_distance(89.0, 10.0, 89.0, -170.0), 222390.16046706692, 1e-09);
  CD(haversine_distance(89.0, 10.0, 89.0, -170.0, 1.0), 0.034906585039886764, 1e-09);
  CD(haversine_distance(89.0, 10.0, 89.0, -170.0, 3389500.0), 118315.86999269619, 1e-09);
  CD(initial_bearing(89.0, 10.0, 89.0, -170.0), 0.0, 1e-09);
  CD(haversine_distance(35.0, 45.0, 34.0, 135.0), 7927355.781781401, 1e-09);
  CD(haversine_distance(35.0, 45.0, 34.0, 135.0, 1.0), 1.2442858000418082, 1e-09);
  CD(haversine_distance(35.0, 45.0, 34.0, 135.0, 3389500.0), 4217506.7192417085, 1e-09);
  CD(initial_bearing(35.0, 45.0, 34.0, 135.0), 61.078250927521694, 1e-09);
  { auto r_ = geo_midpoint(35.0, 45.0, 34.0, 135.0);
    CDA(std::get<0>(r_), 44.184891265285586, 1e-09, 9.034364508211447e-08);
    CDA(std::get<1>(r_), 90.34364508211446, 1e-09, 9.034364508211447e-08);
  }
  CD(haversine_distance(-90.0, 0.0, 90.0, 0.0), 20015114.442035925, 1e-09);
  CD(haversine_distance(-90.0, 0.0, 90.0, 0.0, 1.0), 3.141592653589793, 1e-09);
  CD(haversine_distance(-90.0, 0.0, 90.0, 0.0, 3389500.0), 10648428.299342604, 1e-09);
  CD(initial_bearing(-90.0, 0.0, 90.0, 0.0), 0.0, 1e-09);
  CD(haversine_distance(10.0, 20.0, 10.0, 20.0), 0.0, 1e-09);
  CD(haversine_distance(10.0, 20.0, 10.0, 20.0, 1.0), 0.0, 1e-09);
  CD(haversine_distance(10.0, 20.0, 10.0, 20.0, 3389500.0), 0.0, 1e-09);
  CD(initial_bearing(10.0, 20.0, 10.0, 20.0), 0.0, 1e-09);
  { auto r_ = geo_midpoint(10.0, 20.0, 10.0, 20.0);
    CDA(std::get<0>(r_), 10.0, 1e-09, 2e-08);
    CDA(std::get<1>(r_), 20.0, 1e-09, 2e-08);
  }
  CD(haversine_distance(60.0, 5.0, -45.0, -120.0), 16079188.424911607, 1e-09);
  CD(haversine_distance(60.0, 5.0, -45.0, -120.0, 1.0), 2.5238057158093405, 1e-09);
  CD(haversine_distance(60.0, 5.0, -45.0, -120.0, 3389500.0), 8554439.473735759, 1e-09);
  CD(initial_bearing(60.0, 5.0, -45.0, -120.0), 269.77140375117216, 1e-09);
  { auto r_ = geo_midpoint(60.0, 5.0, -45.0, -120.0);
    CDA(std::get<0>(r_), 15.151683480840983, 1e-09, 7.574162175496029e-08);
    CDA(std::get<1>(r_), -75.74162175496028, 1e-09, 7.574162175496029e-08);
  }
  CD(haversine_distance(1.0, 179.5, 1.5, -179.5), 124295.89528763285, 1e-09);
  CD(haversine_distance(1.0, 179.5, 1.5, -179.5, 1.0), 0.01950960973207773, 1e-09);
  CD(haversine_distance(1.0, 179.5, 1.5, -179.5, 3389500.0), 66127.82218687746, 1e-09);
  CD(initial_bearing(1.0, 179.5, 1.5, -179.5), 63.419240620439716, 1e-09);
  { auto r_ = geo_midpoint(1.0, 179.5, 1.5, -179.5);
    CDA(std::get<0>(r_), 1.2500475828790087, 1e-09, 1.7999995239446476e-07);
    CDA(std::get<1>(r_), 179.99995239446474, 1e-09, 1.7999995239446476e-07);
  }
  CD(haversine_distance(-12.0, -77.0, -34.0, -58.0), 3112700.5190576473, 1e-09);
  CD(haversine_distance(-12.0, -77.0, -34.0, -58.0, 1.0), 0.4885726290407333, 1e-09);
  CD(haversine_distance(-12.0, -77.0, -34.0, -58.0, 3389500.0), 1656016.9261335654, 1e-09);
  CD(initial_bearing(-12.0, -77.0, -34.0, -58.0), 144.89696791941392, 1e-09);
  { auto r_ = geo_midpoint(-12.0, -77.0, -34.0, -58.0);
    CDA(std::get<0>(r_), -23.28395792139389, 1e-09, 6.829105334187051e-08);
    CDA(std::get<1>(r_), -68.29105334187051, 1e-09, 6.829105334187051e-08);
  }
  CD(haversine_distance(45.0, 100.0, 45.0, 101.0), 78626.29627999057, 1e-09);
  CD(haversine_distance(45.0, 100.0, 45.0, 101.0, 1.0), 0.012341263173265523, 1e-09);
  CD(haversine_distance(45.0, 100.0, 45.0, 101.0, 3389500.0), 41830.71152578349, 1e-09);
  CD(initial_bearing(45.0, 100.0, 45.0, 101.0), 89.64644212193421, 1e-09);
  { auto r_ = geo_midpoint(45.0, 100.0, 45.0, 101.0);
    CDA(std::get<0>(r_), 45.00109084462776, 1e-09, 1.0050000000000002e-07);
    CDA(std::get<1>(r_), 100.50000000000001, 1e-09, 1.0050000000000002e-07);
  }
  CD(haversine_distance(0.0, 0.0, 0.0, 180.0, 1.0), 3.141592653589793, 1e-12);
  CD(haversine_distance(0.0, 0.0, 0.0, 90.0, 1.0), 1.5707963267948966, 1e-12);
  CD(haversine_distance(0.0, 0.0, 0.0, 1.0), 111195.08023353292, 1e-09);
  CD(initial_bearing(0.0, 0.0, 10.0, 0.0), 0.0, 1e-09);
  CD(initial_bearing(0.0, 0.0, 0.0, 10.0), 90.0, 1e-12);
  CD(initial_bearing(10.0, 0.0, 0.0, 0.0), 180.0, 1e-12);
  CD(initial_bearing(0.0, 10.0, 0.0, 0.0), 270.0, 1e-12);
  CD(initial_bearing(5.0, 5.0, 5.0, 5.0), 0.0, 1e-09);
  CD(haversine_distance(NaN, 0.0, 1.0, 1.0), NaN, 1e-09);
  CD(haversine_distance(0.0, 0.0, Inf, 1.0), NaN, 1e-09);
  CD(haversine_distance(0.0, 0.0, 1.0, 1.0, -1.0), NaN, 1e-09);
  CD(initial_bearing(0.0, NaN, 1.0, 1.0), NaN, 1e-09);
  { auto r_ = destination_point(NaN, 0.0, 0.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = destination_point(0.0, 0.0, 0.0, 1.0, 0.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = geo_midpoint(NaN, 0.0, 1.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = destination_point(51.5, -0.1, 90.0, 100000.0);
    CDA(std::get<0>(r_), 51.49112803446748, 1e-09, 5.149112803446748e-08);
    CDA(std::get<1>(r_), 1.3444699259186734, 1e-09, 5.149112803446748e-08);
  }
  { auto r_ = destination_point(51.5, -0.1, 90.0, 100000.0, 1737400.0);
    CDA(std::get<0>(r_), 51.38087552239156, 1e-09, 5.138087552239157e-08);
    CDA(std::get<1>(r_), 5.188317115227733, 1e-09, 5.138087552239157e-08);
  }
  { auto r_ = destination_point(0.0, 0.0, 0.0, 1000000.0);
    CDA(std::get<0>(r_), 8.99320363724538, 1e-09, 8.99320363724538e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 8.99320363724538e-09);
  }
  { auto r_ = destination_point(0.0, 0.0, 0.0, 1000000.0, 1737400.0);
    CDA(std::get<0>(r_), 32.977886216808066, 1e-09, 3.297788621680807e-08);
    CDA(std::get<1>(r_), 0.0, 1e-09, 3.297788621680807e-08);
  }
  { auto r_ = destination_point(40.0, -74.0, 45.0, 5500000.0);
    CDA(std::get<0>(r_), 56.041196257023635, 1e-09, 5.604119625702364e-08);
    CDA(std::get<1>(r_), 0.16114291383274804, 1e-09, 5.604119625702364e-08);
  }
  { auto r_ = destination_point(40.0, -74.0, 45.0, 5500000.0, 1737400.0);
    CDA(std::get<0>(r_), -40.967553090218814, 1e-09, 1.072907836160855e-07);
    CDA(std::get<1>(r_), 107.29078361608549, 1e-09, 1.072907836160855e-07);
  }
  { auto r_ = destination_point(-33.0, 151.0, 225.0, 20000000.0);
    CDA(std::get<0>(r_), 32.90383266440262, 1e-09, 3.2903832664402626e-08);
    CDA(std::get<1>(r_), -28.885520553492313, 1e-09, 3.2903832664402626e-08);
  }
  { auto r_ = destination_point(-33.0, 151.0, 225.0, 20000000.0, 1737400.0);
    CDA(std::get<0>(r_), 14.310803959120602, 1e-09, 1.6959624858227335e-07);
    CDA(std::get<1>(r_), -169.59624858227335, 1e-09, 1.6959624858227335e-07);
  }
  { auto r_ = destination_point(89.0, 0.0, 0.0, 300000.0);
    CDA(std::get<0>(r_), 88.30203890882645, 1e-09, 1.8000000000000002e-07);
    CDA(std::get<1>(r_), -180.0, 1e-09, 1.8000000000000002e-07);
  }
  { auto r_ = destination_point(89.0, 0.0, 0.0, 300000.0, 1737400.0);
    CDA(std::get<0>(r_), 81.10663413495759, 1e-09, 1.8000000000000002e-07);
    CDA(std::get<1>(r_), -180.0, 1e-09, 1.8000000000000002e-07);
  }
  { auto r_ = destination_point(10.0, 179.0, 90.0, 400000.0);
    CDA(std::get<0>(r_), 9.980095144847956, 1e-09, 1.7734737377712344e-07);
    CDA(std::get<1>(r_), -177.34737377712344, 1e-09, 1.7734737377712344e-07);
  }
  { auto r_ = destination_point(10.0, 179.0, 90.0, 400000.0, 1737400.0);
    CDA(std::get<0>(r_), 9.733537492134321, 1e-09, 1.6761262413382794e-07);
    CDA(std::get<1>(r_), -167.61262413382792, 1e-09, 1.6761262413382794e-07);
  }
  { auto r_ = destination_point(10.0, -179.0, 270.0, 400000.0);
    CDA(std::get<0>(r_), 9.980095144847956, 1e-09, 1.7734737377712344e-07);
    CDA(std::get<1>(r_), 177.34737377712344, 1e-09, 1.7734737377712344e-07);
  }
  { auto r_ = destination_point(10.0, -179.0, 270.0, 400000.0, 1737400.0);
    CDA(std::get<0>(r_), 9.73353749213432, 1e-09, 1.6761262413382794e-07);
    CDA(std::get<1>(r_), 167.61262413382792, 1e-09, 1.6761262413382794e-07);
  }
  { auto r_ = destination_point(0.0, 0.0, 90.0, 0.0);
    CD(std::get<0>(r_), 0.0, 1e-09);
    CD(std::get<1>(r_), 0.0, 1e-09);
  }
  { auto r_ = destination_point(0.0, 0.0, 90.0, 0.0, 1737400.0);
    CD(std::get<0>(r_), 0.0, 1e-09);
    CD(std::get<1>(r_), 0.0, 1e-09);
  }
  { auto r_ = destination_point(30.0, 30.0, 360.0, 1000.0);
    CDA(std::get<0>(r_), 30.008993203637242, 1e-09, 3.0008993203637244e-08);
    CDA(std::get<1>(r_), 30.0, 1e-09, 3.0008993203637244e-08);
  }
  { auto r_ = destination_point(30.0, 30.0, 360.0, 1000.0, 1737400.0);
    CDA(std::get<0>(r_), 30.03297788621681, 1e-09, 3.003297788621681e-08);
    CDA(std::get<1>(r_), 30.0, 1e-09, 3.003297788621681e-08);
  }
  { auto r_ = destination_point(30.0, 30.0, -90.0, 1000.0);
    CDA(std::get<0>(r_), 29.99999959251127, 1e-09, 2.999999959251127e-08);
    CDA(std::get<1>(r_), 29.98961554294675, 1e-09, 2.999999959251127e-08);
  }
  { auto r_ = destination_point(30.0, 30.0, -90.0, 1000.0, 1737400.0);
    CDA(std::get<0>(r_), 29.999994520608254, 1e-09, 2.9999994520608256e-08);
    CDA(std::get<1>(r_), 29.961920418432527, 1e-09, 2.9999994520608256e-08);
  }
  { auto r_ = destination_point(0.0, 0.0, 90.0, 40030228.88407185);
    CDA(std::get<0>(r_), 2.2567458298341196e-30, 1e-09, 2.842170943040401e-23);
    CDA(std::get<1>(r_), 2.842170943040401e-14, 1e-09, 2.842170943040401e-23);
  }
  { auto r_ = destination_point(0.0, 0.0, 90.0, 40030228.88407185, 1737400.0);
    CDA(std::get<0>(r_), -3.0417576276412104e-15, 1e-09, 1.1988766662829508e-07);
    CDA(std::get<1>(r_), -119.88766662829507, 1e-09, 1.1988766662829508e-07);
  }
  CD(haversine_distance(51.5, -0.1, 51.49112803446748, 1.3444699259186734), 100000.0, 1e-06);
  CD(initial_bearing(51.5, -0.1, 51.49112803446748, 1.3444699259186734), 90.0, 1e-07);
  CD(haversine_distance(40.0, -74.0, 56.041196257023635, 0.16114291383274804), 5500000.0, 1e-06);
  CD(initial_bearing(40.0, -74.0, 56.041196257023635, 0.16114291383274804), 45.0, 1e-07);
  CD(haversine_distance(-33.0, 151.0, -2.04294859334216, 1.079914760366961), 15000000.0, 1e-06);
  CD(initial_bearing(-33.0, 151.0, -2.04294859334216, 1.079914760366961), 225.0, 1e-07);
}

TEST(polygons) {
  CD(polygon_area(rx, ry), 16.0, 1e-09);
  CD(polygon_signed_area(rx, ry), 16.0, 1e-09);
  CD(polygon_perimeter(rx, ry), 16.0, 1e-09);
  CD(polyline_length(rx, ry), 12.0, 1e-09);
  { auto r_ = polygon_centroid(rx, ry);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 2.0, 1e-09, 2e-09);
  }
  CB(is_convex_polygon(rx, ry), true);
  { auto r_ = bounding_box(rx, ry);
    CDA(std::get<0>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<2>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<3>(r_), 4.0, 1e-09, 4e-09);
  }
  { auto r_ = convex_hull(rx, ry);
    CV(std::get<0>(r_), V{0.0, 4.0, 4.0, 0.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 4.0, 4.0}, 1e-12, 4.0);
  }
  CD(polygon_area(rxc, ryc), 16.0, 1e-09);
  CD(polygon_signed_area(rxc, ryc), -16.0, 1e-09);
  CD(polygon_perimeter(rxc, ryc), 16.0, 1e-09);
  CD(polyline_length(rxc, ryc), 12.0, 1e-09);
  { auto r_ = polygon_centroid(rxc, ryc);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 2.0, 1e-09, 2e-09);
  }
  CB(is_convex_polygon(rxc, ryc), true);
  { auto r_ = bounding_box(rxc, ryc);
    CDA(std::get<0>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<2>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<3>(r_), 4.0, 1e-09, 4e-09);
  }
  { auto r_ = convex_hull(rxc, ryc);
    CV(std::get<0>(r_), V{0.0, 4.0, 4.0, 0.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 4.0, 4.0}, 1e-12, 4.0);
  }
  CD(polygon_area(Lx, Ly), 27.0, 1e-09);
  CD(polygon_signed_area(Lx, Ly), 27.0, 1e-09);
  CD(polygon_perimeter(Lx, Ly), 24.0, 1e-09);
  CD(polyline_length(Lx, Ly), 21.0, 1e-09);
  { auto r_ = polygon_centroid(Lx, Ly);
    CDA(std::get<0>(r_), 3.5, 1e-09, 3.5000000000000003e-09);
    CDA(std::get<1>(r_), 2.5, 1e-09, 3.5000000000000003e-09);
  }
  CB(is_convex_polygon(Lx, Ly), false);
  { auto r_ = bounding_box(Lx, Ly);
    CDA(std::get<0>(r_), 0.0, 1e-09, 6.000000000000001e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 6.000000000000001e-09);
    CDA(std::get<2>(r_), 6.0, 1e-09, 6.000000000000001e-09);
    CDA(std::get<3>(r_), 6.0, 1e-09, 6.000000000000001e-09);
  }
  { auto r_ = convex_hull(Lx, Ly);
    CV(std::get<0>(r_), V{0.0, 6.0, 6.0, 3.0, 0.0}, 1e-12, 6.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 6.0, 6.0, 3.0}, 1e-12, 6.0);
  }
  CD(polygon_area(Cx, Cy), 10.0, 1e-09);
  CD(polygon_signed_area(Cx, Cy), 10.0, 1e-09);
  CD(polygon_perimeter(Cx, Cy), 19.21110255092798, 1e-09);
  CD(polyline_length(Cx, Cy), 15.21110255092798, 1e-09);
  { auto r_ = polygon_centroid(Cx, Cy);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 1.4, 1e-09, 2e-09);
  }
  CB(is_convex_polygon(Cx, Cy), false);
  { auto r_ = bounding_box(Cx, Cy);
    CDA(std::get<0>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<2>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<3>(r_), 4.0, 1e-09, 4e-09);
  }
  { auto r_ = convex_hull(Cx, Cy);
    CV(std::get<0>(r_), V{0.0, 4.0, 4.0, 0.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 4.0, 4.0}, 1e-12, 4.0);
  }
  CD(polygon_area(sx5, sy5), 64.132563, 1e-09);
  CD(polygon_signed_area(sx5, sy5), 64.132563, 1e-09);
  CD(polygon_perimeter(sx5, sy5), 38.57264000039959, 1e-09);
  CD(polyline_length(sx5, sy5), 32.86564070129327, 1e-09);
  { auto r_ = polygon_centroid(sx5, sy5);
    CDA(std::get<0>(r_), 2.215615448800947, 1e-09, 2.215615448800947e-09);
    CDA(std::get<1>(r_), 0.5673972163563771, 1e-09, 2.215615448800947e-09);
  }
  CB(is_convex_polygon(sx5, sy5), false);
  { auto r_ = bounding_box(sx5, sy5);
    CDA(std::get<0>(r_), -2.848, 1e-09, 9.494e-09);
    CDA(std::get<1>(r_), -4.171, 1e-09, 9.494e-09);
    CDA(std::get<2>(r_), 9.494, 1e-09, 9.494e-09);
    CDA(std::get<3>(r_), 6.139, 1e-09, 9.494e-09);
  }
  { auto r_ = convex_hull(sx5, sy5);
    CV(std::get<0>(r_), V{-2.848, 9.494, 6.68, -0.331}, 1e-12, 9.494);
    CV(std::get<1>(r_), V{-2.435, -4.171, 2.693, 6.139}, 1e-12, 9.494);
  }
  CD(polygon_area(sx9, sy9), 121.01749450000001, 1e-09);
  CD(polygon_signed_area(sx9, sy9), 121.01749450000001, 1e-09);
  CD(polygon_perimeter(sx9, sy9), 46.43744748187916, 1e-09);
  CD(polyline_length(sx9, sy9), 35.87385528982631, 1e-09);
  { auto r_ = polygon_centroid(sx9, sy9);
    CDA(std::get<0>(r_), 3.300604909037897, 1e-09, 3.601861746473909e-09);
    CDA(std::get<1>(r_), -3.601861746473909, 1e-09, 3.601861746473909e-09);
  }
  CB(is_convex_polygon(sx9, sy9), false);
  { auto r_ = bounding_box(sx9, sy9);
    CDA(std::get<0>(r_), -3.01, 1e-09, 1.1684e-08);
    CDA(std::get<1>(r_), -11.684, 1e-09, 1.1684e-08);
    CDA(std::get<2>(r_), 10.15, 1e-09, 1.1684e-08);
    CDA(std::get<3>(r_), 5.591, 1e-09, 1.1684e-08);
  }
  { auto r_ = convex_hull(sx9, sy9);
    CV(std::get<0>(r_), V{-3.01, 1.688, 6.056, 10.15, 8.811, 1.799}, 1e-12, 11.684);
    CV(std::get<1>(r_), V{-6.372, -11.684, -9.156, 0.582, 1.787, 5.591}, 1e-12, 11.684);
  }
  CD(polygon_area(sx30, sy30), 128.83514599999998, 1e-09);
  CD(polygon_signed_area(sx30, sy30), 128.83514599999998, 1e-09);
  CD(polygon_perimeter(sx30, sy30), 95.95605154193164, 1e-09);
  CD(polyline_length(sx30, sy30), 94.43794416760004, 1e-09);
  { auto r_ = polygon_centroid(sx30, sy30);
    CDA(std::get<0>(r_), 2.2167545504405037, 1e-09, 2.216754550440504e-09);
    CDA(std::get<1>(r_), -1.4837853363941547, 1e-09, 2.216754550440504e-09);
  }
  CB(is_convex_polygon(sx30, sy30), false);
  { auto r_ = bounding_box(sx30, sy30);
    CDA(std::get<0>(r_), -6.099, 1e-09, 1.1071e-08);
    CDA(std::get<1>(r_), -11.071, 1e-09, 1.1071e-08);
    CDA(std::get<2>(r_), 10.903, 1e-09, 1.1071e-08);
    CDA(std::get<3>(r_), 6.107, 1e-09, 1.1071e-08);
  }
  { auto r_ = convex_hull(sx30, sy30);
    CV(std::get<0>(r_), V{-6.099, -4.698, 2.305, 5.195, 10.017, 10.903, 1.253, -0.447, -4.98}, 1e-12, 11.071);
    CV(std::get<1>(r_), V{-2.961, -6.563, -11.071, -8.576, -3.978, 3.308, 6.004, 6.107, 1.565}, 1e-12, 11.071);
  }
  CD(polygon_area(cx8, cy8), 93.79794315000001, 1e-09);
  CD(polygon_signed_area(cx8, cy8), 93.79794315000001, 1e-09);
  CD(polygon_perimeter(cx8, cy8), 36.760188036724436, 1e-09);
  CD(polyline_length(cx8, cy8), 33.4841172239977, 1e-09);
  { auto r_ = polygon_centroid(cx8, cy8);
    CDA(std::get<0>(r_), 0.1217005950891739, 1e-09, 1.2170059508917391e-10);
    CDA(std::get<1>(r_), -0.006488489941283493, 1e-09, 1.2170059508917391e-10);
  }
  CB(is_convex_polygon(cx8, cy8), true);
  { auto r_ = bounding_box(cx8, cy8);
    CDA(std::get<0>(r_), -6.9823, 1e-09, 6.982300000000001e-09);
    CDA(std::get<1>(r_), -4.7365, 1e-09, 6.982300000000001e-09);
    CDA(std::get<2>(r_), 6.9222, 1e-09, 6.982300000000001e-09);
    CDA(std::get<3>(r_), 4.4483, 1e-09, 6.982300000000001e-09);
  }
  { auto r_ = convex_hull(cx8, cy8);
    CV(std::get<0>(r_), V{-6.9823, -5.467, 2.2425, 6.5567, 6.9222, 6.1163, 3.1964, -4.9958}, 1e-12, 6.9823);
    CV(std::get<1>(r_), V{-0.3556, -3.1227, -4.7365, -1.751, -0.7436, 2.4318, 4.4483, 3.5024}, 1e-12, 6.9823);
  }
  CD(polygon_area(V{}, V{}), 0.0, 1e-12);
  CD(polygon_area(V{1.0}, V{2.0}), 0.0, 1e-12);
  CD(polygon_area(V{0.0, 1.0}, V{0.0, 1.0}), 0.0, 1e-12);
  CD(polygon_signed_area(V{0.0, 1.0, 2.0}, V{0.0, 1.0, 2.0}), 0.0, 1e-12);
  CD(polygon_perimeter(V{}, V{}), 0.0, 1e-12);
  CD(polygon_perimeter(V{1.0}, V{1.0}), 0.0, 1e-12);
  CD(polygon_perimeter(V{0.0, 3.0}, V{0.0, 4.0}), 10.0, 1e-12);
  CD(polyline_length(V{}, V{}), 0.0, 1e-12);
  CD(polyline_length(V{1.0}, V{1.0}), 0.0, 1e-12);
  CD(polyline_length(V{0.0, 3.0}, V{0.0, 4.0}), 5.0, 1e-12);
  CD(polygon_area(V{0.0, 1.0, NaN}, V{0.0, 1.0, 2.0}), NaN, 1e-12);
  CD(polygon_area(V{0.0, 1.0, 2.0}, V{0.0, 1.0}), NaN, 1e-12);
  CD(polygon_perimeter(V{0.0, 1.0, NaN}, V{0.0, 1.0, 2.0}), NaN, 1e-12);
  CD(polyline_length(V{0.0, 1.0}, V{0.0, Inf}), NaN, 1e-12);
  { auto r_ = polygon_centroid(V{0.0, 1.0, 2.0}, V{0.0, 1.0, 2.0});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
  }
  { auto r_ = polygon_centroid(V{0.0, 1.0}, V{0.0, 1.0});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
  }
  { auto r_ = polygon_centroid(V{}, V{});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
  }
  { auto r_ = polygon_centroid(V{0.0, 1.0, NaN}, V{0.0, 1.0, 2.0});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
  }
  CB(is_convex_polygon(V{0.0, 1.0}, V{0.0, 1.0}), false);
  CB(is_convex_polygon(V{0.0, 1.0, 2.0}, V{0.0, 1.0, 2.0}), false);
  CB(is_convex_polygon(V{}, V{}), false);
  { auto r_ = bounding_box(V{}, V{});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
    CD(std::get<2>(r_), NaN, 1e-12);
    CD(std::get<3>(r_), NaN, 1e-12);
  }
  { auto r_ = bounding_box(V{1.0, NaN}, V{1.0, 2.0});
    CD(std::get<0>(r_), NaN, 1e-12);
    CD(std::get<1>(r_), NaN, 1e-12);
    CD(std::get<2>(r_), NaN, 1e-12);
    CD(std::get<3>(r_), NaN, 1e-12);
  }
  { auto r_ = bounding_box(V{3.0}, V{4.0});
    CDA(std::get<0>(r_), 3.0, 1e-12, 4e-12);
    CDA(std::get<1>(r_), 4.0, 1e-12, 4e-12);
    CDA(std::get<2>(r_), 3.0, 1e-12, 4e-12);
    CDA(std::get<3>(r_), 4.0, 1e-12, 4e-12);
  }
  { auto r_ = bounding_box(V{3.0, -1.0, 2.0}, V{4.0, 9.0, -9.0});
    CDA(std::get<0>(r_), -1.0, 1e-12, 9e-12);
    CDA(std::get<1>(r_), -9.0, 1e-12, 9e-12);
    CDA(std::get<2>(r_), 3.0, 1e-12, 9e-12);
    CDA(std::get<3>(r_), 9.0, 1e-12, 9e-12);
  }
  CD(polygon_area(V{0.0, 1000000.0, 1000000.0, 0.0}, V{0.0, 0.0, 1.0, 1.0}), 1000000.0, 1e-09);
  CD(polygon_area(V{1e8, 1e8 + 1.0, 1e8 + 1.0, 1e8}, V{1e8, 1e8, 1e8 + 1.0, 1e8 + 1.0}), 1.0, 1e-06);
  { auto r_ = polygon_centroid(V{0.0, 6.0, 6.0, 0.0}, V{0.0, 0.0, 2.0, 2.0});
    CDA(std::get<0>(r_), 3.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), 1.0, 1e-12, 3e-12);
  }
  CD(polygon_signed_area(V{0.0, 4.0, 4.0, 0.0}, V{0.0, 0.0, 3.0, 3.0}), 12.0, 1e-09);
  CD(polygon_signed_area(V{0.0, 0.0, 4.0, 4.0}, V{0.0, 3.0, 3.0, 0.0}), -12.0, 1e-09);
  CB(point_in_polygon(2.0, 2.0, rx, ry), true);
  CB(point_in_polygon(5.0, 2.0, rx, ry), false);
  CB(point_in_polygon(0.0, 2.0, rx, ry), true);
  CB(point_in_polygon(4.0, 4.0, rx, ry), true);
  CB(point_in_polygon(0.0, 0.0, rx, ry), true);
  CB(point_in_polygon(2.0, 0.0, rx, ry), true);
  CB(point_in_polygon(-0.1, 2.0, rx, ry), false);
  CB(point_in_polygon(4.0000001, 2.0, rx, ry), false);
  CB(point_in_polygon(2.0, 4.0, rx, ry), true);
  CB(point_in_polygon(2.0, 4.1, rx, ry), false);
  CB(point_in_polygon(3.0, 3.0, rx, ry), true);
  CB(point_in_polygon(1.0, 3.0, rx, ry), true);
  CB(point_in_polygon(2.0, 1.0, rx, ry), true);
  CB(point_in_polygon(2.0, 0.5, rx, ry), true);
  CB(point_in_polygon(3.9, 3.5, rx, ry), true);
  CB(point_in_polygon(2.0, 2.0, rxc, ryc), true);
  CB(point_in_polygon(5.0, 2.0, rxc, ryc), false);
  CB(point_in_polygon(0.0, 2.0, rxc, ryc), true);
  CB(point_in_polygon(4.0, 4.0, rxc, ryc), true);
  CB(point_in_polygon(0.0, 0.0, rxc, ryc), true);
  CB(point_in_polygon(2.0, 0.0, rxc, ryc), true);
  CB(point_in_polygon(-0.1, 2.0, rxc, ryc), false);
  CB(point_in_polygon(4.0000001, 2.0, rxc, ryc), false);
  CB(point_in_polygon(2.0, 4.0, rxc, ryc), true);
  CB(point_in_polygon(2.0, 4.1, rxc, ryc), false);
  CB(point_in_polygon(3.0, 3.0, rxc, ryc), true);
  CB(point_in_polygon(1.0, 3.0, rxc, ryc), true);
  CB(point_in_polygon(2.0, 1.0, rxc, ryc), true);
  CB(point_in_polygon(2.0, 0.5, rxc, ryc), true);
  CB(point_in_polygon(3.9, 3.5, rxc, ryc), true);
  CB(point_in_polygon(2.0, 2.0, Cx, Cy), false);
  CB(point_in_polygon(5.0, 2.0, Cx, Cy), false);
  CB(point_in_polygon(0.0, 2.0, Cx, Cy), true);
  CB(point_in_polygon(4.0, 4.0, Cx, Cy), true);
  CB(point_in_polygon(0.0, 0.0, Cx, Cy), true);
  CB(point_in_polygon(2.0, 0.0, Cx, Cy), true);
  CB(point_in_polygon(-0.1, 2.0, Cx, Cy), false);
  CB(point_in_polygon(4.0000001, 2.0, Cx, Cy), false);
  CB(point_in_polygon(2.0, 4.0, Cx, Cy), false);
  CB(point_in_polygon(2.0, 4.1, Cx, Cy), false);
  CB(point_in_polygon(3.0, 3.0, Cx, Cy), false);
  CB(point_in_polygon(1.0, 3.0, Cx, Cy), false);
  CB(point_in_polygon(2.0, 1.0, Cx, Cy), true);
  CB(point_in_polygon(2.0, 0.5, Cx, Cy), true);
  CB(point_in_polygon(3.9, 3.5, Cx, Cy), true);
  CB(point_in_polygon(2.0, 2.0, Lx, Ly), true);
  CB(point_in_polygon(5.0, 2.0, Lx, Ly), true);
  CB(point_in_polygon(0.0, 2.0, Lx, Ly), true);
  CB(point_in_polygon(4.0, 4.0, Lx, Ly), true);
  CB(point_in_polygon(0.0, 0.0, Lx, Ly), true);
  CB(point_in_polygon(2.0, 0.0, Lx, Ly), true);
  CB(point_in_polygon(-0.1, 2.0, Lx, Ly), false);
  CB(point_in_polygon(4.0000001, 2.0, Lx, Ly), true);
  CB(point_in_polygon(2.0, 4.0, Lx, Ly), false);
  CB(point_in_polygon(2.0, 4.1, Lx, Ly), false);
  CB(point_in_polygon(3.0, 3.0, Lx, Ly), true);
  CB(point_in_polygon(1.0, 3.0, Lx, Ly), true);
  CB(point_in_polygon(2.0, 1.0, Lx, Ly), true);
  CB(point_in_polygon(2.0, 0.5, Lx, Ly), true);
  CB(point_in_polygon(3.9, 3.5, Lx, Ly), true);
  CB(point_in_polygon(7.97, 8.9, sx9, sy9), false);
  CB(point_in_polygon(-6.76, -6.48, sx9, sy9), false);
  CB(point_in_polygon(-0.17, 6.08, sx9, sy9), false);
  CB(point_in_polygon(4.9, 10.73, sx9, sy9), false);
  CB(point_in_polygon(-10.37, -0.21, sx9, sy9), false);
  CB(point_in_polygon(-3.88, 2.45, sx9, sy9), false);
  CB(point_in_polygon(-10.99, -3.84, sx9, sy9), false);
  CB(point_in_polygon(-10.04, 11.31, sx9, sy9), false);
  CB(point_in_polygon(2.13, 0.18, sx9, sy9), true);
  CB(point_in_polygon(11.54, -3.11, sx9, sy9), false);
  CB(point_in_polygon(-1.64, 0.55, sx9, sy9), false);
  CB(point_in_polygon(-10.62, -11.42, sx9, sy9), false);
  CB(point_in_polygon(-4.63, 2.12, sx9, sy9), false);
  CB(point_in_polygon(1.98, -7.75, sx9, sy9), true);
  CB(point_in_polygon(-4.54, 6.49, sx9, sy9), false);
  CB(point_in_polygon(-3.98, -0.88, sx9, sy9), false);
  CB(point_in_polygon(-4.21, 8.16, sx9, sy9), false);
  CB(point_in_polygon(-4.47, 2.27, sx9, sy9), false);
  CB(point_in_polygon(-5.48, 6.59, sx9, sy9), false);
  CB(point_in_polygon(2.32, -10.51, sx9, sy9), true);
  CB(point_in_polygon(5.6, 8.63, sx9, sy9), false);
  CB(point_in_polygon(5.77, -7.92, sx9, sy9), true);
  CB(point_in_polygon(-0.18, 11.47, sx9, sy9), false);
  CB(point_in_polygon(8.05, 7.69, sx9, sy9), false);
  CB(point_in_polygon(-10.86, -8.7, sx9, sy9), false);
  CB(point_in_polygon(3.85, -5.18, sx9, sy9), true);
  CB(point_in_polygon(-7.55, 3.07, sx9, sy9), false);
  CB(point_in_polygon(10.99, -5.07, sx9, sy9), false);
  CB(point_in_polygon(9.15, 5.62, sx9, sy9), false);
  CB(point_in_polygon(4.38, -9.36, sx9, sy9), true);
  CB(point_in_polygon(5.85, -0.38, sx9, sy9), true);
  CB(point_in_polygon(-3.38, 1.41, sx9, sy9), false);
  CB(point_in_polygon(11.92, 0.73, sx9, sy9), false);
  CB(point_in_polygon(0.48, -7.34, sx9, sy9), true);
  CB(point_in_polygon(-10.1, 2.58, sx9, sy9), false);
  CB(point_in_polygon(-3.15, -2.89, sx9, sy9), false);
  CB(point_in_polygon(2.41, 1.56, sx9, sy9), true);
  CB(point_in_polygon(-11.78, 9.41, sx9, sy9), false);
  CB(point_in_polygon(5.18, -11.62, sx9, sy9), false);
  CB(point_in_polygon(-3.75, -3.82, sx9, sy9), false);
  CB(point_in_polygon(5.7, 5.85, sx30, sy30), false);
  CB(point_in_polygon(2.93, -1.89, sx30, sy30), true);
  CB(point_in_polygon(9.22, 2.78, sx30, sy30), false);
  CB(point_in_polygon(-7.69, 4.63, sx30, sy30), false);
  CB(point_in_polygon(7.67, 1.41, sx30, sy30), true);
  CB(point_in_polygon(-2.61, 2.9, sx30, sy30), true);
  CB(point_in_polygon(-0.34, -4.72, sx30, sy30), true);
  CB(point_in_polygon(4.82, 5.79, sx30, sy30), false);
  CB(point_in_polygon(2.98, 5.37, sx30, sy30), false);
  CB(point_in_polygon(-0.05, 11.02, sx30, sy30), false);
  CB(point_in_polygon(6.41, 5.18, sx30, sy30), false);
  CB(point_in_polygon(0.79, 6.99, sx30, sy30), false);
  CB(point_in_polygon(10.49, -9.14, sx30, sy30), false);
  CB(point_in_polygon(9.73, -5.68, sx30, sy30), false);
  CB(point_in_polygon(-7.79, 7.69, sx30, sy30), false);
  CB(point_in_polygon(-9.36, -5.17, sx30, sy30), false);
  CB(point_in_polygon(-11.19, 5.93, sx30, sy30), false);
  CB(point_in_polygon(-7.08, 10.67, sx30, sy30), false);
  CB(point_in_polygon(-0.78, 6.96, sx30, sy30), false);
  CB(point_in_polygon(-11.14, -8.88, sx30, sy30), false);
  CB(point_in_polygon(-7.45, -10.89, sx30, sy30), false);
  CB(point_in_polygon(7.59, -7.39, sx30, sy30), false);
  CB(point_in_polygon(-10.66, -7.0, sx30, sy30), false);
  CB(point_in_polygon(-3.67, 2.35, sx30, sy30), false);
  CB(point_in_polygon(-7.58, -5.55, sx30, sy30), false);
  CB(point_in_polygon(-7.71, -5.34, sx30, sy30), false);
  CB(point_in_polygon(-5.71, -1.26, sx30, sy30), false);
  CB(point_in_polygon(2.2, -10.97, sx30, sy30), false);
  CB(point_in_polygon(-6.79, -10.46, sx30, sy30), false);
  CB(point_in_polygon(-0.73, 1.84, sx30, sy30), true);
  CB(point_in_polygon(4.1, -1.27, sx30, sy30), true);
  CB(point_in_polygon(-6.6, 3.27, sx30, sy30), false);
  CB(point_in_polygon(9.34, 0.11, sx30, sy30), false);
  CB(point_in_polygon(9.46, 3.54, sx30, sy30), false);
  CB(point_in_polygon(2.93, 6.76, sx30, sy30), false);
  CB(point_in_polygon(6.27, 7.3, sx30, sy30), false);
  CB(point_in_polygon(-4.62, -7.37, sx30, sy30), false);
  CB(point_in_polygon(-9.14, 5.79, sx30, sy30), false);
  CB(point_in_polygon(-5.1, 1.36, sx30, sy30), false);
  CB(point_in_polygon(2.11, 5.3, sx30, sy30), false);
  CB(point_in_polygon(-6.67, 9.42, cx8, cy8), false);
  CB(point_in_polygon(5.9, -3.85, cx8, cy8), false);
  CB(point_in_polygon(0.59, 3.82, cx8, cy8), true);
  CB(point_in_polygon(7.49, -1.67, cx8, cy8), false);
  CB(point_in_polygon(-1.95, -3.54, cx8, cy8), true);
  CB(point_in_polygon(2.0, 11.93, cx8, cy8), false);
  CB(point_in_polygon(-7.21, 8.72, cx8, cy8), false);
  CB(point_in_polygon(8.71, 2.29, cx8, cy8), false);
  CB(point_in_polygon(7.11, -9.24, cx8, cy8), false);
  CB(point_in_polygon(-10.74, -5.93, cx8, cy8), false);
  CB(point_in_polygon(1.58, 3.95, cx8, cy8), true);
  CB(point_in_polygon(-7.84, 1.25, cx8, cy8), false);
  CB(point_in_polygon(3.65, -10.52, cx8, cy8), false);
  CB(point_in_polygon(2.62, -9.41, cx8, cy8), false);
  CB(point_in_polygon(-9.63, 5.97, cx8, cy8), false);
  CB(point_in_polygon(9.84, -6.74, cx8, cy8), false);
  CB(point_in_polygon(3.49, 11.22, cx8, cy8), false);
  CB(point_in_polygon(-9.21, -6.05, cx8, cy8), false);
  CB(point_in_polygon(-1.89, -11.51, cx8, cy8), false);
  CB(point_in_polygon(-0.14, -2.56, cx8, cy8), true);
  CB(point_in_polygon(8.73, -2.1, cx8, cy8), false);
  CB(point_in_polygon(-9.2, 11.37, cx8, cy8), false);
  CB(point_in_polygon(-7.8, 7.2, cx8, cy8), false);
  CB(point_in_polygon(11.92, -4.16, cx8, cy8), false);
  CB(point_in_polygon(-0.09, -5.47, cx8, cy8), false);
  CB(point_in_polygon(-11.38, -2.34, cx8, cy8), false);
  CB(point_in_polygon(-10.01, 1.9, cx8, cy8), false);
  CB(point_in_polygon(-1.11, 0.69, cx8, cy8), true);
  CB(point_in_polygon(2.0, 6.79, cx8, cy8), false);
  CB(point_in_polygon(11.43, -6.53, cx8, cy8), false);
  CB(point_in_polygon(-0.66, 10.57, cx8, cy8), false);
  CB(point_in_polygon(-11.32, 4.78, cx8, cy8), false);
  CB(point_in_polygon(-9.39, 7.37, cx8, cy8), false);
  CB(point_in_polygon(2.28, 10.16, cx8, cy8), false);
  CB(point_in_polygon(-6.49, 4.37, cx8, cy8), false);
  CB(point_in_polygon(8.57, -11.63, cx8, cy8), false);
  CB(point_in_polygon(-8.95, 0.39, cx8, cy8), false);
  CB(point_in_polygon(-1.37, 5.31, cx8, cy8), false);
  CB(point_in_polygon(4.03, -7.65, cx8, cy8), false);
  CB(point_in_polygon(5.37, 5.58, cx8, cy8), false);
  CB(point_in_polygon(1.0, 1.0, V{0.0, 1.0}, V{0.0, 1.0}), false);
  CB(point_in_polygon(NaN, 1.0, rx, ry), false);
  CB(point_in_polygon(1.0, 1.0, V{0.0, NaN, 4.0}, V{0.0, 0.0, 4.0}), false);
  CB(point_in_polygon(1.0, 1.0, V{}, V{}), false);
  CB(point_in_polygon(1.0, 1.0, rx, V{0.0, 1.0}), false);
  { auto r_ = convex_hull(hx60, hy60);
    CV(std::get<0>(r_), V{-14.0, -9.3, 10.2, 16.2, 14.6, -0.9, -5.7}, 1e-12, 16.2);
    CV(std::get<1>(r_), V{-7.4, -13.2, -6.9, 1.4, 2.5, 11.9, 11.4}, 1e-12, 16.2);
  }
  { auto r_ = convex_hull(hx120, hy120);
    CV(std::get<0>(r_), V{-5.0, -3.0, 5.0, 5.0, -4.0, -5.0}, 1e-12, 5.0);
    CV(std::get<1>(r_), V{-4.0, -5.0, -5.0, 5.0, 5.0, 4.0}, 1e-12, 5.0);
  }
  { auto r_ = convex_hull(V{}, V{});
    CV(std::get<0>(r_), V{}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{}, 1e-12, 0.0);
  }
  { auto r_ = convex_hull(V{3.0}, V{4.0});
    CV(std::get<0>(r_), V{3.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{4.0}, 1e-12, 4.0);
  }
  { auto r_ = convex_hull(V{3.0, 3.0, 3.0}, V{4.0, 4.0, 4.0});
    CV(std::get<0>(r_), V{3.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{4.0}, 1e-12, 4.0);
  }
  { auto r_ = convex_hull(V{0.0, 1.0}, V{0.0, 1.0});
    CV(std::get<0>(r_), V{0.0, 1.0}, 1e-12, 1.0);
    CV(std::get<1>(r_), V{0.0, 1.0}, 1e-12, 1.0);
  }
  { auto r_ = convex_hull(V{2.0, 0.0, 1.0, 3.0}, V{2.0, 0.0, 1.0, 3.0});
    CV(std::get<0>(r_), V{0.0, 3.0}, 1e-12, 3.0);
    CV(std::get<1>(r_), V{0.0, 3.0}, 1e-12, 3.0);
  }
  { auto r_ = convex_hull(V{0.0, 5.0, 2.0, 1.0, 0.0}, V{0.0, 0.0, 3.0, 1.0, 0.0});
    CV(std::get<0>(r_), V{0.0, 5.0, 2.0}, 1e-12, 5.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 3.0}, 1e-12, 5.0);
  }
  { auto r_ = convex_hull(V{0.0, 4.0, 4.0, 0.0, 2.0, 2.0, 4.0, 0.0, 2.0}, V{0.0, 0.0, 4.0, 4.0, 2.0, 0.0, 2.0, 2.0, 4.0});
    CV(std::get<0>(r_), V{0.0, 4.0, 4.0, 0.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 4.0, 4.0}, 1e-12, 4.0);
  }
  { auto r_ = convex_hull(V{0.0, 1.0, 2.0, 3.0}, V{1.0, 1.0, 1.0, 1.0});
    CV(std::get<0>(r_), V{0.0, 3.0}, 1e-12, 3.0);
    CV(std::get<1>(r_), V{1.0, 1.0}, 1e-12, 3.0);
  }
  { auto r_ = convex_hull(V{1.0, 1.0, 1.0}, V{0.0, 5.0, 2.0});
    CV(std::get<0>(r_), V{1.0, 1.0}, 1e-12, 5.0);
    CV(std::get<1>(r_), V{0.0, 5.0}, 1e-12, 5.0);
  }
  { auto r_ = convex_hull(V{0.0, NaN, 1.0}, V{0.0, 1.0, 1.0});
    CV(std::get<0>(r_), V{}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{}, 1e-12, 0.0);
  }
  { auto r_ = convex_hull(V{0.0, 1.0, 2.0}, V{0.0, 1.0});
    CV(std::get<0>(r_), V{}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{}, 1e-12, 0.0);
  }
  { auto r_ = convex_hull(V{0.0, 2.0, 2.0, 0.0, 1.0}, V{0.0, 0.0, 2.0, 2.0, 1.0});
    CV(std::get<0>(r_), V{0.0, 2.0, 2.0, 0.0}, 1e-12, 2.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 2.0, 2.0}, 1e-12, 2.0);
  }
  CD(triangle_area(0.0, 0.0, 4.0, 0.0, 0.0, 3.0), 6.0, 1e-06);
  CD(triangle_area(1.0, 1.0, 4.0, 5.0, 7.0, 2.0), 10.5, 1e-06);
  CD(triangle_area(0.0, 0.0, 1.0, 1.0, 2.0, 2.0), 0.0, 1e-06);
  CD(triangle_area(-2.5, 1.25, 3.5, -4.0, 0.0, 6.0), 20.8125, 1e-06);
  CD(triangle_area(0.0, 0.0, 0.0, 0.0, 0.0, 0.0), 0.0, 1e-06);
  CD(triangle_area(1000000.0, 1000000.0, 1000003.0, 1000000.0, 1000000.0, 1000004.0), 6.0, 1e-06);
  CD(triangle_area(NaN, 0.0, 1.0, 0.0, 0.0, 1.0), NaN, 1e-09);
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 4.0, 0.0, 4.0, 4.0, 0.0);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 2.0, 1e-09, 2e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 2.0, -1.0, 2.0, 1.0);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 2e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 4.0, 0.0, 4.0, 5.0);
    CDA(std::get<0>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 5.0, -1.0, 5.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 0.0, 1.0, 4.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 1.0, 0.0, 3.0, 0.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, 4.0, 0.0, 8.0, 0.0);
    CDA(std::get<0>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 10.0, 0.0, 3.0, 5.0, 3.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(1.0, 1.0, 1.0, 1.0, 0.0, 0.0, 2.0, 2.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 3.0, 7.0, 1.0, 9.0, 6.0, -2.0);
    CDA(std::get<0>(r_), 2.4705882352941178, 1e-09, 5.764705882352942e-09);
    CDA(std::get<1>(r_), 5.764705882352941, 1e-09, 5.764705882352942e-09);
  }
  { auto r_ = segment_intersection(-3.0, -2.0, 5.0, 6.0, -1.0, 4.0, 7.0, -1.0);
    CDA(std::get<0>(r_), 1.4615384615384615, 1e-09, 2.461538461538462e-09);
    CDA(std::get<1>(r_), 2.4615384615384617, 1e-09, 2.461538461538462e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 1.0, 0.0, 0.5, 0.0, 0.5, 1.0);
    CDA(std::get<0>(r_), 0.5, 1e-09, 5e-10);
    CDA(std::get<1>(r_), 0.0, 1e-09, 5e-10);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 2.0, 2.0, 2.0, 2.0, 3.0, 0.0);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 2.0, 1e-09, 2e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 2.0, 2.0, 1.0, 1.0000001, 3.0, 3.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(4.0, 0.0, 8.0, 0.0, 0.0, 0.0, 4.0, 0.0);
    CDA(std::get<0>(r_), 4.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 0.0, 1e-09, 4e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, -3.0, 0.0, 0.0, 0.0);
    CD(std::get<0>(r_), 0.0, 1e-09);
    CD(std::get<1>(r_), 0.0, 1e-09);
  }
  { auto r_ = segment_intersection(1.0, 1.0, 1.0, 3.0, 1.0, 3.0, 1.0, 9.0);
    CDA(std::get<0>(r_), 1.0, 1e-09, 3.0000000000000004e-09);
    CDA(std::get<1>(r_), 3.0, 1e-09, 3.0000000000000004e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 1.0, 1.0, 2.0, 2.0, 3.0, 3.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 0.0, -1.0, 0.0, 5.0, 0.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, 0.0, 4.0, 0.0, 4.0, 4.0, 4.0);
    CDA(std::get<0>(r_), 0.0, 1e-09, 4e-09);
    CDA(std::get<1>(r_), 4.0, 1e-09, 4e-09);
  }
  { auto r_ = segment_intersection(0.0, 0.0, NaN, 1.0, 0.0, 1.0, 1.0, 0.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  CD(point_segment_distance(0.0, 0.0, 1.0, 0.0, 3.0, 0.0), 1.0, 1e-12);
  CD(point_segment_distance(2.0, 2.0, 1.0, 0.0, 3.0, 0.0), 2.0, 1e-12);
  CD(point_segment_distance(5.0, 3.0, 1.0, 0.0, 3.0, 0.0), 3.605551275463989, 1e-12);
  CD(point_segment_distance(2.0, 0.0, 1.0, 0.0, 3.0, 0.0), 0.0, 1e-12);
  CD(point_segment_distance(0.0, 1.0, 0.0, 0.0, 4.0, 4.0), 0.7071067811865476, 1e-12);
  CD(point_segment_distance(3.0, 3.5, 0.0, 0.0, 4.0, 4.0), 0.3535533905932738, 1e-12);
  CD(point_segment_distance(-1.0, -1.0, 0.0, 0.0, 4.0, 4.0), 1.4142135623730951, 1e-12);
  CD(point_segment_distance(5.0, 7.0, 0.0, 0.0, 4.0, 4.0), 3.1622776601683795, 1e-12);
  CD(point_segment_distance(2.0, 3.0, 1.0, 1.0, 1.0, 1.0), 2.23606797749979, 1e-12);
  CD(point_segment_distance(2.5, -1.5, -2.0, 0.0, 6.0, 3.0), 2.984549253501329, 1e-12);
  CD(point_segment_distance(NaN, 0.0, 1.0, 0.0, 3.0, 0.0), NaN, 1e-09);
}

TEST(rotations) {
  CM(rotation_matrix_2d(0.0), 2, 2, V{1.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 0.0);
    CDA(std::get<0>(r_), 1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 0.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(1.0, 0.0, 0.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 0.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 0.0);
    CDA(std::get<0>(r_), 2.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), -3.0, 1e-12, 3e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 0.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), -3.0, 1e-12, 3e-12);
  }
  CM(rotation_matrix_2d(30.0), 2, 2, V{0.8660254037844387, -0.49999999999999994, 0.49999999999999994, 0.8660254037844387}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 30.0);
    CDA(std::get<0>(r_), 0.8660254037844387, 1e-12, 8.660254037844387e-13);
    CDA(std::get<1>(r_), 0.49999999999999994, 1e-12, 8.660254037844387e-13);
  }
  { auto r_ = rotate_point(1.0, 0.0, 30.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 0.06698729810778081, 1e-12, 5.179491924311226e-13);
    CDA(std::get<1>(r_), -0.5179491924311226, 1e-12, 5.179491924311226e-13);
  }
  { auto r_ = rotate_point(2.0, -3.0, 30.0);
    CDA(std::get<0>(r_), 3.232050807568877, 1e-12, 3.2320508075688773e-12);
    CDA(std::get<1>(r_), -1.598076211353316, 1e-12, 3.2320508075688773e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 30.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.433012701892219, 1e-12, 2.6160254037844384e-12);
    CDA(std::get<1>(r_), -2.6160254037844384, 1e-12, 2.6160254037844384e-12);
  }
  CM(rotation_matrix_2d(90.0), 2, 2, V{2.220446049250313e-16, -1.0, 1.0, 2.220446049250313e-16}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 90.0);
    CDA(std::get<0>(r_), 0.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 1.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(1.0, 0.0, 90.0, 1.5, -2.0);
    CDA(std::get<0>(r_), -0.5, 1e-12, 2.5e-12);
    CDA(std::get<1>(r_), -2.5, 1e-12, 2.5e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 90.0);
    CDA(std::get<0>(r_), 3.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), 2.0, 1e-12, 3e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 90.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.5, 1e-12, 2.5e-12);
    CDA(std::get<1>(r_), -1.5, 1e-12, 2.5e-12);
  }
  CM(rotation_matrix_2d(180.0), 2, 2, V{-1.0, -1.2246063538223773e-16, 1.2246063538223773e-16, -1.0}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 180.0);
    CDA(std::get<0>(r_), -1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 0.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(1.0, 0.0, 180.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.0, 1e-12, 4e-12);
    CDA(std::get<1>(r_), -4.0, 1e-12, 4e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 180.0);
    CDA(std::get<0>(r_), -2.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), 3.0, 1e-12, 3e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 180.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), -1.0, 1e-12, 1e-12);
  }
  CM(rotation_matrix_2d(-45.0), 2, 2, V{0.7071067811865475, 0.7071067811865476, -0.7071067811865476, 0.7071067811865475}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, -45.0);
    CDA(std::get<0>(r_), 0.7071067811865476, 1e-12, 7.071067811865476e-13);
    CDA(std::get<1>(r_), -0.7071067811865476, 1e-12, 7.071067811865476e-13);
  }
  { auto r_ = rotate_point(1.0, 0.0, -45.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.5606601717798214, 1e-12, 2.5606601717798212e-12);
    CDA(std::get<1>(r_), -0.232233047033631, 1e-12, 2.5606601717798212e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, -45.0);
    CDA(std::get<0>(r_), -0.7071067811865477, 1e-12, 3.535533905932738e-12);
    CDA(std::get<1>(r_), -3.5355339059327378, 1e-12, 3.535533905932738e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, -45.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 1.146446609406726, 1e-12, 3.0606601717798207e-12);
    CDA(std::get<1>(r_), -3.060660171779821, 1e-12, 3.0606601717798207e-12);
  }
  CM(rotation_matrix_2d(360.0), 2, 2, V{1.0, 2.4492127076447545e-16, -2.4492127076447545e-16, 1.0}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 360.0);
    CDA(std::get<0>(r_), 1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 0.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(1.0, 0.0, 360.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 1.0, 1e-12, 1e-12);
    CDA(std::get<1>(r_), 0.0, 1e-12, 1e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 360.0);
    CDA(std::get<0>(r_), 2.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), -3.0, 1e-12, 3e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 360.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.0, 1e-12, 3e-12);
    CDA(std::get<1>(r_), -3.0, 1e-12, 3e-12);
  }
  CM(rotation_matrix_2d(725.0), 2, 2, V{0.9961946980917457, -0.08715574274765758, 0.08715574274765758, 0.9961946980917457}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 725.0);
    CDA(std::get<0>(r_), 0.9961946980917455, 1e-12, 9.961946980917455e-13);
    CDA(std::get<1>(r_), 0.08715574274765758, 1e-12, 9.961946980917455e-13);
  }
  { auto r_ = rotate_point(1.0, 0.0, 725.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 0.827591165458812, 1e-12, 8.275911654588119e-13);
    CDA(std::get<1>(r_), -0.051188475190337646, 1e-12, 8.275911654588119e-13);
  }
  { auto r_ = rotate_point(2.0, -3.0, 725.0);
    CDA(std::get<0>(r_), 2.2538566244264637, 1e-12, 2.8142726087799214e-12);
    CDA(std::get<1>(r_), -2.8142726087799215, 1e-12, 2.8142726087799214e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 725.0, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.08525309179353, 1e-12, 2.9526168267179166e-12);
    CDA(std::get<1>(r_), -2.9526168267179167, 1e-12, 2.9526168267179166e-12);
  }
  CM(rotation_matrix_2d(0.001), 2, 2, V{0.9999999998476913, -1.7453292519057202e-05, 1.7453292519057202e-05, 0.9999999998476913}, 1e-12, 0.0);
  { auto r_ = rotate_point(1.0, 0.0, 0.001);
    CDA(std::get<0>(r_), 0.9999999998476913, 1e-12, 9.999999998476913e-13);
    CDA(std::get<1>(r_), 1.7453292519057202e-05, 1e-12, 9.999999998476913e-13);
  }
  { auto r_ = rotate_point(1.0, 0.0, 0.001, 1.5, -2.0);
    CDA(std::get<0>(r_), 0.9999650934911162, 1e-12, 9.999650934911161e-13);
    CDA(std::get<1>(r_), -8.726950877010635e-06, 1e-12, 9.999650934911161e-13);
  }
  { auto r_ = rotate_point(2.0, -3.0, 0.001);
    CDA(std::get<0>(r_), 2.0000523595729396, 1e-12, 2.999965092958036e-12);
    CDA(std::get<1>(r_), -2.999965092958036, 1e-12, 2.999965092958036e-12);
  }
  { auto r_ = rotate_point(2.0, -3.0, 0.001, 1.5, -2.0);
    CDA(std::get<0>(r_), 2.0000174532163646, 1e-12, 2.999991273201432e-12);
    CDA(std::get<1>(r_), -2.9999912732014318, 1e-12, 2.999991273201432e-12);
  }
  { auto r_ = rotate_point(NaN, 0.0, 1.0);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
  }
  CM(rotation_matrix_2d(NaN), 0, 0, V{}, 1e-09, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 0.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 30.0), 3, 3, V{0.8660254037844387, -0.49999999999999994, 0.0, 0.49999999999999994, 0.8660254037844387, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 90.0), 3, 3, V{2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 179.0), 3, 3, V{-0.9998476951563915, -0.01745240643728344, 0.0, 0.01745240643728344, -0.9998476951563915, 0.0, 0.0, 0.0, 1.0000000000000002}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, -120.0), 3, 3, V{-0.4999999999999998, 0.8660254037844388, 0.0, -0.8660254037844388, -0.4999999999999998, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 270.0), 3, 3, V{-2.220446049250313e-16, 1.0, 0.0, -1.0, -2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, 0.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, 30.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 0.8660254037844387, -0.49999999999999994, 0.0, 0.49999999999999994, 0.8660254037844387}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, 90.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, 179.0), 3, 3, V{1.0000000000000002, 0.0, 0.0, 0.0, -0.9998476951563915, -0.01745240643728344, 0.0, 0.01745240643728344, -0.9998476951563915}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, -120.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, -0.4999999999999998, 0.8660254037844388, 0.0, -0.8660254037844388, -0.4999999999999998}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, 270.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, -2.220446049250313e-16, 1.0, 0.0, -1.0, -2.220446049250313e-16}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, 0.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, 30.0), 3, 3, V{0.8660254037844387, 0.0, 0.49999999999999994, 0.0, 1.0, 0.0, -0.49999999999999994, 0.0, 0.8660254037844387}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, 90.0), 3, 3, V{2.220446049250313e-16, 0.0, 1.0, 0.0, 1.0, 0.0, -1.0, 0.0, 2.220446049250313e-16}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, 179.0), 3, 3, V{-0.9998476951563915, 0.0, 0.01745240643728344, 0.0, 1.0000000000000002, 0.0, -0.01745240643728344, 0.0, -0.9998476951563915}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, -120.0), 3, 3, V{-0.4999999999999998, 0.0, -0.8660254037844388, 0.0, 1.0, 0.0, 0.8660254037844388, 0.0, -0.4999999999999998}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 1.0, 0.0}, 270.0), 3, 3, V{-2.220446049250313e-16, 0.0, -1.0, 0.0, 1.0, 0.0, 1.0, 0.0, -2.220446049250313e-16}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, 0.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, 30.0), 3, 3, V{0.875595017799836, -0.38175263483784205, 0.29597008395861607, 0.420031090899431, 0.9043038598460277, -0.07621293686382874, -0.23855239986623264, 0.1910483050485956, 0.9521519299230139}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, 90.0), 3, 3, V{0.07142857142857151, -0.6589265828801304, 0.7488081981105631, 0.944640868594416, 0.2857142857142858, 0.16131018665900415, -0.3202367695391345, 0.6958326704838529, 0.642857142857143}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, 179.0), 3, 3, V{-0.8570014312166493, 0.2716994724231182, 0.43786749545680437, 0.2996855833358508, -0.4284626393974226, 0.8524132318196649, 0.4192100881816493, 0.8617419354572424, 0.285768680301289}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, -120.0), 3, 3, V{-0.3928571428571427, 0.908650789115128, -0.14148147845770442, -0.4800793605436994, -0.07142857142857129, 0.8743121678002808, 0.7843386213148472, 0.4114021179140049, 0.46428571428571436}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{1.0, 2.0, 3.0}, 270.0), 3, 3, V{0.07142857142857123, 0.944640868594416, -0.3202367695391345, -0.6589265828801302, 0.28571428571428564, 0.6958326704838531, 0.7488081981105631, 0.16131018665900426, 0.6428571428571427}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, 0.0), 3, 3, V{1.0, -0.0, 0.0, 0.0, 1.0, 0.0, -0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, 30.0), 3, 3, V{0.9681012866153427, -0.24373686094371835, 0.058071003702544255, 0.19269891952826643, 0.8724051464613702, 0.4491952658258478, -0.16014688653344814, -0.42367629511812177, 0.8915443744921647}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, 90.0), 3, 3, V{0.7619047619047619, -0.6269119709481752, -0.16273449071638862, 0.24595958999579423, 0.047619047619047505, 0.9681096561820647, -0.5991702711883733, -0.7776334657058742, 0.1904761904761903}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, 179.0), 3, 3, V{0.5238457868675259, -0.38854022513054937, -0.7580383136996736, -0.37330651588140923, -0.9046168525298965, 0.2056953945021298, -0.7656551683242436, 0.17522797600384948, -0.6189243246504119}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, -120.0), 3, 3, V{0.6428571428571429, 0.09225018729494167, -0.7604108079331849, -0.6636787587235129, -0.42857142857142827, -0.6130718031613118, -0.38244633492395763, 0.8987860888755974, -0.21428571428571408}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{-2.0, 0.5, 1.0}, 270.0), 3, 3, V{0.7619047619047619, 0.2459595899957943, -0.5991702711883735, -0.6269119709481754, 0.04761904761904734, -0.7776334657058744, -0.16273449071638868, 0.9681096561820649, 0.19047619047619024}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, 0.0), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, 30.0), 3, 3, V{0.8660254037844387, -0.49999999999999994, 0.0, 0.49999999999999994, 0.8660254037844387, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, 90.0), 3, 3, V{2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, 179.0), 3, 3, V{-0.9998476951563915, -0.01745240643728344, 0.0, 0.01745240643728344, -0.9998476951563915, 0.0, 0.0, 0.0, 1.0000000000000002}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, -120.0), 3, 3, V{-0.4999999999999998, 0.8660254037844388, 0.0, -0.8660254037844388, -0.4999999999999998, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 5.0}, 270.0), 3, 3, V{-2.220446049250313e-16, 1.0, 0.0, -1.0, -2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 0.0}, 30.0), 0, 0, V{}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 0.0}, 30.0), V{}, 1e-09, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0}, 30.0), 0, 0, V{}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0}, 30.0), V{}, 1e-09, 0.0);
  CM(rotation_matrix_axis(V{1.0, NaN, 0.0}, 30.0), 0, 0, V{}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{1.0, NaN, 0.0}, 30.0), V{}, 1e-09, 0.0);
  CM(rotation_matrix_axis(V{1.0, 0.0, 0.0}, NaN), 0, 0, V{}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, NaN), V{}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 0.0), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 30.0), V{0.9659258262890683, 0.0, 0.0, 0.25881904510252074}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 90.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 179.0), V{0.008726535498373897, 0.0, 0.0, 0.9999619230641714}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, -120.0), V{0.5000000000000001, -0.0, -0.0, -0.8660254037844386}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, 0.0), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, 30.0), V{0.9659258262890683, 0.25881904510252074, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, 90.0), V{0.7071067811865476, 0.7071067811865475, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, 179.0), V{0.008726535498373897, 0.9999619230641714, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 0.0, 0.0}, -120.0), V{0.5000000000000001, -0.8660254037844386, -0.0, -0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 1.0, 0.0}, 0.0), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 1.0, 0.0}, 30.0), V{0.9659258262890683, 0.0, 0.25881904510252074, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 1.0, 0.0}, 90.0), V{0.7071067811865476, 0.0, 0.7071067811865475, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 1.0, 0.0}, 179.0), V{0.008726535498373897, 0.0, 0.9999619230641714, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 1.0, 0.0}, -120.0), V{0.5000000000000001, -0.0, -0.8660254037844386, -0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 2.0, 3.0}, 0.0), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 2.0, 3.0}, 30.0), V{0.9659258262890683, 0.06917229942468747, 0.13834459884937494, 0.20751689827406242}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 2.0, 3.0}, 90.0), V{0.7071067811865476, 0.1889822365046136, 0.3779644730092272, 0.5669467095138409}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 2.0, 3.0}, 179.0), V{0.008726535498373897, 0.2672510654232666, 0.5345021308465332, 0.8017531962697999}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{1.0, 2.0, 3.0}, -120.0), V{0.5000000000000001, -0.23145502494313785, -0.4629100498862757, -0.6943650748294136}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{-2.0, 0.5, 1.0}, 0.0), V{1.0, -0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{-2.0, 0.5, 1.0}, 30.0), V{0.9659258262890683, -0.22591578390066494, 0.056478945975166235, 0.11295789195033247}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{-2.0, 0.5, 1.0}, 90.0), V{0.7071067811865475, -0.6172133998483676, 0.1543033499620919, 0.3086066999241838}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{-2.0, 0.5, 1.0}, 179.0), V{0.008726535498373897, -0.8728383246695568, 0.2182095811673892, 0.4364191623347784}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{-2.0, 0.5, 1.0}, -120.0), V{0.5000000000000001, 0.7559289460184544, -0.1889822365046136, -0.3779644730092272}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 5.0}, 0.0), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 5.0}, 30.0), V{0.9659258262890683, 0.0, 0.0, 0.25881904510252074}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 5.0}, 90.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 5.0}, 179.0), V{0.008726535498373897, 0.0, 0.0, 0.9999619230641714}, 1e-12, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 5.0}, -120.0), V{0.5000000000000001, -0.0, -0.0, -0.8660254037844386}, 1e-12, 0.0);
  CM(quat_to_matrix(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}), 3, 3, V{0.7827555543247653, -0.4819544221406552, 0.3937177633188484, 0.5487988669638043, 0.8328888879421272, -0.07152554761601951, -0.2934510960841246, 0.272058882085467, 0.9164444439710636}, 1e-12, 0.0);
  CM(quat_to_matrix(V{1.8793852415718166, 0.18281745652856723, 0.36563491305713447, 0.5484523695857016}), 3, 3, V{0.7827555543247653, -0.4819544221406552, 0.3937177633188484, 0.5487988669638043, 0.8328888879421272, -0.07152554761601951, -0.2934510960841246, 0.272058882085467, 0.9164444439710636}, 1e-12, 0.0);
  CV(quat_rotate(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0}), V{0.7827555543247653, 0.5487988669638043, -0.2934510960841246}, 1e-12, 0.0);
  CV(quat_rotate(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.5, -2.0, 3.0}), V{2.536439911400238, -1.6059549852504107, 2.0584900197001943}, 1e-12, 0.0);
  CV(quat_multiply(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}), V{0.766044443118978, 0.17179221485074325, 0.3435844297014865, 0.5153766445522298}, 1e-12, 0.0);
  CV(quat_multiply(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}), V{0.0666222440442718, -0.24122383437273556, 0.954990010717164, 0.15926901066890414}, 1e-12, 0.0);
  CV(quat_multiply(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0, 0.0}), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-12, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 0.25), V{0.9051427380336208, 0.07004565162129692, 0.14009130324259383, 0.3952020460849612}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 0.5), V{0.8542000336254477, 0.04741399508858726, 0.09482799017717454, 0.5090204985096193}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1.0), V{0.7071067811865476, -1.3877787807814457e-17, 0.0, 0.7071067811865476}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.25), V{0.9493623425775005, 0.21951521084786008, 0.06861503703939492, 0.2140471709559899}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.5), V{0.9275431578101486, 0.34034070739201944, -0.047863238983128026, 0.14676853765545805}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 1.0), V{0.7933533402912352, 0.5444927749373647, -0.2722463874686823, 1.3877787807814457e-17}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.25), V{0.8600092629044832, 0.07587456433045374, 0.45034938946902775, 0.22762369299136112}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.5), V{0.7112363082441993, 0.0542449508689542, 0.681702110079916, 0.16273485260686255}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1.0), V{0.2588190451025207, 0.0, 0.9659258262890683, -8.326672684688675e-17}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.25), V{0.9604597099285509, 0.08164847659872669, 0.1505723900304762, 0.21949630346222562}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.5), V{0.976845528861734, 0.07151577408023768, 0.11764046668665995, 0.16376515929308216}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1.0), V{0.9961946980917455, 0.05031939153678223, 0.05031939153678226, 0.050319391536782214}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.25), V{0.8254364686168717, 0.21807777506575388, 0.08484672487752969, 0.5137097950956704}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.5), V{0.6318969953970659, 0.3238004124075753, -0.021273549935616195, 0.7038514873224191}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1.0), V{0.08715574274765794, 0.43477501056372425, -0.21738750528186215, 0.8695500211274485}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.9659258262890682, 0.06917229942468749, 0.13834459884937497, 0.20751689827406244}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.9848077530122081, 0.04640942761909313, 0.09281885523818625, 0.1392282828572794}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, -1.3877787807814457e-17, -2.7755575615628914e-17, -5.551115123125783e-17}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}), 3, 3, V{2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(quat_to_matrix(V{1.4142135623730951, 0.0, 0.0, 1.414213562373095}), 3, 3, V{2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CV(quat_rotate(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{1.0, 0.0, 0.0}), V{2.220446049250313e-16, 1.0, 0.0}, 1e-12, 0.0);
  CV(quat_rotate(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.5, -2.0, 3.0}), V{2.0, 0.49999999999999956, 3.0}, 1e-12, 0.0);
  CV(quat_multiply(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}), V{0.5609855267969311, 0.5775218001979369, 0.19250726673264557, 0.560985526796931}, 1e-12, 0.0);
  CV(quat_multiply(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}), V{-0.5532362998039051, 0.46114853739009337, 0.15371617913003108, 0.6764931332363439}, 1e-12, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.25), V{0.8018674887844504, 0.1587760749020994, -0.0793880374510497, 0.5705227672747805}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 0.5), V{0.8492000702508433, 0.3081610074864847, -0.15408050374324228, 0.4001939936044845}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, 1.0), V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -1.1102230246251565e-16}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.25), V{0.709763173039257, 0.0, 0.3338439900779725, 0.6203099454998804}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.5), V{0.6279630301995544, 0.0, 0.6279630301995544, 0.4597008433809831}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1.0), V{0.2588190451025209, 5.551115123125784e-17, 0.9659258262890683, 8.326672684688675e-17}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.25), V{0.8240621750480336, 0.013719703042790968, 0.013719703042790968, 0.5661669993490783}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.5), V{0.9130661654602148, 0.02697404683652849, 0.026974046836528494, 0.4060233725862357}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1.0), V{0.9961946980917457, 0.05031939153678223, 0.050319391536782235, 0.050319391536782054}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.25), V{0.5828700985693636, 0.12130704649010224, -0.06065352324505112, 0.8011667733896299}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.5), V{0.43375868559441155, 0.2374371589097404, -0.1187185794548702, 0.8610359441582545}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1.0), V{0.08715574274765803, 0.43477501056372425, -0.21738750528186213, 0.8695500211274484}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.8314696123025452, 0.0, 0.0, 0.5555702330196022}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.9238795325112868, 0.0, 0.0, 0.3826834323650897}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}), 3, 3, V{0.8517638090205044, -0.29647238195899167, -0.4319751617610021, -0.29647238195899167, 0.4070552360820168, -0.8639503235220042, 0.4319751617610021, 0.8639503235220042, 0.258819045102521}, 1e-12, 0.0);
  CM(quat_to_matrix(V{1.5867066805824706, 1.0889855498747294, -0.5444927749373647, -0.0}), 3, 3, V{0.8517638090205044, -0.29647238195899167, -0.4319751617610021, -0.29647238195899167, 0.4070552360820168, -0.8639503235220042, 0.4319751617610021, 0.8639503235220042, 0.258819045102521}, 1e-12, 0.0);
  CV(quat_rotate(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{1.0, 0.0, 0.0}), V{0.8517638090205044, -0.29647238195899167, 0.4319751617610021}, 1e-12, 0.0);
  CV(quat_rotate(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.5, -2.0, 3.0}), V{-0.2770988168547706, -3.554197633709542, -0.7354559308559443}, 1e-12, 0.0);
  CV(quat_multiply(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}), V{0.5609855267969311, 0.19250726673264565, -0.5775218001979368, 0.560985526796931}, 1e-12, 0.0);
  CV(quat_multiply(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}), V{0.7766351187459939, 0.5686426003334824, -0.258687895544826, 0.08101887505366215}, 1e-12, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.0), V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.25), V{0.6246006670455158, 0.4943879721871933, -0.6045283613553063, -2.7755575615628914e-17}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 0.5), V{0.3675299178388867, 0.3743770729733004, -0.851330468575679, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1.0), V{0.25881904510252096, 1.3877787807814457e-16, 0.9659258262890682, -5.551115123125783e-17}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.0), V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.25), V{0.8788482043262209, 0.4343090135295772, -0.19703184887316214, 0.013415105261084309}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.5), V{0.9421196119178358, 0.31314286927384655, -0.11683496100522515, 0.02649098242113208}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1.0), V{0.9961946980917455, 0.05031939153678223, 0.0503193915367823, 0.050319391536782276}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.0), V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.25), V{0.6939716176301446, 0.5950284522313839, -0.2975142261156919, 0.2753721485875166}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.5), V{0.5328966055653543, 0.5926667752613983, -0.29633338763069916, 0.526264025612137}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1.0), V{0.08715574274765808, 0.4347750105637241, -0.21738750528186213, 0.8695500211274486}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.881921264348355, 0.42163005916580365, -0.21081502958290183, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.9469301294951057, 0.28750419802762167, -0.14375209901381084, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}), 3, 3, V{-0.8660254037844387, 0.0, 0.49999999999999994, 0.0, 1.0, 0.0, -0.49999999999999994, 0.0, -0.8660254037844387}, 1e-12, 0.0);
  CM(quat_to_matrix(V{0.5176380902050415, 0.0, 1.9318516525781366, 0.0}), 3, 3, V{-0.8660254037844387, 0.0, 0.49999999999999994, 0.0, 1.0, 0.0, -0.49999999999999994, 0.0, -0.8660254037844387}, 1e-12, 0.0);
  CV(quat_rotate(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0}), V{-0.8660254037844387, 0.0, -0.49999999999999994}, 1e-12, 0.0);
  CV(quat_rotate(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.5, -2.0, 3.0}), V{1.0669872981077804, -2.0, -2.848076211353316}, 1e-12, 0.0);
  CV(quat_multiply(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}), V{0.0666222440442718, 0.2885404738995309, 0.954990010717164, -0.01731909208851802}, 1e-12, 0.0);
  CV(quat_multiply(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}), V{-0.8660254037844387, 0.0, 0.49999999999999994, 0.0}, 1e-12, 0.0);
  CV(quat_multiply(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0, 0.0}), V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1e-12, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.0), V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.25), V{0.5443699884373725, 0.01636949177091568, 0.8385257271944725, 0.016369491770915682}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 0.5), V{0.7764060700978421, 0.031129763514263158, 0.6286934785428564, 0.03112976351426316}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1.0), V{0.9961946980917455, 0.05031939153678222, 0.050319391536782165, 0.05031939153678222}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.0), V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.25), V{0.19673647470902628, -0.14992728688110513, 0.9213597575113746, -0.2998545737622102}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.5), V{0.11139348791521213, -0.28212847021286824, 0.7678600929380411, -0.5642569404257365}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1.0), V{0.08715574274765821, 0.43477501056372425, -0.21738750528186196, 0.8695500211274485}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.5555702330196022, 0.0, 0.8314696123025452, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.7933533402912352, 0.0, 0.6087614290087207, 0.0}, 1e-09, 0.0);
  CV(quat_slerp(V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}), 3, 3, V{0.989871835341472, -0.09519173979102624, 0.10531990444955419, 0.10531990444955419, 0.989871835341472, -0.09519173979102624, -0.09519173979102624, 0.10531990444955419, 0.989871835341472}, 1e-12, 0.0);
  CM(quat_to_matrix(V{1.992389396183491, 0.10063878307356446, 0.10063878307356446, 0.10063878307356446}), 3, 3, V{0.989871835341472, -0.09519173979102624, 0.10531990444955419, 0.10531990444955419, 0.989871835341472, -0.09519173979102624, -0.09519173979102624, 0.10531990444955419, 0.989871835341472}, 1e-12, 0.0);
  CV(quat_rotate(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{1.0, 0.0, 0.0}), V{0.989871835341472, 0.10531990444955419, -0.09519173979102624}, 1e-12, 0.0);
  CV(quat_rotate(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.5, -2.0, 3.0}), V{1.001279110601451, -2.212658937831246, 2.711379827229795}, 1e-12, 0.0);
  CV(quat_multiply(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.7933533402912353, 0.5444927749373647, -0.27224638746868235, -0.0}), V{0.7766351187459937, 0.5960411454645046, -0.20389080528278136, -0.001176760339404753}, 1e-12, 0.0);
  CV(quat_multiply(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}), V{0.032130053866053464, 0.4922002192977749, -0.23405227023614858, 0.837810323736281}, 1e-12, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.0), V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.25), V{0.9143032879311462, 0.1981937671770652, -0.03215492443216939, 0.3517595615832216}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 0.5), V{0.7169891125628971, 0.32104791926957854, -0.11056996341721989, 0.6087931743941108}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1.0), V{0.08715574274765814, 0.43477501056372425, -0.21738750528186204, 0.8695500211274484}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.9978589232386036, 0.03776051426686698, 0.03776051426686698, 0.03776051426686698}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.9990482215818577, 0.025183665037263298, 0.025183665037263298, 0.025183665037263298}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, -6.938893903907228e-18, -6.938893903907228e-18, -6.938893903907228e-18}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}), 3, 3, V{-0.6067491333908352, -0.34060186570589573, 0.7182241002689438, -0.037456753915477314, -0.8902930981068651, -0.45384489756897767, 0.7940103782165484, -0.30227234167376843, 0.5274267254732838}, 1e-12, 0.0);
  CM(quat_to_matrix(V{0.17431148549531628, 0.8695500211274485, -0.43477501056372425, 1.739100042254897}), 3, 3, V{-0.6067491333908352, -0.34060186570589573, 0.7182241002689438, -0.037456753915477314, -0.8902930981068651, -0.45384489756897767, 0.7940103782165484, -0.30227234167376843, 0.5274267254732838}, 1e-12, 0.0);
  CV(quat_rotate(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{1.0, 0.0, 0.0}), V{-0.6067491333908352, -0.037456753915477314, 0.7940103782165484}, 1e-12, 0.0);
  CV(quat_rotate(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{0.5, -2.0, 3.0}), V{2.532501465523205, 0.4003231265490585, 2.5838300488756625}, 1e-12, 0.0);
  CV(quat_multiply(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}), V{-0.5532362998039051, 0.15371617913003116, -0.4611485373900933, 0.6764931332363439}, 1e-12, 0.0);
  CV(quat_multiply(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{0.9961946980917455, 0.05031939153678223, 0.05031939153678223, 0.05031939153678223}), V{0.032130053866053464, 0.3828121493629516, -0.19029704226221925, 0.903443165697175}, 1e-12, 0.0);
  CV(quat_slerp(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{1.0, 0.0, 0.0, 0.0}, 0.0), V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, 1e-09, 0.0);
  CV(quat_slerp(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{1.0, 0.0, 0.0, 0.0}, 0.25), V{0.4422886902190012, 0.39142735493486747, -0.19571367746743373, 0.7828547098697349}, 1e-09, 0.0);
  CV(quat_slerp(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{0.7372773368101241, 0.2948517395399709, -0.14742586976998545, 0.5897034790799418}, 1e-09, 0.0);
  CV(quat_slerp(V{0.08715574274765814, 0.43477501056372425, -0.21738750528186213, 0.8695500211274485}, V{1.0, 0.0, 0.0, 0.0}, 1.0), V{1.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CM(quat_to_matrix(V{1.0, 0.0, 0.0, 0.0}), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CM(quat_to_matrix(V{2.0, 0.0, 0.0, 0.0}), 3, 3, V{1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CV(quat_rotate(V{1.0, 0.0, 0.0, 0.0}, V{1.0, 0.0, 0.0}), V{1.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_rotate(V{1.0, 0.0, 0.0, 0.0}, V{0.5, -2.0, 3.0}), V{0.5, -2.0, 3.0}, 1e-12, 0.0);
  CV(quat_multiply(V{1.0, 0.0, 0.0, 0.0}, V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-12, 0.0);
  CV(quat_multiply(V{1.0, 0.0, 0.0, 0.0}, V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}), V{0.25881904510252074, 0.0, 0.9659258262890683, 0.0}, 1e-12, 0.0);
  CV(quat_multiply(V{1.0, 0.0, 0.0, 0.0}, V{1.0, 0.0, 0.0, 0.0}), V{1.0, 0.0, 0.0, 0.0}, 1e-12, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{-0.7071067811865476, -0.0, -0.0, -0.7071067811865475}, 0.3), V{0.8962402841773089, 0.0656079755176074, 0.1312159510352148, 0.4186064031523902}, 1e-09, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, 0.4), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-12, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{-0.9396926207859083, -0.09140872826428362, -0.18281745652856723, -0.2742261847928508}, 0.4), V{0.9396926207859084, 0.09140872826428363, 0.18281745652856726, 0.2742261847928509}, 1e-12, 0.0);
  CV(quat_slerp(V{0.9396926207859083, 0.09140872826428362, 0.18281745652856723, 0.2742261847928508}, V{0.7764571353075622, 0.0, 2.897777478867205, 0.0}, 0.5), V{0.7112363082441993, 0.05424495086895417, 0.681702110079916, 0.16273485260686255}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.0, 0.0, 0.0, 0.0}), 0, 0, V{}, 1e-09, 0.0);
  CM(quat_to_matrix(V{1.0, 0.0, 0.0}), 0, 0, V{}, 1e-09, 0.0);
  CM(quat_to_matrix(V{1.0, NaN, 0.0, 0.0}), 0, 0, V{}, 1e-09, 0.0);
  CV(quat_rotate(V{1.0, 0.0, 0.0, 0.0}, V{1.0, 2.0}), V{}, 1e-09, 0.0);
  CV(quat_rotate(V{0.0, 0.0, 0.0, 0.0}, V{1.0, 2.0, 3.0}), V{}, 1e-09, 0.0);
  CV(quat_multiply(V{1.0, 0.0, 0.0}, V{1.0, 0.0, 0.0, 0.0}), V{}, 1e-09, 0.0);
  CV(quat_multiply(V{1.0, NaN, 0.0, 0.0}, V{1.0, 0.0, 0.0, 0.0}), V{}, 1e-09, 0.0);
  CV(quat_slerp(V{0.0, 0.0, 0.0, 0.0}, V{1.0, 0.0, 0.0, 0.0}, 0.5), V{}, 1e-09, 0.0);
  CV(quat_slerp(V{1.0, 0.0, 0.0, 0.0}, V{1.0, 0.0, 0.0, 0.0}, NaN), V{}, 1e-09, 0.0);
  CV(quat_rotate(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 90.0), V{1.0, 0.0, 0.0}), V{0.0, 1.0, 0.0}, 1e-12, 0.0);
  CV(quat_multiply(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}), V{0.0, 0.0, 0.0, 1.0}, 1e-12, 0.0);
  CD(angle_between_vectors(V{1.0, 0.0}, V{0.0, 1.0}), 90.0, 1e-09);
  CD(angle_between_vectors(V{1.0, 0.0}, V{1.0, 0.0}), 0.0, 1e-09);
  CD(angle_between_vectors(V{1.0, 0.0}, V{-1.0, 0.0}), 180.0, 1e-09);
  CD(angle_between_vectors(V{1.0, 1.0}, V{1.0, -1.0}), 90.0, 1e-09);
  CD(angle_between_vectors(V{1.0, 2.0, 3.0}, V{4.0, 5.0, 6.0}), 12.93315449189912, 1e-09);
  CD(angle_between_vectors(V{1.0, 0.0, 0.0}, V{0.0, 0.0, 1.0}), 90.0, 1e-09);
  CD(angle_between_vectors(V{1.0, 0.0, 0.0}, V{1.0, 1e-09, 0.0}), 5.7295779513082324e-08, 1e-09);
  CD(angle_between_vectors(V{1.0, 0.0, 0.0}, V{-1.0, 1e-09, 0.0}), 179.99999994270422, 1e-09);
  CD(angle_between_vectors(V{2.0, -1.0, 0.5}, V{-3.0, 0.2, 1.1}), 140.37238564666967, 1e-09);
  CD(angle_between_vectors(V{1.0, 2.0, 3.0, 4.0}, V{4.0, 3.0, 2.0, 5.0}), 26.565051177078008, 1e-09);
  CD(angle_between_vectors(V{0.0, 0.0, 0.0}, V{1.0, 0.0, 0.0}), NaN, 1e-09);
  CD(angle_between_vectors(V{1.0, 2.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(angle_between_vectors(V{1.0, NaN}, V{1.0, 2.0}), NaN, 1e-09);
  CD(angle_between_vectors(V{3.0, 4.0}, V{3.0, 4.0}), 0.0, 1e-09);
  CD(angle_between_vectors(V{}, V{}), NaN, 1e-09);
}

TEST(catalog_examples) {
  CD(haversine_distance(51.5074, -0.1278, 48.8566, 2.3522), 343556.5348808832, 1e-09);
  CD(initial_bearing(51.5074, -0.1278, 48.8566, 2.3522), 148.11561687105336, 1e-09);
  { auto r_ = destination_point(51.5, -0.1, 90.0, 100000.0);
    CDA(std::get<0>(r_), 51.49112803446748, 1e-09, 5.149112803446748e-08);
    CDA(std::get<1>(r_), 1.3444699259186734, 1e-09, 5.149112803446748e-08);
  }
  { auto r_ = geo_midpoint(51.5074, -0.1278, 48.8566, 2.3522);
    CDA(std::get<0>(r_), 50.18859487756829, 1e-09, 5.0188594877568296e-08);
    CDA(std::get<1>(r_), 1.1466176290303252, 1e-09, 5.0188594877568296e-08);
  }
  CD(polygon_signed_area(V{0.0, 4.0, 4.0, 0.0}, V{0.0, 0.0, 3.0, 3.0}), 12.0, 1e-09);
  CD(polygon_area(V{0.0, 4.0, 4.0, 0.0}, V{0.0, 0.0, 3.0, 3.0}), 12.0, 1e-09);
  CD(polygon_perimeter(V{0.0, 4.0, 4.0, 0.0}, V{0.0, 0.0, 3.0, 3.0}), 14.0, 1e-09);
  CD(polyline_length(V{0.0, 3.0, 3.0}, V{0.0, 0.0, 4.0}), 7.0, 1e-09);
  { auto r_ = polygon_centroid(V{0.0, 6.0, 6.0, 0.0}, V{0.0, 0.0, 2.0, 2.0});
    CDA(std::get<0>(r_), 3.0, 1e-09, 3.0000000000000004e-09);
    CDA(std::get<1>(r_), 1.0, 1e-09, 3.0000000000000004e-09);
  }
  CB(point_in_polygon(2.0, 2.0, V{0.0, 4.0, 4.0, 0.0}, V{0.0, 0.0, 4.0, 4.0}), true);
  CB(is_convex_polygon(V{0.0, 4.0, 4.0, 2.0, 0.0}, V{0.0, 0.0, 4.0, 1.0, 4.0}), false);
  { auto r_ = convex_hull(V{0.0, 4.0, 4.0, 0.0, 2.0}, V{0.0, 0.0, 4.0, 4.0, 2.0});
    CV(std::get<0>(r_), V{0.0, 4.0, 4.0, 0.0}, 1e-09, 4.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 4.0, 4.0}, 1e-09, 4.0);
  }
  { auto r_ = bounding_box(V{3.0, -1.0, 2.0}, V{4.0, 9.0, -9.0});
    CDA(std::get<0>(r_), -1.0, 1e-09, 9.000000000000001e-09);
    CDA(std::get<1>(r_), -9.0, 1e-09, 9.000000000000001e-09);
    CDA(std::get<2>(r_), 3.0, 1e-09, 9.000000000000001e-09);
    CDA(std::get<3>(r_), 9.0, 1e-09, 9.000000000000001e-09);
  }
  CD(triangle_area(0.0, 0.0, 4.0, 0.0, 0.0, 3.0), 6.0, 1e-09);
  { auto r_ = segment_intersection(0.0, 0.0, 4.0, 4.0, 0.0, 4.0, 4.0, 0.0);
    CDA(std::get<0>(r_), 2.0, 1e-09, 2e-09);
    CDA(std::get<1>(r_), 2.0, 1e-09, 2e-09);
  }
  CD(point_segment_distance(2.0, 2.0, 1.0, 0.0, 3.0, 0.0), 2.0, 1e-09);
  { auto r_ = rotate_point(1.0, 0.0, 90.0);
    CDA(std::get<0>(r_), 0.0, 1e-09, 1e-09);
    CDA(std::get<1>(r_), 1.0, 1e-09, 1e-09);
  }
  CM(rotation_matrix_2d(30.0), 2, 2, V{0.8660254037844387, -0.49999999999999994, 0.49999999999999994, 0.8660254037844387}, 1e-09, 0.0);
  CM(rotation_matrix_axis(V{0.0, 0.0, 1.0}, 90.0), 3, 3, V{2.220446049250313e-16, -1.0, 0.0, 1.0, 2.220446049250313e-16, 0.0, 0.0, 0.0, 1.0}, 1e-09, 0.0);
  CV(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 90.0), V{0.7071067811865476, 0.0, 0.0, 0.7071067811865475}, 1e-09, 0.0);
  CV(quat_multiply(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}), V{0.0, 0.0, 0.0, 1.0}, 1e-09, 0.0);
  CV(quat_rotate(quat_from_axis_angle(V{0.0, 0.0, 1.0}, 90.0), V{1.0, 0.0, 0.0}), V{2.220446049250313e-16, 1.0, 0.0}, 1e-09, 0.0);
  CM(quat_to_matrix(V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}), 3, 3, V{0.0, -1.0000000000000002, 0.0, 1.0000000000000002, 0.0, 0.0, 0.0, 0.0, 1.0000000000000002}, 1e-09, 0.0);
  CV(quat_slerp(V{1.0, 0.0, 0.0, 0.0}, V{0.7071067811865476, 0.0, 0.0, 0.7071067811865476}, 0.5), V{0.9238795325112867, 0.0, 0.0, 0.3826834323650898}, 1e-09, 0.0);
  CD(angle_between_vectors(V{1.0, 2.0, 3.0}, V{4.0, 5.0, 6.0}), 12.93315449189912, 1e-09);
}

// ---------------------------------------------------------------------------------------------------------------
// Independent reference (Python; numpy / scipy / scikit-learn / shapely or textbook definitions).  The expected values above
// were produced by evaluating the SAME call text with these reference functions; no value comes from the C++ under test.
// Regenerate: python gen_<stem>.py > <stem>_test.cpp
// ---------------------------------------------------------------------------------------------------------------
#if 0
# tg.py -- test + catalog generator used by every gen_<stem>.py (embedded verbatim, under #if 0, in the finished tests).
# A case is a Python expression using the REFERENCE functions below (same names as the C++ functions).  The generator
#   (1) evaluates it in Python -> expected value,   (2) translates the same text to C++ -> actual value,
# and emits one check.  Nothing is ever computed by the C++ code under test.
import math, re, sys, io, json
import numpy as np

NAN = float('nan'); INF = float('inf')
class Txt(list):
    """expected list of strings"""
    pass

def cpp_float(v):
    v = float(v)
    if v != v: return 'NaN'
    if v == INF: return 'Inf'
    if v == -INF: return '-Inf'
    return repr(v)

def cpp_str(s):
    out = []
    for ch in s:
        o = ord(ch)
        if ch == '"': out.append('\\"')
        elif ch == '\\': out.append('\\\\')
        elif 32 <= o < 127: out.append(ch)
        else:
            for b in ch.encode('utf-8'): out.append('" "\\x%02x" "' % b)
    return 'std::string("' + ''.join(out) + '")'

def cpp_val(v):
    if isinstance(v, (bool, np.bool_)): return 'true' if v else 'false'
    if isinstance(v, (int, np.integer)): return '%dLL' % int(v)
    if isinstance(v, (float, np.floating)): return cpp_float(v)
    if isinstance(v, str): return cpp_str(v)
    raise TypeError(type(v))

def flat(v):
    return [float(x) for x in np.asarray(v, dtype=float).ravel()]

def to_cpp_expr(expr):
    """python call text -> C++ call text"""
    s = expr
    s = re.sub(r'\bTrue\b', 'true', s); s = re.sub(r'\bFalse\b', 'false', s)
    s = re.sub(r'\bnan\b', 'NaN', s); s = re.sub(r'\binf\b', 'Inf', s)
    s = re.sub(r'\bmat_from_rows\(', 'MR(', s)
    s = re.sub(r'\bints_\(', 'IV(', s)
    out = []; i = 0
    while i < len(s):                       # [ ... ] -> V{ ... }   (not inside strings)
        c = s[i]
        if c == '"':
            j = i + 1
            while s[j] != '"':
                j += 2 if s[j] == '\\' else 1
            out.append(s[i:j + 1]); i = j + 1; continue
        out.append('V{' if c == '[' else ('}' if c == ']' else c)); i += 1
    return ''.join(out)

class Gen:
    def __init__(self, ns):
        self.ns = ns; self.groups = []; self.data = []; self.cur = None; self.ncases = 0
    def dat(self, name, arr):
        a = [float(x) for x in arr]
        self.data.append((name, a)); self.ns[name] = a
        return a
    def group(self, name):
        self.cur = (name, []); self.groups.append(self.cur)
    def case(self, expr, tol=1e-9, expect=None, scale=None):
        """expect=None: expected value comes from evaluating expr with the reference functions"""
        val = eval(expr, self.ns) if expect is None else expect
        self.cur[1].append(self._emit(expr, val, tol))
        self.ncases += 1
        return val
    def _emit(self, expr, val, tol):
        c = to_cpp_expr(expr)
        if isinstance(val, tuple):
            lines = ['{ auto r_ = %s;' % c]
            sc = 0.0
            for e in val:
                if not isinstance(e, (str, bool)):
                    ar = np.asarray(e, dtype=float).ravel()
                    ar = ar[np.isfinite(ar)]
                    if ar.size: sc = max(sc, float(np.max(np.abs(ar))))
            for k, e in enumerate(val):
                lines.append('  ' + self._chk('std::get<%d>(r_)' % k, '%s [%d]' % (expr[:60].replace('"', "'"), k), e, tol, sc))
            lines.append('}')
            return '\n  '.join(lines)
        return self._chk(c, expr[:70].replace('"', "'"), val, tol)
    def _chk(self, c, what, val, tol, sc=0.0):
        what = what.replace('\\', '/')
        if isinstance(val, Txt): return 'CT(%s, std::vector<std::string>{%s});' % (c, ', '.join(cpp_str(x) for x in val))
        if isinstance(val, (bool, np.bool_)): return 'CB(%s, %s);' % (c, 'true' if val else 'false')
        if isinstance(val, (int, np.integer)): return ('CI(%s, INT64_MIN);' % c) if int(val) == -2**63 else ('CI(%s, %dLL);' % (c, int(val)))
        if isinstance(val, (float, np.floating)):
            if sc > 0: return 'CDA(%s, %s, %g, %s);' % (c, cpp_float(val), tol, cpp_float(sc * tol))
            return 'CD(%s, %s, %g);' % (c, cpp_float(val), tol)
        if isinstance(val, str): return 'CS(%s, %s);' % (c, cpp_str(val))
        arr = np.asarray(val, dtype=float)
        if arr.ndim == 2 and not isinstance(val, list) or (isinstance(val, list) and len(val) and isinstance(val[0], (list, np.ndarray))):
            arr = np.asarray(val, dtype=float)
            return 'CM(%s, %d, %d, V{%s}, %g, %r);' % (c, arr.shape[0], arr.shape[1], ', '.join(cpp_float(x) for x in arr.ravel()), tol, sc)
        return 'CV(%s, V{%s}, %g, %r);' % (c, ', '.join(cpp_float(x) for x in arr.ravel()), tol, sc)
    def emit_cpp(self, header_comment, includes, using, ref_source):
        o = io.StringIO()
        o.write(header_comment.rstrip() + '\n')
        for inc in includes: o.write('#include %s\n' % inc)
        o.write(PRELUDE)
        for ln in using: o.write(ln + '\n')
        o.write('\nnamespace {\n')
        for name, a in self.data:
            o.write('const V %s{%s};\n' % (name, ', '.join(cpp_float(x) for x in a)))
        o.write('}  // namespace\n\n')
        for gname, cases in self.groups:
            o.write('TEST(%s) {\n' % gname)
            for c in cases: o.write('  ' + c + '\n')
            o.write('}\n\n')
        o.write('// ---------------------------------------------------------------------------------------------------------------\n')
        o.write('// Independent reference (Python; numpy / scipy / scikit-learn / shapely or textbook definitions).  The expected values above\n')
        o.write('// were produced by evaluating the SAME call text with these reference functions; no value comes from the C++ under test.\n')
        o.write('// Regenerate: python gen_<stem>.py > <stem>_test.cpp\n')
        o.write('// ---------------------------------------------------------------------------------------------------------------\n')
        o.write('#if 0\n' + ref_source.replace('# endif', '# endif') + '\n# endif\n')
        return o.getvalue()

PRELUDE = r'''
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <tuple>
#include <vector>
#include "check.hpp"
using V = std::vector<double>;
using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;

namespace {
[[maybe_unused]] std::vector<std::int64_t> IV(const V& v) { return std::vector<std::int64_t>(v.begin(), v.end()); }
[[maybe_unused]] Matrix MR(const V& flat, long cols) {
  Matrix m;
  if (cols <= 0) return m;
  m.rows = static_cast<long>(flat.size()) / cols; m.cols = cols; m.a = flat;
  return m;
}
void fail(int line, const char* what, const char* msg) { ++scrub_test::failures(); std::printf("  line %d: %s: %s\n", line, what, msg); }
[[maybe_unused]] void chk_d(int line, const char* what, double a, double e, double tol) {
  ++scrub_test::checks();
  if (!scrub_test::near(a, e, tol, tol * 1e-3 * (std::fabs(e) > 1 ? std::fabs(e) : 1.0) * 1e-6 + 1e-300)) {
    ++scrub_test::failures(); std::printf("  line %d: %s = %.17g, expected %.17g (tol %g)\n", line, what, a, e, tol); }
}
[[maybe_unused]] void chk_da(int line, const char* what, double a, double e, double tol, double atol) {
  ++scrub_test::checks();
  if (!scrub_test::near(a, e, tol, atol)) {
    ++scrub_test::failures(); std::printf("  line %d: %s = %.17g, expected %.17g (tol %g, abs %g)\n", line, what, a, e, tol, atol); }
}
template <class A> void chk_v(int line, const char* what, const std::vector<A>& a, const V& e, double tol, double extra = 0.0) {
  ++scrub_test::checks();
  if (a.size() != e.size()) { ++scrub_test::failures(); std::printf("  line %d: %s has %zu elements, expected %zu\n", line, what, a.size(), e.size()); return; }
  double scale = extra;
  for (double x : e) if (x == x && std::fabs(x) < 1e300) scale = std::fmax(scale, std::fabs(x));
  for (std::size_t i = 0; i < a.size(); ++i) {
    double x = static_cast<double>(a[i]);
    if (!scrub_test::near(x, e[i], tol, tol * 1e-2 * scale)) {
      ++scrub_test::failures(); std::printf("  line %d: %s[%zu] = %.17g, expected %.17g (tol %g)\n", line, what, i, x, e[i], tol); return; }
  }
}
[[maybe_unused]] void chk_m(int line, const char* what, const Matrix& m, long r, long c, const V& e, double tol, double extra = 0.0) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) { ++scrub_test::failures(); std::printf("  line %d: %s is %ldx%ld, expected %ldx%ld\n", line, what, (long)m.rows, (long)m.cols, r, c); return; }
  chk_v(line, what, m.a, e, tol, extra);
}
[[maybe_unused]] void chk_i(int line, const char* what, long long a, long long e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = %lld, expected %lld\n", line, what, a, e); }
}
[[maybe_unused]] void chk_b(int line, const char* what, bool a, bool e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = %d, expected %d\n", line, what, (int)a, (int)e); }
}
[[maybe_unused]] void chk_t(int line, const char* what, const std::vector<std::string>& a, const std::vector<std::string>& e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s has %zu entries (first '%s'), expected %zu (first '%s')\n", line, what, a.size(), a.empty() ? "" : a[0].c_str(), e.size(), e.empty() ? "" : e[0].c_str()); }
}
[[maybe_unused]] void chk_s(int line, const char* what, const std::string& a, const std::string& e) {
  ++scrub_test::checks();
  if (a != e) { ++scrub_test::failures(); std::printf("  line %d: %s = '%s', expected '%s'\n", line, what, a.c_str(), e.c_str()); }
}
}  // namespace
#define CD(a, e, tol) chk_d(__LINE__, #a, (a), (e), (tol))
#define CDA(a, e, tol, atol) chk_da(__LINE__, #a, (a), (e), (tol), (atol))
#define CV(a, ...) chk_v(__LINE__, #a, (a), __VA_ARGS__)
#define CM(a, r, c, ...) chk_m(__LINE__, #a, (a), (r), (c), __VA_ARGS__)
#define CI(a, e) chk_i(__LINE__, #a, (a), (e))
#define CB(a, e) chk_b(__LINE__, #a, (a), (e))
#define CS(a, e) chk_s(__LINE__, #a, (a), (e))
#define CT(a, ...) chk_t(__LINE__, #a, (a), __VA_ARGS__)
'''

# ------------------------------------------------------------------ catalog builder
def fmt_num(x):
    x = float(x)
    if x != x: return 'nan'
    if x == INF: return 'inf'
    if x == -INF: return '-inf'
    if x == int(x) and abs(x) < 1e15: return str(int(x))
    return '%.15g' % x

def fmt_result(v):
    if isinstance(v, Txt): return '[' + ', '.join('"' + x.replace('\\', '\\\\').replace('"', '\\"') + '"' for x in v) + ']'
    if isinstance(v, (bool, np.bool_)): return 'true' if v else 'false'
    if isinstance(v, (int, np.integer)): return str(int(v))
    if isinstance(v, (float, np.floating)): return fmt_num(v)
    if isinstance(v, str): return v
    if isinstance(v, tuple): return '(' + ', '.join(fmt_result(e) for e in v) + ')'
    arr = v
    if isinstance(arr, np.ndarray): arr = arr.tolist()
    return '[' + ', '.join(fmt_result(e) for e in arr) + ']'

def toml_str(s):
    s = s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', ' ')
    return '"' + s + '"'

class Catalog:
    def __init__(self, ns, stem, cpp_ns, header_comment):
        self.ns = ns; self.stem = stem; self.cpp_ns = cpp_ns; self.entries = []; self.header_comment = header_comment
    def fn(self, name, category, sig, summary, description, keywords, example=None, kind=None, formula=None,
           aliases=None, see_also=None, cpp=None, no_result=False, result=None):
        if kind is None: kind = 'pure' if not re.search(r'(series|ints|texts|matrix)', sig.split('->')[0]) else 'series'
        self.entries.append(dict(name=name, category=category, sig=sig, summary=summary, description=description, keywords=keywords,
                                 example=example, kind=kind, formula=formula, aliases=aliases or [], see_also=see_also or [],
                                 cpp=cpp or ('scrub::math::%s::%s' % (self.cpp_ns, name)), no_result=no_result, result=result))
    def toml(self, gen=None):
        o = io.StringIO()
        o.write(self.header_comment.rstrip() + '\n')
        for e in self.entries:
            assert len(e['summary']) <= 100, (e['name'], len(e['summary']))
            assert len(e['keywords']) >= 3, e['name']
            o.write('\n[[fn]]\nname = %s\n' % toml_str(e['name']))
            if e['aliases']: o.write('aliases = [%s]\n' % ', '.join(toml_str(a) for a in e['aliases']))
            o.write('category = %s\nkind = %s\nsig = %s\ncpp = %s\nheader = %s\n' % (
                toml_str(e['category']), toml_str(e['kind']), toml_str(e['sig']), toml_str(e['cpp']), toml_str('math/%s.hpp' % self.stem)))
            o.write('summary = %s\n' % toml_str(e['summary']))
            if e['formula']: o.write('formula = %s\n' % toml_str(e['formula']))
            o.write('description = %s\n' % toml_str(e['description']))
            o.write('keywords = [%s]\n' % ', '.join(toml_str(k) for k in e['keywords']))
            if e['example']:
                o.write('example = %s\n' % toml_str(e['example']))
                if e['result'] is not None:
                    o.write('result = %s\n' % toml_str(e['result']))
                elif not e['no_result']:
                    v = eval(e['example'], self.ns)
                    o.write('result = %s\n' % toml_str(fmt_result(v)))
                    if gen is not None: gen_case_from_example(gen, e)
            if e['see_also']: o.write('see_also = [%s]\n' % ', '.join(toml_str(a) for a in e['see_also']))
        return o.getvalue()

def gen_case_from_example(gen, e):
    pass

# ---- gen_geom.py ----
# gen_geom.py -- independent reference + test/catalog generator for geom.hpp
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tg import *
from shapely.geometry import Polygon, Point, LineString, MultiPoint, LinearRing
import shapely.affinity as saff
from scipy.spatial.transform import Rotation as Rot, Slerp
from sklearn.metrics.pairwise import haversine_distances

R0 = 6371008.8
def _A(x): return np.asarray(x, float)
def _bad(*xs):
    for x in xs:
        a = np.asarray(x, float)
        if a.size and not np.isfinite(a).all(): return True
    return False
# ----------------------------------------------------------------------------- geography
def haversine_distance(lat1, lon1, lat2, lon2, radius=R0):
    if _bad(lat1, lon1, lat2, lon2) or not radius >= 0: return NAN
    return float(haversine_distances(np.radians([[lat1, lon1]]), np.radians([[lat2, lon2]]))[0, 0] * radius)
def initial_bearing(lat1, lon1, lat2, lon2):
    if _bad(lat1, lon1, lat2, lon2): return NAN
    p1, p2, dl = np.radians(lat1), np.radians(lat2), np.radians(lon2 - lon1)
    b = np.degrees(np.arctan2(np.sin(dl) * np.cos(p2), np.cos(p1) * np.sin(p2) - np.sin(p1) * np.cos(p2) * np.cos(dl)))
    b = float(b % 360.0)
    return 0.0 if b >= 360.0 else b
def destination_point(lat, lon, bearing, distance, radius=R0):
    if _bad(lat, lon, bearing, distance) or not radius > 0: return (NAN, NAN)
    p1, l1, th, dd = np.radians(lat), np.radians(lon), np.radians(bearing), distance / radius
    p2 = np.arcsin(np.sin(p1) * np.cos(dd) + np.cos(p1) * np.sin(dd) * np.cos(th))
    l2 = l1 + np.arctan2(np.sin(th) * np.sin(dd) * np.cos(p1), np.cos(dd) - np.sin(p1) * np.sin(p2))
    return (float(np.degrees(p2)), float((np.degrees(l2) + 180.0) % 360.0 - 180.0))
def geo_midpoint(lat1, lon1, lat2, lon2):
    if _bad(lat1, lon1, lat2, lon2): return (NAN, NAN)
    # midpoint = normalised sum of the two unit vectors on the sphere (independent of the closed-form used by the C++)
    def vec(la, lo): la, lo = np.radians(la), np.radians(lo); return np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)])
    m = vec(lat1, lon1) + vec(lat2, lon2); m /= np.linalg.norm(m)
    return (float(np.degrees(np.arcsin(m[2]))), float(np.degrees(np.arctan2(m[1], m[0]))))
# ----------------------------------------------------------------------------- polygons
def _pts(xs, ys): return list(zip([float(v) for v in xs], [float(v) for v in ys]))
def polygon_signed_area(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys): return NAN
    if len(xs) < 3: return 0.0
    p = Polygon(_pts(xs, ys)); a = p.area
    if a == 0: return 0.0
    return float(a if LinearRing(_pts(xs, ys)).is_ccw else -a)
def polygon_area(xs, ys):
    a = polygon_signed_area(xs, ys); return a if a != a else abs(a)
def polygon_perimeter(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys): return NAN
    if len(xs) < 2: return 0.0
    c = _pts(xs, ys); return float(LineString(c + [c[0]]).length)
def polyline_length(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys): return NAN
    return float(LineString(_pts(xs, ys)).length) if len(xs) >= 2 else 0.0
def polygon_centroid(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys) or len(xs) < 3: return (NAN, NAN)
    p = Polygon(_pts(xs, ys))
    if p.area == 0: return (NAN, NAN)
    c = p.centroid; return (float(c.x), float(c.y))
def point_in_polygon(px, py, xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys, px, py) or len(xs) < 3: return False
    return bool(Polygon(_pts(xs, ys)).covers(Point(px, py)))
def is_convex_polygon(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys) or len(xs) < 3: return False
    p = Polygon(_pts(xs, ys))
    return bool(p.is_valid and p.area > 0 and p.equals(p.convex_hull))
def convex_hull(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys) or len(xs) == 0: return ([], [])
    h = MultiPoint(_pts(xs, ys)).convex_hull
    if h.geom_type == 'Point': return ([float(h.x)], [float(h.y)])
    if h.geom_type == 'LineString':
        c = sorted(set(h.coords)); return ([c[0][0], c[-1][0]], [c[0][1], c[-1][1]])
    c = list(h.exterior.coords)[:-1]
    if not LinearRing(c).is_ccw: c = c[::-1]
    i0 = min(range(len(c)), key=lambda i: c[i]); c = c[i0:] + c[:i0]
    return ([float(p[0]) for p in c], [float(p[1]) for p in c])
def bounding_box(xs, ys):
    if len(xs) != len(ys) or _bad(xs, ys) or len(xs) == 0: return (NAN, NAN, NAN, NAN)
    return (float(min(xs)), float(min(ys)), float(max(xs)), float(max(ys)))
def triangle_area(x1, y1, x2, y2, x3, y3):
    if _bad(x1, y1, x2, y2, x3, y3): return NAN
    return float(Polygon([(x1, y1), (x2, y2), (x3, y3)]).area)
def segment_intersection(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2):
    if _bad(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2): return (NAN, NAN)
    a = LineString([(ax1, ay1), (ax2, ay2)]); b = LineString([(bx1, by1), (bx2, by2)])
    i = a.intersection(b)
    if i.geom_type == 'Point' and not i.is_empty: return (float(i.x), float(i.y))
    return (NAN, NAN)
def point_segment_distance(px, py, x1, y1, x2, y2):
    if _bad(px, py, x1, y1, x2, y2): return NAN
    if x1 == x2 and y1 == y2: return float(np.hypot(px - x1, py - y1))
    return float(Point(px, py).distance(LineString([(x1, y1), (x2, y2)])))
# ----------------------------------------------------------------------------- rotations
def rotate_point(x, y, angle_deg, cx=0.0, cy=0.0):
    if _bad(x, y, angle_deg, cx, cy): return (NAN, NAN)
    p = saff.rotate(Point(x, y), angle_deg, origin=(cx, cy)); return (float(p.x), float(p.y))
def rotation_matrix_2d(angle_deg):
    if _bad(angle_deg): return np.zeros((0, 0))
    return Rot.from_euler('z', angle_deg, degrees=True).as_matrix()[:2, :2]
def rotation_matrix_axis(axis, angle_deg):
    axis = _A(axis)
    if axis.size != 3 or _bad(axis, angle_deg) or not np.linalg.norm(axis) > 0: return np.zeros((0, 0))
    return Rot.from_rotvec(axis / np.linalg.norm(axis) * np.radians(angle_deg)).as_matrix()
def _wxyz(q): return [float(q[3]), float(q[0]), float(q[1]), float(q[2])]
def _rot(q): q = _A(q); return Rot.from_quat([q[1], q[2], q[3], q[0]])
def quat_from_axis_angle(axis, angle_deg):
    axis = _A(axis)
    if axis.size != 3 or _bad(axis, angle_deg) or not np.linalg.norm(axis) > 0: return []
    return _wxyz(Rot.from_rotvec(axis / np.linalg.norm(axis) * np.radians(angle_deg)).as_quat())
def quat_multiply(a, b):
    if len(a) != 4 or len(b) != 4 or _bad(a, b): return []
    return _wxyz((_rot(a) * _rot(b)).as_quat())
def quat_to_matrix(q):
    if len(q) != 4 or _bad(q) or not np.linalg.norm(_A(q)) > 0: return np.zeros((0, 0))
    return _rot(q).as_matrix()
def quat_rotate(q, v):
    if len(q) != 4 or len(v) != 3 or _bad(q, v) or not np.linalg.norm(_A(q)) > 0: return []
    return [float(t) for t in _rot(q).apply(_A(v))]
def quat_slerp(a, b, t):
    if len(a) != 4 or len(b) != 4 or _bad(a, b, t) or not np.linalg.norm(_A(a)) > 0 or not np.linalg.norm(_A(b)) > 0: return []
    r = Slerp([0.0, 1.0], Rot.concatenate([_rot(a), _rot(b)]))([t])
    return _wxyz(r.as_quat(canonical=True)[0])
def angle_between_vectors(a, b):
    a, b = _A(a), _A(b)
    if len(a) != len(b) or len(a) == 0 or _bad(a, b) or not np.linalg.norm(a) > 0 or not np.linalg.norm(b) > 0: return NAN
    if len(a) == 2: return float(np.degrees(np.arctan2(abs(a[0] * b[1] - a[1] * b[0]), a @ b)))
    if len(a) == 3: return float(np.degrees(np.arctan2(np.linalg.norm(np.cross(a, b)), a @ b)))
    return float(np.degrees(np.arccos(np.clip(a @ b / np.linalg.norm(a) / np.linalg.norm(b), -1, 1))))
def mat_from_rows(flat, cols): return np.array(flat, float).reshape(-1, cols)
true = True; false = False; nan = NAN; inf = INF
NS = dict(globals())
G = Gen(NS)
rng = np.random.default_rng(20261219)

# ----------------------------------------------------------------------------- data
def star(n, seed, scale=10.0):
    r = np.random.default_rng(seed); ang = np.sort(r.uniform(0, 2 * np.pi, n)); rad = r.uniform(0.3, 1.0, n) * scale
    return np.round(rad * np.cos(ang) + 3, 3), np.round(rad * np.sin(ang) - 2, 3)
def circ(n, seed):
    r = np.random.default_rng(seed); ang = np.sort(r.uniform(0, 2 * np.pi, n)); return np.round(7 * np.cos(ang), 4), np.round(5 * np.sin(ang), 4)
sx5, sy5 = star(5, 1); sx9, sy9 = star(9, 2); sx30, sy30 = star(30, 3); cx8, cy8 = circ(8, 4)
for nm, v in [('sx5', sx5), ('sy5', sy5), ('sx9', sx9), ('sy9', sy9), ('sx30', sx30), ('sy30', sy30), ('cx8', cx8), ('cy8', cy8)]: G.dat(nm, v)
cl = np.round(rng.normal(size=(60, 2)) * 5, 1); G.dat('hx60', cl[:, 0]); G.dat('hy60', cl[:, 1])
cl2 = rng.integers(-5, 6, size=(120, 2)).astype(float); G.dat('hx120', cl2[:, 0]); G.dat('hy120', cl2[:, 1])
G.dat('rx', [0, 4, 4, 0]); G.dat('ry', [0, 0, 4, 4])            # CCW square
G.dat('rxc', [0, 0, 4, 4]); G.dat('ryc', [0, 4, 4, 0])         # CW square
G.dat('Lx', [0, 6, 6, 3, 3, 0]); G.dat('Ly', [0, 0, 6, 6, 3, 3])    # concave L shape ... (simple)
G.dat('Cx', [0, 4, 4, 2, 0]); G.dat('Cy', [0, 0, 4, 1, 4])           # concave

G.group('geography')
cities = [(51.5074, -0.1278, 48.8566, 2.3522), (40.7128, -74.0060, 34.0522, -118.2437), (-33.8688, 151.2093, 35.6762, 139.6503), (0.0, 0.0, 0.0, 90.0), (0.0, 0.0, 0.0, 180.0), (89.0, 10.0, 89.0, -170.0),
          (35.0, 45.0, 34.0, 135.0), (-90.0, 0.0, 90.0, 0.0), (10.0, 20.0, 10.0, 20.0), (60.0, 5.0, -45.0, -120.0), (1.0, 179.5, 1.5, -179.5), (-12.0, -77.0, -34.0, -58.0), (45.0, 100.0, 45.0, 101.0)]
for a in cities:
    G.case('haversine_distance(%r, %r, %r, %r)' % a, 1e-9); G.case('haversine_distance(%r, %r, %r, %r, 1.0)' % a, 1e-9); G.case('haversine_distance(%r, %r, %r, %r, 3389500.0)' % a, 1e-9)
    G.case('initial_bearing(%r, %r, %r, %r)' % a, 1e-9); G.case('geo_midpoint(%r, %r, %r, %r)' % a, 1e-9) if not (a[0] == -90.0 or abs(abs(a[3] - a[1]) - 180.0) < 1e-9 or (a[1] == a[3] and abs(a[0]) == abs(a[2]) and a[0] != a[2])) else None
G.case('haversine_distance(0.0, 0.0, 0.0, 180.0, 1.0)', expect=math.pi, tol=1e-12); G.case('haversine_distance(0.0, 0.0, 0.0, 90.0, 1.0)', expect=math.pi / 2, tol=1e-12)
G.case('haversine_distance(0.0, 0.0, 0.0, 1.0)', expect=2 * math.pi * R0 / 360.0, tol=1e-9)
G.case('initial_bearing(0.0, 0.0, 10.0, 0.0)', expect=0.0); G.case('initial_bearing(0.0, 0.0, 0.0, 10.0)', expect=90.0, tol=1e-12); G.case('initial_bearing(10.0, 0.0, 0.0, 0.0)', expect=180.0, tol=1e-12)
G.case('initial_bearing(0.0, 10.0, 0.0, 0.0)', expect=270.0, tol=1e-12); G.case('initial_bearing(5.0, 5.0, 5.0, 5.0)', expect=0.0)
for e in ['haversine_distance(nan, 0.0, 1.0, 1.0)', 'haversine_distance(0.0, 0.0, inf, 1.0)', 'haversine_distance(0.0, 0.0, 1.0, 1.0, -1.0)', 'initial_bearing(0.0, nan, 1.0, 1.0)']: G.case(e, expect=NAN)
for e in ['destination_point(nan, 0.0, 0.0, 1.0)', 'destination_point(0.0, 0.0, 0.0, 1.0, 0.0)', 'geo_midpoint(nan, 0.0, 1.0, 1.0)']: G.case(e, expect=(NAN, NAN))
for lat, lon, brg, dist in [(51.5, -0.1, 90.0, 100000.0), (0.0, 0.0, 0.0, 1000000.0), (40.0, -74.0, 45.0, 5.5e6), (-33.0, 151.0, 225.0, 2.0e7), (89.0, 0.0, 0.0, 300000.0), (10.0, 179.0, 90.0, 400000.0), (10.0, -179.0, 270.0, 400000.0),
                            (0.0, 0.0, 90.0, 0.0), (30.0, 30.0, 360.0, 1000.0), (30.0, 30.0, -90.0, 1000.0), (0.0, 0.0, 90.0, 2 * math.pi * R0)]:
    G.case('destination_point(%r, %r, %r, %r)' % (lat, lon, brg, dist), 1e-9); G.case('destination_point(%r, %r, %r, %r, 1737400.0)' % (lat, lon, brg, dist), 1e-9)
# round trip: the destination is at the requested distance (checked against sklearn's haversine)
for lat, lon, brg, dist in [(51.5, -0.1, 90.0, 100000.0), (40.0, -74.0, 45.0, 5.5e6), (-33.0, 151.0, 225.0, 1.5e7)]:
    p = destination_point(lat, lon, brg, dist); G.case('haversine_distance(%r, %r, %r, %r)' % (lat, lon, p[0], p[1]), expect=dist, tol=1e-6)
    G.case('initial_bearing(%r, %r, %r, %r)' % (lat, lon, p[0], p[1]), expect=brg % 360.0, tol=1e-7)

G.group('polygons')
polys = [('rx', 'ry'), ('rxc', 'ryc'), ('Lx', 'Ly'), ('Cx', 'Cy'), ('sx5', 'sy5'), ('sx9', 'sy9'), ('sx30', 'sy30'), ('cx8', 'cy8')]
for X, Y in polys:
    for fn in ['polygon_area', 'polygon_signed_area', 'polygon_perimeter', 'polyline_length', 'polygon_centroid', 'is_convex_polygon', 'bounding_box']:
        G.case('%s(%s, %s)' % (fn, X, Y), 1e-9)
    G.case('convex_hull(%s, %s)' % (X, Y), 1e-12)
for e in ['polygon_area([], [])', 'polygon_area([1.0], [2.0])', 'polygon_area([0.0, 1.0], [0.0, 1.0])', 'polygon_signed_area([0.0, 1.0, 2.0], [0.0, 1.0, 2.0])', 'polygon_perimeter([], [])', 'polygon_perimeter([1.0], [1.0])',
          'polygon_perimeter([0.0, 3.0], [0.0, 4.0])', 'polyline_length([], [])', 'polyline_length([1.0], [1.0])', 'polyline_length([0.0, 3.0], [0.0, 4.0])', 'polygon_area([0.0, 1.0, nan], [0.0, 1.0, 2.0])', 'polygon_area([0.0, 1.0, 2.0], [0.0, 1.0])',
          'polygon_perimeter([0.0, 1.0, nan], [0.0, 1.0, 2.0])', 'polyline_length([0.0, 1.0], [0.0, inf])', 'polygon_centroid([0.0, 1.0, 2.0], [0.0, 1.0, 2.0])', 'polygon_centroid([0.0, 1.0], [0.0, 1.0])', 'polygon_centroid([], [])',
          'polygon_centroid([0.0, 1.0, nan], [0.0, 1.0, 2.0])', 'is_convex_polygon([0.0, 1.0], [0.0, 1.0])', 'is_convex_polygon([0.0, 1.0, 2.0], [0.0, 1.0, 2.0])', 'is_convex_polygon([], [])', 'bounding_box([], [])', 'bounding_box([1.0, nan], [1.0, 2.0])',
          'bounding_box([3.0], [4.0])', 'bounding_box([3.0, -1.0, 2.0], [4.0, 9.0, -9.0])']:
    G.case(e, 1e-12)
G.case('polygon_area([0.0, 1000000.0, 1000000.0, 0.0], [0.0, 0.0, 1.0, 1.0])', expect=1e6, tol=1e-9)
G.case('polygon_area([1e8, 1e8 + 1.0, 1e8 + 1.0, 1e8], [1e8, 1e8, 1e8 + 1.0, 1e8 + 1.0])', expect=1.0, tol=1e-6)
G.case('polygon_centroid([0.0, 6.0, 6.0, 0.0], [0.0, 0.0, 2.0, 2.0])', expect=(3.0, 1.0), tol=1e-12)
G.case('polygon_signed_area([0.0, 4.0, 4.0, 0.0], [0.0, 0.0, 3.0, 3.0])', expect=12.0); G.case('polygon_signed_area([0.0, 0.0, 4.0, 4.0], [0.0, 3.0, 3.0, 0.0])', expect=-12.0)
# point in polygon
qs = [(2.0, 2.0), (5.0, 2.0), (0.0, 2.0), (4.0, 4.0), (0.0, 0.0), (2.0, 0.0), (-0.1, 2.0), (4.0000001, 2.0), (2.0, 4.0), (2.0, 4.1), (3.0, 3.0), (1.0, 3.0), (2.0, 1.0), (2.0, 0.5), (3.9, 3.5)]
for X, Y in [('rx', 'ry'), ('rxc', 'ryc'), ('Cx', 'Cy'), ('Lx', 'Ly')]:
    for q in qs: G.case('point_in_polygon(%r, %r, %s, %s)' % (q[0], q[1], X, Y))
r = np.random.default_rng(55)
for X, Y in [('sx9', 'sy9'), ('sx30', 'sy30'), ('cx8', 'cy8')]:
    for q in np.round(r.uniform(-12, 12, size=(40, 2)), 2): G.case('point_in_polygon(%r, %r, %s, %s)' % (float(q[0]), float(q[1]), X, Y))
for e in ['point_in_polygon(1.0, 1.0, [0.0, 1.0], [0.0, 1.0])', 'point_in_polygon(nan, 1.0, rx, ry)', 'point_in_polygon(1.0, 1.0, [0.0, nan, 4.0], [0.0, 0.0, 4.0])', 'point_in_polygon(1.0, 1.0, [], [])', 'point_in_polygon(1.0, 1.0, rx, [0.0, 1.0])']:
    G.case(e)
# convex hull
for X, Y in [('hx60', 'hy60'), ('hx120', 'hy120')]: G.case('convex_hull(%s, %s)' % (X, Y), 1e-12)
for e in ['convex_hull([], [])', 'convex_hull([3.0], [4.0])', 'convex_hull([3.0, 3.0, 3.0], [4.0, 4.0, 4.0])', 'convex_hull([0.0, 1.0], [0.0, 1.0])', 'convex_hull([2.0, 0.0, 1.0, 3.0], [2.0, 0.0, 1.0, 3.0])', 'convex_hull([0.0, 5.0, 2.0, 1.0, 0.0], [0.0, 0.0, 3.0, 1.0, 0.0])',
          'convex_hull([0.0, 4.0, 4.0, 0.0, 2.0, 2.0, 4.0, 0.0, 2.0], [0.0, 0.0, 4.0, 4.0, 2.0, 0.0, 2.0, 2.0, 4.0])', 'convex_hull([0.0, 1.0, 2.0, 3.0], [1.0, 1.0, 1.0, 1.0])', 'convex_hull([1.0, 1.0, 1.0], [0.0, 5.0, 2.0])',
          'convex_hull([0.0, nan, 1.0], [0.0, 1.0, 1.0])', 'convex_hull([0.0, 1.0, 2.0], [0.0, 1.0])', 'convex_hull([0.0, 2.0, 2.0, 0.0, 1.0], [0.0, 0.0, 2.0, 2.0, 1.0])']:
    G.case(e, 1e-12)
# triangle area and segments
for t in [(0, 0, 4, 0, 0, 3), (1, 1, 4, 5, 7, 2), (0, 0, 1, 1, 2, 2), (-2.5, 1.25, 3.5, -4.0, 0.0, 6.0), (0, 0, 0, 0, 0, 0), (1e6, 1e6, 1e6 + 3, 1e6, 1e6, 1e6 + 4)]: G.case('triangle_area(%r, %r, %r, %r, %r, %r)' % tuple(float(v) for v in t), 1e-6)
G.case('triangle_area(nan, 0.0, 1.0, 0.0, 0.0, 1.0)', expect=NAN)
segs = [((0, 0, 4, 4), (0, 4, 4, 0)), ((0, 0, 4, 0), (2, -1, 2, 1)), ((0, 0, 4, 0), (4, 0, 4, 5)), ((0, 0, 4, 0), (5, -1, 5, 1)), ((0, 0, 4, 0), (0, 1, 4, 1)), ((0, 0, 4, 0), (1, 0, 3, 0)), ((0, 0, 4, 0), (4, 0, 8, 0)),
        ((0, 0, 10, 0), (3, 5, 3, 1)), ((1, 1, 1, 1), (0, 0, 2, 2)), ((0, 0, 3, 7), (1, 9, 6, -2)), ((-3, -2, 5, 6), (-1, 4, 7, -1)), ((0, 0, 1, 0), (0.5, 0, 0.5, 1)), ((0, 0, 2, 2), (2, 2, 3, 0)), ((0, 0, 2, 2), (1, 1.0000001, 3, 3)), ((4, 0, 8, 0), (0, 0, 4, 0)), ((0, 0, 4, 0), (-3, 0, 0, 0)), ((1, 1, 1, 3), (1, 3, 1, 9)), ((0, 0, 1, 1), (2, 2, 3, 3)), ((0, 0, 4, 0), (-1, 0, 5, 0)), ((0, 0, 0, 4), (0, 4, 4, 4))]
for a, b in segs: G.case('segment_intersection(%s)' % ', '.join(repr(float(v)) for v in a + b), 1e-9)
G.case('segment_intersection(0.0, 0.0, nan, 1.0, 0.0, 1.0, 1.0, 0.0)', expect=(NAN, NAN))
for p, s in [((0, 0), (1, 0, 3, 0)), ((2, 2), (1, 0, 3, 0)), ((5, 3), (1, 0, 3, 0)), ((2, 0), (1, 0, 3, 0)), ((0, 1), (0, 0, 4, 4)), ((3, 3.5), (0, 0, 4, 4)), ((-1, -1), (0, 0, 4, 4)), ((5, 7), (0, 0, 4, 4)), ((2, 3), (1, 1, 1, 1)), ((2.5, -1.5), (-2, 0, 6, 3))]:
    G.case('point_segment_distance(%s)' % ', '.join(repr(float(v)) for v in p + s), 1e-12)
G.case('point_segment_distance(nan, 0.0, 1.0, 0.0, 3.0, 0.0)', expect=NAN)

G.group('rotations')
for ang in [0.0, 30.0, 90.0, 180.0, -45.0, 360.0, 725.0, 1e-3]:
    G.case('rotation_matrix_2d(%r)' % ang, 1e-12)
    for p in [(1.0, 0.0), (2.0, -3.0)]:
        G.case('rotate_point(%r, %r, %r)' % (p + (ang,)), 1e-12); G.case('rotate_point(%r, %r, %r, 1.5, -2.0)' % (p + (ang,)), 1e-12)
G.case('rotate_point(nan, 0.0, 1.0)', expect=(NAN, NAN)); G.case('rotation_matrix_2d(nan)', expect=np.zeros((0, 0)))
axes = [[0, 0, 1], [1, 0, 0], [0, 1, 0], [1, 2, 3], [-2.0, 0.5, 1.0], [0.0, 0.0, 5.0]]
for ax in axes:
    for ang in [0.0, 30.0, 90.0, 179.0, -120.0, 270.0]:
        G.case('rotation_matrix_axis(%s, %r)' % (str([float(v) for v in ax]), ang), 1e-12)
for ax, ang in [([0.0, 0.0, 0.0], 30.0), ([1.0, 0.0], 30.0), ([1.0, nan, 0.0], 30.0), ([1.0, 0.0, 0.0], nan)]:
    G.case('rotation_matrix_axis(%s, %r)' % (str(ax), ang), expect=np.zeros((0, 0))); G.case('quat_from_axis_angle(%s, %r)' % (str(ax), ang), expect=[])
for ax in axes:
    for ang in [0.0, 30.0, 90.0, 179.0, -120.0]:
        G.case('quat_from_axis_angle(%s, %r)' % (str([float(v) for v in ax]), ang), 1e-12)
qs4 = [quat_from_axis_angle(a, g) for a, g in [([1, 2, 3], 40.0), ([0, 0, 1], 90.0), ([-1, 0.5, 0], -75.0), ([0, 1, 0], 150.0), ([1, 1, 1], 10.0), ([2, -1, 4], 170.0)]]
qs4.append([1.0, 0.0, 0.0, 0.0])
for i, a in enumerate(qs4):
    G.case('quat_to_matrix(%s)' % str(a), 1e-12)
    G.case('quat_to_matrix(%s)' % str([2.0 * v for v in a]), 1e-12)
    for v in [[1.0, 0.0, 0.0], [0.5, -2.0, 3.0]]: G.case('quat_rotate(%s, %s)' % (str(a), str(v)), 1e-12)
    for j in range(len(qs4)):
        if (i + j) % 3 == 0: G.case('quat_multiply(%s, %s)' % (str(a), str(qs4[j])), 1e-12)
    for j in range(i + 1, len(qs4)):
        for t in [0.0, 0.25, 0.5, 1.0]:
            G.case('quat_slerp(%s, %s, %r)' % (str(a), str(qs4[j]), t), 1e-9)
n_q = qs4[0]
G.case('quat_slerp(%s, %s, 0.3)' % (str(n_q), str([-v for v in qs4[1]])), 1e-9)         # opposite hemisphere: shortest arc
G.case('quat_slerp(%s, %s, 0.4)' % (str(n_q), str(n_q)), 1e-12)                           # identical rotations
G.case('quat_slerp(%s, %s, 0.4)' % (str(n_q), str([-v for v in n_q])), 1e-12)             # same rotation, opposite sign
G.case('quat_slerp(%s, %s, 0.5)' % (str(n_q), str([v * 3 for v in qs4[3]])), 1e-9)       # non-unit input is normalised
for e in ['quat_to_matrix([0.0, 0.0, 0.0, 0.0])', 'quat_to_matrix([1.0, 0.0, 0.0])', 'quat_to_matrix([1.0, nan, 0.0, 0.0])']: G.case(e, expect=np.zeros((0, 0)))
for e in ['quat_rotate([1.0, 0.0, 0.0, 0.0], [1.0, 2.0])', 'quat_rotate([0.0, 0.0, 0.0, 0.0], [1.0, 2.0, 3.0])', 'quat_multiply([1.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0])', 'quat_multiply([1.0, nan, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0])',
          'quat_slerp([0.0, 0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0], 0.5)', 'quat_slerp([1.0, 0.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0], nan)']: G.case(e, expect=[])
# rotation consistency: rotating with the matrix and with the quaternion agree (scipy reference for both)
G.case('quat_rotate(quat_from_axis_angle([0.0, 0.0, 1.0], 90.0), [1.0, 0.0, 0.0])', expect=[0.0, 1.0, 0.0], tol=1e-12)
G.case('quat_multiply([0.7071067811865476, 0.0, 0.0, 0.7071067811865476], [0.7071067811865476, 0.0, 0.0, 0.7071067811865476])', expect=[0.0, 0.0, 0.0, 1.0], tol=1e-12)
# angle between vectors
for a, b in [([1, 0], [0, 1]), ([1, 0], [1, 0]), ([1, 0], [-1, 0]), ([1, 1], [1, -1]), ([1, 2, 3], [4, 5, 6]), ([1, 0, 0], [0, 0, 1]), ([1, 0, 0], [1, 1e-9, 0]), ([1, 0, 0], [-1, 1e-9, 0]), ([2, -1, 0.5], [-3, 0.2, 1.1]),
             ([1, 2, 3, 4], [4, 3, 2, 5]), ([0, 0, 0], [1, 0, 0]), ([1, 2], [1, 2, 3]), ([1, nan], [1, 2]), ([3, 4], [3, 4])]:
    G.case('angle_between_vectors(%s, %s)' % (str([float(v) for v in a]), str([float(v) for v in b])), 1e-9)
G.case('angle_between_vectors([], [])', expect=NAN)

# ----------------------------------------------------------------------------- catalog entries
HDR = ('# Geometry: great-circle geodesy on a sphere, planar polygons / segments / convex hull, 2D-3D rotations and quaternions.\n'
       '# Expected example results come from shapely, scipy.spatial.transform and scikit-learn (see tests/math/geom_test.cpp). See docs/CATALOG.md.')
C = Catalog(NS, 'geom', 'geom', HDR)
GEO = ' Spherical earth, default radius 6371008.8 m (no ellipsoid model); degrees in, metres out.'
POLY = ' Polygons are implicitly closed (do not repeat the first vertex) and assumed simple; NaN input or mismatched lengths give NaN.'
QU = ' Quaternions are [w, x, y, z], Hamilton convention, active rotation.'
C.fn('haversine_distance', 'geometry/geo', '(lat1: float, lon1: float, lat2: float, lon2: float, radius: float = 6371008.8) -> float', 'Great-circle distance between two latitude / longitude points (degrees), in metres by default.', 'Haversine formula on a sphere.' + GEO + ' Pass radius = 1 for the central angle in radians, or 6378137 / 3389500 for other bodies. NaN for non-finite input or negative radius.',
     ['haversine', 'great circle', 'distance between coordinates', 'lat lon distance', 'geodesic'], 'haversine_distance(51.5074, -0.1278, 48.8566, 2.3522)', formula='d=2R\\arcsin\\sqrt{\\sin^2\\tfrac{\\Delta\\varphi}2+\\cos\\varphi_1\\cos\\varphi_2\\sin^2\\tfrac{\\Delta\\lambda}2}', see_also=['initial_bearing', 'destination_point', 'geo_midpoint'])
C.fn('initial_bearing', 'geometry/geo', '(lat1: float, lon1: float, lat2: float, lon2: float) -> float', 'Initial great-circle bearing in degrees clockwise from north (0 to 360) from point 1 to point 2.', 'Forward azimuth on a sphere; identical points give 0.' + GEO, ['bearing', 'azimuth', 'heading', 'compass direction'], 'initial_bearing(51.5074, -0.1278, 48.8566, 2.3522)', see_also=['haversine_distance', 'destination_point'])
C.fn('destination_point', 'geometry/geo', '(lat: float, lon: float, bearing_deg: float, distance: float, radius: float = 6371008.8) -> (lat: float, lon: float)', 'Point reached from (lat, lon) after travelling a distance on a great circle with an initial bearing.', 'Longitude is wrapped to [-180, 180).' + GEO + ' distance is in the unit of radius. NaN for non-finite input or radius <= 0.', ['destination point', 'travel along bearing', 'waypoint', 'great circle'], 'destination_point(51.5, -0.1, 90.0, 100000.0)', see_also=['haversine_distance', 'initial_bearing'])
C.fn('geo_midpoint', 'geometry/geo', '(lat1: float, lon1: float, lat2: float, lon2: float) -> (lat: float, lon: float)', 'Midpoint of the great-circle arc between two latitude / longitude points (degrees).', 'Undefined (arbitrary) for exactly antipodal points.' + GEO, ['geographic midpoint', 'halfway point', 'great circle midpoint'], 'geo_midpoint(51.5074, -0.1278, 48.8566, 2.3522)', see_also=['haversine_distance'])
C.fn('polygon_signed_area', 'geometry/polygon', '(xs: series, ys: series) -> float', 'Shoelace area of a polygon: positive for counter-clockwise, negative for clockwise vertex order.', '0 for fewer than 3 vertices.' + POLY, ['shoelace', 'signed area', 'polygon orientation', 'winding'], 'polygon_signed_area([0.0, 4.0, 4.0, 0.0], [0.0, 0.0, 3.0, 3.0])', formula='A=\\tfrac12\\sum_i(x_iy_{i+1}-x_{i+1}y_i)', see_also=['polygon_area'])
C.fn('polygon_area', 'geometry/polygon', '(xs: series, ys: series) -> float', 'Area of a simple polygon given by its vertex coordinates (shoelace formula).', '0 for fewer than 3 vertices.' + POLY, ['polygon area', 'shoelace', 'area of shape'], 'polygon_area([0.0, 4.0, 4.0, 0.0], [0.0, 0.0, 3.0, 3.0])', see_also=['polygon_signed_area', 'polygon_perimeter'])
C.fn('polygon_perimeter', 'geometry/polygon', '(xs: series, ys: series) -> float', 'Length of the closed boundary of a polygon (the last vertex joins the first).', 'Fewer than 2 vertices give 0; two vertices give twice the distance.' + POLY, ['perimeter', 'polygon boundary length', 'shape outline length'], 'polygon_perimeter([0.0, 4.0, 4.0, 0.0], [0.0, 0.0, 3.0, 3.0])', see_also=['polyline_length', 'polygon_area'])
C.fn('polyline_length', 'geometry/polygon', '(xs: series, ys: series) -> float', 'Length of the open polyline through the points (no closing segment).', 'Fewer than 2 points give 0. NaN input or mismatched lengths give NaN.', ['polyline length', 'path length', 'curve length'], 'polyline_length([0.0, 3.0, 3.0], [0.0, 0.0, 4.0])', see_also=['polygon_perimeter'])
C.fn('polygon_centroid', 'geometry/polygon', '(xs: series, ys: series) -> (x: float, y: float)', 'Area centroid (x, y) of a simple polygon of either orientation.', 'NaN for fewer than 3 vertices or zero area (the vertex mean would not be the centroid of the shape).' + POLY, ['centroid', 'center of mass', 'polygon center'], 'polygon_centroid([0.0, 6.0, 6.0, 0.0], [0.0, 0.0, 2.0, 2.0])', see_also=['polygon_area', 'bounding_box'])
C.fn('point_in_polygon', 'geometry/polygon', '(px: float, py: float, xs: series, ys: series) -> bool', 'True when the point lies inside or on the boundary of the simple polygon (either orientation).', 'Ray casting with an exact boundary test. False for fewer than 3 vertices, NaN input or mismatched lengths.' + POLY, ['point in polygon', 'inside test', 'contains point', 'hit test'], 'point_in_polygon(2.0, 2.0, [0.0, 4.0, 4.0, 0.0], [0.0, 0.0, 4.0, 4.0])', see_also=['polygon_area', 'point_segment_distance'])
C.fn('is_convex_polygon', 'geometry/polygon', '(xs: series, ys: series) -> bool', 'True when a simple polygon is convex (all turns go the same way; collinear vertices allowed).', 'False for fewer than 3 vertices or zero area. Self-intersecting polygons are not detected.' + POLY, ['convex polygon', 'convexity test', 'is convex'], 'is_convex_polygon([0.0, 4.0, 4.0, 2.0, 0.0], [0.0, 0.0, 4.0, 1.0, 4.0])', see_also=['convex_hull'])
C.fn('convex_hull', 'geometry/polygon', '(xs: series, ys: series) -> (hull_x: series, hull_y: series)', 'Convex hull of a point set: counter-clockwise vertices from the lowest-leftmost point.', 'Monotone chain; collinear boundary points are removed. Duplicates are ignored; one distinct point gives that point and collinear points give the two extreme points. Empty, NaN or mismatched input gives empty results.', ['convex hull', 'monotone chain', 'outline of points', 'enclosing polygon'], 'convex_hull([0.0, 4.0, 4.0, 0.0, 2.0], [0.0, 0.0, 4.0, 4.0, 2.0])', see_also=['is_convex_polygon', 'polygon_area', 'bounding_box'])
C.fn('bounding_box', 'geometry/polygon', '(xs: series, ys: series) -> (xmin: float, ymin: float, xmax: float, ymax: float)', 'Axis-aligned bounding box (xmin, ymin, xmax, ymax) of a point set.', 'NaN for empty input, NaN coordinates or mismatched lengths.', ['bounding box', 'extent', 'min max coordinates', 'mbr'], 'bounding_box([3.0, -1.0, 2.0], [4.0, 9.0, -9.0])', see_also=['convex_hull'])
C.fn('triangle_area', 'geometry/polygon', '(x1: float, y1: float, x2: float, y2: float, x3: float, y3: float) -> float', 'Area of the triangle with the three vertices.', 'Half the absolute cross product; 0 for collinear points.', ['triangle area', 'area of triangle', 'cross product area'], 'triangle_area(0.0, 0.0, 4.0, 0.0, 0.0, 3.0)', see_also=['polygon_area'])
C.fn('segment_intersection', 'geometry/segment', '(ax1: float, ay1: float, ax2: float, ay2: float, bx1: float, by1: float, bx2: float, by2: float) -> (x: float, y: float)', 'Intersection point (x, y) of segment A and segment B, endpoints included.', 'NaN when there is no single common point: disjoint, parallel, overlapping collinear or zero-length segments. Collinear segments touching at one endpoint return it.', ['segment intersection', 'line crossing', 'intersect segments'], 'segment_intersection(0.0, 0.0, 4.0, 4.0, 0.0, 4.0, 4.0, 0.0)', see_also=['point_segment_distance'])
C.fn('point_segment_distance', 'geometry/segment', '(px: float, py: float, x1: float, y1: float, x2: float, y2: float) -> float', 'Shortest distance from a point to a segment (endpoints included).', 'A zero-length segment gives the distance to its point.', ['point to line distance', 'distance to segment', 'nearest point on segment'], 'point_segment_distance(2.0, 2.0, 1.0, 0.0, 3.0, 0.0)', see_also=['segment_intersection'])
C.fn('rotate_point', 'geometry/rotation', '(x: float, y: float, angle_deg: float, cx: float = 0.0, cy: float = 0.0) -> (x: float, y: float)', 'Rotate a point counter-clockwise by an angle in degrees around (cx, cy).', 'Default centre is the origin.', ['rotate point', '2d rotation', 'rotate around center'], 'rotate_point(1.0, 0.0, 90.0)', see_also=['rotation_matrix_2d'])
C.fn('rotation_matrix_2d', 'geometry/rotation', '(angle_deg: float) -> matrix', '2 x 2 counter-clockwise rotation matrix for an angle in degrees.', '[[cos a, -sin a], [sin a, cos a]]; empty for a non-finite angle.', ['rotation matrix', '2d rotation matrix', 'rotate coordinates'], 'rotation_matrix_2d(30.0)', formula='\\begin{pmatrix}\\cos a&-\\sin a\\\\\\sin a&\\cos a\\end{pmatrix}', see_also=['rotate_point', 'rotation_matrix_axis'])
C.fn('rotation_matrix_axis', 'geometry/rotation', '(axis: series, angle_deg: float) -> matrix', '3 x 3 rotation matrix for a rotation of angle_deg about an axis (right-hand rule).', 'Rodrigues formula. The axis (3 numbers) is normalised; a zero or malformed axis gives an empty matrix.', ['rotation matrix', 'axis angle', 'rodrigues', '3d rotation'], 'rotation_matrix_axis([0.0, 0.0, 1.0], 90.0)', see_also=['quat_from_axis_angle', 'quat_to_matrix'])
C.fn('quat_from_axis_angle', 'geometry/quaternion', '(axis: series, angle_deg: float) -> series', 'Unit quaternion [w, x, y, z] for a rotation of angle_deg about an axis.', 'The axis is normalised; a zero or malformed axis gives an empty result.' + QU, ['quaternion', 'axis angle to quaternion', 'rotation quaternion'], 'quat_from_axis_angle([0.0, 0.0, 1.0], 90.0)', see_also=['quat_multiply', 'quat_rotate', 'quat_to_matrix'])
C.fn('quat_multiply', 'geometry/quaternion', '(a: series, b: series) -> series', 'Hamilton product a * b of two quaternions: the rotation b followed by the rotation a.', 'Inputs are used as given (not normalised).' + QU, ['quaternion product', 'compose rotations', 'hamilton product'], 'quat_multiply([0.7071067811865476, 0.0, 0.0, 0.7071067811865476], [0.7071067811865476, 0.0, 0.0, 0.7071067811865476])', see_also=['quat_from_axis_angle', 'quat_slerp'])
C.fn('quat_rotate', 'geometry/quaternion', '(q: series, v: series) -> series', 'Rotate the 3-vector v by the quaternion q.', 'q is normalised first; a zero or malformed quaternion or a vector that is not 3 long gives an empty result.' + QU, ['rotate vector', 'quaternion rotation', 'apply rotation'], 'quat_rotate(quat_from_axis_angle([0.0, 0.0, 1.0], 90.0), [1.0, 0.0, 0.0])', see_also=['quat_to_matrix'])
C.fn('quat_to_matrix', 'geometry/quaternion', '(q: series) -> matrix', '3 x 3 rotation matrix of a quaternion (normalised first).', 'Empty for a zero or malformed quaternion.' + QU, ['quaternion to matrix', 'rotation matrix', 'quaternion'], 'quat_to_matrix([0.7071067811865476, 0.0, 0.0, 0.7071067811865476])', see_also=['rotation_matrix_axis', 'quat_rotate'])
C.fn('quat_slerp', 'geometry/quaternion', '(a: series, b: series, t: float) -> series', 'Spherical linear interpolation between rotations a (t = 0) and b (t = 1) along the shortest arc.', 'Both quaternions are normalised; t outside 0..1 extrapolates. The result is a unit quaternion with w >= 0 (canonical sign).' + QU, ['slerp', 'interpolate rotations', 'quaternion interpolation'], 'quat_slerp([1.0, 0.0, 0.0, 0.0], [0.7071067811865476, 0.0, 0.0, 0.7071067811865476], 0.5)', see_also=['quat_multiply'])
C.fn('angle_between_vectors', 'geometry/vector', '(a: series, b: series) -> float', 'Angle in degrees (0 to 180) between two vectors of any equal length.', 'Accurate for nearly parallel and anti-parallel vectors. NaN for zero vectors, empty input or mismatched lengths.', ['angle between vectors', 'vector angle', 'cosine angle'], 'angle_between_vectors([1.0, 2.0, 3.0], [4.0, 5.0, 6.0])', formula='\\theta=\\operatorname{atan2}(|a\\times b|,\\,a\\cdot b)', see_also=['dot_product', 'cross_product'])

if __name__ == '__main__':
    for e in C.entries:
        if len(e['summary']) > 100: print('LONG', e['name'], len(e['summary']))
    here = os.path.dirname(os.path.abspath(__file__))
    root = r'C:\Users\b0owl\Projects\Scrub'
    G.group('catalog_examples')
    toml = C.toml()
    for e in C.entries:
        if e['example']: G.case(e['example'], 1e-9)
    ref_src = open(os.path.join(here, 'tg.py'), encoding='utf-8').read() + '\n# ---- gen_geom.py ----\n' + open(os.path.abspath(__file__), encoding='utf-8').read()
    hdr = ('// Tests for geom.hpp: haversine / bearing / destination, polygon area-centroid-containment, convex hull, segments, 2D-3D rotations, quaternions, slerp.\n'
           '// Expected values come from shapely / scipy.spatial.transform / scikit-learn / numpy (reference source at the end of this file); none from this C++.')
    cpp = G.emit_cpp(hdr, ['<scrub/math/geom.hpp>'], ['using namespace scrub::math::geom;'], ref_src)
    open(os.path.join(root, 'tests', 'math', 'geom_test.cpp'), 'w', encoding='utf-8', newline='\n').write(cpp)
    open(os.path.join(root, 'stdlib', 'math', 'geom.toml'), 'w', encoding='utf-8', newline='\n').write(toml)
    print('cases', G.ncases, 'entries', len(C.entries))

#endif
