// Tests for units.hpp: table-driven conversion over every unit pair neighbourhood, temperature offsets, fuel economy, aliases, quantity parsing, byte formatting, formulas.
// Expected values come from scipy.constants / exact Fraction arithmetic / numpy (reference source at the end of this file); none from this C++.
#include <scrub/math/units.hpp>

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
#define CV(a, ...) chk_v(__LINE__, #a, (a), __VA_ARGS__)
#define CM(a, r, c, ...) chk_m(__LINE__, #a, (a), (r), (c), __VA_ARGS__)
#define CI(a, e) chk_i(__LINE__, #a, (a), (e))
#define CB(a, e) chk_b(__LINE__, #a, (a), (e))
#define CS(a, e) chk_s(__LINE__, #a, (a), (e))
#define CT(a, ...) chk_t(__LINE__, #a, (a), __VA_ARGS__)
using namespace scrub::math::units;

namespace {
}  // namespace

TEST(convert_all_dimensions) {
  CD(convert(1.0, "m", "km"), 0.001, 1e-12);
  CD(convert(1.0, "m", "m"), 1.0, 1e-12);
  CD(convert(0.37, "m", "km"), 0.00037, 1e-12);
  CD(convert(0.37, "m", "m"), 0.37, 1e-12);
  CD(convert(1234.5, "m", "km"), 1.2345, 1e-12);
  CD(convert(1234.5, "m", "m"), 1234.5, 1e-12);
  CD(convert(-2.5, "m", "m"), -2.5, 1e-12);
  CD(convert(0.0, "m", "km"), 0.0, 1e-12);
  CD(convert(1.0, "km", "cm"), 100000.0, 1e-12);
  CD(convert(1.0, "m", "km"), 0.001, 1e-12);
  CD(convert(0.37, "km", "cm"), 37000.0, 1e-12);
  CD(convert(0.37, "m", "km"), 0.00037, 1e-12);
  CD(convert(1234.5, "km", "cm"), 123450000.0, 1e-12);
  CD(convert(1234.5, "m", "km"), 1.2345, 1e-12);
  CD(convert(-2.5, "km", "m"), -2500.0, 1e-12);
  CD(convert(0.0, "km", "cm"), 0.0, 1e-12);
  CD(convert(1.0, "cm", "mm"), 10.0, 1e-12);
  CD(convert(1.0, "m", "cm"), 100.0, 1e-12);
  CD(convert(0.37, "cm", "mm"), 3.7, 1e-12);
  CD(convert(0.37, "m", "cm"), 37.0, 1e-12);
  CD(convert(1234.5, "cm", "mm"), 12345.0, 1e-12);
  CD(convert(1234.5, "m", "cm"), 123450.0, 1e-12);
  CD(convert(-2.5, "cm", "m"), -0.025, 1e-12);
  CD(convert(0.0, "cm", "mm"), 0.0, 1e-12);
  CD(convert(1.0, "mm", "um"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "m", "mm"), 1000.0, 1e-12);
  CD(convert(0.37, "mm", "um"), 370.0, 1e-12);
  CD(convert(0.37, "m", "mm"), 370.0, 1e-12);
  CD(convert(1234.5, "mm", "um"), 1234500.0, 1e-12);
  CD(convert(1234.5, "m", "mm"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mm", "m"), -0.0025, 1e-12);
  CD(convert(0.0, "mm", "um"), 0.0, 1e-12);
  CD(convert(1.0, "um", "nm"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "m", "um"), 1000000.0, 1e-12);
  CD(convert(0.37, "um", "nm"), 370.0, 1e-12);
  CD(convert(0.37, "m", "um"), 370000.0, 1e-12);
  CD(convert(1234.5, "um", "nm"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "m", "um"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "um", "m"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "um", "nm"), 0.0, 1e-12);
  CD(convert(1.0, "nm", "pm"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "m", "nm"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "nm", "pm"), 370.0, 1e-12);
  CD(convert(0.37, "m", "nm"), 370000000.0, 1e-12);
  CD(convert(1234.5, "nm", "pm"), 1234500.0, 1e-12);
  CD(convert(1234.5, "m", "nm"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "nm", "m"), -2.5e-09, 1e-12);
  CD(convert(0.0, "nm", "pm"), 0.0, 1e-12);
  CD(convert(1.0, "pm", "in"), 3.937007874015748e-11, 1e-12);
  CD(convert(1.0, "m", "pm"), 1000000000000.0, 1e-12);
  CD(convert(0.37, "pm", "in"), 1.456692913385827e-11, 1e-12);
  CD(convert(0.37, "m", "pm"), 370000000000.0, 1e-12);
  CD(convert(1234.5, "pm", "in"), 4.860236220472441e-08, 1e-12);
  CD(convert(1234.5, "m", "pm"), 1234500000000000.0, 1e-12);
  CD(convert(-2.5, "pm", "m"), -2.5e-12, 1e-12);
  CD(convert(0.0, "pm", "in"), 0.0, 1e-12);
  CD(convert(1.0, "in", "ft"), 0.08333333333333334, 1e-12);
  CD(convert(1.0, "m", "in"), 39.37007874015748, 1e-12);
  CD(convert(0.37, "in", "ft"), 0.030833333333333338, 1e-12);
  CD(convert(0.37, "m", "in"), 14.566929133858268, 1e-12);
  CD(convert(1234.5, "in", "ft"), 102.875, 1e-12);
  CD(convert(1234.5, "m", "in"), 48602.36220472441, 1e-12);
  CD(convert(-2.5, "in", "m"), -0.0635, 1e-12);
  CD(convert(0.0, "in", "ft"), 0.0, 1e-12);
  CD(convert(1.0, "ft", "yd"), 0.3333333333333333, 1e-12);
  CD(convert(1.0, "m", "ft"), 3.280839895013124, 1e-12);
  CD(convert(0.37, "ft", "yd"), 0.12333333333333334, 1e-12);
  CD(convert(0.37, "m", "ft"), 1.2139107611548559, 1e-12);
  CD(convert(1234.5, "ft", "yd"), 411.5, 1e-12);
  CD(convert(1234.5, "m", "ft"), 4050.1968503937014, 1e-12);
  CD(convert(-2.5, "ft", "m"), -0.7619999999999999, 1e-12);
  CD(convert(0.0, "ft", "yd"), 0.0, 1e-12);
  CD(convert(1.0, "yd", "mi"), 0.0005681818181818182, 1e-12);
  CD(convert(1.0, "m", "yd"), 1.093613298337708, 1e-12);
  CD(convert(0.37, "yd", "mi"), 0.00021022727272727274, 1e-12);
  CD(convert(0.37, "m", "yd"), 0.4046369203849519, 1e-12);
  CD(convert(1234.5, "yd", "mi"), 0.7014204545454545, 1e-12);
  CD(convert(1234.5, "m", "yd"), 1350.0656167979005, 1e-12);
  CD(convert(-2.5, "yd", "m"), -2.2859999999999996, 1e-12);
  CD(convert(0.0, "yd", "mi"), 0.0, 1e-12);
  CD(convert(1.0, "mi", "nmi"), 0.8689762419006478, 1e-12);
  CD(convert(1.0, "m", "mi"), 0.000621371192237334, 1e-12);
  CD(convert(0.37, "mi", "nmi"), 0.3215212095032397, 1e-12);
  CD(convert(0.37, "m", "mi"), 0.00022990734112781358, 1e-12);
  CD(convert(1234.5, "mi", "nmi"), 1072.75117062635, 1e-12);
  CD(convert(1234.5, "m", "mi"), 0.7670827368169889, 1e-12);
  CD(convert(-2.5, "mi", "m"), -4023.3599999999997, 1e-12);
  CD(convert(0.0, "mi", "nmi"), 0.0, 1e-12);
  CD(convert(1.0, "nmi", "angstrom"), 18520000000000.0, 1e-12);
  CD(convert(1.0, "m", "nmi"), 0.0005399568034557236, 1e-12);
  CD(convert(0.37, "nmi", "angstrom"), 6852400000000.0, 1e-12);
  CD(convert(0.37, "m", "nmi"), 0.00019978401727861772, 1e-12);
  CD(convert(1234.5, "nmi", "angstrom"), 2.286294e+16, 1e-12);
  CD(convert(1234.5, "m", "nmi"), 0.6665766738660908, 1e-12);
  CD(convert(-2.5, "nmi", "m"), -4630.0, 1e-12);
  CD(convert(0.0, "nmi", "angstrom"), 0.0, 1e-12);
  CD(convert(1.0, "angstrom", "mil"), 3.937007874015748e-06, 1e-12);
  CD(convert(1.0, "m", "angstrom"), 10000000000.0, 1e-12);
  CD(convert(0.37, "angstrom", "mil"), 1.4566929133858269e-06, 1e-12);
  CD(convert(0.37, "m", "angstrom"), 3700000000.0, 1e-12);
  CD(convert(1234.5, "angstrom", "mil"), 0.004860236220472442, 1e-12);
  CD(convert(1234.5, "m", "angstrom"), 12345000000000.0, 1e-12);
  CD(convert(-2.5, "angstrom", "m"), -2.5e-10, 1e-12);
  CD(convert(0.0, "angstrom", "mil"), 0.0, 1e-12);
  CD(convert(1.0, "mil", "fathom"), 1.3888888888888888e-05, 1e-12);
  CD(convert(1.0, "m", "mil"), 39370.078740157485, 1e-12);
  CD(convert(0.37, "mil", "fathom"), 5.138888888888889e-06, 1e-12);
  CD(convert(0.37, "m", "mil"), 14566.92913385827, 1e-12);
  CD(convert(1234.5, "mil", "fathom"), 0.017145833333333332, 1e-12);
  CD(convert(1234.5, "m", "mil"), 48602362.204724416, 1e-12);
  CD(convert(-2.5, "mil", "m"), -6.35e-05, 1e-12);
  CD(convert(0.0, "mil", "fathom"), 0.0, 1e-12);
  CD(convert(1.0, "fathom", "furlong"), 0.00909090909090909, 1e-12);
  CD(convert(1.0, "m", "fathom"), 0.5468066491688539, 1e-12);
  CD(convert(0.37, "fathom", "furlong"), 0.003363636363636364, 1e-12);
  CD(convert(0.37, "m", "fathom"), 0.20231846019247593, 1e-12);
  CD(convert(1234.5, "fathom", "furlong"), 11.222727272727273, 1e-12);
  CD(convert(1234.5, "m", "fathom"), 675.0328083989501, 1e-12);
  CD(convert(-2.5, "fathom", "m"), -4.572, 1e-12);
  CD(convert(0.0, "fathom", "furlong"), 0.0, 1e-12);
  CD(convert(1.0, "furlong", "au"), 1.3447250222124988e-09, 1e-12);
  CD(convert(1.0, "m", "furlong"), 0.004970969537898671, 1e-12);
  CD(convert(0.37, "furlong", "au"), 4.975482582186245e-10, 1e-12);
  CD(convert(0.37, "m", "furlong"), 0.0018392587290225085, 1e-12);
  CD(convert(1234.5, "furlong", "au"), 1.6600630399213297e-06, 1e-12);
  CD(convert(1234.5, "m", "furlong"), 6.13666189453591, 1e-12);
  CD(convert(-2.5, "furlong", "m"), -502.92, 1e-12);
  CD(convert(0.0, "furlong", "au"), 0.0, 1e-12);
  CD(convert(1.0, "au", "ly"), 1.581250740982066e-05, 1e-12);
  CD(convert(1.0, "m", "au"), 6.684587122268445e-12, 1e-12);
  CD(convert(0.37, "au", "ly"), 5.850627741633643e-06, 1e-12);
  CD(convert(0.37, "m", "au"), 2.4732972352393247e-12, 1e-12);
  CD(convert(1234.5, "au", "ly"), 0.019520540397423604, 1e-12);
  CD(convert(1234.5, "m", "au"), 8.252122802440396e-09, 1e-12);
  CD(convert(-2.5, "au", "m"), -373994676750.0, 1e-12);
  CD(convert(0.0, "au", "ly"), 0.0, 1e-12);
  CD(convert(1.0, "ly", "pc"), 0.30660139378555057, 1e-12);
  CD(convert(1.0, "m", "ly"), 1.0570008340246154e-16, 1e-12);
  CD(convert(0.37, "ly", "pc"), 0.11344251570065371, 1e-12);
  CD(convert(0.37, "m", "ly"), 3.910903085891077e-17, 1e-12);
  CD(convert(1234.5, "ly", "pc"), 378.4994206282622, 1e-12);
  CD(convert(1234.5, "m", "ly"), 1.3048675296033878e-13, 1e-12);
  CD(convert(-2.5, "ly", "m"), -2.3651826181452e+16, 1e-12);
  CD(convert(0.0, "ly", "pc"), 0.0, 1e-12);
  CD(convert(1.0, "pc", "m"), 3.085677581491367e+16, 1e-12);
  CD(convert(1.0, "m", "pc"), 3.240779289444365e-17, 1e-12);
  CD(convert(0.37, "pc", "m"), 1.1417007051518058e+16, 1e-12);
  CD(convert(0.37, "m", "pc"), 1.199088337094415e-17, 1e-12);
  CD(convert(1234.5, "pc", "m"), 3.809268974351093e+19, 1e-12);
  CD(convert(1234.5, "m", "pc"), 4.000742032819069e-14, 1e-12);
  CD(convert(-2.5, "pc", "m"), -7.714193953728418e+16, 1e-12);
  CD(convert(0.0, "pc", "m"), 0.0, 1e-12);
  CD(convert(1.0, "m2", "km2"), 1e-06, 1e-12);
  CD(convert(1.0, "m2", "m2"), 1.0, 1e-12);
  CD(convert(0.37, "m2", "km2"), 3.7e-07, 1e-12);
  CD(convert(0.37, "m2", "m2"), 0.37, 1e-12);
  CD(convert(1234.5, "m2", "km2"), 0.0012345, 1e-12);
  CD(convert(1234.5, "m2", "m2"), 1234.5, 1e-12);
  CD(convert(-2.5, "m2", "m2"), -2.5, 1e-12);
  CD(convert(0.0, "m2", "km2"), 0.0, 1e-12);
  CD(convert(1.0, "km2", "cm2"), 10000000000.0, 1e-12);
  CD(convert(1.0, "m2", "km2"), 1e-06, 1e-12);
  CD(convert(0.37, "km2", "cm2"), 3700000000.0, 1e-12);
  CD(convert(0.37, "m2", "km2"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "km2", "cm2"), 12345000000000.0, 1e-12);
  CD(convert(1234.5, "m2", "km2"), 0.0012345, 1e-12);
  CD(convert(-2.5, "km2", "m2"), -2500000.0, 1e-12);
  CD(convert(0.0, "km2", "cm2"), 0.0, 1e-12);
  CD(convert(1.0, "cm2", "mm2"), 100.00000000000001, 1e-12);
  CD(convert(1.0, "m2", "cm2"), 10000.0, 1e-12);
  CD(convert(0.37, "cm2", "mm2"), 37.0, 1e-12);
  CD(convert(0.37, "m2", "cm2"), 3700.0, 1e-12);
  CD(convert(1234.5, "cm2", "mm2"), 123450.00000000001, 1e-12);
  CD(convert(1234.5, "m2", "cm2"), 12345000.0, 1e-12);
  CD(convert(-2.5, "cm2", "m2"), -0.00025, 1e-12);
  CD(convert(0.0, "cm2", "mm2"), 0.0, 1e-12);
  CD(convert(1.0, "mm2", "ha"), 9.999999999999999e-11, 1e-12);
  CD(convert(1.0, "m2", "mm2"), 1000000.0, 1e-12);
  CD(convert(0.37, "mm2", "ha"), 3.7e-11, 1e-12);
  CD(convert(0.37, "m2", "mm2"), 370000.0, 1e-12);
  CD(convert(1234.5, "mm2", "ha"), 1.2344999999999998e-07, 1e-12);
  CD(convert(1234.5, "m2", "mm2"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "mm2", "m2"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "mm2", "ha"), 0.0, 1e-12);
  CD(convert(1.0, "ha", "acre"), 2.471053814671654, 1e-12);
  CD(convert(1.0, "m2", "ha"), 0.0001, 1e-12);
  CD(convert(0.37, "ha", "acre"), 0.9142899114285119, 1e-12);
  CD(convert(0.37, "m2", "ha"), 3.7e-05, 1e-12);
  CD(convert(1234.5, "ha", "acre"), 3050.515934212157, 1e-12);
  CD(convert(1234.5, "m2", "ha"), 0.12345, 1e-12);
  CD(convert(-2.5, "ha", "m2"), -25000.0, 1e-12);
  CD(convert(0.0, "ha", "acre"), 0.0, 1e-12);
  CD(convert(1.0, "acre", "in2"), 6272639.999999999, 1e-12);
  CD(convert(1.0, "m2", "acre"), 0.0002471053814671654, 1e-12);
  CD(convert(0.37, "acre", "in2"), 2320876.8, 1e-12);
  CD(convert(0.37, "m2", "acre"), 9.142899114285119e-05, 1e-12);
  CD(convert(1234.5, "acre", "in2"), 7743574079.999999, 1e-12);
  CD(convert(1234.5, "m2", "acre"), 0.3050515934212157, 1e-12);
  CD(convert(-2.5, "acre", "m2"), -10117.141055999999, 1e-12);
  CD(convert(0.0, "acre", "in2"), 0.0, 1e-12);
  CD(convert(1.0, "in2", "ft2"), 0.006944444444444444, 1e-12);
  CD(convert(1.0, "m2", "in2"), 1550.0031000062002, 1e-12);
  CD(convert(0.37, "in2", "ft2"), 0.002569444444444444, 1e-12);
  CD(convert(0.37, "m2", "in2"), 573.501147002294, 1e-12);
  CD(convert(1234.5, "in2", "ft2"), 8.572916666666666, 1e-12);
  CD(convert(1234.5, "m2", "in2"), 1913478.826957654, 1e-12);
  CD(convert(-2.5, "in2", "m2"), -0.0016129, 1e-12);
  CD(convert(0.0, "in2", "ft2"), 0.0, 1e-12);
  CD(convert(1.0, "ft2", "yd2"), 0.11111111111111112, 1e-12);
  CD(convert(1.0, "m2", "ft2"), 10.763910416709722, 1e-12);
  CD(convert(0.37, "ft2", "yd2"), 0.04111111111111111, 1e-12);
  CD(convert(0.37, "m2", "ft2"), 3.982646854182597, 1e-12);
  CD(convert(1234.5, "ft2", "yd2"), 137.16666666666669, 1e-12);
  CD(convert(1234.5, "m2", "ft2"), 13288.04740942815, 1e-12);
  CD(convert(-2.5, "ft2", "m2"), -0.2322576, 1e-12);
  CD(convert(0.0, "ft2", "yd2"), 0.0, 1e-12);
  CD(convert(1.0, "yd2", "mi2"), 3.2283057851239667e-07, 1e-12);
  CD(convert(1.0, "m2", "yd2"), 1.1959900463010802, 1e-12);
  CD(convert(0.37, "yd2", "mi2"), 1.1944731404958676e-07, 1e-12);
  CD(convert(0.37, "m2", "yd2"), 0.4425163171313997, 1e-12);
  CD(convert(1234.5, "yd2", "mi2"), 0.00039853434917355365, 1e-12);
  CD(convert(1234.5, "m2", "yd2"), 1476.4497121586835, 1e-12);
  CD(convert(-2.5, "yd2", "m2"), -2.0903184, 1e-12);
  CD(convert(0.0, "yd2", "mi2"), 0.0, 1e-12);
  CD(convert(1.0, "mi2", "m2"), 2589988.110336, 1e-12);
  CD(convert(1.0, "m2", "mi2"), 3.861021585424458e-07, 1e-12);
  CD(convert(0.37, "mi2", "m2"), 958295.60082432, 1e-12);
  CD(convert(0.37, "m2", "mi2"), 1.4285779866070495e-07, 1e-12);
  CD(convert(1234.5, "mi2", "m2"), 3197340322.209792, 1e-12);
  CD(convert(1234.5, "m2", "mi2"), 0.0004766431147206494, 1e-12);
  CD(convert(-2.5, "mi2", "m2"), -6474970.27584, 1e-12);
  CD(convert(0.0, "mi2", "m2"), 0.0, 1e-12);
  CD(convert(1.0, "m3", "l"), 1000.0, 1e-12);
  CD(convert(1.0, "m3", "m3"), 1.0, 1e-12);
  CD(convert(0.37, "m3", "l"), 370.0, 1e-12);
  CD(convert(0.37, "m3", "m3"), 0.37, 1e-12);
  CD(convert(1234.5, "m3", "l"), 1234500.0, 1e-12);
  CD(convert(1234.5, "m3", "m3"), 1234.5, 1e-12);
  CD(convert(-2.5, "m3", "m3"), -2.5, 1e-12);
  CD(convert(0.0, "m3", "l"), 0.0, 1e-12);
  CD(convert(1.0, "l", "ml"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "m3", "l"), 1000.0, 1e-12);
  CD(convert(0.37, "l", "ml"), 370.0, 1e-12);
  CD(convert(0.37, "m3", "l"), 370.0, 1e-12);
  CD(convert(1234.5, "l", "ml"), 1234500.0, 1e-12);
  CD(convert(1234.5, "m3", "l"), 1234500.0, 1e-12);
  CD(convert(-2.5, "l", "m3"), -0.0025, 1e-12);
  CD(convert(0.0, "l", "ml"), 0.0, 1e-12);
  CD(convert(1.0, "ml", "cl"), 0.09999999999999999, 1e-12);
  CD(convert(1.0, "m3", "ml"), 1000000.0, 1e-12);
  CD(convert(0.37, "ml", "cl"), 0.037, 1e-12);
  CD(convert(0.37, "m3", "ml"), 370000.0, 1e-12);
  CD(convert(1234.5, "ml", "cl"), 123.44999999999999, 1e-12);
  CD(convert(1234.5, "m3", "ml"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "ml", "m3"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "ml", "cl"), 0.0, 1e-12);
  CD(convert(1.0, "cl", "dl"), 0.1, 1e-12);
  CD(convert(1.0, "m3", "cl"), 99999.99999999999, 1e-12);
  CD(convert(0.37, "cl", "dl"), 0.037, 1e-12);
  CD(convert(0.37, "m3", "cl"), 37000.0, 1e-12);
  CD(convert(1234.5, "cl", "dl"), 123.45000000000002, 1e-12);
  CD(convert(1234.5, "m3", "cl"), 123449999.99999999, 1e-12);
  CD(convert(-2.5, "cl", "m3"), -2.5e-05, 1e-12);
  CD(convert(0.0, "cl", "dl"), 0.0, 1e-12);
  CD(convert(1.0, "dl", "cm3"), 100.00000000000001, 1e-12);
  CD(convert(1.0, "m3", "dl"), 10000.0, 1e-12);
  CD(convert(0.37, "dl", "cm3"), 37.0, 1e-12);
  CD(convert(0.37, "m3", "dl"), 3700.0, 1e-12);
  CD(convert(1234.5, "dl", "cm3"), 123450.00000000001, 1e-12);
  CD(convert(1234.5, "m3", "dl"), 12345000.0, 1e-12);
  CD(convert(-2.5, "dl", "m3"), -0.00025, 1e-12);
  CD(convert(0.0, "dl", "cm3"), 0.0, 1e-12);
  CD(convert(1.0, "cm3", "mm3"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "m3", "cm3"), 1000000.0, 1e-12);
  CD(convert(0.37, "cm3", "mm3"), 370.0, 1e-12);
  CD(convert(0.37, "m3", "cm3"), 370000.0, 1e-12);
  CD(convert(1234.5, "cm3", "mm3"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "m3", "cm3"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "cm3", "m3"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "cm3", "mm3"), 0.0, 1e-12);
  CD(convert(1.0, "mm3", "km3"), 1e-18, 1e-12);
  CD(convert(1.0, "m3", "mm3"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "mm3", "km3"), 3.7e-19, 1e-12);
  CD(convert(0.37, "m3", "mm3"), 370000000.0, 1e-12);
  CD(convert(1234.5, "mm3", "km3"), 1.2345e-15, 1e-12);
  CD(convert(1234.5, "m3", "mm3"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "mm3", "m3"), -2.5e-09, 1e-12);
  CD(convert(0.0, "mm3", "km3"), 0.0, 1e-12);
  CD(convert(1.0, "km3", "gal"), 264172052358.14844, 1e-12);
  CD(convert(1.0, "m3", "km3"), 1e-09, 1e-12);
  CD(convert(0.37, "km3", "gal"), 97743659372.51492, 1e-12);
  CD(convert(0.37, "m3", "km3"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "km3", "gal"), 326120398636134.25, 1e-12);
  CD(convert(1234.5, "m3", "km3"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "km3", "m3"), -2500000000.0, 1e-12);
  CD(convert(0.0, "km3", "gal"), 0.0, 1e-12);
  CD(convert(1.0, "gal", "qt"), 3.9999999999999996, 1e-12);
  CD(convert(1.0, "m3", "gal"), 264.17205235814845, 1e-12);
  CD(convert(0.37, "gal", "qt"), 1.4799999999999998, 1e-12);
  CD(convert(0.37, "m3", "gal"), 97.74365937251493, 1e-12);
  CD(convert(1234.5, "gal", "qt"), 4938.0, 1e-12);
  CD(convert(1234.5, "m3", "gal"), 326120.3986361342, 1e-12);
  CD(convert(-2.5, "gal", "m3"), -0.00946352946, 1e-12);
  CD(convert(0.0, "gal", "qt"), 0.0, 1e-12);
  CD(convert(1.0, "qt", "pt"), 2.0, 1e-12);
  CD(convert(1.0, "m3", "qt"), 1056.6882094325936, 1e-12);
  CD(convert(0.37, "qt", "pt"), 0.74, 1e-12);
  CD(convert(0.37, "m3", "qt"), 390.97463749005965, 1e-12);
  CD(convert(1234.5, "qt", "pt"), 2469.0, 1e-12);
  CD(convert(1234.5, "m3", "qt"), 1304481.594544537, 1e-12);
  CD(convert(-2.5, "qt", "m3"), -0.002365882365, 1e-12);
  CD(convert(0.0, "qt", "pt"), 0.0, 1e-12);
  CD(convert(1.0, "pt", "cup"), 2.0, 1e-12);
  CD(convert(1.0, "m3", "pt"), 2113.376418865187, 1e-12);
  CD(convert(0.37, "pt", "cup"), 0.74, 1e-12);
  CD(convert(0.37, "m3", "pt"), 781.9492749801193, 1e-12);
  CD(convert(1234.5, "pt", "cup"), 2469.0, 1e-12);
  CD(convert(1234.5, "m3", "pt"), 2608963.189089074, 1e-12);
  CD(convert(-2.5, "pt", "m3"), -0.0011829411825, 1e-12);
  CD(convert(0.0, "pt", "cup"), 0.0, 1e-12);
  CD(convert(1.0, "cup", "floz"), 8.000000000000002, 1e-12);
  CD(convert(1.0, "m3", "cup"), 4226.752837730374, 1e-12);
  CD(convert(0.37, "cup", "floz"), 2.9600000000000004, 1e-12);
  CD(convert(0.37, "m3", "cup"), 1563.8985499602386, 1e-12);
  CD(convert(1234.5, "cup", "floz"), 9876.0, 1e-12);
  CD(convert(1234.5, "m3", "cup"), 5217926.378178148, 1e-12);
  CD(convert(-2.5, "cup", "m3"), -0.00059147059125, 1e-12);
  CD(convert(0.0, "cup", "floz"), 0.0, 1e-12);
  CD(convert(1.0, "floz", "tbsp"), 1.9999999999999998, 1e-12);
  CD(convert(1.0, "m3", "floz"), 33814.022701843, 1e-12);
  CD(convert(0.37, "floz", "tbsp"), 0.7399999999999999, 1e-12);
  CD(convert(0.37, "m3", "floz"), 12511.18839968191, 1e-12);
  CD(convert(1234.5, "floz", "tbsp"), 2469.0, 1e-12);
  CD(convert(1234.5, "m3", "floz"), 41743411.02542518, 1e-12);
  CD(convert(-2.5, "floz", "m3"), -7.393382390625e-05, 1e-12);
  CD(convert(0.0, "floz", "tbsp"), 0.0, 1e-12);
  CD(convert(1.0, "tbsp", "tsp"), 3.0000000000000004, 1e-12);
  CD(convert(1.0, "m3", "tbsp"), 67628.04540368599, 1e-12);
  CD(convert(0.37, "tbsp", "tsp"), 1.11, 1e-12);
  CD(convert(0.37, "m3", "tbsp"), 25022.376799363818, 1e-12);
  CD(convert(1234.5, "tbsp", "tsp"), 3703.5000000000005, 1e-12);
  CD(convert(1234.5, "m3", "tbsp"), 83486822.05085036, 1e-12);
  CD(convert(-2.5, "tbsp", "m3"), -3.6966911953125e-05, 1e-12);
  CD(convert(0.0, "tbsp", "tsp"), 0.0, 1e-12);
  CD(convert(1.0, "tsp", "gal_imp"), 0.0010842111779023292, 1e-12);
  CD(convert(1.0, "m3", "tsp"), 202884.136211058, 1e-12);
  CD(convert(0.37, "tsp", "gal_imp"), 0.0004011581358238618, 1e-12);
  CD(convert(0.37, "m3", "tsp"), 75067.13039809145, 1e-12);
  CD(convert(1234.5, "tsp", "gal_imp"), 1.3384586991204255, 1e-12);
  CD(convert(1234.5, "m3", "tsp"), 250460466.15255108, 1e-12);
  CD(convert(-2.5, "tsp", "m3"), -1.2322303984375e-05, 1e-12);
  CD(convert(0.0, "tsp", "gal_imp"), 0.0, 1e-12);
  CD(convert(1.0, "gal_imp", "floz_imp"), 160.0, 1e-12);
  CD(convert(1.0, "m3", "gal_imp"), 219.96924829908778, 1e-12);
  CD(convert(0.37, "gal_imp", "floz_imp"), 59.2, 1e-12);
  CD(convert(0.37, "m3", "gal_imp"), 81.38862187066248, 1e-12);
  CD(convert(1234.5, "gal_imp", "floz_imp"), 197520.0, 1e-12);
  CD(convert(1234.5, "m3", "gal_imp"), 271552.0370252239, 1e-12);
  CD(convert(-2.5, "gal_imp", "m3"), -0.011365225, 1e-12);
  CD(convert(0.0, "gal_imp", "floz_imp"), 0.0, 1e-12);
  CD(convert(1.0, "floz_imp", "bbl"), 0.00017871278653346057, 1e-12);
  CD(convert(1.0, "m3", "floz_imp"), 35195.07972785404, 1e-12);
  CD(convert(0.37, "floz_imp", "bbl"), 6.612373101738041e-05, 1e-12);
  CD(convert(0.37, "m3", "floz_imp"), 13022.179499305996, 1e-12);
  CD(convert(1234.5, "floz_imp", "bbl"), 0.22062093497555707, 1e-12);
  CD(convert(1234.5, "m3", "floz_imp"), 43448325.92403582, 1e-12);
  CD(convert(-2.5, "floz_imp", "m3"), -7.103265625e-05, 1e-12);
  CD(convert(0.0, "floz_imp", "bbl"), 0.0, 1e-12);
  CD(convert(1.0, "bbl", "ft3"), 5.614583333333333, 1e-12);
  CD(convert(1.0, "m3", "bbl"), 6.289810770432106, 1e-12);
  CD(convert(0.37, "bbl", "ft3"), 2.077395833333333, 1e-12);
  CD(convert(0.37, "m3", "bbl"), 2.327229985059879, 1e-12);
  CD(convert(1234.5, "bbl", "ft3"), 6931.203124999999, 1e-12);
  CD(convert(1234.5, "m3", "bbl"), 7764.771396098435, 1e-12);
  CD(convert(-2.5, "bbl", "m3"), -0.39746823732, 1e-12);
  CD(convert(0.0, "bbl", "ft3"), 0.0, 1e-12);
  CD(convert(1.0, "ft3", "in3"), 1728.0000000000002, 1e-12);
  CD(convert(1.0, "m3", "ft3"), 35.31466672148859, 1e-12);
  CD(convert(0.37, "ft3", "in3"), 639.36, 1e-12);
  CD(convert(0.37, "m3", "ft3"), 13.066426686950777, 1e-12);
  CD(convert(1234.5, "ft3", "in3"), 2133216.0, 1e-12);
  CD(convert(1234.5, "m3", "ft3"), 43595.95606767766, 1e-12);
  CD(convert(-2.5, "ft3", "m3"), -0.07079211648, 1e-12);
  CD(convert(0.0, "ft3", "in3"), 0.0, 1e-12);
  CD(convert(1.0, "in3", "yd3"), 2.143347050754458e-05, 1e-12);
  CD(convert(1.0, "m3", "in3"), 61023.74409473229, 1e-12);
  CD(convert(0.37, "in3", "yd3"), 7.930384087791495e-06, 1e-12);
  CD(convert(0.37, "m3", "in3"), 22578.785315050947, 1e-12);
  CD(convert(1234.5, "in3", "yd3"), 0.026459619341563784, 1e-12);
  CD(convert(1234.5, "m3", "in3"), 75333812.084947, 1e-12);
  CD(convert(-2.5, "in3", "m3"), -4.0967659999999995e-05, 1e-12);
  CD(convert(0.0, "in3", "yd3"), 0.0, 1e-12);
  CD(convert(1.0, "yd3", "m3"), 0.764554857984, 1e-12);
  CD(convert(1.0, "m3", "yd3"), 1.3079506193143922, 1e-12);
  CD(convert(0.37, "yd3", "m3"), 0.28288529745408003, 1e-12);
  CD(convert(0.37, "m3", "yd3"), 0.4839417291463251, 1e-12);
  CD(convert(1234.5, "yd3", "m3"), 943.842972181248, 1e-12);
  CD(convert(1234.5, "m3", "yd3"), 1614.6650395436172, 1e-12);
  CD(convert(-2.5, "yd3", "m3"), -1.91138714496, 1e-12);
  CD(convert(0.0, "yd3", "m3"), 0.0, 1e-12);
  CD(convert(1.0, "kg", "g"), 1000.0, 1e-12);
  CD(convert(1.0, "kg", "kg"), 1.0, 1e-12);
  CD(convert(0.37, "kg", "g"), 370.0, 1e-12);
  CD(convert(0.37, "kg", "kg"), 0.37, 1e-12);
  CD(convert(1234.5, "kg", "g"), 1234500.0, 1e-12);
  CD(convert(1234.5, "kg", "kg"), 1234.5, 1e-12);
  CD(convert(-2.5, "kg", "kg"), -2.5, 1e-12);
  CD(convert(0.0, "kg", "g"), 0.0, 1e-12);
  CD(convert(1.0, "g", "mg"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "kg", "g"), 1000.0, 1e-12);
  CD(convert(0.37, "g", "mg"), 370.0, 1e-12);
  CD(convert(0.37, "kg", "g"), 370.0, 1e-12);
  CD(convert(1234.5, "g", "mg"), 1234500.0, 1e-12);
  CD(convert(1234.5, "kg", "g"), 1234500.0, 1e-12);
  CD(convert(-2.5, "g", "kg"), -0.0025, 1e-12);
  CD(convert(0.0, "g", "mg"), 0.0, 1e-12);
  CD(convert(1.0, "mg", "ug"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "kg", "mg"), 1000000.0, 1e-12);
  CD(convert(0.37, "mg", "ug"), 370.0, 1e-12);
  CD(convert(0.37, "kg", "mg"), 370000.0, 1e-12);
  CD(convert(1234.5, "mg", "ug"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "kg", "mg"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "mg", "kg"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "mg", "ug"), 0.0, 1e-12);
  CD(convert(1.0, "ug", "t"), 1e-12, 1e-12);
  CD(convert(1.0, "kg", "ug"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "ug", "t"), 3.7000000000000004e-13, 1e-12);
  CD(convert(0.37, "kg", "ug"), 370000000.0, 1e-12);
  CD(convert(1234.5, "ug", "t"), 1.2345e-09, 1e-12);
  CD(convert(1234.5, "kg", "ug"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "ug", "kg"), -2.5e-09, 1e-12);
  CD(convert(0.0, "ug", "t"), 0.0, 1e-12);
  CD(convert(1.0, "t", "lb"), 2204.622621848776, 1e-12);
  CD(convert(1.0, "kg", "t"), 0.001, 1e-12);
  CD(convert(0.37, "t", "lb"), 815.7103700840471, 1e-12);
  CD(convert(0.37, "kg", "t"), 0.00037, 1e-12);
  CD(convert(1234.5, "t", "lb"), 2721606.626672314, 1e-12);
  CD(convert(1234.5, "kg", "t"), 1.2345, 1e-12);
  CD(convert(-2.5, "t", "kg"), -2500.0, 1e-12);
  CD(convert(0.0, "t", "lb"), 0.0, 1e-12);
  CD(convert(1.0, "lb", "oz"), 16.0, 1e-12);
  CD(convert(1.0, "kg", "lb"), 2.204622621848776, 1e-12);
  CD(convert(0.37, "lb", "oz"), 5.92, 1e-12);
  CD(convert(0.37, "kg", "lb"), 0.8157103700840471, 1e-12);
  CD(convert(1234.5, "lb", "oz"), 19752.0, 1e-12);
  CD(convert(1234.5, "kg", "lb"), 2721.6066266723137, 1e-12);
  CD(convert(-2.5, "lb", "kg"), -1.133980925, 1e-12);
  CD(convert(0.0, "lb", "oz"), 0.0, 1e-12);
  CD(convert(1.0, "oz", "st"), 0.004464285714285714, 1e-12);
  CD(convert(1.0, "kg", "oz"), 35.27396194958042, 1e-12);
  CD(convert(0.37, "oz", "st"), 0.0016517857142857144, 1e-12);
  CD(convert(0.37, "kg", "oz"), 13.051365921344754, 1e-12);
  CD(convert(1234.5, "oz", "st"), 5.511160714285714, 1e-12);
  CD(convert(1234.5, "kg", "oz"), 43545.70602675702, 1e-12);
  CD(convert(-2.5, "oz", "kg"), -0.0708738078125, 1e-12);
  CD(convert(0.0, "oz", "st"), 0.0, 1e-12);
  CD(convert(1.0, "st", "ton_us"), 0.007, 1e-12);
  CD(convert(1.0, "kg", "st"), 0.15747304441776971, 1e-12);
  CD(convert(0.37, "st", "ton_us"), 0.00259, 1e-12);
  CD(convert(0.37, "kg", "st"), 0.05826502643457479, 1e-12);
  CD(convert(1234.5, "st", "ton_us"), 8.6415, 1e-12);
  CD(convert(1234.5, "kg", "st"), 194.4004733337367, 1e-12);
  CD(convert(-2.5, "st", "kg"), -15.87573295, 1e-12);
  CD(convert(0.0, "st", "ton_us"), 0.0, 1e-12);
  CD(convert(1.0, "ton_us", "ton_uk"), 0.8928571428571428, 1e-12);
  CD(convert(1.0, "kg", "ton_us"), 0.001102311310924388, 1e-12);
  CD(convert(0.37, "ton_us", "ton_uk"), 0.33035714285714285, 1e-12);
  CD(convert(0.37, "kg", "ton_us"), 0.0004078551850420236, 1e-12);
  CD(convert(1234.5, "ton_us", "ton_uk"), 1102.2321428571427, 1e-12);
  CD(convert(1234.5, "kg", "ton_us"), 1.360803313336157, 1e-12);
  CD(convert(-2.5, "ton_us", "kg"), -2267.9618499999997, 1e-12);
  CD(convert(0.0, "ton_us", "ton_uk"), 0.0, 1e-12);
  CD(convert(1.0, "ton_uk", "gr"), 15680000.000000002, 1e-12);
  CD(convert(1.0, "kg", "ton_uk"), 0.0009842065276110606, 1e-12);
  CD(convert(0.37, "ton_uk", "gr"), 5801600.0, 1e-12);
  CD(convert(0.37, "kg", "ton_uk"), 0.00036415641521609244, 1e-12);
  CD(convert(1234.5, "ton_uk", "gr"), 19356960000.000004, 1e-12);
  CD(convert(1234.5, "kg", "ton_uk"), 1.2150029583358544, 1e-12);
  CD(convert(-2.5, "ton_uk", "kg"), -2540.117272, 1e-12);
  CD(convert(0.0, "ton_uk", "gr"), 0.0, 1e-12);
  CD(convert(1.0, "gr", "ct"), 0.32399454999999994, 1e-12);
  CD(convert(1.0, "kg", "gr"), 15432.358352941432, 1e-12);
  CD(convert(0.37, "gr", "ct"), 0.11987798349999998, 1e-12);
  CD(convert(0.37, "kg", "gr"), 5709.97259058833, 1e-12);
  CD(convert(1234.5, "gr", "ct"), 399.9712719749999, 1e-12);
  CD(convert(1234.5, "kg", "gr"), 19051246.3867062, 1e-12);
  CD(convert(-2.5, "gr", "kg"), -0.00016199727499999997, 1e-12);
  CD(convert(0.0, "gr", "ct"), 0.0, 1e-12);
  CD(convert(1.0, "ct", "kg"), 0.0002, 1e-12);
  CD(convert(1.0, "kg", "ct"), 5000.0, 1e-12);
  CD(convert(0.37, "ct", "kg"), 7.4e-05, 1e-12);
  CD(convert(0.37, "kg", "ct"), 1850.0, 1e-12);
  CD(convert(1234.5, "ct", "kg"), 0.2469, 1e-12);
  CD(convert(1234.5, "kg", "ct"), 6172500.0, 1e-12);
  CD(convert(-2.5, "ct", "kg"), -0.0005, 1e-12);
  CD(convert(0.0, "ct", "kg"), 0.0, 1e-12);
  CD(convert(1.0, "s", "ms"), 1000.0, 1e-12);
  CD(convert(1.0, "s", "s"), 1.0, 1e-12);
  CD(convert(0.37, "s", "ms"), 370.0, 1e-12);
  CD(convert(0.37, "s", "s"), 0.37, 1e-12);
  CD(convert(1234.5, "s", "ms"), 1234500.0, 1e-12);
  CD(convert(1234.5, "s", "s"), 1234.5, 1e-12);
  CD(convert(-2.5, "s", "s"), -2.5, 1e-12);
  CD(convert(0.0, "s", "ms"), 0.0, 1e-12);
  CD(convert(1.0, "ms", "us"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "s", "ms"), 1000.0, 1e-12);
  CD(convert(0.37, "ms", "us"), 370.0, 1e-12);
  CD(convert(0.37, "s", "ms"), 370.0, 1e-12);
  CD(convert(1234.5, "ms", "us"), 1234500.0, 1e-12);
  CD(convert(1234.5, "s", "ms"), 1234500.0, 1e-12);
  CD(convert(-2.5, "ms", "s"), -0.0025, 1e-12);
  CD(convert(0.0, "ms", "us"), 0.0, 1e-12);
  CD(convert(1.0, "us", "ns"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "s", "us"), 1000000.0, 1e-12);
  CD(convert(0.37, "us", "ns"), 370.0, 1e-12);
  CD(convert(0.37, "s", "us"), 370000.0, 1e-12);
  CD(convert(1234.5, "us", "ns"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "s", "us"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "us", "s"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "us", "ns"), 0.0, 1e-12);
  CD(convert(1.0, "ns", "min"), 1.6666666666666667e-11, 1e-12);
  CD(convert(1.0, "s", "ns"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "ns", "min"), 6.166666666666667e-12, 1e-12);
  CD(convert(0.37, "s", "ns"), 370000000.0, 1e-12);
  CD(convert(1234.5, "ns", "min"), 2.0575e-08, 1e-12);
  CD(convert(1234.5, "s", "ns"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "ns", "s"), -2.5e-09, 1e-12);
  CD(convert(0.0, "ns", "min"), 0.0, 1e-12);
  CD(convert(1.0, "min", "h"), 0.016666666666666666, 1e-12);
  CD(convert(1.0, "s", "min"), 0.016666666666666666, 1e-12);
  CD(convert(0.37, "min", "h"), 0.006166666666666667, 1e-12);
  CD(convert(0.37, "s", "min"), 0.006166666666666667, 1e-12);
  CD(convert(1234.5, "min", "h"), 20.575, 1e-12);
  CD(convert(1234.5, "s", "min"), 20.575, 1e-12);
  CD(convert(-2.5, "min", "s"), -150.0, 1e-12);
  CD(convert(0.0, "min", "h"), 0.0, 1e-12);
  CD(convert(1.0, "h", "d"), 0.041666666666666664, 1e-12);
  CD(convert(1.0, "s", "h"), 0.0002777777777777778, 1e-12);
  CD(convert(0.37, "h", "d"), 0.015416666666666667, 1e-12);
  CD(convert(0.37, "s", "h"), 0.00010277777777777778, 1e-12);
  CD(convert(1234.5, "h", "d"), 51.4375, 1e-12);
  CD(convert(1234.5, "s", "h"), 0.34291666666666665, 1e-12);
  CD(convert(-2.5, "h", "s"), -9000.0, 1e-12);
  CD(convert(0.0, "h", "d"), 0.0, 1e-12);
  CD(convert(1.0, "d", "wk"), 0.14285714285714285, 1e-12);
  CD(convert(1.0, "s", "d"), 1.1574074074074073e-05, 1e-12);
  CD(convert(0.37, "d", "wk"), 0.05285714285714286, 1e-12);
  CD(convert(0.37, "s", "d"), 4.282407407407408e-06, 1e-12);
  CD(convert(1234.5, "d", "wk"), 176.35714285714286, 1e-12);
  CD(convert(1234.5, "s", "d"), 0.014288194444444444, 1e-12);
  CD(convert(-2.5, "d", "s"), -216000.0, 1e-12);
  CD(convert(0.0, "d", "wk"), 0.0, 1e-12);
  CD(convert(1.0, "wk", "fortnight"), 0.5, 1e-12);
  CD(convert(1.0, "s", "wk"), 1.6534391534391535e-06, 1e-12);
  CD(convert(0.37, "wk", "fortnight"), 0.185, 1e-12);
  CD(convert(0.37, "s", "wk"), 6.117724867724868e-07, 1e-12);
  CD(convert(1234.5, "wk", "fortnight"), 617.25, 1e-12);
  CD(convert(1234.5, "s", "wk"), 0.002041170634920635, 1e-12);
  CD(convert(-2.5, "wk", "s"), -1512000.0, 1e-12);
  CD(convert(0.0, "wk", "fortnight"), 0.0, 1e-12);
  CD(convert(1.0, "fortnight", "yr"), 0.038329911019849415, 1e-12);
  CD(convert(1.0, "s", "fortnight"), 8.267195767195768e-07, 1e-12);
  CD(convert(0.37, "fortnight", "yr"), 0.014182067077344285, 1e-12);
  CD(convert(0.37, "s", "fortnight"), 3.058862433862434e-07, 1e-12);
  CD(convert(1234.5, "fortnight", "yr"), 47.318275154004105, 1e-12);
  CD(convert(1234.5, "s", "fortnight"), 0.0010205853174603174, 1e-12);
  CD(convert(-2.5, "fortnight", "s"), -3024000.0, 1e-12);
  CD(convert(0.0, "fortnight", "yr"), 0.0, 1e-12);
  CD(convert(1.0, "yr", "month"), 12.0, 1e-12);
  CD(convert(1.0, "s", "yr"), 3.168808781402895e-08, 1e-12);
  CD(convert(0.37, "yr", "month"), 4.44, 1e-12);
  CD(convert(0.37, "s", "yr"), 1.1724592491190712e-08, 1e-12);
  CD(convert(1234.5, "yr", "month"), 14814.0, 1e-12);
  CD(convert(1234.5, "s", "yr"), 3.911894440641874e-05, 1e-12);
  CD(convert(-2.5, "yr", "s"), -78894000.0, 1e-12);
  CD(convert(0.0, "yr", "month"), 0.0, 1e-12);
  CD(convert(1.0, "month", "s"), 2629800.0, 1e-12);
  CD(convert(1.0, "s", "month"), 3.802570537683474e-07, 1e-12);
  CD(convert(0.37, "month", "s"), 973026.0, 1e-12);
  CD(convert(0.37, "s", "month"), 1.4069510989428855e-07, 1e-12);
  CD(convert(1234.5, "month", "s"), 3246488100.0, 1e-12);
  CD(convert(1234.5, "s", "month"), 0.00046942733287702484, 1e-12);
  CD(convert(-2.5, "month", "s"), -6574500.0, 1e-12);
  CD(convert(0.0, "month", "s"), 0.0, 1e-12);
  CD(convert(1.0, "m/s", "km/h"), 3.5999999999999996, 1e-12);
  CD(convert(1.0, "m/s", "m/s"), 1.0, 1e-12);
  CD(convert(0.37, "m/s", "km/h"), 1.3319999999999999, 1e-12);
  CD(convert(0.37, "m/s", "m/s"), 0.37, 1e-12);
  CD(convert(1234.5, "m/s", "km/h"), 4444.2, 1e-12);
  CD(convert(1234.5, "m/s", "m/s"), 1234.5, 1e-12);
  CD(convert(-2.5, "m/s", "m/s"), -2.5, 1e-12);
  CD(convert(0.0, "m/s", "km/h"), 0.0, 1e-12);
  CD(convert(1.0, "km/h", "mph"), 0.6213711922373341, 1e-12);
  CD(convert(1.0, "m/s", "km/h"), 3.5999999999999996, 1e-12);
  CD(convert(0.37, "km/h", "mph"), 0.22990734112781364, 1e-12);
  CD(convert(0.37, "m/s", "km/h"), 1.3319999999999999, 1e-12);
  CD(convert(1234.5, "km/h", "mph"), 767.0827368169889, 1e-12);
  CD(convert(1234.5, "m/s", "km/h"), 4444.2, 1e-12);
  CD(convert(-2.5, "km/h", "m/s"), -0.6944444444444444, 1e-12);
  CD(convert(0.0, "km/h", "mph"), 0.0, 1e-12);
  CD(convert(1.0, "mph", "kn"), 0.8689762419006478, 1e-12);
  CD(convert(1.0, "m/s", "mph"), 2.2369362920544025, 1e-12);
  CD(convert(0.37, "mph", "kn"), 0.32152120950323965, 1e-12);
  CD(convert(0.37, "m/s", "mph"), 0.8276664280601289, 1e-12);
  CD(convert(1234.5, "mph", "kn"), 1072.7511706263497, 1e-12);
  CD(convert(1234.5, "m/s", "mph"), 2761.4978525411602, 1e-12);
  CD(convert(-2.5, "mph", "m/s"), -1.1176, 1e-12);
  CD(convert(0.0, "mph", "kn"), 0.0, 1e-12);
  CD(convert(1.0, "kn", "ft/s"), 1.6878098571011961, 1e-12);
  CD(convert(1.0, "m/s", "kn"), 1.9438444924406046, 1e-12);
  CD(convert(0.37, "kn", "ft/s"), 0.6244896471274425, 1e-12);
  CD(convert(0.37, "m/s", "kn"), 0.7192224622030237, 1e-12);
  CD(convert(1234.5, "kn", "ft/s"), 2083.6012685914266, 1e-12);
  CD(convert(1234.5, "m/s", "kn"), 2399.6760259179264, 1e-12);
  CD(convert(-2.5, "kn", "m/s"), -1.2861111111111112, 1e-12);
  CD(convert(0.0, "kn", "ft/s"), 0.0, 1e-12);
  CD(convert(1.0, "ft/s", "cm/s"), 30.479999999999997, 1e-12);
  CD(convert(1.0, "m/s", "ft/s"), 3.280839895013124, 1e-12);
  CD(convert(0.37, "ft/s", "cm/s"), 11.277599999999998, 1e-12);
  CD(convert(0.37, "m/s", "ft/s"), 1.2139107611548559, 1e-12);
  CD(convert(1234.5, "ft/s", "cm/s"), 37627.55999999999, 1e-12);
  CD(convert(1234.5, "m/s", "ft/s"), 4050.1968503937014, 1e-12);
  CD(convert(-2.5, "ft/s", "m/s"), -0.7619999999999999, 1e-12);
  CD(convert(0.0, "ft/s", "cm/s"), 0.0, 1e-12);
  CD(convert(1.0, "cm/s", "km/s"), 1e-05, 1e-12);
  CD(convert(1.0, "m/s", "cm/s"), 100.0, 1e-12);
  CD(convert(0.37, "cm/s", "km/s"), 3.7e-06, 1e-12);
  CD(convert(0.37, "m/s", "cm/s"), 37.0, 1e-12);
  CD(convert(1234.5, "cm/s", "km/s"), 0.012345, 1e-12);
  CD(convert(1234.5, "m/s", "cm/s"), 123450.0, 1e-12);
  CD(convert(-2.5, "cm/s", "m/s"), -0.025, 1e-12);
  CD(convert(0.0, "cm/s", "km/s"), 0.0, 1e-12);
  CD(convert(1.0, "km/s", "mm/s"), 1000000.0, 1e-12);
  CD(convert(1.0, "m/s", "km/s"), 0.001, 1e-12);
  CD(convert(0.37, "km/s", "mm/s"), 370000.0, 1e-12);
  CD(convert(0.37, "m/s", "km/s"), 0.00037, 1e-12);
  CD(convert(1234.5, "km/s", "mm/s"), 1234500000.0, 1e-12);
  CD(convert(1234.5, "m/s", "km/s"), 1.2345, 1e-12);
  CD(convert(-2.5, "km/s", "m/s"), -2500.0, 1e-12);
  CD(convert(0.0, "km/s", "mm/s"), 0.0, 1e-12);
  CD(convert(1.0, "mm/s", "m/s"), 0.001, 1e-12);
  CD(convert(1.0, "m/s", "mm/s"), 1000.0, 1e-12);
  CD(convert(0.37, "mm/s", "m/s"), 0.00037, 1e-12);
  CD(convert(0.37, "m/s", "mm/s"), 370.0, 1e-12);
  CD(convert(1234.5, "mm/s", "m/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "m/s", "mm/s"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mm/s", "m/s"), -0.0025, 1e-12);
  CD(convert(0.0, "mm/s", "m/s"), 0.0, 1e-12);
  CD(convert(1.0, "m/s2", "g0"), 0.10197162129779283, 1e-12);
  CD(convert(1.0, "m/s2", "m/s2"), 1.0, 1e-12);
  CD(convert(0.37, "m/s2", "g0"), 0.03772949988018335, 1e-12);
  CD(convert(0.37, "m/s2", "m/s2"), 0.37, 1e-12);
  CD(convert(1234.5, "m/s2", "g0"), 125.88396649212525, 1e-12);
  CD(convert(1234.5, "m/s2", "m/s2"), 1234.5, 1e-12);
  CD(convert(-2.5, "m/s2", "m/s2"), -2.5, 1e-12);
  CD(convert(0.0, "m/s2", "g0"), 0.0, 1e-12);
  CD(convert(1.0, "g0", "ft/s2"), 32.17404855643045, 1e-12);
  CD(convert(1.0, "m/s2", "g0"), 0.10197162129779283, 1e-12);
  CD(convert(0.37, "g0", "ft/s2"), 11.904397965879266, 1e-12);
  CD(convert(0.37, "m/s2", "g0"), 0.03772949988018335, 1e-12);
  CD(convert(1234.5, "g0", "ft/s2"), 39718.86294291339, 1e-12);
  CD(convert(1234.5, "m/s2", "g0"), 125.88396649212525, 1e-12);
  CD(convert(-2.5, "g0", "m/s2"), -24.516624999999998, 1e-12);
  CD(convert(0.0, "g0", "ft/s2"), 0.0, 1e-12);
  CD(convert(1.0, "ft/s2", "cm/s2"), 30.479999999999997, 1e-12);
  CD(convert(1.0, "m/s2", "ft/s2"), 3.280839895013124, 1e-12);
  CD(convert(0.37, "ft/s2", "cm/s2"), 11.277599999999998, 1e-12);
  CD(convert(0.37, "m/s2", "ft/s2"), 1.2139107611548559, 1e-12);
  CD(convert(1234.5, "ft/s2", "cm/s2"), 37627.55999999999, 1e-12);
  CD(convert(1234.5, "m/s2", "ft/s2"), 4050.1968503937014, 1e-12);
  CD(convert(-2.5, "ft/s2", "m/s2"), -0.7619999999999999, 1e-12);
  CD(convert(0.0, "ft/s2", "cm/s2"), 0.0, 1e-12);
  CD(convert(1.0, "cm/s2", "m/s2"), 0.01, 1e-12);
  CD(convert(1.0, "m/s2", "cm/s2"), 100.0, 1e-12);
  CD(convert(0.37, "cm/s2", "m/s2"), 0.0037, 1e-12);
  CD(convert(0.37, "m/s2", "cm/s2"), 37.0, 1e-12);
  CD(convert(1234.5, "cm/s2", "m/s2"), 12.345, 1e-12);
  CD(convert(1234.5, "m/s2", "cm/s2"), 123450.0, 1e-12);
  CD(convert(-2.5, "cm/s2", "m/s2"), -0.025, 1e-12);
  CD(convert(0.0, "cm/s2", "m/s2"), 0.0, 1e-12);
  CD(convert(1.0, "N", "kN"), 0.001, 1e-12);
  CD(convert(1.0, "N", "N"), 1.0, 1e-12);
  CD(convert(0.37, "N", "kN"), 0.00037, 1e-12);
  CD(convert(0.37, "N", "N"), 0.37, 1e-12);
  CD(convert(1234.5, "N", "kN"), 1.2345, 1e-12);
  CD(convert(1234.5, "N", "N"), 1234.5, 1e-12);
  CD(convert(-2.5, "N", "N"), -2.5, 1e-12);
  CD(convert(0.0, "N", "kN"), 0.0, 1e-12);
  CD(convert(1.0, "kN", "mN"), 1000000.0, 1e-12);
  CD(convert(1.0, "N", "kN"), 0.001, 1e-12);
  CD(convert(0.37, "kN", "mN"), 370000.0, 1e-12);
  CD(convert(0.37, "N", "kN"), 0.00037, 1e-12);
  CD(convert(1234.5, "kN", "mN"), 1234500000.0, 1e-12);
  CD(convert(1234.5, "N", "kN"), 1.2345, 1e-12);
  CD(convert(-2.5, "kN", "N"), -2500.0, 1e-12);
  CD(convert(0.0, "kN", "mN"), 0.0, 1e-12);
  CD(convert(1.0, "mN", "dyn"), 100.0, 1e-12);
  CD(convert(1.0, "N", "mN"), 1000.0, 1e-12);
  CD(convert(0.37, "mN", "dyn"), 36.99999999999999, 1e-12);
  CD(convert(0.37, "N", "mN"), 370.0, 1e-12);
  CD(convert(1234.5, "mN", "dyn"), 123449.99999999999, 1e-12);
  CD(convert(1234.5, "N", "mN"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mN", "N"), -0.0025, 1e-12);
  CD(convert(0.0, "mN", "dyn"), 0.0, 1e-12);
  CD(convert(1.0, "dyn", "lbf"), 2.2480894309971053e-06, 1e-12);
  CD(convert(1.0, "N", "dyn"), 99999.99999999999, 1e-12);
  CD(convert(0.37, "dyn", "lbf"), 8.317930894689289e-07, 1e-12);
  CD(convert(0.37, "N", "dyn"), 37000.0, 1e-12);
  CD(convert(1234.5, "dyn", "lbf"), 0.0027752664025659265, 1e-12);
  CD(convert(1234.5, "N", "dyn"), 123449999.99999999, 1e-12);
  CD(convert(-2.5, "dyn", "N"), -2.5e-05, 1e-12);
  CD(convert(0.0, "dyn", "lbf"), 0.0, 1e-12);
  CD(convert(1.0, "lbf", "kgf"), 0.45359236999999997, 1e-12);
  CD(convert(1.0, "N", "lbf"), 0.2248089430997105, 1e-12);
  CD(convert(0.37, "lbf", "kgf"), 0.16782917690000002, 1e-12);
  CD(convert(0.37, "N", "lbf"), 0.08317930894689289, 1e-12);
  CD(convert(1234.5, "lbf", "kgf"), 559.959780765, 1e-12);
  CD(convert(1234.5, "N", "lbf"), 277.5266402565926, 1e-12);
  CD(convert(-2.5, "lbf", "N"), -11.12055403815125, 1e-12);
  CD(convert(0.0, "lbf", "kgf"), 0.0, 1e-12);
  CD(convert(1.0, "kgf", "pdl"), 70.93163528396751, 1e-12);
  CD(convert(1.0, "N", "kgf"), 0.10197162129779283, 1e-12);
  CD(convert(0.37, "kgf", "pdl"), 26.24470505506798, 1e-12);
  CD(convert(0.37, "N", "kgf"), 0.03772949988018335, 1e-12);
  CD(convert(1234.5, "kgf", "pdl"), 87565.10375805788, 1e-12);
  CD(convert(1234.5, "N", "kgf"), 125.88396649212525, 1e-12);
  CD(convert(-2.5, "kgf", "N"), -24.516624999999998, 1e-12);
  CD(convert(0.0, "kgf", "pdl"), 0.0, 1e-12);
  CD(convert(1.0, "pdl", "N"), 0.138254954376, 1e-12);
  CD(convert(1.0, "N", "pdl"), 7.233013851209894, 1e-12);
  CD(convert(0.37, "pdl", "N"), 0.051154333119119995, 1e-12);
  CD(convert(0.37, "N", "pdl"), 2.676215124947661, 1e-12);
  CD(convert(1234.5, "pdl", "N"), 170.675741177172, 1e-12);
  CD(convert(1234.5, "N", "pdl"), 8929.155599318616, 1e-12);
  CD(convert(-2.5, "pdl", "N"), -0.34563738594, 1e-12);
  CD(convert(0.0, "pdl", "N"), 0.0, 1e-12);
  CD(convert(1.0, "Pa", "kPa"), 0.001, 1e-12);
  CD(convert(1.0, "Pa", "Pa"), 1.0, 1e-12);
  CD(convert(0.37, "Pa", "kPa"), 0.00037, 1e-12);
  CD(convert(0.37, "Pa", "Pa"), 0.37, 1e-12);
  CD(convert(1234.5, "Pa", "kPa"), 1.2345, 1e-12);
  CD(convert(1234.5, "Pa", "Pa"), 1234.5, 1e-12);
  CD(convert(-2.5, "Pa", "Pa"), -2.5, 1e-12);
  CD(convert(0.0, "Pa", "kPa"), 0.0, 1e-12);
  CD(convert(1.0, "kPa", "MPa"), 0.001, 1e-12);
  CD(convert(1.0, "Pa", "kPa"), 0.001, 1e-12);
  CD(convert(0.37, "kPa", "MPa"), 0.00037, 1e-12);
  CD(convert(0.37, "Pa", "kPa"), 0.00037, 1e-12);
  CD(convert(1234.5, "kPa", "MPa"), 1.2345, 1e-12);
  CD(convert(1234.5, "Pa", "kPa"), 1.2345, 1e-12);
  CD(convert(-2.5, "kPa", "Pa"), -2500.0, 1e-12);
  CD(convert(0.0, "kPa", "MPa"), 0.0, 1e-12);
  CD(convert(1.0, "MPa", "GPa"), 0.001, 1e-12);
  CD(convert(1.0, "Pa", "MPa"), 1e-06, 1e-12);
  CD(convert(0.37, "MPa", "GPa"), 0.00037, 1e-12);
  CD(convert(0.37, "Pa", "MPa"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MPa", "GPa"), 1.2345, 1e-12);
  CD(convert(1234.5, "Pa", "MPa"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MPa", "Pa"), -2500000.0, 1e-12);
  CD(convert(0.0, "MPa", "GPa"), 0.0, 1e-12);
  CD(convert(1.0, "GPa", "hPa"), 10000000.0, 1e-12);
  CD(convert(1.0, "Pa", "GPa"), 1e-09, 1e-12);
  CD(convert(0.37, "GPa", "hPa"), 3700000.0, 1e-12);
  CD(convert(0.37, "Pa", "GPa"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GPa", "hPa"), 12345000000.0, 1e-12);
  CD(convert(1234.5, "Pa", "GPa"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GPa", "Pa"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GPa", "hPa"), 0.0, 1e-12);
  CD(convert(1.0, "hPa", "bar"), 0.001, 1e-12);
  CD(convert(1.0, "Pa", "hPa"), 0.01, 1e-12);
  CD(convert(0.37, "hPa", "bar"), 0.00037, 1e-12);
  CD(convert(0.37, "Pa", "hPa"), 0.0037, 1e-12);
  CD(convert(1234.5, "hPa", "bar"), 1.2345, 1e-12);
  CD(convert(1234.5, "Pa", "hPa"), 12.345, 1e-12);
  CD(convert(-2.5, "hPa", "Pa"), -250.0, 1e-12);
  CD(convert(0.0, "hPa", "bar"), 0.0, 1e-12);
  CD(convert(1.0, "bar", "mbar"), 1000.0, 1e-12);
  CD(convert(1.0, "Pa", "bar"), 1e-05, 1e-12);
  CD(convert(0.37, "bar", "mbar"), 370.0, 1e-12);
  CD(convert(0.37, "Pa", "bar"), 3.7e-06, 1e-12);
  CD(convert(1234.5, "bar", "mbar"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Pa", "bar"), 0.012345, 1e-12);
  CD(convert(-2.5, "bar", "Pa"), -250000.0, 1e-12);
  CD(convert(0.0, "bar", "mbar"), 0.0, 1e-12);
  CD(convert(1.0, "mbar", "atm"), 0.0009869232667160128, 1e-12);
  CD(convert(1.0, "Pa", "mbar"), 0.01, 1e-12);
  CD(convert(0.37, "mbar", "atm"), 0.00036516160868492475, 1e-12);
  CD(convert(0.37, "Pa", "mbar"), 0.0037, 1e-12);
  CD(convert(1234.5, "mbar", "atm"), 1.218356772760918, 1e-12);
  CD(convert(1234.5, "Pa", "mbar"), 12.345, 1e-12);
  CD(convert(-2.5, "mbar", "Pa"), -250.0, 1e-12);
  CD(convert(0.0, "mbar", "atm"), 0.0, 1e-12);
  CD(convert(1.0, "atm", "psi"), 14.69594877551345, 1e-12);
  CD(convert(1.0, "Pa", "atm"), 9.869232667160129e-06, 1e-12);
  CD(convert(0.37, "atm", "psi"), 5.4375010469399765, 1e-12);
  CD(convert(0.37, "Pa", "atm"), 3.6516160868492475e-06, 1e-12);
  CD(convert(1234.5, "atm", "psi"), 18142.148763371355, 1e-12);
  CD(convert(1234.5, "Pa", "atm"), 0.012183567727609179, 1e-12);
  CD(convert(-2.5, "atm", "Pa"), -253312.5, 1e-12);
  CD(convert(0.0, "atm", "psi"), 0.0, 1e-12);
  CD(convert(1.0, "psi", "ksi"), 0.001, 1e-12);
  CD(convert(1.0, "Pa", "psi"), 0.00014503773773020924, 1e-12);
  CD(convert(0.37, "psi", "ksi"), 0.00037, 1e-12);
  CD(convert(0.37, "Pa", "psi"), 5.3663962960177415e-05, 1e-12);
  CD(convert(1234.5, "psi", "ksi"), 1.2345, 1e-12);
  CD(convert(1234.5, "Pa", "psi"), 0.1790490872279433, 1e-12);
  CD(convert(-2.5, "psi", "Pa"), -17236.893232920902, 1e-12);
  CD(convert(0.0, "psi", "ksi"), 0.0, 1e-12);
  CD(convert(1.0, "ksi", "torr"), 51714.93257150707, 1e-12);
  CD(convert(1.0, "Pa", "ksi"), 1.4503773773020924e-07, 1e-12);
  CD(convert(0.37, "ksi", "torr"), 19134.525051457615, 1e-12);
  CD(convert(0.37, "Pa", "ksi"), 5.3663962960177416e-08, 1e-12);
  CD(convert(1234.5, "ksi", "torr"), 63842084.25952548, 1e-12);
  CD(convert(1234.5, "Pa", "ksi"), 0.0001790490872279433, 1e-12);
  CD(convert(-2.5, "ksi", "Pa"), -17236893.2329209, 1e-12);
  CD(convert(0.0, "ksi", "torr"), 0.0, 1e-12);
  CD(convert(1.0, "torr", "mmHg"), 0.999999857533699, 1e-12);
  CD(convert(1.0, "Pa", "torr"), 0.007500616827041697, 1e-12);
  CD(convert(0.37, "torr", "mmHg"), 0.3699999472874686, 1e-12);
  CD(convert(0.37, "Pa", "torr"), 0.002775228226005428, 1e-12);
  CD(convert(1234.5, "torr", "mmHg"), 1234.4998241253513, 1e-12);
  CD(convert(1234.5, "Pa", "torr"), 9.259511472982975, 1e-12);
  CD(convert(-2.5, "torr", "Pa"), -333.30592105263156, 1e-12);
  CD(convert(0.0, "torr", "mmHg"), 0.0, 1e-12);
  CD(convert(1.0, "mmHg", "inHg"), 0.03937007874015748, 1e-12);
  CD(convert(1.0, "Pa", "mmHg"), 0.007500615758456563, 1e-12);
  CD(convert(0.37, "mmHg", "inHg"), 0.014566929133858268, 1e-12);
  CD(convert(0.37, "Pa", "mmHg"), 0.0027752278306289284, 1e-12);
  CD(convert(1234.5, "mmHg", "inHg"), 48.602362204724415, 1e-12);
  CD(convert(1234.5, "Pa", "mmHg"), 9.259510153814627, 1e-12);
  CD(convert(-2.5, "mmHg", "Pa"), -333.3059685375, 1e-12);
  CD(convert(0.0, "mmHg", "inHg"), 0.0, 1e-12);
  CD(convert(1.0, "inHg", "Pa"), 3386.388640341, 1e-12);
  CD(convert(1.0, "Pa", "inHg"), 0.0002952998330101009, 1e-12);
  CD(convert(0.37, "inHg", "Pa"), 1252.96379692617, 1e-12);
  CD(convert(0.37, "Pa", "inHg"), 0.00010926093821373734, 1e-12);
  CD(convert(1234.5, "inHg", "Pa"), 4180496.7765009645, 1e-12);
  CD(convert(1234.5, "Pa", "inHg"), 0.36454764385096955, 1e-12);
  CD(convert(-2.5, "inHg", "Pa"), -8465.971600852501, 1e-12);
  CD(convert(0.0, "inHg", "Pa"), 0.0, 1e-12);
  CD(convert(1.0, "J", "kJ"), 0.001, 1e-12);
  CD(convert(1.0, "J", "J"), 1.0, 1e-12);
  CD(convert(0.37, "J", "kJ"), 0.00037, 1e-12);
  CD(convert(0.37, "J", "J"), 0.37, 1e-12);
  CD(convert(1234.5, "J", "kJ"), 1.2345, 1e-12);
  CD(convert(1234.5, "J", "J"), 1234.5, 1e-12);
  CD(convert(-2.5, "J", "J"), -2.5, 1e-12);
  CD(convert(0.0, "J", "kJ"), 0.0, 1e-12);
  CD(convert(1.0, "kJ", "MJ"), 0.001, 1e-12);
  CD(convert(1.0, "J", "kJ"), 0.001, 1e-12);
  CD(convert(0.37, "kJ", "MJ"), 0.00037, 1e-12);
  CD(convert(0.37, "J", "kJ"), 0.00037, 1e-12);
  CD(convert(1234.5, "kJ", "MJ"), 1.2345, 1e-12);
  CD(convert(1234.5, "J", "kJ"), 1.2345, 1e-12);
  CD(convert(-2.5, "kJ", "J"), -2500.0, 1e-12);
  CD(convert(0.0, "kJ", "MJ"), 0.0, 1e-12);
  CD(convert(1.0, "MJ", "GJ"), 0.001, 1e-12);
  CD(convert(1.0, "J", "MJ"), 1e-06, 1e-12);
  CD(convert(0.37, "MJ", "GJ"), 0.00037, 1e-12);
  CD(convert(0.37, "J", "MJ"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MJ", "GJ"), 1.2345, 1e-12);
  CD(convert(1234.5, "J", "MJ"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MJ", "J"), -2500000.0, 1e-12);
  CD(convert(0.0, "MJ", "GJ"), 0.0, 1e-12);
  CD(convert(1.0, "GJ", "mJ"), 1000000000000.0, 1e-12);
  CD(convert(1.0, "J", "GJ"), 1e-09, 1e-12);
  CD(convert(0.37, "GJ", "mJ"), 370000000000.0, 1e-12);
  CD(convert(0.37, "J", "GJ"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GJ", "mJ"), 1234500000000000.0, 1e-12);
  CD(convert(1234.5, "J", "GJ"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GJ", "J"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GJ", "mJ"), 0.0, 1e-12);
  CD(convert(1.0, "mJ", "cal"), 0.0002390057361376673, 1e-12);
  CD(convert(1.0, "J", "mJ"), 1000.0, 1e-12);
  CD(convert(0.37, "mJ", "cal"), 8.84321223709369e-05, 1e-12);
  CD(convert(0.37, "J", "mJ"), 370.0, 1e-12);
  CD(convert(1234.5, "mJ", "cal"), 0.2950525812619503, 1e-12);
  CD(convert(1234.5, "J", "mJ"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mJ", "J"), -0.0025, 1e-12);
  CD(convert(0.0, "mJ", "cal"), 0.0, 1e-12);
  CD(convert(1.0, "cal", "kcal"), 0.001, 1e-12);
  CD(convert(1.0, "J", "cal"), 0.2390057361376673, 1e-12);
  CD(convert(0.37, "cal", "kcal"), 0.00037000000000000005, 1e-12);
  CD(convert(0.37, "J", "cal"), 0.0884321223709369, 1e-12);
  CD(convert(1234.5, "cal", "kcal"), 1.2345, 1e-12);
  CD(convert(1234.5, "J", "cal"), 295.05258126195025, 1e-12);
  CD(convert(-2.5, "cal", "J"), -10.46, 1e-12);
  CD(convert(0.0, "cal", "kcal"), 0.0, 1e-12);
  CD(convert(1.0, "kcal", "Wh"), 1.1622222222222223, 1e-12);
  CD(convert(1.0, "J", "kcal"), 0.0002390057361376673, 1e-12);
  CD(convert(0.37, "kcal", "Wh"), 0.4300222222222222, 1e-12);
  CD(convert(0.37, "J", "kcal"), 8.843212237093691e-05, 1e-12);
  CD(convert(1234.5, "kcal", "Wh"), 1434.7633333333333, 1e-12);
  CD(convert(1234.5, "J", "kcal"), 0.2950525812619503, 1e-12);
  CD(convert(-2.5, "kcal", "J"), -10460.0, 1e-12);
  CD(convert(0.0, "kcal", "Wh"), 0.0, 1e-12);
  CD(convert(1.0, "Wh", "kWh"), 0.001, 1e-12);
  CD(convert(1.0, "J", "Wh"), 0.0002777777777777778, 1e-12);
  CD(convert(0.37, "Wh", "kWh"), 0.00037, 1e-12);
  CD(convert(0.37, "J", "Wh"), 0.00010277777777777778, 1e-12);
  CD(convert(1234.5, "Wh", "kWh"), 1.2345, 1e-12);
  CD(convert(1234.5, "J", "Wh"), 0.34291666666666665, 1e-12);
  CD(convert(-2.5, "Wh", "J"), -9000.0, 1e-12);
  CD(convert(0.0, "Wh", "kWh"), 0.0, 1e-12);
  CD(convert(1.0, "kWh", "eV"), 2.2469432668058746e+25, 1e-12);
  CD(convert(1.0, "J", "kWh"), 2.7777777777777776e-07, 1e-12);
  CD(convert(0.37, "kWh", "eV"), 8.313690087181737e+24, 1e-12);
  CD(convert(0.37, "J", "kWh"), 1.0277777777777778e-07, 1e-12);
  CD(convert(1234.5, "kWh", "eV"), 2.7738514628718523e+28, 1e-12);
  CD(convert(1234.5, "J", "kWh"), 0.00034291666666666666, 1e-12);
  CD(convert(-2.5, "kWh", "J"), -9000000.0, 1e-12);
  CD(convert(0.0, "kWh", "eV"), 0.0, 1e-12);
  CD(convert(1.0, "eV", "erg"), 1.602176634e-12, 1e-12);
  CD(convert(1.0, "J", "eV"), 6.241509074460763e+18, 1e-12);
  CD(convert(0.37, "eV", "erg"), 5.928053545799999e-13, 1e-12);
  CD(convert(0.37, "J", "eV"), 2.3093583575504824e+18, 1e-12);
  CD(convert(1234.5, "eV", "erg"), 1.977887054673e-09, 1e-12);
  CD(convert(1234.5, "J", "eV"), 7.705142952421812e+21, 1e-12);
  CD(convert(-2.5, "eV", "J"), -4.005441585e-19, 1e-12);
  CD(convert(0.0, "eV", "erg"), 0.0, 1e-12);
  CD(convert(1.0, "erg", "BTU"), 9.478171203133172e-11, 1e-12);
  CD(convert(1.0, "J", "erg"), 10000000.0, 1e-12);
  CD(convert(0.37, "erg", "BTU"), 3.506923345159274e-11, 1e-12);
  CD(convert(0.37, "J", "erg"), 3700000.0, 1e-12);
  CD(convert(1234.5, "erg", "BTU"), 1.17008023502679e-07, 1e-12);
  CD(convert(1234.5, "J", "erg"), 12345000000.0, 1e-12);
  CD(convert(-2.5, "erg", "J"), -2.5e-07, 1e-12);
  CD(convert(0.0, "erg", "BTU"), 0.0, 1e-12);
  CD(convert(1.0, "BTU", "ftlbf"), 778.1692622659651, 1e-12);
  CD(convert(1.0, "J", "BTU"), 0.0009478171203133172, 1e-12);
  CD(convert(0.37, "BTU", "ftlbf"), 287.92262703840703, 1e-12);
  CD(convert(0.37, "J", "BTU"), 0.0003506923345159274, 1e-12);
  CD(convert(1234.5, "BTU", "ftlbf"), 960649.9542673338, 1e-12);
  CD(convert(1234.5, "J", "BTU"), 1.17008023502679, 1e-12);
  CD(convert(-2.5, "BTU", "J"), -2637.63963155, 1e-12);
  CD(convert(0.0, "BTU", "ftlbf"), 0.0, 1e-12);
  CD(convert(1.0, "ftlbf", "J"), 1.3558179483314001, 1e-12);
  CD(convert(1.0, "J", "ftlbf"), 0.7375621492772655, 1e-12);
  CD(convert(0.37, "ftlbf", "J"), 0.5016526408826181, 1e-12);
  CD(convert(0.37, "J", "ftlbf"), 0.27289799523258823, 1e-12);
  CD(convert(1234.5, "ftlbf", "J"), 1673.7572572151134, 1e-12);
  CD(convert(1234.5, "J", "ftlbf"), 910.5204732827842, 1e-12);
  CD(convert(-2.5, "ftlbf", "J"), -3.3895448708285003, 1e-12);
  CD(convert(0.0, "ftlbf", "J"), 0.0, 1e-12);
  CD(convert(1.0, "W", "kW"), 0.001, 1e-12);
  CD(convert(1.0, "W", "W"), 1.0, 1e-12);
  CD(convert(0.37, "W", "kW"), 0.00037, 1e-12);
  CD(convert(0.37, "W", "W"), 0.37, 1e-12);
  CD(convert(1234.5, "W", "kW"), 1.2345, 1e-12);
  CD(convert(1234.5, "W", "W"), 1234.5, 1e-12);
  CD(convert(-2.5, "W", "W"), -2.5, 1e-12);
  CD(convert(0.0, "W", "kW"), 0.0, 1e-12);
  CD(convert(1.0, "kW", "MW"), 0.001, 1e-12);
  CD(convert(1.0, "W", "kW"), 0.001, 1e-12);
  CD(convert(0.37, "kW", "MW"), 0.00037, 1e-12);
  CD(convert(0.37, "W", "kW"), 0.00037, 1e-12);
  CD(convert(1234.5, "kW", "MW"), 1.2345, 1e-12);
  CD(convert(1234.5, "W", "kW"), 1.2345, 1e-12);
  CD(convert(-2.5, "kW", "W"), -2500.0, 1e-12);
  CD(convert(0.0, "kW", "MW"), 0.0, 1e-12);
  CD(convert(1.0, "MW", "GW"), 0.001, 1e-12);
  CD(convert(1.0, "W", "MW"), 1e-06, 1e-12);
  CD(convert(0.37, "MW", "GW"), 0.00037, 1e-12);
  CD(convert(0.37, "W", "MW"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MW", "GW"), 1.2345, 1e-12);
  CD(convert(1234.5, "W", "MW"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MW", "W"), -2500000.0, 1e-12);
  CD(convert(0.0, "MW", "GW"), 0.0, 1e-12);
  CD(convert(1.0, "GW", "mW"), 1000000000000.0, 1e-12);
  CD(convert(1.0, "W", "GW"), 1e-09, 1e-12);
  CD(convert(0.37, "GW", "mW"), 370000000000.0, 1e-12);
  CD(convert(0.37, "W", "GW"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GW", "mW"), 1234500000000000.0, 1e-12);
  CD(convert(1234.5, "W", "GW"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GW", "W"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GW", "mW"), 0.0, 1e-12);
  CD(convert(1.0, "mW", "hp"), 1.341022089595028e-06, 1e-12);
  CD(convert(1.0, "W", "mW"), 1000.0, 1e-12);
  CD(convert(0.37, "mW", "hp"), 4.961781731501603e-07, 1e-12);
  CD(convert(0.37, "W", "mW"), 370.0, 1e-12);
  CD(convert(1234.5, "mW", "hp"), 0.001655491769605062, 1e-12);
  CD(convert(1234.5, "W", "mW"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mW", "W"), -0.0025, 1e-12);
  CD(convert(0.0, "mW", "hp"), 0.0, 1e-12);
  CD(convert(1.0, "hp", "hp_metric"), 1.0138696654239998, 1e-12);
  CD(convert(1.0, "W", "hp"), 0.001341022089595028, 1e-12);
  CD(convert(0.37, "hp", "hp_metric"), 0.37513177620688, 1e-12);
  CD(convert(0.37, "W", "hp"), 0.0004961781731501603, 1e-12);
  CD(convert(1234.5, "hp", "hp_metric"), 1251.6221019659279, 1e-12);
  CD(convert(1234.5, "W", "hp"), 1.6554917696050622, 1e-12);
  CD(convert(-2.5, "hp", "W"), -1864.2496789556753, 1e-12);
  CD(convert(0.0, "hp", "hp_metric"), 0.0, 1e-12);
  CD(convert(1.0, "hp_metric", "BTU/h"), 2509.6259059885597, 1e-12);
  CD(convert(1.0, "W", "hp_metric"), 0.0013596216173039043, 1e-12);
  CD(convert(0.37, "hp_metric", "BTU/h"), 928.561585215767, 1e-12);
  CD(convert(0.37, "W", "hp_metric"), 0.0005030599984024446, 1e-12);
  CD(convert(1234.5, "hp_metric", "BTU/h"), 3098133.1809428767, 1e-12);
  CD(convert(1234.5, "W", "hp_metric"), 1.67845288656167, 1e-12);
  CD(convert(-2.5, "hp_metric", "W"), -1838.7468749999998, 1e-12);
  CD(convert(0.0, "hp_metric", "BTU/h"), 0.0, 1e-12);
  CD(convert(1.0, "BTU/h", "W"), 0.2930710701722222, 1e-12);
  CD(convert(1.0, "W", "BTU/h"), 3.4121416331279417, 1e-12);
  CD(convert(0.37, "BTU/h", "W"), 0.10843629596372223, 1e-12);
  CD(convert(0.37, "W", "BTU/h"), 1.2624924042573384, 1e-12);
  CD(convert(1234.5, "BTU/h", "W"), 361.7962361276083, 1e-12);
  CD(convert(1234.5, "W", "BTU/h"), 4212.288846096444, 1e-12);
  CD(convert(-2.5, "BTU/h", "W"), -0.7326776754305555, 1e-12);
  CD(convert(0.0, "BTU/h", "W"), 0.0, 1e-12);
  CD(convert(1.0, "Hz", "mHz"), 1000.0, 1e-12);
  CD(convert(1.0, "Hz", "Hz"), 1.0, 1e-12);
  CD(convert(0.37, "Hz", "mHz"), 370.0, 1e-12);
  CD(convert(0.37, "Hz", "Hz"), 0.37, 1e-12);
  CD(convert(1234.5, "Hz", "mHz"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Hz", "Hz"), 1234.5, 1e-12);
  CD(convert(-2.5, "Hz", "Hz"), -2.5, 1e-12);
  CD(convert(0.0, "Hz", "mHz"), 0.0, 1e-12);
  CD(convert(1.0, "mHz", "kHz"), 1e-06, 1e-12);
  CD(convert(1.0, "Hz", "mHz"), 1000.0, 1e-12);
  CD(convert(0.37, "mHz", "kHz"), 3.7e-07, 1e-12);
  CD(convert(0.37, "Hz", "mHz"), 370.0, 1e-12);
  CD(convert(1234.5, "mHz", "kHz"), 0.0012345, 1e-12);
  CD(convert(1234.5, "Hz", "mHz"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mHz", "Hz"), -0.0025, 1e-12);
  CD(convert(0.0, "mHz", "kHz"), 0.0, 1e-12);
  CD(convert(1.0, "kHz", "MHz"), 0.001, 1e-12);
  CD(convert(1.0, "Hz", "kHz"), 0.001, 1e-12);
  CD(convert(0.37, "kHz", "MHz"), 0.00037, 1e-12);
  CD(convert(0.37, "Hz", "kHz"), 0.00037, 1e-12);
  CD(convert(1234.5, "kHz", "MHz"), 1.2345, 1e-12);
  CD(convert(1234.5, "Hz", "kHz"), 1.2345, 1e-12);
  CD(convert(-2.5, "kHz", "Hz"), -2500.0, 1e-12);
  CD(convert(0.0, "kHz", "MHz"), 0.0, 1e-12);
  CD(convert(1.0, "MHz", "GHz"), 0.001, 1e-12);
  CD(convert(1.0, "Hz", "MHz"), 1e-06, 1e-12);
  CD(convert(0.37, "MHz", "GHz"), 0.00037, 1e-12);
  CD(convert(0.37, "Hz", "MHz"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MHz", "GHz"), 1.2345, 1e-12);
  CD(convert(1234.5, "Hz", "MHz"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MHz", "Hz"), -2500000.0, 1e-12);
  CD(convert(0.0, "MHz", "GHz"), 0.0, 1e-12);
  CD(convert(1.0, "GHz", "THz"), 0.001, 1e-12);
  CD(convert(1.0, "Hz", "GHz"), 1e-09, 1e-12);
  CD(convert(0.37, "GHz", "THz"), 0.00037, 1e-12);
  CD(convert(0.37, "Hz", "GHz"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GHz", "THz"), 1.2345, 1e-12);
  CD(convert(1234.5, "Hz", "GHz"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GHz", "Hz"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GHz", "THz"), 0.0, 1e-12);
  CD(convert(1.0, "THz", "rpm"), 60000000000000.0, 1e-12);
  CD(convert(1.0, "Hz", "THz"), 1e-12, 1e-12);
  CD(convert(0.37, "THz", "rpm"), 22200000000000.0, 1e-12);
  CD(convert(0.37, "Hz", "THz"), 3.7e-13, 1e-12);
  CD(convert(1234.5, "THz", "rpm"), 7.407e+16, 1e-12);
  CD(convert(1234.5, "Hz", "THz"), 1.2345e-09, 1e-12);
  CD(convert(-2.5, "THz", "Hz"), -2500000000000.0, 1e-12);
  CD(convert(0.0, "THz", "rpm"), 0.0, 1e-12);
  CD(convert(1.0, "rpm", "Hz"), 0.016666666666666666, 1e-12);
  CD(convert(1.0, "Hz", "rpm"), 60.0, 1e-12);
  CD(convert(0.37, "rpm", "Hz"), 0.006166666666666667, 1e-12);
  CD(convert(0.37, "Hz", "rpm"), 22.2, 1e-12);
  CD(convert(1234.5, "rpm", "Hz"), 20.575, 1e-12);
  CD(convert(1234.5, "Hz", "rpm"), 74070.0, 1e-12);
  CD(convert(-2.5, "rpm", "Hz"), -0.041666666666666664, 1e-12);
  CD(convert(0.0, "rpm", "Hz"), 0.0, 1e-12);
  CD(convert(1.0, "rad", "deg"), 57.29577951308232, 1e-12);
  CD(convert(1.0, "rad", "rad"), 1.0, 1e-12);
  CD(convert(0.37, "rad", "deg"), 21.199438419840458, 1e-12);
  CD(convert(0.37, "rad", "rad"), 0.37, 1e-12);
  CD(convert(1234.5, "rad", "deg"), 70731.63980890013, 1e-12);
  CD(convert(1234.5, "rad", "rad"), 1234.5, 1e-12);
  CD(convert(-2.5, "rad", "rad"), -2.5, 1e-12);
  CD(convert(0.0, "rad", "deg"), 0.0, 1e-12);
  CD(convert(1.0, "deg", "grad"), 1.111111111111111, 1e-12);
  CD(convert(1.0, "rad", "deg"), 57.29577951308232, 1e-12);
  CD(convert(0.37, "deg", "grad"), 0.4111111111111111, 1e-12);
  CD(convert(0.37, "rad", "deg"), 21.199438419840458, 1e-12);
  CD(convert(1234.5, "deg", "grad"), 1371.6666666666665, 1e-12);
  CD(convert(1234.5, "rad", "deg"), 70731.63980890013, 1e-12);
  CD(convert(-2.5, "deg", "rad"), -0.04363323129985824, 1e-12);
  CD(convert(0.0, "deg", "grad"), 0.0, 1e-12);
  CD(convert(1.0, "grad", "arcmin"), 54.00000000000001, 1e-12);
  CD(convert(1.0, "rad", "grad"), 63.66197723675813, 1e-12);
  CD(convert(0.37, "grad", "arcmin"), 19.98, 1e-12);
  CD(convert(0.37, "rad", "grad"), 23.55493157760051, 1e-12);
  CD(convert(1234.5, "grad", "arcmin"), 66663.00000000001, 1e-12);
  CD(convert(1234.5, "rad", "grad"), 78590.7108987779, 1e-12);
  CD(convert(-2.5, "grad", "rad"), -0.039269908169872414, 1e-12);
  CD(convert(0.0, "grad", "arcmin"), 0.0, 1e-12);
  CD(convert(1.0, "arcmin", "arcsec"), 60.0, 1e-12);
  CD(convert(1.0, "rad", "arcmin"), 3437.7467707849396, 1e-12);
  CD(convert(0.37, "arcmin", "arcsec"), 22.2, 1e-12);
  CD(convert(0.37, "rad", "arcmin"), 1271.9663051904276, 1e-12);
  CD(convert(1234.5, "arcmin", "arcsec"), 74070.0, 1e-12);
  CD(convert(1234.5, "rad", "arcmin"), 4243898.388534008, 1e-12);
  CD(convert(-2.5, "arcmin", "rad"), -0.000727220521664304, 1e-12);
  CD(convert(0.0, "arcmin", "arcsec"), 0.0, 1e-12);
  CD(convert(1.0, "arcsec", "turn"), 7.71604938271605e-07, 1e-12);
  CD(convert(1.0, "rad", "arcsec"), 206264.80624709636, 1e-12);
  CD(convert(0.37, "arcsec", "turn"), 2.854938271604938e-07, 1e-12);
  CD(convert(0.37, "rad", "arcsec"), 76317.97831142566, 1e-12);
  CD(convert(1234.5, "arcsec", "turn"), 0.0009525462962962964, 1e-12);
  CD(convert(1234.5, "rad", "arcsec"), 254633903.31204045, 1e-12);
  CD(convert(-2.5, "arcsec", "rad"), -1.21203420277384e-05, 1e-12);
  CD(convert(0.0, "arcsec", "turn"), 0.0, 1e-12);
  CD(convert(1.0, "turn", "rad"), 6.283185307179586, 1e-12);
  CD(convert(1.0, "rad", "turn"), 0.15915494309189535, 1e-12);
  CD(convert(0.37, "turn", "rad"), 2.324778563656447, 1e-12);
  CD(convert(0.37, "rad", "turn"), 0.058887328944001276, 1e-12);
  CD(convert(1234.5, "turn", "rad"), 7756.592261713199, 1e-12);
  CD(convert(1234.5, "rad", "turn"), 196.4767772469448, 1e-12);
  CD(convert(-2.5, "turn", "rad"), -15.707963267948966, 1e-12);
  CD(convert(0.0, "turn", "rad"), 0.0, 1e-12);
  CD(convert(1.0, "B", "kB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "B"), 1.0, 1e-12);
  CD(convert(0.37, "B", "kB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "B"), 0.37, 1e-12);
  CD(convert(1234.5, "B", "kB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "B"), 1234.5, 1e-12);
  CD(convert(-2.5, "B", "B"), -2.5, 1e-12);
  CD(convert(0.0, "B", "kB"), 0.0, 1e-12);
  CD(convert(1.0, "kB", "MB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "kB"), 0.001, 1e-12);
  CD(convert(0.37, "kB", "MB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "kB"), 0.00037, 1e-12);
  CD(convert(1234.5, "kB", "MB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "kB"), 1.2345, 1e-12);
  CD(convert(-2.5, "kB", "B"), -2500.0, 1e-12);
  CD(convert(0.0, "kB", "MB"), 0.0, 1e-12);
  CD(convert(1.0, "MB", "GB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "MB"), 1e-06, 1e-12);
  CD(convert(0.37, "MB", "GB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "MB"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MB", "GB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "MB"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MB", "B"), -2500000.0, 1e-12);
  CD(convert(0.0, "MB", "GB"), 0.0, 1e-12);
  CD(convert(1.0, "GB", "TB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "GB"), 1e-09, 1e-12);
  CD(convert(0.37, "GB", "TB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "GB"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GB", "TB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "GB"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GB", "B"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GB", "TB"), 0.0, 1e-12);
  CD(convert(1.0, "TB", "PB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "TB"), 1e-12, 1e-12);
  CD(convert(0.37, "TB", "PB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "TB"), 3.7e-13, 1e-12);
  CD(convert(1234.5, "TB", "PB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "TB"), 1.2345e-09, 1e-12);
  CD(convert(-2.5, "TB", "B"), -2500000000000.0, 1e-12);
  CD(convert(0.0, "TB", "PB"), 0.0, 1e-12);
  CD(convert(1.0, "PB", "EB"), 0.001, 1e-12);
  CD(convert(1.0, "B", "PB"), 1e-15, 1e-12);
  CD(convert(0.37, "PB", "EB"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "PB"), 3.7e-16, 1e-12);
  CD(convert(1234.5, "PB", "EB"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "PB"), 1.2345e-12, 1e-12);
  CD(convert(-2.5, "PB", "B"), -2500000000000000.0, 1e-12);
  CD(convert(0.0, "PB", "EB"), 0.0, 1e-12);
  CD(convert(1.0, "EB", "KiB"), 976562500000000.0, 1e-12);
  CD(convert(1.0, "B", "EB"), 1e-18, 1e-12);
  CD(convert(0.37, "EB", "KiB"), 361328125000000.0, 1e-12);
  CD(convert(0.37, "B", "EB"), 3.7e-19, 1e-12);
  CD(convert(1234.5, "EB", "KiB"), 1.20556640625e+18, 1e-12);
  CD(convert(1234.5, "B", "EB"), 1.2345e-15, 1e-12);
  CD(convert(-2.5, "EB", "B"), -2.5e+18, 1e-12);
  CD(convert(0.0, "EB", "KiB"), 0.0, 1e-12);
  CD(convert(1.0, "KiB", "MiB"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "KiB"), 0.0009765625, 1e-12);
  CD(convert(0.37, "KiB", "MiB"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "KiB"), 0.000361328125, 1e-12);
  CD(convert(1234.5, "KiB", "MiB"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "KiB"), 1.20556640625, 1e-12);
  CD(convert(-2.5, "KiB", "B"), -2560.0, 1e-12);
  CD(convert(0.0, "KiB", "MiB"), 0.0, 1e-12);
  CD(convert(1.0, "MiB", "GiB"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "MiB"), 9.5367431640625e-07, 1e-12);
  CD(convert(0.37, "MiB", "GiB"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "MiB"), 3.528594970703125e-07, 1e-12);
  CD(convert(1234.5, "MiB", "GiB"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "MiB"), 0.0011773109436035156, 1e-12);
  CD(convert(-2.5, "MiB", "B"), -2621440.0, 1e-12);
  CD(convert(0.0, "MiB", "GiB"), 0.0, 1e-12);
  CD(convert(1.0, "GiB", "TiB"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "GiB"), 9.313225746154785e-10, 1e-12);
  CD(convert(0.37, "GiB", "TiB"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "GiB"), 3.4458935260772705e-10, 1e-12);
  CD(convert(1234.5, "GiB", "TiB"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "GiB"), 1.1497177183628082e-06, 1e-12);
  CD(convert(-2.5, "GiB", "B"), -2684354560.0, 1e-12);
  CD(convert(0.0, "GiB", "TiB"), 0.0, 1e-12);
  CD(convert(1.0, "TiB", "PiB"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "TiB"), 9.094947017729282e-13, 1e-12);
  CD(convert(0.37, "TiB", "PiB"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "TiB"), 3.3651303965598344e-13, 1e-12);
  CD(convert(1234.5, "TiB", "PiB"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "TiB"), 1.12277120933868e-09, 1e-12);
  CD(convert(-2.5, "TiB", "B"), -2748779069440.0, 1e-12);
  CD(convert(0.0, "TiB", "PiB"), 0.0, 1e-12);
  CD(convert(1.0, "PiB", "EiB"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "PiB"), 8.881784197001252e-16, 1e-12);
  CD(convert(0.37, "PiB", "EiB"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "PiB"), 3.2862601528904633e-16, 1e-12);
  CD(convert(1234.5, "PiB", "EiB"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "PiB"), 1.0964562591198046e-12, 1e-12);
  CD(convert(-2.5, "PiB", "B"), -2814749767106560.0, 1e-12);
  CD(convert(0.0, "PiB", "EiB"), 0.0, 1e-12);
  CD(convert(1.0, "EiB", "bit"), 9.223372036854776e+18, 1e-12);
  CD(convert(1.0, "B", "EiB"), 8.673617379884035e-19, 1e-12);
  CD(convert(0.37, "EiB", "bit"), 3.412647653636267e+18, 1e-12);
  CD(convert(0.37, "B", "EiB"), 3.209238430557093e-19, 1e-12);
  CD(convert(1234.5, "EiB", "bit"), 1.138625277949722e+22, 1e-12);
  CD(convert(1234.5, "B", "EiB"), 1.0707580655466842e-15, 1e-12);
  CD(convert(-2.5, "EiB", "B"), -2.8823037615171174e+18, 1e-12);
  CD(convert(0.0, "EiB", "bit"), 0.0, 1e-12);
  CD(convert(1.0, "bit", "kbit"), 0.001, 1e-12);
  CD(convert(1.0, "B", "bit"), 8.0, 1e-12);
  CD(convert(0.37, "bit", "kbit"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "bit"), 2.96, 1e-12);
  CD(convert(1234.5, "bit", "kbit"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "bit"), 9876.0, 1e-12);
  CD(convert(-2.5, "bit", "B"), -0.3125, 1e-12);
  CD(convert(0.0, "bit", "kbit"), 0.0, 1e-12);
  CD(convert(1.0, "kbit", "Mbit"), 0.001, 1e-12);
  CD(convert(1.0, "B", "kbit"), 0.008, 1e-12);
  CD(convert(0.37, "kbit", "Mbit"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "kbit"), 0.00296, 1e-12);
  CD(convert(1234.5, "kbit", "Mbit"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "kbit"), 9.876, 1e-12);
  CD(convert(-2.5, "kbit", "B"), -312.5, 1e-12);
  CD(convert(0.0, "kbit", "Mbit"), 0.0, 1e-12);
  CD(convert(1.0, "Mbit", "Gbit"), 0.001, 1e-12);
  CD(convert(1.0, "B", "Mbit"), 8e-06, 1e-12);
  CD(convert(0.37, "Mbit", "Gbit"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "Mbit"), 2.96e-06, 1e-12);
  CD(convert(1234.5, "Mbit", "Gbit"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "Mbit"), 0.009876, 1e-12);
  CD(convert(-2.5, "Mbit", "B"), -312500.0, 1e-12);
  CD(convert(0.0, "Mbit", "Gbit"), 0.0, 1e-12);
  CD(convert(1.0, "Gbit", "Tbit"), 0.001, 1e-12);
  CD(convert(1.0, "B", "Gbit"), 8e-09, 1e-12);
  CD(convert(0.37, "Gbit", "Tbit"), 0.00037, 1e-12);
  CD(convert(0.37, "B", "Gbit"), 2.96e-09, 1e-12);
  CD(convert(1234.5, "Gbit", "Tbit"), 1.2345, 1e-12);
  CD(convert(1234.5, "B", "Gbit"), 9.876e-06, 1e-12);
  CD(convert(-2.5, "Gbit", "B"), -312500000.0, 1e-12);
  CD(convert(0.0, "Gbit", "Tbit"), 0.0, 1e-12);
  CD(convert(1.0, "Tbit", "Kibit"), 976562500.0, 1e-12);
  CD(convert(1.0, "B", "Tbit"), 8e-12, 1e-12);
  CD(convert(0.37, "Tbit", "Kibit"), 361328125.0, 1e-12);
  CD(convert(0.37, "B", "Tbit"), 2.96e-12, 1e-12);
  CD(convert(1234.5, "Tbit", "Kibit"), 1205566406250.0, 1e-12);
  CD(convert(1234.5, "B", "Tbit"), 9.876e-09, 1e-12);
  CD(convert(-2.5, "Tbit", "B"), -312500000000.0, 1e-12);
  CD(convert(0.0, "Tbit", "Kibit"), 0.0, 1e-12);
  CD(convert(1.0, "Kibit", "Mibit"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "Kibit"), 0.0078125, 1e-12);
  CD(convert(0.37, "Kibit", "Mibit"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "Kibit"), 0.002890625, 1e-12);
  CD(convert(1234.5, "Kibit", "Mibit"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "Kibit"), 9.64453125, 1e-12);
  CD(convert(-2.5, "Kibit", "B"), -320.0, 1e-12);
  CD(convert(0.0, "Kibit", "Mibit"), 0.0, 1e-12);
  CD(convert(1.0, "Mibit", "Gibit"), 0.0009765625, 1e-12);
  CD(convert(1.0, "B", "Mibit"), 7.62939453125e-06, 1e-12);
  CD(convert(0.37, "Mibit", "Gibit"), 0.000361328125, 1e-12);
  CD(convert(0.37, "B", "Mibit"), 2.8228759765625e-06, 1e-12);
  CD(convert(1234.5, "Mibit", "Gibit"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "B", "Mibit"), 0.009418487548828125, 1e-12);
  CD(convert(-2.5, "Mibit", "B"), -327680.0, 1e-12);
  CD(convert(0.0, "Mibit", "Gibit"), 0.0, 1e-12);
  CD(convert(1.0, "Gibit", "B"), 134217728.0, 1e-12);
  CD(convert(1.0, "B", "Gibit"), 7.450580596923828e-09, 1e-12);
  CD(convert(0.37, "Gibit", "B"), 49660559.36, 1e-12);
  CD(convert(0.37, "B", "Gibit"), 2.7567148208618164e-09, 1e-12);
  CD(convert(1234.5, "Gibit", "B"), 165691785216.0, 1e-12);
  CD(convert(1234.5, "B", "Gibit"), 9.197741746902466e-06, 1e-12);
  CD(convert(-2.5, "Gibit", "B"), -335544320.0, 1e-12);
  CD(convert(0.0, "Gibit", "B"), 0.0, 1e-12);
  CD(convert(1.0, "bit/s", "kbit/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "bit/s"), 1.0, 1e-12);
  CD(convert(0.37, "bit/s", "kbit/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "bit/s"), 0.37, 1e-12);
  CD(convert(1234.5, "bit/s", "kbit/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "bit/s"), 1234.5, 1e-12);
  CD(convert(-2.5, "bit/s", "bit/s"), -2.5, 1e-12);
  CD(convert(0.0, "bit/s", "kbit/s"), 0.0, 1e-12);
  CD(convert(1.0, "kbit/s", "Mbit/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "kbit/s"), 0.001, 1e-12);
  CD(convert(0.37, "kbit/s", "Mbit/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "kbit/s"), 0.00037, 1e-12);
  CD(convert(1234.5, "kbit/s", "Mbit/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "kbit/s"), 1.2345, 1e-12);
  CD(convert(-2.5, "kbit/s", "bit/s"), -2500.0, 1e-12);
  CD(convert(0.0, "kbit/s", "Mbit/s"), 0.0, 1e-12);
  CD(convert(1.0, "Mbit/s", "Gbit/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "Mbit/s"), 1e-06, 1e-12);
  CD(convert(0.37, "Mbit/s", "Gbit/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "Mbit/s"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "Mbit/s", "Gbit/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "Mbit/s"), 0.0012345, 1e-12);
  CD(convert(-2.5, "Mbit/s", "bit/s"), -2500000.0, 1e-12);
  CD(convert(0.0, "Mbit/s", "Gbit/s"), 0.0, 1e-12);
  CD(convert(1.0, "Gbit/s", "Tbit/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "Gbit/s"), 1e-09, 1e-12);
  CD(convert(0.37, "Gbit/s", "Tbit/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "Gbit/s"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "Gbit/s", "Tbit/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "Gbit/s"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "Gbit/s", "bit/s"), -2500000000.0, 1e-12);
  CD(convert(0.0, "Gbit/s", "Tbit/s"), 0.0, 1e-12);
  CD(convert(1.0, "Tbit/s", "B/s"), 125000000000.0, 1e-12);
  CD(convert(1.0, "bit/s", "Tbit/s"), 1e-12, 1e-12);
  CD(convert(0.37, "Tbit/s", "B/s"), 46250000000.0, 1e-12);
  CD(convert(0.37, "bit/s", "Tbit/s"), 3.7e-13, 1e-12);
  CD(convert(1234.5, "Tbit/s", "B/s"), 154312500000000.0, 1e-12);
  CD(convert(1234.5, "bit/s", "Tbit/s"), 1.2345e-09, 1e-12);
  CD(convert(-2.5, "Tbit/s", "bit/s"), -2500000000000.0, 1e-12);
  CD(convert(0.0, "Tbit/s", "B/s"), 0.0, 1e-12);
  CD(convert(1.0, "B/s", "kB/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "B/s"), 0.125, 1e-12);
  CD(convert(0.37, "B/s", "kB/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "B/s"), 0.04625, 1e-12);
  CD(convert(1234.5, "B/s", "kB/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "B/s"), 154.3125, 1e-12);
  CD(convert(-2.5, "B/s", "bit/s"), -20.0, 1e-12);
  CD(convert(0.0, "B/s", "kB/s"), 0.0, 1e-12);
  CD(convert(1.0, "kB/s", "MB/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "kB/s"), 0.000125, 1e-12);
  CD(convert(0.37, "kB/s", "MB/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "kB/s"), 4.625e-05, 1e-12);
  CD(convert(1234.5, "kB/s", "MB/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "kB/s"), 0.1543125, 1e-12);
  CD(convert(-2.5, "kB/s", "bit/s"), -20000.0, 1e-12);
  CD(convert(0.0, "kB/s", "MB/s"), 0.0, 1e-12);
  CD(convert(1.0, "MB/s", "GB/s"), 0.001, 1e-12);
  CD(convert(1.0, "bit/s", "MB/s"), 1.25e-07, 1e-12);
  CD(convert(0.37, "MB/s", "GB/s"), 0.00037, 1e-12);
  CD(convert(0.37, "bit/s", "MB/s"), 4.625e-08, 1e-12);
  CD(convert(1234.5, "MB/s", "GB/s"), 1.2345, 1e-12);
  CD(convert(1234.5, "bit/s", "MB/s"), 0.0001543125, 1e-12);
  CD(convert(-2.5, "MB/s", "bit/s"), -20000000.0, 1e-12);
  CD(convert(0.0, "MB/s", "GB/s"), 0.0, 1e-12);
  CD(convert(1.0, "GB/s", "KiB/s"), 976562.5, 1e-12);
  CD(convert(1.0, "bit/s", "GB/s"), 1.25e-10, 1e-12);
  CD(convert(0.37, "GB/s", "KiB/s"), 361328.125, 1e-12);
  CD(convert(0.37, "bit/s", "GB/s"), 4.625e-11, 1e-12);
  CD(convert(1234.5, "GB/s", "KiB/s"), 1205566406.25, 1e-12);
  CD(convert(1234.5, "bit/s", "GB/s"), 1.543125e-07, 1e-12);
  CD(convert(-2.5, "GB/s", "bit/s"), -20000000000.0, 1e-12);
  CD(convert(0.0, "GB/s", "KiB/s"), 0.0, 1e-12);
  CD(convert(1.0, "KiB/s", "MiB/s"), 0.0009765625, 1e-12);
  CD(convert(1.0, "bit/s", "KiB/s"), 0.0001220703125, 1e-12);
  CD(convert(0.37, "KiB/s", "MiB/s"), 0.000361328125, 1e-12);
  CD(convert(0.37, "bit/s", "KiB/s"), 4.5166015625e-05, 1e-12);
  CD(convert(1234.5, "KiB/s", "MiB/s"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "bit/s", "KiB/s"), 0.15069580078125, 1e-12);
  CD(convert(-2.5, "KiB/s", "bit/s"), -20480.0, 1e-12);
  CD(convert(0.0, "KiB/s", "MiB/s"), 0.0, 1e-12);
  CD(convert(1.0, "MiB/s", "GiB/s"), 0.0009765625, 1e-12);
  CD(convert(1.0, "bit/s", "MiB/s"), 1.1920928955078125e-07, 1e-12);
  CD(convert(0.37, "MiB/s", "GiB/s"), 0.000361328125, 1e-12);
  CD(convert(0.37, "bit/s", "MiB/s"), 4.410743713378906e-08, 1e-12);
  CD(convert(1234.5, "MiB/s", "GiB/s"), 1.20556640625, 1e-12);
  CD(convert(1234.5, "bit/s", "MiB/s"), 0.00014716386795043945, 1e-12);
  CD(convert(-2.5, "MiB/s", "bit/s"), -20971520.0, 1e-12);
  CD(convert(0.0, "MiB/s", "GiB/s"), 0.0, 1e-12);
  CD(convert(1.0, "GiB/s", "bit/s"), 8589934592.0, 1e-12);
  CD(convert(1.0, "bit/s", "GiB/s"), 1.1641532182693481e-10, 1e-12);
  CD(convert(0.37, "GiB/s", "bit/s"), 3178275799.04, 1e-12);
  CD(convert(0.37, "bit/s", "GiB/s"), 4.307366907596588e-11, 1e-12);
  CD(convert(1234.5, "GiB/s", "bit/s"), 10604274253824.0, 1e-12);
  CD(convert(1234.5, "bit/s", "GiB/s"), 1.4371471479535103e-07, 1e-12);
  CD(convert(-2.5, "GiB/s", "bit/s"), -21474836480.0, 1e-12);
  CD(convert(0.0, "GiB/s", "bit/s"), 0.0, 1e-12);
  CD(convert(1.0, "kg/m3", "g/cm3"), 0.001, 1e-12);
  CD(convert(1.0, "kg/m3", "kg/m3"), 1.0, 1e-12);
  CD(convert(0.37, "kg/m3", "g/cm3"), 0.00037, 1e-12);
  CD(convert(0.37, "kg/m3", "kg/m3"), 0.37, 1e-12);
  CD(convert(1234.5, "kg/m3", "g/cm3"), 1.2345, 1e-12);
  CD(convert(1234.5, "kg/m3", "kg/m3"), 1234.5, 1e-12);
  CD(convert(-2.5, "kg/m3", "kg/m3"), -2.5, 1e-12);
  CD(convert(0.0, "kg/m3", "g/cm3"), 0.0, 1e-12);
  CD(convert(1.0, "g/cm3", "g/ml"), 1.0, 1e-12);
  CD(convert(1.0, "kg/m3", "g/cm3"), 0.001, 1e-12);
  CD(convert(0.37, "g/cm3", "g/ml"), 0.37, 1e-12);
  CD(convert(0.37, "kg/m3", "g/cm3"), 0.00037, 1e-12);
  CD(convert(1234.5, "g/cm3", "g/ml"), 1234.5, 1e-12);
  CD(convert(1234.5, "kg/m3", "g/cm3"), 1.2345, 1e-12);
  CD(convert(-2.5, "g/cm3", "kg/m3"), -2500.0, 1e-12);
  CD(convert(0.0, "g/cm3", "g/ml"), 0.0, 1e-12);
  CD(convert(1.0, "g/ml", "kg/l"), 1.0, 1e-12);
  CD(convert(1.0, "kg/m3", "g/ml"), 0.001, 1e-12);
  CD(convert(0.37, "g/ml", "kg/l"), 0.37, 1e-12);
  CD(convert(0.37, "kg/m3", "g/ml"), 0.00037, 1e-12);
  CD(convert(1234.5, "g/ml", "kg/l"), 1234.5, 1e-12);
  CD(convert(1234.5, "kg/m3", "g/ml"), 1.2345, 1e-12);
  CD(convert(-2.5, "g/ml", "kg/m3"), -2500.0, 1e-12);
  CD(convert(0.0, "g/ml", "kg/l"), 0.0, 1e-12);
  CD(convert(1.0, "kg/l", "g/l"), 1000.0, 1e-12);
  CD(convert(1.0, "kg/m3", "kg/l"), 0.001, 1e-12);
  CD(convert(0.37, "kg/l", "g/l"), 370.0, 1e-12);
  CD(convert(0.37, "kg/m3", "kg/l"), 0.00037, 1e-12);
  CD(convert(1234.5, "kg/l", "g/l"), 1234500.0, 1e-12);
  CD(convert(1234.5, "kg/m3", "kg/l"), 1.2345, 1e-12);
  CD(convert(-2.5, "kg/l", "kg/m3"), -2500.0, 1e-12);
  CD(convert(0.0, "kg/l", "g/l"), 0.0, 1e-12);
  CD(convert(1.0, "g/l", "lb/ft3"), 0.062427960576144616, 1e-12);
  CD(convert(1.0, "kg/m3", "g/l"), 1.0, 1e-12);
  CD(convert(0.37, "g/l", "lb/ft3"), 0.02309834541317351, 1e-12);
  CD(convert(0.37, "kg/m3", "g/l"), 0.37, 1e-12);
  CD(convert(1234.5, "g/l", "lb/ft3"), 77.06731733125054, 1e-12);
  CD(convert(1234.5, "kg/m3", "g/l"), 1234.5, 1e-12);
  CD(convert(-2.5, "g/l", "kg/m3"), -2.5, 1e-12);
  CD(convert(0.0, "g/l", "lb/ft3"), 0.0, 1e-12);
  CD(convert(1.0, "lb/ft3", "lb/in3"), 0.0005787037037037037, 1e-12);
  CD(convert(1.0, "kg/m3", "lb/ft3"), 0.062427960576144616, 1e-12);
  CD(convert(0.37, "lb/ft3", "lb/in3"), 0.00021412037037037032, 1e-12);
  CD(convert(0.37, "kg/m3", "lb/ft3"), 0.02309834541317351, 1e-12);
  CD(convert(1234.5, "lb/ft3", "lb/in3"), 0.7144097222222221, 1e-12);
  CD(convert(1234.5, "kg/m3", "lb/ft3"), 77.06731733125054, 1e-12);
  CD(convert(-2.5, "lb/ft3", "kg/m3"), -40.04615843490035, 1e-12);
  CD(convert(0.0, "lb/ft3", "lb/in3"), 0.0, 1e-12);
  CD(convert(1.0, "lb/in3", "lb/gal"), 231.0, 1e-12);
  CD(convert(1.0, "kg/m3", "lb/in3"), 3.612729200008369e-05, 1e-12);
  CD(convert(0.37, "lb/in3", "lb/gal"), 85.47000000000001, 1e-12);
  CD(convert(0.37, "kg/m3", "lb/in3"), 1.3367098040030964e-05, 1e-12);
  CD(convert(1234.5, "lb/in3", "lb/gal"), 285169.5, 1e-12);
  CD(convert(1234.5, "kg/m3", "lb/in3"), 0.044599141974103314, 1e-12);
  CD(convert(-2.5, "lb/in3", "kg/m3"), -69199.76177550781, 1e-12);
  CD(convert(0.0, "lb/in3", "lb/gal"), 0.0, 1e-12);
  CD(convert(1.0, "lb/gal", "kg/m3"), 119.82642731689663, 1e-12);
  CD(convert(1.0, "kg/m3", "lb/gal"), 0.008345404452019332, 1e-12);
  CD(convert(0.37, "lb/gal", "kg/m3"), 44.33577810725175, 1e-12);
  CD(convert(0.37, "kg/m3", "lb/gal"), 0.0030877996472471526, 1e-12);
  CD(convert(1234.5, "lb/gal", "kg/m3"), 147925.7245227089, 1e-12);
  CD(convert(1234.5, "kg/m3", "lb/gal"), 10.302401796017865, 1e-12);
  CD(convert(-2.5, "lb/gal", "kg/m3"), -299.56606829224154, 1e-12);
  CD(convert(0.0, "lb/gal", "kg/m3"), 0.0, 1e-12);
  CD(convert(1.0, "Nm", "kgfm"), 0.10197162129779283, 1e-12);
  CD(convert(1.0, "Nm", "Nm"), 1.0, 1e-12);
  CD(convert(0.37, "Nm", "kgfm"), 0.03772949988018335, 1e-12);
  CD(convert(0.37, "Nm", "Nm"), 0.37, 1e-12);
  CD(convert(1234.5, "Nm", "kgfm"), 125.88396649212525, 1e-12);
  CD(convert(1234.5, "Nm", "Nm"), 1234.5, 1e-12);
  CD(convert(-2.5, "Nm", "Nm"), -2.5, 1e-12);
  CD(convert(0.0, "Nm", "kgfm"), 0.0, 1e-12);
  CD(convert(1.0, "kgfm", "lbfft"), 7.233013851209895, 1e-12);
  CD(convert(1.0, "Nm", "kgfm"), 0.10197162129779283, 1e-12);
  CD(convert(0.37, "kgfm", "lbfft"), 2.676215124947661, 1e-12);
  CD(convert(0.37, "Nm", "kgfm"), 0.03772949988018335, 1e-12);
  CD(convert(1234.5, "kgfm", "lbfft"), 8929.155599318616, 1e-12);
  CD(convert(1234.5, "Nm", "kgfm"), 125.88396649212525, 1e-12);
  CD(convert(-2.5, "kgfm", "Nm"), -24.516624999999998, 1e-12);
  CD(convert(0.0, "kgfm", "lbfft"), 0.0, 1e-12);
  CD(convert(1.0, "lbfft", "lbfin"), 12.0, 1e-12);
  CD(convert(1.0, "Nm", "lbfft"), 0.7375621492772655, 1e-12);
  CD(convert(0.37, "lbfft", "lbfin"), 4.44, 1e-12);
  CD(convert(0.37, "Nm", "lbfft"), 0.27289799523258823, 1e-12);
  CD(convert(1234.5, "lbfft", "lbfin"), 14814.0, 1e-12);
  CD(convert(1234.5, "Nm", "lbfft"), 910.5204732827842, 1e-12);
  CD(convert(-2.5, "lbfft", "Nm"), -3.3895448708285003, 1e-12);
  CD(convert(0.0, "lbfft", "lbfin"), 0.0, 1e-12);
  CD(convert(1.0, "lbfin", "dyncm"), 1129848.290276167, 1e-12);
  CD(convert(1.0, "Nm", "lbfin"), 8.850745791327185, 1e-12);
  CD(convert(0.37, "lbfin", "dyncm"), 418043.8674021817, 1e-12);
  CD(convert(0.37, "Nm", "lbfin"), 3.2747759427910585, 1e-12);
  CD(convert(1234.5, "lbfin", "dyncm"), 1394797714.3459282, 1e-12);
  CD(convert(1234.5, "Nm", "lbfin"), 10926.24567939341, 1e-12);
  CD(convert(-2.5, "lbfin", "Nm"), -0.2824620725690417, 1e-12);
  CD(convert(0.0, "lbfin", "dyncm"), 0.0, 1e-12);
  CD(convert(1.0, "dyncm", "Nm"), 1e-07, 1e-12);
  CD(convert(1.0, "Nm", "dyncm"), 10000000.0, 1e-12);
  CD(convert(0.37, "dyncm", "Nm"), 3.7e-08, 1e-12);
  CD(convert(0.37, "Nm", "dyncm"), 3700000.0, 1e-12);
  CD(convert(1234.5, "dyncm", "Nm"), 0.00012345, 1e-12);
  CD(convert(1234.5, "Nm", "dyncm"), 12345000000.0, 1e-12);
  CD(convert(-2.5, "dyncm", "Nm"), -2.5e-07, 1e-12);
  CD(convert(0.0, "dyncm", "Nm"), 0.0, 1e-12);
  CD(convert(1.0, "lx", "klx"), 0.001, 1e-12);
  CD(convert(1.0, "lx", "lx"), 1.0, 1e-12);
  CD(convert(0.37, "lx", "klx"), 0.00037, 1e-12);
  CD(convert(0.37, "lx", "lx"), 0.37, 1e-12);
  CD(convert(1234.5, "lx", "klx"), 1.2345, 1e-12);
  CD(convert(1234.5, "lx", "lx"), 1234.5, 1e-12);
  CD(convert(-2.5, "lx", "lx"), -2.5, 1e-12);
  CD(convert(0.0, "lx", "klx"), 0.0, 1e-12);
  CD(convert(1.0, "klx", "fc"), 92.90304, 1e-12);
  CD(convert(1.0, "lx", "klx"), 0.001, 1e-12);
  CD(convert(0.37, "klx", "fc"), 34.374124800000004, 1e-12);
  CD(convert(0.37, "lx", "klx"), 0.00037, 1e-12);
  CD(convert(1234.5, "klx", "fc"), 114688.80288, 1e-12);
  CD(convert(1234.5, "lx", "klx"), 1.2345, 1e-12);
  CD(convert(-2.5, "klx", "lx"), -2500.0, 1e-12);
  CD(convert(0.0, "klx", "fc"), 0.0, 1e-12);
  CD(convert(1.0, "fc", "phot"), 0.0010763910416709721, 1e-12);
  CD(convert(1.0, "lx", "fc"), 0.09290304, 1e-12);
  CD(convert(0.37, "fc", "phot"), 0.0003982646854182597, 1e-12);
  CD(convert(0.37, "lx", "fc"), 0.0343741248, 1e-12);
  CD(convert(1234.5, "fc", "phot"), 1.3288047409428152, 1e-12);
  CD(convert(1234.5, "lx", "fc"), 114.68880288, 1e-12);
  CD(convert(-2.5, "fc", "lx"), -26.909776041774304, 1e-12);
  CD(convert(0.0, "fc", "phot"), 0.0, 1e-12);
  CD(convert(1.0, "phot", "lx"), 10000.0, 1e-12);
  CD(convert(1.0, "lx", "phot"), 0.0001, 1e-12);
  CD(convert(0.37, "phot", "lx"), 3700.0, 1e-12);
  CD(convert(0.37, "lx", "phot"), 3.7e-05, 1e-12);
  CD(convert(1234.5, "phot", "lx"), 12345000.0, 1e-12);
  CD(convert(1234.5, "lx", "phot"), 0.12345, 1e-12);
  CD(convert(-2.5, "phot", "lx"), -25000.0, 1e-12);
  CD(convert(0.0, "phot", "lx"), 0.0, 1e-12);
  CD(convert(1.0, "Gy", "mGy"), 1000.0, 1e-12);
  CD(convert(1.0, "Gy", "Gy"), 1.0, 1e-12);
  CD(convert(0.37, "Gy", "mGy"), 370.0, 1e-12);
  CD(convert(0.37, "Gy", "Gy"), 0.37, 1e-12);
  CD(convert(1234.5, "Gy", "mGy"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Gy", "Gy"), 1234.5, 1e-12);
  CD(convert(-2.5, "Gy", "Gy"), -2.5, 1e-12);
  CD(convert(0.0, "Gy", "mGy"), 0.0, 1e-12);
  CD(convert(1.0, "mGy", "rad_dose"), 0.1, 1e-12);
  CD(convert(1.0, "Gy", "mGy"), 1000.0, 1e-12);
  CD(convert(0.37, "mGy", "rad_dose"), 0.037, 1e-12);
  CD(convert(0.37, "Gy", "mGy"), 370.0, 1e-12);
  CD(convert(1234.5, "mGy", "rad_dose"), 123.44999999999999, 1e-12);
  CD(convert(1234.5, "Gy", "mGy"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mGy", "Gy"), -0.0025, 1e-12);
  CD(convert(0.0, "mGy", "rad_dose"), 0.0, 1e-12);
  CD(convert(1.0, "rad_dose", "Gy"), 0.01, 1e-12);
  CD(convert(1.0, "Gy", "rad_dose"), 100.0, 1e-12);
  CD(convert(0.37, "rad_dose", "Gy"), 0.0037, 1e-12);
  CD(convert(0.37, "Gy", "rad_dose"), 37.0, 1e-12);
  CD(convert(1234.5, "rad_dose", "Gy"), 12.345, 1e-12);
  CD(convert(1234.5, "Gy", "rad_dose"), 123450.0, 1e-12);
  CD(convert(-2.5, "rad_dose", "Gy"), -0.025, 1e-12);
  CD(convert(0.0, "rad_dose", "Gy"), 0.0, 1e-12);
  CD(convert(1.0, "Sv", "mSv"), 1000.0, 1e-12);
  CD(convert(1.0, "Sv", "Sv"), 1.0, 1e-12);
  CD(convert(0.37, "Sv", "mSv"), 370.0, 1e-12);
  CD(convert(0.37, "Sv", "Sv"), 0.37, 1e-12);
  CD(convert(1234.5, "Sv", "mSv"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Sv", "Sv"), 1234.5, 1e-12);
  CD(convert(-2.5, "Sv", "Sv"), -2.5, 1e-12);
  CD(convert(0.0, "Sv", "mSv"), 0.0, 1e-12);
  CD(convert(1.0, "mSv", "uSv"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "Sv", "mSv"), 1000.0, 1e-12);
  CD(convert(0.37, "mSv", "uSv"), 370.0, 1e-12);
  CD(convert(0.37, "Sv", "mSv"), 370.0, 1e-12);
  CD(convert(1234.5, "mSv", "uSv"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Sv", "mSv"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mSv", "Sv"), -0.0025, 1e-12);
  CD(convert(0.0, "mSv", "uSv"), 0.0, 1e-12);
  CD(convert(1.0, "uSv", "rem"), 9.999999999999999e-05, 1e-12);
  CD(convert(1.0, "Sv", "uSv"), 1000000.0, 1e-12);
  CD(convert(0.37, "uSv", "rem"), 3.7e-05, 1e-12);
  CD(convert(0.37, "Sv", "uSv"), 370000.0, 1e-12);
  CD(convert(1234.5, "uSv", "rem"), 0.12344999999999999, 1e-12);
  CD(convert(1234.5, "Sv", "uSv"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uSv", "Sv"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uSv", "rem"), 0.0, 1e-12);
  CD(convert(1.0, "rem", "Sv"), 0.01, 1e-12);
  CD(convert(1.0, "Sv", "rem"), 100.0, 1e-12);
  CD(convert(0.37, "rem", "Sv"), 0.0037, 1e-12);
  CD(convert(0.37, "Sv", "rem"), 37.0, 1e-12);
  CD(convert(1234.5, "rem", "Sv"), 12.345, 1e-12);
  CD(convert(1234.5, "Sv", "rem"), 123450.0, 1e-12);
  CD(convert(-2.5, "rem", "Sv"), -0.025, 1e-12);
  CD(convert(0.0, "rem", "Sv"), 0.0, 1e-12);
  CD(convert(1.0, "Bq", "kBq"), 0.001, 1e-12);
  CD(convert(1.0, "Bq", "Bq"), 1.0, 1e-12);
  CD(convert(0.37, "Bq", "kBq"), 0.00037, 1e-12);
  CD(convert(0.37, "Bq", "Bq"), 0.37, 1e-12);
  CD(convert(1234.5, "Bq", "kBq"), 1.2345, 1e-12);
  CD(convert(1234.5, "Bq", "Bq"), 1234.5, 1e-12);
  CD(convert(-2.5, "Bq", "Bq"), -2.5, 1e-12);
  CD(convert(0.0, "Bq", "kBq"), 0.0, 1e-12);
  CD(convert(1.0, "kBq", "MBq"), 0.001, 1e-12);
  CD(convert(1.0, "Bq", "kBq"), 0.001, 1e-12);
  CD(convert(0.37, "kBq", "MBq"), 0.00037, 1e-12);
  CD(convert(0.37, "Bq", "kBq"), 0.00037, 1e-12);
  CD(convert(1234.5, "kBq", "MBq"), 1.2345, 1e-12);
  CD(convert(1234.5, "Bq", "kBq"), 1.2345, 1e-12);
  CD(convert(-2.5, "kBq", "Bq"), -2500.0, 1e-12);
  CD(convert(0.0, "kBq", "MBq"), 0.0, 1e-12);
  CD(convert(1.0, "MBq", "GBq"), 0.001, 1e-12);
  CD(convert(1.0, "Bq", "MBq"), 1e-06, 1e-12);
  CD(convert(0.37, "MBq", "GBq"), 0.00037, 1e-12);
  CD(convert(0.37, "Bq", "MBq"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MBq", "GBq"), 1.2345, 1e-12);
  CD(convert(1234.5, "Bq", "MBq"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MBq", "Bq"), -2500000.0, 1e-12);
  CD(convert(0.0, "MBq", "GBq"), 0.0, 1e-12);
  CD(convert(1.0, "GBq", "Ci"), 0.02702702702702703, 1e-12);
  CD(convert(1.0, "Bq", "GBq"), 1e-09, 1e-12);
  CD(convert(0.37, "GBq", "Ci"), 0.01, 1e-12);
  CD(convert(0.37, "Bq", "GBq"), 3.7e-10, 1e-12);
  CD(convert(1234.5, "GBq", "Ci"), 33.36486486486486, 1e-12);
  CD(convert(1234.5, "Bq", "GBq"), 1.2345e-06, 1e-12);
  CD(convert(-2.5, "GBq", "Bq"), -2500000000.0, 1e-12);
  CD(convert(0.0, "GBq", "Ci"), 0.0, 1e-12);
  CD(convert(1.0, "Ci", "mCi"), 1000.0, 1e-12);
  CD(convert(1.0, "Bq", "Ci"), 2.7027027027027027e-11, 1e-12);
  CD(convert(0.37, "Ci", "mCi"), 370.0, 1e-12);
  CD(convert(0.37, "Bq", "Ci"), 1e-11, 1e-12);
  CD(convert(1234.5, "Ci", "mCi"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Bq", "Ci"), 3.336486486486487e-08, 1e-12);
  CD(convert(-2.5, "Ci", "Bq"), -92500000000.0, 1e-12);
  CD(convert(0.0, "Ci", "mCi"), 0.0, 1e-12);
  CD(convert(1.0, "mCi", "uCi"), 1000.0, 1e-12);
  CD(convert(1.0, "Bq", "mCi"), 2.7027027027027028e-08, 1e-12);
  CD(convert(0.37, "mCi", "uCi"), 370.0, 1e-12);
  CD(convert(0.37, "Bq", "mCi"), 1e-08, 1e-12);
  CD(convert(1234.5, "mCi", "uCi"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Bq", "mCi"), 3.3364864864864866e-05, 1e-12);
  CD(convert(-2.5, "mCi", "Bq"), -92500000.0, 1e-12);
  CD(convert(0.0, "mCi", "uCi"), 0.0, 1e-12);
  CD(convert(1.0, "uCi", "Bq"), 37000.0, 1e-12);
  CD(convert(1.0, "Bq", "uCi"), 2.7027027027027027e-05, 1e-12);
  CD(convert(0.37, "uCi", "Bq"), 13690.0, 1e-12);
  CD(convert(0.37, "Bq", "uCi"), 9.999999999999999e-06, 1e-12);
  CD(convert(1234.5, "uCi", "Bq"), 45676500.0, 1e-12);
  CD(convert(1234.5, "Bq", "uCi"), 0.03336486486486487, 1e-12);
  CD(convert(-2.5, "uCi", "Bq"), -92500.0, 1e-12);
  CD(convert(0.0, "uCi", "Bq"), 0.0, 1e-12);
  CD(convert(1.0, "C", "mC"), 1000.0, 1e-12);
  CD(convert(1.0, "C", "C"), 1.0, 1e-12);
  CD(convert(0.37, "C", "mC"), 370.0, 1e-12);
  CD(convert(0.37, "C", "C"), 0.37, 1e-12);
  CD(convert(1234.5, "C", "mC"), 1234500.0, 1e-12);
  CD(convert(1234.5, "C", "C"), 1234.5, 1e-12);
  CD(convert(-2.5, "C", "C"), -2.5, 1e-12);
  CD(convert(0.0, "C", "mC"), 0.0, 1e-12);
  CD(convert(1.0, "mC", "uC"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "C", "mC"), 1000.0, 1e-12);
  CD(convert(0.37, "mC", "uC"), 370.0, 1e-12);
  CD(convert(0.37, "C", "mC"), 370.0, 1e-12);
  CD(convert(1234.5, "mC", "uC"), 1234500.0, 1e-12);
  CD(convert(1234.5, "C", "mC"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mC", "C"), -0.0025, 1e-12);
  CD(convert(0.0, "mC", "uC"), 0.0, 1e-12);
  CD(convert(1.0, "uC", "nC"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "C", "uC"), 1000000.0, 1e-12);
  CD(convert(0.37, "uC", "nC"), 370.0, 1e-12);
  CD(convert(0.37, "C", "uC"), 370000.0, 1e-12);
  CD(convert(1234.5, "uC", "nC"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "C", "uC"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uC", "C"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uC", "nC"), 0.0, 1e-12);
  CD(convert(1.0, "nC", "Ah"), 2.777777777777778e-13, 1e-12);
  CD(convert(1.0, "C", "nC"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "nC", "Ah"), 1.0277777777777778e-13, 1e-12);
  CD(convert(0.37, "C", "nC"), 370000000.0, 1e-12);
  CD(convert(1234.5, "nC", "Ah"), 3.4291666666666665e-10, 1e-12);
  CD(convert(1234.5, "C", "nC"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "nC", "C"), -2.5e-09, 1e-12);
  CD(convert(0.0, "nC", "Ah"), 0.0, 1e-12);
  CD(convert(1.0, "Ah", "mAh"), 1000.0, 1e-12);
  CD(convert(1.0, "C", "Ah"), 0.0002777777777777778, 1e-12);
  CD(convert(0.37, "Ah", "mAh"), 370.0, 1e-12);
  CD(convert(0.37, "C", "Ah"), 0.00010277777777777778, 1e-12);
  CD(convert(1234.5, "Ah", "mAh"), 1234500.0, 1e-12);
  CD(convert(1234.5, "C", "Ah"), 0.34291666666666665, 1e-12);
  CD(convert(-2.5, "Ah", "C"), -9000.0, 1e-12);
  CD(convert(0.0, "Ah", "mAh"), 0.0, 1e-12);
  CD(convert(1.0, "mAh", "C"), 3.6, 1e-12);
  CD(convert(1.0, "C", "mAh"), 0.2777777777777778, 1e-12);
  CD(convert(0.37, "mAh", "C"), 1.332, 1e-12);
  CD(convert(0.37, "C", "mAh"), 0.10277777777777777, 1e-12);
  CD(convert(1234.5, "mAh", "C"), 4444.2, 1e-12);
  CD(convert(1234.5, "C", "mAh"), 342.9166666666667, 1e-12);
  CD(convert(-2.5, "mAh", "C"), -9.0, 1e-12);
  CD(convert(0.0, "mAh", "C"), 0.0, 1e-12);
  CD(convert(1.0, "A", "mA"), 1000.0, 1e-12);
  CD(convert(1.0, "A", "A"), 1.0, 1e-12);
  CD(convert(0.37, "A", "mA"), 370.0, 1e-12);
  CD(convert(0.37, "A", "A"), 0.37, 1e-12);
  CD(convert(1234.5, "A", "mA"), 1234500.0, 1e-12);
  CD(convert(1234.5, "A", "A"), 1234.5, 1e-12);
  CD(convert(-2.5, "A", "A"), -2.5, 1e-12);
  CD(convert(0.0, "A", "mA"), 0.0, 1e-12);
  CD(convert(1.0, "mA", "uA"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "A", "mA"), 1000.0, 1e-12);
  CD(convert(0.37, "mA", "uA"), 370.0, 1e-12);
  CD(convert(0.37, "A", "mA"), 370.0, 1e-12);
  CD(convert(1234.5, "mA", "uA"), 1234500.0, 1e-12);
  CD(convert(1234.5, "A", "mA"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mA", "A"), -0.0025, 1e-12);
  CD(convert(0.0, "mA", "uA"), 0.0, 1e-12);
  CD(convert(1.0, "uA", "kA"), 9.999999999999999e-10, 1e-12);
  CD(convert(1.0, "A", "uA"), 1000000.0, 1e-12);
  CD(convert(0.37, "uA", "kA"), 3.7e-10, 1e-12);
  CD(convert(0.37, "A", "uA"), 370000.0, 1e-12);
  CD(convert(1234.5, "uA", "kA"), 1.2345e-06, 1e-12);
  CD(convert(1234.5, "A", "uA"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uA", "A"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uA", "kA"), 0.0, 1e-12);
  CD(convert(1.0, "kA", "A"), 1000.0, 1e-12);
  CD(convert(1.0, "A", "kA"), 0.001, 1e-12);
  CD(convert(0.37, "kA", "A"), 370.0, 1e-12);
  CD(convert(0.37, "A", "kA"), 0.00037, 1e-12);
  CD(convert(1234.5, "kA", "A"), 1234500.0, 1e-12);
  CD(convert(1234.5, "A", "kA"), 1.2345, 1e-12);
  CD(convert(-2.5, "kA", "A"), -2500.0, 1e-12);
  CD(convert(0.0, "kA", "A"), 0.0, 1e-12);
  CD(convert(1.0, "V", "mV"), 1000.0, 1e-12);
  CD(convert(1.0, "V", "V"), 1.0, 1e-12);
  CD(convert(0.37, "V", "mV"), 370.0, 1e-12);
  CD(convert(0.37, "V", "V"), 0.37, 1e-12);
  CD(convert(1234.5, "V", "mV"), 1234500.0, 1e-12);
  CD(convert(1234.5, "V", "V"), 1234.5, 1e-12);
  CD(convert(-2.5, "V", "V"), -2.5, 1e-12);
  CD(convert(0.0, "V", "mV"), 0.0, 1e-12);
  CD(convert(1.0, "mV", "uV"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "V", "mV"), 1000.0, 1e-12);
  CD(convert(0.37, "mV", "uV"), 370.0, 1e-12);
  CD(convert(0.37, "V", "mV"), 370.0, 1e-12);
  CD(convert(1234.5, "mV", "uV"), 1234500.0, 1e-12);
  CD(convert(1234.5, "V", "mV"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mV", "V"), -0.0025, 1e-12);
  CD(convert(0.0, "mV", "uV"), 0.0, 1e-12);
  CD(convert(1.0, "uV", "kV"), 9.999999999999999e-10, 1e-12);
  CD(convert(1.0, "V", "uV"), 1000000.0, 1e-12);
  CD(convert(0.37, "uV", "kV"), 3.7e-10, 1e-12);
  CD(convert(0.37, "V", "uV"), 370000.0, 1e-12);
  CD(convert(1234.5, "uV", "kV"), 1.2345e-06, 1e-12);
  CD(convert(1234.5, "V", "uV"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uV", "V"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uV", "kV"), 0.0, 1e-12);
  CD(convert(1.0, "kV", "MV"), 0.001, 1e-12);
  CD(convert(1.0, "V", "kV"), 0.001, 1e-12);
  CD(convert(0.37, "kV", "MV"), 0.00037, 1e-12);
  CD(convert(0.37, "V", "kV"), 0.00037, 1e-12);
  CD(convert(1234.5, "kV", "MV"), 1.2345, 1e-12);
  CD(convert(1234.5, "V", "kV"), 1.2345, 1e-12);
  CD(convert(-2.5, "kV", "V"), -2500.0, 1e-12);
  CD(convert(0.0, "kV", "MV"), 0.0, 1e-12);
  CD(convert(1.0, "MV", "V"), 1000000.0, 1e-12);
  CD(convert(1.0, "V", "MV"), 1e-06, 1e-12);
  CD(convert(0.37, "MV", "V"), 370000.0, 1e-12);
  CD(convert(0.37, "V", "MV"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "MV", "V"), 1234500000.0, 1e-12);
  CD(convert(1234.5, "V", "MV"), 0.0012345, 1e-12);
  CD(convert(-2.5, "MV", "V"), -2500000.0, 1e-12);
  CD(convert(0.0, "MV", "V"), 0.0, 1e-12);
  CD(convert(1.0, "ohm", "mohm"), 1000.0, 1e-12);
  CD(convert(1.0, "ohm", "ohm"), 1.0, 1e-12);
  CD(convert(0.37, "ohm", "mohm"), 370.0, 1e-12);
  CD(convert(0.37, "ohm", "ohm"), 0.37, 1e-12);
  CD(convert(1234.5, "ohm", "mohm"), 1234500.0, 1e-12);
  CD(convert(1234.5, "ohm", "ohm"), 1234.5, 1e-12);
  CD(convert(-2.5, "ohm", "ohm"), -2.5, 1e-12);
  CD(convert(0.0, "ohm", "mohm"), 0.0, 1e-12);
  CD(convert(1.0, "mohm", "kohm"), 1e-06, 1e-12);
  CD(convert(1.0, "ohm", "mohm"), 1000.0, 1e-12);
  CD(convert(0.37, "mohm", "kohm"), 3.7e-07, 1e-12);
  CD(convert(0.37, "ohm", "mohm"), 370.0, 1e-12);
  CD(convert(1234.5, "mohm", "kohm"), 0.0012345, 1e-12);
  CD(convert(1234.5, "ohm", "mohm"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mohm", "ohm"), -0.0025, 1e-12);
  CD(convert(0.0, "mohm", "kohm"), 0.0, 1e-12);
  CD(convert(1.0, "kohm", "Mohm"), 0.001, 1e-12);
  CD(convert(1.0, "ohm", "kohm"), 0.001, 1e-12);
  CD(convert(0.37, "kohm", "Mohm"), 0.00037, 1e-12);
  CD(convert(0.37, "ohm", "kohm"), 0.00037, 1e-12);
  CD(convert(1234.5, "kohm", "Mohm"), 1.2345, 1e-12);
  CD(convert(1234.5, "ohm", "kohm"), 1.2345, 1e-12);
  CD(convert(-2.5, "kohm", "ohm"), -2500.0, 1e-12);
  CD(convert(0.0, "kohm", "Mohm"), 0.0, 1e-12);
  CD(convert(1.0, "Mohm", "ohm"), 1000000.0, 1e-12);
  CD(convert(1.0, "ohm", "Mohm"), 1e-06, 1e-12);
  CD(convert(0.37, "Mohm", "ohm"), 370000.0, 1e-12);
  CD(convert(0.37, "ohm", "Mohm"), 3.7e-07, 1e-12);
  CD(convert(1234.5, "Mohm", "ohm"), 1234500000.0, 1e-12);
  CD(convert(1234.5, "ohm", "Mohm"), 0.0012345, 1e-12);
  CD(convert(-2.5, "Mohm", "ohm"), -2500000.0, 1e-12);
  CD(convert(0.0, "Mohm", "ohm"), 0.0, 1e-12);
  CD(convert(1.0, "F", "mF"), 1000.0, 1e-12);
  CD(convert(1.0, "F", "F"), 1.0, 1e-12);
  CD(convert(0.37, "F", "mF"), 370.0, 1e-12);
  CD(convert(0.37, "F", "F"), 0.37, 1e-12);
  CD(convert(1234.5, "F", "mF"), 1234500.0, 1e-12);
  CD(convert(1234.5, "F", "F"), 1234.5, 1e-12);
  CD(convert(-2.5, "F", "F"), -2.5, 1e-12);
  CD(convert(0.0, "F", "mF"), 0.0, 1e-12);
  CD(convert(1.0, "mF", "uF"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "F", "mF"), 1000.0, 1e-12);
  CD(convert(0.37, "mF", "uF"), 370.0, 1e-12);
  CD(convert(0.37, "F", "mF"), 370.0, 1e-12);
  CD(convert(1234.5, "mF", "uF"), 1234500.0, 1e-12);
  CD(convert(1234.5, "F", "mF"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mF", "F"), -0.0025, 1e-12);
  CD(convert(0.0, "mF", "uF"), 0.0, 1e-12);
  CD(convert(1.0, "uF", "nF"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "F", "uF"), 1000000.0, 1e-12);
  CD(convert(0.37, "uF", "nF"), 370.0, 1e-12);
  CD(convert(0.37, "F", "uF"), 370000.0, 1e-12);
  CD(convert(1234.5, "uF", "nF"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "F", "uF"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uF", "F"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uF", "nF"), 0.0, 1e-12);
  CD(convert(1.0, "nF", "pF"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "F", "nF"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "nF", "pF"), 370.0, 1e-12);
  CD(convert(0.37, "F", "nF"), 370000000.0, 1e-12);
  CD(convert(1234.5, "nF", "pF"), 1234500.0, 1e-12);
  CD(convert(1234.5, "F", "nF"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "nF", "F"), -2.5e-09, 1e-12);
  CD(convert(0.0, "nF", "pF"), 0.0, 1e-12);
  CD(convert(1.0, "pF", "F"), 1e-12, 1e-12);
  CD(convert(1.0, "F", "pF"), 1000000000000.0, 1e-12);
  CD(convert(0.37, "pF", "F"), 3.7e-13, 1e-12);
  CD(convert(0.37, "F", "pF"), 370000000000.0, 1e-12);
  CD(convert(1234.5, "pF", "F"), 1.2345e-09, 1e-12);
  CD(convert(1234.5, "F", "pF"), 1234500000000000.0, 1e-12);
  CD(convert(-2.5, "pF", "F"), -2.5e-12, 1e-12);
  CD(convert(0.0, "pF", "F"), 0.0, 1e-12);
  CD(convert(1.0, "H", "mH"), 1000.0, 1e-12);
  CD(convert(1.0, "H", "H"), 1.0, 1e-12);
  CD(convert(0.37, "H", "mH"), 370.0, 1e-12);
  CD(convert(0.37, "H", "H"), 0.37, 1e-12);
  CD(convert(1234.5, "H", "mH"), 1234500.0, 1e-12);
  CD(convert(1234.5, "H", "H"), 1234.5, 1e-12);
  CD(convert(-2.5, "H", "H"), -2.5, 1e-12);
  CD(convert(0.0, "H", "mH"), 0.0, 1e-12);
  CD(convert(1.0, "mH", "uH"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "H", "mH"), 1000.0, 1e-12);
  CD(convert(0.37, "mH", "uH"), 370.0, 1e-12);
  CD(convert(0.37, "H", "mH"), 370.0, 1e-12);
  CD(convert(1234.5, "mH", "uH"), 1234500.0, 1e-12);
  CD(convert(1234.5, "H", "mH"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mH", "H"), -0.0025, 1e-12);
  CD(convert(0.0, "mH", "uH"), 0.0, 1e-12);
  CD(convert(1.0, "uH", "nH"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "H", "uH"), 1000000.0, 1e-12);
  CD(convert(0.37, "uH", "nH"), 370.0, 1e-12);
  CD(convert(0.37, "H", "uH"), 370000.0, 1e-12);
  CD(convert(1234.5, "uH", "nH"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "H", "uH"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uH", "H"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uH", "nH"), 0.0, 1e-12);
  CD(convert(1.0, "nH", "H"), 1e-09, 1e-12);
  CD(convert(1.0, "H", "nH"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "nH", "H"), 3.7e-10, 1e-12);
  CD(convert(0.37, "H", "nH"), 370000000.0, 1e-12);
  CD(convert(1234.5, "nH", "H"), 1.2345e-06, 1e-12);
  CD(convert(1234.5, "H", "nH"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "nH", "H"), -2.5e-09, 1e-12);
  CD(convert(0.0, "nH", "H"), 0.0, 1e-12);
  CD(convert(1.0, "S", "mS"), 1000.0, 1e-12);
  CD(convert(1.0, "S", "S"), 1.0, 1e-12);
  CD(convert(0.37, "S", "mS"), 370.0, 1e-12);
  CD(convert(0.37, "S", "S"), 0.37, 1e-12);
  CD(convert(1234.5, "S", "mS"), 1234500.0, 1e-12);
  CD(convert(1234.5, "S", "S"), 1234.5, 1e-12);
  CD(convert(-2.5, "S", "S"), -2.5, 1e-12);
  CD(convert(0.0, "S", "mS"), 0.0, 1e-12);
  CD(convert(1.0, "mS", "S"), 0.001, 1e-12);
  CD(convert(1.0, "S", "mS"), 1000.0, 1e-12);
  CD(convert(0.37, "mS", "S"), 0.00037, 1e-12);
  CD(convert(0.37, "S", "mS"), 370.0, 1e-12);
  CD(convert(1234.5, "mS", "S"), 1.2345, 1e-12);
  CD(convert(1234.5, "S", "mS"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mS", "S"), -0.0025, 1e-12);
  CD(convert(0.0, "mS", "S"), 0.0, 1e-12);
  CD(convert(1.0, "T", "mT"), 1000.0, 1e-12);
  CD(convert(1.0, "T", "T"), 1.0, 1e-12);
  CD(convert(0.37, "T", "mT"), 370.0, 1e-12);
  CD(convert(0.37, "T", "T"), 0.37, 1e-12);
  CD(convert(1234.5, "T", "mT"), 1234500.0, 1e-12);
  CD(convert(1234.5, "T", "T"), 1234.5, 1e-12);
  CD(convert(-2.5, "T", "T"), -2.5, 1e-12);
  CD(convert(0.0, "T", "mT"), 0.0, 1e-12);
  CD(convert(1.0, "mT", "uT"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "T", "mT"), 1000.0, 1e-12);
  CD(convert(0.37, "mT", "uT"), 370.0, 1e-12);
  CD(convert(0.37, "T", "mT"), 370.0, 1e-12);
  CD(convert(1234.5, "mT", "uT"), 1234500.0, 1e-12);
  CD(convert(1234.5, "T", "mT"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mT", "T"), -0.0025, 1e-12);
  CD(convert(0.0, "mT", "uT"), 0.0, 1e-12);
  CD(convert(1.0, "uT", "nT"), 999.9999999999999, 1e-12);
  CD(convert(1.0, "T", "uT"), 1000000.0, 1e-12);
  CD(convert(0.37, "uT", "nT"), 370.0, 1e-12);
  CD(convert(0.37, "T", "uT"), 370000.0, 1e-12);
  CD(convert(1234.5, "uT", "nT"), 1234499.9999999998, 1e-12);
  CD(convert(1234.5, "T", "uT"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uT", "T"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uT", "nT"), 0.0, 1e-12);
  CD(convert(1.0, "nT", "G"), 1e-05, 1e-12);
  CD(convert(1.0, "T", "nT"), 999999999.9999999, 1e-12);
  CD(convert(0.37, "nT", "G"), 3.7e-06, 1e-12);
  CD(convert(0.37, "T", "nT"), 370000000.0, 1e-12);
  CD(convert(1234.5, "nT", "G"), 0.012345, 1e-12);
  CD(convert(1234.5, "T", "nT"), 1234500000000.0, 1e-12);
  CD(convert(-2.5, "nT", "T"), -2.5e-09, 1e-12);
  CD(convert(0.0, "nT", "G"), 0.0, 1e-12);
  CD(convert(1.0, "G", "T"), 0.0001, 1e-12);
  CD(convert(1.0, "T", "G"), 10000.0, 1e-12);
  CD(convert(0.37, "G", "T"), 3.7e-05, 1e-12);
  CD(convert(0.37, "T", "G"), 3700.0, 1e-12);
  CD(convert(1234.5, "G", "T"), 0.12345, 1e-12);
  CD(convert(1234.5, "T", "G"), 12345000.0, 1e-12);
  CD(convert(-2.5, "G", "T"), -0.00025, 1e-12);
  CD(convert(0.0, "G", "T"), 0.0, 1e-12);
  CD(convert(1.0, "Wb", "mWb"), 1000.0, 1e-12);
  CD(convert(1.0, "Wb", "Wb"), 1.0, 1e-12);
  CD(convert(0.37, "Wb", "mWb"), 370.0, 1e-12);
  CD(convert(0.37, "Wb", "Wb"), 0.37, 1e-12);
  CD(convert(1234.5, "Wb", "mWb"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Wb", "Wb"), 1234.5, 1e-12);
  CD(convert(-2.5, "Wb", "Wb"), -2.5, 1e-12);
  CD(convert(0.0, "Wb", "mWb"), 0.0, 1e-12);
  CD(convert(1.0, "mWb", "uWb"), 1000.0000000000001, 1e-12);
  CD(convert(1.0, "Wb", "mWb"), 1000.0, 1e-12);
  CD(convert(0.37, "mWb", "uWb"), 370.0, 1e-12);
  CD(convert(0.37, "Wb", "mWb"), 370.0, 1e-12);
  CD(convert(1234.5, "mWb", "uWb"), 1234500.0, 1e-12);
  CD(convert(1234.5, "Wb", "mWb"), 1234500.0, 1e-12);
  CD(convert(-2.5, "mWb", "Wb"), -0.0025, 1e-12);
  CD(convert(0.0, "mWb", "uWb"), 0.0, 1e-12);
  CD(convert(1.0, "uWb", "Mx"), 100.0, 1e-12);
  CD(convert(1.0, "Wb", "uWb"), 1000000.0, 1e-12);
  CD(convert(0.37, "uWb", "Mx"), 37.0, 1e-12);
  CD(convert(0.37, "Wb", "uWb"), 370000.0, 1e-12);
  CD(convert(1234.5, "uWb", "Mx"), 123449.99999999999, 1e-12);
  CD(convert(1234.5, "Wb", "uWb"), 1234500000.0, 1e-12);
  CD(convert(-2.5, "uWb", "Wb"), -2.4999999999999998e-06, 1e-12);
  CD(convert(0.0, "uWb", "Mx"), 0.0, 1e-12);
  CD(convert(1.0, "Mx", "Wb"), 1e-08, 1e-12);
  CD(convert(1.0, "Wb", "Mx"), 100000000.0, 1e-12);
  CD(convert(0.37, "Mx", "Wb"), 3.7e-09, 1e-12);
  CD(convert(0.37, "Wb", "Mx"), 37000000.0, 1e-12);
  CD(convert(1234.5, "Mx", "Wb"), 1.2345e-05, 1e-12);
  CD(convert(1234.5, "Wb", "Mx"), 123450000000.0, 1e-12);
  CD(convert(-2.5, "Mx", "Wb"), -2.5e-08, 1e-12);
  CD(convert(0.0, "Mx", "Wb"), 0.0, 1e-12);
  CD(convert(12.5, "K", "K"), 12.5, 1e-12);
  CD(convert(100.0, "K", "K"), 100.0, 1e-12);
  CD(convert(-40.0, "K", "K"), -40.0, 1e-12);
  CD(convert(1000.0, "K", "K"), 1000.0, 1e-12);
  CD(convert(300.0, "K", "K"), 300.0, 1e-12);
  CD(convert(37.0, "K", "K"), 37.0, 1e-12);
  CD(convert(12.5, "K", "degC"), -260.65, 1e-12);
  CD(convert(100.0, "K", "degC"), -173.14999999999998, 1e-12);
  CD(convert(-40.0, "K", "degC"), -313.15, 1e-12);
  CD(convert(1000.0, "K", "degC"), 726.85, 1e-12);
  CD(convert(300.0, "K", "degC"), 26.850000000000023, 1e-12);
  CD(convert(37.0, "K", "degC"), -236.14999999999998, 1e-12);
  CD(convert(12.5, "K", "degF"), -437.16999999999996, 1e-12);
  CD(convert(100.0, "K", "degF"), -279.66999999999996, 1e-12);
  CD(convert(-40.0, "K", "degF"), -531.67, 1e-12);
  CD(convert(1000.0, "K", "degF"), 1340.3300000000002, 1e-12);
  CD(convert(300.0, "K", "degF"), 80.33000000000004, 1e-12);
  CD(convert(37.0, "K", "degF"), -393.07, 1e-12);
  CD(convert(12.5, "K", "degR"), 22.5, 1e-12);
  CD(convert(100.0, "K", "degR"), 180.0, 1e-12);
  CD(convert(-40.0, "K", "degR"), -72.0, 1e-12);
  CD(convert(1000.0, "K", "degR"), 1800.0, 1e-12);
  CD(convert(300.0, "K", "degR"), 540.0, 1e-12);
  CD(convert(37.0, "K", "degR"), 66.6, 1e-12);
  CD(convert(12.5, "degC", "K"), 285.65, 1e-12);
  CD(convert(100.0, "degC", "K"), 373.15, 1e-12);
  CD(convert(-40.0, "degC", "K"), 233.14999999999998, 1e-12);
  CD(convert(1000.0, "degC", "K"), 1273.15, 1e-12);
  CD(convert(300.0, "degC", "K"), 573.15, 1e-12);
  CD(convert(37.0, "degC", "K"), 310.15, 1e-12);
  CD(convert(12.5, "degC", "degC"), 12.5, 1e-12);
  CD(convert(100.0, "degC", "degC"), 100.0, 1e-12);
  CD(convert(-40.0, "degC", "degC"), -40.0, 1e-12);
  CD(convert(1000.0, "degC", "degC"), 1000.0000000000001, 1e-12);
  CD(convert(300.0, "degC", "degC"), 300.0, 1e-12);
  CD(convert(37.0, "degC", "degC"), 37.0, 1e-12);
  CD(convert(12.5, "degC", "degF"), 54.5, 1e-12);
  CD(convert(100.0, "degC", "degF"), 212.0, 1e-12);
  CD(convert(1000.0, "degC", "degF"), 1832.0000000000005, 1e-12);
  CD(convert(300.0, "degC", "degF"), 572.0, 1e-12);
  CD(convert(37.0, "degC", "degF"), 98.6, 1e-12);
  CD(convert(12.5, "degC", "degR"), 514.17, 1e-12);
  CD(convert(100.0, "degC", "degR"), 671.67, 1e-12);
  CD(convert(-40.0, "degC", "degR"), 419.66999999999996, 1e-12);
  CD(convert(1000.0, "degC", "degR"), 2291.67, 1e-12);
  CD(convert(300.0, "degC", "degR"), 1031.6699999999998, 1e-12);
  CD(convert(37.0, "degC", "degR"), 558.27, 1e-12);
  CD(convert(12.5, "degF", "K"), 262.31666666666666, 1e-12);
  CD(convert(100.0, "degF", "K"), 310.92777777777775, 1e-12);
  CD(convert(-40.0, "degF", "K"), 233.14999999999998, 1e-12);
  CD(convert(1000.0, "degF", "K"), 810.9277777777778, 1e-12);
  CD(convert(300.0, "degF", "K"), 422.0388888888889, 1e-12);
  CD(convert(37.0, "degF", "K"), 275.92777777777775, 1e-12);
  CD(convert(12.5, "degF", "degC"), -10.833333333333314, 1e-12);
  CD(convert(100.0, "degF", "degC"), 37.77777777777777, 1e-12);
  CD(convert(-40.0, "degF", "degC"), -40.0, 1e-12);
  CD(convert(1000.0, "degF", "degC"), 537.7777777777778, 1e-12);
  CD(convert(300.0, "degF", "degC"), 148.8888888888889, 1e-12);
  CD(convert(37.0, "degF", "degC"), 2.7777777777777715, 1e-12);
  CD(convert(12.5, "degF", "degF"), 12.500000000000036, 1e-12);
  CD(convert(100.0, "degF", "degF"), 99.99999999999999, 1e-12);
  CD(convert(-40.0, "degF", "degF"), -40.0, 1e-12);
  CD(convert(1000.0, "degF", "degF"), 1000.0, 1e-12);
  CD(convert(300.0, "degF", "degF"), 300.00000000000006, 1e-12);
  CD(convert(37.0, "degF", "degF"), 36.999999999999986, 1e-12);
  CD(convert(12.5, "degF", "degR"), 472.16999999999996, 1e-12);
  CD(convert(100.0, "degF", "degR"), 559.67, 1e-12);
  CD(convert(-40.0, "degF", "degR"), 419.66999999999996, 1e-12);
  CD(convert(1000.0, "degF", "degR"), 1459.67, 1e-12);
  CD(convert(300.0, "degF", "degR"), 759.67, 1e-12);
  CD(convert(37.0, "degF", "degR"), 496.66999999999996, 1e-12);
  CD(convert(12.5, "degR", "K"), 6.944444444444445, 1e-12);
  CD(convert(100.0, "degR", "K"), 55.55555555555556, 1e-12);
  CD(convert(-40.0, "degR", "K"), -22.22222222222222, 1e-12);
  CD(convert(1000.0, "degR", "K"), 555.5555555555555, 1e-12);
  CD(convert(300.0, "degR", "K"), 166.66666666666666, 1e-12);
  CD(convert(37.0, "degR", "K"), 20.555555555555557, 1e-12);
  CD(convert(12.5, "degR", "degC"), -266.2055555555555, 1e-12);
  CD(convert(100.0, "degR", "degC"), -217.59444444444443, 1e-12);
  CD(convert(-40.0, "degR", "degC"), -295.3722222222222, 1e-12);
  CD(convert(1000.0, "degR", "degC"), 282.40555555555557, 1e-12);
  CD(convert(300.0, "degR", "degC"), -106.48333333333332, 1e-12);
  CD(convert(37.0, "degR", "degC"), -252.59444444444443, 1e-12);
  CD(convert(12.5, "degR", "degF"), -447.1699999999999, 1e-12);
  CD(convert(100.0, "degR", "degF"), -359.66999999999996, 1e-12);
  CD(convert(-40.0, "degR", "degF"), -499.66999999999996, 1e-12);
  CD(convert(1000.0, "degR", "degF"), 540.33, 1e-12);
  CD(convert(300.0, "degR", "degF"), -159.67, 1e-12);
  CD(convert(37.0, "degR", "degF"), -422.66999999999996, 1e-12);
  CD(convert(12.5, "degR", "degR"), 12.5, 1e-12);
  CD(convert(100.0, "degR", "degR"), 100.0, 1e-12);
  CD(convert(-40.0, "degR", "degR"), -40.0, 1e-12);
  CD(convert(1000.0, "degR", "degR"), 1000.0, 1e-12);
  CD(convert(300.0, "degR", "degR"), 300.0, 1e-12);
  CD(convert(37.0, "degR", "degR"), 37.0, 1e-12);
  CD(convert(0.0, "degC", "K"), 273.15, 1e-09);
  CD(convert(32.0, "degF", "degC"), 0.0, 1e-09);
  CD(convert(212.0, "degF", "degC"), 100.0, 1e-12);
  CD(convert(-40.0, "degC", "degF"), -40.0, 1e-12);
  CD(convert(0.0, "K", "degC"), -273.15, 1e-09);
  CD(convert(-459.67, "degF", "K"), 0.0, 1e-09);
  CD(convert(5.0, "L/100km", "L/100km"), 5.0, 1e-12);
  CD(convert(8.5, "L/100km", "L/100km"), 8.5, 1e-12);
  CD(convert(12.0, "L/100km", "L/100km"), 12.0, 1e-12);
  CD(convert(30.0, "L/100km", "L/100km"), 30.0, 1e-12);
  CD(convert(0.37, "L/100km", "L/100km"), 0.37, 1e-12);
  CD(convert(5.0, "L/100km", "km/L"), 20.0, 1e-12);
  CD(convert(8.5, "L/100km", "km/L"), 11.764705882352942, 1e-12);
  CD(convert(12.0, "L/100km", "km/L"), 8.333333333333334, 1e-12);
  CD(convert(30.0, "L/100km", "km/L"), 3.3333333333333335, 1e-12);
  CD(convert(0.37, "L/100km", "km/L"), 270.27027027027026, 1e-12);
  CD(convert(5.0, "L/100km", "mpg"), 47.04291666666667, 1e-12);
  CD(convert(8.5, "L/100km", "mpg"), 27.672303921568627, 1e-12);
  CD(convert(12.0, "L/100km", "mpg"), 19.60121527777778, 1e-12);
  CD(convert(30.0, "L/100km", "mpg"), 7.840486111111111, 1e-12);
  CD(convert(0.37, "L/100km", "mpg"), 635.7150900900901, 1e-12);
  CD(convert(5.0, "L/100km", "mpg_imp"), 56.49618726636443, 1e-12);
  CD(convert(8.5, "L/100km", "mpg_imp"), 33.233051333155544, 1e-12);
  CD(convert(12.0, "L/100km", "mpg_imp"), 23.540078027651845, 1e-12);
  CD(convert(30.0, "L/100km", "mpg_imp"), 9.416031211060737, 1e-12);
  CD(convert(0.37, "L/100km", "mpg_imp"), 763.4619900860058, 1e-12);
  CD(convert(5.0, "km/L", "L/100km"), 20.0, 1e-12);
  CD(convert(8.5, "km/L", "L/100km"), 11.764705882352942, 1e-12);
  CD(convert(12.0, "km/L", "L/100km"), 8.333333333333334, 1e-12);
  CD(convert(30.0, "km/L", "L/100km"), 3.3333333333333335, 1e-12);
  CD(convert(0.37, "km/L", "L/100km"), 270.27027027027026, 1e-12);
  CD(convert(5.0, "km/L", "km/L"), 5.0, 1e-12);
  CD(convert(8.5, "km/L", "km/L"), 8.5, 1e-12);
  CD(convert(12.0, "km/L", "km/L"), 12.0, 1e-12);
  CD(convert(30.0, "km/L", "km/L"), 30.0, 1e-12);
  CD(convert(0.37, "km/L", "km/L"), 0.37, 1e-12);
  CD(convert(5.0, "km/L", "mpg"), 11.760729166666668, 1e-12);
  CD(convert(8.5, "km/L", "mpg"), 19.99323958333333, 1e-12);
  CD(convert(12.0, "km/L", "mpg"), 28.225749999999998, 1e-12);
  CD(convert(30.0, "km/L", "mpg"), 70.564375, 1e-12);
  CD(convert(0.37, "km/L", "mpg"), 0.8702939583333333, 1e-12);
  CD(convert(5.0, "km/L", "mpg_imp"), 14.124046816591108, 1e-12);
  CD(convert(8.5, "km/L", "mpg_imp"), 24.01087958820488, 1e-12);
  CD(convert(12.0, "km/L", "mpg_imp"), 33.897712359818655, 1e-12);
  CD(convert(30.0, "km/L", "mpg_imp"), 84.74428089954664, 1e-12);
  CD(convert(0.37, "km/L", "mpg_imp"), 1.045179464427742, 1e-12);
  CD(convert(5.0, "mpg", "L/100km"), 47.04291666666667, 1e-12);
  CD(convert(8.5, "mpg", "L/100km"), 27.672303921568627, 1e-12);
  CD(convert(12.0, "mpg", "L/100km"), 19.60121527777778, 1e-12);
  CD(convert(30.0, "mpg", "L/100km"), 7.840486111111111, 1e-12);
  CD(convert(0.37, "mpg", "L/100km"), 635.7150900900901, 1e-12);
  CD(convert(5.0, "mpg", "km/L"), 2.12571853715136, 1e-12);
  CD(convert(8.5, "mpg", "km/L"), 3.613721513157312, 1e-12);
  CD(convert(12.0, "mpg", "km/L"), 5.101724489163264, 1e-12);
  CD(convert(30.0, "mpg", "km/L"), 12.75431122290816, 1e-12);
  CD(convert(0.37, "mpg", "km/L"), 0.15730317174920064, 1e-12);
  CD(convert(5.0, "mpg", "mpg"), 5.0, 1e-12);
  CD(convert(8.5, "mpg", "mpg"), 8.5, 1e-12);
  CD(convert(12.0, "mpg", "mpg"), 12.0, 1e-12);
  CD(convert(30.0, "mpg", "mpg"), 30.0, 1e-12);
  CD(convert(0.37, "mpg", "mpg"), 0.37, 1e-12);
  CD(convert(5.0, "mpg", "mpg_imp"), 6.004749627524274, 1e-12);
  CD(convert(8.5, "mpg", "mpg_imp"), 10.208074366791266, 1e-12);
  CD(convert(12.0, "mpg", "mpg_imp"), 14.411399106058257, 1e-12);
  CD(convert(30.0, "mpg", "mpg_imp"), 36.028497765145644, 1e-12);
  CD(convert(0.37, "mpg", "mpg_imp"), 0.44435147243679624, 1e-12);
  CD(convert(5.0, "mpg_imp", "L/100km"), 56.49618726636443, 1e-12);
  CD(convert(8.5, "mpg_imp", "L/100km"), 33.233051333155544, 1e-12);
  CD(convert(12.0, "mpg_imp", "L/100km"), 23.540078027651845, 1e-12);
  CD(convert(30.0, "mpg_imp", "L/100km"), 9.416031211060737, 1e-12);
  CD(convert(0.37, "mpg_imp", "L/100km"), 763.4619900860058, 1e-12);
  CD(convert(5.0, "mpg_imp", "km/L"), 1.7700309496732358, 1e-12);
  CD(convert(8.5, "mpg_imp", "km/L"), 3.009052614444501, 1e-12);
  CD(convert(12.0, "mpg_imp", "km/L"), 4.248074279215766, 1e-12);
  CD(convert(30.0, "mpg_imp", "km/L"), 10.620185698039416, 1e-12);
  CD(convert(0.37, "mpg_imp", "km/L"), 0.13098229027581945, 1e-12);
  CD(convert(5.0, "mpg_imp", "mpg"), 4.163370923144945, 1e-12);
  CD(convert(8.5, "mpg_imp", "mpg"), 7.077730569346406, 1e-12);
  CD(convert(12.0, "mpg_imp", "mpg"), 9.992090215547867, 1e-12);
  CD(convert(30.0, "mpg_imp", "mpg"), 24.98022553886967, 1e-12);
  CD(convert(0.37, "mpg_imp", "mpg"), 0.3080894483127259, 1e-12);
  CD(convert(5.0, "mpg_imp", "mpg_imp"), 5.0, 1e-12);
  CD(convert(8.5, "mpg_imp", "mpg_imp"), 8.5, 1e-12);
  CD(convert(12.0, "mpg_imp", "mpg_imp"), 12.0, 1e-12);
  CD(convert(30.0, "mpg_imp", "mpg_imp"), 30.000000000000004, 1e-12);
  CD(convert(0.37, "mpg_imp", "mpg_imp"), 0.37, 1e-12);
  CD(convert(30.0, "mpg", "L/100km"), 7.840486111111111, 1e-12);
  CD(convert(235.214583333, "L/100km", "mpg"), 1.000000000001417, 1e-09);
  CD(convert(0.0, "mpg", "L/100km"), Inf, 1e-09);
  CD(convert(1.0, "kg", "m"), NaN, 1e-09);
  CD(convert(1.0, "nosuch", "m"), NaN, 1e-09);
  CD(convert(1.0, "m", "nosuch"), NaN, 1e-09);
  CD(convert(NaN, "m", "km"), NaN, 1e-09);
  CD(convert(1.0, "", "m"), NaN, 1e-09);
  CD(convert(1.0, "m", ""), NaN, 1e-09);
  CD(convert(1.0, "m", "degC"), NaN, 1e-09);
  CD(convert(1.0, "MB", "Mbit/s"), NaN, 1e-09);
  CD(convert(1.0, "mb", "kB"), NaN, 1e-09);
  CD(convert(1.0, "degC", "m"), NaN, 1e-09);
  CD(convert(Inf, "m", "km"), Inf, 1e-09);
  CD(convert(42.195, "Kilometers", "miles"), 26.21875745645431, 1e-09);
  CD(convert(10.0, "KILOMETERS", "mi"), 6.21371192237334, 1e-09);
  CD(convert(6.0, "feet", "meters"), 1.8287999999999998, 1e-09);
  CD(convert(12.0, "inches", "cm"), 30.479999999999997, 1e-09);
  CD(convert(37.0, "°C", "°F"), 98.6, 1e-09);
  CD(convert(25.0, "celsius", "Kelvin"), 298.15, 1e-09);
  CD(convert(100.0, "kph", "mph"), 62.13711922373341, 1e-09);
  CD(convert(50.0, "km/h", "knots"), 26.997840172786177, 1e-09);
  CD(convert(2.5, "µm", "nm"), 2499.9999999999995, 1e-09);
  CD(convert(10.0, "L", "gal"), 2.6417205235814842, 1e-09);
  CD(convert(250.0, "mL", "floz"), 8.45350567546075, 1e-09);
  CD(convert(180.0, "lbs", "kg"), 81.64662659999999, 1e-09);
  CD(convert(2000.0, "pounds", "tonnes"), 0.9071847399999999, 1e-09);
  CD(convert(1.5, "hr", "min"), 90.0, 1e-09);
  CD(convert(3.0, "sec", "ms"), 3000.0, 1e-09);
  CD(convert(2.0, "Hours", "seconds"), 7200.0, 1e-09);
  CD(convert(100.0, "N*m", "lbf*ft"), 73.75621492772655, 1e-09);
  CD(convert(1.0, "Gbps", "MB/s"), 125.0, 1e-09);
  CD(convert(100.0, "Mbps", "kbit/s"), 100000.0, 1e-09);
  CD(convert(28.0, "mpg_us", "L/100km"), 8.400520833333333, 1e-09);
  CD(convert(3.0, "m^2", "ft2"), 32.29173125012917, 1e-09);
  CD(convert(981.0, "Gal", "m/s2"), 9.81, 1e-09);
  CD(convert(2.0, "  km  ", "m"), 2000.0, 1e-09);
  CD(convert(150.0, "horsepower", "kW"), 111.85498073734053, 1e-09);
  CD(convert(3.0, "bytes", "bit"), 24.0, 1e-09);
  CD(convert(1.0, "Mbps", "Mbit/s"), 1.0, 1e-12);
  CD(convert(1.0, "KB", "B"), NaN, 1e-09);
  CD(convert(1.0, "Kilobyte", "B"), 1000.0, 1e-09);
  CD(convert(1.0, "kB", "KiB"), 0.9765625, 1e-12);
  CD(convert(1.0, "GiB", "MB"), 1073.741824, 1e-12);
  CD(convert(100.0, "Mbit/s", "MB/s"), 12.5, 1e-12);
  CD(convert(1.0, "TiB", "GB"), 1099.511627776, 1e-12);
  CD(convert(1.0, "mi", "km"), 1.609344, 1e-09);
  CD(convert(1.0, "in", "mm"), 25.4, 1e-09);
  CD(convert(1.0, "lb", "kg"), 0.45359237, 1e-09);
  CD(convert(1.0, "atm", "Pa"), 101325.0, 1e-09);
  CD(convert(1.0, "kWh", "J"), 3600000.0, 1e-09);
  CD(convert(1.0, "h", "s"), 3600.0, 1e-09);
  CD(convert(180.0, "deg", "rad"), 3.141592653589793, 1e-09);
  CD(convert(1.0, "ly", "m"), 9460730472580800.0, 1e-09);
}

TEST(factor_dimension_lists) {
  CD(unit_factor("m"), 1.0, 1e-12);
  CS(unit_dimension("m"), std::string("length"));
  CD(unit_factor("km"), 1000.0, 1e-12);
  CS(unit_dimension("km"), std::string("length"));
  CD(unit_factor("cm"), 0.01, 1e-12);
  CS(unit_dimension("cm"), std::string("length"));
  CD(unit_factor("mm"), 0.001, 1e-12);
  CS(unit_dimension("mm"), std::string("length"));
  CD(unit_factor("um"), 1e-06, 1e-12);
  CS(unit_dimension("um"), std::string("length"));
  CD(unit_factor("nm"), 1e-09, 1e-12);
  CS(unit_dimension("nm"), std::string("length"));
  CD(unit_factor("pm"), 1e-12, 1e-12);
  CS(unit_dimension("pm"), std::string("length"));
  CD(unit_factor("in"), 0.0254, 1e-12);
  CS(unit_dimension("in"), std::string("length"));
  CD(unit_factor("ft"), 0.30479999999999996, 1e-12);
  CS(unit_dimension("ft"), std::string("length"));
  CD(unit_factor("yd"), 0.9143999999999999, 1e-12);
  CS(unit_dimension("yd"), std::string("length"));
  CD(unit_factor("mi"), 1609.3439999999998, 1e-12);
  CS(unit_dimension("mi"), std::string("length"));
  CD(unit_factor("nmi"), 1852.0, 1e-12);
  CS(unit_dimension("nmi"), std::string("length"));
  CD(unit_factor("angstrom"), 1e-10, 1e-12);
  CS(unit_dimension("angstrom"), std::string("length"));
  CD(unit_factor("mil"), 2.5399999999999997e-05, 1e-12);
  CS(unit_dimension("mil"), std::string("length"));
  CD(unit_factor("fathom"), 1.8288, 1e-12);
  CS(unit_dimension("fathom"), std::string("length"));
  CD(unit_factor("furlong"), 201.168, 1e-12);
  CS(unit_dimension("furlong"), std::string("length"));
  CD(unit_factor("au"), 149597870700.0, 1e-12);
  CS(unit_dimension("au"), std::string("length"));
  CD(unit_factor("ly"), 9460730472580800.0, 1e-12);
  CS(unit_dimension("ly"), std::string("length"));
  CD(unit_factor("pc"), 3.085677581491367e+16, 1e-12);
  CS(unit_dimension("pc"), std::string("length"));
  CD(unit_factor("m2"), 1.0, 1e-12);
  CS(unit_dimension("m2"), std::string("area"));
  CD(unit_factor("km2"), 1000000.0, 1e-12);
  CS(unit_dimension("km2"), std::string("area"));
  CD(unit_factor("cm2"), 0.0001, 1e-12);
  CS(unit_dimension("cm2"), std::string("area"));
  CD(unit_factor("mm2"), 1e-06, 1e-12);
  CS(unit_dimension("mm2"), std::string("area"));
  CD(unit_factor("ha"), 10000.0, 1e-12);
  CS(unit_dimension("ha"), std::string("area"));
  CD(unit_factor("acre"), 4046.8564223999992, 1e-12);
  CS(unit_dimension("acre"), std::string("area"));
  CD(unit_factor("in2"), 0.00064516, 1e-12);
  CS(unit_dimension("in2"), std::string("area"));
  CD(unit_factor("ft2"), 0.09290304, 1e-12);
  CS(unit_dimension("ft2"), std::string("area"));
  CD(unit_factor("yd2"), 0.83612736, 1e-12);
  CS(unit_dimension("yd2"), std::string("area"));
  CD(unit_factor("mi2"), 2589988.110336, 1e-12);
  CS(unit_dimension("mi2"), std::string("area"));
  CD(unit_factor("m3"), 1.0, 1e-12);
  CS(unit_dimension("m3"), std::string("volume"));
  CD(unit_factor("l"), 0.001, 1e-12);
  CS(unit_dimension("l"), std::string("volume"));
  CD(unit_factor("ml"), 1e-06, 1e-12);
  CS(unit_dimension("ml"), std::string("volume"));
  CD(unit_factor("cl"), 1e-05, 1e-12);
  CS(unit_dimension("cl"), std::string("volume"));
  CD(unit_factor("dl"), 0.0001, 1e-12);
  CS(unit_dimension("dl"), std::string("volume"));
  CD(unit_factor("cm3"), 1e-06, 1e-12);
  CS(unit_dimension("cm3"), std::string("volume"));
  CD(unit_factor("mm3"), 1e-09, 1e-12);
  CS(unit_dimension("mm3"), std::string("volume"));
  CD(unit_factor("km3"), 1000000000.0, 1e-12);
  CS(unit_dimension("km3"), std::string("volume"));
  CD(unit_factor("gal"), 0.0037854117839999997, 1e-12);
  CS(unit_dimension("gal"), std::string("volume"));
  CD(unit_factor("qt"), 0.000946352946, 1e-12);
  CS(unit_dimension("qt"), std::string("volume"));
  CD(unit_factor("pt"), 0.000473176473, 1e-12);
  CS(unit_dimension("pt"), std::string("volume"));
  CD(unit_factor("cup"), 0.0002365882365, 1e-12);
  CS(unit_dimension("cup"), std::string("volume"));
  CD(unit_factor("floz"), 2.9573529562499998e-05, 1e-12);
  CS(unit_dimension("floz"), std::string("volume"));
  CD(unit_factor("tbsp"), 1.478676478125e-05, 1e-12);
  CS(unit_dimension("tbsp"), std::string("volume"));
  CD(unit_factor("tsp"), 4.92892159375e-06, 1e-12);
  CS(unit_dimension("tsp"), std::string("volume"));
  CD(unit_factor("gal_imp"), 0.00454609, 1e-12);
  CS(unit_dimension("gal_imp"), std::string("volume"));
  CD(unit_factor("floz_imp"), 2.84130625e-05, 1e-12);
  CS(unit_dimension("floz_imp"), std::string("volume"));
  CD(unit_factor("bbl"), 0.15898729492799998, 1e-12);
  CS(unit_dimension("bbl"), std::string("volume"));
  CD(unit_factor("ft3"), 0.028316846592, 1e-12);
  CS(unit_dimension("ft3"), std::string("volume"));
  CD(unit_factor("in3"), 1.6387064e-05, 1e-12);
  CS(unit_dimension("in3"), std::string("volume"));
  CD(unit_factor("yd3"), 0.764554857984, 1e-12);
  CS(unit_dimension("yd3"), std::string("volume"));
  CD(unit_factor("kg"), 1.0, 1e-12);
  CS(unit_dimension("kg"), std::string("mass"));
  CD(unit_factor("g"), 0.001, 1e-12);
  CS(unit_dimension("g"), std::string("mass"));
  CD(unit_factor("mg"), 1e-06, 1e-12);
  CS(unit_dimension("mg"), std::string("mass"));
  CD(unit_factor("ug"), 1e-09, 1e-12);
  CS(unit_dimension("ug"), std::string("mass"));
  CD(unit_factor("t"), 1000.0, 1e-12);
  CS(unit_dimension("t"), std::string("mass"));
  CD(unit_factor("lb"), 0.45359236999999997, 1e-12);
  CS(unit_dimension("lb"), std::string("mass"));
  CD(unit_factor("oz"), 0.028349523124999998, 1e-12);
  CS(unit_dimension("oz"), std::string("mass"));
  CD(unit_factor("st"), 6.3502931799999995, 1e-12);
  CS(unit_dimension("st"), std::string("mass"));
  CD(unit_factor("ton_us"), 907.1847399999999, 1e-12);
  CS(unit_dimension("ton_us"), std::string("mass"));
  CD(unit_factor("ton_uk"), 1016.0469088, 1e-12);
  CS(unit_dimension("ton_uk"), std::string("mass"));
  CD(unit_factor("gr"), 6.479891e-05, 1e-12);
  CS(unit_dimension("gr"), std::string("mass"));
  CD(unit_factor("ct"), 0.0002, 1e-12);
  CS(unit_dimension("ct"), std::string("mass"));
  CD(unit_factor("s"), 1.0, 1e-12);
  CS(unit_dimension("s"), std::string("time"));
  CD(unit_factor("ms"), 0.001, 1e-12);
  CS(unit_dimension("ms"), std::string("time"));
  CD(unit_factor("us"), 1e-06, 1e-12);
  CS(unit_dimension("us"), std::string("time"));
  CD(unit_factor("ns"), 1e-09, 1e-12);
  CS(unit_dimension("ns"), std::string("time"));
  CD(unit_factor("min"), 60.0, 1e-12);
  CS(unit_dimension("min"), std::string("time"));
  CD(unit_factor("h"), 3600.0, 1e-12);
  CS(unit_dimension("h"), std::string("time"));
  CD(unit_factor("d"), 86400.0, 1e-12);
  CS(unit_dimension("d"), std::string("time"));
  CD(unit_factor("wk"), 604800.0, 1e-12);
  CS(unit_dimension("wk"), std::string("time"));
  CD(unit_factor("fortnight"), 1209600.0, 1e-12);
  CS(unit_dimension("fortnight"), std::string("time"));
  CD(unit_factor("yr"), 31557600.0, 1e-12);
  CS(unit_dimension("yr"), std::string("time"));
  CD(unit_factor("month"), 2629800.0, 1e-12);
  CS(unit_dimension("month"), std::string("time"));
  CD(unit_factor("K"), 1.0, 1e-12);
  CS(unit_dimension("K"), std::string("temperature"));
  CD(unit_factor("degC"), NaN, 1e-12);
  CS(unit_dimension("degC"), std::string("temperature"));
  CD(unit_factor("degF"), NaN, 1e-12);
  CS(unit_dimension("degF"), std::string("temperature"));
  CD(unit_factor("degR"), 0.5555555555555556, 1e-12);
  CS(unit_dimension("degR"), std::string("temperature"));
  CD(unit_factor("m/s"), 1.0, 1e-12);
  CS(unit_dimension("m/s"), std::string("speed"));
  CD(unit_factor("km/h"), 0.2777777777777778, 1e-12);
  CS(unit_dimension("km/h"), std::string("speed"));
  CD(unit_factor("mph"), 0.44703999999999994, 1e-12);
  CS(unit_dimension("mph"), std::string("speed"));
  CD(unit_factor("kn"), 0.5144444444444445, 1e-12);
  CS(unit_dimension("kn"), std::string("speed"));
  CD(unit_factor("ft/s"), 0.30479999999999996, 1e-12);
  CS(unit_dimension("ft/s"), std::string("speed"));
  CD(unit_factor("cm/s"), 0.01, 1e-12);
  CS(unit_dimension("cm/s"), std::string("speed"));
  CD(unit_factor("km/s"), 1000.0, 1e-12);
  CS(unit_dimension("km/s"), std::string("speed"));
  CD(unit_factor("mm/s"), 0.001, 1e-12);
  CS(unit_dimension("mm/s"), std::string("speed"));
  CD(unit_factor("m/s2"), 1.0, 1e-12);
  CS(unit_dimension("m/s2"), std::string("acceleration"));
  CD(unit_factor("g0"), 9.80665, 1e-12);
  CS(unit_dimension("g0"), std::string("acceleration"));
  CD(unit_factor("ft/s2"), 0.30479999999999996, 1e-12);
  CS(unit_dimension("ft/s2"), std::string("acceleration"));
  CD(unit_factor("cm/s2"), 0.01, 1e-12);
  CS(unit_dimension("cm/s2"), std::string("acceleration"));
  CD(unit_factor("N"), 1.0, 1e-12);
  CS(unit_dimension("N"), std::string("force"));
  CD(unit_factor("kN"), 1000.0, 1e-12);
  CS(unit_dimension("kN"), std::string("force"));
  CD(unit_factor("mN"), 0.001, 1e-12);
  CS(unit_dimension("mN"), std::string("force"));
  CD(unit_factor("dyn"), 1e-05, 1e-12);
  CS(unit_dimension("dyn"), std::string("force"));
  CD(unit_factor("lbf"), 4.4482216152605, 1e-12);
  CS(unit_dimension("lbf"), std::string("force"));
  CD(unit_factor("kgf"), 9.80665, 1e-12);
  CS(unit_dimension("kgf"), std::string("force"));
  CD(unit_factor("pdl"), 0.138254954376, 1e-12);
  CS(unit_dimension("pdl"), std::string("force"));
  CD(unit_factor("Pa"), 1.0, 1e-12);
  CS(unit_dimension("Pa"), std::string("pressure"));
  CD(unit_factor("kPa"), 1000.0, 1e-12);
  CS(unit_dimension("kPa"), std::string("pressure"));
  CD(unit_factor("MPa"), 1000000.0, 1e-12);
  CS(unit_dimension("MPa"), std::string("pressure"));
  CD(unit_factor("GPa"), 1000000000.0, 1e-12);
  CS(unit_dimension("GPa"), std::string("pressure"));
  CD(unit_factor("hPa"), 100.0, 1e-12);
  CS(unit_dimension("hPa"), std::string("pressure"));
  CD(unit_factor("bar"), 100000.0, 1e-12);
  CS(unit_dimension("bar"), std::string("pressure"));
  CD(unit_factor("mbar"), 100.0, 1e-12);
  CS(unit_dimension("mbar"), std::string("pressure"));
  CD(unit_factor("atm"), 101325.0, 1e-12);
  CS(unit_dimension("atm"), std::string("pressure"));
  CD(unit_factor("psi"), 6894.757293168361, 1e-12);
  CS(unit_dimension("psi"), std::string("pressure"));
  CD(unit_factor("ksi"), 6894757.29316836, 1e-12);
  CS(unit_dimension("ksi"), std::string("pressure"));
  CD(unit_factor("torr"), 133.32236842105263, 1e-12);
  CS(unit_dimension("torr"), std::string("pressure"));
  CD(unit_factor("mmHg"), 133.322387415, 1e-12);
  CS(unit_dimension("mmHg"), std::string("pressure"));
  CD(unit_factor("inHg"), 3386.388640341, 1e-12);
  CS(unit_dimension("inHg"), std::string("pressure"));
  CD(unit_factor("J"), 1.0, 1e-12);
  CS(unit_dimension("J"), std::string("energy"));
  CD(unit_factor("kJ"), 1000.0, 1e-12);
  CS(unit_dimension("kJ"), std::string("energy"));
  CD(unit_factor("MJ"), 1000000.0, 1e-12);
  CS(unit_dimension("MJ"), std::string("energy"));
  CD(unit_factor("GJ"), 1000000000.0, 1e-12);
  CS(unit_dimension("GJ"), std::string("energy"));
  CD(unit_factor("mJ"), 0.001, 1e-12);
  CS(unit_dimension("mJ"), std::string("energy"));
  CD(unit_factor("cal"), 4.184, 1e-12);
  CS(unit_dimension("cal"), std::string("energy"));
  CD(unit_factor("kcal"), 4184.0, 1e-12);
  CS(unit_dimension("kcal"), std::string("energy"));
  CD(unit_factor("Wh"), 3600.0, 1e-12);
  CS(unit_dimension("Wh"), std::string("energy"));
  CD(unit_factor("kWh"), 3600000.0, 1e-12);
  CS(unit_dimension("kWh"), std::string("energy"));
  CD(unit_factor("eV"), 1.602176634e-19, 1e-12);
  CS(unit_dimension("eV"), std::string("energy"));
  CD(unit_factor("erg"), 1e-07, 1e-12);
  CS(unit_dimension("erg"), std::string("energy"));
  CD(unit_factor("BTU"), 1055.05585262, 1e-12);
  CS(unit_dimension("BTU"), std::string("energy"));
  CD(unit_factor("ftlbf"), 1.3558179483314001, 1e-12);
  CS(unit_dimension("ftlbf"), std::string("energy"));
  CD(unit_factor("W"), 1.0, 1e-12);
  CS(unit_dimension("W"), std::string("power"));
  CD(unit_factor("kW"), 1000.0, 1e-12);
  CS(unit_dimension("kW"), std::string("power"));
  CD(unit_factor("MW"), 1000000.0, 1e-12);
  CS(unit_dimension("MW"), std::string("power"));
  CD(unit_factor("GW"), 1000000000.0, 1e-12);
  CS(unit_dimension("GW"), std::string("power"));
  CD(unit_factor("mW"), 0.001, 1e-12);
  CS(unit_dimension("mW"), std::string("power"));
  CD(unit_factor("hp"), 745.6998715822701, 1e-12);
  CS(unit_dimension("hp"), std::string("power"));
  CD(unit_factor("hp_metric"), 735.49875, 1e-12);
  CS(unit_dimension("hp_metric"), std::string("power"));
  CD(unit_factor("BTU/h"), 0.2930710701722222, 1e-12);
  CS(unit_dimension("BTU/h"), std::string("power"));
  CD(unit_factor("Hz"), 1.0, 1e-12);
  CS(unit_dimension("Hz"), std::string("frequency"));
  CD(unit_factor("mHz"), 0.001, 1e-12);
  CS(unit_dimension("mHz"), std::string("frequency"));
  CD(unit_factor("kHz"), 1000.0, 1e-12);
  CS(unit_dimension("kHz"), std::string("frequency"));
  CD(unit_factor("MHz"), 1000000.0, 1e-12);
  CS(unit_dimension("MHz"), std::string("frequency"));
  CD(unit_factor("GHz"), 1000000000.0, 1e-12);
  CS(unit_dimension("GHz"), std::string("frequency"));
  CD(unit_factor("THz"), 1000000000000.0, 1e-12);
  CS(unit_dimension("THz"), std::string("frequency"));
  CD(unit_factor("rpm"), 0.016666666666666666, 1e-12);
  CS(unit_dimension("rpm"), std::string("frequency"));
  CD(unit_factor("rad"), 1.0, 1e-12);
  CS(unit_dimension("rad"), std::string("angle"));
  CD(unit_factor("deg"), 0.017453292519943295, 1e-12);
  CS(unit_dimension("deg"), std::string("angle"));
  CD(unit_factor("grad"), 0.015707963267948967, 1e-12);
  CS(unit_dimension("grad"), std::string("angle"));
  CD(unit_factor("arcmin"), 0.0002908882086657216, 1e-12);
  CS(unit_dimension("arcmin"), std::string("angle"));
  CD(unit_factor("arcsec"), 4.84813681109536e-06, 1e-12);
  CS(unit_dimension("arcsec"), std::string("angle"));
  CD(unit_factor("turn"), 6.283185307179586, 1e-12);
  CS(unit_dimension("turn"), std::string("angle"));
  CD(unit_factor("B"), 1.0, 1e-12);
  CS(unit_dimension("B"), std::string("data"));
  CD(unit_factor("kB"), 1000.0, 1e-12);
  CS(unit_dimension("kB"), std::string("data"));
  CD(unit_factor("MB"), 1000000.0, 1e-12);
  CS(unit_dimension("MB"), std::string("data"));
  CD(unit_factor("GB"), 1000000000.0, 1e-12);
  CS(unit_dimension("GB"), std::string("data"));
  CD(unit_factor("TB"), 1000000000000.0, 1e-12);
  CS(unit_dimension("TB"), std::string("data"));
  CD(unit_factor("PB"), 1000000000000000.0, 1e-12);
  CS(unit_dimension("PB"), std::string("data"));
  CD(unit_factor("EB"), 1e+18, 1e-12);
  CS(unit_dimension("EB"), std::string("data"));
  CD(unit_factor("KiB"), 1024.0, 1e-12);
  CS(unit_dimension("KiB"), std::string("data"));
  CD(unit_factor("MiB"), 1048576.0, 1e-12);
  CS(unit_dimension("MiB"), std::string("data"));
  CD(unit_factor("GiB"), 1073741824.0, 1e-12);
  CS(unit_dimension("GiB"), std::string("data"));
  CD(unit_factor("TiB"), 1099511627776.0, 1e-12);
  CS(unit_dimension("TiB"), std::string("data"));
  CD(unit_factor("PiB"), 1125899906842624.0, 1e-12);
  CS(unit_dimension("PiB"), std::string("data"));
  CD(unit_factor("EiB"), 1.152921504606847e+18, 1e-12);
  CS(unit_dimension("EiB"), std::string("data"));
  CD(unit_factor("bit"), 0.125, 1e-12);
  CS(unit_dimension("bit"), std::string("data"));
  CD(unit_factor("kbit"), 125.0, 1e-12);
  CS(unit_dimension("kbit"), std::string("data"));
  CD(unit_factor("Mbit"), 125000.0, 1e-12);
  CS(unit_dimension("Mbit"), std::string("data"));
  CD(unit_factor("Gbit"), 125000000.0, 1e-12);
  CS(unit_dimension("Gbit"), std::string("data"));
  CD(unit_factor("Tbit"), 125000000000.0, 1e-12);
  CS(unit_dimension("Tbit"), std::string("data"));
  CD(unit_factor("Kibit"), 128.0, 1e-12);
  CS(unit_dimension("Kibit"), std::string("data"));
  CD(unit_factor("Mibit"), 131072.0, 1e-12);
  CS(unit_dimension("Mibit"), std::string("data"));
  CD(unit_factor("Gibit"), 134217728.0, 1e-12);
  CS(unit_dimension("Gibit"), std::string("data"));
  CD(unit_factor("bit/s"), 1.0, 1e-12);
  CS(unit_dimension("bit/s"), std::string("data_rate"));
  CD(unit_factor("kbit/s"), 1000.0, 1e-12);
  CS(unit_dimension("kbit/s"), std::string("data_rate"));
  CD(unit_factor("Mbit/s"), 1000000.0, 1e-12);
  CS(unit_dimension("Mbit/s"), std::string("data_rate"));
  CD(unit_factor("Gbit/s"), 1000000000.0, 1e-12);
  CS(unit_dimension("Gbit/s"), std::string("data_rate"));
  CD(unit_factor("Tbit/s"), 1000000000000.0, 1e-12);
  CS(unit_dimension("Tbit/s"), std::string("data_rate"));
  CD(unit_factor("B/s"), 8.0, 1e-12);
  CS(unit_dimension("B/s"), std::string("data_rate"));
  CD(unit_factor("kB/s"), 8000.0, 1e-12);
  CS(unit_dimension("kB/s"), std::string("data_rate"));
  CD(unit_factor("MB/s"), 8000000.0, 1e-12);
  CS(unit_dimension("MB/s"), std::string("data_rate"));
  CD(unit_factor("GB/s"), 8000000000.0, 1e-12);
  CS(unit_dimension("GB/s"), std::string("data_rate"));
  CD(unit_factor("KiB/s"), 8192.0, 1e-12);
  CS(unit_dimension("KiB/s"), std::string("data_rate"));
  CD(unit_factor("MiB/s"), 8388608.0, 1e-12);
  CS(unit_dimension("MiB/s"), std::string("data_rate"));
  CD(unit_factor("GiB/s"), 8589934592.0, 1e-12);
  CS(unit_dimension("GiB/s"), std::string("data_rate"));
  CD(unit_factor("L/100km"), 1.0, 1e-12);
  CS(unit_dimension("L/100km"), std::string("fuel_economy"));
  CD(unit_factor("km/L"), NaN, 1e-12);
  CS(unit_dimension("km/L"), std::string("fuel_economy"));
  CD(unit_factor("mpg"), NaN, 1e-12);
  CS(unit_dimension("mpg"), std::string("fuel_economy"));
  CD(unit_factor("mpg_imp"), NaN, 1e-12);
  CS(unit_dimension("mpg_imp"), std::string("fuel_economy"));
  CD(unit_factor("kg/m3"), 1.0, 1e-12);
  CS(unit_dimension("kg/m3"), std::string("density"));
  CD(unit_factor("g/cm3"), 1000.0, 1e-12);
  CS(unit_dimension("g/cm3"), std::string("density"));
  CD(unit_factor("g/ml"), 1000.0, 1e-12);
  CS(unit_dimension("g/ml"), std::string("density"));
  CD(unit_factor("kg/l"), 1000.0, 1e-12);
  CS(unit_dimension("kg/l"), std::string("density"));
  CD(unit_factor("g/l"), 1.0, 1e-12);
  CS(unit_dimension("g/l"), std::string("density"));
  CD(unit_factor("lb/ft3"), 16.018463373960138, 1e-12);
  CS(unit_dimension("lb/ft3"), std::string("density"));
  CD(unit_factor("lb/in3"), 27679.90471020312, 1e-12);
  CS(unit_dimension("lb/in3"), std::string("density"));
  CD(unit_factor("lb/gal"), 119.82642731689663, 1e-12);
  CS(unit_dimension("lb/gal"), std::string("density"));
  CD(unit_factor("Nm"), 1.0, 1e-12);
  CS(unit_dimension("Nm"), std::string("torque"));
  CD(unit_factor("kgfm"), 9.80665, 1e-12);
  CS(unit_dimension("kgfm"), std::string("torque"));
  CD(unit_factor("lbfft"), 1.3558179483314001, 1e-12);
  CS(unit_dimension("lbfft"), std::string("torque"));
  CD(unit_factor("lbfin"), 0.11298482902761668, 1e-12);
  CS(unit_dimension("lbfin"), std::string("torque"));
  CD(unit_factor("dyncm"), 1e-07, 1e-12);
  CS(unit_dimension("dyncm"), std::string("torque"));
  CD(unit_factor("lx"), 1.0, 1e-12);
  CS(unit_dimension("lx"), std::string("illuminance"));
  CD(unit_factor("klx"), 1000.0, 1e-12);
  CS(unit_dimension("klx"), std::string("illuminance"));
  CD(unit_factor("fc"), 10.763910416709722, 1e-12);
  CS(unit_dimension("fc"), std::string("illuminance"));
  CD(unit_factor("phot"), 10000.0, 1e-12);
  CS(unit_dimension("phot"), std::string("illuminance"));
  CD(unit_factor("Gy"), 1.0, 1e-12);
  CS(unit_dimension("Gy"), std::string("absorbed_dose"));
  CD(unit_factor("mGy"), 0.001, 1e-12);
  CS(unit_dimension("mGy"), std::string("absorbed_dose"));
  CD(unit_factor("rad_dose"), 0.01, 1e-12);
  CS(unit_dimension("rad_dose"), std::string("absorbed_dose"));
  CD(unit_factor("Sv"), 1.0, 1e-12);
  CS(unit_dimension("Sv"), std::string("dose_equivalent"));
  CD(unit_factor("mSv"), 0.001, 1e-12);
  CS(unit_dimension("mSv"), std::string("dose_equivalent"));
  CD(unit_factor("uSv"), 1e-06, 1e-12);
  CS(unit_dimension("uSv"), std::string("dose_equivalent"));
  CD(unit_factor("rem"), 0.01, 1e-12);
  CS(unit_dimension("rem"), std::string("dose_equivalent"));
  CD(unit_factor("Bq"), 1.0, 1e-12);
  CS(unit_dimension("Bq"), std::string("radioactivity"));
  CD(unit_factor("kBq"), 1000.0, 1e-12);
  CS(unit_dimension("kBq"), std::string("radioactivity"));
  CD(unit_factor("MBq"), 1000000.0, 1e-12);
  CS(unit_dimension("MBq"), std::string("radioactivity"));
  CD(unit_factor("GBq"), 1000000000.0, 1e-12);
  CS(unit_dimension("GBq"), std::string("radioactivity"));
  CD(unit_factor("Ci"), 37000000000.0, 1e-12);
  CS(unit_dimension("Ci"), std::string("radioactivity"));
  CD(unit_factor("mCi"), 37000000.0, 1e-12);
  CS(unit_dimension("mCi"), std::string("radioactivity"));
  CD(unit_factor("uCi"), 37000.0, 1e-12);
  CS(unit_dimension("uCi"), std::string("radioactivity"));
  CD(unit_factor("C"), 1.0, 1e-12);
  CS(unit_dimension("C"), std::string("charge"));
  CD(unit_factor("mC"), 0.001, 1e-12);
  CS(unit_dimension("mC"), std::string("charge"));
  CD(unit_factor("uC"), 1e-06, 1e-12);
  CS(unit_dimension("uC"), std::string("charge"));
  CD(unit_factor("nC"), 1e-09, 1e-12);
  CS(unit_dimension("nC"), std::string("charge"));
  CD(unit_factor("Ah"), 3600.0, 1e-12);
  CS(unit_dimension("Ah"), std::string("charge"));
  CD(unit_factor("mAh"), 3.6, 1e-12);
  CS(unit_dimension("mAh"), std::string("charge"));
  CD(unit_factor("A"), 1.0, 1e-12);
  CS(unit_dimension("A"), std::string("current"));
  CD(unit_factor("mA"), 0.001, 1e-12);
  CS(unit_dimension("mA"), std::string("current"));
  CD(unit_factor("uA"), 1e-06, 1e-12);
  CS(unit_dimension("uA"), std::string("current"));
  CD(unit_factor("kA"), 1000.0, 1e-12);
  CS(unit_dimension("kA"), std::string("current"));
  CD(unit_factor("V"), 1.0, 1e-12);
  CS(unit_dimension("V"), std::string("voltage"));
  CD(unit_factor("mV"), 0.001, 1e-12);
  CS(unit_dimension("mV"), std::string("voltage"));
  CD(unit_factor("uV"), 1e-06, 1e-12);
  CS(unit_dimension("uV"), std::string("voltage"));
  CD(unit_factor("kV"), 1000.0, 1e-12);
  CS(unit_dimension("kV"), std::string("voltage"));
  CD(unit_factor("MV"), 1000000.0, 1e-12);
  CS(unit_dimension("MV"), std::string("voltage"));
  CD(unit_factor("ohm"), 1.0, 1e-12);
  CS(unit_dimension("ohm"), std::string("resistance"));
  CD(unit_factor("mohm"), 0.001, 1e-12);
  CS(unit_dimension("mohm"), std::string("resistance"));
  CD(unit_factor("kohm"), 1000.0, 1e-12);
  CS(unit_dimension("kohm"), std::string("resistance"));
  CD(unit_factor("Mohm"), 1000000.0, 1e-12);
  CS(unit_dimension("Mohm"), std::string("resistance"));
  CD(unit_factor("F"), 1.0, 1e-12);
  CS(unit_dimension("F"), std::string("capacitance"));
  CD(unit_factor("mF"), 0.001, 1e-12);
  CS(unit_dimension("mF"), std::string("capacitance"));
  CD(unit_factor("uF"), 1e-06, 1e-12);
  CS(unit_dimension("uF"), std::string("capacitance"));
  CD(unit_factor("nF"), 1e-09, 1e-12);
  CS(unit_dimension("nF"), std::string("capacitance"));
  CD(unit_factor("pF"), 1e-12, 1e-12);
  CS(unit_dimension("pF"), std::string("capacitance"));
  CD(unit_factor("H"), 1.0, 1e-12);
  CS(unit_dimension("H"), std::string("inductance"));
  CD(unit_factor("mH"), 0.001, 1e-12);
  CS(unit_dimension("mH"), std::string("inductance"));
  CD(unit_factor("uH"), 1e-06, 1e-12);
  CS(unit_dimension("uH"), std::string("inductance"));
  CD(unit_factor("nH"), 1e-09, 1e-12);
  CS(unit_dimension("nH"), std::string("inductance"));
  CD(unit_factor("S"), 1.0, 1e-12);
  CS(unit_dimension("S"), std::string("conductance"));
  CD(unit_factor("mS"), 0.001, 1e-12);
  CS(unit_dimension("mS"), std::string("conductance"));
  CD(unit_factor("T"), 1.0, 1e-12);
  CS(unit_dimension("T"), std::string("magnetic_flux_density"));
  CD(unit_factor("mT"), 0.001, 1e-12);
  CS(unit_dimension("mT"), std::string("magnetic_flux_density"));
  CD(unit_factor("uT"), 1e-06, 1e-12);
  CS(unit_dimension("uT"), std::string("magnetic_flux_density"));
  CD(unit_factor("nT"), 1e-09, 1e-12);
  CS(unit_dimension("nT"), std::string("magnetic_flux_density"));
  CD(unit_factor("G"), 0.0001, 1e-12);
  CS(unit_dimension("G"), std::string("magnetic_flux_density"));
  CD(unit_factor("Wb"), 1.0, 1e-12);
  CS(unit_dimension("Wb"), std::string("magnetic_flux"));
  CD(unit_factor("mWb"), 0.001, 1e-12);
  CS(unit_dimension("mWb"), std::string("magnetic_flux"));
  CD(unit_factor("uWb"), 1e-06, 1e-12);
  CS(unit_dimension("uWb"), std::string("magnetic_flux"));
  CD(unit_factor("Mx"), 1e-08, 1e-12);
  CS(unit_dimension("Mx"), std::string("magnetic_flux"));
  CS(unit_dimension("L"), std::string("volume"));
  CS(unit_dimension("mL"), std::string("volume"));
  CS(unit_dimension("kph"), std::string("speed"));
  CS(unit_dimension("kmh"), std::string("speed"));
  CS(unit_dimension("lbs"), std::string("mass"));
  CS(unit_dimension("sec"), std::string("time"));
  CS(unit_dimension("hr"), std::string("time"));
  CS(unit_dimension("mpg_us"), std::string("fuel_economy"));
  CS(unit_dimension("bps"), std::string("data_rate"));
  CS(unit_dimension("Mbps"), std::string("data_rate"));
  CS(unit_dimension("Gbps"), std::string("data_rate"));
  CS(unit_dimension("N*m"), std::string("torque"));
  CS(unit_dimension("lbf*ft"), std::string("torque"));
  CS(unit_dimension("m^2"), std::string("area"));
  CS(unit_dimension("m/s^2"), std::string("acceleration"));
  CS(unit_dimension("Gal"), std::string("acceleration"));
  CS(unit_dimension("knot"), std::string("speed"));
  CS(unit_dimension("knots"), std::string("speed"));
  CS(unit_dimension("celsius"), std::string("temperature"));
  CS(unit_dimension("fahrenheit"), std::string("temperature"));
  CS(unit_dimension("kelvin"), std::string("temperature"));
  CS(unit_dimension("kilometers"), std::string("length"));
  CS(unit_dimension("feet"), std::string("length"));
  CS(unit_dimension("inches"), std::string("length"));
  CS(unit_dimension("miles"), std::string("length"));
  CS(unit_dimension("pounds"), std::string("mass"));
  CS(unit_dimension("gallons"), std::string("volume"));
  CS(unit_dimension("meters"), std::string("length"));
  CS(unit_dimension("bytes"), std::string("data"));
  CS(unit_dimension("hours"), std::string("time"));
  CS(unit_dimension("minutes"), std::string("time"));
  CS(unit_dimension("seconds"), std::string("time"));
  CS(unit_dimension("watts"), std::string("power"));
  CS(unit_dimension("joules"), std::string("energy"));
  CS(unit_dimension("horsepower"), std::string("power"));
  CS(unit_dimension("tonnes"), std::string("mass"));
  CD(unit_factor("nosuch"), NaN, 1e-09);
  CD(unit_factor("degC"), NaN, 1e-09);
  CD(unit_factor("mpg"), NaN, 1e-09);
  CD(unit_factor(""), NaN, 1e-09);
  CS(unit_dimension("nosuch"), std::string(""));
  CS(unit_dimension(""), std::string(""));
  CS(unit_dimension("  MB "), std::string("data"));
  CS(unit_dimension("mb"), std::string(""));
  CT(units_of("length"), std::vector<std::string>{std::string("m"), std::string("km"), std::string("cm"), std::string("mm"), std::string("um"), std::string("nm"), std::string("pm"), std::string("in"), std::string("ft"), std::string("yd"), std::string("mi"), std::string("nmi"), std::string("angstrom"), std::string("mil"), std::string("fathom"), std::string("furlong"), std::string("au"), std::string("ly"), std::string("pc")});
  CT(units_of("area"), std::vector<std::string>{std::string("m2"), std::string("km2"), std::string("cm2"), std::string("mm2"), std::string("ha"), std::string("acre"), std::string("in2"), std::string("ft2"), std::string("yd2"), std::string("mi2")});
  CT(units_of("volume"), std::vector<std::string>{std::string("m3"), std::string("l"), std::string("ml"), std::string("cl"), std::string("dl"), std::string("cm3"), std::string("mm3"), std::string("km3"), std::string("gal"), std::string("qt"), std::string("pt"), std::string("cup"), std::string("floz"), std::string("tbsp"), std::string("tsp"), std::string("gal_imp"), std::string("floz_imp"), std::string("bbl"), std::string("ft3"), std::string("in3"), std::string("yd3")});
  CT(units_of("mass"), std::vector<std::string>{std::string("kg"), std::string("g"), std::string("mg"), std::string("ug"), std::string("t"), std::string("lb"), std::string("oz"), std::string("st"), std::string("ton_us"), std::string("ton_uk"), std::string("gr"), std::string("ct")});
  CT(units_of("time"), std::vector<std::string>{std::string("s"), std::string("ms"), std::string("us"), std::string("ns"), std::string("min"), std::string("h"), std::string("d"), std::string("wk"), std::string("fortnight"), std::string("yr"), std::string("month")});
  CT(units_of("temperature"), std::vector<std::string>{std::string("K"), std::string("degC"), std::string("degF"), std::string("degR")});
  CT(units_of("speed"), std::vector<std::string>{std::string("m/s"), std::string("km/h"), std::string("mph"), std::string("kn"), std::string("ft/s"), std::string("cm/s"), std::string("km/s"), std::string("mm/s")});
  CT(units_of("acceleration"), std::vector<std::string>{std::string("m/s2"), std::string("g0"), std::string("ft/s2"), std::string("cm/s2")});
  CT(units_of("force"), std::vector<std::string>{std::string("N"), std::string("kN"), std::string("mN"), std::string("dyn"), std::string("lbf"), std::string("kgf"), std::string("pdl")});
  CT(units_of("pressure"), std::vector<std::string>{std::string("Pa"), std::string("kPa"), std::string("MPa"), std::string("GPa"), std::string("hPa"), std::string("bar"), std::string("mbar"), std::string("atm"), std::string("psi"), std::string("ksi"), std::string("torr"), std::string("mmHg"), std::string("inHg")});
  CT(units_of("energy"), std::vector<std::string>{std::string("J"), std::string("kJ"), std::string("MJ"), std::string("GJ"), std::string("mJ"), std::string("cal"), std::string("kcal"), std::string("Wh"), std::string("kWh"), std::string("eV"), std::string("erg"), std::string("BTU"), std::string("ftlbf")});
  CT(units_of("power"), std::vector<std::string>{std::string("W"), std::string("kW"), std::string("MW"), std::string("GW"), std::string("mW"), std::string("hp"), std::string("hp_metric"), std::string("BTU/h")});
  CT(units_of("frequency"), std::vector<std::string>{std::string("Hz"), std::string("mHz"), std::string("kHz"), std::string("MHz"), std::string("GHz"), std::string("THz"), std::string("rpm")});
  CT(units_of("angle"), std::vector<std::string>{std::string("rad"), std::string("deg"), std::string("grad"), std::string("arcmin"), std::string("arcsec"), std::string("turn")});
  CT(units_of("data"), std::vector<std::string>{std::string("B"), std::string("kB"), std::string("MB"), std::string("GB"), std::string("TB"), std::string("PB"), std::string("EB"), std::string("KiB"), std::string("MiB"), std::string("GiB"), std::string("TiB"), std::string("PiB"), std::string("EiB"), std::string("bit"), std::string("kbit"), std::string("Mbit"), std::string("Gbit"), std::string("Tbit"), std::string("Kibit"), std::string("Mibit"), std::string("Gibit")});
  CT(units_of("data_rate"), std::vector<std::string>{std::string("bit/s"), std::string("kbit/s"), std::string("Mbit/s"), std::string("Gbit/s"), std::string("Tbit/s"), std::string("B/s"), std::string("kB/s"), std::string("MB/s"), std::string("GB/s"), std::string("KiB/s"), std::string("MiB/s"), std::string("GiB/s")});
  CT(units_of("fuel_economy"), std::vector<std::string>{std::string("L/100km"), std::string("km/L"), std::string("mpg"), std::string("mpg_imp")});
  CT(units_of("density"), std::vector<std::string>{std::string("kg/m3"), std::string("g/cm3"), std::string("g/ml"), std::string("kg/l"), std::string("g/l"), std::string("lb/ft3"), std::string("lb/in3"), std::string("lb/gal")});
  CT(units_of("torque"), std::vector<std::string>{std::string("Nm"), std::string("kgfm"), std::string("lbfft"), std::string("lbfin"), std::string("dyncm")});
  CT(units_of("illuminance"), std::vector<std::string>{std::string("lx"), std::string("klx"), std::string("fc"), std::string("phot")});
  CT(units_of("absorbed_dose"), std::vector<std::string>{std::string("Gy"), std::string("mGy"), std::string("rad_dose")});
  CT(units_of("dose_equivalent"), std::vector<std::string>{std::string("Sv"), std::string("mSv"), std::string("uSv"), std::string("rem")});
  CT(units_of("radioactivity"), std::vector<std::string>{std::string("Bq"), std::string("kBq"), std::string("MBq"), std::string("GBq"), std::string("Ci"), std::string("mCi"), std::string("uCi")});
  CT(units_of("charge"), std::vector<std::string>{std::string("C"), std::string("mC"), std::string("uC"), std::string("nC"), std::string("Ah"), std::string("mAh")});
  CT(units_of("current"), std::vector<std::string>{std::string("A"), std::string("mA"), std::string("uA"), std::string("kA")});
  CT(units_of("voltage"), std::vector<std::string>{std::string("V"), std::string("mV"), std::string("uV"), std::string("kV"), std::string("MV")});
  CT(units_of("resistance"), std::vector<std::string>{std::string("ohm"), std::string("mohm"), std::string("kohm"), std::string("Mohm")});
  CT(units_of("capacitance"), std::vector<std::string>{std::string("F"), std::string("mF"), std::string("uF"), std::string("nF"), std::string("pF")});
  CT(units_of("inductance"), std::vector<std::string>{std::string("H"), std::string("mH"), std::string("uH"), std::string("nH")});
  CT(units_of("conductance"), std::vector<std::string>{std::string("S"), std::string("mS")});
  CT(units_of("magnetic_flux_density"), std::vector<std::string>{std::string("T"), std::string("mT"), std::string("uT"), std::string("nT"), std::string("G")});
  CT(units_of("magnetic_flux"), std::vector<std::string>{std::string("Wb"), std::string("mWb"), std::string("uWb"), std::string("Mx")});
  CT(units_of("nosuch"), std::vector<std::string>{});
  CT(units_of("LENGTH"), std::vector<std::string>{std::string("m"), std::string("km"), std::string("cm"), std::string("mm"), std::string("um"), std::string("nm"), std::string("pm"), std::string("in"), std::string("ft"), std::string("yd"), std::string("mi"), std::string("nmi"), std::string("angstrom"), std::string("mil"), std::string("fathom"), std::string("furlong"), std::string("au"), std::string("ly"), std::string("pc")});
  CT(units_of(" mass "), std::vector<std::string>{std::string("kg"), std::string("g"), std::string("mg"), std::string("ug"), std::string("t"), std::string("lb"), std::string("oz"), std::string("st"), std::string("ton_us"), std::string("ton_uk"), std::string("gr"), std::string("ct")});
  CT(unit_dimensions(), std::vector<std::string>{std::string("length"), std::string("area"), std::string("volume"), std::string("mass"), std::string("time"), std::string("temperature"), std::string("speed"), std::string("acceleration"), std::string("force"), std::string("pressure"), std::string("energy"), std::string("power"), std::string("frequency"), std::string("angle"), std::string("data"), std::string("data_rate"), std::string("fuel_economy"), std::string("density"), std::string("torque"), std::string("illuminance"), std::string("absorbed_dose"), std::string("dose_equivalent"), std::string("radioactivity"), std::string("charge"), std::string("current"), std::string("voltage"), std::string("resistance"), std::string("capacitance"), std::string("inductance"), std::string("conductance"), std::string("magnetic_flux_density"), std::string("magnetic_flux")});
  CS(unit_dimension("°C"), std::string("temperature"));
}

TEST(text_and_format) {
  { auto r_ = parse_quantity("5 km");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("km"));
  }
  { auto r_ = parse_quantity("5km");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("km"));
  }
  { auto r_ = parse_quantity("-3.2e2 kg");
    CD(std::get<0>(r_), -320.0, 1e-12);
    CS(std::get<1>(r_), std::string("kg"));
  }
  { auto r_ = parse_quantity("+7 m/s");
    CD(std::get<0>(r_), 7.0, 1e-12);
    CS(std::get<1>(r_), std::string("m/s"));
  }
  { auto r_ = parse_quantity("  12  degC ");
    CD(std::get<0>(r_), 12.0, 1e-12);
    CS(std::get<1>(r_), std::string("degC"));
  }
  { auto r_ = parse_quantity("1.5e3m");
    CD(std::get<0>(r_), 1500.0, 1e-12);
    CS(std::get<1>(r_), std::string("m"));
  }
  { auto r_ = parse_quantity(".5 s");
    CD(std::get<0>(r_), 0.5, 1e-12);
    CS(std::get<1>(r_), std::string("s"));
  }
  { auto r_ = parse_quantity("5. s");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("s"));
  }
  { auto r_ = parse_quantity("1e3");
    CD(std::get<0>(r_), 1000.0, 1e-12);
    CS(std::get<1>(r_), std::string(""));
  }
  { auto r_ = parse_quantity("12");
    CD(std::get<0>(r_), 12.0, 1e-12);
    CS(std::get<1>(r_), std::string(""));
  }
  { auto r_ = parse_quantity("5 eV");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("eV"));
  }
  { auto r_ = parse_quantity("2e-3 eV");
    CD(std::get<0>(r_), 0.002, 1e-12);
    CS(std::get<1>(r_), std::string("eV"));
  }
  { auto r_ = parse_quantity("6.02e23 1/mol");
    CD(std::get<0>(r_), 6.02e+23, 1e-12);
    CS(std::get<1>(r_), std::string("1/mol"));
  }
  { auto r_ = parse_quantity("5e");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("e"));
  }
  { auto r_ = parse_quantity("abc");
    CD(std::get<0>(r_), NaN, 1e-12);
    CS(std::get<1>(r_), std::string(""));
  }
  { auto r_ = parse_quantity("");
    CD(std::get<0>(r_), NaN, 1e-12);
    CS(std::get<1>(r_), std::string(""));
  }
  { auto r_ = parse_quantity("-");
    CD(std::get<0>(r_), NaN, 1e-12);
    CS(std::get<1>(r_), std::string(""));
  }
  { auto r_ = parse_quantity("1 000 m");
    CD(std::get<0>(r_), 1.0, 1e-12);
    CS(std::get<1>(r_), std::string("000 m"));
  }
  { auto r_ = parse_quantity("0x10 m");
    CD(std::get<0>(r_), 0.0, 1e-12);
    CS(std::get<1>(r_), std::string("x10 m"));
  }
  { auto r_ = parse_quantity("3.5 °C");
    CD(std::get<0>(r_), 3.5, 1e-12);
    CS(std::get<1>(r_), std::string("" "\xc2" "" "\xb0" "C"));
  }
  { auto r_ = parse_quantity("1,5 m");
    CD(std::get<0>(r_), 1.0, 1e-12);
    CS(std::get<1>(r_), std::string(",5 m"));
  }
  { auto r_ = parse_quantity("5 e");
    CD(std::get<0>(r_), 5.0, 1e-12);
    CS(std::get<1>(r_), std::string("e"));
  }
  { auto r_ = parse_quantity("1.5E+2 g");
    CD(std::get<0>(r_), 150.0, 1e-12);
    CS(std::get<1>(r_), std::string("g"));
  }
  CD(convert_text("5 km", "mi"), 3.10685596118667, 1e-12);
  CD(convert_text("26.2 mi", "km"), 42.16481279999999, 1e-12);
  CD(convert_text("1.5 GiB", "MB"), 1610.612736, 1e-12);
  CD(convert_text("100 degF", "degC"), 37.77777777777777, 1e-12);
  CD(convert_text("72 °F", "K"), 295.3722222222222, 1e-12);
  CD(convert_text("3 hours", "min"), 180.0, 1e-12);
  CD(convert_text("10 kph", "mph"), 6.21371192237334, 1e-12);
  CD(convert_text("2.5 m", "ft"), 8.202099737532809, 1e-12);
  CD(convert_text("5", "m"), NaN, 1e-12);
  CD(convert_text("5 km", "kg"), NaN, 1e-12);
  CD(convert_text("5 xyz", "m"), NaN, 1e-12);
  CD(convert_text("abc m", "km"), NaN, 1e-12);
  CD(convert_text("", "m"), NaN, 1e-12);
  CD(convert_text("5 m", "xyz"), NaN, 1e-12);
  CS(format_bytes_si(0.0, 0), std::string("0 B"));
  CS(format_bytes_si(0.0, 1), std::string("0 B"));
  CS(format_bytes_si(0.0, 2), std::string("0 B"));
  CS(format_bytes_si(1.0, 0), std::string("1 B"));
  CS(format_bytes_si(1.0, 1), std::string("1 B"));
  CS(format_bytes_si(1.0, 2), std::string("1 B"));
  CS(format_bytes_si(999.0, 0), std::string("999 B"));
  CS(format_bytes_si(999.0, 1), std::string("999 B"));
  CS(format_bytes_si(999.0, 2), std::string("999 B"));
  CS(format_bytes_si(1000.0, 0), std::string("1 kB"));
  CS(format_bytes_si(1000.0, 1), std::string("1.0 kB"));
  CS(format_bytes_si(1000.0, 2), std::string("1.00 kB"));
  CS(format_bytes_si(1536.0, 0), std::string("2 kB"));
  CS(format_bytes_si(1536.0, 1), std::string("1.5 kB"));
  CS(format_bytes_si(1536.0, 2), std::string("1.54 kB"));
  CS(format_bytes_si(1500000.0, 0), std::string("2 MB"));
  CS(format_bytes_si(1500000.0, 1), std::string("1.5 MB"));
  CS(format_bytes_si(1500000.0, 2), std::string("1.50 MB"));
  CS(format_bytes_si(2500000000.0, 0), std::string("2 GB"));
  CS(format_bytes_si(2500000000.0, 1), std::string("2.5 GB"));
  CS(format_bytes_si(2500000000.0, 2), std::string("2.50 GB"));
  CS(format_bytes_si(7800000000000.0, 0), std::string("8 TB"));
  CS(format_bytes_si(7800000000000.0, 1), std::string("7.8 TB"));
  CS(format_bytes_si(7800000000000.0, 2), std::string("7.80 TB"));
  CS(format_bytes_si(1000000000000000.0, 0), std::string("1 PB"));
  CS(format_bytes_si(1000000000000000.0, 1), std::string("1.0 PB"));
  CS(format_bytes_si(1000000000000000.0, 2), std::string("1.00 PB"));
  CS(format_bytes_si(3e+18, 0), std::string("3 EB"));
  CS(format_bytes_si(3e+18, 1), std::string("3.0 EB"));
  CS(format_bytes_si(3e+18, 2), std::string("3.00 EB"));
  CS(format_bytes_si(5e+21, 0), std::string("5000 EB"));
  CS(format_bytes_si(5e+21, 1), std::string("5000.0 EB"));
  CS(format_bytes_si(5e+21, 2), std::string("5000.00 EB"));
  CS(format_bytes_si(-1500.0, 0), std::string("-2 kB"));
  CS(format_bytes_si(-1500.0, 1), std::string("-1.5 kB"));
  CS(format_bytes_si(-1500.0, 2), std::string("-1.50 kB"));
  CS(format_bytes_si(-0.4, 0), std::string("0 B"));
  CS(format_bytes_si(-0.4, 1), std::string("0 B"));
  CS(format_bytes_si(-0.4, 2), std::string("0 B"));
  CS(format_bytes_si(123456789.0, 0), std::string("123 MB"));
  CS(format_bytes_si(123456789.0, 1), std::string("123.5 MB"));
  CS(format_bytes_si(123456789.0, 2), std::string("123.46 MB"));
  CS(format_bytes_si(1500.0), std::string("1.5 kB"));
  CS(format_bytes_si(NaN), std::string("nan"));
  CS(format_bytes_si(Inf), std::string("inf"));
  CS(format_bytes_si(-Inf), std::string("-inf"));
  CS(format_bytes_si(1.0, -1), std::string(""));
}

TEST(formulas) {
  CD(steinhart_hart_temperature(100.0, 0.001129148, 0.000234125, 8.76741e-08), 451.28469222551433, 1e-12);
  CD(steinhart_hart_temperature(1000.0, 0.001129148, 0.000234125, 8.76741e-08), 360.31814013495415, 1e-12);
  CD(steinhart_hart_temperature(10000.0, 0.001129148, 0.000234125, 8.76741e-08), 298.1496681766963, 1e-12);
  CD(steinhart_hart_temperature(50000.0, 0.001129148, 0.000234125, 8.76741e-08), 265.01434849264547, 1e-12);
  CD(steinhart_hart_temperature(1000000.0, 0.001129148, 0.000234125, 8.76741e-08), 217.63277957406993, 1e-12);
  CD(steinhart_hart_temperature(0.0, 0.001, 0.0002, 0.0), NaN, 1e-09);
  CD(steinhart_hart_temperature(-5.0, 0.001, 0.0002, 0.0), NaN, 1e-09);
  { auto r_ = steinhart_hart_coefficients(1000.0, 358.15, 10000.0, 298.15, 100000.0, 248.15);
    CD(std::get<0>(r_), 0.0015051545394080773, 1e-07);
    CD(std::get<1>(r_), 0.00016775614641899352, 1e-07);
    CD(std::get<2>(r_), 3.887933460722195e-07, 1e-07);
  }
  { auto r_ = steinhart_hart_coefficients(3000.0, 373.15, 10000.0, 298.15, 30000.0, 273.15);
    CD(std::get<0>(r_), -0.007421787363630508, 1e-07);
    CD(std::get<1>(r_), 0.0015453984317995864, 1e-07);
    CD(std::get<2>(r_), -4.42566030194402e-06, 1e-07);
  }
  { auto r_ = steinhart_hart_coefficients(500.0, 400.0, 5000.0, 310.0, 70000.0, 250.0);
    CD(std::get<0>(r_), 0.00040786426033782234, 1e-07);
    CD(std::get<1>(r_), 0.0003432456395410723, 1e-07);
    CD(std::get<2>(r_), -1.708273315320604e-07, 1e-07);
  }
  { auto r_ = steinhart_hart_coefficients(1000.0, 358.15, 0.0, 298.15, 100000.0, 248.15);
    CD(std::get<0>(r_), NaN, 1e-09);
    CD(std::get<1>(r_), NaN, 1e-09);
    CD(std::get<2>(r_), NaN, 1e-09);
  }
  CD(db_from_ratio(0.0), -Inf, 1e-09);
  CD(db_from_ratio(0.0, true), -Inf, 1e-09);
  CD(db_from_ratio(0.001), -60.0, 1e-09);
  CD(db_from_ratio(0.001, true), -30.0, 1e-09);
  CD(db_from_ratio(0.5), -6.020599913279624, 1e-09);
  CD(db_from_ratio(0.5, true), -3.010299956639812, 1e-09);
  CD(db_from_ratio(1.0), 0.0, 1e-09);
  CD(db_from_ratio(1.0, true), 0.0, 1e-09);
  CD(db_from_ratio(2.0), 6.020599913279624, 1e-09);
  CD(db_from_ratio(2.0, true), 3.010299956639812, 1e-09);
  CD(db_from_ratio(10.0), 20.0, 1e-09);
  CD(db_from_ratio(10.0, true), 10.0, 1e-09);
  CD(db_from_ratio(1234.5), 61.829821885359024, 1e-09);
  CD(db_from_ratio(1234.5, true), 30.914910942679512, 1e-09);
  CD(db_from_ratio(-1.0), NaN, 1e-09);
  CD(db_from_ratio(NaN), NaN, 1e-09);
  CD(ratio_from_db(-60.0), 0.001, 1e-12);
  CD(ratio_from_db(-60.0, true), 1e-06, 1e-12);
  CD(ratio_from_db(-6.0), 0.5011872336272722, 1e-12);
  CD(ratio_from_db(-6.0, true), 0.251188643150958, 1e-12);
  CD(ratio_from_db(-3.0), 0.7079457843841379, 1e-12);
  CD(ratio_from_db(-3.0, true), 0.5011872336272722, 1e-12);
  CD(ratio_from_db(0.0), 1.0, 1e-12);
  CD(ratio_from_db(0.0, true), 1.0, 1e-12);
  CD(ratio_from_db(3.0), 1.4125375446227544, 1e-12);
  CD(ratio_from_db(3.0, true), 1.9952623149688795, 1e-12);
  CD(ratio_from_db(6.0), 1.9952623149688795, 1e-12);
  CD(ratio_from_db(6.0, true), 3.9810717055349722, 1e-12);
  CD(ratio_from_db(20.0), 10.0, 1e-12);
  CD(ratio_from_db(20.0, true), 100.0, 1e-12);
  CD(ratio_from_db(42.5), 133.3521432163324, 1e-12);
  CD(ratio_from_db(42.5, true), 17782.794100389227, 1e-12);
  CD(spl_db(2e-05), 0.0, 1e-12);
  CD(spl_db(0.001), 33.979400086720375, 1e-12);
  CD(spl_db(0.02), 60.0, 1e-12);
  CD(spl_db(1.0), 93.97940008672037, 1e-12);
  CD(spl_db(20.0), 120.0, 1e-12);
  CD(spl_db(200.0), 140.0, 1e-12);
  CD(spl_db(1.0, 1e-6), 120.0, 1e-12);
  CD(spl_db(0.0), -Inf, 1e-09);
  CD(spl_db(-1.0), NaN, 1e-09);
  CD(spl_db(1.0, 0.0), NaN, 1e-09);
  CD(kinetic_energy(1.0, 1.0), 0.5, 1e-12);
  CD(kinetic_energy(70.0, 12.5), 5468.75, 1e-12);
  CD(kinetic_energy(0.145, 40.0), 116.0, 1e-12);
  CD(kinetic_energy(1500.0, 27.8), 579630.0, 1e-12);
  CD(kinetic_energy(0.0, 5.0), 0.0, 1e-12);
  CD(kinetic_energy(-1.0, 3.0), NaN, 1e-09);
  CD(potential_energy(1.0, 1.0), 9.80665, 1e-12);
  CD(potential_energy(1.0, 1.0, 1.62), 1.62, 1e-12);
  CD(potential_energy(70.0, 12.5), 8580.818749999999, 1e-12);
  CD(potential_energy(70.0, 12.5, 1.62), 1417.5, 1e-12);
  CD(potential_energy(0.145, -3.0), -4.265892749999999, 1e-12);
  CD(potential_energy(0.145, -3.0, 1.62), -0.7047, 1e-12);
  CD(projectile_range(20.0, 45.0, 9.80665, 0.0), 40.78864851911713, 1e-09);
  CD(projectile_range(20.0, 30.0, 9.80665, 0.0), 35.324005803589955, 1e-09);
  CD(projectile_range(20.0, 60.0, 9.80665, 2.0), 36.44324340986929, 1e-09);
  CD(projectile_range(50.0, 0.0, 9.80665, 10.0), 71.40434906145173, 1e-09);
  CD(projectile_range(15.0, 90.0, 9.80665, 0.0), 2.8097824415896818e-15, 1e-09);
  CD(projectile_range(30.0, -20.0, 9.80665, 15.0), 27.960026779124156, 1e-09);
  CD(projectile_range(20.0, 45.0, 1.62, 0.0), 246.9135802469136, 1e-09);
  CD(projectile_range(0.0, 30.0, 9.80665, 5.0), 0.0, 1e-09);
  CD(projectile_range(12.0, 37.0, 3.71, 1.0), 38.59335785093841, 1e-09);
  CD(projectile_range(20.0, 45.0), 40.78864851911713, 1e-09);
  CD(projectile_range(20.0, 45.0, 0.0), NaN, 1e-09);
  CD(projectile_range(-1.0, 45.0), NaN, 1e-09);
  CD(projectile_range(20.0, 45.0, 9.8, -1.0), NaN, 1e-09);
  CD(ideal_gas_pressure(1.0, 273.15, 0.0224), 101388.19036377488, 1e-09);
  CD(ideal_gas_pressure(2.5, 300.0, 0.05), 124716.9392722986, 1e-09);
  CD(ideal_gas_pressure(0.1, 500.0, 0.001), 415723.130907662, 1e-09);
  CD(ideal_gas_pressure(0.0, 300.0, 1.0), 0.0, 1e-09);
  CD(ideal_gas_pressure(1.0, 300.0, 0.0), NaN, 1e-09);
  CD(ideal_gas_pressure(1.0, -1.0, 1.0), NaN, 1e-09);
  CD(escape_velocity(5.972e+24, 6371000.0), 11185.97789184991, 1e-09);
  CD(escape_velocity(7.342e+22, 1737400.0), 2375.063038914256, 1e-09);
  CD(escape_velocity(1.989e+30, 696340000.0), 617482.3945410444, 1e-09);
  CD(escape_velocity(6.417e+23, 3389500.0), 5027.08305148131, 1e-09);
  CD(escape_velocity(1.0, 0.0), NaN, 1e-09);
  CD(escape_velocity(-1.0, 1.0), NaN, 1e-09);
  CD(orbital_period(149600000000.0, 1.989e+30), 31554187.747615103, 1e-09);
  CD(orbital_period(384400000.0, 5.972e+24), 2371877.064000353, 1e-09);
  CD(orbital_period(42164000.0, 5.972e+24), 86164.78605197273, 1e-09);
  CD(orbital_period(6771000.0, 5.972e+24), 5544.933316730677, 1e-09);
  CD(orbital_period(0.0, 1.0), NaN, 1e-09);
  CD(reynolds_number(1000.0, 1.5, 0.05, 0.001), 75000.0, 1e-12);
  CD(reynolds_number(1.2, 30.0, 2.0, 1.8e-05), 4000000.0, 1e-12);
  CD(reynolds_number(900.0, 0.1, 0.01, 0.2), 4.5, 1e-12);
  CD(reynolds_number(1.0, 1.0, 1.0, 0.0), NaN, 1e-09);
  CD(stefan_boltzmann_power(5778.0, 6.09e+18, 1.0), 3.8489226139738886e+26, 1e-09);
  CD(stefan_boltzmann_power(300.0, 1.5, 0.9), 620.0554427378175, 1e-09);
  CD(stefan_boltzmann_power(1000.0, 0.01, 0.5), 283.5187209592216, 1e-09);
  CD(stefan_boltzmann_power(0.0, 1.0, 1.0), 0.0, 1e-09);
  CD(stefan_boltzmann_power(300.0, 1.0), 459.30032795393896, 1e-09);
  CD(stefan_boltzmann_power(300.0, 1.0, 1.5), NaN, 1e-09);
  CD(stefan_boltzmann_power(-1.0, 1.0), NaN, 1e-09);
  CD(planck_energy(0.0), 0.0, 1e-09);
  CD(planck_energy(1000000000.0), 6.62607015e-25, 1e-09);
  CD(planck_energy(545000000000000.0), 3.61120823175e-19, 1e-09);
  CD(planck_energy(3e+18), 1.987821045e-15, 1e-09);
  CD(planck_energy(-1.0), NaN, 1e-09);
  CD(de_broglie_wavelength(9.1093837015e-31, 2200000.0), 3.306315956024413e-10, 1e-09);
  CD(de_broglie_wavelength(1.67262192369e-27, 1000.0), 3.9614870857259316e-10, 1e-09);
  CD(de_broglie_wavelength(0.057, 40.0), 2.9061711184210524e-34, 1e-09);
  CD(de_broglie_wavelength(1.0, 0.0), NaN, 1e-09);
  CD(doppler_frequency(440.0, 20.0, 0.0, 343.0), 467.24458204334366, 1e-12);
  CD(doppler_frequency(440.0, 0.0, 15.0, 343.0), 459.24198250728864, 1e-12);
  CD(doppler_frequency(1000.0, -30.0, -10.0, 343.0), 892.7613941018767, 1e-12);
  CD(doppler_frequency(500000000000000.0, 30000000.0, 0.0, 299792458.0), 555598292521579.7, 1e-12);
  CD(doppler_frequency(440.0, 343.0, 0.0, 343.0), NaN, 1e-12);
  CD(doppler_frequency(440.0, 20.0, 0.0), 467.24458204334366, 1e-12);
}

TEST(catalog_examples) {
  CD(convert(26.2, "mi", "km"), 42.16481279999999, 1e-09);
  CD(convert_text("5 km", "mi"), 3.10685596118667, 1e-09);
  { auto r_ = parse_quantity("12.5 degC");
    CD(std::get<0>(r_), 12.5, 1e-09);
    CS(std::get<1>(r_), std::string("degC"));
  }
  CD(unit_factor("mi"), 1609.3439999999998, 1e-09);
  CS(unit_dimension("psi"), std::string("pressure"));
  CT(units_of("pressure"), std::vector<std::string>{std::string("Pa"), std::string("kPa"), std::string("MPa"), std::string("GPa"), std::string("hPa"), std::string("bar"), std::string("mbar"), std::string("atm"), std::string("psi"), std::string("ksi"), std::string("torr"), std::string("mmHg"), std::string("inHg")});
  CT(unit_dimensions(), std::vector<std::string>{std::string("length"), std::string("area"), std::string("volume"), std::string("mass"), std::string("time"), std::string("temperature"), std::string("speed"), std::string("acceleration"), std::string("force"), std::string("pressure"), std::string("energy"), std::string("power"), std::string("frequency"), std::string("angle"), std::string("data"), std::string("data_rate"), std::string("fuel_economy"), std::string("density"), std::string("torque"), std::string("illuminance"), std::string("absorbed_dose"), std::string("dose_equivalent"), std::string("radioactivity"), std::string("charge"), std::string("current"), std::string("voltage"), std::string("resistance"), std::string("capacitance"), std::string("inductance"), std::string("conductance"), std::string("magnetic_flux_density"), std::string("magnetic_flux")});
  CS(format_bytes_si(1500000, 1), std::string("1.5 MB"));
  CD(steinhart_hart_temperature(10000, 0.001129148, 0.000234125, 0.0000000876741), 298.1496681766963, 1e-09);
  { auto r_ = steinhart_hart_coefficients(1000, 358.15, 10000, 298.15, 100000, 248.15);
    CD(std::get<0>(r_), 0.0015051545394080773, 1e-09);
    CD(std::get<1>(r_), 0.00016775614641899352, 1e-09);
    CD(std::get<2>(r_), 3.887933460722195e-07, 1e-09);
  }
  CD(db_from_ratio(2.0), 6.020599913279624, 1e-09);
  CD(ratio_from_db(6.0), 1.9952623149688795, 1e-09);
  CD(spl_db(0.02), 60.0, 1e-09);
  CD(kinetic_energy(70, 12.5), 5468.75, 1e-09);
  CD(potential_energy(70, 12.5), 8580.818749999999, 1e-09);
  CD(projectile_range(20, 45), 40.78864851911713, 1e-09);
  CD(ideal_gas_pressure(1.0, 273.15, 0.0224), 101388.19036377488, 1e-09);
  CD(escape_velocity(5.972e24, 6.371e6), 11185.97789184991, 1e-09);
  CD(orbital_period(3.844e8, 5.972e24), 2371877.064000353, 1e-09);
  CD(reynolds_number(1000, 1.5, 0.05, 0.001), 75000.0, 1e-09);
  CD(stefan_boltzmann_power(300, 1.5, 0.9), 620.0554427378175, 1e-09);
  CD(planck_energy(5.45e14), 3.61120823175e-19, 1e-09);
  CD(de_broglie_wavelength(9.1093837015e-31, 2.2e6), 3.306315956024413e-10, 1e-09);
  CD(doppler_frequency(440, 20, 0), 467.24458204334366, 1e-09);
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
        if isinstance(val, (float, np.floating)): return 'CD(%s, %s, %g);' % (c, cpp_float(val), tol)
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

# ---- gen_units.py ----
# gen_units.py -- independent reference + test/catalog generator for units.hpp
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tg import *
import scipy.constants as sc
from fractions import Fraction as Fr

# ----------------------------------------------------------------------------- independent unit table (scipy.constants values or exact Fraction arithmetic from the definitions)
GAL = Fr(231) * Fr(254, 10000) ** 3            # US gallon = 231 cubic inches (exact)
LB = Fr(45359237, 100000000); FT = Fr(3048, 10000); IN = Fr(254, 10000); MI = 5280 * FT; G0 = Fr(980665, 100000)
def f(x): return float(x)
T = []   # (symbol, dimension, factor, offset, inverse)
def add(dim, *items):
    for it in items:
        T.append((it[0], dim, it[1], it[2] if len(it) > 2 else 0.0, it[3] if len(it) > 3 else 0))
add('length', ('m', 1.0), ('km', 1e3), ('cm', 1e-2), ('mm', 1e-3), ('um', 1e-6), ('nm', 1e-9), ('pm', 1e-12), ('in', sc.inch), ('ft', sc.foot), ('yd', sc.yard), ('mi', sc.mile),
    ('nmi', sc.nautical_mile), ('angstrom', sc.angstrom), ('mil', sc.mil), ('fathom', f(6 * FT)), ('furlong', f(660 * FT)), ('au', sc.au), ('ly', sc.light_year), ('pc', sc.parsec))
add('area', ('m2', 1.0), ('km2', 1e6), ('cm2', 1e-4), ('mm2', 1e-6), ('ha', sc.hectare), ('acre', sc.acre), ('in2', f(IN * IN)), ('ft2', f(FT * FT)), ('yd2', f(3 * FT * 3 * FT)), ('mi2', f(MI * MI)))
add('volume', ('m3', 1.0), ('l', sc.liter), ('ml', 1e-6), ('cl', 1e-5), ('dl', 1e-4), ('cm3', 1e-6), ('mm3', 1e-9), ('km3', 1e9), ('gal', sc.gallon), ('qt', f(GAL / 4)), ('pt', f(GAL / 8)),
    ('cup', f(GAL / 16)), ('floz', sc.fluid_ounce), ('tbsp', f(GAL / 256)), ('tsp', f(GAL / 768)), ('gal_imp', sc.gallon_imp), ('floz_imp', sc.fluid_ounce_imp), ('bbl', sc.barrel),
    ('ft3', f(FT ** 3)), ('in3', f(IN ** 3)), ('yd3', f((3 * FT) ** 3)))
add('mass', ('kg', 1.0), ('g', 1e-3), ('mg', 1e-6), ('ug', 1e-9), ('t', sc.metric_ton), ('lb', sc.pound), ('oz', sc.ounce), ('st', sc.stone), ('ton_us', sc.short_ton), ('ton_uk', sc.long_ton),
    ('gr', sc.grain), ('ct', sc.carat))
add('time', ('s', 1.0), ('ms', 1e-3), ('us', 1e-6), ('ns', 1e-9), ('min', sc.minute), ('h', sc.hour), ('d', sc.day), ('wk', sc.week), ('fortnight', 2 * sc.week), ('yr', sc.Julian_year),
    ('month', sc.Julian_year / 12))
add('temperature', ('K', 1.0), ('degC', 1.0, 273.15), ('degF', 5 / 9, 255.37222222222223), ('degR', 5 / 9))
add('speed', ('m/s', 1.0), ('km/h', sc.kmh), ('mph', sc.mph), ('kn', sc.knot), ('ft/s', sc.foot), ('cm/s', 1e-2), ('km/s', 1e3), ('mm/s', 1e-3))
add('acceleration', ('m/s2', 1.0), ('g0', sc.g), ('ft/s2', sc.foot), ('cm/s2', 1e-2))
add('force', ('N', 1.0), ('kN', 1e3), ('mN', 1e-3), ('dyn', sc.dyn), ('lbf', sc.lbf), ('kgf', sc.kgf), ('pdl', f(LB * FT)))
add('pressure', ('Pa', 1.0), ('kPa', 1e3), ('MPa', 1e6), ('GPa', 1e9), ('hPa', 1e2), ('bar', sc.bar), ('mbar', 1e2), ('atm', sc.atm), ('psi', sc.psi), ('ksi', 1000 * sc.psi), ('torr', sc.torr),
    ('mmHg', f(Fr(135951, 10) * G0 / 1000)), ('inHg', f(Fr(254, 10) * Fr(135951, 10) * G0 / 1000)))   # conventional mercury: 13595.1 kg/m3 * g_n * 1 mm (scipy's mmHg equals the torr, a different convention)
add('energy', ('J', 1.0), ('kJ', 1e3), ('MJ', 1e6), ('GJ', 1e9), ('mJ', 1e-3), ('cal', sc.calorie), ('kcal', 1000 * sc.calorie), ('Wh', 3600.0), ('kWh', 3.6e6), ('eV', sc.eV), ('erg', sc.erg),
    ('BTU', sc.Btu), ('ftlbf', sc.foot * sc.lbf))
add('power', ('W', 1.0), ('kW', 1e3), ('MW', 1e6), ('GW', 1e9), ('mW', 1e-3), ('hp', sc.hp), ('hp_metric', 75 * sc.kgf), ('BTU/h', sc.Btu / sc.hour))
add('frequency', ('Hz', 1.0), ('mHz', 1e-3), ('kHz', 1e3), ('MHz', 1e6), ('GHz', 1e9), ('THz', 1e12), ('rpm', 1 / 60))
add('angle', ('rad', 1.0), ('deg', sc.degree), ('grad', math.pi / 200), ('arcmin', sc.arcmin), ('arcsec', sc.arcsec), ('turn', 2 * math.pi))
add('data', ('B', 1.0), ('kB', 1e3), ('MB', 1e6), ('GB', 1e9), ('TB', 1e12), ('PB', 1e15), ('EB', 1e18), ('KiB', float(2 ** 10)), ('MiB', float(2 ** 20)), ('GiB', float(2 ** 30)), ('TiB', float(2 ** 40)),
    ('PiB', float(2 ** 50)), ('EiB', float(2 ** 60)), ('bit', 0.125), ('kbit', 125.0), ('Mbit', 125000.0), ('Gbit', 1.25e8), ('Tbit', 1.25e11), ('Kibit', 2 ** 10 / 8), ('Mibit', 2 ** 20 / 8), ('Gibit', 2 ** 30 / 8))
add('data_rate', ('bit/s', 1.0), ('kbit/s', 1e3), ('Mbit/s', 1e6), ('Gbit/s', 1e9), ('Tbit/s', 1e12), ('B/s', 8.0), ('kB/s', 8e3), ('MB/s', 8e6), ('GB/s', 8e9), ('KiB/s', 8.0 * 2 ** 10),
    ('MiB/s', 8.0 * 2 ** 20), ('GiB/s', 8.0 * 2 ** 30))
add('fuel_economy', ('L/100km', 1.0), ('km/L', 100.0, 0.0, 1), ('mpg', f(100 * GAL * 1000 / (MI / 1000)), 0.0, 1), ('mpg_imp', f(100 * Fr(454609, 100000000) * 1000 / (MI / 1000)), 0.0, 1))
add('density', ('kg/m3', 1.0), ('g/cm3', 1e3), ('g/ml', 1e3), ('kg/l', 1e3), ('g/l', 1.0), ('lb/ft3', f(LB / FT ** 3)), ('lb/in3', f(LB / IN ** 3)), ('lb/gal', f(LB / GAL)))
add('torque', ('Nm', 1.0), ('kgfm', sc.kgf), ('lbfft', sc.lbf * sc.foot), ('lbfin', sc.lbf * sc.inch), ('dyncm', 1e-7))
add('illuminance', ('lx', 1.0), ('klx', 1e3), ('fc', f(1 / FT ** 2)), ('phot', 1e4))
add('absorbed_dose', ('Gy', 1.0), ('mGy', 1e-3), ('rad_dose', 1e-2))
add('dose_equivalent', ('Sv', 1.0), ('mSv', 1e-3), ('uSv', 1e-6), ('rem', 1e-2))
add('radioactivity', ('Bq', 1.0), ('kBq', 1e3), ('MBq', 1e6), ('GBq', 1e9), ('Ci', 3.7e10), ('mCi', 3.7e7), ('uCi', 3.7e4))
add('charge', ('C', 1.0), ('mC', 1e-3), ('uC', 1e-6), ('nC', 1e-9), ('Ah', 3600.0), ('mAh', 3.6))
add('current', ('A', 1.0), ('mA', 1e-3), ('uA', 1e-6), ('kA', 1e3))
add('voltage', ('V', 1.0), ('mV', 1e-3), ('uV', 1e-6), ('kV', 1e3), ('MV', 1e6))
add('resistance', ('ohm', 1.0), ('mohm', 1e-3), ('kohm', 1e3), ('Mohm', 1e6))
add('capacitance', ('F', 1.0), ('mF', 1e-3), ('uF', 1e-6), ('nF', 1e-9), ('pF', 1e-12))
add('inductance', ('H', 1.0), ('mH', 1e-3), ('uH', 1e-6), ('nH', 1e-9))
add('conductance', ('S', 1.0), ('mS', 1e-3))
add('magnetic_flux_density', ('T', 1.0), ('mT', 1e-3), ('uT', 1e-6), ('nT', 1e-9), ('G', 1e-4))
add('magnetic_flux', ('Wb', 1.0), ('mWb', 1e-3), ('uWb', 1e-6), ('Mx', 1e-8))
TAB = {t[0]: t for t in T}
ALIAS = {'L': 'l', 'mL': 'ml', '\u00b5m': 'um', '\u00b5s': 'us', '\u00b0C': 'degC', '\u00b0F': 'degF', 'kph': 'km/h', 'kmh': 'km/h', 'lbs': 'lb', 'sec': 's', 'hr': 'h', 'mpg_us': 'mpg',
         'bps': 'bit/s', 'Mbps': 'Mbit/s', 'Gbps': 'Gbit/s', 'N*m': 'Nm', 'lbf*ft': 'lbfft', 'm^2': 'm2', 'm/s^2': 'm/s2', 'Gal': 'cm/s2', 'knot': 'kn', 'knots': 'kn',
         'celsius': 'degC', 'fahrenheit': 'degF', 'kelvin': 'K', 'kilometers': 'km', 'feet': 'ft', 'inches': 'in', 'miles': 'mi', 'pounds': 'lb', 'gallons': 'gal', 'meters': 'm', 'bytes': 'B',
         'hours': 'h', 'minutes': 'min', 'seconds': 's', 'watts': 'W', 'joules': 'J', 'horsepower': 'hp', 'tonnes': 't'}
def _find(u):
    u = u.strip()
    if u in TAB: return TAB[u]
    if u in ALIAS: return TAB[ALIAS[u]]
    lo = u.lower()
    if lo in ALIAS and re.fullmatch(r'[a-z_\-]{3,}', lo): return TAB[ALIAS[lo]]
    return None
def convert(value, from_unit, to_unit):
    a, b = _find(from_unit), _find(to_unit)
    if a is None or b is None or a[1] != b[1] or value != value: return NAN
    if a[1] == 'temperature':
        k = {'K': 'K', 'degC': 'C', 'degF': 'F', 'degR': 'R'}
        return float(sc.convert_temperature(value, k[a[0]], k[b[0]]))
    if a[4] or b[4]:
        with np.errstate(all='ignore'):
            base = a[2] / value if a[4] else value * a[2]
            return float(b[2] / base if b[4] else base / b[2])
    return float(value * a[2] / b[2])
def unit_factor(u):
    t = _find(u)
    return NAN if t is None or t[4] or t[3] != 0 else float(t[2])
def unit_dimension(u):
    t = _find(u); return '' if t is None else t[1]
def units_of(dim): return Txt([t[0] for t in T if t[1] == dim.strip().lower()])
def unit_dimensions():
    out = Txt()
    for t in T:
        if t[1] not in out: out.append(t[1])
    return out
def parse_quantity(text):
    m = re.match(r'^\s*([+-]?(?:\d+\.?\d*|\.\d+)(?:[eE][+-]?\d+)?)\s*(.*?)\s*$', text)
    return (NAN, '') if not m else (float(m.group(1)), m.group(2))
def convert_text(q, to_unit):
    v, u = parse_quantity(q)
    return NAN if v != v or not u else convert(v, u, to_unit)
def format_bytes_si(n, decimals=1):
    if n != n: return 'nan'
    if n in (INF, -INF): return 'inf' if n > 0 else '-inf'
    if decimals < 0 or decimals > 30: return ''
    names = ['B', 'kB', 'MB', 'GB', 'TB', 'PB', 'EB']; v = abs(n); i = 0
    while i < 6 and v >= 1000: v /= 1000; i += 1
    s = '%.*f' % (0 if i == 0 else decimals, v)
    if n < 0 and set(s) - set('0.'): s = '-' + s
    return s + ' ' + names[i]
def steinhart_hart_temperature(r, a, b, c):
    if not r > 0: return NAN
    return float(1 / (a + b * np.log(r) + c * np.log(r) ** 3))
def steinhart_hart_coefficients(r1, t1, r2, t2, r3, t3):
    if not all(v > 0 for v in (r1, t1, r2, t2, r3, t3)): return (NAN, NAN, NAN)
    L = np.log([r1, r2, r3]); A = np.stack([np.ones(3), L, L ** 3], axis=1)
    a, b, c = np.linalg.solve(A, 1 / np.array([t1, t2, t3])); return (float(a), float(b), float(c))
def db_from_ratio(r, power=False):
    if not r >= 0: return NAN
    with np.errstate(all='ignore'): return float((10 if power else 20) * np.log10(r))
def ratio_from_db(db, power=False): return float(10 ** (db / (10 if power else 20)))
def spl_db(p, ref=2e-5): return NAN if not p >= 0 or not ref > 0 else float(20 * np.log10(p / ref)) if p > 0 else -INF
def kinetic_energy(m, v): return 0.5 * m * v * v if m >= 0 else NAN
def potential_energy(m, h, g=sc.g): return m * g * h
def projectile_range(v, ang, g=sc.g, h0=0.0):
    if not (v >= 0 and g > 0 and h0 >= 0) or ang != ang: return NAN
    th = math.radians(ang); roots = np.roots([-g / 2, v * math.sin(th), h0])      # height(t) = h0 + vy t - g t^2 / 2
    t = max(r.real for r in roots if abs(r.imag) < 1e-9)
    return float(v * math.cos(th) * t)
def ideal_gas_pressure(n, t, v): return NAN if not (v > 0 and n >= 0 and t >= 0) else n * sc.R * t / v
def escape_velocity(m, r): return NAN if not (m >= 0 and r > 0) else math.sqrt(2 * sc.G * m / r)
def orbital_period(a, m): return NAN if not (a > 0 and m > 0) else 2 * math.pi * math.sqrt(a ** 3 / (sc.G * m))
def reynolds_number(rho, v, l, mu): return NAN if not (mu > 0 and rho >= 0 and l >= 0) else rho * v * l / mu
def stefan_boltzmann_power(t, a, e=1.0): return NAN if not (t >= 0 and a >= 0 and 0 <= e <= 1) else e * sc.sigma * a * t ** 4
def planck_energy(f): return sc.h * f if f >= 0 else NAN
def de_broglie_wavelength(m, v): return NAN if not (m > 0 and v > 0) else sc.h / (m * v)
def doppler_frequency(f, vs, vo, c=343.0): return NAN if not (c > 0 and vs < c and c + vo > 0) else f * (c + vo) / (c - vs)
true = True; false = False; nan = NAN; inf = INF

NS = dict(globals())
G = Gen(NS)

G.group('convert_all_dimensions')
dims = []
for t in T:
    if t[1] not in dims: dims.append(t[1])
vals = [1.0, 0.37, 1234.5]
def num(v): return repr(float(v))
for dim in dims:
    us = [t[0] for t in T if t[1] == dim]
    if dim in ('temperature', 'fuel_economy'): continue
    base = us[0]
    for i, u in enumerate(us):
        w = us[(i + 1) % len(us)]
        for v in vals:
            G.case('convert(%s, "%s", "%s")' % (num(v), u, w), 1e-12); G.case('convert(%s, "%s", "%s")' % (num(v), base, u), 1e-12)
        G.case('convert(-2.5, "%s", "%s")' % (u, base), 1e-12)
        G.case('convert(0.0, "%s", "%s")' % (u, w), 1e-12)
for a in ['K', 'degC', 'degF', 'degR']:
    for b in ['K', 'degC', 'degF', 'degR']:
        for v in [12.5, 100.0, -40.0, 1000.0, 300.0, 37.0]:
            if (a, b) == ('degC', 'degF') and v == -40.0: continue
            G.case('convert(%s, "%s", "%s")' % (num(v), a, b), 1e-12)
G.case('convert(0.0, "degC", "K")', expect=273.15); G.case('convert(32.0, "degF", "degC")', expect=0.0); G.case('convert(212.0, "degF", "degC")', 1e-12); G.case('convert(-40.0, "degC", "degF")', 1e-12)
G.case('convert(0.0, "K", "degC")', expect=-273.15); G.case('convert(-459.67, "degF", "K")', expect=0.0)
for a in ['L/100km', 'km/L', 'mpg', 'mpg_imp']:
    for b in ['L/100km', 'km/L', 'mpg', 'mpg_imp']:
        for v in [5.0, 8.5, 12.0, 30.0, 0.37]: G.case('convert(%s, "%s", "%s")' % (num(v), a, b), 1e-12)
G.case('convert(30.0, "mpg", "L/100km")', 1e-12); G.case('convert(235.214583333, "L/100km", "mpg")', 1e-9)
G.case('convert(0.0, "mpg", "L/100km")', expect=INF)
for e in ['convert(1.0, "kg", "m")', 'convert(1.0, "nosuch", "m")', 'convert(1.0, "m", "nosuch")', 'convert(nan, "m", "km")', 'convert(1.0, "", "m")', 'convert(1.0, "m", "")', 'convert(1.0, "m", "degC")',
          'convert(1.0, "MB", "Mbit/s")', 'convert(1.0, "mb", "kB")', 'convert(1.0, "degC", "m")']:
    G.case(e, expect=NAN)
G.case('convert(inf, "m", "km")', expect=INF)
for fr, to, v in [('Kilometers', 'miles', 42.195), ('KILOMETERS', 'mi', 10.0), ('feet', 'meters', 6.0), ('inches', 'cm', 12.0), ('\u00b0C', '\u00b0F', 37.0), ('celsius', 'Kelvin', 25.0), ('kph', 'mph', 100.0), ('km/h', 'knots', 50.0),
                  ('\u00b5m', 'nm', 2.5), ('L', 'gal', 10.0), ('mL', 'floz', 250.0), ('lbs', 'kg', 180.0), ('pounds', 'tonnes', 2000.0), ('hr', 'min', 1.5), ('sec', 'ms', 3.0), ('Hours', 'seconds', 2.0), ('N*m', 'lbf*ft', 100.0),
                  ('Gbps', 'MB/s', 1.0), ('Mbps', 'kbit/s', 100.0), ('mpg_us', 'L/100km', 28.0), ('m^2', 'ft2', 3.0), ('Gal', 'm/s2', 981.0), ('  km  ', 'm', 2.0), ('horsepower', 'kW', 150.0), ('bytes', 'bit', 3.0)]:
    G.case('convert(%s, "%s", "%s")' % (num(v), fr, to), 1e-9)
G.case('convert(1.0, "Mbps", "Mbit/s")', 1e-12); G.case('convert(1.0, "KB", "B")', expect=NAN); G.case('convert(1.0, "Kilobyte", "B")', expect=1000.0); G.case('convert(1.0, "kB", "KiB")', 1e-12)
G.case('convert(1.0, "GiB", "MB")', 1e-12); G.case('convert(100.0, "Mbit/s", "MB/s")', 1e-12); G.case('convert(1.0, "TiB", "GB")', 1e-12)
# well-known values (textbook / definitions)
G.case('convert(1.0, "mi", "km")', expect=1.609344); G.case('convert(1.0, "in", "mm")', expect=25.4); G.case('convert(1.0, "lb", "kg")', expect=0.45359237); G.case('convert(1.0, "atm", "Pa")', expect=101325.0)
G.case('convert(1.0, "kWh", "J")', expect=3.6e6); G.case('convert(1.0, "h", "s")', expect=3600.0); G.case('convert(180.0, "deg", "rad")', expect=math.pi); G.case('convert(1.0, "ly", "m")', expect=9460730472580800.0)

G.group('factor_dimension_lists')
for t in T:
    G.case('unit_factor("%s")' % t[0], 1e-12); G.case('unit_dimension("%s")' % t[0], expect=t[1])
for a, s in ALIAS.items():
    if a.isascii() and len(a) < 12: G.case('unit_dimension("%s")' % a, expect=TAB[s][1])
G.case('unit_factor("nosuch")', expect=NAN); G.case('unit_factor("degC")', expect=NAN); G.case('unit_factor("mpg")', expect=NAN); G.case('unit_factor("")', expect=NAN)
G.case('unit_dimension("nosuch")', expect=''); G.case('unit_dimension("")', expect=''); G.case('unit_dimension("  MB ")', expect='data'); G.case('unit_dimension("mb")', expect='')
for dim in dims + ['nosuch', 'LENGTH', ' mass ']: G.case('units_of("%s")' % dim, expect=units_of(dim))
G.case('unit_dimensions()', expect=unit_dimensions())
G.case('unit_dimension("\u00b0C")', expect='temperature')

G.group('text_and_format')
for q in ['5 km', '5km', '-3.2e2 kg', '+7 m/s', '  12  degC ', '1.5e3m', '.5 s', '5. s', '1e3', '12', '5 eV', '2e-3 eV', '6.02e23 1/mol', '5e', 'abc', '', '-', '1 000 m', '0x10 m', '3.5 \u00b0C', '1,5 m', '5 e', '1.5E+2 g']:
    G.case('parse_quantity("%s")' % q, 1e-12)
for q, u in [('5 km', 'mi'), ('26.2 mi', 'km'), ('1.5 GiB', 'MB'), ('100 degF', 'degC'), ('72 \u00b0F', 'K'), ('3 hours', 'min'), ('10 kph', 'mph'), ('2.5 m', 'ft'), ('5', 'm'), ('5 km', 'kg'), ('5 xyz', 'm'), ('abc m', 'km'), ('', 'm'), ('5 m', 'xyz')]:
    G.case('convert_text("%s", "%s")' % (q, u), 1e-12)
for n in [0.0, 1.0, 999.0, 1000.0, 1536.0, 1.5e6, 2.5e9, 7.8e12, 1e15, 3e18, 5e21, -1500.0, -0.4, 123456789.0]:
    for dc in [0, 1, 2]: G.case('format_bytes_si(%s, %d)' % (num(n), dc), expect=format_bytes_si(n, dc))
G.case('format_bytes_si(1500.0)', expect=format_bytes_si(1500.0)); G.case('format_bytes_si(nan)', expect='nan'); G.case('format_bytes_si(inf)', expect='inf'); G.case('format_bytes_si(-inf)', expect='-inf'); G.case('format_bytes_si(1.0, -1)', expect='')

G.group('formulas')
SHC = (0.001129148, 0.000234125, 8.76741e-8)
for r in [100.0, 1000.0, 10000.0, 50000.0, 1e6]: G.case('steinhart_hart_temperature(%s, %s, %s, %s)' % (r, *SHC), 1e-12)
G.case('steinhart_hart_temperature(0.0, 0.001, 0.0002, 0.0)', expect=NAN); G.case('steinhart_hart_temperature(-5.0, 0.001, 0.0002, 0.0)', expect=NAN)
for pts in [(1000.0, 358.15, 10000.0, 298.15, 100000.0, 248.15), (3000.0, 373.15, 10000.0, 298.15, 30000.0, 273.15), (500.0, 400.0, 5000.0, 310.0, 70000.0, 250.0)]:
    G.case('steinhart_hart_coefficients(%s, %s, %s, %s, %s, %s)' % pts, 1e-7)
G.case('steinhart_hart_coefficients(1000.0, 358.15, 0.0, 298.15, 100000.0, 248.15)', expect=(NAN, NAN, NAN))
for r in [0.0, 0.001, 0.5, 1.0, 2.0, 10.0, 1234.5]: G.case('db_from_ratio(%s)' % r, expect=db_from_ratio(r)); G.case('db_from_ratio(%s, true)' % r, expect=db_from_ratio(r, True))
G.case('db_from_ratio(-1.0)', expect=NAN); G.case('db_from_ratio(nan)', expect=NAN)
for db in [-60.0, -6.0, -3.0, 0.0, 3.0, 6.0, 20.0, 42.5]: G.case('ratio_from_db(%s)' % db, 1e-12); G.case('ratio_from_db(%s, true)' % db, 1e-12)
for p in [2e-5, 1e-3, 0.02, 1.0, 20.0, 200.0]: G.case('spl_db(%s)' % p, 1e-12)
G.case('spl_db(1.0, 1e-6)', 1e-12); G.case('spl_db(0.0)', expect=-INF); G.case('spl_db(-1.0)', expect=NAN); G.case('spl_db(1.0, 0.0)', expect=NAN)
for m, v in [(1.0, 1.0), (70.0, 12.5), (0.145, 40.0), (1500.0, 27.8), (0.0, 5.0)]: G.case('kinetic_energy(%s, %s)' % (m, v), 1e-12)
G.case('kinetic_energy(-1.0, 3.0)', expect=NAN)
for m, h in [(1.0, 1.0), (70.0, 12.5), (0.145, -3.0)]: G.case('potential_energy(%s, %s)' % (m, h), 1e-12); G.case('potential_energy(%s, %s, 1.62)' % (m, h), 1e-12)
for v, a, g, h0 in [(20.0, 45.0, 9.80665, 0.0), (20.0, 30.0, 9.80665, 0.0), (20.0, 60.0, 9.80665, 2.0), (50.0, 0.0, 9.80665, 10.0), (15.0, 90.0, 9.80665, 0.0), (30.0, -20.0, 9.80665, 15.0), (20.0, 45.0, 1.62, 0.0), (0.0, 30.0, 9.80665, 5.0), (12.0, 37.0, 3.71, 1.0)]:
    G.case('projectile_range(%s, %s, %s, %s)' % (v, a, g, h0), 1e-9)
G.case('projectile_range(20.0, 45.0)', 1e-9); G.case('projectile_range(20.0, 45.0, 0.0)', expect=NAN); G.case('projectile_range(-1.0, 45.0)', expect=NAN); G.case('projectile_range(20.0, 45.0, 9.8, -1.0)', expect=NAN)
for n, t, v in [(1.0, 273.15, 0.0224), (2.5, 300.0, 0.05), (0.1, 500.0, 0.001), (0.0, 300.0, 1.0)]: G.case('ideal_gas_pressure(%s, %s, %s)' % (n, t, v), 1e-9)
G.case('ideal_gas_pressure(1.0, 300.0, 0.0)', expect=NAN); G.case('ideal_gas_pressure(1.0, -1.0, 1.0)', expect=NAN)
for m, r in [(5.972e24, 6.371e6), (7.342e22, 1.7374e6), (1.989e30, 6.9634e8), (6.417e23, 3.3895e6)]: G.case('escape_velocity(%s, %s)' % (m, r), 1e-9)
G.case('escape_velocity(1.0, 0.0)', expect=NAN); G.case('escape_velocity(-1.0, 1.0)', expect=NAN)
for a, m in [(1.496e11, 1.989e30), (3.844e8, 5.972e24), (4.2164e7, 5.972e24), (6.771e6, 5.972e24)]: G.case('orbital_period(%s, %s)' % (a, m), 1e-9)
G.case('orbital_period(0.0, 1.0)', expect=NAN)
for rho, v, l, mu in [(1000.0, 1.5, 0.05, 1.0e-3), (1.2, 30.0, 2.0, 1.8e-5), (900.0, 0.1, 0.01, 0.2)]: G.case('reynolds_number(%s, %s, %s, %s)' % (rho, v, l, mu), 1e-12)
G.case('reynolds_number(1.0, 1.0, 1.0, 0.0)', expect=NAN)
for t, a, e in [(5778.0, 6.09e18, 1.0), (300.0, 1.5, 0.9), (1000.0, 0.01, 0.5), (0.0, 1.0, 1.0)]: G.case('stefan_boltzmann_power(%s, %s, %s)' % (t, a, e), 1e-9)
G.case('stefan_boltzmann_power(300.0, 1.0)', 1e-9); G.case('stefan_boltzmann_power(300.0, 1.0, 1.5)', expect=NAN); G.case('stefan_boltzmann_power(-1.0, 1.0)', expect=NAN)
for f in [0.0, 1e9, 5.45e14, 3e18]: G.case('planck_energy(%s)' % f, 1e-9)
G.case('planck_energy(-1.0)', expect=NAN)
for m, v in [(9.1093837015e-31, 2.2e6), (1.67262192369e-27, 1000.0), (0.057, 40.0)]: G.case('de_broglie_wavelength(%s, %s)' % (m, v), 1e-9)
G.case('de_broglie_wavelength(1.0, 0.0)', expect=NAN)
for f, vs, vo, c in [(440.0, 20.0, 0.0, 343.0), (440.0, 0.0, 15.0, 343.0), (1000.0, -30.0, -10.0, 343.0), (5e14, 3e7, 0.0, 299792458.0), (440.0, 343.0, 0.0, 343.0)]:
    G.case('doppler_frequency(%s, %s, %s, %s)' % (f, vs, vo, c), expect=doppler_frequency(f, vs, vo, c), tol=1e-12)
G.case('doppler_frequency(440.0, 20.0, 0.0)', 1e-12)

# ----------------------------------------------------------------------------- catalog entries
HDR = ('# Units and physics: table-driven unit conversion, quantity parsing, byte formatting, sensor and physics formulas (SI units, constants from constants.hpp).\n'
       '# Unit symbols are case sensitive (MB megabyte, Mbit megabit); English names are case insensitive. Conversions return NaN for unknown units or different dimensions.\n'
       '# Expected example results come from scipy.constants (CODATA / definitions) and exact arithmetic (see tests/math/units_test.cpp). See docs/CATALOG.md.')
C = Catalog(NS, 'units', 'units', HDR)
UL = ('Units (symbol, case sensitive): length m km cm mm um nm pm in ft yd mi nmi angstrom mil fathom furlong au ly pc; area m2 km2 cm2 mm2 ha acre in2 ft2 yd2 mi2; volume m3 l ml cl dl cm3 mm3 km3 gal qt pt cup floz tbsp tsp gal_imp floz_imp bbl ft3 in3 yd3 (US customary unless _imp); '
      'mass kg g mg ug t lb oz st ton_us ton_uk gr ct; time s ms us ns min h d wk fortnight yr (Julian year 365.25 d) month (yr / 12); temperature K degC degF degR; speed m/s km/h mph kn ft/s cm/s km/s mm/s; acceleration m/s2 g0 (standard gravity) ft/s2 cm/s2 (Gal); '
      'force N kN mN dyn lbf kgf pdl; pressure Pa kPa MPa GPa hPa bar mbar atm psi ksi torr mmHg inHg; energy J kJ MJ GJ mJ cal (thermochemical) kcal Wh kWh eV erg BTU (IT) ftlbf; power W kW MW GW mW hp (mechanical) hp_metric BTU/h; frequency Hz mHz kHz MHz GHz THz rpm; '
      'angle rad deg grad arcmin arcsec turn; data B kB MB GB TB PB EB (decimal) KiB MiB GiB TiB PiB EiB (binary) bit kbit Mbit Gbit Tbit Kibit Mibit Gibit; data_rate bit/s kbit/s Mbit/s Gbit/s Tbit/s B/s kB/s MB/s GB/s KiB/s MiB/s GiB/s; fuel_economy L/100km km/L mpg (US) mpg_imp; '
      'density kg/m3 g/cm3 g/ml kg/l g/l lb/ft3 lb/in3 lb/gal; torque Nm kgfm lbfft lbfin dyncm; illuminance lx klx fc phot; absorbed_dose Gy mGy rad_dose; dose_equivalent Sv mSv uSv rem; radioactivity Bq kBq MBq GBq Ci mCi uCi; charge C mC uC nC Ah mAh; '
      'current A mA uA kA; voltage V mV uV kV MV; resistance ohm mohm kohm Mohm; capacitance F mF uF nF pF; inductance H mH uH nH; conductance S mS; magnetic_flux_density T mT uT nT G; magnetic_flux Wb mWb uWb Mx. '
      'Common aliases: L, mL, kph, lbs, sec, hr, bps / kbps / Mbps / Gbps, N*m, lbf*ft, m^2, the degree-sign forms of degC / degF, micro-sign forms, and English names such as kilometers, feet, celsius (any capitalisation). Use unit_dimensions() and units_of(dimension) to list them.')
C.fn('convert', 'units/convert', '(value: float, from_unit: text, to_unit: text) -> float', 'Convert a value between units of the same dimension (length, mass, time, temperature, data, ...).',
     'Table driven, exact SI-based factors; temperature uses offsets (degC / K / degF / degR) and fuel economy is inverted (L/100km, km/L, mpg). Unknown units, different dimensions, empty unit text or a NaN value give NaN. 0 mpg gives inf L/100km. ' + UL,
     ['unit conversion', 'convert units', 'metric imperial', 'temperature conversion', 'data size units'], 'convert(26.2, "mi", "km")', see_also=['convert_text', 'unit_factor', 'unit_dimension'])
C.fn('convert_text', 'units/convert', '(quantity: text, to_unit: text) -> float', 'Parse a quantity such as "5 km" or "72 degF" and convert it to to_unit.', 'Same units as convert. The number may have a sign and exponent; the text after it (spaces allowed) is the unit. NaN when the number or a unit is missing or unknown.',
     ['parse quantity', 'unit text', 'convert string', 'natural units'], 'convert_text("5 km", "mi")', see_also=['parse_quantity', 'convert'])
C.fn('parse_quantity', 'units/convert', '(text: text) -> (value: float, unit: text)', 'Split a quantity like "5 km" or "-3.2e2kg" into its number and unit text.', 'Returns (NaN, "") when the text does not start with a decimal number (hex, "inf" and "nan" are not numbers). The unit is whatever follows the number, trimmed; it is not validated.',
     ['parse quantity', 'split number unit', 'unit string'], 'parse_quantity("12.5 degC")', see_also=['convert_text'])
C.fn('unit_factor', 'units/convert', '(unit: text) -> float', 'Multiplier that converts one unit to the SI base unit of its dimension (m, kg, s, Pa, J, W, ...).', 'Data sizes use the byte, data rates bit/s. NaN for unknown units and for units without a pure factor (temperatures with an offset, fuel economy).', ['unit factor', 'si factor', 'to base unit', 'scale factor'], 'unit_factor("mi")',
     see_also=['convert', 'unit_dimension'])
C.fn('unit_dimension', 'units/convert', '(unit: text) -> text', 'Dimension name of a unit ("length", "mass", "temperature", "data", ...), empty for an unknown unit.', 'Units convert into each other exactly when their dimensions are equal.', ['unit dimension', 'unit category', 'compatible units'], 'unit_dimension("psi")', see_also=['units_of', 'convert'])
C.fn('units_of', 'units/convert', '(dimension: text) -> texts', 'Canonical unit symbols of a dimension, e.g. "length" or "pressure" (empty for an unknown dimension).', 'Dimension names are those returned by unit_dimensions (case-insensitive).', ['list units', 'supported units', 'unit symbols'], 'units_of("pressure")', see_also=['unit_dimensions', 'unit_dimension'])
C.fn('unit_dimensions', 'units/convert', '() -> texts', 'All dimension names known to the unit table.', 'length, area, volume, mass, time, temperature, speed, acceleration, force, pressure, energy, power, frequency, angle, data, data_rate, fuel_economy, density, torque, illuminance, radiation and electrical / magnetic dimensions.', ['unit dimensions', 'unit categories', 'supported dimensions'], 'unit_dimensions()', see_also=['units_of'])
C.fn('format_bytes_si', 'units/format', '(n: float, decimals: int = 1) -> text', 'Format a byte count with decimal prefixes: "1.5 GB" (powers of 1000).', 'Units B kB MB GB TB PB EB; no decimals for plain bytes. For binary KiB / MiB / GiB use format_bytes. NaN and infinities print as nan / inf; decimals outside 0..30 give empty text.', ['human readable bytes', 'file size', 'decimal bytes', 'format size'], 'format_bytes_si(1500000, 1)', see_also=['format_bytes'])
C.fn('steinhart_hart_temperature', 'units/physics', '(resistance: float, a: float, b: float, c: float) -> float', 'Thermistor temperature in kelvin from resistance with the Steinhart-Hart equation.', '1 / T = a + b ln R + c (ln R)^3 with R in ohms and T in kelvin; NaN for R <= 0.', ['steinhart hart', 'thermistor', 'ntc temperature'], 'steinhart_hart_temperature(10000, 0.001129148, 0.000234125, 0.0000000876741)',
     formula='\\frac1T=a+b\\ln R+c(\\ln R)^3', see_also=['steinhart_hart_coefficients'])
C.fn('steinhart_hart_coefficients', 'units/physics', '(r1: float, t1: float, r2: float, t2: float, r3: float, t3: float) -> (a: float, b: float, c: float)', 'Steinhart-Hart (a, b, c) from three (resistance, temperature in kelvin) calibration points.', 'Solves the 3 x 3 system exactly; all inputs must be positive and the resistances distinct, otherwise NaN.', ['steinhart hart', 'thermistor calibration', 'ntc coefficients'],
     'steinhart_hart_coefficients(1000, 358.15, 10000, 298.15, 100000, 248.15)', see_also=['steinhart_hart_temperature'])
C.fn('db_from_ratio', 'units/physics', '(ratio: float, power: bool = false) -> float', 'Decibels from a ratio: 20 log10 for amplitudes, 10 log10 for powers.', 'ratio 0 gives -inf, negative or NaN gives NaN.', ['decibel', 'db', 'amplitude ratio', 'gain in db'], 'db_from_ratio(2.0)', formula='\\mathrm{dB}=20\\log_{10}(r)', see_also=['ratio_from_db', 'spl_db'])
C.fn('ratio_from_db', 'units/physics', '(db: float, power: bool = false) -> float', 'Ratio from decibels: 10^(dB / 20) for amplitudes, 10^(dB / 10) for powers.', 'Inverse of db_from_ratio.', ['decibel to ratio', 'db to linear', 'antilog'], 'ratio_from_db(6.0)', see_also=['db_from_ratio'])
C.fn('spl_db', 'units/physics', '(pressure_pa: float, reference_pa: float = 0.00002) -> float', 'Sound pressure level 20 log10(p / p_ref) in dB for an RMS pressure in pascal.', 'The default reference is 20 micropascal (air). p = 0 gives -inf; negative p or a non-positive reference gives NaN.', ['sound pressure level', 'spl', 'noise level', 'acoustics'], 'spl_db(0.02)', see_also=['db_from_ratio'])
C.fn('kinetic_energy', 'units/physics', '(mass: float, speed: float) -> float', 'Kinetic energy m v^2 / 2 in joules (kg, m/s).', 'NaN for a negative mass.', ['kinetic energy', 'physics', 'motion energy'], 'kinetic_energy(70, 12.5)', formula='E=\\tfrac12mv^2', see_also=['potential_energy'])
C.fn('potential_energy', 'units/physics', '(mass: float, height: float, g: float = 9.80665) -> float', 'Gravitational potential energy m g h in joules (kg, m, m/s^2).', 'g defaults to standard gravity; use 1.62 for the Moon.', ['potential energy', 'gravity energy', 'physics'], 'potential_energy(70, 12.5)', formula='E=mgh', see_also=['kinetic_energy'])
C.fn('projectile_range', 'units/physics', '(speed: float, angle_deg: float, g: float = 9.80665, height0: float = 0.0) -> float', 'Horizontal range of a projectile launched at a speed and angle above horizontal, until it lands.', 'No drag. height0 is the launch height above the landing level (m); negative angles launch downwards. Speed and height0 >= 0, g > 0, otherwise NaN.', ['projectile range', 'ballistics', 'trajectory', 'throw distance'], 'projectile_range(20, 45)',
     formula='R=v\\cos\\theta\\,\\frac{v\\sin\\theta+\\sqrt{v^2\\sin^2\\theta+2gh_0}}{g}', see_also=['kinetic_energy'])
C.fn('ideal_gas_pressure', 'units/physics', '(moles: float, temperature_k: float, volume_m3: float) -> float', 'Pressure n R T / V of an ideal gas in pascal.', 'R is the gas constant of constants.hpp. NaN for volume <= 0 or negative moles / temperature.', ['ideal gas law', 'gas pressure', 'pv=nrt'], 'ideal_gas_pressure(1.0, 273.15, 0.0224)', formula='P=\\frac{nRT}{V}', see_also=['convert'])
C.fn('escape_velocity', 'units/physics', '(mass_kg: float, radius_m: float) -> float', 'Escape velocity sqrt(2 G M / r) in m/s from the surface of a body.', 'Uses the gravitational constant of constants.hpp. NaN for radius <= 0 or negative mass.', ['escape velocity', 'planet', 'gravity well', 'astronomy'], 'escape_velocity(5.972e24, 6.371e6)', formula='v=\\sqrt{\\frac{2GM}{r}}', see_also=['orbital_period'])
C.fn('orbital_period', 'units/physics', '(semi_major_axis_m: float, central_mass_kg: float) -> float', 'Orbital period 2 pi sqrt(a^3 / (G M)) in seconds (Kepler third law).', 'NaN for non-positive axis or mass.', ['orbital period', 'kepler', 'satellite', 'astronomy'], 'orbital_period(3.844e8, 5.972e24)', formula='T=2\\pi\\sqrt{\\frac{a^3}{GM}}', see_also=['escape_velocity'])
C.fn('reynolds_number', 'units/physics', '(density: float, velocity: float, length: float, viscosity: float) -> float', 'Reynolds number rho v L / mu of a flow (dynamic viscosity in Pa s).', 'NaN for non-positive viscosity or negative density / length.', ['reynolds number', 'fluid flow', 'laminar turbulent'], 'reynolds_number(1000, 1.5, 0.05, 0.001)', formula='\\mathrm{Re}=\\frac{\\rho vL}{\\mu}', see_also=['convert'])
C.fn('stefan_boltzmann_power', 'units/physics', '(temperature_k: float, area_m2: float, emissivity: float = 1.0) -> float', 'Radiated power epsilon sigma A T^4 in watts (Stefan-Boltzmann law).', 'Emissivity must lie in 0..1; negative temperature or area gives NaN.', ['stefan boltzmann', 'blackbody power', 'thermal radiation'], 'stefan_boltzmann_power(300, 1.5, 0.9)', formula='P=\\varepsilon\\sigma AT^4', see_also=['planck_energy'])
C.fn('planck_energy', 'units/physics', '(frequency_hz: float) -> float', 'Photon energy h f in joules.', 'Use convert(E, "J", "eV") for electron volts. NaN for negative frequency.', ['photon energy', 'planck', 'quantum'], 'planck_energy(5.45e14)', formula='E=hf', see_also=['de_broglie_wavelength'])
C.fn('de_broglie_wavelength', 'units/physics', '(mass_kg: float, speed: float) -> float', 'Non-relativistic de Broglie wavelength h / (m v) in metres.', 'NaN for non-positive mass or speed.', ['de broglie', 'matter wave', 'quantum wavelength'], 'de_broglie_wavelength(9.1093837015e-31, 2.2e6)', formula='\\lambda=\\frac{h}{mv}', see_also=['planck_energy'])
C.fn('doppler_frequency', 'units/physics', '(frequency: float, source_speed: float, observer_speed: float, wave_speed: float = 343.0) -> float', 'Observed frequency f (c + v_observer) / (c - v_source); speeds positive when approaching.', 'Default wave speed is sound in air (343 m/s); pass 299792458 for light (non-relativistic). NaN when the source reaches the wave speed.', ['doppler effect', 'frequency shift', 'sound', 'radar'], 'doppler_frequency(440, 20, 0)',
     formula="f'=f\\frac{c+v_o}{c-v_s}", see_also=['planck_energy'])

if __name__ == '__main__':
    for e in C.entries:
        if len(e['summary']) > 100: print('LONG', e['name'], len(e['summary']))
    here = os.path.dirname(os.path.abspath(__file__))
    root = r'C:\Users\b0owl\Projects\Scrub'
    G.group('catalog_examples')
    toml = C.toml()
    for e in C.entries:
        if e['example']: G.case(e['example'], 1e-9)
    ref_src = open(os.path.join(here, 'tg.py'), encoding='utf-8').read() + '\n# ---- gen_units.py ----\n' + open(os.path.abspath(__file__), encoding='utf-8').read()
    hdr = ('// Tests for units.hpp: table-driven conversion over every unit pair neighbourhood, temperature offsets, fuel economy, aliases, quantity parsing, byte formatting, formulas.\n'
           '// Expected values come from scipy.constants / exact Fraction arithmetic / numpy (reference source at the end of this file); none from this C++.')
    cpp = G.emit_cpp(hdr, ['<scrub/math/units.hpp>'], ['using namespace scrub::math::units;'], ref_src)
    open(os.path.join(root, 'tests', 'math', 'units_test.cpp'), 'w', encoding='utf-8', newline='\n').write(cpp)
    open(os.path.join(root, 'stdlib', 'math', 'units.toml'), 'w', encoding='utf-8', newline='\n').write(toml)
    print('cases', G.ncases, 'entries', len(C.entries))

#endif
