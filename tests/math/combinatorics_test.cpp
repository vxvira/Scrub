// Tests for combinatorics.hpp: counting sequences (Catalan, Bell, Stirling, Eulerian, Narayana, derangements, multinomial, partitions, necklaces), ranking / unranking, listing.
// Expected values come from Python big integers / scipy.special.stirling2 / itertools brute force (reference source at the end of this file); none from this C++.
#include <scrub/math/combinatorics.hpp>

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
using namespace scrub::math::comb;

namespace {
}  // namespace

TEST(counting_sequences) {
  CI(catalan_number(-2), INT64_MIN);
  CI(catalan_number(-1), INT64_MIN);
  CI(catalan_number(0), 1LL);
  CI(catalan_number(1), 1LL);
  CI(catalan_number(2), 2LL);
  CI(catalan_number(3), 5LL);
  CI(catalan_number(4), 14LL);
  CI(catalan_number(5), 42LL);
  CI(catalan_number(6), 132LL);
  CI(catalan_number(7), 429LL);
  CI(catalan_number(8), 1430LL);
  CI(catalan_number(9), 4862LL);
  CI(catalan_number(10), 16796LL);
  CI(catalan_number(11), 58786LL);
  CI(catalan_number(12), 208012LL);
  CI(catalan_number(13), 742900LL);
  CI(catalan_number(14), 2674440LL);
  CI(catalan_number(15), 9694845LL);
  CI(catalan_number(16), 35357670LL);
  CI(catalan_number(17), 129644790LL);
  CI(catalan_number(18), 477638700LL);
  CI(catalan_number(19), 1767263190LL);
  CI(catalan_number(20), 6564120420LL);
  CI(catalan_number(21), 24466267020LL);
  CI(catalan_number(22), 91482563640LL);
  CI(catalan_number(23), 343059613650LL);
  CI(catalan_number(24), 1289904147324LL);
  CI(catalan_number(25), 4861946401452LL);
  CI(catalan_number(26), 18367353072152LL);
  CI(catalan_number(27), 69533550916004LL);
  CI(catalan_number(28), 263747951750360LL);
  CI(catalan_number(29), 1002242216651368LL);
  CI(catalan_number(30), 3814986502092304LL);
  CI(catalan_number(31), 14544636039226909LL);
  CI(catalan_number(32), 55534064877048198LL);
  CI(catalan_number(33), 212336130412243110LL);
  CI(catalan_number(34), 812944042149730764LL);
  CI(catalan_number(35), 3116285494907301262LL);
  CI(catalan_number(36), INT64_MIN);
  CI(catalan_number(37), INT64_MIN);
  CI(catalan_number(38), INT64_MIN);
  CI(catalan_number(39), INT64_MIN);
  CI(catalan_number(50), INT64_MIN);
  CI(catalan_number(60), INT64_MIN);
  CI(catalan_number(61), INT64_MIN);
  CI(catalan_number(100), INT64_MIN);
  CI(bell_number(-2), INT64_MIN);
  CI(bell_number(-1), INT64_MIN);
  CI(bell_number(0), 1LL);
  CI(bell_number(1), 1LL);
  CI(bell_number(2), 2LL);
  CI(bell_number(3), 5LL);
  CI(bell_number(4), 15LL);
  CI(bell_number(5), 52LL);
  CI(bell_number(6), 203LL);
  CI(bell_number(7), 877LL);
  CI(bell_number(8), 4140LL);
  CI(bell_number(9), 21147LL);
  CI(bell_number(10), 115975LL);
  CI(bell_number(11), 678570LL);
  CI(bell_number(12), 4213597LL);
  CI(bell_number(13), 27644437LL);
  CI(bell_number(14), 190899322LL);
  CI(bell_number(15), 1382958545LL);
  CI(bell_number(16), 10480142147LL);
  CI(bell_number(17), 82864869804LL);
  CI(bell_number(18), 682076806159LL);
  CI(bell_number(19), 5832742205057LL);
  CI(bell_number(20), 51724158235372LL);
  CI(bell_number(21), 474869816156751LL);
  CI(bell_number(22), 4506715738447323LL);
  CI(bell_number(23), 44152005855084346LL);
  CI(bell_number(24), 445958869294805289LL);
  CI(bell_number(25), 4638590332229999353LL);
  CI(bell_number(26), INT64_MIN);
  CI(bell_number(27), INT64_MIN);
  CI(bell_number(28), INT64_MIN);
  CI(bell_number(29), INT64_MIN);
  CI(bell_number(40), INT64_MIN);
  CI(bell_number(60), INT64_MIN);
  CI(bell_number(61), INT64_MIN);
  CI(stirling2(-1, -2), INT64_MIN);
  CI(stirling2(-1, -1), INT64_MIN);
  CI(stirling2(-1, 0), INT64_MIN);
  CI(stirling2(-1, 2), INT64_MIN);
  CI(stirling2(-1, 3), INT64_MIN);
  CI(stirling2(0, -1), INT64_MIN);
  CI(stirling2(0, 0), 1LL);
  CI(stirling2(0, 1), 0LL);
  CI(stirling2(0, 2), 0LL);
  CI(stirling2(0, 3), 0LL);
  CI(stirling2(1, -1), INT64_MIN);
  CI(stirling2(1, 0), 0LL);
  CI(stirling2(1, 1), 1LL);
  CI(stirling2(1, 2), 0LL);
  CI(stirling2(1, 3), 0LL);
  CI(stirling2(2, -1), INT64_MIN);
  CI(stirling2(2, 0), 0LL);
  CI(stirling2(2, 1), 1LL);
  CI(stirling2(2, 2), 1LL);
  CI(stirling2(2, 3), 0LL);
  CI(stirling2(3, -1), INT64_MIN);
  CI(stirling2(3, 0), 0LL);
  CI(stirling2(3, 1), 1LL);
  CI(stirling2(3, 2), 3LL);
  CI(stirling2(3, 3), 1LL);
  CI(stirling2(3, 4), 0LL);
  CI(stirling2(4, -1), INT64_MIN);
  CI(stirling2(4, 0), 0LL);
  CI(stirling2(4, 1), 1LL);
  CI(stirling2(4, 2), 7LL);
  CI(stirling2(4, 3), 6LL);
  CI(stirling2(4, 4), 1LL);
  CI(stirling2(4, 5), 0LL);
  CI(stirling2(5, -1), INT64_MIN);
  CI(stirling2(5, 0), 0LL);
  CI(stirling2(5, 1), 1LL);
  CI(stirling2(5, 2), 15LL);
  CI(stirling2(5, 3), 25LL);
  CI(stirling2(5, 4), 10LL);
  CI(stirling2(5, 5), 1LL);
  CI(stirling2(5, 6), 0LL);
  CI(stirling2(6, -1), INT64_MIN);
  CI(stirling2(6, 0), 0LL);
  CI(stirling2(6, 1), 1LL);
  CI(stirling2(6, 2), 31LL);
  CI(stirling2(6, 3), 90LL);
  CI(stirling2(6, 5), 15LL);
  CI(stirling2(6, 6), 1LL);
  CI(stirling2(6, 7), 0LL);
  CI(stirling2(7, -1), INT64_MIN);
  CI(stirling2(7, 0), 0LL);
  CI(stirling2(7, 1), 1LL);
  CI(stirling2(7, 2), 63LL);
  CI(stirling2(7, 3), 301LL);
  CI(stirling2(7, 6), 21LL);
  CI(stirling2(7, 7), 1LL);
  CI(stirling2(7, 8), 0LL);
  CI(stirling2(8, -1), INT64_MIN);
  CI(stirling2(8, 0), 0LL);
  CI(stirling2(8, 1), 1LL);
  CI(stirling2(8, 2), 127LL);
  CI(stirling2(8, 3), 966LL);
  CI(stirling2(8, 4), 1701LL);
  CI(stirling2(8, 7), 28LL);
  CI(stirling2(8, 8), 1LL);
  CI(stirling2(8, 9), 0LL);
  CI(stirling2(9, -1), INT64_MIN);
  CI(stirling2(9, 0), 0LL);
  CI(stirling2(9, 1), 1LL);
  CI(stirling2(9, 2), 255LL);
  CI(stirling2(9, 3), 3025LL);
  CI(stirling2(9, 4), 7770LL);
  CI(stirling2(9, 8), 36LL);
  CI(stirling2(9, 9), 1LL);
  CI(stirling2(9, 10), 0LL);
  CI(stirling2(10, -1), INT64_MIN);
  CI(stirling2(10, 0), 0LL);
  CI(stirling2(10, 1), 1LL);
  CI(stirling2(10, 2), 511LL);
  CI(stirling2(10, 3), 9330LL);
  CI(stirling2(10, 5), 42525LL);
  CI(stirling2(10, 9), 45LL);
  CI(stirling2(10, 10), 1LL);
  CI(stirling2(10, 11), 0LL);
  CI(stirling2(11, -1), INT64_MIN);
  CI(stirling2(11, 0), 0LL);
  CI(stirling2(11, 1), 1LL);
  CI(stirling2(11, 2), 1023LL);
  CI(stirling2(11, 3), 28501LL);
  CI(stirling2(11, 5), 246730LL);
  CI(stirling2(11, 10), 55LL);
  CI(stirling2(11, 11), 1LL);
  CI(stirling2(11, 12), 0LL);
  CI(stirling2(12, -1), INT64_MIN);
  CI(stirling2(12, 0), 0LL);
  CI(stirling2(12, 1), 1LL);
  CI(stirling2(12, 2), 2047LL);
  CI(stirling2(12, 3), 86526LL);
  CI(stirling2(12, 6), 1323652LL);
  CI(stirling2(12, 11), 66LL);
  CI(stirling2(12, 12), 1LL);
  CI(stirling2(12, 13), 0LL);
  CI(stirling2(20, -1), INT64_MIN);
  CI(stirling2(20, 0), 0LL);
  CI(stirling2(20, 1), 1LL);
  CI(stirling2(20, 2), 524287LL);
  CI(stirling2(20, 3), 580606446LL);
  CI(stirling2(20, 10), 5917584964655LL);
  CI(stirling2(20, 19), 190LL);
  CI(stirling2(20, 20), 1LL);
  CI(stirling2(20, 21), 0LL);
  CI(stirling2(30, -1), INT64_MIN);
  CI(stirling2(30, 0), 0LL);
  CI(stirling2(30, 1), 1LL);
  CI(stirling2(30, 2), 536870911LL);
  CI(stirling2(30, 3), 34314651811530LL);
  CI(stirling2(30, 15), INT64_MIN);
  CI(stirling2(30, 29), 435LL);
  CI(stirling2(30, 30), 1LL);
  CI(stirling2(30, 31), 0LL);
  CI(stirling2(50, -1), INT64_MIN);
  CI(stirling2(50, 2), 562949953421311LL);
  CI(stirling2(50, 3), INT64_MIN);
  CI(stirling2(50, 49), 1225LL);
  CI(stirling2(50, 50), 1LL);
  CI(stirling2(50, 51), 0LL);
  CI(stirling2(100, -1), INT64_MIN);
  CI(stirling2(100, 2), INT64_MIN);
  CI(stirling2(100, 3), INT64_MIN);
  CI(stirling2(100, 99), 4950LL);
  CI(stirling2(100, 100), 1LL);
  CI(stirling2(100, 101), 0LL);
  CI(stirling2(200, -1), INT64_MIN);
  CI(stirling2(200, 2), INT64_MIN);
  CI(stirling2(200, 3), INT64_MIN);
  CI(stirling2(200, 199), 19900LL);
  CI(stirling2(200, 200), 1LL);
  CI(stirling2(200, 201), 0LL);
  CI(stirling2(3000, -1), INT64_MIN);
  CI(stirling2(3000, 2), INT64_MIN);
  CI(stirling2(3000, 3), INT64_MIN);
  CI(stirling2(3000, 2999), 4498500LL);
  CI(stirling2(3000, 3000), 1LL);
  CI(stirling2(3000, 3001), 0LL);
  CI(stirling2(3001, -1), INT64_MIN);
  CI(stirling2(3001, 2), INT64_MIN);
  CI(stirling2(3001, 3), INT64_MIN);
  CI(stirling2(3001, 3000), INT64_MIN);
  CI(stirling2(3001, 3001), INT64_MIN);
  CI(stirling2(3001, 3002), INT64_MIN);
  CI(stirling1(-1, -2), INT64_MIN);
  CI(stirling1(-1, -1), INT64_MIN);
  CI(stirling1(-1, 0), INT64_MIN);
  CI(stirling1(-1, 1), INT64_MIN);
  CI(stirling1(-1, 2), INT64_MIN);
  CI(stirling1(-1, 3), INT64_MIN);
  CI(stirling1(0, -1), INT64_MIN);
  CI(stirling1(0, 0), 1LL);
  CI(stirling1(0, 1), 0LL);
  CI(stirling1(0, 2), 0LL);
  CI(stirling1(0, 3), 0LL);
  CI(stirling1(1, -1), INT64_MIN);
  CI(stirling1(1, 0), 0LL);
  CI(stirling1(1, 1), 1LL);
  CI(stirling1(1, 2), 0LL);
  CI(stirling1(1, 3), 0LL);
  CI(stirling1(2, -1), INT64_MIN);
  CI(stirling1(2, 0), 0LL);
  CI(stirling1(2, 1), 1LL);
  CI(stirling1(2, 2), 1LL);
  CI(stirling1(2, 3), 0LL);
  CI(stirling1(3, -1), INT64_MIN);
  CI(stirling1(3, 0), 0LL);
  CI(stirling1(3, 1), 2LL);
  CI(stirling1(3, 2), 3LL);
  CI(stirling1(3, 3), 1LL);
  CI(stirling1(3, 4), 0LL);
  CI(stirling1(4, -1), INT64_MIN);
  CI(stirling1(4, 0), 0LL);
  CI(stirling1(4, 1), 6LL);
  CI(stirling1(4, 2), 11LL);
  CI(stirling1(4, 3), 6LL);
  CI(stirling1(4, 4), 1LL);
  CI(stirling1(4, 5), 0LL);
  CI(stirling1(5, -1), INT64_MIN);
  CI(stirling1(5, 0), 0LL);
  CI(stirling1(5, 1), 24LL);
  CI(stirling1(5, 2), 50LL);
  CI(stirling1(5, 3), 35LL);
  CI(stirling1(5, 4), 10LL);
  CI(stirling1(5, 5), 1LL);
  CI(stirling1(5, 6), 0LL);
  CI(stirling1(6, -1), INT64_MIN);
  CI(stirling1(6, 0), 0LL);
  CI(stirling1(6, 1), 120LL);
  CI(stirling1(6, 2), 274LL);
  CI(stirling1(6, 3), 225LL);
  CI(stirling1(6, 5), 15LL);
  CI(stirling1(6, 6), 1LL);
  CI(stirling1(6, 7), 0LL);
  CI(stirling1(7, -1), INT64_MIN);
  CI(stirling1(7, 0), 0LL);
  CI(stirling1(7, 1), 720LL);
  CI(stirling1(7, 2), 1764LL);
  CI(stirling1(7, 3), 1624LL);
  CI(stirling1(7, 6), 21LL);
  CI(stirling1(7, 7), 1LL);
  CI(stirling1(7, 8), 0LL);
  CI(stirling1(8, -1), INT64_MIN);
  CI(stirling1(8, 0), 0LL);
  CI(stirling1(8, 1), 5040LL);
  CI(stirling1(8, 2), 13068LL);
  CI(stirling1(8, 3), 13132LL);
  CI(stirling1(8, 4), 6769LL);
  CI(stirling1(8, 7), 28LL);
  CI(stirling1(8, 8), 1LL);
  CI(stirling1(8, 9), 0LL);
  CI(stirling1(9, -1), INT64_MIN);
  CI(stirling1(9, 0), 0LL);
  CI(stirling1(9, 1), 40320LL);
  CI(stirling1(9, 2), 109584LL);
  CI(stirling1(9, 3), 118124LL);
  CI(stirling1(9, 4), 67284LL);
  CI(stirling1(9, 8), 36LL);
  CI(stirling1(9, 9), 1LL);
  CI(stirling1(9, 10), 0LL);
  CI(stirling1(10, -1), INT64_MIN);
  CI(stirling1(10, 0), 0LL);
  CI(stirling1(10, 1), 362880LL);
  CI(stirling1(10, 2), 1026576LL);
  CI(stirling1(10, 3), 1172700LL);
  CI(stirling1(10, 5), 269325LL);
  CI(stirling1(10, 9), 45LL);
  CI(stirling1(10, 10), 1LL);
  CI(stirling1(10, 11), 0LL);
  CI(stirling1(11, -1), INT64_MIN);
  CI(stirling1(11, 0), 0LL);
  CI(stirling1(11, 1), 3628800LL);
  CI(stirling1(11, 2), 10628640LL);
  CI(stirling1(11, 3), 12753576LL);
  CI(stirling1(11, 5), 3416930LL);
  CI(stirling1(11, 10), 55LL);
  CI(stirling1(11, 11), 1LL);
  CI(stirling1(11, 12), 0LL);
  CI(stirling1(12, -1), INT64_MIN);
  CI(stirling1(12, 0), 0LL);
  CI(stirling1(12, 1), 39916800LL);
  CI(stirling1(12, 2), 120543840LL);
  CI(stirling1(12, 3), 150917976LL);
  CI(stirling1(12, 6), 13339535LL);
  CI(stirling1(12, 11), 66LL);
  CI(stirling1(12, 12), 1LL);
  CI(stirling1(12, 13), 0LL);
  CI(stirling1(20, -1), INT64_MIN);
  CI(stirling1(20, 1), 121645100408832000LL);
  CI(stirling1(20, 2), 431565146817638400LL);
  CI(stirling1(20, 3), 668609730341153280LL);
  CI(stirling1(20, 19), 190LL);
  CI(stirling1(20, 20), 1LL);
  CI(stirling1(20, 21), 0LL);
  CI(stirling1(21, -1), INT64_MIN);
  CI(stirling1(21, 1), 2432902008176640000LL);
  CI(stirling1(21, 2), 8752948036761600000LL);
  CI(stirling1(21, 3), INT64_MIN);
  CI(stirling1(21, 20), 210LL);
  CI(stirling1(21, 21), 1LL);
  CI(stirling1(21, 22), 0LL);
  CI(stirling1(25, -1), INT64_MIN);
  CI(stirling1(25, 1), INT64_MIN);
  CI(stirling1(25, 2), INT64_MIN);
  CI(stirling1(25, 3), INT64_MIN);
  CI(stirling1(25, 24), 300LL);
  CI(stirling1(25, 25), 1LL);
  CI(stirling1(25, 26), 0LL);
  CI(stirling1(30, -1), INT64_MIN);
  CI(stirling1(30, 1), INT64_MIN);
  CI(stirling1(30, 2), INT64_MIN);
  CI(stirling1(30, 3), INT64_MIN);
  CI(stirling1(30, 29), 435LL);
  CI(stirling1(30, 30), 1LL);
  CI(stirling1(30, 31), 0LL);
  CI(stirling1(60, -1), INT64_MIN);
  CI(stirling1(60, 1), INT64_MIN);
  CI(stirling1(60, 2), INT64_MIN);
  CI(stirling1(60, 3), INT64_MIN);
  CI(stirling1(60, 59), 1770LL);
  CI(stirling1(60, 60), 1LL);
  CI(stirling1(60, 61), 0LL);
  CI(stirling1(100, -1), INT64_MIN);
  CI(stirling1(100, 1), INT64_MIN);
  CI(stirling1(100, 2), INT64_MIN);
  CI(stirling1(100, 3), INT64_MIN);
  CI(stirling1(100, 99), 4950LL);
  CI(stirling1(100, 100), 1LL);
  CI(stirling1(100, 101), 0LL);
  CI(stirling1(200, -1), INT64_MIN);
  CI(stirling1(200, 1), INT64_MIN);
  CI(stirling1(200, 2), INT64_MIN);
  CI(stirling1(200, 3), INT64_MIN);
  CI(stirling1(200, 199), 19900LL);
  CI(stirling1(200, 200), 1LL);
  CI(stirling1(200, 201), 0LL);
  CI(derangements(-2), INT64_MIN);
  CI(derangements(-1), INT64_MIN);
  CI(derangements(0), 1LL);
  CI(derangements(1), 0LL);
  CI(derangements(2), 1LL);
  CI(derangements(3), 2LL);
  CI(derangements(4), 9LL);
  CI(derangements(5), 44LL);
  CI(derangements(6), 265LL);
  CI(derangements(7), 1854LL);
  CI(derangements(8), 14833LL);
  CI(derangements(9), 133496LL);
  CI(derangements(10), 1334961LL);
  CI(derangements(11), 14684570LL);
  CI(derangements(12), 176214841LL);
  CI(derangements(13), 2290792932LL);
  CI(derangements(14), 32071101049LL);
  CI(derangements(15), 481066515734LL);
  CI(derangements(16), 7697064251745LL);
  CI(derangements(17), 130850092279664LL);
  CI(derangements(18), 2355301661033953LL);
  CI(derangements(19), 44750731559645106LL);
  CI(derangements(20), 895014631192902121LL);
  CI(derangements(21), INT64_MIN);
  CI(derangements(22), INT64_MIN);
  CI(derangements(23), INT64_MIN);
  CI(derangements(24), INT64_MIN);
  CI(derangements(60), INT64_MIN);
  CI(derangements(61), INT64_MIN);
  CI(eulerian_number(-1, -3), INT64_MIN);
  CI(eulerian_number(-1, -2), INT64_MIN);
  CI(eulerian_number(-1, -1), INT64_MIN);
  CI(eulerian_number(-1, 0), INT64_MIN);
  CI(eulerian_number(-1, 1), INT64_MIN);
  CI(eulerian_number(-1, 2), INT64_MIN);
  CI(eulerian_number(0, -2), INT64_MIN);
  CI(eulerian_number(0, -1), INT64_MIN);
  CI(eulerian_number(0, 0), 1LL);
  CI(eulerian_number(0, 1), 0LL);
  CI(eulerian_number(0, 2), 0LL);
  CI(eulerian_number(1, -1), INT64_MIN);
  CI(eulerian_number(1, 0), 1LL);
  CI(eulerian_number(1, 1), 0LL);
  CI(eulerian_number(1, 2), 0LL);
  CI(eulerian_number(2, -1), INT64_MIN);
  CI(eulerian_number(2, 0), 1LL);
  CI(eulerian_number(2, 1), 1LL);
  CI(eulerian_number(2, 2), 0LL);
  CI(eulerian_number(2, 3), 0LL);
  CI(eulerian_number(3, -1), INT64_MIN);
  CI(eulerian_number(3, 0), 1LL);
  CI(eulerian_number(3, 1), 4LL);
  CI(eulerian_number(3, 2), 1LL);
  CI(eulerian_number(3, 3), 0LL);
  CI(eulerian_number(3, 4), 0LL);
  CI(eulerian_number(4, -1), INT64_MIN);
  CI(eulerian_number(4, 0), 1LL);
  CI(eulerian_number(4, 1), 11LL);
  CI(eulerian_number(4, 2), 11LL);
  CI(eulerian_number(4, 3), 1LL);
  CI(eulerian_number(4, 4), 0LL);
  CI(eulerian_number(4, 5), 0LL);
  CI(eulerian_number(5, -1), INT64_MIN);
  CI(eulerian_number(5, 0), 1LL);
  CI(eulerian_number(5, 1), 26LL);
  CI(eulerian_number(5, 2), 66LL);
  CI(eulerian_number(5, 3), 26LL);
  CI(eulerian_number(5, 4), 1LL);
  CI(eulerian_number(5, 5), 0LL);
  CI(eulerian_number(5, 6), 0LL);
  CI(eulerian_number(6, -1), INT64_MIN);
  CI(eulerian_number(6, 0), 1LL);
  CI(eulerian_number(6, 1), 57LL);
  CI(eulerian_number(6, 2), 302LL);
  CI(eulerian_number(6, 3), 302LL);
  CI(eulerian_number(6, 4), 57LL);
  CI(eulerian_number(6, 5), 1LL);
  CI(eulerian_number(6, 6), 0LL);
  CI(eulerian_number(6, 7), 0LL);
  CI(eulerian_number(7, -1), INT64_MIN);
  CI(eulerian_number(7, 0), 1LL);
  CI(eulerian_number(7, 1), 120LL);
  CI(eulerian_number(7, 2), 1191LL);
  CI(eulerian_number(7, 3), 2416LL);
  CI(eulerian_number(7, 5), 120LL);
  CI(eulerian_number(7, 6), 1LL);
  CI(eulerian_number(7, 7), 0LL);
  CI(eulerian_number(7, 8), 0LL);
  CI(eulerian_number(8, -1), INT64_MIN);
  CI(eulerian_number(8, 0), 1LL);
  CI(eulerian_number(8, 1), 247LL);
  CI(eulerian_number(8, 2), 4293LL);
  CI(eulerian_number(8, 4), 15619LL);
  CI(eulerian_number(8, 6), 247LL);
  CI(eulerian_number(8, 7), 1LL);
  CI(eulerian_number(8, 8), 0LL);
  CI(eulerian_number(8, 9), 0LL);
  CI(eulerian_number(9, -1), INT64_MIN);
  CI(eulerian_number(9, 0), 1LL);
  CI(eulerian_number(9, 1), 502LL);
  CI(eulerian_number(9, 2), 14608LL);
  CI(eulerian_number(9, 4), 156190LL);
  CI(eulerian_number(9, 7), 502LL);
  CI(eulerian_number(9, 8), 1LL);
  CI(eulerian_number(9, 9), 0LL);
  CI(eulerian_number(9, 10), 0LL);
  CI(eulerian_number(12, -1), INT64_MIN);
  CI(eulerian_number(12, 0), 1LL);
  CI(eulerian_number(12, 1), 4083LL);
  CI(eulerian_number(12, 2), 478271LL);
  CI(eulerian_number(12, 6), 162512286LL);
  CI(eulerian_number(12, 10), 4083LL);
  CI(eulerian_number(12, 11), 1LL);
  CI(eulerian_number(12, 12), 0LL);
  CI(eulerian_number(12, 13), 0LL);
  CI(eulerian_number(15, -1), INT64_MIN);
  CI(eulerian_number(15, 0), 1LL);
  CI(eulerian_number(15, 1), 32752LL);
  CI(eulerian_number(15, 2), 13824739LL);
  CI(eulerian_number(15, 7), 447538817472LL);
  CI(eulerian_number(15, 13), 32752LL);
  CI(eulerian_number(15, 14), 1LL);
  CI(eulerian_number(15, 15), 0LL);
  CI(eulerian_number(15, 16), 0LL);
  CI(eulerian_number(20, -1), INT64_MIN);
  CI(eulerian_number(20, 0), 1LL);
  CI(eulerian_number(20, 1), 1048555LL);
  CI(eulerian_number(20, 2), 3464764515LL);
  CI(eulerian_number(20, 10), 679562217794156938LL);
  CI(eulerian_number(20, 18), 1048555LL);
  CI(eulerian_number(20, 19), 1LL);
  CI(eulerian_number(20, 20), 0LL);
  CI(eulerian_number(20, 21), 0LL);
  CI(eulerian_number(25, -1), INT64_MIN);
  CI(eulerian_number(25, 0), 1LL);
  CI(eulerian_number(25, 1), 33554406LL);
  CI(eulerian_number(25, 2), 846416194536LL);
  CI(eulerian_number(25, 12), INT64_MIN);
  CI(eulerian_number(25, 23), 33554406LL);
  CI(eulerian_number(25, 24), 1LL);
  CI(eulerian_number(25, 25), 0LL);
  CI(eulerian_number(25, 26), 0LL);
  CI(eulerian_number(30, -1), INT64_MIN);
  CI(eulerian_number(30, 0), 1LL);
  CI(eulerian_number(30, 1), 1073741793LL);
  CI(eulerian_number(30, 2), 205857846098570LL);
  CI(eulerian_number(30, 15), INT64_MIN);
  CI(eulerian_number(30, 28), 1073741793LL);
  CI(eulerian_number(30, 29), 1LL);
  CI(eulerian_number(30, 30), 0LL);
  CI(eulerian_number(30, 31), 0LL);
  CI(eulerian_number(100, -1), INT64_MIN);
  CI(eulerian_number(100, 0), 1LL);
  CI(eulerian_number(100, 1), INT64_MIN);
  CI(eulerian_number(100, 2), INT64_MIN);
  CI(eulerian_number(100, 50), INT64_MIN);
  CI(eulerian_number(100, 98), INT64_MIN);
  CI(eulerian_number(100, 99), 1LL);
  CI(eulerian_number(100, 100), 0LL);
  CI(eulerian_number(100, 101), 0LL);
  CI(narayana_number(0, -1), INT64_MIN);
  CI(narayana_number(0, 0), INT64_MIN);
  CI(narayana_number(0, 1), INT64_MIN);
  CI(narayana_number(0, 2), INT64_MIN);
  CI(narayana_number(1, -1), INT64_MIN);
  CI(narayana_number(1, 0), 0LL);
  CI(narayana_number(1, 1), 1LL);
  CI(narayana_number(1, 2), 0LL);
  CI(narayana_number(2, -1), INT64_MIN);
  CI(narayana_number(2, 0), 0LL);
  CI(narayana_number(2, 1), 1LL);
  CI(narayana_number(2, 2), 1LL);
  CI(narayana_number(2, 3), 0LL);
  CI(narayana_number(3, -1), INT64_MIN);
  CI(narayana_number(3, 0), 0LL);
  CI(narayana_number(3, 1), 1LL);
  CI(narayana_number(3, 2), 3LL);
  CI(narayana_number(3, 3), 1LL);
  CI(narayana_number(3, 4), 0LL);
  CI(narayana_number(4, -1), INT64_MIN);
  CI(narayana_number(4, 0), 0LL);
  CI(narayana_number(4, 1), 1LL);
  CI(narayana_number(4, 2), 6LL);
  CI(narayana_number(4, 3), 6LL);
  CI(narayana_number(4, 4), 1LL);
  CI(narayana_number(4, 5), 0LL);
  CI(narayana_number(5, -1), INT64_MIN);
  CI(narayana_number(5, 0), 0LL);
  CI(narayana_number(5, 1), 1LL);
  CI(narayana_number(5, 2), 10LL);
  CI(narayana_number(5, 4), 10LL);
  CI(narayana_number(5, 5), 1LL);
  CI(narayana_number(5, 6), 0LL);
  CI(narayana_number(6, -1), INT64_MIN);
  CI(narayana_number(6, 0), 0LL);
  CI(narayana_number(6, 1), 1LL);
  CI(narayana_number(6, 2), 15LL);
  CI(narayana_number(6, 3), 50LL);
  CI(narayana_number(6, 5), 15LL);
  CI(narayana_number(6, 6), 1LL);
  CI(narayana_number(6, 7), 0LL);
  CI(narayana_number(7, -1), INT64_MIN);
  CI(narayana_number(7, 0), 0LL);
  CI(narayana_number(7, 1), 1LL);
  CI(narayana_number(7, 2), 21LL);
  CI(narayana_number(7, 3), 105LL);
  CI(narayana_number(7, 6), 21LL);
  CI(narayana_number(7, 7), 1LL);
  CI(narayana_number(7, 8), 0LL);
  CI(narayana_number(8, -1), INT64_MIN);
  CI(narayana_number(8, 0), 0LL);
  CI(narayana_number(8, 1), 1LL);
  CI(narayana_number(8, 2), 28LL);
  CI(narayana_number(8, 4), 490LL);
  CI(narayana_number(8, 7), 28LL);
  CI(narayana_number(8, 8), 1LL);
  CI(narayana_number(8, 9), 0LL);
  CI(narayana_number(9, -1), INT64_MIN);
  CI(narayana_number(9, 0), 0LL);
  CI(narayana_number(9, 1), 1LL);
  CI(narayana_number(9, 2), 36LL);
  CI(narayana_number(9, 4), 1176LL);
  CI(narayana_number(9, 8), 36LL);
  CI(narayana_number(9, 9), 1LL);
  CI(narayana_number(9, 10), 0LL);
  CI(narayana_number(12, -1), INT64_MIN);
  CI(narayana_number(12, 0), 0LL);
  CI(narayana_number(12, 1), 1LL);
  CI(narayana_number(12, 2), 66LL);
  CI(narayana_number(12, 6), 60984LL);
  CI(narayana_number(12, 11), 66LL);
  CI(narayana_number(12, 12), 1LL);
  CI(narayana_number(12, 13), 0LL);
  CI(narayana_number(20, -1), INT64_MIN);
  CI(narayana_number(20, 0), 0LL);
  CI(narayana_number(20, 1), 1LL);
  CI(narayana_number(20, 2), 190LL);
  CI(narayana_number(20, 10), 1551580888LL);
  CI(narayana_number(20, 19), 190LL);
  CI(narayana_number(20, 20), 1LL);
  CI(narayana_number(20, 21), 0LL);
  CI(narayana_number(30, -1), INT64_MIN);
  CI(narayana_number(30, 0), 0LL);
  CI(narayana_number(30, 1), 1LL);
  CI(narayana_number(30, 2), 435LL);
  CI(narayana_number(30, 15), 751920156592200LL);
  CI(narayana_number(30, 29), 435LL);
  CI(narayana_number(30, 30), 1LL);
  CI(narayana_number(30, 31), 0LL);
  CI(narayana_number(40, -1), INT64_MIN);
  CI(narayana_number(40, 0), 0LL);
  CI(narayana_number(40, 1), 1LL);
  CI(narayana_number(40, 2), 780LL);
  CI(narayana_number(40, 20), INT64_MIN);
  CI(narayana_number(40, 39), 780LL);
  CI(narayana_number(40, 40), 1LL);
  CI(narayana_number(40, 41), 0LL);
  CI(narayana_number(60, -1), INT64_MIN);
  CI(narayana_number(60, 0), 0LL);
  CI(narayana_number(60, 1), 1LL);
  CI(narayana_number(60, 2), 1770LL);
  CI(narayana_number(60, 30), INT64_MIN);
  CI(narayana_number(60, 59), 1770LL);
  CI(narayana_number(60, 60), 1LL);
  CI(narayana_number(60, 61), 0LL);
  CI(narayana_number(61, -1), INT64_MIN);
  CI(narayana_number(61, 0), INT64_MIN);
  CI(narayana_number(61, 1), INT64_MIN);
  CI(narayana_number(61, 2), INT64_MIN);
  CI(narayana_number(61, 30), INT64_MIN);
  CI(narayana_number(61, 60), INT64_MIN);
  CI(narayana_number(61, 61), INT64_MIN);
  CI(narayana_number(61, 62), INT64_MIN);
  CI(multinomial_coefficient(IV(V{})), 1LL);
  CI(multinomial_coefficient(IV(V{5})), 1LL);
  CI(multinomial_coefficient(IV(V{0})), 1LL);
  CI(multinomial_coefficient(IV(V{0, 0})), 1LL);
  CI(multinomial_coefficient(IV(V{2, 3, 4})), 1260LL);
  CI(multinomial_coefficient(IV(V{1, 1, 1, 1, 1})), 120LL);
  CI(multinomial_coefficient(IV(V{3, 0, 3})), 20LL);
  CI(multinomial_coefficient(IV(V{10, 10})), 184756LL);
  CI(multinomial_coefficient(IV(V{20, 20, 20})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{1, 200})), 201LL);
  CI(multinomial_coefficient(IV(V{5, 5, 5, 5, 5})), 623360743125120LL);
  CI(multinomial_coefficient(IV(V{30, 30, 30})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{7, 8, 9, 10})), 1103284402265073600LL);
  CI(multinomial_coefficient(IV(V{-1, 3})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{3, -1})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{34, 34, 34})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{25, 25, 25, 25})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{33, 33, 33, 1})), INT64_MIN);
  CI(multinomial_coefficient(IV(V{64, 1})), 65LL);
  CI(multinomial_coefficient(IV(V{0, 62, 1})), 63LL);
  CI(partitions_into_k_parts(0, 0), 1LL);
  CI(partitions_into_k_parts(0, 1), 0LL);
  CI(partitions_into_k_parts(5, 0), 0LL);
  CI(partitions_into_k_parts(1, 1), 1LL);
  CI(partitions_into_k_parts(5, 5), 1LL);
  CI(partitions_into_k_parts(5, 6), 0LL);
  CI(partitions_into_k_parts(6, 3), 3LL);
  CI(partitions_into_k_parts(10, 3), 8LL);
  CI(partitions_into_k_parts(20, 4), 64LL);
  CI(partitions_into_k_parts(30, 7), 618LL);
  CI(partitions_into_k_parts(30, 29), 1LL);
  CI(partitions_into_k_parts(31, 3), 80LL);
  CI(partitions_into_k_parts(100, 5), 38225LL);
  CI(partitions_into_k_parts(200, 7), 21591496LL);
  CI(partitions_into_k_parts(500, 20), 112793665357995094LL);
  CI(partitions_into_k_parts(1000, 40), INT64_MIN);
  CI(partitions_into_k_parts(3000, 3), 750000LL);
  CI(partitions_into_k_parts(3001, 2), INT64_MIN);
  CI(partitions_into_k_parts(-1, 2), INT64_MIN);
  CI(partitions_into_k_parts(4, -1), INT64_MIN);
  CI(partitions_into_k_parts(2000, 300), INT64_MIN);
  CI(partitions_into_k_parts(300, 150), 40853235313LL);
  CI(necklace_count(0, 0), 1LL);
  CI(necklace_count(0, 1), 1LL);
  CI(necklace_count(0, 2), 1LL);
  CI(necklace_count(0, 3), 1LL);
  CI(necklace_count(0, 4), 1LL);
  CI(necklace_count(1, 0), 0LL);
  CI(necklace_count(1, 1), 1LL);
  CI(necklace_count(1, 2), 2LL);
  CI(necklace_count(1, 3), 3LL);
  CI(necklace_count(1, 4), 4LL);
  CI(necklace_count(2, 0), 0LL);
  CI(necklace_count(2, 1), 1LL);
  CI(necklace_count(2, 2), 3LL);
  CI(necklace_count(2, 3), 6LL);
  CI(necklace_count(2, 4), 10LL);
  CI(necklace_count(3, 0), 0LL);
  CI(necklace_count(3, 1), 1LL);
  CI(necklace_count(3, 2), 4LL);
  CI(necklace_count(3, 3), 11LL);
  CI(necklace_count(3, 4), 24LL);
  CI(necklace_count(4, 0), 0LL);
  CI(necklace_count(4, 1), 1LL);
  CI(necklace_count(4, 2), 6LL);
  CI(necklace_count(4, 3), 24LL);
  CI(necklace_count(4, 4), 70LL);
  CI(necklace_count(5, 0), 0LL);
  CI(necklace_count(5, 1), 1LL);
  CI(necklace_count(5, 2), 8LL);
  CI(necklace_count(5, 3), 51LL);
  CI(necklace_count(5, 4), 208LL);
  CI(necklace_count(6, 0), 0LL);
  CI(necklace_count(6, 1), 1LL);
  CI(necklace_count(6, 2), 14LL);
  CI(necklace_count(6, 3), 130LL);
  CI(necklace_count(6, 4), 700LL);
  CI(necklace_count(7, 0), 0LL);
  CI(necklace_count(7, 1), 1LL);
  CI(necklace_count(7, 2), 20LL);
  CI(necklace_count(7, 3), 315LL);
  CI(necklace_count(7, 4), 2344LL);
  CI(necklace_count(8, 0), 0LL);
  CI(necklace_count(8, 1), 1LL);
  CI(necklace_count(8, 2), 36LL);
  CI(necklace_count(8, 3), 834LL);
  CI(necklace_count(8, 4), 8230LL);
  CI(necklace_count(10, 2), 108LL);
  CI(necklace_count(12, 3), 44368LL);
  CI(necklace_count(20, 2), 52488LL);
  CI(necklace_count(30, 5), INT64_MIN);
  CI(necklace_count(45, 3), INT64_MIN);
  CI(necklace_count(36, 2), 1908881900LL);
  CI(necklace_count(60, 2), 19215358428046176LL);
  CI(necklace_count(64, 2), 288230376218822676LL);
  CI(necklace_count(100, 2), INT64_MIN);
  CI(necklace_count(400, 2), INT64_MIN);
  CI(necklace_count(401, 2), INT64_MIN);
  CI(necklace_count(-1, 2), INT64_MIN);
  CI(necklace_count(5, -1), INT64_MIN);
  CI(necklace_count(30, 100), INT64_MIN);
  CI(necklace_count(13, 7), 7453000807LL);
}

TEST(permutations_combinations) {
  CV(next_permutation(IV(V{1, 2, 3})), V{1.0, 3.0, 2.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{3, 2, 1})), V{}, 1e-09, 0.0);
  CV(next_permutation(IV(V{1, 3, 2})), V{2.0, 1.0, 3.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{2, 3, 1})), V{3.0, 1.0, 2.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{1, 2, 3, 6, 5, 4})), V{1.0, 2.0, 4.0, 3.0, 5.0, 6.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{1, 1, 2})), V{1.0, 2.0, 1.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{1, 2, 2})), V{2.0, 1.0, 2.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{2, 1, 1})), V{}, 1e-09, 0.0);
  CV(next_permutation(IV(V{5})), V{}, 1e-09, 0.0);
  CV(next_permutation(IV(V{0, 0, 0})), V{}, 1e-09, 0.0);
  CV(next_permutation(IV(V{1, 5, 1})), V{5.0, 1.0, 1.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{4, 3, 2, 1})), V{}, 1e-09, 0.0);
  CV(next_permutation(IV(V{3, 1, 2, 2})), V{3.0, 2.0, 1.0, 2.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{10, -5, 7, 7})), V{10.0, 7.0, -5.0, 7.0}, 1e-09, 0.0);
  CV(next_permutation(IV(V{})), V{}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{})), 0LL);
  CV(permutation_unrank(0, 0), V{}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0})), 0LL);
  CV(permutation_unrank(1, 0), V{0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1})), 0LL);
  CV(permutation_unrank(2, 0), V{0.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 0})), 1LL);
  CV(permutation_unrank(2, 1), V{1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2})), 0LL);
  CV(permutation_unrank(3, 0), V{0.0, 1.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 2, 1})), 1LL);
  CV(permutation_unrank(3, 1), V{0.0, 2.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 0, 2})), 2LL);
  CV(permutation_unrank(3, 2), V{1.0, 0.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 2, 0})), 3LL);
  CV(permutation_unrank(3, 3), V{1.0, 2.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 0, 1})), 4LL);
  CV(permutation_unrank(3, 4), V{2.0, 0.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 1, 0})), 5LL);
  CV(permutation_unrank(3, 5), V{2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3})), 0LL);
  CV(permutation_unrank(4, 0), V{0.0, 1.0, 2.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 3, 2})), 1LL);
  CV(permutation_unrank(4, 1), V{0.0, 1.0, 3.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 0, 2, 3})), 6LL);
  CV(permutation_unrank(4, 6), V{1.0, 0.0, 2.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 0, 3, 2})), 7LL);
  CV(permutation_unrank(4, 7), V{1.0, 0.0, 3.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 2, 0, 3})), 8LL);
  CV(permutation_unrank(4, 8), V{1.0, 2.0, 0.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 0, 1, 3})), 12LL);
  CV(permutation_unrank(4, 12), V{2.0, 0.0, 1.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{3, 1, 0, 2})), 20LL);
  CV(permutation_unrank(4, 20), V{3.0, 1.0, 0.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{3, 2, 1, 0})), 23LL);
  CV(permutation_unrank(4, 23), V{3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4})), 0LL);
  CV(permutation_unrank(5, 0), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 3, 4, 0, 2})), 40LL);
  CV(permutation_unrank(5, 40), V{1.0, 3.0, 4.0, 0.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 1, 4, 3, 0})), 59LL);
  CV(permutation_unrank(5, 59), V{2.0, 1.0, 4.0, 3.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 3, 0, 1, 4})), 60LL);
  CV(permutation_unrank(5, 60), V{2.0, 3.0, 0.0, 1.0, 4.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{4, 0, 2, 1, 3})), 98LL);
  CV(permutation_unrank(5, 98), V{4.0, 0.0, 2.0, 1.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{4, 2, 0, 3, 1})), 109LL);
  CV(permutation_unrank(5, 109), V{4.0, 2.0, 0.0, 3.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{4, 3, 2, 1, 0})), 119LL);
  CV(permutation_unrank(5, 119), V{4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5})), 0LL);
  CV(permutation_unrank(6, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 4, 3, 1, 5, 2})), 85LL);
  CV(permutation_unrank(6, 85), V{0.0, 4.0, 3.0, 1.0, 5.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 4, 5, 3, 1, 2})), 94LL);
  CV(permutation_unrank(6, 94), V{0.0, 4.0, 5.0, 3.0, 1.0, 2.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 0, 1, 3, 4, 5})), 240LL);
  CV(permutation_unrank(6, 240), V{2.0, 0.0, 1.0, 3.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 5, 0, 1, 3, 4})), 336LL);
  CV(permutation_unrank(6, 336), V{2.0, 5.0, 0.0, 1.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{3, 0, 1, 2, 4, 5})), 360LL);
  CV(permutation_unrank(6, 360), V{3.0, 0.0, 1.0, 2.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{4, 3, 5, 1, 2, 0})), 573LL);
  CV(permutation_unrank(6, 573), V{4.0, 3.0, 5.0, 1.0, 2.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{5, 4, 3, 2, 1, 0})), 719LL);
  CV(permutation_unrank(6, 719), V{5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6})), 0LL);
  CV(permutation_unrank(7, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 6, 4, 2, 5, 3, 0})), 1403LL);
  CV(permutation_unrank(7, 1403), V{1.0, 6.0, 4.0, 2.0, 5.0, 3.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 0, 5, 4, 3, 6, 1})), 1527LL);
  CV(permutation_unrank(7, 1527), V{2.0, 0.0, 5.0, 4.0, 3.0, 6.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 3, 0, 1, 4, 5, 6})), 1680LL);
  CV(permutation_unrank(7, 1680), V{2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 3, 1, 5, 6, 4, 0})), 1721LL);
  CV(permutation_unrank(7, 1721), V{2.0, 3.0, 1.0, 5.0, 6.0, 4.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{3, 4, 0, 1, 2, 5, 6})), 2520LL);
  CV(permutation_unrank(7, 2520), V{3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{5, 4, 1, 2, 6, 0, 3})), 4114LL);
  CV(permutation_unrank(7, 4114), V{5.0, 4.0, 1.0, 2.0, 6.0, 0.0, 3.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{6, 5, 4, 3, 2, 1, 0})), 5039LL);
  CV(permutation_unrank(7, 5039), V{6.0, 5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CV(permutation_unrank(8, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7})), 0LL);
  CV(permutation_unrank(8, 1), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 7.0, 6.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 7, 6})), 1LL);
  CV(permutation_unrank(8, 2), V{0.0, 1.0, 2.0, 3.0, 4.0, 6.0, 5.0, 7.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 6, 5, 7})), 2LL);
  CV(permutation_unrank(8, 39999), V{7.0, 6.0, 3.0, 1.0, 4.0, 2.0, 5.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{7, 6, 3, 1, 4, 2, 5, 0})), 39999LL);
  CV(permutation_unrank(8, 40319), V{7.0, 6.0, 5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{7, 6, 5, 4, 3, 2, 1, 0})), 40319LL);
  CV(permutation_unrank(8, 12345), V{2.0, 4.0, 0.0, 7.0, 3.0, 5.0, 6.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 4, 0, 7, 3, 5, 6, 1})), 12345LL);
  CV(permutation_unrank(12, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11})), 0LL);
  CV(permutation_unrank(12, 1), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 11.0, 10.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 10})), 1LL);
  CV(permutation_unrank(12, 479001599), V{11.0, 10.0, 9.0, 8.0, 7.0, 6.0, 5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0})), 479001599LL);
  CV(permutation_unrank(12, 239500800), V{6.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 7.0, 8.0, 9.0, 10.0, 11.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{6, 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11})), 239500800LL);
  CV(permutation_unrank(12, 68428800), V{1.0, 8.0, 10.0, 6.0, 2.0, 3.0, 0.0, 4.0, 5.0, 7.0, 9.0, 11.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{1, 8, 10, 6, 2, 3, 0, 4, 5, 7, 9, 11})), 68428800LL);
  CV(permutation_unrank(12, 353633145), V{8.0, 10.0, 4.0, 5.0, 7.0, 2.0, 0.0, 11.0, 3.0, 6.0, 9.0, 1.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{8, 10, 4, 5, 7, 2, 0, 11, 3, 6, 9, 1})), 353633145LL);
  CV(permutation_unrank(20, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 17.0, 18.0, 19.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19})), 0LL);
  CV(permutation_unrank(20, 1), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 17.0, 19.0, 18.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 18})), 1LL);
  CV(permutation_unrank(20, 2432902008176639999), V{19.0, 18.0, 17.0, 16.0, 15.0, 14.0, 13.0, 12.0, 11.0, 10.0, 9.0, 8.0, 7.0, 6.0, 5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0})), 2432902008176639999LL);
  CV(permutation_unrank(20, 1216451004088320000), V{10.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0, 17.0, 18.0, 19.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{10, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19})), 1216451004088320000LL);
  CV(permutation_unrank(20, 347557429739520000), V{2.0, 17.0, 6.0, 3.0, 9.0, 16.0, 18.0, 0.0, 1.0, 4.0, 5.0, 7.0, 8.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 19.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 17, 6, 3, 9, 16, 18, 0, 1, 4, 5, 7, 8, 10, 11, 12, 13, 14, 15, 19})), 347557429739520000LL);
  CV(permutation_unrank(20, 123456789012345), V{0.0, 1.0, 2.0, 8.0, 18.0, 10.0, 4.0, 19.0, 14.0, 16.0, 9.0, 11.0, 13.0, 6.0, 3.0, 17.0, 7.0, 12.0, 15.0, 5.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{0, 1, 2, 8, 18, 10, 4, 19, 14, 16, 9, 11, 13, 6, 3, 17, 7, 12, 15, 5})), 123456789012345LL);
  CI(permutation_rank(IV(V{0, 1, 1})), INT64_MIN);
  CI(permutation_rank(IV(V{1, 2, 3})), INT64_MIN);
  CI(permutation_rank(IV(V{0, -1, 2})), INT64_MIN);
  CI(permutation_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20})), INT64_MIN);
  CI(permutation_rank(IV(V{})), 0LL);
  CV(permutation_unrank(3, 6), V{}, 1e-09, 0.0);
  CV(permutation_unrank(3, -1), V{}, 1e-09, 0.0);
  CV(permutation_unrank(-1, 0), V{}, 1e-09, 0.0);
  CV(permutation_unrank(21, 0), V{}, 1e-09, 0.0);
  CV(permutation_unrank(0, 0), V{}, 1e-09, 0.0);
  CV(permutation_unrank(0, 1), V{}, 1e-09, 0.0);
  CV(permutation_unrank(1, 0), V{0.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1}), 4), 0LL);
  CV(combination_unrank(4, 2, 0), V{0.0, 1.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 2}), 4), 1LL);
  CV(combination_unrank(4, 2, 1), V{0.0, 2.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 3}), 4), 2LL);
  CV(combination_unrank(4, 2, 2), V{0.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 2}), 4), 3LL);
  CV(combination_unrank(4, 2, 3), V{1.0, 2.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{2, 3}), 4), 5LL);
  CV(combination_unrank(4, 2, 5), V{2.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2}), 5), 0LL);
  CV(combination_unrank(5, 3, 0), V{0.0, 1.0, 2.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 3}), 5), 1LL);
  CV(combination_unrank(5, 3, 1), V{0.0, 1.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 2, 3}), 5), 3LL);
  CV(combination_unrank(5, 3, 3), V{0.0, 2.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 3, 4}), 5), 5LL);
  CV(combination_unrank(5, 3, 5), V{0.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{2, 3, 4}), 5), 9LL);
  CV(combination_unrank(5, 3, 9), V{2.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0}), 6), 0LL);
  CV(combination_unrank(6, 1, 0), V{0.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1}), 6), 1LL);
  CV(combination_unrank(6, 1, 1), V{1.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{2}), 6), 2LL);
  CV(combination_unrank(6, 1, 2), V{2.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{3}), 6), 3LL);
  CV(combination_unrank(6, 1, 3), V{3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{5}), 6), 5LL);
  CV(combination_unrank(6, 1, 5), V{5.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4, 5}), 6), 0LL);
  CV(combination_unrank(6, 6, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2}), 7), 0LL);
  CV(combination_unrank(7, 3, 0), V{0.0, 1.0, 2.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 3}), 7), 1LL);
  CV(combination_unrank(7, 3, 1), V{0.0, 1.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 3, 6}), 7), 11LL);
  CV(combination_unrank(7, 3, 11), V{0.0, 3.0, 6.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 2, 5}), 7), 17LL);
  CV(combination_unrank(7, 3, 17), V{1.0, 2.0, 5.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{4, 5, 6}), 7), 34LL);
  CV(combination_unrank(7, 3, 34), V{4.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3}), 10), 0LL);
  CV(combination_unrank(10, 4, 0), V{0.0, 1.0, 2.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 4}), 10), 1LL);
  CV(combination_unrank(10, 4, 1), V{0.0, 1.0, 2.0, 4.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 4, 6, 9}), 10), 70LL);
  CV(combination_unrank(10, 4, 70), V{0.0, 4.0, 6.0, 9.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 3, 4, 5}), 10), 105LL);
  CV(combination_unrank(10, 4, 105), V{1.0, 3.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{6, 7, 8, 9}), 10), 209LL);
  CV(combination_unrank(10, 4, 209), V{6.0, 7.0, 8.0, 9.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4}), 12), 0LL);
  CV(combination_unrank(12, 5, 0), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 5}), 12), 1LL);
  CV(combination_unrank(12, 5, 1), V{0.0, 1.0, 2.0, 3.0, 5.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 4, 5, 6, 11}), 12), 264LL);
  CV(combination_unrank(12, 5, 264), V{0.0, 4.0, 5.0, 6.0, 11.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 2, 6, 7, 10}), 12), 396LL);
  CV(combination_unrank(12, 5, 396), V{1.0, 2.0, 6.0, 7.0, 10.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{7, 8, 9, 10, 11}), 12), 791LL);
  CV(combination_unrank(12, 5, 791), V{7.0, 8.0, 9.0, 10.0, 11.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4, 5, 6}), 14), 0LL);
  CV(combination_unrank(14, 7, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4, 5, 7}), 14), 1LL);
  CV(combination_unrank(14, 7, 1), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 7.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 2, 5, 6, 8, 9, 11}), 14), 1144LL);
  CV(combination_unrank(14, 7, 1144), V{0.0, 2.0, 5.0, 6.0, 8.0, 9.0, 11.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 2, 3, 4, 5, 6, 7}), 14), 1716LL);
  CV(combination_unrank(14, 7, 1716), V{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{7, 8, 9, 10, 11, 12, 13}), 14), 3431LL);
  CV(combination_unrank(14, 7, 3431), V{7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0}, 1e-09, 0.0);
  CV(combination_unrank(40, 5, 0), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4}), 40), 0LL);
  CV(combination_unrank(40, 5, 658007), V{35.0, 36.0, 37.0, 38.0, 39.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{35, 36, 37, 38, 39}), 40), 658007LL);
  CV(combination_unrank(40, 5, 400000), V{6.0, 11.0, 28.0, 31.0, 36.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{6, 11, 28, 31, 36}), 40), 400000LL);
  CV(combination_unrank(60, 8, 2147483653), V{11.0, 16.0, 25.0, 27.0, 32.0, 47.0, 51.0, 54.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{11, 16, 25, 27, 32, 47, 51, 54}), 60), 2147483653LL);
  CV(combination_unrank(100, 10, 1000000000000), V{0.0, 9.0, 21.0, 28.0, 64.0, 78.0, 84.0, 90.0, 91.0, 92.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 9, 21, 28, 64, 78, 84, 90, 91, 92}), 100), 1000000000000LL);
  CV(combination_unrank(100, 3, 161699), V{97.0, 98.0, 99.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{97, 98, 99}), 100), 161699LL);
  CV(combination_unrank(120, 2, 7139), V{118.0, 119.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{118, 119}), 120), 7139LL);
  CV(combination_unrank(30, 15, 155117519), V{15.0, 16.0, 17.0, 18.0, 19.0, 20.0, 21.0, 22.0, 23.0, 24.0, 25.0, 26.0, 27.0, 28.0, 29.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29}), 30), 155117519LL);
  CV(combination_unrank(16, 8, 12869), V{8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{8, 9, 10, 11, 12, 13, 14, 15}), 16), 12869LL);
  CV(combination_unrank(16, 8, 0), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7}), 16), 0LL);
  CI(combination_rank(IV(V{1, 1}), 5), INT64_MIN);
  CI(combination_rank(IV(V{3, 1}), 5), INT64_MIN);
  CI(combination_rank(IV(V{1, 5}), 5), INT64_MIN);
  CI(combination_rank(IV(V{-1, 2}), 5), INT64_MIN);
  CI(combination_rank(IV(V{0, 1, 2}), 2), INT64_MIN);
  CI(combination_rank(IV(V{}), 5), 0LL);
  CI(combination_rank(IV(V{0}), -1), INT64_MIN);
  CI(combination_rank(IV(V{0, 1}), 121), INT64_MIN);
  CI(combination_rank(IV(V{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49}), 100), 0LL);
  CV(combination_unrank(5, 2, 10), V{}, 1e-09, 0.0);
  CV(combination_unrank(5, 2, -1), V{}, 1e-09, 0.0);
  CV(combination_unrank(5, 6, 0), V{}, 1e-09, 0.0);
  CV(combination_unrank(5, -1, 0), V{}, 1e-09, 0.0);
  CV(combination_unrank(-1, 0, 0), V{}, 1e-09, 0.0);
  CV(combination_unrank(5, 0, 0), V{}, 1e-09, 0.0);
  CV(combination_unrank(5, 0, 1), V{}, 1e-09, 0.0);
  CV(combination_unrank(0, 0, 0), V{}, 1e-09, 0.0);
  CV(combination_unrank(121, 1, 0), V{}, 1e-09, 0.0);
  CM(combinations_list(1, 1), 1, 1, V{0.0}, 1e-09, 0.0);
  CM(combinations_list(4, 1), 4, 1, V{0.0, 1.0, 2.0, 3.0}, 1e-09, 0.0);
  CM(combinations_list(4, 2), 6, 2, V{0.0, 1.0, 0.0, 2.0, 0.0, 3.0, 1.0, 2.0, 1.0, 3.0, 2.0, 3.0}, 1e-09, 0.0);
  CM(combinations_list(4, 4), 1, 4, V{0.0, 1.0, 2.0, 3.0}, 1e-09, 0.0);
  CM(combinations_list(5, 3), 10, 3, V{0.0, 1.0, 2.0, 0.0, 1.0, 3.0, 0.0, 1.0, 4.0, 0.0, 2.0, 3.0, 0.0, 2.0, 4.0, 0.0, 3.0, 4.0, 1.0, 2.0, 3.0, 1.0, 2.0, 4.0, 1.0, 3.0, 4.0, 2.0, 3.0, 4.0}, 1e-09, 0.0);
  CM(combinations_list(6, 3), 20, 3, V{0.0, 1.0, 2.0, 0.0, 1.0, 3.0, 0.0, 1.0, 4.0, 0.0, 1.0, 5.0, 0.0, 2.0, 3.0, 0.0, 2.0, 4.0, 0.0, 2.0, 5.0, 0.0, 3.0, 4.0, 0.0, 3.0, 5.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 1.0, 2.0, 4.0, 1.0, 2.0, 5.0, 1.0, 3.0, 4.0, 1.0, 3.0, 5.0, 1.0, 4.0, 5.0, 2.0, 3.0, 4.0, 2.0, 3.0, 5.0, 2.0, 4.0, 5.0, 3.0, 4.0, 5.0}, 1e-09, 0.0);
  CM(combinations_list(8, 4), 70, 4, V{0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 2.0, 4.0, 0.0, 1.0, 2.0, 5.0, 0.0, 1.0, 2.0, 6.0, 0.0, 1.0, 2.0, 7.0, 0.0, 1.0, 3.0, 4.0, 0.0, 1.0, 3.0, 5.0, 0.0, 1.0, 3.0, 6.0, 0.0, 1.0, 3.0, 7.0, 0.0, 1.0, 4.0, 5.0, 0.0, 1.0, 4.0, 6.0, 0.0, 1.0, 4.0, 7.0, 0.0, 1.0, 5.0, 6.0, 0.0, 1.0, 5.0, 7.0, 0.0, 1.0, 6.0, 7.0, 0.0, 2.0, 3.0, 4.0, 0.0, 2.0, 3.0, 5.0, 0.0, 2.0, 3.0, 6.0, 0.0, 2.0, 3.0, 7.0, 0.0, 2.0, 4.0, 5.0, 0.0, 2.0, 4.0, 6.0, 0.0, 2.0, 4.0, 7.0, 0.0, 2.0, 5.0, 6.0, 0.0, 2.0, 5.0, 7.0, 0.0, 2.0, 6.0, 7.0, 0.0, 3.0, 4.0, 5.0, 0.0, 3.0, 4.0, 6.0, 0.0, 3.0, 4.0, 7.0, 0.0, 3.0, 5.0, 6.0, 0.0, 3.0, 5.0, 7.0, 0.0, 3.0, 6.0, 7.0, 0.0, 4.0, 5.0, 6.0, 0.0, 4.0, 5.0, 7.0, 0.0, 4.0, 6.0, 7.0, 0.0, 5.0, 6.0, 7.0, 1.0, 2.0, 3.0, 4.0, 1.0, 2.0, 3.0, 5.0, 1.0, 2.0, 3.0, 6.0, 1.0, 2.0, 3.0, 7.0, 1.0, 2.0, 4.0, 5.0, 1.0, 2.0, 4.0, 6.0, 1.0, 2.0, 4.0, 7.0, 1.0, 2.0, 5.0, 6.0, 1.0, 2.0, 5.0, 7.0, 1.0, 2.0, 6.0, 7.0, 1.0, 3.0, 4.0, 5.0, 1.0, 3.0, 4.0, 6.0, 1.0, 3.0, 4.0, 7.0, 1.0, 3.0, 5.0, 6.0, 1.0, 3.0, 5.0, 7.0, 1.0, 3.0, 6.0, 7.0, 1.0, 4.0, 5.0, 6.0, 1.0, 4.0, 5.0, 7.0, 1.0, 4.0, 6.0, 7.0, 1.0, 5.0, 6.0, 7.0, 2.0, 3.0, 4.0, 5.0, 2.0, 3.0, 4.0, 6.0, 2.0, 3.0, 4.0, 7.0, 2.0, 3.0, 5.0, 6.0, 2.0, 3.0, 5.0, 7.0, 2.0, 3.0, 6.0, 7.0, 2.0, 4.0, 5.0, 6.0, 2.0, 4.0, 5.0, 7.0, 2.0, 4.0, 6.0, 7.0, 2.0, 5.0, 6.0, 7.0, 3.0, 4.0, 5.0, 6.0, 3.0, 4.0, 5.0, 7.0, 3.0, 4.0, 6.0, 7.0, 3.0, 5.0, 6.0, 7.0, 4.0, 5.0, 6.0, 7.0}, 1e-09, 0.0);
  CM(combinations_list(10, 3), 120, 3, V{0.0, 1.0, 2.0, 0.0, 1.0, 3.0, 0.0, 1.0, 4.0, 0.0, 1.0, 5.0, 0.0, 1.0, 6.0, 0.0, 1.0, 7.0, 0.0, 1.0, 8.0, 0.0, 1.0, 9.0, 0.0, 2.0, 3.0, 0.0, 2.0, 4.0, 0.0, 2.0, 5.0, 0.0, 2.0, 6.0, 0.0, 2.0, 7.0, 0.0, 2.0, 8.0, 0.0, 2.0, 9.0, 0.0, 3.0, 4.0, 0.0, 3.0, 5.0, 0.0, 3.0, 6.0, 0.0, 3.0, 7.0, 0.0, 3.0, 8.0, 0.0, 3.0, 9.0, 0.0, 4.0, 5.0, 0.0, 4.0, 6.0, 0.0, 4.0, 7.0, 0.0, 4.0, 8.0, 0.0, 4.0, 9.0, 0.0, 5.0, 6.0, 0.0, 5.0, 7.0, 0.0, 5.0, 8.0, 0.0, 5.0, 9.0, 0.0, 6.0, 7.0, 0.0, 6.0, 8.0, 0.0, 6.0, 9.0, 0.0, 7.0, 8.0, 0.0, 7.0, 9.0, 0.0, 8.0, 9.0, 1.0, 2.0, 3.0, 1.0, 2.0, 4.0, 1.0, 2.0, 5.0, 1.0, 2.0, 6.0, 1.0, 2.0, 7.0, 1.0, 2.0, 8.0, 1.0, 2.0, 9.0, 1.0, 3.0, 4.0, 1.0, 3.0, 5.0, 1.0, 3.0, 6.0, 1.0, 3.0, 7.0, 1.0, 3.0, 8.0, 1.0, 3.0, 9.0, 1.0, 4.0, 5.0, 1.0, 4.0, 6.0, 1.0, 4.0, 7.0, 1.0, 4.0, 8.0, 1.0, 4.0, 9.0, 1.0, 5.0, 6.0, 1.0, 5.0, 7.0, 1.0, 5.0, 8.0, 1.0, 5.0, 9.0, 1.0, 6.0, 7.0, 1.0, 6.0, 8.0, 1.0, 6.0, 9.0, 1.0, 7.0, 8.0, 1.0, 7.0, 9.0, 1.0, 8.0, 9.0, 2.0, 3.0, 4.0, 2.0, 3.0, 5.0, 2.0, 3.0, 6.0, 2.0, 3.0, 7.0, 2.0, 3.0, 8.0, 2.0, 3.0, 9.0, 2.0, 4.0, 5.0, 2.0, 4.0, 6.0, 2.0, 4.0, 7.0, 2.0, 4.0, 8.0, 2.0, 4.0, 9.0, 2.0, 5.0, 6.0, 2.0, 5.0, 7.0, 2.0, 5.0, 8.0, 2.0, 5.0, 9.0, 2.0, 6.0, 7.0, 2.0, 6.0, 8.0, 2.0, 6.0, 9.0, 2.0, 7.0, 8.0, 2.0, 7.0, 9.0, 2.0, 8.0, 9.0, 3.0, 4.0, 5.0, 3.0, 4.0, 6.0, 3.0, 4.0, 7.0, 3.0, 4.0, 8.0, 3.0, 4.0, 9.0, 3.0, 5.0, 6.0, 3.0, 5.0, 7.0, 3.0, 5.0, 8.0, 3.0, 5.0, 9.0, 3.0, 6.0, 7.0, 3.0, 6.0, 8.0, 3.0, 6.0, 9.0, 3.0, 7.0, 8.0, 3.0, 7.0, 9.0, 3.0, 8.0, 9.0, 4.0, 5.0, 6.0, 4.0, 5.0, 7.0, 4.0, 5.0, 8.0, 4.0, 5.0, 9.0, 4.0, 6.0, 7.0, 4.0, 6.0, 8.0, 4.0, 6.0, 9.0, 4.0, 7.0, 8.0, 4.0, 7.0, 9.0, 4.0, 8.0, 9.0, 5.0, 6.0, 7.0, 5.0, 6.0, 8.0, 5.0, 6.0, 9.0, 5.0, 7.0, 8.0, 5.0, 7.0, 9.0, 5.0, 8.0, 9.0, 6.0, 7.0, 8.0, 6.0, 7.0, 9.0, 6.0, 8.0, 9.0, 7.0, 8.0, 9.0}, 1e-09, 0.0);
  CM(combinations_list(12, 2), 66, 2, V{0.0, 1.0, 0.0, 2.0, 0.0, 3.0, 0.0, 4.0, 0.0, 5.0, 0.0, 6.0, 0.0, 7.0, 0.0, 8.0, 0.0, 9.0, 0.0, 10.0, 0.0, 11.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0, 1.0, 5.0, 1.0, 6.0, 1.0, 7.0, 1.0, 8.0, 1.0, 9.0, 1.0, 10.0, 1.0, 11.0, 2.0, 3.0, 2.0, 4.0, 2.0, 5.0, 2.0, 6.0, 2.0, 7.0, 2.0, 8.0, 2.0, 9.0, 2.0, 10.0, 2.0, 11.0, 3.0, 4.0, 3.0, 5.0, 3.0, 6.0, 3.0, 7.0, 3.0, 8.0, 3.0, 9.0, 3.0, 10.0, 3.0, 11.0, 4.0, 5.0, 4.0, 6.0, 4.0, 7.0, 4.0, 8.0, 4.0, 9.0, 4.0, 10.0, 4.0, 11.0, 5.0, 6.0, 5.0, 7.0, 5.0, 8.0, 5.0, 9.0, 5.0, 10.0, 5.0, 11.0, 6.0, 7.0, 6.0, 8.0, 6.0, 9.0, 6.0, 10.0, 6.0, 11.0, 7.0, 8.0, 7.0, 9.0, 7.0, 10.0, 7.0, 11.0, 8.0, 9.0, 8.0, 10.0, 8.0, 11.0, 9.0, 10.0, 9.0, 11.0, 10.0, 11.0}, 1e-09, 0.0);
  CM(combinations_list(15, 5), 3003, 5, V{0.0, 1.0, 2.0, 3.0, 4.0, 0.0, 1.0, 2.0, 3.0, 5.0, 0.0, 1.0, 2.0, 3.0, 6.0, 0.0, 1.0, 2.0, 3.0, 7.0, 0.0, 1.0, 2.0, 3.0, 8.0, 0.0, 1.0, 2.0, 3.0, 9.0, 0.0, 1.0, 2.0, 3.0, 10.0, 0.0, 1.0, 2.0, 3.0, 11.0, 0.0, 1.0, 2.0, 3.0, 12.0, 0.0, 1.0, 2.0, 3.0, 13.0, 0.0, 1.0, 2.0, 3.0, 14.0, 0.0, 1.0, 2.0, 4.0, 5.0, 0.0, 1.0, 2.0, 4.0, 6.0, 0.0, 1.0, 2.0, 4.0, 7.0, 0.0, 1.0, 2.0, 4.0, 8.0, 0.0, 1.0, 2.0, 4.0, 9.0, 0.0, 1.0, 2.0, 4.0, 10.0, 0.0, 1.0, 2.0, 4.0, 11.0, 0.0, 1.0, 2.0, 4.0, 12.0, 0.0, 1.0, 2.0, 4.0, 13.0, 0.0, 1.0, 2.0, 4.0, 14.0, 0.0, 1.0, 2.0, 5.0, 6.0, 0.0, 1.0, 2.0, 5.0, 7.0, 0.0, 1.0, 2.0, 5.0, 8.0, 0.0, 1.0, 2.0, 5.0, 9.0, 0.0, 1.0, 2.0, 5.0, 10.0, 0.0, 1.0, 2.0, 5.0, 11.0, 0.0, 1.0, 2.0, 5.0, 12.0, 0.0, 1.0, 2.0, 5.0, 13.0, 0.0, 1.0, 2.0, 5.0, 14.0, 0.0, 1.0, 2.0, 6.0, 7.0, 0.0, 1.0, 2.0, 6.0, 8.0, 0.0, 1.0, 2.0, 6.0, 9.0, 0.0, 1.0, 2.0, 6.0, 10.0, 0.0, 1.0, 2.0, 6.0, 11.0, 0.0, 1.0, 2.0, 6.0, 12.0, 0.0, 1.0, 2.0, 6.0, 13.0, 0.0, 1.0, 2.0, 6.0, 14.0, 0.0, 1.0, 2.0, 7.0, 8.0, 0.0, 1.0, 2.0, 7.0, 9.0, 0.0, 1.0, 2.0, 7.0, 10.0, 0.0, 1.0, 2.0, 7.0, 11.0, 0.0, 1.0, 2.0, 7.0, 12.0, 0.0, 1.0, 2.0, 7.0, 13.0, 0.0, 1.0, 2.0, 7.0, 14.0, 0.0, 1.0, 2.0, 8.0, 9.0, 0.0, 1.0, 2.0, 8.0, 10.0, 0.0, 1.0, 2.0, 8.0, 11.0, 0.0, 1.0, 2.0, 8.0, 12.0, 0.0, 1.0, 2.0, 8.0, 13.0, 0.0, 1.0, 2.0, 8.0, 14.0, 0.0, 1.0, 2.0, 9.0, 10.0, 0.0, 1.0, 2.0, 9.0, 11.0, 0.0, 1.0, 2.0, 9.0, 12.0, 0.0, 1.0, 2.0, 9.0, 13.0, 0.0, 1.0, 2.0, 9.0, 14.0, 0.0, 1.0, 2.0, 10.0, 11.0, 0.0, 1.0, 2.0, 10.0, 12.0, 0.0, 1.0, 2.0, 10.0, 13.0, 0.0, 1.0, 2.0, 10.0, 14.0, 0.0, 1.0, 2.0, 11.0, 12.0, 0.0, 1.0, 2.0, 11.0, 13.0, 0.0, 1.0, 2.0, 11.0, 14.0, 0.0, 1.0, 2.0, 12.0, 13.0, 0.0, 1.0, 2.0, 12.0, 14.0, 0.0, 1.0, 2.0, 13.0, 14.0, 0.0, 1.0, 3.0, 4.0, 5.0, 0.0, 1.0, 3.0, 4.0, 6.0, 0.0, 1.0, 3.0, 4.0, 7.0, 0.0, 1.0, 3.0, 4.0, 8.0, 0.0, 1.0, 3.0, 4.0, 9.0, 0.0, 1.0, 3.0, 4.0, 10.0, 0.0, 1.0, 3.0, 4.0, 11.0, 0.0, 1.0, 3.0, 4.0, 12.0, 0.0, 1.0, 3.0, 4.0, 13.0, 0.0, 1.0, 3.0, 4.0, 14.0, 0.0, 1.0, 3.0, 5.0, 6.0, 0.0, 1.0, 3.0, 5.0, 7.0, 0.0, 1.0, 3.0, 5.0, 8.0, 0.0, 1.0, 3.0, 5.0, 9.0, 0.0, 1.0, 3.0, 5.0, 10.0, 0.0, 1.0, 3.0, 5.0, 11.0, 0.0, 1.0, 3.0, 5.0, 12.0, 0.0, 1.0, 3.0, 5.0, 13.0, 0.0, 1.0, 3.0, 5.0, 14.0, 0.0, 1.0, 3.0, 6.0, 7.0, 0.0, 1.0, 3.0, 6.0, 8.0, 0.0, 1.0, 3.0, 6.0, 9.0, 0.0, 1.0, 3.0, 6.0, 10.0, 0.0, 1.0, 3.0, 6.0, 11.0, 0.0, 1.0, 3.0, 6.0, 12.0, 0.0, 1.0, 3.0, 6.0, 13.0, 0.0, 1.0, 3.0, 6.0, 14.0, 0.0, 1.0, 3.0, 7.0, 8.0, 0.0, 1.0, 3.0, 7.0, 9.0, 0.0, 1.0, 3.0, 7.0, 10.0, 0.0, 1.0, 3.0, 7.0, 11.0, 0.0, 1.0, 3.0, 7.0, 12.0, 0.0, 1.0, 3.0, 7.0, 13.0, 0.0, 1.0, 3.0, 7.0, 14.0, 0.0, 1.0, 3.0, 8.0, 9.0, 0.0, 1.0, 3.0, 8.0, 10.0, 0.0, 1.0, 3.0, 8.0, 11.0, 0.0, 1.0, 3.0, 8.0, 12.0, 0.0, 1.0, 3.0, 8.0, 13.0, 0.0, 1.0, 3.0, 8.0, 14.0, 0.0, 1.0, 3.0, 9.0, 10.0, 0.0, 1.0, 3.0, 9.0, 11.0, 0.0, 1.0, 3.0, 9.0, 12.0, 0.0, 1.0, 3.0, 9.0, 13.0, 0.0, 1.0, 3.0, 9.0, 14.0, 0.0, 1.0, 3.0, 10.0, 11.0, 0.0, 1.0, 3.0, 10.0, 12.0, 0.0, 1.0, 3.0, 10.0, 13.0, 0.0, 1.0, 3.0, 10.0, 14.0, 0.0, 1.0, 3.0, 11.0, 12.0, 0.0, 1.0, 3.0, 11.0, 13.0, 0.0, 1.0, 3.0, 11.0, 14.0, 0.0, 1.0, 3.0, 12.0, 13.0, 0.0, 1.0, 3.0, 12.0, 14.0, 0.0, 1.0, 3.0, 13.0, 14.0, 0.0, 1.0, 4.0, 5.0, 6.0, 0.0, 1.0, 4.0, 5.0, 7.0, 0.0, 1.0, 4.0, 5.0, 8.0, 0.0, 1.0, 4.0, 5.0, 9.0, 0.0, 1.0, 4.0, 5.0, 10.0, 0.0, 1.0, 4.0, 5.0, 11.0, 0.0, 1.0, 4.0, 5.0, 12.0, 0.0, 1.0, 4.0, 5.0, 13.0, 0.0, 1.0, 4.0, 5.0, 14.0, 0.0, 1.0, 4.0, 6.0, 7.0, 0.0, 1.0, 4.0, 6.0, 8.0, 0.0, 1.0, 4.0, 6.0, 9.0, 0.0, 1.0, 4.0, 6.0, 10.0, 0.0, 1.0, 4.0, 6.0, 11.0, 0.0, 1.0, 4.0, 6.0, 12.0, 0.0, 1.0, 4.0, 6.0, 13.0, 0.0, 1.0, 4.0, 6.0, 14.0, 0.0, 1.0, 4.0, 7.0, 8.0, 0.0, 1.0, 4.0, 7.0, 9.0, 0.0, 1.0, 4.0, 7.0, 10.0, 0.0, 1.0, 4.0, 7.0, 11.0, 0.0, 1.0, 4.0, 7.0, 12.0, 0.0, 1.0, 4.0, 7.0, 13.0, 0.0, 1.0, 4.0, 7.0, 14.0, 0.0, 1.0, 4.0, 8.0, 9.0, 0.0, 1.0, 4.0, 8.0, 10.0, 0.0, 1.0, 4.0, 8.0, 11.0, 0.0, 1.0, 4.0, 8.0, 12.0, 0.0, 1.0, 4.0, 8.0, 13.0, 0.0, 1.0, 4.0, 8.0, 14.0, 0.0, 1.0, 4.0, 9.0, 10.0, 0.0, 1.0, 4.0, 9.0, 11.0, 0.0, 1.0, 4.0, 9.0, 12.0, 0.0, 1.0, 4.0, 9.0, 13.0, 0.0, 1.0, 4.0, 9.0, 14.0, 0.0, 1.0, 4.0, 10.0, 11.0, 0.0, 1.0, 4.0, 10.0, 12.0, 0.0, 1.0, 4.0, 10.0, 13.0, 0.0, 1.0, 4.0, 10.0, 14.0, 0.0, 1.0, 4.0, 11.0, 12.0, 0.0, 1.0, 4.0, 11.0, 13.0, 0.0, 1.0, 4.0, 11.0, 14.0, 0.0, 1.0, 4.0, 12.0, 13.0, 0.0, 1.0, 4.0, 12.0, 14.0, 0.0, 1.0, 4.0, 13.0, 14.0, 0.0, 1.0, 5.0, 6.0, 7.0, 0.0, 1.0, 5.0, 6.0, 8.0, 0.0, 1.0, 5.0, 6.0, 9.0, 0.0, 1.0, 5.0, 6.0, 10.0, 0.0, 1.0, 5.0, 6.0, 11.0, 0.0, 1.0, 5.0, 6.0, 12.0, 0.0, 1.0, 5.0, 6.0, 13.0, 0.0, 1.0, 5.0, 6.0, 14.0, 0.0, 1.0, 5.0, 7.0, 8.0, 0.0, 1.0, 5.0, 7.0, 9.0, 0.0, 1.0, 5.0, 7.0, 10.0, 0.0, 1.0, 5.0, 7.0, 11.0, 0.0, 1.0, 5.0, 7.0, 12.0, 0.0, 1.0, 5.0, 7.0, 13.0, 0.0, 1.0, 5.0, 7.0, 14.0, 0.0, 1.0, 5.0, 8.0, 9.0, 0.0, 1.0, 5.0, 8.0, 10.0, 0.0, 1.0, 5.0, 8.0, 11.0, 0.0, 1.0, 5.0, 8.0, 12.0, 0.0, 1.0, 5.0, 8.0, 13.0, 0.0, 1.0, 5.0, 8.0, 14.0, 0.0, 1.0, 5.0, 9.0, 10.0, 0.0, 1.0, 5.0, 9.0, 11.0, 0.0, 1.0, 5.0, 9.0, 12.0, 0.0, 1.0, 5.0, 9.0, 13.0, 0.0, 1.0, 5.0, 9.0, 14.0, 0.0, 1.0, 5.0, 10.0, 11.0, 0.0, 1.0, 5.0, 10.0, 12.0, 0.0, 1.0, 5.0, 10.0, 13.0, 0.0, 1.0, 5.0, 10.0, 14.0, 0.0, 1.0, 5.0, 11.0, 12.0, 0.0, 1.0, 5.0, 11.0, 13.0, 0.0, 1.0, 5.0, 11.0, 14.0, 0.0, 1.0, 5.0, 12.0, 13.0, 0.0, 1.0, 5.0, 12.0, 14.0, 0.0, 1.0, 5.0, 13.0, 14.0, 0.0, 1.0, 6.0, 7.0, 8.0, 0.0, 1.0, 6.0, 7.0, 9.0, 0.0, 1.0, 6.0, 7.0, 10.0, 0.0, 1.0, 6.0, 7.0, 11.0, 0.0, 1.0, 6.0, 7.0, 12.0, 0.0, 1.0, 6.0, 7.0, 13.0, 0.0, 1.0, 6.0, 7.0, 14.0, 0.0, 1.0, 6.0, 8.0, 9.0, 0.0, 1.0, 6.0, 8.0, 10.0, 0.0, 1.0, 6.0, 8.0, 11.0, 0.0, 1.0, 6.0, 8.0, 12.0, 0.0, 1.0, 6.0, 8.0, 13.0, 0.0, 1.0, 6.0, 8.0, 14.0, 0.0, 1.0, 6.0, 9.0, 10.0, 0.0, 1.0, 6.0, 9.0, 11.0, 0.0, 1.0, 6.0, 9.0, 12.0, 0.0, 1.0, 6.0, 9.0, 13.0, 0.0, 1.0, 6.0, 9.0, 14.0, 0.0, 1.0, 6.0, 10.0, 11.0, 0.0, 1.0, 6.0, 10.0, 12.0, 0.0, 1.0, 6.0, 10.0, 13.0, 0.0, 1.0, 6.0, 10.0, 14.0, 0.0, 1.0, 6.0, 11.0, 12.0, 0.0, 1.0, 6.0, 11.0, 13.0, 0.0, 1.0, 6.0, 11.0, 14.0, 0.0, 1.0, 6.0, 12.0, 13.0, 0.0, 1.0, 6.0, 12.0, 14.0, 0.0, 1.0, 6.0, 13.0, 14.0, 0.0, 1.0, 7.0, 8.0, 9.0, 0.0, 1.0, 7.0, 8.0, 10.0, 0.0, 1.0, 7.0, 8.0, 11.0, 0.0, 1.0, 7.0, 8.0, 12.0, 0.0, 1.0, 7.0, 8.0, 13.0, 0.0, 1.0, 7.0, 8.0, 14.0, 0.0, 1.0, 7.0, 9.0, 10.0, 0.0, 1.0, 7.0, 9.0, 11.0, 0.0, 1.0, 7.0, 9.0, 12.0, 0.0, 1.0, 7.0, 9.0, 13.0, 0.0, 1.0, 7.0, 9.0, 14.0, 0.0, 1.0, 7.0, 10.0, 11.0, 0.0, 1.0, 7.0, 10.0, 12.0, 0.0, 1.0, 7.0, 10.0, 13.0, 0.0, 1.0, 7.0, 10.0, 14.0, 0.0, 1.0, 7.0, 11.0, 12.0, 0.0, 1.0, 7.0, 11.0, 13.0, 0.0, 1.0, 7.0, 11.0, 14.0, 0.0, 1.0, 7.0, 12.0, 13.0, 0.0, 1.0, 7.0, 12.0, 14.0, 0.0, 1.0, 7.0, 13.0, 14.0, 0.0, 1.0, 8.0, 9.0, 10.0, 0.0, 1.0, 8.0, 9.0, 11.0, 0.0, 1.0, 8.0, 9.0, 12.0, 0.0, 1.0, 8.0, 9.0, 13.0, 0.0, 1.0, 8.0, 9.0, 14.0, 0.0, 1.0, 8.0, 10.0, 11.0, 0.0, 1.0, 8.0, 10.0, 12.0, 0.0, 1.0, 8.0, 10.0, 13.0, 0.0, 1.0, 8.0, 10.0, 14.0, 0.0, 1.0, 8.0, 11.0, 12.0, 0.0, 1.0, 8.0, 11.0, 13.0, 0.0, 1.0, 8.0, 11.0, 14.0, 0.0, 1.0, 8.0, 12.0, 13.0, 0.0, 1.0, 8.0, 12.0, 14.0, 0.0, 1.0, 8.0, 13.0, 14.0, 0.0, 1.0, 9.0, 10.0, 11.0, 0.0, 1.0, 9.0, 10.0, 12.0, 0.0, 1.0, 9.0, 10.0, 13.0, 0.0, 1.0, 9.0, 10.0, 14.0, 0.0, 1.0, 9.0, 11.0, 12.0, 0.0, 1.0, 9.0, 11.0, 13.0, 0.0, 1.0, 9.0, 11.0, 14.0, 0.0, 1.0, 9.0, 12.0, 13.0, 0.0, 1.0, 9.0, 12.0, 14.0, 0.0, 1.0, 9.0, 13.0, 14.0, 0.0, 1.0, 10.0, 11.0, 12.0, 0.0, 1.0, 10.0, 11.0, 13.0, 0.0, 1.0, 10.0, 11.0, 14.0, 0.0, 1.0, 10.0, 12.0, 13.0, 0.0, 1.0, 10.0, 12.0, 14.0, 0.0, 1.0, 10.0, 13.0, 14.0, 0.0, 1.0, 11.0, 12.0, 13.0, 0.0, 1.0, 11.0, 12.0, 14.0, 0.0, 1.0, 11.0, 13.0, 14.0, 0.0, 1.0, 12.0, 13.0, 14.0, 0.0, 2.0, 3.0, 4.0, 5.0, 0.0, 2.0, 3.0, 4.0, 6.0, 0.0, 2.0, 3.0, 4.0, 7.0, 0.0, 2.0, 3.0, 4.0, 8.0, 0.0, 2.0, 3.0, 4.0, 9.0, 0.0, 2.0, 3.0, 4.0, 10.0, 0.0, 2.0, 3.0, 4.0, 11.0, 0.0, 2.0, 3.0, 4.0, 12.0, 0.0, 2.0, 3.0, 4.0, 13.0, 0.0, 2.0, 3.0, 4.0, 14.0, 0.0, 2.0, 3.0, 5.0, 6.0, 0.0, 2.0, 3.0, 5.0, 7.0, 0.0, 2.0, 3.0, 5.0, 8.0, 0.0, 2.0, 3.0, 5.0, 9.0, 0.0, 2.0, 3.0, 5.0, 10.0, 0.0, 2.0, 3.0, 5.0, 11.0, 0.0, 2.0, 3.0, 5.0, 12.0, 0.0, 2.0, 3.0, 5.0, 13.0, 0.0, 2.0, 3.0, 5.0, 14.0, 0.0, 2.0, 3.0, 6.0, 7.0, 0.0, 2.0, 3.0, 6.0, 8.0, 0.0, 2.0, 3.0, 6.0, 9.0, 0.0, 2.0, 3.0, 6.0, 10.0, 0.0, 2.0, 3.0, 6.0, 11.0, 0.0, 2.0, 3.0, 6.0, 12.0, 0.0, 2.0, 3.0, 6.0, 13.0, 0.0, 2.0, 3.0, 6.0, 14.0, 0.0, 2.0, 3.0, 7.0, 8.0, 0.0, 2.0, 3.0, 7.0, 9.0, 0.0, 2.0, 3.0, 7.0, 10.0, 0.0, 2.0, 3.0, 7.0, 11.0, 0.0, 2.0, 3.0, 7.0, 12.0, 0.0, 2.0, 3.0, 7.0, 13.0, 0.0, 2.0, 3.0, 7.0, 14.0, 0.0, 2.0, 3.0, 8.0, 9.0, 0.0, 2.0, 3.0, 8.0, 10.0, 0.0, 2.0, 3.0, 8.0, 11.0, 0.0, 2.0, 3.0, 8.0, 12.0, 0.0, 2.0, 3.0, 8.0, 13.0, 0.0, 2.0, 3.0, 8.0, 14.0, 0.0, 2.0, 3.0, 9.0, 10.0, 0.0, 2.0, 3.0, 9.0, 11.0, 0.0, 2.0, 3.0, 9.0, 12.0, 0.0, 2.0, 3.0, 9.0, 13.0, 0.0, 2.0, 3.0, 9.0, 14.0, 0.0, 2.0, 3.0, 10.0, 11.0, 0.0, 2.0, 3.0, 10.0, 12.0, 0.0, 2.0, 3.0, 10.0, 13.0, 0.0, 2.0, 3.0, 10.0, 14.0, 0.0, 2.0, 3.0, 11.0, 12.0, 0.0, 2.0, 3.0, 11.0, 13.0, 0.0, 2.0, 3.0, 11.0, 14.0, 0.0, 2.0, 3.0, 12.0, 13.0, 0.0, 2.0, 3.0, 12.0, 14.0, 0.0, 2.0, 3.0, 13.0, 14.0, 0.0, 2.0, 4.0, 5.0, 6.0, 0.0, 2.0, 4.0, 5.0, 7.0, 0.0, 2.0, 4.0, 5.0, 8.0, 0.0, 2.0, 4.0, 5.0, 9.0, 0.0, 2.0, 4.0, 5.0, 10.0, 0.0, 2.0, 4.0, 5.0, 11.0, 0.0, 2.0, 4.0, 5.0, 12.0, 0.0, 2.0, 4.0, 5.0, 13.0, 0.0, 2.0, 4.0, 5.0, 14.0, 0.0, 2.0, 4.0, 6.0, 7.0, 0.0, 2.0, 4.0, 6.0, 8.0, 0.0, 2.0, 4.0, 6.0, 9.0, 0.0, 2.0, 4.0, 6.0, 10.0, 0.0, 2.0, 4.0, 6.0, 11.0, 0.0, 2.0, 4.0, 6.0, 12.0, 0.0, 2.0, 4.0, 6.0, 13.0, 0.0, 2.0, 4.0, 6.0, 14.0, 0.0, 2.0, 4.0, 7.0, 8.0, 0.0, 2.0, 4.0, 7.0, 9.0, 0.0, 2.0, 4.0, 7.0, 10.0, 0.0, 2.0, 4.0, 7.0, 11.0, 0.0, 2.0, 4.0, 7.0, 12.0, 0.0, 2.0, 4.0, 7.0, 13.0, 0.0, 2.0, 4.0, 7.0, 14.0, 0.0, 2.0, 4.0, 8.0, 9.0, 0.0, 2.0, 4.0, 8.0, 10.0, 0.0, 2.0, 4.0, 8.0, 11.0, 0.0, 2.0, 4.0, 8.0, 12.0, 0.0, 2.0, 4.0, 8.0, 13.0, 0.0, 2.0, 4.0, 8.0, 14.0, 0.0, 2.0, 4.0, 9.0, 10.0, 0.0, 2.0, 4.0, 9.0, 11.0, 0.0, 2.0, 4.0, 9.0, 12.0, 0.0, 2.0, 4.0, 9.0, 13.0, 0.0, 2.0, 4.0, 9.0, 14.0, 0.0, 2.0, 4.0, 10.0, 11.0, 0.0, 2.0, 4.0, 10.0, 12.0, 0.0, 2.0, 4.0, 10.0, 13.0, 0.0, 2.0, 4.0, 10.0, 14.0, 0.0, 2.0, 4.0, 11.0, 12.0, 0.0, 2.0, 4.0, 11.0, 13.0, 0.0, 2.0, 4.0, 11.0, 14.0, 0.0, 2.0, 4.0, 12.0, 13.0, 0.0, 2.0, 4.0, 12.0, 14.0, 0.0, 2.0, 4.0, 13.0, 14.0, 0.0, 2.0, 5.0, 6.0, 7.0, 0.0, 2.0, 5.0, 6.0, 8.0, 0.0, 2.0, 5.0, 6.0, 9.0, 0.0, 2.0, 5.0, 6.0, 10.0, 0.0, 2.0, 5.0, 6.0, 11.0, 0.0, 2.0, 5.0, 6.0, 12.0, 0.0, 2.0, 5.0, 6.0, 13.0, 0.0, 2.0, 5.0, 6.0, 14.0, 0.0, 2.0, 5.0, 7.0, 8.0, 0.0, 2.0, 5.0, 7.0, 9.0, 0.0, 2.0, 5.0, 7.0, 10.0, 0.0, 2.0, 5.0, 7.0, 11.0, 0.0, 2.0, 5.0, 7.0, 12.0, 0.0, 2.0, 5.0, 7.0, 13.0, 0.0, 2.0, 5.0, 7.0, 14.0, 0.0, 2.0, 5.0, 8.0, 9.0, 0.0, 2.0, 5.0, 8.0, 10.0, 0.0, 2.0, 5.0, 8.0, 11.0, 0.0, 2.0, 5.0, 8.0, 12.0, 0.0, 2.0, 5.0, 8.0, 13.0, 0.0, 2.0, 5.0, 8.0, 14.0, 0.0, 2.0, 5.0, 9.0, 10.0, 0.0, 2.0, 5.0, 9.0, 11.0, 0.0, 2.0, 5.0, 9.0, 12.0, 0.0, 2.0, 5.0, 9.0, 13.0, 0.0, 2.0, 5.0, 9.0, 14.0, 0.0, 2.0, 5.0, 10.0, 11.0, 0.0, 2.0, 5.0, 10.0, 12.0, 0.0, 2.0, 5.0, 10.0, 13.0, 0.0, 2.0, 5.0, 10.0, 14.0, 0.0, 2.0, 5.0, 11.0, 12.0, 0.0, 2.0, 5.0, 11.0, 13.0, 0.0, 2.0, 5.0, 11.0, 14.0, 0.0, 2.0, 5.0, 12.0, 13.0, 0.0, 2.0, 5.0, 12.0, 14.0, 0.0, 2.0, 5.0, 13.0, 14.0, 0.0, 2.0, 6.0, 7.0, 8.0, 0.0, 2.0, 6.0, 7.0, 9.0, 0.0, 2.0, 6.0, 7.0, 10.0, 0.0, 2.0, 6.0, 7.0, 11.0, 0.0, 2.0, 6.0, 7.0, 12.0, 0.0, 2.0, 6.0, 7.0, 13.0, 0.0, 2.0, 6.0, 7.0, 14.0, 0.0, 2.0, 6.0, 8.0, 9.0, 0.0, 2.0, 6.0, 8.0, 10.0, 0.0, 2.0, 6.0, 8.0, 11.0, 0.0, 2.0, 6.0, 8.0, 12.0, 0.0, 2.0, 6.0, 8.0, 13.0, 0.0, 2.0, 6.0, 8.0, 14.0, 0.0, 2.0, 6.0, 9.0, 10.0, 0.0, 2.0, 6.0, 9.0, 11.0, 0.0, 2.0, 6.0, 9.0, 12.0, 0.0, 2.0, 6.0, 9.0, 13.0, 0.0, 2.0, 6.0, 9.0, 14.0, 0.0, 2.0, 6.0, 10.0, 11.0, 0.0, 2.0, 6.0, 10.0, 12.0, 0.0, 2.0, 6.0, 10.0, 13.0, 0.0, 2.0, 6.0, 10.0, 14.0, 0.0, 2.0, 6.0, 11.0, 12.0, 0.0, 2.0, 6.0, 11.0, 13.0, 0.0, 2.0, 6.0, 11.0, 14.0, 0.0, 2.0, 6.0, 12.0, 13.0, 0.0, 2.0, 6.0, 12.0, 14.0, 0.0, 2.0, 6.0, 13.0, 14.0, 0.0, 2.0, 7.0, 8.0, 9.0, 0.0, 2.0, 7.0, 8.0, 10.0, 0.0, 2.0, 7.0, 8.0, 11.0, 0.0, 2.0, 7.0, 8.0, 12.0, 0.0, 2.0, 7.0, 8.0, 13.0, 0.0, 2.0, 7.0, 8.0, 14.0, 0.0, 2.0, 7.0, 9.0, 10.0, 0.0, 2.0, 7.0, 9.0, 11.0, 0.0, 2.0, 7.0, 9.0, 12.0, 0.0, 2.0, 7.0, 9.0, 13.0, 0.0, 2.0, 7.0, 9.0, 14.0, 0.0, 2.0, 7.0, 10.0, 11.0, 0.0, 2.0, 7.0, 10.0, 12.0, 0.0, 2.0, 7.0, 10.0, 13.0, 0.0, 2.0, 7.0, 10.0, 14.0, 0.0, 2.0, 7.0, 11.0, 12.0, 0.0, 2.0, 7.0, 11.0, 13.0, 0.0, 2.0, 7.0, 11.0, 14.0, 0.0, 2.0, 7.0, 12.0, 13.0, 0.0, 2.0, 7.0, 12.0, 14.0, 0.0, 2.0, 7.0, 13.0, 14.0, 0.0, 2.0, 8.0, 9.0, 10.0, 0.0, 2.0, 8.0, 9.0, 11.0, 0.0, 2.0, 8.0, 9.0, 12.0, 0.0, 2.0, 8.0, 9.0, 13.0, 0.0, 2.0, 8.0, 9.0, 14.0, 0.0, 2.0, 8.0, 10.0, 11.0, 0.0, 2.0, 8.0, 10.0, 12.0, 0.0, 2.0, 8.0, 10.0, 13.0, 0.0, 2.0, 8.0, 10.0, 14.0, 0.0, 2.0, 8.0, 11.0, 12.0, 0.0, 2.0, 8.0, 11.0, 13.0, 0.0, 2.0, 8.0, 11.0, 14.0, 0.0, 2.0, 8.0, 12.0, 13.0, 0.0, 2.0, 8.0, 12.0, 14.0, 0.0, 2.0, 8.0, 13.0, 14.0, 0.0, 2.0, 9.0, 10.0, 11.0, 0.0, 2.0, 9.0, 10.0, 12.0, 0.0, 2.0, 9.0, 10.0, 13.0, 0.0, 2.0, 9.0, 10.0, 14.0, 0.0, 2.0, 9.0, 11.0, 12.0, 0.0, 2.0, 9.0, 11.0, 13.0, 0.0, 2.0, 9.0, 11.0, 14.0, 0.0, 2.0, 9.0, 12.0, 13.0, 0.0, 2.0, 9.0, 12.0, 14.0, 0.0, 2.0, 9.0, 13.0, 14.0, 0.0, 2.0, 10.0, 11.0, 12.0, 0.0, 2.0, 10.0, 11.0, 13.0, 0.0, 2.0, 10.0, 11.0, 14.0, 0.0, 2.0, 10.0, 12.0, 13.0, 0.0, 2.0, 10.0, 12.0, 14.0, 0.0, 2.0, 10.0, 13.0, 14.0, 0.0, 2.0, 11.0, 12.0, 13.0, 0.0, 2.0, 11.0, 12.0, 14.0, 0.0, 2.0, 11.0, 13.0, 14.0, 0.0, 2.0, 12.0, 13.0, 14.0, 0.0, 3.0, 4.0, 5.0, 6.0, 0.0, 3.0, 4.0, 5.0, 7.0, 0.0, 3.0, 4.0, 5.0, 8.0, 0.0, 3.0, 4.0, 5.0, 9.0, 0.0, 3.0, 4.0, 5.0, 10.0, 0.0, 3.0, 4.0, 5.0, 11.0, 0.0, 3.0, 4.0, 5.0, 12.0, 0.0, 3.0, 4.0, 5.0, 13.0, 0.0, 3.0, 4.0, 5.0, 14.0, 0.0, 3.0, 4.0, 6.0, 7.0, 0.0, 3.0, 4.0, 6.0, 8.0, 0.0, 3.0, 4.0, 6.0, 9.0, 0.0, 3.0, 4.0, 6.0, 10.0, 0.0, 3.0, 4.0, 6.0, 11.0, 0.0, 3.0, 4.0, 6.0, 12.0, 0.0, 3.0, 4.0, 6.0, 13.0, 0.0, 3.0, 4.0, 6.0, 14.0, 0.0, 3.0, 4.0, 7.0, 8.0, 0.0, 3.0, 4.0, 7.0, 9.0, 0.0, 3.0, 4.0, 7.0, 10.0, 0.0, 3.0, 4.0, 7.0, 11.0, 0.0, 3.0, 4.0, 7.0, 12.0, 0.0, 3.0, 4.0, 7.0, 13.0, 0.0, 3.0, 4.0, 7.0, 14.0, 0.0, 3.0, 4.0, 8.0, 9.0, 0.0, 3.0, 4.0, 8.0, 10.0, 0.0, 3.0, 4.0, 8.0, 11.0, 0.0, 3.0, 4.0, 8.0, 12.0, 0.0, 3.0, 4.0, 8.0, 13.0, 0.0, 3.0, 4.0, 8.0, 14.0, 0.0, 3.0, 4.0, 9.0, 10.0, 0.0, 3.0, 4.0, 9.0, 11.0, 0.0, 3.0, 4.0, 9.0, 12.0, 0.0, 3.0, 4.0, 9.0, 13.0, 0.0, 3.0, 4.0, 9.0, 14.0, 0.0, 3.0, 4.0, 10.0, 11.0, 0.0, 3.0, 4.0, 10.0, 12.0, 0.0, 3.0, 4.0, 10.0, 13.0, 0.0, 3.0, 4.0, 10.0, 14.0, 0.0, 3.0, 4.0, 11.0, 12.0, 0.0, 3.0, 4.0, 11.0, 13.0, 0.0, 3.0, 4.0, 11.0, 14.0, 0.0, 3.0, 4.0, 12.0, 13.0, 0.0, 3.0, 4.0, 12.0, 14.0, 0.0, 3.0, 4.0, 13.0, 14.0, 0.0, 3.0, 5.0, 6.0, 7.0, 0.0, 3.0, 5.0, 6.0, 8.0, 0.0, 3.0, 5.0, 6.0, 9.0, 0.0, 3.0, 5.0, 6.0, 10.0, 0.0, 3.0, 5.0, 6.0, 11.0, 0.0, 3.0, 5.0, 6.0, 12.0, 0.0, 3.0, 5.0, 6.0, 13.0, 0.0, 3.0, 5.0, 6.0, 14.0, 0.0, 3.0, 5.0, 7.0, 8.0, 0.0, 3.0, 5.0, 7.0, 9.0, 0.0, 3.0, 5.0, 7.0, 10.0, 0.0, 3.0, 5.0, 7.0, 11.0, 0.0, 3.0, 5.0, 7.0, 12.0, 0.0, 3.0, 5.0, 7.0, 13.0, 0.0, 3.0, 5.0, 7.0, 14.0, 0.0, 3.0, 5.0, 8.0, 9.0, 0.0, 3.0, 5.0, 8.0, 10.0, 0.0, 3.0, 5.0, 8.0, 11.0, 0.0, 3.0, 5.0, 8.0, 12.0, 0.0, 3.0, 5.0, 8.0, 13.0, 0.0, 3.0, 5.0, 8.0, 14.0, 0.0, 3.0, 5.0, 9.0, 10.0, 0.0, 3.0, 5.0, 9.0, 11.0, 0.0, 3.0, 5.0, 9.0, 12.0, 0.0, 3.0, 5.0, 9.0, 13.0, 0.0, 3.0, 5.0, 9.0, 14.0, 0.0, 3.0, 5.0, 10.0, 11.0, 0.0, 3.0, 5.0, 10.0, 12.0, 0.0, 3.0, 5.0, 10.0, 13.0, 0.0, 3.0, 5.0, 10.0, 14.0, 0.0, 3.0, 5.0, 11.0, 12.0, 0.0, 3.0, 5.0, 11.0, 13.0, 0.0, 3.0, 5.0, 11.0, 14.0, 0.0, 3.0, 5.0, 12.0, 13.0, 0.0, 3.0, 5.0, 12.0, 14.0, 0.0, 3.0, 5.0, 13.0, 14.0, 0.0, 3.0, 6.0, 7.0, 8.0, 0.0, 3.0, 6.0, 7.0, 9.0, 0.0, 3.0, 6.0, 7.0, 10.0, 0.0, 3.0, 6.0, 7.0, 11.0, 0.0, 3.0, 6.0, 7.0, 12.0, 0.0, 3.0, 6.0, 7.0, 13.0, 0.0, 3.0, 6.0, 7.0, 14.0, 0.0, 3.0, 6.0, 8.0, 9.0, 0.0, 3.0, 6.0, 8.0, 10.0, 0.0, 3.0, 6.0, 8.0, 11.0, 0.0, 3.0, 6.0, 8.0, 12.0, 0.0, 3.0, 6.0, 8.0, 13.0, 0.0, 3.0, 6.0, 8.0, 14.0, 0.0, 3.0, 6.0, 9.0, 10.0, 0.0, 3.0, 6.0, 9.0, 11.0, 0.0, 3.0, 6.0, 9.0, 12.0, 0.0, 3.0, 6.0, 9.0, 13.0, 0.0, 3.0, 6.0, 9.0, 14.0, 0.0, 3.0, 6.0, 10.0, 11.0, 0.0, 3.0, 6.0, 10.0, 12.0, 0.0, 3.0, 6.0, 10.0, 13.0, 0.0, 3.0, 6.0, 10.0, 14.0, 0.0, 3.0, 6.0, 11.0, 12.0, 0.0, 3.0, 6.0, 11.0, 13.0, 0.0, 3.0, 6.0, 11.0, 14.0, 0.0, 3.0, 6.0, 12.0, 13.0, 0.0, 3.0, 6.0, 12.0, 14.0, 0.0, 3.0, 6.0, 13.0, 14.0, 0.0, 3.0, 7.0, 8.0, 9.0, 0.0, 3.0, 7.0, 8.0, 10.0, 0.0, 3.0, 7.0, 8.0, 11.0, 0.0, 3.0, 7.0, 8.0, 12.0, 0.0, 3.0, 7.0, 8.0, 13.0, 0.0, 3.0, 7.0, 8.0, 14.0, 0.0, 3.0, 7.0, 9.0, 10.0, 0.0, 3.0, 7.0, 9.0, 11.0, 0.0, 3.0, 7.0, 9.0, 12.0, 0.0, 3.0, 7.0, 9.0, 13.0, 0.0, 3.0, 7.0, 9.0, 14.0, 0.0, 3.0, 7.0, 10.0, 11.0, 0.0, 3.0, 7.0, 10.0, 12.0, 0.0, 3.0, 7.0, 10.0, 13.0, 0.0, 3.0, 7.0, 10.0, 14.0, 0.0, 3.0, 7.0, 11.0, 12.0, 0.0, 3.0, 7.0, 11.0, 13.0, 0.0, 3.0, 7.0, 11.0, 14.0, 0.0, 3.0, 7.0, 12.0, 13.0, 0.0, 3.0, 7.0, 12.0, 14.0, 0.0, 3.0, 7.0, 13.0, 14.0, 0.0, 3.0, 8.0, 9.0, 10.0, 0.0, 3.0, 8.0, 9.0, 11.0, 0.0, 3.0, 8.0, 9.0, 12.0, 0.0, 3.0, 8.0, 9.0, 13.0, 0.0, 3.0, 8.0, 9.0, 14.0, 0.0, 3.0, 8.0, 10.0, 11.0, 0.0, 3.0, 8.0, 10.0, 12.0, 0.0, 3.0, 8.0, 10.0, 13.0, 0.0, 3.0, 8.0, 10.0, 14.0, 0.0, 3.0, 8.0, 11.0, 12.0, 0.0, 3.0, 8.0, 11.0, 13.0, 0.0, 3.0, 8.0, 11.0, 14.0, 0.0, 3.0, 8.0, 12.0, 13.0, 0.0, 3.0, 8.0, 12.0, 14.0, 0.0, 3.0, 8.0, 13.0, 14.0, 0.0, 3.0, 9.0, 10.0, 11.0, 0.0, 3.0, 9.0, 10.0, 12.0, 0.0, 3.0, 9.0, 10.0, 13.0, 0.0, 3.0, 9.0, 10.0, 14.0, 0.0, 3.0, 9.0, 11.0, 12.0, 0.0, 3.0, 9.0, 11.0, 13.0, 0.0, 3.0, 9.0, 11.0, 14.0, 0.0, 3.0, 9.0, 12.0, 13.0, 0.0, 3.0, 9.0, 12.0, 14.0, 0.0, 3.0, 9.0, 13.0, 14.0, 0.0, 3.0, 10.0, 11.0, 12.0, 0.0, 3.0, 10.0, 11.0, 13.0, 0.0, 3.0, 10.0, 11.0, 14.0, 0.0, 3.0, 10.0, 12.0, 13.0, 0.0, 3.0, 10.0, 12.0, 14.0, 0.0, 3.0, 10.0, 13.0, 14.0, 0.0, 3.0, 11.0, 12.0, 13.0, 0.0, 3.0, 11.0, 12.0, 14.0, 0.0, 3.0, 11.0, 13.0, 14.0, 0.0, 3.0, 12.0, 13.0, 14.0, 0.0, 4.0, 5.0, 6.0, 7.0, 0.0, 4.0, 5.0, 6.0, 8.0, 0.0, 4.0, 5.0, 6.0, 9.0, 0.0, 4.0, 5.0, 6.0, 10.0, 0.0, 4.0, 5.0, 6.0, 11.0, 0.0, 4.0, 5.0, 6.0, 12.0, 0.0, 4.0, 5.0, 6.0, 13.0, 0.0, 4.0, 5.0, 6.0, 14.0, 0.0, 4.0, 5.0, 7.0, 8.0, 0.0, 4.0, 5.0, 7.0, 9.0, 0.0, 4.0, 5.0, 7.0, 10.0, 0.0, 4.0, 5.0, 7.0, 11.0, 0.0, 4.0, 5.0, 7.0, 12.0, 0.0, 4.0, 5.0, 7.0, 13.0, 0.0, 4.0, 5.0, 7.0, 14.0, 0.0, 4.0, 5.0, 8.0, 9.0, 0.0, 4.0, 5.0, 8.0, 10.0, 0.0, 4.0, 5.0, 8.0, 11.0, 0.0, 4.0, 5.0, 8.0, 12.0, 0.0, 4.0, 5.0, 8.0, 13.0, 0.0, 4.0, 5.0, 8.0, 14.0, 0.0, 4.0, 5.0, 9.0, 10.0, 0.0, 4.0, 5.0, 9.0, 11.0, 0.0, 4.0, 5.0, 9.0, 12.0, 0.0, 4.0, 5.0, 9.0, 13.0, 0.0, 4.0, 5.0, 9.0, 14.0, 0.0, 4.0, 5.0, 10.0, 11.0, 0.0, 4.0, 5.0, 10.0, 12.0, 0.0, 4.0, 5.0, 10.0, 13.0, 0.0, 4.0, 5.0, 10.0, 14.0, 0.0, 4.0, 5.0, 11.0, 12.0, 0.0, 4.0, 5.0, 11.0, 13.0, 0.0, 4.0, 5.0, 11.0, 14.0, 0.0, 4.0, 5.0, 12.0, 13.0, 0.0, 4.0, 5.0, 12.0, 14.0, 0.0, 4.0, 5.0, 13.0, 14.0, 0.0, 4.0, 6.0, 7.0, 8.0, 0.0, 4.0, 6.0, 7.0, 9.0, 0.0, 4.0, 6.0, 7.0, 10.0, 0.0, 4.0, 6.0, 7.0, 11.0, 0.0, 4.0, 6.0, 7.0, 12.0, 0.0, 4.0, 6.0, 7.0, 13.0, 0.0, 4.0, 6.0, 7.0, 14.0, 0.0, 4.0, 6.0, 8.0, 9.0, 0.0, 4.0, 6.0, 8.0, 10.0, 0.0, 4.0, 6.0, 8.0, 11.0, 0.0, 4.0, 6.0, 8.0, 12.0, 0.0, 4.0, 6.0, 8.0, 13.0, 0.0, 4.0, 6.0, 8.0, 14.0, 0.0, 4.0, 6.0, 9.0, 10.0, 0.0, 4.0, 6.0, 9.0, 11.0, 0.0, 4.0, 6.0, 9.0, 12.0, 0.0, 4.0, 6.0, 9.0, 13.0, 0.0, 4.0, 6.0, 9.0, 14.0, 0.0, 4.0, 6.0, 10.0, 11.0, 0.0, 4.0, 6.0, 10.0, 12.0, 0.0, 4.0, 6.0, 10.0, 13.0, 0.0, 4.0, 6.0, 10.0, 14.0, 0.0, 4.0, 6.0, 11.0, 12.0, 0.0, 4.0, 6.0, 11.0, 13.0, 0.0, 4.0, 6.0, 11.0, 14.0, 0.0, 4.0, 6.0, 12.0, 13.0, 0.0, 4.0, 6.0, 12.0, 14.0, 0.0, 4.0, 6.0, 13.0, 14.0, 0.0, 4.0, 7.0, 8.0, 9.0, 0.0, 4.0, 7.0, 8.0, 10.0, 0.0, 4.0, 7.0, 8.0, 11.0, 0.0, 4.0, 7.0, 8.0, 12.0, 0.0, 4.0, 7.0, 8.0, 13.0, 0.0, 4.0, 7.0, 8.0, 14.0, 0.0, 4.0, 7.0, 9.0, 10.0, 0.0, 4.0, 7.0, 9.0, 11.0, 0.0, 4.0, 7.0, 9.0, 12.0, 0.0, 4.0, 7.0, 9.0, 13.0, 0.0, 4.0, 7.0, 9.0, 14.0, 0.0, 4.0, 7.0, 10.0, 11.0, 0.0, 4.0, 7.0, 10.0, 12.0, 0.0, 4.0, 7.0, 10.0, 13.0, 0.0, 4.0, 7.0, 10.0, 14.0, 0.0, 4.0, 7.0, 11.0, 12.0, 0.0, 4.0, 7.0, 11.0, 13.0, 0.0, 4.0, 7.0, 11.0, 14.0, 0.0, 4.0, 7.0, 12.0, 13.0, 0.0, 4.0, 7.0, 12.0, 14.0, 0.0, 4.0, 7.0, 13.0, 14.0, 0.0, 4.0, 8.0, 9.0, 10.0, 0.0, 4.0, 8.0, 9.0, 11.0, 0.0, 4.0, 8.0, 9.0, 12.0, 0.0, 4.0, 8.0, 9.0, 13.0, 0.0, 4.0, 8.0, 9.0, 14.0, 0.0, 4.0, 8.0, 10.0, 11.0, 0.0, 4.0, 8.0, 10.0, 12.0, 0.0, 4.0, 8.0, 10.0, 13.0, 0.0, 4.0, 8.0, 10.0, 14.0, 0.0, 4.0, 8.0, 11.0, 12.0, 0.0, 4.0, 8.0, 11.0, 13.0, 0.0, 4.0, 8.0, 11.0, 14.0, 0.0, 4.0, 8.0, 12.0, 13.0, 0.0, 4.0, 8.0, 12.0, 14.0, 0.0, 4.0, 8.0, 13.0, 14.0, 0.0, 4.0, 9.0, 10.0, 11.0, 0.0, 4.0, 9.0, 10.0, 12.0, 0.0, 4.0, 9.0, 10.0, 13.0, 0.0, 4.0, 9.0, 10.0, 14.0, 0.0, 4.0, 9.0, 11.0, 12.0, 0.0, 4.0, 9.0, 11.0, 13.0, 0.0, 4.0, 9.0, 11.0, 14.0, 0.0, 4.0, 9.0, 12.0, 13.0, 0.0, 4.0, 9.0, 12.0, 14.0, 0.0, 4.0, 9.0, 13.0, 14.0, 0.0, 4.0, 10.0, 11.0, 12.0, 0.0, 4.0, 10.0, 11.0, 13.0, 0.0, 4.0, 10.0, 11.0, 14.0, 0.0, 4.0, 10.0, 12.0, 13.0, 0.0, 4.0, 10.0, 12.0, 14.0, 0.0, 4.0, 10.0, 13.0, 14.0, 0.0, 4.0, 11.0, 12.0, 13.0, 0.0, 4.0, 11.0, 12.0, 14.0, 0.0, 4.0, 11.0, 13.0, 14.0, 0.0, 4.0, 12.0, 13.0, 14.0, 0.0, 5.0, 6.0, 7.0, 8.0, 0.0, 5.0, 6.0, 7.0, 9.0, 0.0, 5.0, 6.0, 7.0, 10.0, 0.0, 5.0, 6.0, 7.0, 11.0, 0.0, 5.0, 6.0, 7.0, 12.0, 0.0, 5.0, 6.0, 7.0, 13.0, 0.0, 5.0, 6.0, 7.0, 14.0, 0.0, 5.0, 6.0, 8.0, 9.0, 0.0, 5.0, 6.0, 8.0, 10.0, 0.0, 5.0, 6.0, 8.0, 11.0, 0.0, 5.0, 6.0, 8.0, 12.0, 0.0, 5.0, 6.0, 8.0, 13.0, 0.0, 5.0, 6.0, 8.0, 14.0, 0.0, 5.0, 6.0, 9.0, 10.0, 0.0, 5.0, 6.0, 9.0, 11.0, 0.0, 5.0, 6.0, 9.0, 12.0, 0.0, 5.0, 6.0, 9.0, 13.0, 0.0, 5.0, 6.0, 9.0, 14.0, 0.0, 5.0, 6.0, 10.0, 11.0, 0.0, 5.0, 6.0, 10.0, 12.0, 0.0, 5.0, 6.0, 10.0, 13.0, 0.0, 5.0, 6.0, 10.0, 14.0, 0.0, 5.0, 6.0, 11.0, 12.0, 0.0, 5.0, 6.0, 11.0, 13.0, 0.0, 5.0, 6.0, 11.0, 14.0, 0.0, 5.0, 6.0, 12.0, 13.0, 0.0, 5.0, 6.0, 12.0, 14.0, 0.0, 5.0, 6.0, 13.0, 14.0, 0.0, 5.0, 7.0, 8.0, 9.0, 0.0, 5.0, 7.0, 8.0, 10.0, 0.0, 5.0, 7.0, 8.0, 11.0, 0.0, 5.0, 7.0, 8.0, 12.0, 0.0, 5.0, 7.0, 8.0, 13.0, 0.0, 5.0, 7.0, 8.0, 14.0, 0.0, 5.0, 7.0, 9.0, 10.0, 0.0, 5.0, 7.0, 9.0, 11.0, 0.0, 5.0, 7.0, 9.0, 12.0, 0.0, 5.0, 7.0, 9.0, 13.0, 0.0, 5.0, 7.0, 9.0, 14.0, 0.0, 5.0, 7.0, 10.0, 11.0, 0.0, 5.0, 7.0, 10.0, 12.0, 0.0, 5.0, 7.0, 10.0, 13.0, 0.0, 5.0, 7.0, 10.0, 14.0, 0.0, 5.0, 7.0, 11.0, 12.0, 0.0, 5.0, 7.0, 11.0, 13.0, 0.0, 5.0, 7.0, 11.0, 14.0, 0.0, 5.0, 7.0, 12.0, 13.0, 0.0, 5.0, 7.0, 12.0, 14.0, 0.0, 5.0, 7.0, 13.0, 14.0, 0.0, 5.0, 8.0, 9.0, 10.0, 0.0, 5.0, 8.0, 9.0, 11.0, 0.0, 5.0, 8.0, 9.0, 12.0, 0.0, 5.0, 8.0, 9.0, 13.0, 0.0, 5.0, 8.0, 9.0, 14.0, 0.0, 5.0, 8.0, 10.0, 11.0, 0.0, 5.0, 8.0, 10.0, 12.0, 0.0, 5.0, 8.0, 10.0, 13.0, 0.0, 5.0, 8.0, 10.0, 14.0, 0.0, 5.0, 8.0, 11.0, 12.0, 0.0, 5.0, 8.0, 11.0, 13.0, 0.0, 5.0, 8.0, 11.0, 14.0, 0.0, 5.0, 8.0, 12.0, 13.0, 0.0, 5.0, 8.0, 12.0, 14.0, 0.0, 5.0, 8.0, 13.0, 14.0, 0.0, 5.0, 9.0, 10.0, 11.0, 0.0, 5.0, 9.0, 10.0, 12.0, 0.0, 5.0, 9.0, 10.0, 13.0, 0.0, 5.0, 9.0, 10.0, 14.0, 0.0, 5.0, 9.0, 11.0, 12.0, 0.0, 5.0, 9.0, 11.0, 13.0, 0.0, 5.0, 9.0, 11.0, 14.0, 0.0, 5.0, 9.0, 12.0, 13.0, 0.0, 5.0, 9.0, 12.0, 14.0, 0.0, 5.0, 9.0, 13.0, 14.0, 0.0, 5.0, 10.0, 11.0, 12.0, 0.0, 5.0, 10.0, 11.0, 13.0, 0.0, 5.0, 10.0, 11.0, 14.0, 0.0, 5.0, 10.0, 12.0, 13.0, 0.0, 5.0, 10.0, 12.0, 14.0, 0.0, 5.0, 10.0, 13.0, 14.0, 0.0, 5.0, 11.0, 12.0, 13.0, 0.0, 5.0, 11.0, 12.0, 14.0, 0.0, 5.0, 11.0, 13.0, 14.0, 0.0, 5.0, 12.0, 13.0, 14.0, 0.0, 6.0, 7.0, 8.0, 9.0, 0.0, 6.0, 7.0, 8.0, 10.0, 0.0, 6.0, 7.0, 8.0, 11.0, 0.0, 6.0, 7.0, 8.0, 12.0, 0.0, 6.0, 7.0, 8.0, 13.0, 0.0, 6.0, 7.0, 8.0, 14.0, 0.0, 6.0, 7.0, 9.0, 10.0, 0.0, 6.0, 7.0, 9.0, 11.0, 0.0, 6.0, 7.0, 9.0, 12.0, 0.0, 6.0, 7.0, 9.0, 13.0, 0.0, 6.0, 7.0, 9.0, 14.0, 0.0, 6.0, 7.0, 10.0, 11.0, 0.0, 6.0, 7.0, 10.0, 12.0, 0.0, 6.0, 7.0, 10.0, 13.0, 0.0, 6.0, 7.0, 10.0, 14.0, 0.0, 6.0, 7.0, 11.0, 12.0, 0.0, 6.0, 7.0, 11.0, 13.0, 0.0, 6.0, 7.0, 11.0, 14.0, 0.0, 6.0, 7.0, 12.0, 13.0, 0.0, 6.0, 7.0, 12.0, 14.0, 0.0, 6.0, 7.0, 13.0, 14.0, 0.0, 6.0, 8.0, 9.0, 10.0, 0.0, 6.0, 8.0, 9.0, 11.0, 0.0, 6.0, 8.0, 9.0, 12.0, 0.0, 6.0, 8.0, 9.0, 13.0, 0.0, 6.0, 8.0, 9.0, 14.0, 0.0, 6.0, 8.0, 10.0, 11.0, 0.0, 6.0, 8.0, 10.0, 12.0, 0.0, 6.0, 8.0, 10.0, 13.0, 0.0, 6.0, 8.0, 10.0, 14.0, 0.0, 6.0, 8.0, 11.0, 12.0, 0.0, 6.0, 8.0, 11.0, 13.0, 0.0, 6.0, 8.0, 11.0, 14.0, 0.0, 6.0, 8.0, 12.0, 13.0, 0.0, 6.0, 8.0, 12.0, 14.0, 0.0, 6.0, 8.0, 13.0, 14.0, 0.0, 6.0, 9.0, 10.0, 11.0, 0.0, 6.0, 9.0, 10.0, 12.0, 0.0, 6.0, 9.0, 10.0, 13.0, 0.0, 6.0, 9.0, 10.0, 14.0, 0.0, 6.0, 9.0, 11.0, 12.0, 0.0, 6.0, 9.0, 11.0, 13.0, 0.0, 6.0, 9.0, 11.0, 14.0, 0.0, 6.0, 9.0, 12.0, 13.0, 0.0, 6.0, 9.0, 12.0, 14.0, 0.0, 6.0, 9.0, 13.0, 14.0, 0.0, 6.0, 10.0, 11.0, 12.0, 0.0, 6.0, 10.0, 11.0, 13.0, 0.0, 6.0, 10.0, 11.0, 14.0, 0.0, 6.0, 10.0, 12.0, 13.0, 0.0, 6.0, 10.0, 12.0, 14.0, 0.0, 6.0, 10.0, 13.0, 14.0, 0.0, 6.0, 11.0, 12.0, 13.0, 0.0, 6.0, 11.0, 12.0, 14.0, 0.0, 6.0, 11.0, 13.0, 14.0, 0.0, 6.0, 12.0, 13.0, 14.0, 0.0, 7.0, 8.0, 9.0, 10.0, 0.0, 7.0, 8.0, 9.0, 11.0, 0.0, 7.0, 8.0, 9.0, 12.0, 0.0, 7.0, 8.0, 9.0, 13.0, 0.0, 7.0, 8.0, 9.0, 14.0, 0.0, 7.0, 8.0, 10.0, 11.0, 0.0, 7.0, 8.0, 10.0, 12.0, 0.0, 7.0, 8.0, 10.0, 13.0, 0.0, 7.0, 8.0, 10.0, 14.0, 0.0, 7.0, 8.0, 11.0, 12.0, 0.0, 7.0, 8.0, 11.0, 13.0, 0.0, 7.0, 8.0, 11.0, 14.0, 0.0, 7.0, 8.0, 12.0, 13.0, 0.0, 7.0, 8.0, 12.0, 14.0, 0.0, 7.0, 8.0, 13.0, 14.0, 0.0, 7.0, 9.0, 10.0, 11.0, 0.0, 7.0, 9.0, 10.0, 12.0, 0.0, 7.0, 9.0, 10.0, 13.0, 0.0, 7.0, 9.0, 10.0, 14.0, 0.0, 7.0, 9.0, 11.0, 12.0, 0.0, 7.0, 9.0, 11.0, 13.0, 0.0, 7.0, 9.0, 11.0, 14.0, 0.0, 7.0, 9.0, 12.0, 13.0, 0.0, 7.0, 9.0, 12.0, 14.0, 0.0, 7.0, 9.0, 13.0, 14.0, 0.0, 7.0, 10.0, 11.0, 12.0, 0.0, 7.0, 10.0, 11.0, 13.0, 0.0, 7.0, 10.0, 11.0, 14.0, 0.0, 7.0, 10.0, 12.0, 13.0, 0.0, 7.0, 10.0, 12.0, 14.0, 0.0, 7.0, 10.0, 13.0, 14.0, 0.0, 7.0, 11.0, 12.0, 13.0, 0.0, 7.0, 11.0, 12.0, 14.0, 0.0, 7.0, 11.0, 13.0, 14.0, 0.0, 7.0, 12.0, 13.0, 14.0, 0.0, 8.0, 9.0, 10.0, 11.0, 0.0, 8.0, 9.0, 10.0, 12.0, 0.0, 8.0, 9.0, 10.0, 13.0, 0.0, 8.0, 9.0, 10.0, 14.0, 0.0, 8.0, 9.0, 11.0, 12.0, 0.0, 8.0, 9.0, 11.0, 13.0, 0.0, 8.0, 9.0, 11.0, 14.0, 0.0, 8.0, 9.0, 12.0, 13.0, 0.0, 8.0, 9.0, 12.0, 14.0, 0.0, 8.0, 9.0, 13.0, 14.0, 0.0, 8.0, 10.0, 11.0, 12.0, 0.0, 8.0, 10.0, 11.0, 13.0, 0.0, 8.0, 10.0, 11.0, 14.0, 0.0, 8.0, 10.0, 12.0, 13.0, 0.0, 8.0, 10.0, 12.0, 14.0, 0.0, 8.0, 10.0, 13.0, 14.0, 0.0, 8.0, 11.0, 12.0, 13.0, 0.0, 8.0, 11.0, 12.0, 14.0, 0.0, 8.0, 11.0, 13.0, 14.0, 0.0, 8.0, 12.0, 13.0, 14.0, 0.0, 9.0, 10.0, 11.0, 12.0, 0.0, 9.0, 10.0, 11.0, 13.0, 0.0, 9.0, 10.0, 11.0, 14.0, 0.0, 9.0, 10.0, 12.0, 13.0, 0.0, 9.0, 10.0, 12.0, 14.0, 0.0, 9.0, 10.0, 13.0, 14.0, 0.0, 9.0, 11.0, 12.0, 13.0, 0.0, 9.0, 11.0, 12.0, 14.0, 0.0, 9.0, 11.0, 13.0, 14.0, 0.0, 9.0, 12.0, 13.0, 14.0, 0.0, 10.0, 11.0, 12.0, 13.0, 0.0, 10.0, 11.0, 12.0, 14.0, 0.0, 10.0, 11.0, 13.0, 14.0, 0.0, 10.0, 12.0, 13.0, 14.0, 0.0, 11.0, 12.0, 13.0, 14.0, 1.0, 2.0, 3.0, 4.0, 5.0, 1.0, 2.0, 3.0, 4.0, 6.0, 1.0, 2.0, 3.0, 4.0, 7.0, 1.0, 2.0, 3.0, 4.0, 8.0, 1.0, 2.0, 3.0, 4.0, 9.0, 1.0, 2.0, 3.0, 4.0, 10.0, 1.0, 2.0, 3.0, 4.0, 11.0, 1.0, 2.0, 3.0, 4.0, 12.0, 1.0, 2.0, 3.0, 4.0, 13.0, 1.0, 2.0, 3.0, 4.0, 14.0, 1.0, 2.0, 3.0, 5.0, 6.0, 1.0, 2.0, 3.0, 5.0, 7.0, 1.0, 2.0, 3.0, 5.0, 8.0, 1.0, 2.0, 3.0, 5.0, 9.0, 1.0, 2.0, 3.0, 5.0, 10.0, 1.0, 2.0, 3.0, 5.0, 11.0, 1.0, 2.0, 3.0, 5.0, 12.0, 1.0, 2.0, 3.0, 5.0, 13.0, 1.0, 2.0, 3.0, 5.0, 14.0, 1.0, 2.0, 3.0, 6.0, 7.0, 1.0, 2.0, 3.0, 6.0, 8.0, 1.0, 2.0, 3.0, 6.0, 9.0, 1.0, 2.0, 3.0, 6.0, 10.0, 1.0, 2.0, 3.0, 6.0, 11.0, 1.0, 2.0, 3.0, 6.0, 12.0, 1.0, 2.0, 3.0, 6.0, 13.0, 1.0, 2.0, 3.0, 6.0, 14.0, 1.0, 2.0, 3.0, 7.0, 8.0, 1.0, 2.0, 3.0, 7.0, 9.0, 1.0, 2.0, 3.0, 7.0, 10.0, 1.0, 2.0, 3.0, 7.0, 11.0, 1.0, 2.0, 3.0, 7.0, 12.0, 1.0, 2.0, 3.0, 7.0, 13.0, 1.0, 2.0, 3.0, 7.0, 14.0, 1.0, 2.0, 3.0, 8.0, 9.0, 1.0, 2.0, 3.0, 8.0, 10.0, 1.0, 2.0, 3.0, 8.0, 11.0, 1.0, 2.0, 3.0, 8.0, 12.0, 1.0, 2.0, 3.0, 8.0, 13.0, 1.0, 2.0, 3.0, 8.0, 14.0, 1.0, 2.0, 3.0, 9.0, 10.0, 1.0, 2.0, 3.0, 9.0, 11.0, 1.0, 2.0, 3.0, 9.0, 12.0, 1.0, 2.0, 3.0, 9.0, 13.0, 1.0, 2.0, 3.0, 9.0, 14.0, 1.0, 2.0, 3.0, 10.0, 11.0, 1.0, 2.0, 3.0, 10.0, 12.0, 1.0, 2.0, 3.0, 10.0, 13.0, 1.0, 2.0, 3.0, 10.0, 14.0, 1.0, 2.0, 3.0, 11.0, 12.0, 1.0, 2.0, 3.0, 11.0, 13.0, 1.0, 2.0, 3.0, 11.0, 14.0, 1.0, 2.0, 3.0, 12.0, 13.0, 1.0, 2.0, 3.0, 12.0, 14.0, 1.0, 2.0, 3.0, 13.0, 14.0, 1.0, 2.0, 4.0, 5.0, 6.0, 1.0, 2.0, 4.0, 5.0, 7.0, 1.0, 2.0, 4.0, 5.0, 8.0, 1.0, 2.0, 4.0, 5.0, 9.0, 1.0, 2.0, 4.0, 5.0, 10.0, 1.0, 2.0, 4.0, 5.0, 11.0, 1.0, 2.0, 4.0, 5.0, 12.0, 1.0, 2.0, 4.0, 5.0, 13.0, 1.0, 2.0, 4.0, 5.0, 14.0, 1.0, 2.0, 4.0, 6.0, 7.0, 1.0, 2.0, 4.0, 6.0, 8.0, 1.0, 2.0, 4.0, 6.0, 9.0, 1.0, 2.0, 4.0, 6.0, 10.0, 1.0, 2.0, 4.0, 6.0, 11.0, 1.0, 2.0, 4.0, 6.0, 12.0, 1.0, 2.0, 4.0, 6.0, 13.0, 1.0, 2.0, 4.0, 6.0, 14.0, 1.0, 2.0, 4.0, 7.0, 8.0, 1.0, 2.0, 4.0, 7.0, 9.0, 1.0, 2.0, 4.0, 7.0, 10.0, 1.0, 2.0, 4.0, 7.0, 11.0, 1.0, 2.0, 4.0, 7.0, 12.0, 1.0, 2.0, 4.0, 7.0, 13.0, 1.0, 2.0, 4.0, 7.0, 14.0, 1.0, 2.0, 4.0, 8.0, 9.0, 1.0, 2.0, 4.0, 8.0, 10.0, 1.0, 2.0, 4.0, 8.0, 11.0, 1.0, 2.0, 4.0, 8.0, 12.0, 1.0, 2.0, 4.0, 8.0, 13.0, 1.0, 2.0, 4.0, 8.0, 14.0, 1.0, 2.0, 4.0, 9.0, 10.0, 1.0, 2.0, 4.0, 9.0, 11.0, 1.0, 2.0, 4.0, 9.0, 12.0, 1.0, 2.0, 4.0, 9.0, 13.0, 1.0, 2.0, 4.0, 9.0, 14.0, 1.0, 2.0, 4.0, 10.0, 11.0, 1.0, 2.0, 4.0, 10.0, 12.0, 1.0, 2.0, 4.0, 10.0, 13.0, 1.0, 2.0, 4.0, 10.0, 14.0, 1.0, 2.0, 4.0, 11.0, 12.0, 1.0, 2.0, 4.0, 11.0, 13.0, 1.0, 2.0, 4.0, 11.0, 14.0, 1.0, 2.0, 4.0, 12.0, 13.0, 1.0, 2.0, 4.0, 12.0, 14.0, 1.0, 2.0, 4.0, 13.0, 14.0, 1.0, 2.0, 5.0, 6.0, 7.0, 1.0, 2.0, 5.0, 6.0, 8.0, 1.0, 2.0, 5.0, 6.0, 9.0, 1.0, 2.0, 5.0, 6.0, 10.0, 1.0, 2.0, 5.0, 6.0, 11.0, 1.0, 2.0, 5.0, 6.0, 12.0, 1.0, 2.0, 5.0, 6.0, 13.0, 1.0, 2.0, 5.0, 6.0, 14.0, 1.0, 2.0, 5.0, 7.0, 8.0, 1.0, 2.0, 5.0, 7.0, 9.0, 1.0, 2.0, 5.0, 7.0, 10.0, 1.0, 2.0, 5.0, 7.0, 11.0, 1.0, 2.0, 5.0, 7.0, 12.0, 1.0, 2.0, 5.0, 7.0, 13.0, 1.0, 2.0, 5.0, 7.0, 14.0, 1.0, 2.0, 5.0, 8.0, 9.0, 1.0, 2.0, 5.0, 8.0, 10.0, 1.0, 2.0, 5.0, 8.0, 11.0, 1.0, 2.0, 5.0, 8.0, 12.0, 1.0, 2.0, 5.0, 8.0, 13.0, 1.0, 2.0, 5.0, 8.0, 14.0, 1.0, 2.0, 5.0, 9.0, 10.0, 1.0, 2.0, 5.0, 9.0, 11.0, 1.0, 2.0, 5.0, 9.0, 12.0, 1.0, 2.0, 5.0, 9.0, 13.0, 1.0, 2.0, 5.0, 9.0, 14.0, 1.0, 2.0, 5.0, 10.0, 11.0, 1.0, 2.0, 5.0, 10.0, 12.0, 1.0, 2.0, 5.0, 10.0, 13.0, 1.0, 2.0, 5.0, 10.0, 14.0, 1.0, 2.0, 5.0, 11.0, 12.0, 1.0, 2.0, 5.0, 11.0, 13.0, 1.0, 2.0, 5.0, 11.0, 14.0, 1.0, 2.0, 5.0, 12.0, 13.0, 1.0, 2.0, 5.0, 12.0, 14.0, 1.0, 2.0, 5.0, 13.0, 14.0, 1.0, 2.0, 6.0, 7.0, 8.0, 1.0, 2.0, 6.0, 7.0, 9.0, 1.0, 2.0, 6.0, 7.0, 10.0, 1.0, 2.0, 6.0, 7.0, 11.0, 1.0, 2.0, 6.0, 7.0, 12.0, 1.0, 2.0, 6.0, 7.0, 13.0, 1.0, 2.0, 6.0, 7.0, 14.0, 1.0, 2.0, 6.0, 8.0, 9.0, 1.0, 2.0, 6.0, 8.0, 10.0, 1.0, 2.0, 6.0, 8.0, 11.0, 1.0, 2.0, 6.0, 8.0, 12.0, 1.0, 2.0, 6.0, 8.0, 13.0, 1.0, 2.0, 6.0, 8.0, 14.0, 1.0, 2.0, 6.0, 9.0, 10.0, 1.0, 2.0, 6.0, 9.0, 11.0, 1.0, 2.0, 6.0, 9.0, 12.0, 1.0, 2.0, 6.0, 9.0, 13.0, 1.0, 2.0, 6.0, 9.0, 14.0, 1.0, 2.0, 6.0, 10.0, 11.0, 1.0, 2.0, 6.0, 10.0, 12.0, 1.0, 2.0, 6.0, 10.0, 13.0, 1.0, 2.0, 6.0, 10.0, 14.0, 1.0, 2.0, 6.0, 11.0, 12.0, 1.0, 2.0, 6.0, 11.0, 13.0, 1.0, 2.0, 6.0, 11.0, 14.0, 1.0, 2.0, 6.0, 12.0, 13.0, 1.0, 2.0, 6.0, 12.0, 14.0, 1.0, 2.0, 6.0, 13.0, 14.0, 1.0, 2.0, 7.0, 8.0, 9.0, 1.0, 2.0, 7.0, 8.0, 10.0, 1.0, 2.0, 7.0, 8.0, 11.0, 1.0, 2.0, 7.0, 8.0, 12.0, 1.0, 2.0, 7.0, 8.0, 13.0, 1.0, 2.0, 7.0, 8.0, 14.0, 1.0, 2.0, 7.0, 9.0, 10.0, 1.0, 2.0, 7.0, 9.0, 11.0, 1.0, 2.0, 7.0, 9.0, 12.0, 1.0, 2.0, 7.0, 9.0, 13.0, 1.0, 2.0, 7.0, 9.0, 14.0, 1.0, 2.0, 7.0, 10.0, 11.0, 1.0, 2.0, 7.0, 10.0, 12.0, 1.0, 2.0, 7.0, 10.0, 13.0, 1.0, 2.0, 7.0, 10.0, 14.0, 1.0, 2.0, 7.0, 11.0, 12.0, 1.0, 2.0, 7.0, 11.0, 13.0, 1.0, 2.0, 7.0, 11.0, 14.0, 1.0, 2.0, 7.0, 12.0, 13.0, 1.0, 2.0, 7.0, 12.0, 14.0, 1.0, 2.0, 7.0, 13.0, 14.0, 1.0, 2.0, 8.0, 9.0, 10.0, 1.0, 2.0, 8.0, 9.0, 11.0, 1.0, 2.0, 8.0, 9.0, 12.0, 1.0, 2.0, 8.0, 9.0, 13.0, 1.0, 2.0, 8.0, 9.0, 14.0, 1.0, 2.0, 8.0, 10.0, 11.0, 1.0, 2.0, 8.0, 10.0, 12.0, 1.0, 2.0, 8.0, 10.0, 13.0, 1.0, 2.0, 8.0, 10.0, 14.0, 1.0, 2.0, 8.0, 11.0, 12.0, 1.0, 2.0, 8.0, 11.0, 13.0, 1.0, 2.0, 8.0, 11.0, 14.0, 1.0, 2.0, 8.0, 12.0, 13.0, 1.0, 2.0, 8.0, 12.0, 14.0, 1.0, 2.0, 8.0, 13.0, 14.0, 1.0, 2.0, 9.0, 10.0, 11.0, 1.0, 2.0, 9.0, 10.0, 12.0, 1.0, 2.0, 9.0, 10.0, 13.0, 1.0, 2.0, 9.0, 10.0, 14.0, 1.0, 2.0, 9.0, 11.0, 12.0, 1.0, 2.0, 9.0, 11.0, 13.0, 1.0, 2.0, 9.0, 11.0, 14.0, 1.0, 2.0, 9.0, 12.0, 13.0, 1.0, 2.0, 9.0, 12.0, 14.0, 1.0, 2.0, 9.0, 13.0, 14.0, 1.0, 2.0, 10.0, 11.0, 12.0, 1.0, 2.0, 10.0, 11.0, 13.0, 1.0, 2.0, 10.0, 11.0, 14.0, 1.0, 2.0, 10.0, 12.0, 13.0, 1.0, 2.0, 10.0, 12.0, 14.0, 1.0, 2.0, 10.0, 13.0, 14.0, 1.0, 2.0, 11.0, 12.0, 13.0, 1.0, 2.0, 11.0, 12.0, 14.0, 1.0, 2.0, 11.0, 13.0, 14.0, 1.0, 2.0, 12.0, 13.0, 14.0, 1.0, 3.0, 4.0, 5.0, 6.0, 1.0, 3.0, 4.0, 5.0, 7.0, 1.0, 3.0, 4.0, 5.0, 8.0, 1.0, 3.0, 4.0, 5.0, 9.0, 1.0, 3.0, 4.0, 5.0, 10.0, 1.0, 3.0, 4.0, 5.0, 11.0, 1.0, 3.0, 4.0, 5.0, 12.0, 1.0, 3.0, 4.0, 5.0, 13.0, 1.0, 3.0, 4.0, 5.0, 14.0, 1.0, 3.0, 4.0, 6.0, 7.0, 1.0, 3.0, 4.0, 6.0, 8.0, 1.0, 3.0, 4.0, 6.0, 9.0, 1.0, 3.0, 4.0, 6.0, 10.0, 1.0, 3.0, 4.0, 6.0, 11.0, 1.0, 3.0, 4.0, 6.0, 12.0, 1.0, 3.0, 4.0, 6.0, 13.0, 1.0, 3.0, 4.0, 6.0, 14.0, 1.0, 3.0, 4.0, 7.0, 8.0, 1.0, 3.0, 4.0, 7.0, 9.0, 1.0, 3.0, 4.0, 7.0, 10.0, 1.0, 3.0, 4.0, 7.0, 11.0, 1.0, 3.0, 4.0, 7.0, 12.0, 1.0, 3.0, 4.0, 7.0, 13.0, 1.0, 3.0, 4.0, 7.0, 14.0, 1.0, 3.0, 4.0, 8.0, 9.0, 1.0, 3.0, 4.0, 8.0, 10.0, 1.0, 3.0, 4.0, 8.0, 11.0, 1.0, 3.0, 4.0, 8.0, 12.0, 1.0, 3.0, 4.0, 8.0, 13.0, 1.0, 3.0, 4.0, 8.0, 14.0, 1.0, 3.0, 4.0, 9.0, 10.0, 1.0, 3.0, 4.0, 9.0, 11.0, 1.0, 3.0, 4.0, 9.0, 12.0, 1.0, 3.0, 4.0, 9.0, 13.0, 1.0, 3.0, 4.0, 9.0, 14.0, 1.0, 3.0, 4.0, 10.0, 11.0, 1.0, 3.0, 4.0, 10.0, 12.0, 1.0, 3.0, 4.0, 10.0, 13.0, 1.0, 3.0, 4.0, 10.0, 14.0, 1.0, 3.0, 4.0, 11.0, 12.0, 1.0, 3.0, 4.0, 11.0, 13.0, 1.0, 3.0, 4.0, 11.0, 14.0, 1.0, 3.0, 4.0, 12.0, 13.0, 1.0, 3.0, 4.0, 12.0, 14.0, 1.0, 3.0, 4.0, 13.0, 14.0, 1.0, 3.0, 5.0, 6.0, 7.0, 1.0, 3.0, 5.0, 6.0, 8.0, 1.0, 3.0, 5.0, 6.0, 9.0, 1.0, 3.0, 5.0, 6.0, 10.0, 1.0, 3.0, 5.0, 6.0, 11.0, 1.0, 3.0, 5.0, 6.0, 12.0, 1.0, 3.0, 5.0, 6.0, 13.0, 1.0, 3.0, 5.0, 6.0, 14.0, 1.0, 3.0, 5.0, 7.0, 8.0, 1.0, 3.0, 5.0, 7.0, 9.0, 1.0, 3.0, 5.0, 7.0, 10.0, 1.0, 3.0, 5.0, 7.0, 11.0, 1.0, 3.0, 5.0, 7.0, 12.0, 1.0, 3.0, 5.0, 7.0, 13.0, 1.0, 3.0, 5.0, 7.0, 14.0, 1.0, 3.0, 5.0, 8.0, 9.0, 1.0, 3.0, 5.0, 8.0, 10.0, 1.0, 3.0, 5.0, 8.0, 11.0, 1.0, 3.0, 5.0, 8.0, 12.0, 1.0, 3.0, 5.0, 8.0, 13.0, 1.0, 3.0, 5.0, 8.0, 14.0, 1.0, 3.0, 5.0, 9.0, 10.0, 1.0, 3.0, 5.0, 9.0, 11.0, 1.0, 3.0, 5.0, 9.0, 12.0, 1.0, 3.0, 5.0, 9.0, 13.0, 1.0, 3.0, 5.0, 9.0, 14.0, 1.0, 3.0, 5.0, 10.0, 11.0, 1.0, 3.0, 5.0, 10.0, 12.0, 1.0, 3.0, 5.0, 10.0, 13.0, 1.0, 3.0, 5.0, 10.0, 14.0, 1.0, 3.0, 5.0, 11.0, 12.0, 1.0, 3.0, 5.0, 11.0, 13.0, 1.0, 3.0, 5.0, 11.0, 14.0, 1.0, 3.0, 5.0, 12.0, 13.0, 1.0, 3.0, 5.0, 12.0, 14.0, 1.0, 3.0, 5.0, 13.0, 14.0, 1.0, 3.0, 6.0, 7.0, 8.0, 1.0, 3.0, 6.0, 7.0, 9.0, 1.0, 3.0, 6.0, 7.0, 10.0, 1.0, 3.0, 6.0, 7.0, 11.0, 1.0, 3.0, 6.0, 7.0, 12.0, 1.0, 3.0, 6.0, 7.0, 13.0, 1.0, 3.0, 6.0, 7.0, 14.0, 1.0, 3.0, 6.0, 8.0, 9.0, 1.0, 3.0, 6.0, 8.0, 10.0, 1.0, 3.0, 6.0, 8.0, 11.0, 1.0, 3.0, 6.0, 8.0, 12.0, 1.0, 3.0, 6.0, 8.0, 13.0, 1.0, 3.0, 6.0, 8.0, 14.0, 1.0, 3.0, 6.0, 9.0, 10.0, 1.0, 3.0, 6.0, 9.0, 11.0, 1.0, 3.0, 6.0, 9.0, 12.0, 1.0, 3.0, 6.0, 9.0, 13.0, 1.0, 3.0, 6.0, 9.0, 14.0, 1.0, 3.0, 6.0, 10.0, 11.0, 1.0, 3.0, 6.0, 10.0, 12.0, 1.0, 3.0, 6.0, 10.0, 13.0, 1.0, 3.0, 6.0, 10.0, 14.0, 1.0, 3.0, 6.0, 11.0, 12.0, 1.0, 3.0, 6.0, 11.0, 13.0, 1.0, 3.0, 6.0, 11.0, 14.0, 1.0, 3.0, 6.0, 12.0, 13.0, 1.0, 3.0, 6.0, 12.0, 14.0, 1.0, 3.0, 6.0, 13.0, 14.0, 1.0, 3.0, 7.0, 8.0, 9.0, 1.0, 3.0, 7.0, 8.0, 10.0, 1.0, 3.0, 7.0, 8.0, 11.0, 1.0, 3.0, 7.0, 8.0, 12.0, 1.0, 3.0, 7.0, 8.0, 13.0, 1.0, 3.0, 7.0, 8.0, 14.0, 1.0, 3.0, 7.0, 9.0, 10.0, 1.0, 3.0, 7.0, 9.0, 11.0, 1.0, 3.0, 7.0, 9.0, 12.0, 1.0, 3.0, 7.0, 9.0, 13.0, 1.0, 3.0, 7.0, 9.0, 14.0, 1.0, 3.0, 7.0, 10.0, 11.0, 1.0, 3.0, 7.0, 10.0, 12.0, 1.0, 3.0, 7.0, 10.0, 13.0, 1.0, 3.0, 7.0, 10.0, 14.0, 1.0, 3.0, 7.0, 11.0, 12.0, 1.0, 3.0, 7.0, 11.0, 13.0, 1.0, 3.0, 7.0, 11.0, 14.0, 1.0, 3.0, 7.0, 12.0, 13.0, 1.0, 3.0, 7.0, 12.0, 14.0, 1.0, 3.0, 7.0, 13.0, 14.0, 1.0, 3.0, 8.0, 9.0, 10.0, 1.0, 3.0, 8.0, 9.0, 11.0, 1.0, 3.0, 8.0, 9.0, 12.0, 1.0, 3.0, 8.0, 9.0, 13.0, 1.0, 3.0, 8.0, 9.0, 14.0, 1.0, 3.0, 8.0, 10.0, 11.0, 1.0, 3.0, 8.0, 10.0, 12.0, 1.0, 3.0, 8.0, 10.0, 13.0, 1.0, 3.0, 8.0, 10.0, 14.0, 1.0, 3.0, 8.0, 11.0, 12.0, 1.0, 3.0, 8.0, 11.0, 13.0, 1.0, 3.0, 8.0, 11.0, 14.0, 1.0, 3.0, 8.0, 12.0, 13.0, 1.0, 3.0, 8.0, 12.0, 14.0, 1.0, 3.0, 8.0, 13.0, 14.0, 1.0, 3.0, 9.0, 10.0, 11.0, 1.0, 3.0, 9.0, 10.0, 12.0, 1.0, 3.0, 9.0, 10.0, 13.0, 1.0, 3.0, 9.0, 10.0, 14.0, 1.0, 3.0, 9.0, 11.0, 12.0, 1.0, 3.0, 9.0, 11.0, 13.0, 1.0, 3.0, 9.0, 11.0, 14.0, 1.0, 3.0, 9.0, 12.0, 13.0, 1.0, 3.0, 9.0, 12.0, 14.0, 1.0, 3.0, 9.0, 13.0, 14.0, 1.0, 3.0, 10.0, 11.0, 12.0, 1.0, 3.0, 10.0, 11.0, 13.0, 1.0, 3.0, 10.0, 11.0, 14.0, 1.0, 3.0, 10.0, 12.0, 13.0, 1.0, 3.0, 10.0, 12.0, 14.0, 1.0, 3.0, 10.0, 13.0, 14.0, 1.0, 3.0, 11.0, 12.0, 13.0, 1.0, 3.0, 11.0, 12.0, 14.0, 1.0, 3.0, 11.0, 13.0, 14.0, 1.0, 3.0, 12.0, 13.0, 14.0, 1.0, 4.0, 5.0, 6.0, 7.0, 1.0, 4.0, 5.0, 6.0, 8.0, 1.0, 4.0, 5.0, 6.0, 9.0, 1.0, 4.0, 5.0, 6.0, 10.0, 1.0, 4.0, 5.0, 6.0, 11.0, 1.0, 4.0, 5.0, 6.0, 12.0, 1.0, 4.0, 5.0, 6.0, 13.0, 1.0, 4.0, 5.0, 6.0, 14.0, 1.0, 4.0, 5.0, 7.0, 8.0, 1.0, 4.0, 5.0, 7.0, 9.0, 1.0, 4.0, 5.0, 7.0, 10.0, 1.0, 4.0, 5.0, 7.0, 11.0, 1.0, 4.0, 5.0, 7.0, 12.0, 1.0, 4.0, 5.0, 7.0, 13.0, 1.0, 4.0, 5.0, 7.0, 14.0, 1.0, 4.0, 5.0, 8.0, 9.0, 1.0, 4.0, 5.0, 8.0, 10.0, 1.0, 4.0, 5.0, 8.0, 11.0, 1.0, 4.0, 5.0, 8.0, 12.0, 1.0, 4.0, 5.0, 8.0, 13.0, 1.0, 4.0, 5.0, 8.0, 14.0, 1.0, 4.0, 5.0, 9.0, 10.0, 1.0, 4.0, 5.0, 9.0, 11.0, 1.0, 4.0, 5.0, 9.0, 12.0, 1.0, 4.0, 5.0, 9.0, 13.0, 1.0, 4.0, 5.0, 9.0, 14.0, 1.0, 4.0, 5.0, 10.0, 11.0, 1.0, 4.0, 5.0, 10.0, 12.0, 1.0, 4.0, 5.0, 10.0, 13.0, 1.0, 4.0, 5.0, 10.0, 14.0, 1.0, 4.0, 5.0, 11.0, 12.0, 1.0, 4.0, 5.0, 11.0, 13.0, 1.0, 4.0, 5.0, 11.0, 14.0, 1.0, 4.0, 5.0, 12.0, 13.0, 1.0, 4.0, 5.0, 12.0, 14.0, 1.0, 4.0, 5.0, 13.0, 14.0, 1.0, 4.0, 6.0, 7.0, 8.0, 1.0, 4.0, 6.0, 7.0, 9.0, 1.0, 4.0, 6.0, 7.0, 10.0, 1.0, 4.0, 6.0, 7.0, 11.0, 1.0, 4.0, 6.0, 7.0, 12.0, 1.0, 4.0, 6.0, 7.0, 13.0, 1.0, 4.0, 6.0, 7.0, 14.0, 1.0, 4.0, 6.0, 8.0, 9.0, 1.0, 4.0, 6.0, 8.0, 10.0, 1.0, 4.0, 6.0, 8.0, 11.0, 1.0, 4.0, 6.0, 8.0, 12.0, 1.0, 4.0, 6.0, 8.0, 13.0, 1.0, 4.0, 6.0, 8.0, 14.0, 1.0, 4.0, 6.0, 9.0, 10.0, 1.0, 4.0, 6.0, 9.0, 11.0, 1.0, 4.0, 6.0, 9.0, 12.0, 1.0, 4.0, 6.0, 9.0, 13.0, 1.0, 4.0, 6.0, 9.0, 14.0, 1.0, 4.0, 6.0, 10.0, 11.0, 1.0, 4.0, 6.0, 10.0, 12.0, 1.0, 4.0, 6.0, 10.0, 13.0, 1.0, 4.0, 6.0, 10.0, 14.0, 1.0, 4.0, 6.0, 11.0, 12.0, 1.0, 4.0, 6.0, 11.0, 13.0, 1.0, 4.0, 6.0, 11.0, 14.0, 1.0, 4.0, 6.0, 12.0, 13.0, 1.0, 4.0, 6.0, 12.0, 14.0, 1.0, 4.0, 6.0, 13.0, 14.0, 1.0, 4.0, 7.0, 8.0, 9.0, 1.0, 4.0, 7.0, 8.0, 10.0, 1.0, 4.0, 7.0, 8.0, 11.0, 1.0, 4.0, 7.0, 8.0, 12.0, 1.0, 4.0, 7.0, 8.0, 13.0, 1.0, 4.0, 7.0, 8.0, 14.0, 1.0, 4.0, 7.0, 9.0, 10.0, 1.0, 4.0, 7.0, 9.0, 11.0, 1.0, 4.0, 7.0, 9.0, 12.0, 1.0, 4.0, 7.0, 9.0, 13.0, 1.0, 4.0, 7.0, 9.0, 14.0, 1.0, 4.0, 7.0, 10.0, 11.0, 1.0, 4.0, 7.0, 10.0, 12.0, 1.0, 4.0, 7.0, 10.0, 13.0, 1.0, 4.0, 7.0, 10.0, 14.0, 1.0, 4.0, 7.0, 11.0, 12.0, 1.0, 4.0, 7.0, 11.0, 13.0, 1.0, 4.0, 7.0, 11.0, 14.0, 1.0, 4.0, 7.0, 12.0, 13.0, 1.0, 4.0, 7.0, 12.0, 14.0, 1.0, 4.0, 7.0, 13.0, 14.0, 1.0, 4.0, 8.0, 9.0, 10.0, 1.0, 4.0, 8.0, 9.0, 11.0, 1.0, 4.0, 8.0, 9.0, 12.0, 1.0, 4.0, 8.0, 9.0, 13.0, 1.0, 4.0, 8.0, 9.0, 14.0, 1.0, 4.0, 8.0, 10.0, 11.0, 1.0, 4.0, 8.0, 10.0, 12.0, 1.0, 4.0, 8.0, 10.0, 13.0, 1.0, 4.0, 8.0, 10.0, 14.0, 1.0, 4.0, 8.0, 11.0, 12.0, 1.0, 4.0, 8.0, 11.0, 13.0, 1.0, 4.0, 8.0, 11.0, 14.0, 1.0, 4.0, 8.0, 12.0, 13.0, 1.0, 4.0, 8.0, 12.0, 14.0, 1.0, 4.0, 8.0, 13.0, 14.0, 1.0, 4.0, 9.0, 10.0, 11.0, 1.0, 4.0, 9.0, 10.0, 12.0, 1.0, 4.0, 9.0, 10.0, 13.0, 1.0, 4.0, 9.0, 10.0, 14.0, 1.0, 4.0, 9.0, 11.0, 12.0, 1.0, 4.0, 9.0, 11.0, 13.0, 1.0, 4.0, 9.0, 11.0, 14.0, 1.0, 4.0, 9.0, 12.0, 13.0, 1.0, 4.0, 9.0, 12.0, 14.0, 1.0, 4.0, 9.0, 13.0, 14.0, 1.0, 4.0, 10.0, 11.0, 12.0, 1.0, 4.0, 10.0, 11.0, 13.0, 1.0, 4.0, 10.0, 11.0, 14.0, 1.0, 4.0, 10.0, 12.0, 13.0, 1.0, 4.0, 10.0, 12.0, 14.0, 1.0, 4.0, 10.0, 13.0, 14.0, 1.0, 4.0, 11.0, 12.0, 13.0, 1.0, 4.0, 11.0, 12.0, 14.0, 1.0, 4.0, 11.0, 13.0, 14.0, 1.0, 4.0, 12.0, 13.0, 14.0, 1.0, 5.0, 6.0, 7.0, 8.0, 1.0, 5.0, 6.0, 7.0, 9.0, 1.0, 5.0, 6.0, 7.0, 10.0, 1.0, 5.0, 6.0, 7.0, 11.0, 1.0, 5.0, 6.0, 7.0, 12.0, 1.0, 5.0, 6.0, 7.0, 13.0, 1.0, 5.0, 6.0, 7.0, 14.0, 1.0, 5.0, 6.0, 8.0, 9.0, 1.0, 5.0, 6.0, 8.0, 10.0, 1.0, 5.0, 6.0, 8.0, 11.0, 1.0, 5.0, 6.0, 8.0, 12.0, 1.0, 5.0, 6.0, 8.0, 13.0, 1.0, 5.0, 6.0, 8.0, 14.0, 1.0, 5.0, 6.0, 9.0, 10.0, 1.0, 5.0, 6.0, 9.0, 11.0, 1.0, 5.0, 6.0, 9.0, 12.0, 1.0, 5.0, 6.0, 9.0, 13.0, 1.0, 5.0, 6.0, 9.0, 14.0, 1.0, 5.0, 6.0, 10.0, 11.0, 1.0, 5.0, 6.0, 10.0, 12.0, 1.0, 5.0, 6.0, 10.0, 13.0, 1.0, 5.0, 6.0, 10.0, 14.0, 1.0, 5.0, 6.0, 11.0, 12.0, 1.0, 5.0, 6.0, 11.0, 13.0, 1.0, 5.0, 6.0, 11.0, 14.0, 1.0, 5.0, 6.0, 12.0, 13.0, 1.0, 5.0, 6.0, 12.0, 14.0, 1.0, 5.0, 6.0, 13.0, 14.0, 1.0, 5.0, 7.0, 8.0, 9.0, 1.0, 5.0, 7.0, 8.0, 10.0, 1.0, 5.0, 7.0, 8.0, 11.0, 1.0, 5.0, 7.0, 8.0, 12.0, 1.0, 5.0, 7.0, 8.0, 13.0, 1.0, 5.0, 7.0, 8.0, 14.0, 1.0, 5.0, 7.0, 9.0, 10.0, 1.0, 5.0, 7.0, 9.0, 11.0, 1.0, 5.0, 7.0, 9.0, 12.0, 1.0, 5.0, 7.0, 9.0, 13.0, 1.0, 5.0, 7.0, 9.0, 14.0, 1.0, 5.0, 7.0, 10.0, 11.0, 1.0, 5.0, 7.0, 10.0, 12.0, 1.0, 5.0, 7.0, 10.0, 13.0, 1.0, 5.0, 7.0, 10.0, 14.0, 1.0, 5.0, 7.0, 11.0, 12.0, 1.0, 5.0, 7.0, 11.0, 13.0, 1.0, 5.0, 7.0, 11.0, 14.0, 1.0, 5.0, 7.0, 12.0, 13.0, 1.0, 5.0, 7.0, 12.0, 14.0, 1.0, 5.0, 7.0, 13.0, 14.0, 1.0, 5.0, 8.0, 9.0, 10.0, 1.0, 5.0, 8.0, 9.0, 11.0, 1.0, 5.0, 8.0, 9.0, 12.0, 1.0, 5.0, 8.0, 9.0, 13.0, 1.0, 5.0, 8.0, 9.0, 14.0, 1.0, 5.0, 8.0, 10.0, 11.0, 1.0, 5.0, 8.0, 10.0, 12.0, 1.0, 5.0, 8.0, 10.0, 13.0, 1.0, 5.0, 8.0, 10.0, 14.0, 1.0, 5.0, 8.0, 11.0, 12.0, 1.0, 5.0, 8.0, 11.0, 13.0, 1.0, 5.0, 8.0, 11.0, 14.0, 1.0, 5.0, 8.0, 12.0, 13.0, 1.0, 5.0, 8.0, 12.0, 14.0, 1.0, 5.0, 8.0, 13.0, 14.0, 1.0, 5.0, 9.0, 10.0, 11.0, 1.0, 5.0, 9.0, 10.0, 12.0, 1.0, 5.0, 9.0, 10.0, 13.0, 1.0, 5.0, 9.0, 10.0, 14.0, 1.0, 5.0, 9.0, 11.0, 12.0, 1.0, 5.0, 9.0, 11.0, 13.0, 1.0, 5.0, 9.0, 11.0, 14.0, 1.0, 5.0, 9.0, 12.0, 13.0, 1.0, 5.0, 9.0, 12.0, 14.0, 1.0, 5.0, 9.0, 13.0, 14.0, 1.0, 5.0, 10.0, 11.0, 12.0, 1.0, 5.0, 10.0, 11.0, 13.0, 1.0, 5.0, 10.0, 11.0, 14.0, 1.0, 5.0, 10.0, 12.0, 13.0, 1.0, 5.0, 10.0, 12.0, 14.0, 1.0, 5.0, 10.0, 13.0, 14.0, 1.0, 5.0, 11.0, 12.0, 13.0, 1.0, 5.0, 11.0, 12.0, 14.0, 1.0, 5.0, 11.0, 13.0, 14.0, 1.0, 5.0, 12.0, 13.0, 14.0, 1.0, 6.0, 7.0, 8.0, 9.0, 1.0, 6.0, 7.0, 8.0, 10.0, 1.0, 6.0, 7.0, 8.0, 11.0, 1.0, 6.0, 7.0, 8.0, 12.0, 1.0, 6.0, 7.0, 8.0, 13.0, 1.0, 6.0, 7.0, 8.0, 14.0, 1.0, 6.0, 7.0, 9.0, 10.0, 1.0, 6.0, 7.0, 9.0, 11.0, 1.0, 6.0, 7.0, 9.0, 12.0, 1.0, 6.0, 7.0, 9.0, 13.0, 1.0, 6.0, 7.0, 9.0, 14.0, 1.0, 6.0, 7.0, 10.0, 11.0, 1.0, 6.0, 7.0, 10.0, 12.0, 1.0, 6.0, 7.0, 10.0, 13.0, 1.0, 6.0, 7.0, 10.0, 14.0, 1.0, 6.0, 7.0, 11.0, 12.0, 1.0, 6.0, 7.0, 11.0, 13.0, 1.0, 6.0, 7.0, 11.0, 14.0, 1.0, 6.0, 7.0, 12.0, 13.0, 1.0, 6.0, 7.0, 12.0, 14.0, 1.0, 6.0, 7.0, 13.0, 14.0, 1.0, 6.0, 8.0, 9.0, 10.0, 1.0, 6.0, 8.0, 9.0, 11.0, 1.0, 6.0, 8.0, 9.0, 12.0, 1.0, 6.0, 8.0, 9.0, 13.0, 1.0, 6.0, 8.0, 9.0, 14.0, 1.0, 6.0, 8.0, 10.0, 11.0, 1.0, 6.0, 8.0, 10.0, 12.0, 1.0, 6.0, 8.0, 10.0, 13.0, 1.0, 6.0, 8.0, 10.0, 14.0, 1.0, 6.0, 8.0, 11.0, 12.0, 1.0, 6.0, 8.0, 11.0, 13.0, 1.0, 6.0, 8.0, 11.0, 14.0, 1.0, 6.0, 8.0, 12.0, 13.0, 1.0, 6.0, 8.0, 12.0, 14.0, 1.0, 6.0, 8.0, 13.0, 14.0, 1.0, 6.0, 9.0, 10.0, 11.0, 1.0, 6.0, 9.0, 10.0, 12.0, 1.0, 6.0, 9.0, 10.0, 13.0, 1.0, 6.0, 9.0, 10.0, 14.0, 1.0, 6.0, 9.0, 11.0, 12.0, 1.0, 6.0, 9.0, 11.0, 13.0, 1.0, 6.0, 9.0, 11.0, 14.0, 1.0, 6.0, 9.0, 12.0, 13.0, 1.0, 6.0, 9.0, 12.0, 14.0, 1.0, 6.0, 9.0, 13.0, 14.0, 1.0, 6.0, 10.0, 11.0, 12.0, 1.0, 6.0, 10.0, 11.0, 13.0, 1.0, 6.0, 10.0, 11.0, 14.0, 1.0, 6.0, 10.0, 12.0, 13.0, 1.0, 6.0, 10.0, 12.0, 14.0, 1.0, 6.0, 10.0, 13.0, 14.0, 1.0, 6.0, 11.0, 12.0, 13.0, 1.0, 6.0, 11.0, 12.0, 14.0, 1.0, 6.0, 11.0, 13.0, 14.0, 1.0, 6.0, 12.0, 13.0, 14.0, 1.0, 7.0, 8.0, 9.0, 10.0, 1.0, 7.0, 8.0, 9.0, 11.0, 1.0, 7.0, 8.0, 9.0, 12.0, 1.0, 7.0, 8.0, 9.0, 13.0, 1.0, 7.0, 8.0, 9.0, 14.0, 1.0, 7.0, 8.0, 10.0, 11.0, 1.0, 7.0, 8.0, 10.0, 12.0, 1.0, 7.0, 8.0, 10.0, 13.0, 1.0, 7.0, 8.0, 10.0, 14.0, 1.0, 7.0, 8.0, 11.0, 12.0, 1.0, 7.0, 8.0, 11.0, 13.0, 1.0, 7.0, 8.0, 11.0, 14.0, 1.0, 7.0, 8.0, 12.0, 13.0, 1.0, 7.0, 8.0, 12.0, 14.0, 1.0, 7.0, 8.0, 13.0, 14.0, 1.0, 7.0, 9.0, 10.0, 11.0, 1.0, 7.0, 9.0, 10.0, 12.0, 1.0, 7.0, 9.0, 10.0, 13.0, 1.0, 7.0, 9.0, 10.0, 14.0, 1.0, 7.0, 9.0, 11.0, 12.0, 1.0, 7.0, 9.0, 11.0, 13.0, 1.0, 7.0, 9.0, 11.0, 14.0, 1.0, 7.0, 9.0, 12.0, 13.0, 1.0, 7.0, 9.0, 12.0, 14.0, 1.0, 7.0, 9.0, 13.0, 14.0, 1.0, 7.0, 10.0, 11.0, 12.0, 1.0, 7.0, 10.0, 11.0, 13.0, 1.0, 7.0, 10.0, 11.0, 14.0, 1.0, 7.0, 10.0, 12.0, 13.0, 1.0, 7.0, 10.0, 12.0, 14.0, 1.0, 7.0, 10.0, 13.0, 14.0, 1.0, 7.0, 11.0, 12.0, 13.0, 1.0, 7.0, 11.0, 12.0, 14.0, 1.0, 7.0, 11.0, 13.0, 14.0, 1.0, 7.0, 12.0, 13.0, 14.0, 1.0, 8.0, 9.0, 10.0, 11.0, 1.0, 8.0, 9.0, 10.0, 12.0, 1.0, 8.0, 9.0, 10.0, 13.0, 1.0, 8.0, 9.0, 10.0, 14.0, 1.0, 8.0, 9.0, 11.0, 12.0, 1.0, 8.0, 9.0, 11.0, 13.0, 1.0, 8.0, 9.0, 11.0, 14.0, 1.0, 8.0, 9.0, 12.0, 13.0, 1.0, 8.0, 9.0, 12.0, 14.0, 1.0, 8.0, 9.0, 13.0, 14.0, 1.0, 8.0, 10.0, 11.0, 12.0, 1.0, 8.0, 10.0, 11.0, 13.0, 1.0, 8.0, 10.0, 11.0, 14.0, 1.0, 8.0, 10.0, 12.0, 13.0, 1.0, 8.0, 10.0, 12.0, 14.0, 1.0, 8.0, 10.0, 13.0, 14.0, 1.0, 8.0, 11.0, 12.0, 13.0, 1.0, 8.0, 11.0, 12.0, 14.0, 1.0, 8.0, 11.0, 13.0, 14.0, 1.0, 8.0, 12.0, 13.0, 14.0, 1.0, 9.0, 10.0, 11.0, 12.0, 1.0, 9.0, 10.0, 11.0, 13.0, 1.0, 9.0, 10.0, 11.0, 14.0, 1.0, 9.0, 10.0, 12.0, 13.0, 1.0, 9.0, 10.0, 12.0, 14.0, 1.0, 9.0, 10.0, 13.0, 14.0, 1.0, 9.0, 11.0, 12.0, 13.0, 1.0, 9.0, 11.0, 12.0, 14.0, 1.0, 9.0, 11.0, 13.0, 14.0, 1.0, 9.0, 12.0, 13.0, 14.0, 1.0, 10.0, 11.0, 12.0, 13.0, 1.0, 10.0, 11.0, 12.0, 14.0, 1.0, 10.0, 11.0, 13.0, 14.0, 1.0, 10.0, 12.0, 13.0, 14.0, 1.0, 11.0, 12.0, 13.0, 14.0, 2.0, 3.0, 4.0, 5.0, 6.0, 2.0, 3.0, 4.0, 5.0, 7.0, 2.0, 3.0, 4.0, 5.0, 8.0, 2.0, 3.0, 4.0, 5.0, 9.0, 2.0, 3.0, 4.0, 5.0, 10.0, 2.0, 3.0, 4.0, 5.0, 11.0, 2.0, 3.0, 4.0, 5.0, 12.0, 2.0, 3.0, 4.0, 5.0, 13.0, 2.0, 3.0, 4.0, 5.0, 14.0, 2.0, 3.0, 4.0, 6.0, 7.0, 2.0, 3.0, 4.0, 6.0, 8.0, 2.0, 3.0, 4.0, 6.0, 9.0, 2.0, 3.0, 4.0, 6.0, 10.0, 2.0, 3.0, 4.0, 6.0, 11.0, 2.0, 3.0, 4.0, 6.0, 12.0, 2.0, 3.0, 4.0, 6.0, 13.0, 2.0, 3.0, 4.0, 6.0, 14.0, 2.0, 3.0, 4.0, 7.0, 8.0, 2.0, 3.0, 4.0, 7.0, 9.0, 2.0, 3.0, 4.0, 7.0, 10.0, 2.0, 3.0, 4.0, 7.0, 11.0, 2.0, 3.0, 4.0, 7.0, 12.0, 2.0, 3.0, 4.0, 7.0, 13.0, 2.0, 3.0, 4.0, 7.0, 14.0, 2.0, 3.0, 4.0, 8.0, 9.0, 2.0, 3.0, 4.0, 8.0, 10.0, 2.0, 3.0, 4.0, 8.0, 11.0, 2.0, 3.0, 4.0, 8.0, 12.0, 2.0, 3.0, 4.0, 8.0, 13.0, 2.0, 3.0, 4.0, 8.0, 14.0, 2.0, 3.0, 4.0, 9.0, 10.0, 2.0, 3.0, 4.0, 9.0, 11.0, 2.0, 3.0, 4.0, 9.0, 12.0, 2.0, 3.0, 4.0, 9.0, 13.0, 2.0, 3.0, 4.0, 9.0, 14.0, 2.0, 3.0, 4.0, 10.0, 11.0, 2.0, 3.0, 4.0, 10.0, 12.0, 2.0, 3.0, 4.0, 10.0, 13.0, 2.0, 3.0, 4.0, 10.0, 14.0, 2.0, 3.0, 4.0, 11.0, 12.0, 2.0, 3.0, 4.0, 11.0, 13.0, 2.0, 3.0, 4.0, 11.0, 14.0, 2.0, 3.0, 4.0, 12.0, 13.0, 2.0, 3.0, 4.0, 12.0, 14.0, 2.0, 3.0, 4.0, 13.0, 14.0, 2.0, 3.0, 5.0, 6.0, 7.0, 2.0, 3.0, 5.0, 6.0, 8.0, 2.0, 3.0, 5.0, 6.0, 9.0, 2.0, 3.0, 5.0, 6.0, 10.0, 2.0, 3.0, 5.0, 6.0, 11.0, 2.0, 3.0, 5.0, 6.0, 12.0, 2.0, 3.0, 5.0, 6.0, 13.0, 2.0, 3.0, 5.0, 6.0, 14.0, 2.0, 3.0, 5.0, 7.0, 8.0, 2.0, 3.0, 5.0, 7.0, 9.0, 2.0, 3.0, 5.0, 7.0, 10.0, 2.0, 3.0, 5.0, 7.0, 11.0, 2.0, 3.0, 5.0, 7.0, 12.0, 2.0, 3.0, 5.0, 7.0, 13.0, 2.0, 3.0, 5.0, 7.0, 14.0, 2.0, 3.0, 5.0, 8.0, 9.0, 2.0, 3.0, 5.0, 8.0, 10.0, 2.0, 3.0, 5.0, 8.0, 11.0, 2.0, 3.0, 5.0, 8.0, 12.0, 2.0, 3.0, 5.0, 8.0, 13.0, 2.0, 3.0, 5.0, 8.0, 14.0, 2.0, 3.0, 5.0, 9.0, 10.0, 2.0, 3.0, 5.0, 9.0, 11.0, 2.0, 3.0, 5.0, 9.0, 12.0, 2.0, 3.0, 5.0, 9.0, 13.0, 2.0, 3.0, 5.0, 9.0, 14.0, 2.0, 3.0, 5.0, 10.0, 11.0, 2.0, 3.0, 5.0, 10.0, 12.0, 2.0, 3.0, 5.0, 10.0, 13.0, 2.0, 3.0, 5.0, 10.0, 14.0, 2.0, 3.0, 5.0, 11.0, 12.0, 2.0, 3.0, 5.0, 11.0, 13.0, 2.0, 3.0, 5.0, 11.0, 14.0, 2.0, 3.0, 5.0, 12.0, 13.0, 2.0, 3.0, 5.0, 12.0, 14.0, 2.0, 3.0, 5.0, 13.0, 14.0, 2.0, 3.0, 6.0, 7.0, 8.0, 2.0, 3.0, 6.0, 7.0, 9.0, 2.0, 3.0, 6.0, 7.0, 10.0, 2.0, 3.0, 6.0, 7.0, 11.0, 2.0, 3.0, 6.0, 7.0, 12.0, 2.0, 3.0, 6.0, 7.0, 13.0, 2.0, 3.0, 6.0, 7.0, 14.0, 2.0, 3.0, 6.0, 8.0, 9.0, 2.0, 3.0, 6.0, 8.0, 10.0, 2.0, 3.0, 6.0, 8.0, 11.0, 2.0, 3.0, 6.0, 8.0, 12.0, 2.0, 3.0, 6.0, 8.0, 13.0, 2.0, 3.0, 6.0, 8.0, 14.0, 2.0, 3.0, 6.0, 9.0, 10.0, 2.0, 3.0, 6.0, 9.0, 11.0, 2.0, 3.0, 6.0, 9.0, 12.0, 2.0, 3.0, 6.0, 9.0, 13.0, 2.0, 3.0, 6.0, 9.0, 14.0, 2.0, 3.0, 6.0, 10.0, 11.0, 2.0, 3.0, 6.0, 10.0, 12.0, 2.0, 3.0, 6.0, 10.0, 13.0, 2.0, 3.0, 6.0, 10.0, 14.0, 2.0, 3.0, 6.0, 11.0, 12.0, 2.0, 3.0, 6.0, 11.0, 13.0, 2.0, 3.0, 6.0, 11.0, 14.0, 2.0, 3.0, 6.0, 12.0, 13.0, 2.0, 3.0, 6.0, 12.0, 14.0, 2.0, 3.0, 6.0, 13.0, 14.0, 2.0, 3.0, 7.0, 8.0, 9.0, 2.0, 3.0, 7.0, 8.0, 10.0, 2.0, 3.0, 7.0, 8.0, 11.0, 2.0, 3.0, 7.0, 8.0, 12.0, 2.0, 3.0, 7.0, 8.0, 13.0, 2.0, 3.0, 7.0, 8.0, 14.0, 2.0, 3.0, 7.0, 9.0, 10.0, 2.0, 3.0, 7.0, 9.0, 11.0, 2.0, 3.0, 7.0, 9.0, 12.0, 2.0, 3.0, 7.0, 9.0, 13.0, 2.0, 3.0, 7.0, 9.0, 14.0, 2.0, 3.0, 7.0, 10.0, 11.0, 2.0, 3.0, 7.0, 10.0, 12.0, 2.0, 3.0, 7.0, 10.0, 13.0, 2.0, 3.0, 7.0, 10.0, 14.0, 2.0, 3.0, 7.0, 11.0, 12.0, 2.0, 3.0, 7.0, 11.0, 13.0, 2.0, 3.0, 7.0, 11.0, 14.0, 2.0, 3.0, 7.0, 12.0, 13.0, 2.0, 3.0, 7.0, 12.0, 14.0, 2.0, 3.0, 7.0, 13.0, 14.0, 2.0, 3.0, 8.0, 9.0, 10.0, 2.0, 3.0, 8.0, 9.0, 11.0, 2.0, 3.0, 8.0, 9.0, 12.0, 2.0, 3.0, 8.0, 9.0, 13.0, 2.0, 3.0, 8.0, 9.0, 14.0, 2.0, 3.0, 8.0, 10.0, 11.0, 2.0, 3.0, 8.0, 10.0, 12.0, 2.0, 3.0, 8.0, 10.0, 13.0, 2.0, 3.0, 8.0, 10.0, 14.0, 2.0, 3.0, 8.0, 11.0, 12.0, 2.0, 3.0, 8.0, 11.0, 13.0, 2.0, 3.0, 8.0, 11.0, 14.0, 2.0, 3.0, 8.0, 12.0, 13.0, 2.0, 3.0, 8.0, 12.0, 14.0, 2.0, 3.0, 8.0, 13.0, 14.0, 2.0, 3.0, 9.0, 10.0, 11.0, 2.0, 3.0, 9.0, 10.0, 12.0, 2.0, 3.0, 9.0, 10.0, 13.0, 2.0, 3.0, 9.0, 10.0, 14.0, 2.0, 3.0, 9.0, 11.0, 12.0, 2.0, 3.0, 9.0, 11.0, 13.0, 2.0, 3.0, 9.0, 11.0, 14.0, 2.0, 3.0, 9.0, 12.0, 13.0, 2.0, 3.0, 9.0, 12.0, 14.0, 2.0, 3.0, 9.0, 13.0, 14.0, 2.0, 3.0, 10.0, 11.0, 12.0, 2.0, 3.0, 10.0, 11.0, 13.0, 2.0, 3.0, 10.0, 11.0, 14.0, 2.0, 3.0, 10.0, 12.0, 13.0, 2.0, 3.0, 10.0, 12.0, 14.0, 2.0, 3.0, 10.0, 13.0, 14.0, 2.0, 3.0, 11.0, 12.0, 13.0, 2.0, 3.0, 11.0, 12.0, 14.0, 2.0, 3.0, 11.0, 13.0, 14.0, 2.0, 3.0, 12.0, 13.0, 14.0, 2.0, 4.0, 5.0, 6.0, 7.0, 2.0, 4.0, 5.0, 6.0, 8.0, 2.0, 4.0, 5.0, 6.0, 9.0, 2.0, 4.0, 5.0, 6.0, 10.0, 2.0, 4.0, 5.0, 6.0, 11.0, 2.0, 4.0, 5.0, 6.0, 12.0, 2.0, 4.0, 5.0, 6.0, 13.0, 2.0, 4.0, 5.0, 6.0, 14.0, 2.0, 4.0, 5.0, 7.0, 8.0, 2.0, 4.0, 5.0, 7.0, 9.0, 2.0, 4.0, 5.0, 7.0, 10.0, 2.0, 4.0, 5.0, 7.0, 11.0, 2.0, 4.0, 5.0, 7.0, 12.0, 2.0, 4.0, 5.0, 7.0, 13.0, 2.0, 4.0, 5.0, 7.0, 14.0, 2.0, 4.0, 5.0, 8.0, 9.0, 2.0, 4.0, 5.0, 8.0, 10.0, 2.0, 4.0, 5.0, 8.0, 11.0, 2.0, 4.0, 5.0, 8.0, 12.0, 2.0, 4.0, 5.0, 8.0, 13.0, 2.0, 4.0, 5.0, 8.0, 14.0, 2.0, 4.0, 5.0, 9.0, 10.0, 2.0, 4.0, 5.0, 9.0, 11.0, 2.0, 4.0, 5.0, 9.0, 12.0, 2.0, 4.0, 5.0, 9.0, 13.0, 2.0, 4.0, 5.0, 9.0, 14.0, 2.0, 4.0, 5.0, 10.0, 11.0, 2.0, 4.0, 5.0, 10.0, 12.0, 2.0, 4.0, 5.0, 10.0, 13.0, 2.0, 4.0, 5.0, 10.0, 14.0, 2.0, 4.0, 5.0, 11.0, 12.0, 2.0, 4.0, 5.0, 11.0, 13.0, 2.0, 4.0, 5.0, 11.0, 14.0, 2.0, 4.0, 5.0, 12.0, 13.0, 2.0, 4.0, 5.0, 12.0, 14.0, 2.0, 4.0, 5.0, 13.0, 14.0, 2.0, 4.0, 6.0, 7.0, 8.0, 2.0, 4.0, 6.0, 7.0, 9.0, 2.0, 4.0, 6.0, 7.0, 10.0, 2.0, 4.0, 6.0, 7.0, 11.0, 2.0, 4.0, 6.0, 7.0, 12.0, 2.0, 4.0, 6.0, 7.0, 13.0, 2.0, 4.0, 6.0, 7.0, 14.0, 2.0, 4.0, 6.0, 8.0, 9.0, 2.0, 4.0, 6.0, 8.0, 10.0, 2.0, 4.0, 6.0, 8.0, 11.0, 2.0, 4.0, 6.0, 8.0, 12.0, 2.0, 4.0, 6.0, 8.0, 13.0, 2.0, 4.0, 6.0, 8.0, 14.0, 2.0, 4.0, 6.0, 9.0, 10.0, 2.0, 4.0, 6.0, 9.0, 11.0, 2.0, 4.0, 6.0, 9.0, 12.0, 2.0, 4.0, 6.0, 9.0, 13.0, 2.0, 4.0, 6.0, 9.0, 14.0, 2.0, 4.0, 6.0, 10.0, 11.0, 2.0, 4.0, 6.0, 10.0, 12.0, 2.0, 4.0, 6.0, 10.0, 13.0, 2.0, 4.0, 6.0, 10.0, 14.0, 2.0, 4.0, 6.0, 11.0, 12.0, 2.0, 4.0, 6.0, 11.0, 13.0, 2.0, 4.0, 6.0, 11.0, 14.0, 2.0, 4.0, 6.0, 12.0, 13.0, 2.0, 4.0, 6.0, 12.0, 14.0, 2.0, 4.0, 6.0, 13.0, 14.0, 2.0, 4.0, 7.0, 8.0, 9.0, 2.0, 4.0, 7.0, 8.0, 10.0, 2.0, 4.0, 7.0, 8.0, 11.0, 2.0, 4.0, 7.0, 8.0, 12.0, 2.0, 4.0, 7.0, 8.0, 13.0, 2.0, 4.0, 7.0, 8.0, 14.0, 2.0, 4.0, 7.0, 9.0, 10.0, 2.0, 4.0, 7.0, 9.0, 11.0, 2.0, 4.0, 7.0, 9.0, 12.0, 2.0, 4.0, 7.0, 9.0, 13.0, 2.0, 4.0, 7.0, 9.0, 14.0, 2.0, 4.0, 7.0, 10.0, 11.0, 2.0, 4.0, 7.0, 10.0, 12.0, 2.0, 4.0, 7.0, 10.0, 13.0, 2.0, 4.0, 7.0, 10.0, 14.0, 2.0, 4.0, 7.0, 11.0, 12.0, 2.0, 4.0, 7.0, 11.0, 13.0, 2.0, 4.0, 7.0, 11.0, 14.0, 2.0, 4.0, 7.0, 12.0, 13.0, 2.0, 4.0, 7.0, 12.0, 14.0, 2.0, 4.0, 7.0, 13.0, 14.0, 2.0, 4.0, 8.0, 9.0, 10.0, 2.0, 4.0, 8.0, 9.0, 11.0, 2.0, 4.0, 8.0, 9.0, 12.0, 2.0, 4.0, 8.0, 9.0, 13.0, 2.0, 4.0, 8.0, 9.0, 14.0, 2.0, 4.0, 8.0, 10.0, 11.0, 2.0, 4.0, 8.0, 10.0, 12.0, 2.0, 4.0, 8.0, 10.0, 13.0, 2.0, 4.0, 8.0, 10.0, 14.0, 2.0, 4.0, 8.0, 11.0, 12.0, 2.0, 4.0, 8.0, 11.0, 13.0, 2.0, 4.0, 8.0, 11.0, 14.0, 2.0, 4.0, 8.0, 12.0, 13.0, 2.0, 4.0, 8.0, 12.0, 14.0, 2.0, 4.0, 8.0, 13.0, 14.0, 2.0, 4.0, 9.0, 10.0, 11.0, 2.0, 4.0, 9.0, 10.0, 12.0, 2.0, 4.0, 9.0, 10.0, 13.0, 2.0, 4.0, 9.0, 10.0, 14.0, 2.0, 4.0, 9.0, 11.0, 12.0, 2.0, 4.0, 9.0, 11.0, 13.0, 2.0, 4.0, 9.0, 11.0, 14.0, 2.0, 4.0, 9.0, 12.0, 13.0, 2.0, 4.0, 9.0, 12.0, 14.0, 2.0, 4.0, 9.0, 13.0, 14.0, 2.0, 4.0, 10.0, 11.0, 12.0, 2.0, 4.0, 10.0, 11.0, 13.0, 2.0, 4.0, 10.0, 11.0, 14.0, 2.0, 4.0, 10.0, 12.0, 13.0, 2.0, 4.0, 10.0, 12.0, 14.0, 2.0, 4.0, 10.0, 13.0, 14.0, 2.0, 4.0, 11.0, 12.0, 13.0, 2.0, 4.0, 11.0, 12.0, 14.0, 2.0, 4.0, 11.0, 13.0, 14.0, 2.0, 4.0, 12.0, 13.0, 14.0, 2.0, 5.0, 6.0, 7.0, 8.0, 2.0, 5.0, 6.0, 7.0, 9.0, 2.0, 5.0, 6.0, 7.0, 10.0, 2.0, 5.0, 6.0, 7.0, 11.0, 2.0, 5.0, 6.0, 7.0, 12.0, 2.0, 5.0, 6.0, 7.0, 13.0, 2.0, 5.0, 6.0, 7.0, 14.0, 2.0, 5.0, 6.0, 8.0, 9.0, 2.0, 5.0, 6.0, 8.0, 10.0, 2.0, 5.0, 6.0, 8.0, 11.0, 2.0, 5.0, 6.0, 8.0, 12.0, 2.0, 5.0, 6.0, 8.0, 13.0, 2.0, 5.0, 6.0, 8.0, 14.0, 2.0, 5.0, 6.0, 9.0, 10.0, 2.0, 5.0, 6.0, 9.0, 11.0, 2.0, 5.0, 6.0, 9.0, 12.0, 2.0, 5.0, 6.0, 9.0, 13.0, 2.0, 5.0, 6.0, 9.0, 14.0, 2.0, 5.0, 6.0, 10.0, 11.0, 2.0, 5.0, 6.0, 10.0, 12.0, 2.0, 5.0, 6.0, 10.0, 13.0, 2.0, 5.0, 6.0, 10.0, 14.0, 2.0, 5.0, 6.0, 11.0, 12.0, 2.0, 5.0, 6.0, 11.0, 13.0, 2.0, 5.0, 6.0, 11.0, 14.0, 2.0, 5.0, 6.0, 12.0, 13.0, 2.0, 5.0, 6.0, 12.0, 14.0, 2.0, 5.0, 6.0, 13.0, 14.0, 2.0, 5.0, 7.0, 8.0, 9.0, 2.0, 5.0, 7.0, 8.0, 10.0, 2.0, 5.0, 7.0, 8.0, 11.0, 2.0, 5.0, 7.0, 8.0, 12.0, 2.0, 5.0, 7.0, 8.0, 13.0, 2.0, 5.0, 7.0, 8.0, 14.0, 2.0, 5.0, 7.0, 9.0, 10.0, 2.0, 5.0, 7.0, 9.0, 11.0, 2.0, 5.0, 7.0, 9.0, 12.0, 2.0, 5.0, 7.0, 9.0, 13.0, 2.0, 5.0, 7.0, 9.0, 14.0, 2.0, 5.0, 7.0, 10.0, 11.0, 2.0, 5.0, 7.0, 10.0, 12.0, 2.0, 5.0, 7.0, 10.0, 13.0, 2.0, 5.0, 7.0, 10.0, 14.0, 2.0, 5.0, 7.0, 11.0, 12.0, 2.0, 5.0, 7.0, 11.0, 13.0, 2.0, 5.0, 7.0, 11.0, 14.0, 2.0, 5.0, 7.0, 12.0, 13.0, 2.0, 5.0, 7.0, 12.0, 14.0, 2.0, 5.0, 7.0, 13.0, 14.0, 2.0, 5.0, 8.0, 9.0, 10.0, 2.0, 5.0, 8.0, 9.0, 11.0, 2.0, 5.0, 8.0, 9.0, 12.0, 2.0, 5.0, 8.0, 9.0, 13.0, 2.0, 5.0, 8.0, 9.0, 14.0, 2.0, 5.0, 8.0, 10.0, 11.0, 2.0, 5.0, 8.0, 10.0, 12.0, 2.0, 5.0, 8.0, 10.0, 13.0, 2.0, 5.0, 8.0, 10.0, 14.0, 2.0, 5.0, 8.0, 11.0, 12.0, 2.0, 5.0, 8.0, 11.0, 13.0, 2.0, 5.0, 8.0, 11.0, 14.0, 2.0, 5.0, 8.0, 12.0, 13.0, 2.0, 5.0, 8.0, 12.0, 14.0, 2.0, 5.0, 8.0, 13.0, 14.0, 2.0, 5.0, 9.0, 10.0, 11.0, 2.0, 5.0, 9.0, 10.0, 12.0, 2.0, 5.0, 9.0, 10.0, 13.0, 2.0, 5.0, 9.0, 10.0, 14.0, 2.0, 5.0, 9.0, 11.0, 12.0, 2.0, 5.0, 9.0, 11.0, 13.0, 2.0, 5.0, 9.0, 11.0, 14.0, 2.0, 5.0, 9.0, 12.0, 13.0, 2.0, 5.0, 9.0, 12.0, 14.0, 2.0, 5.0, 9.0, 13.0, 14.0, 2.0, 5.0, 10.0, 11.0, 12.0, 2.0, 5.0, 10.0, 11.0, 13.0, 2.0, 5.0, 10.0, 11.0, 14.0, 2.0, 5.0, 10.0, 12.0, 13.0, 2.0, 5.0, 10.0, 12.0, 14.0, 2.0, 5.0, 10.0, 13.0, 14.0, 2.0, 5.0, 11.0, 12.0, 13.0, 2.0, 5.0, 11.0, 12.0, 14.0, 2.0, 5.0, 11.0, 13.0, 14.0, 2.0, 5.0, 12.0, 13.0, 14.0, 2.0, 6.0, 7.0, 8.0, 9.0, 2.0, 6.0, 7.0, 8.0, 10.0, 2.0, 6.0, 7.0, 8.0, 11.0, 2.0, 6.0, 7.0, 8.0, 12.0, 2.0, 6.0, 7.0, 8.0, 13.0, 2.0, 6.0, 7.0, 8.0, 14.0, 2.0, 6.0, 7.0, 9.0, 10.0, 2.0, 6.0, 7.0, 9.0, 11.0, 2.0, 6.0, 7.0, 9.0, 12.0, 2.0, 6.0, 7.0, 9.0, 13.0, 2.0, 6.0, 7.0, 9.0, 14.0, 2.0, 6.0, 7.0, 10.0, 11.0, 2.0, 6.0, 7.0, 10.0, 12.0, 2.0, 6.0, 7.0, 10.0, 13.0, 2.0, 6.0, 7.0, 10.0, 14.0, 2.0, 6.0, 7.0, 11.0, 12.0, 2.0, 6.0, 7.0, 11.0, 13.0, 2.0, 6.0, 7.0, 11.0, 14.0, 2.0, 6.0, 7.0, 12.0, 13.0, 2.0, 6.0, 7.0, 12.0, 14.0, 2.0, 6.0, 7.0, 13.0, 14.0, 2.0, 6.0, 8.0, 9.0, 10.0, 2.0, 6.0, 8.0, 9.0, 11.0, 2.0, 6.0, 8.0, 9.0, 12.0, 2.0, 6.0, 8.0, 9.0, 13.0, 2.0, 6.0, 8.0, 9.0, 14.0, 2.0, 6.0, 8.0, 10.0, 11.0, 2.0, 6.0, 8.0, 10.0, 12.0, 2.0, 6.0, 8.0, 10.0, 13.0, 2.0, 6.0, 8.0, 10.0, 14.0, 2.0, 6.0, 8.0, 11.0, 12.0, 2.0, 6.0, 8.0, 11.0, 13.0, 2.0, 6.0, 8.0, 11.0, 14.0, 2.0, 6.0, 8.0, 12.0, 13.0, 2.0, 6.0, 8.0, 12.0, 14.0, 2.0, 6.0, 8.0, 13.0, 14.0, 2.0, 6.0, 9.0, 10.0, 11.0, 2.0, 6.0, 9.0, 10.0, 12.0, 2.0, 6.0, 9.0, 10.0, 13.0, 2.0, 6.0, 9.0, 10.0, 14.0, 2.0, 6.0, 9.0, 11.0, 12.0, 2.0, 6.0, 9.0, 11.0, 13.0, 2.0, 6.0, 9.0, 11.0, 14.0, 2.0, 6.0, 9.0, 12.0, 13.0, 2.0, 6.0, 9.0, 12.0, 14.0, 2.0, 6.0, 9.0, 13.0, 14.0, 2.0, 6.0, 10.0, 11.0, 12.0, 2.0, 6.0, 10.0, 11.0, 13.0, 2.0, 6.0, 10.0, 11.0, 14.0, 2.0, 6.0, 10.0, 12.0, 13.0, 2.0, 6.0, 10.0, 12.0, 14.0, 2.0, 6.0, 10.0, 13.0, 14.0, 2.0, 6.0, 11.0, 12.0, 13.0, 2.0, 6.0, 11.0, 12.0, 14.0, 2.0, 6.0, 11.0, 13.0, 14.0, 2.0, 6.0, 12.0, 13.0, 14.0, 2.0, 7.0, 8.0, 9.0, 10.0, 2.0, 7.0, 8.0, 9.0, 11.0, 2.0, 7.0, 8.0, 9.0, 12.0, 2.0, 7.0, 8.0, 9.0, 13.0, 2.0, 7.0, 8.0, 9.0, 14.0, 2.0, 7.0, 8.0, 10.0, 11.0, 2.0, 7.0, 8.0, 10.0, 12.0, 2.0, 7.0, 8.0, 10.0, 13.0, 2.0, 7.0, 8.0, 10.0, 14.0, 2.0, 7.0, 8.0, 11.0, 12.0, 2.0, 7.0, 8.0, 11.0, 13.0, 2.0, 7.0, 8.0, 11.0, 14.0, 2.0, 7.0, 8.0, 12.0, 13.0, 2.0, 7.0, 8.0, 12.0, 14.0, 2.0, 7.0, 8.0, 13.0, 14.0, 2.0, 7.0, 9.0, 10.0, 11.0, 2.0, 7.0, 9.0, 10.0, 12.0, 2.0, 7.0, 9.0, 10.0, 13.0, 2.0, 7.0, 9.0, 10.0, 14.0, 2.0, 7.0, 9.0, 11.0, 12.0, 2.0, 7.0, 9.0, 11.0, 13.0, 2.0, 7.0, 9.0, 11.0, 14.0, 2.0, 7.0, 9.0, 12.0, 13.0, 2.0, 7.0, 9.0, 12.0, 14.0, 2.0, 7.0, 9.0, 13.0, 14.0, 2.0, 7.0, 10.0, 11.0, 12.0, 2.0, 7.0, 10.0, 11.0, 13.0, 2.0, 7.0, 10.0, 11.0, 14.0, 2.0, 7.0, 10.0, 12.0, 13.0, 2.0, 7.0, 10.0, 12.0, 14.0, 2.0, 7.0, 10.0, 13.0, 14.0, 2.0, 7.0, 11.0, 12.0, 13.0, 2.0, 7.0, 11.0, 12.0, 14.0, 2.0, 7.0, 11.0, 13.0, 14.0, 2.0, 7.0, 12.0, 13.0, 14.0, 2.0, 8.0, 9.0, 10.0, 11.0, 2.0, 8.0, 9.0, 10.0, 12.0, 2.0, 8.0, 9.0, 10.0, 13.0, 2.0, 8.0, 9.0, 10.0, 14.0, 2.0, 8.0, 9.0, 11.0, 12.0, 2.0, 8.0, 9.0, 11.0, 13.0, 2.0, 8.0, 9.0, 11.0, 14.0, 2.0, 8.0, 9.0, 12.0, 13.0, 2.0, 8.0, 9.0, 12.0, 14.0, 2.0, 8.0, 9.0, 13.0, 14.0, 2.0, 8.0, 10.0, 11.0, 12.0, 2.0, 8.0, 10.0, 11.0, 13.0, 2.0, 8.0, 10.0, 11.0, 14.0, 2.0, 8.0, 10.0, 12.0, 13.0, 2.0, 8.0, 10.0, 12.0, 14.0, 2.0, 8.0, 10.0, 13.0, 14.0, 2.0, 8.0, 11.0, 12.0, 13.0, 2.0, 8.0, 11.0, 12.0, 14.0, 2.0, 8.0, 11.0, 13.0, 14.0, 2.0, 8.0, 12.0, 13.0, 14.0, 2.0, 9.0, 10.0, 11.0, 12.0, 2.0, 9.0, 10.0, 11.0, 13.0, 2.0, 9.0, 10.0, 11.0, 14.0, 2.0, 9.0, 10.0, 12.0, 13.0, 2.0, 9.0, 10.0, 12.0, 14.0, 2.0, 9.0, 10.0, 13.0, 14.0, 2.0, 9.0, 11.0, 12.0, 13.0, 2.0, 9.0, 11.0, 12.0, 14.0, 2.0, 9.0, 11.0, 13.0, 14.0, 2.0, 9.0, 12.0, 13.0, 14.0, 2.0, 10.0, 11.0, 12.0, 13.0, 2.0, 10.0, 11.0, 12.0, 14.0, 2.0, 10.0, 11.0, 13.0, 14.0, 2.0, 10.0, 12.0, 13.0, 14.0, 2.0, 11.0, 12.0, 13.0, 14.0, 3.0, 4.0, 5.0, 6.0, 7.0, 3.0, 4.0, 5.0, 6.0, 8.0, 3.0, 4.0, 5.0, 6.0, 9.0, 3.0, 4.0, 5.0, 6.0, 10.0, 3.0, 4.0, 5.0, 6.0, 11.0, 3.0, 4.0, 5.0, 6.0, 12.0, 3.0, 4.0, 5.0, 6.0, 13.0, 3.0, 4.0, 5.0, 6.0, 14.0, 3.0, 4.0, 5.0, 7.0, 8.0, 3.0, 4.0, 5.0, 7.0, 9.0, 3.0, 4.0, 5.0, 7.0, 10.0, 3.0, 4.0, 5.0, 7.0, 11.0, 3.0, 4.0, 5.0, 7.0, 12.0, 3.0, 4.0, 5.0, 7.0, 13.0, 3.0, 4.0, 5.0, 7.0, 14.0, 3.0, 4.0, 5.0, 8.0, 9.0, 3.0, 4.0, 5.0, 8.0, 10.0, 3.0, 4.0, 5.0, 8.0, 11.0, 3.0, 4.0, 5.0, 8.0, 12.0, 3.0, 4.0, 5.0, 8.0, 13.0, 3.0, 4.0, 5.0, 8.0, 14.0, 3.0, 4.0, 5.0, 9.0, 10.0, 3.0, 4.0, 5.0, 9.0, 11.0, 3.0, 4.0, 5.0, 9.0, 12.0, 3.0, 4.0, 5.0, 9.0, 13.0, 3.0, 4.0, 5.0, 9.0, 14.0, 3.0, 4.0, 5.0, 10.0, 11.0, 3.0, 4.0, 5.0, 10.0, 12.0, 3.0, 4.0, 5.0, 10.0, 13.0, 3.0, 4.0, 5.0, 10.0, 14.0, 3.0, 4.0, 5.0, 11.0, 12.0, 3.0, 4.0, 5.0, 11.0, 13.0, 3.0, 4.0, 5.0, 11.0, 14.0, 3.0, 4.0, 5.0, 12.0, 13.0, 3.0, 4.0, 5.0, 12.0, 14.0, 3.0, 4.0, 5.0, 13.0, 14.0, 3.0, 4.0, 6.0, 7.0, 8.0, 3.0, 4.0, 6.0, 7.0, 9.0, 3.0, 4.0, 6.0, 7.0, 10.0, 3.0, 4.0, 6.0, 7.0, 11.0, 3.0, 4.0, 6.0, 7.0, 12.0, 3.0, 4.0, 6.0, 7.0, 13.0, 3.0, 4.0, 6.0, 7.0, 14.0, 3.0, 4.0, 6.0, 8.0, 9.0, 3.0, 4.0, 6.0, 8.0, 10.0, 3.0, 4.0, 6.0, 8.0, 11.0, 3.0, 4.0, 6.0, 8.0, 12.0, 3.0, 4.0, 6.0, 8.0, 13.0, 3.0, 4.0, 6.0, 8.0, 14.0, 3.0, 4.0, 6.0, 9.0, 10.0, 3.0, 4.0, 6.0, 9.0, 11.0, 3.0, 4.0, 6.0, 9.0, 12.0, 3.0, 4.0, 6.0, 9.0, 13.0, 3.0, 4.0, 6.0, 9.0, 14.0, 3.0, 4.0, 6.0, 10.0, 11.0, 3.0, 4.0, 6.0, 10.0, 12.0, 3.0, 4.0, 6.0, 10.0, 13.0, 3.0, 4.0, 6.0, 10.0, 14.0, 3.0, 4.0, 6.0, 11.0, 12.0, 3.0, 4.0, 6.0, 11.0, 13.0, 3.0, 4.0, 6.0, 11.0, 14.0, 3.0, 4.0, 6.0, 12.0, 13.0, 3.0, 4.0, 6.0, 12.0, 14.0, 3.0, 4.0, 6.0, 13.0, 14.0, 3.0, 4.0, 7.0, 8.0, 9.0, 3.0, 4.0, 7.0, 8.0, 10.0, 3.0, 4.0, 7.0, 8.0, 11.0, 3.0, 4.0, 7.0, 8.0, 12.0, 3.0, 4.0, 7.0, 8.0, 13.0, 3.0, 4.0, 7.0, 8.0, 14.0, 3.0, 4.0, 7.0, 9.0, 10.0, 3.0, 4.0, 7.0, 9.0, 11.0, 3.0, 4.0, 7.0, 9.0, 12.0, 3.0, 4.0, 7.0, 9.0, 13.0, 3.0, 4.0, 7.0, 9.0, 14.0, 3.0, 4.0, 7.0, 10.0, 11.0, 3.0, 4.0, 7.0, 10.0, 12.0, 3.0, 4.0, 7.0, 10.0, 13.0, 3.0, 4.0, 7.0, 10.0, 14.0, 3.0, 4.0, 7.0, 11.0, 12.0, 3.0, 4.0, 7.0, 11.0, 13.0, 3.0, 4.0, 7.0, 11.0, 14.0, 3.0, 4.0, 7.0, 12.0, 13.0, 3.0, 4.0, 7.0, 12.0, 14.0, 3.0, 4.0, 7.0, 13.0, 14.0, 3.0, 4.0, 8.0, 9.0, 10.0, 3.0, 4.0, 8.0, 9.0, 11.0, 3.0, 4.0, 8.0, 9.0, 12.0, 3.0, 4.0, 8.0, 9.0, 13.0, 3.0, 4.0, 8.0, 9.0, 14.0, 3.0, 4.0, 8.0, 10.0, 11.0, 3.0, 4.0, 8.0, 10.0, 12.0, 3.0, 4.0, 8.0, 10.0, 13.0, 3.0, 4.0, 8.0, 10.0, 14.0, 3.0, 4.0, 8.0, 11.0, 12.0, 3.0, 4.0, 8.0, 11.0, 13.0, 3.0, 4.0, 8.0, 11.0, 14.0, 3.0, 4.0, 8.0, 12.0, 13.0, 3.0, 4.0, 8.0, 12.0, 14.0, 3.0, 4.0, 8.0, 13.0, 14.0, 3.0, 4.0, 9.0, 10.0, 11.0, 3.0, 4.0, 9.0, 10.0, 12.0, 3.0, 4.0, 9.0, 10.0, 13.0, 3.0, 4.0, 9.0, 10.0, 14.0, 3.0, 4.0, 9.0, 11.0, 12.0, 3.0, 4.0, 9.0, 11.0, 13.0, 3.0, 4.0, 9.0, 11.0, 14.0, 3.0, 4.0, 9.0, 12.0, 13.0, 3.0, 4.0, 9.0, 12.0, 14.0, 3.0, 4.0, 9.0, 13.0, 14.0, 3.0, 4.0, 10.0, 11.0, 12.0, 3.0, 4.0, 10.0, 11.0, 13.0, 3.0, 4.0, 10.0, 11.0, 14.0, 3.0, 4.0, 10.0, 12.0, 13.0, 3.0, 4.0, 10.0, 12.0, 14.0, 3.0, 4.0, 10.0, 13.0, 14.0, 3.0, 4.0, 11.0, 12.0, 13.0, 3.0, 4.0, 11.0, 12.0, 14.0, 3.0, 4.0, 11.0, 13.0, 14.0, 3.0, 4.0, 12.0, 13.0, 14.0, 3.0, 5.0, 6.0, 7.0, 8.0, 3.0, 5.0, 6.0, 7.0, 9.0, 3.0, 5.0, 6.0, 7.0, 10.0, 3.0, 5.0, 6.0, 7.0, 11.0, 3.0, 5.0, 6.0, 7.0, 12.0, 3.0, 5.0, 6.0, 7.0, 13.0, 3.0, 5.0, 6.0, 7.0, 14.0, 3.0, 5.0, 6.0, 8.0, 9.0, 3.0, 5.0, 6.0, 8.0, 10.0, 3.0, 5.0, 6.0, 8.0, 11.0, 3.0, 5.0, 6.0, 8.0, 12.0, 3.0, 5.0, 6.0, 8.0, 13.0, 3.0, 5.0, 6.0, 8.0, 14.0, 3.0, 5.0, 6.0, 9.0, 10.0, 3.0, 5.0, 6.0, 9.0, 11.0, 3.0, 5.0, 6.0, 9.0, 12.0, 3.0, 5.0, 6.0, 9.0, 13.0, 3.0, 5.0, 6.0, 9.0, 14.0, 3.0, 5.0, 6.0, 10.0, 11.0, 3.0, 5.0, 6.0, 10.0, 12.0, 3.0, 5.0, 6.0, 10.0, 13.0, 3.0, 5.0, 6.0, 10.0, 14.0, 3.0, 5.0, 6.0, 11.0, 12.0, 3.0, 5.0, 6.0, 11.0, 13.0, 3.0, 5.0, 6.0, 11.0, 14.0, 3.0, 5.0, 6.0, 12.0, 13.0, 3.0, 5.0, 6.0, 12.0, 14.0, 3.0, 5.0, 6.0, 13.0, 14.0, 3.0, 5.0, 7.0, 8.0, 9.0, 3.0, 5.0, 7.0, 8.0, 10.0, 3.0, 5.0, 7.0, 8.0, 11.0, 3.0, 5.0, 7.0, 8.0, 12.0, 3.0, 5.0, 7.0, 8.0, 13.0, 3.0, 5.0, 7.0, 8.0, 14.0, 3.0, 5.0, 7.0, 9.0, 10.0, 3.0, 5.0, 7.0, 9.0, 11.0, 3.0, 5.0, 7.0, 9.0, 12.0, 3.0, 5.0, 7.0, 9.0, 13.0, 3.0, 5.0, 7.0, 9.0, 14.0, 3.0, 5.0, 7.0, 10.0, 11.0, 3.0, 5.0, 7.0, 10.0, 12.0, 3.0, 5.0, 7.0, 10.0, 13.0, 3.0, 5.0, 7.0, 10.0, 14.0, 3.0, 5.0, 7.0, 11.0, 12.0, 3.0, 5.0, 7.0, 11.0, 13.0, 3.0, 5.0, 7.0, 11.0, 14.0, 3.0, 5.0, 7.0, 12.0, 13.0, 3.0, 5.0, 7.0, 12.0, 14.0, 3.0, 5.0, 7.0, 13.0, 14.0, 3.0, 5.0, 8.0, 9.0, 10.0, 3.0, 5.0, 8.0, 9.0, 11.0, 3.0, 5.0, 8.0, 9.0, 12.0, 3.0, 5.0, 8.0, 9.0, 13.0, 3.0, 5.0, 8.0, 9.0, 14.0, 3.0, 5.0, 8.0, 10.0, 11.0, 3.0, 5.0, 8.0, 10.0, 12.0, 3.0, 5.0, 8.0, 10.0, 13.0, 3.0, 5.0, 8.0, 10.0, 14.0, 3.0, 5.0, 8.0, 11.0, 12.0, 3.0, 5.0, 8.0, 11.0, 13.0, 3.0, 5.0, 8.0, 11.0, 14.0, 3.0, 5.0, 8.0, 12.0, 13.0, 3.0, 5.0, 8.0, 12.0, 14.0, 3.0, 5.0, 8.0, 13.0, 14.0, 3.0, 5.0, 9.0, 10.0, 11.0, 3.0, 5.0, 9.0, 10.0, 12.0, 3.0, 5.0, 9.0, 10.0, 13.0, 3.0, 5.0, 9.0, 10.0, 14.0, 3.0, 5.0, 9.0, 11.0, 12.0, 3.0, 5.0, 9.0, 11.0, 13.0, 3.0, 5.0, 9.0, 11.0, 14.0, 3.0, 5.0, 9.0, 12.0, 13.0, 3.0, 5.0, 9.0, 12.0, 14.0, 3.0, 5.0, 9.0, 13.0, 14.0, 3.0, 5.0, 10.0, 11.0, 12.0, 3.0, 5.0, 10.0, 11.0, 13.0, 3.0, 5.0, 10.0, 11.0, 14.0, 3.0, 5.0, 10.0, 12.0, 13.0, 3.0, 5.0, 10.0, 12.0, 14.0, 3.0, 5.0, 10.0, 13.0, 14.0, 3.0, 5.0, 11.0, 12.0, 13.0, 3.0, 5.0, 11.0, 12.0, 14.0, 3.0, 5.0, 11.0, 13.0, 14.0, 3.0, 5.0, 12.0, 13.0, 14.0, 3.0, 6.0, 7.0, 8.0, 9.0, 3.0, 6.0, 7.0, 8.0, 10.0, 3.0, 6.0, 7.0, 8.0, 11.0, 3.0, 6.0, 7.0, 8.0, 12.0, 3.0, 6.0, 7.0, 8.0, 13.0, 3.0, 6.0, 7.0, 8.0, 14.0, 3.0, 6.0, 7.0, 9.0, 10.0, 3.0, 6.0, 7.0, 9.0, 11.0, 3.0, 6.0, 7.0, 9.0, 12.0, 3.0, 6.0, 7.0, 9.0, 13.0, 3.0, 6.0, 7.0, 9.0, 14.0, 3.0, 6.0, 7.0, 10.0, 11.0, 3.0, 6.0, 7.0, 10.0, 12.0, 3.0, 6.0, 7.0, 10.0, 13.0, 3.0, 6.0, 7.0, 10.0, 14.0, 3.0, 6.0, 7.0, 11.0, 12.0, 3.0, 6.0, 7.0, 11.0, 13.0, 3.0, 6.0, 7.0, 11.0, 14.0, 3.0, 6.0, 7.0, 12.0, 13.0, 3.0, 6.0, 7.0, 12.0, 14.0, 3.0, 6.0, 7.0, 13.0, 14.0, 3.0, 6.0, 8.0, 9.0, 10.0, 3.0, 6.0, 8.0, 9.0, 11.0, 3.0, 6.0, 8.0, 9.0, 12.0, 3.0, 6.0, 8.0, 9.0, 13.0, 3.0, 6.0, 8.0, 9.0, 14.0, 3.0, 6.0, 8.0, 10.0, 11.0, 3.0, 6.0, 8.0, 10.0, 12.0, 3.0, 6.0, 8.0, 10.0, 13.0, 3.0, 6.0, 8.0, 10.0, 14.0, 3.0, 6.0, 8.0, 11.0, 12.0, 3.0, 6.0, 8.0, 11.0, 13.0, 3.0, 6.0, 8.0, 11.0, 14.0, 3.0, 6.0, 8.0, 12.0, 13.0, 3.0, 6.0, 8.0, 12.0, 14.0, 3.0, 6.0, 8.0, 13.0, 14.0, 3.0, 6.0, 9.0, 10.0, 11.0, 3.0, 6.0, 9.0, 10.0, 12.0, 3.0, 6.0, 9.0, 10.0, 13.0, 3.0, 6.0, 9.0, 10.0, 14.0, 3.0, 6.0, 9.0, 11.0, 12.0, 3.0, 6.0, 9.0, 11.0, 13.0, 3.0, 6.0, 9.0, 11.0, 14.0, 3.0, 6.0, 9.0, 12.0, 13.0, 3.0, 6.0, 9.0, 12.0, 14.0, 3.0, 6.0, 9.0, 13.0, 14.0, 3.0, 6.0, 10.0, 11.0, 12.0, 3.0, 6.0, 10.0, 11.0, 13.0, 3.0, 6.0, 10.0, 11.0, 14.0, 3.0, 6.0, 10.0, 12.0, 13.0, 3.0, 6.0, 10.0, 12.0, 14.0, 3.0, 6.0, 10.0, 13.0, 14.0, 3.0, 6.0, 11.0, 12.0, 13.0, 3.0, 6.0, 11.0, 12.0, 14.0, 3.0, 6.0, 11.0, 13.0, 14.0, 3.0, 6.0, 12.0, 13.0, 14.0, 3.0, 7.0, 8.0, 9.0, 10.0, 3.0, 7.0, 8.0, 9.0, 11.0, 3.0, 7.0, 8.0, 9.0, 12.0, 3.0, 7.0, 8.0, 9.0, 13.0, 3.0, 7.0, 8.0, 9.0, 14.0, 3.0, 7.0, 8.0, 10.0, 11.0, 3.0, 7.0, 8.0, 10.0, 12.0, 3.0, 7.0, 8.0, 10.0, 13.0, 3.0, 7.0, 8.0, 10.0, 14.0, 3.0, 7.0, 8.0, 11.0, 12.0, 3.0, 7.0, 8.0, 11.0, 13.0, 3.0, 7.0, 8.0, 11.0, 14.0, 3.0, 7.0, 8.0, 12.0, 13.0, 3.0, 7.0, 8.0, 12.0, 14.0, 3.0, 7.0, 8.0, 13.0, 14.0, 3.0, 7.0, 9.0, 10.0, 11.0, 3.0, 7.0, 9.0, 10.0, 12.0, 3.0, 7.0, 9.0, 10.0, 13.0, 3.0, 7.0, 9.0, 10.0, 14.0, 3.0, 7.0, 9.0, 11.0, 12.0, 3.0, 7.0, 9.0, 11.0, 13.0, 3.0, 7.0, 9.0, 11.0, 14.0, 3.0, 7.0, 9.0, 12.0, 13.0, 3.0, 7.0, 9.0, 12.0, 14.0, 3.0, 7.0, 9.0, 13.0, 14.0, 3.0, 7.0, 10.0, 11.0, 12.0, 3.0, 7.0, 10.0, 11.0, 13.0, 3.0, 7.0, 10.0, 11.0, 14.0, 3.0, 7.0, 10.0, 12.0, 13.0, 3.0, 7.0, 10.0, 12.0, 14.0, 3.0, 7.0, 10.0, 13.0, 14.0, 3.0, 7.0, 11.0, 12.0, 13.0, 3.0, 7.0, 11.0, 12.0, 14.0, 3.0, 7.0, 11.0, 13.0, 14.0, 3.0, 7.0, 12.0, 13.0, 14.0, 3.0, 8.0, 9.0, 10.0, 11.0, 3.0, 8.0, 9.0, 10.0, 12.0, 3.0, 8.0, 9.0, 10.0, 13.0, 3.0, 8.0, 9.0, 10.0, 14.0, 3.0, 8.0, 9.0, 11.0, 12.0, 3.0, 8.0, 9.0, 11.0, 13.0, 3.0, 8.0, 9.0, 11.0, 14.0, 3.0, 8.0, 9.0, 12.0, 13.0, 3.0, 8.0, 9.0, 12.0, 14.0, 3.0, 8.0, 9.0, 13.0, 14.0, 3.0, 8.0, 10.0, 11.0, 12.0, 3.0, 8.0, 10.0, 11.0, 13.0, 3.0, 8.0, 10.0, 11.0, 14.0, 3.0, 8.0, 10.0, 12.0, 13.0, 3.0, 8.0, 10.0, 12.0, 14.0, 3.0, 8.0, 10.0, 13.0, 14.0, 3.0, 8.0, 11.0, 12.0, 13.0, 3.0, 8.0, 11.0, 12.0, 14.0, 3.0, 8.0, 11.0, 13.0, 14.0, 3.0, 8.0, 12.0, 13.0, 14.0, 3.0, 9.0, 10.0, 11.0, 12.0, 3.0, 9.0, 10.0, 11.0, 13.0, 3.0, 9.0, 10.0, 11.0, 14.0, 3.0, 9.0, 10.0, 12.0, 13.0, 3.0, 9.0, 10.0, 12.0, 14.0, 3.0, 9.0, 10.0, 13.0, 14.0, 3.0, 9.0, 11.0, 12.0, 13.0, 3.0, 9.0, 11.0, 12.0, 14.0, 3.0, 9.0, 11.0, 13.0, 14.0, 3.0, 9.0, 12.0, 13.0, 14.0, 3.0, 10.0, 11.0, 12.0, 13.0, 3.0, 10.0, 11.0, 12.0, 14.0, 3.0, 10.0, 11.0, 13.0, 14.0, 3.0, 10.0, 12.0, 13.0, 14.0, 3.0, 11.0, 12.0, 13.0, 14.0, 4.0, 5.0, 6.0, 7.0, 8.0, 4.0, 5.0, 6.0, 7.0, 9.0, 4.0, 5.0, 6.0, 7.0, 10.0, 4.0, 5.0, 6.0, 7.0, 11.0, 4.0, 5.0, 6.0, 7.0, 12.0, 4.0, 5.0, 6.0, 7.0, 13.0, 4.0, 5.0, 6.0, 7.0, 14.0, 4.0, 5.0, 6.0, 8.0, 9.0, 4.0, 5.0, 6.0, 8.0, 10.0, 4.0, 5.0, 6.0, 8.0, 11.0, 4.0, 5.0, 6.0, 8.0, 12.0, 4.0, 5.0, 6.0, 8.0, 13.0, 4.0, 5.0, 6.0, 8.0, 14.0, 4.0, 5.0, 6.0, 9.0, 10.0, 4.0, 5.0, 6.0, 9.0, 11.0, 4.0, 5.0, 6.0, 9.0, 12.0, 4.0, 5.0, 6.0, 9.0, 13.0, 4.0, 5.0, 6.0, 9.0, 14.0, 4.0, 5.0, 6.0, 10.0, 11.0, 4.0, 5.0, 6.0, 10.0, 12.0, 4.0, 5.0, 6.0, 10.0, 13.0, 4.0, 5.0, 6.0, 10.0, 14.0, 4.0, 5.0, 6.0, 11.0, 12.0, 4.0, 5.0, 6.0, 11.0, 13.0, 4.0, 5.0, 6.0, 11.0, 14.0, 4.0, 5.0, 6.0, 12.0, 13.0, 4.0, 5.0, 6.0, 12.0, 14.0, 4.0, 5.0, 6.0, 13.0, 14.0, 4.0, 5.0, 7.0, 8.0, 9.0, 4.0, 5.0, 7.0, 8.0, 10.0, 4.0, 5.0, 7.0, 8.0, 11.0, 4.0, 5.0, 7.0, 8.0, 12.0, 4.0, 5.0, 7.0, 8.0, 13.0, 4.0, 5.0, 7.0, 8.0, 14.0, 4.0, 5.0, 7.0, 9.0, 10.0, 4.0, 5.0, 7.0, 9.0, 11.0, 4.0, 5.0, 7.0, 9.0, 12.0, 4.0, 5.0, 7.0, 9.0, 13.0, 4.0, 5.0, 7.0, 9.0, 14.0, 4.0, 5.0, 7.0, 10.0, 11.0, 4.0, 5.0, 7.0, 10.0, 12.0, 4.0, 5.0, 7.0, 10.0, 13.0, 4.0, 5.0, 7.0, 10.0, 14.0, 4.0, 5.0, 7.0, 11.0, 12.0, 4.0, 5.0, 7.0, 11.0, 13.0, 4.0, 5.0, 7.0, 11.0, 14.0, 4.0, 5.0, 7.0, 12.0, 13.0, 4.0, 5.0, 7.0, 12.0, 14.0, 4.0, 5.0, 7.0, 13.0, 14.0, 4.0, 5.0, 8.0, 9.0, 10.0, 4.0, 5.0, 8.0, 9.0, 11.0, 4.0, 5.0, 8.0, 9.0, 12.0, 4.0, 5.0, 8.0, 9.0, 13.0, 4.0, 5.0, 8.0, 9.0, 14.0, 4.0, 5.0, 8.0, 10.0, 11.0, 4.0, 5.0, 8.0, 10.0, 12.0, 4.0, 5.0, 8.0, 10.0, 13.0, 4.0, 5.0, 8.0, 10.0, 14.0, 4.0, 5.0, 8.0, 11.0, 12.0, 4.0, 5.0, 8.0, 11.0, 13.0, 4.0, 5.0, 8.0, 11.0, 14.0, 4.0, 5.0, 8.0, 12.0, 13.0, 4.0, 5.0, 8.0, 12.0, 14.0, 4.0, 5.0, 8.0, 13.0, 14.0, 4.0, 5.0, 9.0, 10.0, 11.0, 4.0, 5.0, 9.0, 10.0, 12.0, 4.0, 5.0, 9.0, 10.0, 13.0, 4.0, 5.0, 9.0, 10.0, 14.0, 4.0, 5.0, 9.0, 11.0, 12.0, 4.0, 5.0, 9.0, 11.0, 13.0, 4.0, 5.0, 9.0, 11.0, 14.0, 4.0, 5.0, 9.0, 12.0, 13.0, 4.0, 5.0, 9.0, 12.0, 14.0, 4.0, 5.0, 9.0, 13.0, 14.0, 4.0, 5.0, 10.0, 11.0, 12.0, 4.0, 5.0, 10.0, 11.0, 13.0, 4.0, 5.0, 10.0, 11.0, 14.0, 4.0, 5.0, 10.0, 12.0, 13.0, 4.0, 5.0, 10.0, 12.0, 14.0, 4.0, 5.0, 10.0, 13.0, 14.0, 4.0, 5.0, 11.0, 12.0, 13.0, 4.0, 5.0, 11.0, 12.0, 14.0, 4.0, 5.0, 11.0, 13.0, 14.0, 4.0, 5.0, 12.0, 13.0, 14.0, 4.0, 6.0, 7.0, 8.0, 9.0, 4.0, 6.0, 7.0, 8.0, 10.0, 4.0, 6.0, 7.0, 8.0, 11.0, 4.0, 6.0, 7.0, 8.0, 12.0, 4.0, 6.0, 7.0, 8.0, 13.0, 4.0, 6.0, 7.0, 8.0, 14.0, 4.0, 6.0, 7.0, 9.0, 10.0, 4.0, 6.0, 7.0, 9.0, 11.0, 4.0, 6.0, 7.0, 9.0, 12.0, 4.0, 6.0, 7.0, 9.0, 13.0, 4.0, 6.0, 7.0, 9.0, 14.0, 4.0, 6.0, 7.0, 10.0, 11.0, 4.0, 6.0, 7.0, 10.0, 12.0, 4.0, 6.0, 7.0, 10.0, 13.0, 4.0, 6.0, 7.0, 10.0, 14.0, 4.0, 6.0, 7.0, 11.0, 12.0, 4.0, 6.0, 7.0, 11.0, 13.0, 4.0, 6.0, 7.0, 11.0, 14.0, 4.0, 6.0, 7.0, 12.0, 13.0, 4.0, 6.0, 7.0, 12.0, 14.0, 4.0, 6.0, 7.0, 13.0, 14.0, 4.0, 6.0, 8.0, 9.0, 10.0, 4.0, 6.0, 8.0, 9.0, 11.0, 4.0, 6.0, 8.0, 9.0, 12.0, 4.0, 6.0, 8.0, 9.0, 13.0, 4.0, 6.0, 8.0, 9.0, 14.0, 4.0, 6.0, 8.0, 10.0, 11.0, 4.0, 6.0, 8.0, 10.0, 12.0, 4.0, 6.0, 8.0, 10.0, 13.0, 4.0, 6.0, 8.0, 10.0, 14.0, 4.0, 6.0, 8.0, 11.0, 12.0, 4.0, 6.0, 8.0, 11.0, 13.0, 4.0, 6.0, 8.0, 11.0, 14.0, 4.0, 6.0, 8.0, 12.0, 13.0, 4.0, 6.0, 8.0, 12.0, 14.0, 4.0, 6.0, 8.0, 13.0, 14.0, 4.0, 6.0, 9.0, 10.0, 11.0, 4.0, 6.0, 9.0, 10.0, 12.0, 4.0, 6.0, 9.0, 10.0, 13.0, 4.0, 6.0, 9.0, 10.0, 14.0, 4.0, 6.0, 9.0, 11.0, 12.0, 4.0, 6.0, 9.0, 11.0, 13.0, 4.0, 6.0, 9.0, 11.0, 14.0, 4.0, 6.0, 9.0, 12.0, 13.0, 4.0, 6.0, 9.0, 12.0, 14.0, 4.0, 6.0, 9.0, 13.0, 14.0, 4.0, 6.0, 10.0, 11.0, 12.0, 4.0, 6.0, 10.0, 11.0, 13.0, 4.0, 6.0, 10.0, 11.0, 14.0, 4.0, 6.0, 10.0, 12.0, 13.0, 4.0, 6.0, 10.0, 12.0, 14.0, 4.0, 6.0, 10.0, 13.0, 14.0, 4.0, 6.0, 11.0, 12.0, 13.0, 4.0, 6.0, 11.0, 12.0, 14.0, 4.0, 6.0, 11.0, 13.0, 14.0, 4.0, 6.0, 12.0, 13.0, 14.0, 4.0, 7.0, 8.0, 9.0, 10.0, 4.0, 7.0, 8.0, 9.0, 11.0, 4.0, 7.0, 8.0, 9.0, 12.0, 4.0, 7.0, 8.0, 9.0, 13.0, 4.0, 7.0, 8.0, 9.0, 14.0, 4.0, 7.0, 8.0, 10.0, 11.0, 4.0, 7.0, 8.0, 10.0, 12.0, 4.0, 7.0, 8.0, 10.0, 13.0, 4.0, 7.0, 8.0, 10.0, 14.0, 4.0, 7.0, 8.0, 11.0, 12.0, 4.0, 7.0, 8.0, 11.0, 13.0, 4.0, 7.0, 8.0, 11.0, 14.0, 4.0, 7.0, 8.0, 12.0, 13.0, 4.0, 7.0, 8.0, 12.0, 14.0, 4.0, 7.0, 8.0, 13.0, 14.0, 4.0, 7.0, 9.0, 10.0, 11.0, 4.0, 7.0, 9.0, 10.0, 12.0, 4.0, 7.0, 9.0, 10.0, 13.0, 4.0, 7.0, 9.0, 10.0, 14.0, 4.0, 7.0, 9.0, 11.0, 12.0, 4.0, 7.0, 9.0, 11.0, 13.0, 4.0, 7.0, 9.0, 11.0, 14.0, 4.0, 7.0, 9.0, 12.0, 13.0, 4.0, 7.0, 9.0, 12.0, 14.0, 4.0, 7.0, 9.0, 13.0, 14.0, 4.0, 7.0, 10.0, 11.0, 12.0, 4.0, 7.0, 10.0, 11.0, 13.0, 4.0, 7.0, 10.0, 11.0, 14.0, 4.0, 7.0, 10.0, 12.0, 13.0, 4.0, 7.0, 10.0, 12.0, 14.0, 4.0, 7.0, 10.0, 13.0, 14.0, 4.0, 7.0, 11.0, 12.0, 13.0, 4.0, 7.0, 11.0, 12.0, 14.0, 4.0, 7.0, 11.0, 13.0, 14.0, 4.0, 7.0, 12.0, 13.0, 14.0, 4.0, 8.0, 9.0, 10.0, 11.0, 4.0, 8.0, 9.0, 10.0, 12.0, 4.0, 8.0, 9.0, 10.0, 13.0, 4.0, 8.0, 9.0, 10.0, 14.0, 4.0, 8.0, 9.0, 11.0, 12.0, 4.0, 8.0, 9.0, 11.0, 13.0, 4.0, 8.0, 9.0, 11.0, 14.0, 4.0, 8.0, 9.0, 12.0, 13.0, 4.0, 8.0, 9.0, 12.0, 14.0, 4.0, 8.0, 9.0, 13.0, 14.0, 4.0, 8.0, 10.0, 11.0, 12.0, 4.0, 8.0, 10.0, 11.0, 13.0, 4.0, 8.0, 10.0, 11.0, 14.0, 4.0, 8.0, 10.0, 12.0, 13.0, 4.0, 8.0, 10.0, 12.0, 14.0, 4.0, 8.0, 10.0, 13.0, 14.0, 4.0, 8.0, 11.0, 12.0, 13.0, 4.0, 8.0, 11.0, 12.0, 14.0, 4.0, 8.0, 11.0, 13.0, 14.0, 4.0, 8.0, 12.0, 13.0, 14.0, 4.0, 9.0, 10.0, 11.0, 12.0, 4.0, 9.0, 10.0, 11.0, 13.0, 4.0, 9.0, 10.0, 11.0, 14.0, 4.0, 9.0, 10.0, 12.0, 13.0, 4.0, 9.0, 10.0, 12.0, 14.0, 4.0, 9.0, 10.0, 13.0, 14.0, 4.0, 9.0, 11.0, 12.0, 13.0, 4.0, 9.0, 11.0, 12.0, 14.0, 4.0, 9.0, 11.0, 13.0, 14.0, 4.0, 9.0, 12.0, 13.0, 14.0, 4.0, 10.0, 11.0, 12.0, 13.0, 4.0, 10.0, 11.0, 12.0, 14.0, 4.0, 10.0, 11.0, 13.0, 14.0, 4.0, 10.0, 12.0, 13.0, 14.0, 4.0, 11.0, 12.0, 13.0, 14.0, 5.0, 6.0, 7.0, 8.0, 9.0, 5.0, 6.0, 7.0, 8.0, 10.0, 5.0, 6.0, 7.0, 8.0, 11.0, 5.0, 6.0, 7.0, 8.0, 12.0, 5.0, 6.0, 7.0, 8.0, 13.0, 5.0, 6.0, 7.0, 8.0, 14.0, 5.0, 6.0, 7.0, 9.0, 10.0, 5.0, 6.0, 7.0, 9.0, 11.0, 5.0, 6.0, 7.0, 9.0, 12.0, 5.0, 6.0, 7.0, 9.0, 13.0, 5.0, 6.0, 7.0, 9.0, 14.0, 5.0, 6.0, 7.0, 10.0, 11.0, 5.0, 6.0, 7.0, 10.0, 12.0, 5.0, 6.0, 7.0, 10.0, 13.0, 5.0, 6.0, 7.0, 10.0, 14.0, 5.0, 6.0, 7.0, 11.0, 12.0, 5.0, 6.0, 7.0, 11.0, 13.0, 5.0, 6.0, 7.0, 11.0, 14.0, 5.0, 6.0, 7.0, 12.0, 13.0, 5.0, 6.0, 7.0, 12.0, 14.0, 5.0, 6.0, 7.0, 13.0, 14.0, 5.0, 6.0, 8.0, 9.0, 10.0, 5.0, 6.0, 8.0, 9.0, 11.0, 5.0, 6.0, 8.0, 9.0, 12.0, 5.0, 6.0, 8.0, 9.0, 13.0, 5.0, 6.0, 8.0, 9.0, 14.0, 5.0, 6.0, 8.0, 10.0, 11.0, 5.0, 6.0, 8.0, 10.0, 12.0, 5.0, 6.0, 8.0, 10.0, 13.0, 5.0, 6.0, 8.0, 10.0, 14.0, 5.0, 6.0, 8.0, 11.0, 12.0, 5.0, 6.0, 8.0, 11.0, 13.0, 5.0, 6.0, 8.0, 11.0, 14.0, 5.0, 6.0, 8.0, 12.0, 13.0, 5.0, 6.0, 8.0, 12.0, 14.0, 5.0, 6.0, 8.0, 13.0, 14.0, 5.0, 6.0, 9.0, 10.0, 11.0, 5.0, 6.0, 9.0, 10.0, 12.0, 5.0, 6.0, 9.0, 10.0, 13.0, 5.0, 6.0, 9.0, 10.0, 14.0, 5.0, 6.0, 9.0, 11.0, 12.0, 5.0, 6.0, 9.0, 11.0, 13.0, 5.0, 6.0, 9.0, 11.0, 14.0, 5.0, 6.0, 9.0, 12.0, 13.0, 5.0, 6.0, 9.0, 12.0, 14.0, 5.0, 6.0, 9.0, 13.0, 14.0, 5.0, 6.0, 10.0, 11.0, 12.0, 5.0, 6.0, 10.0, 11.0, 13.0, 5.0, 6.0, 10.0, 11.0, 14.0, 5.0, 6.0, 10.0, 12.0, 13.0, 5.0, 6.0, 10.0, 12.0, 14.0, 5.0, 6.0, 10.0, 13.0, 14.0, 5.0, 6.0, 11.0, 12.0, 13.0, 5.0, 6.0, 11.0, 12.0, 14.0, 5.0, 6.0, 11.0, 13.0, 14.0, 5.0, 6.0, 12.0, 13.0, 14.0, 5.0, 7.0, 8.0, 9.0, 10.0, 5.0, 7.0, 8.0, 9.0, 11.0, 5.0, 7.0, 8.0, 9.0, 12.0, 5.0, 7.0, 8.0, 9.0, 13.0, 5.0, 7.0, 8.0, 9.0, 14.0, 5.0, 7.0, 8.0, 10.0, 11.0, 5.0, 7.0, 8.0, 10.0, 12.0, 5.0, 7.0, 8.0, 10.0, 13.0, 5.0, 7.0, 8.0, 10.0, 14.0, 5.0, 7.0, 8.0, 11.0, 12.0, 5.0, 7.0, 8.0, 11.0, 13.0, 5.0, 7.0, 8.0, 11.0, 14.0, 5.0, 7.0, 8.0, 12.0, 13.0, 5.0, 7.0, 8.0, 12.0, 14.0, 5.0, 7.0, 8.0, 13.0, 14.0, 5.0, 7.0, 9.0, 10.0, 11.0, 5.0, 7.0, 9.0, 10.0, 12.0, 5.0, 7.0, 9.0, 10.0, 13.0, 5.0, 7.0, 9.0, 10.0, 14.0, 5.0, 7.0, 9.0, 11.0, 12.0, 5.0, 7.0, 9.0, 11.0, 13.0, 5.0, 7.0, 9.0, 11.0, 14.0, 5.0, 7.0, 9.0, 12.0, 13.0, 5.0, 7.0, 9.0, 12.0, 14.0, 5.0, 7.0, 9.0, 13.0, 14.0, 5.0, 7.0, 10.0, 11.0, 12.0, 5.0, 7.0, 10.0, 11.0, 13.0, 5.0, 7.0, 10.0, 11.0, 14.0, 5.0, 7.0, 10.0, 12.0, 13.0, 5.0, 7.0, 10.0, 12.0, 14.0, 5.0, 7.0, 10.0, 13.0, 14.0, 5.0, 7.0, 11.0, 12.0, 13.0, 5.0, 7.0, 11.0, 12.0, 14.0, 5.0, 7.0, 11.0, 13.0, 14.0, 5.0, 7.0, 12.0, 13.0, 14.0, 5.0, 8.0, 9.0, 10.0, 11.0, 5.0, 8.0, 9.0, 10.0, 12.0, 5.0, 8.0, 9.0, 10.0, 13.0, 5.0, 8.0, 9.0, 10.0, 14.0, 5.0, 8.0, 9.0, 11.0, 12.0, 5.0, 8.0, 9.0, 11.0, 13.0, 5.0, 8.0, 9.0, 11.0, 14.0, 5.0, 8.0, 9.0, 12.0, 13.0, 5.0, 8.0, 9.0, 12.0, 14.0, 5.0, 8.0, 9.0, 13.0, 14.0, 5.0, 8.0, 10.0, 11.0, 12.0, 5.0, 8.0, 10.0, 11.0, 13.0, 5.0, 8.0, 10.0, 11.0, 14.0, 5.0, 8.0, 10.0, 12.0, 13.0, 5.0, 8.0, 10.0, 12.0, 14.0, 5.0, 8.0, 10.0, 13.0, 14.0, 5.0, 8.0, 11.0, 12.0, 13.0, 5.0, 8.0, 11.0, 12.0, 14.0, 5.0, 8.0, 11.0, 13.0, 14.0, 5.0, 8.0, 12.0, 13.0, 14.0, 5.0, 9.0, 10.0, 11.0, 12.0, 5.0, 9.0, 10.0, 11.0, 13.0, 5.0, 9.0, 10.0, 11.0, 14.0, 5.0, 9.0, 10.0, 12.0, 13.0, 5.0, 9.0, 10.0, 12.0, 14.0, 5.0, 9.0, 10.0, 13.0, 14.0, 5.0, 9.0, 11.0, 12.0, 13.0, 5.0, 9.0, 11.0, 12.0, 14.0, 5.0, 9.0, 11.0, 13.0, 14.0, 5.0, 9.0, 12.0, 13.0, 14.0, 5.0, 10.0, 11.0, 12.0, 13.0, 5.0, 10.0, 11.0, 12.0, 14.0, 5.0, 10.0, 11.0, 13.0, 14.0, 5.0, 10.0, 12.0, 13.0, 14.0, 5.0, 11.0, 12.0, 13.0, 14.0, 6.0, 7.0, 8.0, 9.0, 10.0, 6.0, 7.0, 8.0, 9.0, 11.0, 6.0, 7.0, 8.0, 9.0, 12.0, 6.0, 7.0, 8.0, 9.0, 13.0, 6.0, 7.0, 8.0, 9.0, 14.0, 6.0, 7.0, 8.0, 10.0, 11.0, 6.0, 7.0, 8.0, 10.0, 12.0, 6.0, 7.0, 8.0, 10.0, 13.0, 6.0, 7.0, 8.0, 10.0, 14.0, 6.0, 7.0, 8.0, 11.0, 12.0, 6.0, 7.0, 8.0, 11.0, 13.0, 6.0, 7.0, 8.0, 11.0, 14.0, 6.0, 7.0, 8.0, 12.0, 13.0, 6.0, 7.0, 8.0, 12.0, 14.0, 6.0, 7.0, 8.0, 13.0, 14.0, 6.0, 7.0, 9.0, 10.0, 11.0, 6.0, 7.0, 9.0, 10.0, 12.0, 6.0, 7.0, 9.0, 10.0, 13.0, 6.0, 7.0, 9.0, 10.0, 14.0, 6.0, 7.0, 9.0, 11.0, 12.0, 6.0, 7.0, 9.0, 11.0, 13.0, 6.0, 7.0, 9.0, 11.0, 14.0, 6.0, 7.0, 9.0, 12.0, 13.0, 6.0, 7.0, 9.0, 12.0, 14.0, 6.0, 7.0, 9.0, 13.0, 14.0, 6.0, 7.0, 10.0, 11.0, 12.0, 6.0, 7.0, 10.0, 11.0, 13.0, 6.0, 7.0, 10.0, 11.0, 14.0, 6.0, 7.0, 10.0, 12.0, 13.0, 6.0, 7.0, 10.0, 12.0, 14.0, 6.0, 7.0, 10.0, 13.0, 14.0, 6.0, 7.0, 11.0, 12.0, 13.0, 6.0, 7.0, 11.0, 12.0, 14.0, 6.0, 7.0, 11.0, 13.0, 14.0, 6.0, 7.0, 12.0, 13.0, 14.0, 6.0, 8.0, 9.0, 10.0, 11.0, 6.0, 8.0, 9.0, 10.0, 12.0, 6.0, 8.0, 9.0, 10.0, 13.0, 6.0, 8.0, 9.0, 10.0, 14.0, 6.0, 8.0, 9.0, 11.0, 12.0, 6.0, 8.0, 9.0, 11.0, 13.0, 6.0, 8.0, 9.0, 11.0, 14.0, 6.0, 8.0, 9.0, 12.0, 13.0, 6.0, 8.0, 9.0, 12.0, 14.0, 6.0, 8.0, 9.0, 13.0, 14.0, 6.0, 8.0, 10.0, 11.0, 12.0, 6.0, 8.0, 10.0, 11.0, 13.0, 6.0, 8.0, 10.0, 11.0, 14.0, 6.0, 8.0, 10.0, 12.0, 13.0, 6.0, 8.0, 10.0, 12.0, 14.0, 6.0, 8.0, 10.0, 13.0, 14.0, 6.0, 8.0, 11.0, 12.0, 13.0, 6.0, 8.0, 11.0, 12.0, 14.0, 6.0, 8.0, 11.0, 13.0, 14.0, 6.0, 8.0, 12.0, 13.0, 14.0, 6.0, 9.0, 10.0, 11.0, 12.0, 6.0, 9.0, 10.0, 11.0, 13.0, 6.0, 9.0, 10.0, 11.0, 14.0, 6.0, 9.0, 10.0, 12.0, 13.0, 6.0, 9.0, 10.0, 12.0, 14.0, 6.0, 9.0, 10.0, 13.0, 14.0, 6.0, 9.0, 11.0, 12.0, 13.0, 6.0, 9.0, 11.0, 12.0, 14.0, 6.0, 9.0, 11.0, 13.0, 14.0, 6.0, 9.0, 12.0, 13.0, 14.0, 6.0, 10.0, 11.0, 12.0, 13.0, 6.0, 10.0, 11.0, 12.0, 14.0, 6.0, 10.0, 11.0, 13.0, 14.0, 6.0, 10.0, 12.0, 13.0, 14.0, 6.0, 11.0, 12.0, 13.0, 14.0, 7.0, 8.0, 9.0, 10.0, 11.0, 7.0, 8.0, 9.0, 10.0, 12.0, 7.0, 8.0, 9.0, 10.0, 13.0, 7.0, 8.0, 9.0, 10.0, 14.0, 7.0, 8.0, 9.0, 11.0, 12.0, 7.0, 8.0, 9.0, 11.0, 13.0, 7.0, 8.0, 9.0, 11.0, 14.0, 7.0, 8.0, 9.0, 12.0, 13.0, 7.0, 8.0, 9.0, 12.0, 14.0, 7.0, 8.0, 9.0, 13.0, 14.0, 7.0, 8.0, 10.0, 11.0, 12.0, 7.0, 8.0, 10.0, 11.0, 13.0, 7.0, 8.0, 10.0, 11.0, 14.0, 7.0, 8.0, 10.0, 12.0, 13.0, 7.0, 8.0, 10.0, 12.0, 14.0, 7.0, 8.0, 10.0, 13.0, 14.0, 7.0, 8.0, 11.0, 12.0, 13.0, 7.0, 8.0, 11.0, 12.0, 14.0, 7.0, 8.0, 11.0, 13.0, 14.0, 7.0, 8.0, 12.0, 13.0, 14.0, 7.0, 9.0, 10.0, 11.0, 12.0, 7.0, 9.0, 10.0, 11.0, 13.0, 7.0, 9.0, 10.0, 11.0, 14.0, 7.0, 9.0, 10.0, 12.0, 13.0, 7.0, 9.0, 10.0, 12.0, 14.0, 7.0, 9.0, 10.0, 13.0, 14.0, 7.0, 9.0, 11.0, 12.0, 13.0, 7.0, 9.0, 11.0, 12.0, 14.0, 7.0, 9.0, 11.0, 13.0, 14.0, 7.0, 9.0, 12.0, 13.0, 14.0, 7.0, 10.0, 11.0, 12.0, 13.0, 7.0, 10.0, 11.0, 12.0, 14.0, 7.0, 10.0, 11.0, 13.0, 14.0, 7.0, 10.0, 12.0, 13.0, 14.0, 7.0, 11.0, 12.0, 13.0, 14.0, 8.0, 9.0, 10.0, 11.0, 12.0, 8.0, 9.0, 10.0, 11.0, 13.0, 8.0, 9.0, 10.0, 11.0, 14.0, 8.0, 9.0, 10.0, 12.0, 13.0, 8.0, 9.0, 10.0, 12.0, 14.0, 8.0, 9.0, 10.0, 13.0, 14.0, 8.0, 9.0, 11.0, 12.0, 13.0, 8.0, 9.0, 11.0, 12.0, 14.0, 8.0, 9.0, 11.0, 13.0, 14.0, 8.0, 9.0, 12.0, 13.0, 14.0, 8.0, 10.0, 11.0, 12.0, 13.0, 8.0, 10.0, 11.0, 12.0, 14.0, 8.0, 10.0, 11.0, 13.0, 14.0, 8.0, 10.0, 12.0, 13.0, 14.0, 8.0, 11.0, 12.0, 13.0, 14.0, 9.0, 10.0, 11.0, 12.0, 13.0, 9.0, 10.0, 11.0, 12.0, 14.0, 9.0, 10.0, 11.0, 13.0, 14.0, 9.0, 10.0, 12.0, 13.0, 14.0, 9.0, 11.0, 12.0, 13.0, 14.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-09, 0.0);
  CM(combinations_list(20, 2), 190, 2, V{0.0, 1.0, 0.0, 2.0, 0.0, 3.0, 0.0, 4.0, 0.0, 5.0, 0.0, 6.0, 0.0, 7.0, 0.0, 8.0, 0.0, 9.0, 0.0, 10.0, 0.0, 11.0, 0.0, 12.0, 0.0, 13.0, 0.0, 14.0, 0.0, 15.0, 0.0, 16.0, 0.0, 17.0, 0.0, 18.0, 0.0, 19.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0, 1.0, 5.0, 1.0, 6.0, 1.0, 7.0, 1.0, 8.0, 1.0, 9.0, 1.0, 10.0, 1.0, 11.0, 1.0, 12.0, 1.0, 13.0, 1.0, 14.0, 1.0, 15.0, 1.0, 16.0, 1.0, 17.0, 1.0, 18.0, 1.0, 19.0, 2.0, 3.0, 2.0, 4.0, 2.0, 5.0, 2.0, 6.0, 2.0, 7.0, 2.0, 8.0, 2.0, 9.0, 2.0, 10.0, 2.0, 11.0, 2.0, 12.0, 2.0, 13.0, 2.0, 14.0, 2.0, 15.0, 2.0, 16.0, 2.0, 17.0, 2.0, 18.0, 2.0, 19.0, 3.0, 4.0, 3.0, 5.0, 3.0, 6.0, 3.0, 7.0, 3.0, 8.0, 3.0, 9.0, 3.0, 10.0, 3.0, 11.0, 3.0, 12.0, 3.0, 13.0, 3.0, 14.0, 3.0, 15.0, 3.0, 16.0, 3.0, 17.0, 3.0, 18.0, 3.0, 19.0, 4.0, 5.0, 4.0, 6.0, 4.0, 7.0, 4.0, 8.0, 4.0, 9.0, 4.0, 10.0, 4.0, 11.0, 4.0, 12.0, 4.0, 13.0, 4.0, 14.0, 4.0, 15.0, 4.0, 16.0, 4.0, 17.0, 4.0, 18.0, 4.0, 19.0, 5.0, 6.0, 5.0, 7.0, 5.0, 8.0, 5.0, 9.0, 5.0, 10.0, 5.0, 11.0, 5.0, 12.0, 5.0, 13.0, 5.0, 14.0, 5.0, 15.0, 5.0, 16.0, 5.0, 17.0, 5.0, 18.0, 5.0, 19.0, 6.0, 7.0, 6.0, 8.0, 6.0, 9.0, 6.0, 10.0, 6.0, 11.0, 6.0, 12.0, 6.0, 13.0, 6.0, 14.0, 6.0, 15.0, 6.0, 16.0, 6.0, 17.0, 6.0, 18.0, 6.0, 19.0, 7.0, 8.0, 7.0, 9.0, 7.0, 10.0, 7.0, 11.0, 7.0, 12.0, 7.0, 13.0, 7.0, 14.0, 7.0, 15.0, 7.0, 16.0, 7.0, 17.0, 7.0, 18.0, 7.0, 19.0, 8.0, 9.0, 8.0, 10.0, 8.0, 11.0, 8.0, 12.0, 8.0, 13.0, 8.0, 14.0, 8.0, 15.0, 8.0, 16.0, 8.0, 17.0, 8.0, 18.0, 8.0, 19.0, 9.0, 10.0, 9.0, 11.0, 9.0, 12.0, 9.0, 13.0, 9.0, 14.0, 9.0, 15.0, 9.0, 16.0, 9.0, 17.0, 9.0, 18.0, 9.0, 19.0, 10.0, 11.0, 10.0, 12.0, 10.0, 13.0, 10.0, 14.0, 10.0, 15.0, 10.0, 16.0, 10.0, 17.0, 10.0, 18.0, 10.0, 19.0, 11.0, 12.0, 11.0, 13.0, 11.0, 14.0, 11.0, 15.0, 11.0, 16.0, 11.0, 17.0, 11.0, 18.0, 11.0, 19.0, 12.0, 13.0, 12.0, 14.0, 12.0, 15.0, 12.0, 16.0, 12.0, 17.0, 12.0, 18.0, 12.0, 19.0, 13.0, 14.0, 13.0, 15.0, 13.0, 16.0, 13.0, 17.0, 13.0, 18.0, 13.0, 19.0, 14.0, 15.0, 14.0, 16.0, 14.0, 17.0, 14.0, 18.0, 14.0, 19.0, 15.0, 16.0, 15.0, 17.0, 15.0, 18.0, 15.0, 19.0, 16.0, 17.0, 16.0, 18.0, 16.0, 19.0, 17.0, 18.0, 17.0, 19.0, 18.0, 19.0}, 1e-09, 0.0);
  CM(combinations_list(4, 0), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(0, 0), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(3, 4), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(-1, 2), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(2000, 2), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(2000, 1), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(130, 2), 0, 0, V{}, 1e-09, 0.0);
  CM(combinations_list(25, 10), 0, 0, V{}, 1e-09, 0.0);
  CM(permutations_list(0), 0, 0, V{}, 1e-09, 0.0);
  CM(permutations_list(1), 1, 1, V{0.0}, 1e-09, 0.0);
  CM(permutations_list(2), 2, 2, V{0.0, 1.0, 1.0, 0.0}, 1e-09, 0.0);
  CM(permutations_list(3), 6, 3, V{0.0, 1.0, 2.0, 0.0, 2.0, 1.0, 1.0, 0.0, 2.0, 1.0, 2.0, 0.0, 2.0, 0.0, 1.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CM(permutations_list(4), 24, 4, V{0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 3.0, 2.0, 0.0, 2.0, 1.0, 3.0, 0.0, 2.0, 3.0, 1.0, 0.0, 3.0, 1.0, 2.0, 0.0, 3.0, 2.0, 1.0, 1.0, 0.0, 2.0, 3.0, 1.0, 0.0, 3.0, 2.0, 1.0, 2.0, 0.0, 3.0, 1.0, 2.0, 3.0, 0.0, 1.0, 3.0, 0.0, 2.0, 1.0, 3.0, 2.0, 0.0, 2.0, 0.0, 1.0, 3.0, 2.0, 0.0, 3.0, 1.0, 2.0, 1.0, 0.0, 3.0, 2.0, 1.0, 3.0, 0.0, 2.0, 3.0, 0.0, 1.0, 2.0, 3.0, 1.0, 0.0, 3.0, 0.0, 1.0, 2.0, 3.0, 0.0, 2.0, 1.0, 3.0, 1.0, 0.0, 2.0, 3.0, 1.0, 2.0, 0.0, 3.0, 2.0, 0.0, 1.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CM(permutations_list(5), 120, 5, V{0.0, 1.0, 2.0, 3.0, 4.0, 0.0, 1.0, 2.0, 4.0, 3.0, 0.0, 1.0, 3.0, 2.0, 4.0, 0.0, 1.0, 3.0, 4.0, 2.0, 0.0, 1.0, 4.0, 2.0, 3.0, 0.0, 1.0, 4.0, 3.0, 2.0, 0.0, 2.0, 1.0, 3.0, 4.0, 0.0, 2.0, 1.0, 4.0, 3.0, 0.0, 2.0, 3.0, 1.0, 4.0, 0.0, 2.0, 3.0, 4.0, 1.0, 0.0, 2.0, 4.0, 1.0, 3.0, 0.0, 2.0, 4.0, 3.0, 1.0, 0.0, 3.0, 1.0, 2.0, 4.0, 0.0, 3.0, 1.0, 4.0, 2.0, 0.0, 3.0, 2.0, 1.0, 4.0, 0.0, 3.0, 2.0, 4.0, 1.0, 0.0, 3.0, 4.0, 1.0, 2.0, 0.0, 3.0, 4.0, 2.0, 1.0, 0.0, 4.0, 1.0, 2.0, 3.0, 0.0, 4.0, 1.0, 3.0, 2.0, 0.0, 4.0, 2.0, 1.0, 3.0, 0.0, 4.0, 2.0, 3.0, 1.0, 0.0, 4.0, 3.0, 1.0, 2.0, 0.0, 4.0, 3.0, 2.0, 1.0, 1.0, 0.0, 2.0, 3.0, 4.0, 1.0, 0.0, 2.0, 4.0, 3.0, 1.0, 0.0, 3.0, 2.0, 4.0, 1.0, 0.0, 3.0, 4.0, 2.0, 1.0, 0.0, 4.0, 2.0, 3.0, 1.0, 0.0, 4.0, 3.0, 2.0, 1.0, 2.0, 0.0, 3.0, 4.0, 1.0, 2.0, 0.0, 4.0, 3.0, 1.0, 2.0, 3.0, 0.0, 4.0, 1.0, 2.0, 3.0, 4.0, 0.0, 1.0, 2.0, 4.0, 0.0, 3.0, 1.0, 2.0, 4.0, 3.0, 0.0, 1.0, 3.0, 0.0, 2.0, 4.0, 1.0, 3.0, 0.0, 4.0, 2.0, 1.0, 3.0, 2.0, 0.0, 4.0, 1.0, 3.0, 2.0, 4.0, 0.0, 1.0, 3.0, 4.0, 0.0, 2.0, 1.0, 3.0, 4.0, 2.0, 0.0, 1.0, 4.0, 0.0, 2.0, 3.0, 1.0, 4.0, 0.0, 3.0, 2.0, 1.0, 4.0, 2.0, 0.0, 3.0, 1.0, 4.0, 2.0, 3.0, 0.0, 1.0, 4.0, 3.0, 0.0, 2.0, 1.0, 4.0, 3.0, 2.0, 0.0, 2.0, 0.0, 1.0, 3.0, 4.0, 2.0, 0.0, 1.0, 4.0, 3.0, 2.0, 0.0, 3.0, 1.0, 4.0, 2.0, 0.0, 3.0, 4.0, 1.0, 2.0, 0.0, 4.0, 1.0, 3.0, 2.0, 0.0, 4.0, 3.0, 1.0, 2.0, 1.0, 0.0, 3.0, 4.0, 2.0, 1.0, 0.0, 4.0, 3.0, 2.0, 1.0, 3.0, 0.0, 4.0, 2.0, 1.0, 3.0, 4.0, 0.0, 2.0, 1.0, 4.0, 0.0, 3.0, 2.0, 1.0, 4.0, 3.0, 0.0, 2.0, 3.0, 0.0, 1.0, 4.0, 2.0, 3.0, 0.0, 4.0, 1.0, 2.0, 3.0, 1.0, 0.0, 4.0, 2.0, 3.0, 1.0, 4.0, 0.0, 2.0, 3.0, 4.0, 0.0, 1.0, 2.0, 3.0, 4.0, 1.0, 0.0, 2.0, 4.0, 0.0, 1.0, 3.0, 2.0, 4.0, 0.0, 3.0, 1.0, 2.0, 4.0, 1.0, 0.0, 3.0, 2.0, 4.0, 1.0, 3.0, 0.0, 2.0, 4.0, 3.0, 0.0, 1.0, 2.0, 4.0, 3.0, 1.0, 0.0, 3.0, 0.0, 1.0, 2.0, 4.0, 3.0, 0.0, 1.0, 4.0, 2.0, 3.0, 0.0, 2.0, 1.0, 4.0, 3.0, 0.0, 2.0, 4.0, 1.0, 3.0, 0.0, 4.0, 1.0, 2.0, 3.0, 0.0, 4.0, 2.0, 1.0, 3.0, 1.0, 0.0, 2.0, 4.0, 3.0, 1.0, 0.0, 4.0, 2.0, 3.0, 1.0, 2.0, 0.0, 4.0, 3.0, 1.0, 2.0, 4.0, 0.0, 3.0, 1.0, 4.0, 0.0, 2.0, 3.0, 1.0, 4.0, 2.0, 0.0, 3.0, 2.0, 0.0, 1.0, 4.0, 3.0, 2.0, 0.0, 4.0, 1.0, 3.0, 2.0, 1.0, 0.0, 4.0, 3.0, 2.0, 1.0, 4.0, 0.0, 3.0, 2.0, 4.0, 0.0, 1.0, 3.0, 2.0, 4.0, 1.0, 0.0, 3.0, 4.0, 0.0, 1.0, 2.0, 3.0, 4.0, 0.0, 2.0, 1.0, 3.0, 4.0, 1.0, 0.0, 2.0, 3.0, 4.0, 1.0, 2.0, 0.0, 3.0, 4.0, 2.0, 0.0, 1.0, 3.0, 4.0, 2.0, 1.0, 0.0, 4.0, 0.0, 1.0, 2.0, 3.0, 4.0, 0.0, 1.0, 3.0, 2.0, 4.0, 0.0, 2.0, 1.0, 3.0, 4.0, 0.0, 2.0, 3.0, 1.0, 4.0, 0.0, 3.0, 1.0, 2.0, 4.0, 0.0, 3.0, 2.0, 1.0, 4.0, 1.0, 0.0, 2.0, 3.0, 4.0, 1.0, 0.0, 3.0, 2.0, 4.0, 1.0, 2.0, 0.0, 3.0, 4.0, 1.0, 2.0, 3.0, 0.0, 4.0, 1.0, 3.0, 0.0, 2.0, 4.0, 1.0, 3.0, 2.0, 0.0, 4.0, 2.0, 0.0, 1.0, 3.0, 4.0, 2.0, 0.0, 3.0, 1.0, 4.0, 2.0, 1.0, 0.0, 3.0, 4.0, 2.0, 1.0, 3.0, 0.0, 4.0, 2.0, 3.0, 0.0, 1.0, 4.0, 2.0, 3.0, 1.0, 0.0, 4.0, 3.0, 0.0, 1.0, 2.0, 4.0, 3.0, 0.0, 2.0, 1.0, 4.0, 3.0, 1.0, 0.0, 2.0, 4.0, 3.0, 1.0, 2.0, 0.0, 4.0, 3.0, 2.0, 0.0, 1.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CM(permutations_list(6), 720, 6, V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 0.0, 1.0, 2.0, 3.0, 5.0, 4.0, 0.0, 1.0, 2.0, 4.0, 3.0, 5.0, 0.0, 1.0, 2.0, 4.0, 5.0, 3.0, 0.0, 1.0, 2.0, 5.0, 3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 4.0, 3.0, 0.0, 1.0, 3.0, 2.0, 4.0, 5.0, 0.0, 1.0, 3.0, 2.0, 5.0, 4.0, 0.0, 1.0, 3.0, 4.0, 2.0, 5.0, 0.0, 1.0, 3.0, 4.0, 5.0, 2.0, 0.0, 1.0, 3.0, 5.0, 2.0, 4.0, 0.0, 1.0, 3.0, 5.0, 4.0, 2.0, 0.0, 1.0, 4.0, 2.0, 3.0, 5.0, 0.0, 1.0, 4.0, 2.0, 5.0, 3.0, 0.0, 1.0, 4.0, 3.0, 2.0, 5.0, 0.0, 1.0, 4.0, 3.0, 5.0, 2.0, 0.0, 1.0, 4.0, 5.0, 2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 3.0, 2.0, 0.0, 1.0, 5.0, 2.0, 3.0, 4.0, 0.0, 1.0, 5.0, 2.0, 4.0, 3.0, 0.0, 1.0, 5.0, 3.0, 2.0, 4.0, 0.0, 1.0, 5.0, 3.0, 4.0, 2.0, 0.0, 1.0, 5.0, 4.0, 2.0, 3.0, 0.0, 1.0, 5.0, 4.0, 3.0, 2.0, 0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 0.0, 2.0, 1.0, 3.0, 5.0, 4.0, 0.0, 2.0, 1.0, 4.0, 3.0, 5.0, 0.0, 2.0, 1.0, 4.0, 5.0, 3.0, 0.0, 2.0, 1.0, 5.0, 3.0, 4.0, 0.0, 2.0, 1.0, 5.0, 4.0, 3.0, 0.0, 2.0, 3.0, 1.0, 4.0, 5.0, 0.0, 2.0, 3.0, 1.0, 5.0, 4.0, 0.0, 2.0, 3.0, 4.0, 1.0, 5.0, 0.0, 2.0, 3.0, 4.0, 5.0, 1.0, 0.0, 2.0, 3.0, 5.0, 1.0, 4.0, 0.0, 2.0, 3.0, 5.0, 4.0, 1.0, 0.0, 2.0, 4.0, 1.0, 3.0, 5.0, 0.0, 2.0, 4.0, 1.0, 5.0, 3.0, 0.0, 2.0, 4.0, 3.0, 1.0, 5.0, 0.0, 2.0, 4.0, 3.0, 5.0, 1.0, 0.0, 2.0, 4.0, 5.0, 1.0, 3.0, 0.0, 2.0, 4.0, 5.0, 3.0, 1.0, 0.0, 2.0, 5.0, 1.0, 3.0, 4.0, 0.0, 2.0, 5.0, 1.0, 4.0, 3.0, 0.0, 2.0, 5.0, 3.0, 1.0, 4.0, 0.0, 2.0, 5.0, 3.0, 4.0, 1.0, 0.0, 2.0, 5.0, 4.0, 1.0, 3.0, 0.0, 2.0, 5.0, 4.0, 3.0, 1.0, 0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 0.0, 3.0, 1.0, 2.0, 5.0, 4.0, 0.0, 3.0, 1.0, 4.0, 2.0, 5.0, 0.0, 3.0, 1.0, 4.0, 5.0, 2.0, 0.0, 3.0, 1.0, 5.0, 2.0, 4.0, 0.0, 3.0, 1.0, 5.0, 4.0, 2.0, 0.0, 3.0, 2.0, 1.0, 4.0, 5.0, 0.0, 3.0, 2.0, 1.0, 5.0, 4.0, 0.0, 3.0, 2.0, 4.0, 1.0, 5.0, 0.0, 3.0, 2.0, 4.0, 5.0, 1.0, 0.0, 3.0, 2.0, 5.0, 1.0, 4.0, 0.0, 3.0, 2.0, 5.0, 4.0, 1.0, 0.0, 3.0, 4.0, 1.0, 2.0, 5.0, 0.0, 3.0, 4.0, 1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 2.0, 1.0, 5.0, 0.0, 3.0, 4.0, 2.0, 5.0, 1.0, 0.0, 3.0, 4.0, 5.0, 1.0, 2.0, 0.0, 3.0, 4.0, 5.0, 2.0, 1.0, 0.0, 3.0, 5.0, 1.0, 2.0, 4.0, 0.0, 3.0, 5.0, 1.0, 4.0, 2.0, 0.0, 3.0, 5.0, 2.0, 1.0, 4.0, 0.0, 3.0, 5.0, 2.0, 4.0, 1.0, 0.0, 3.0, 5.0, 4.0, 1.0, 2.0, 0.0, 3.0, 5.0, 4.0, 2.0, 1.0, 0.0, 4.0, 1.0, 2.0, 3.0, 5.0, 0.0, 4.0, 1.0, 2.0, 5.0, 3.0, 0.0, 4.0, 1.0, 3.0, 2.0, 5.0, 0.0, 4.0, 1.0, 3.0, 5.0, 2.0, 0.0, 4.0, 1.0, 5.0, 2.0, 3.0, 0.0, 4.0, 1.0, 5.0, 3.0, 2.0, 0.0, 4.0, 2.0, 1.0, 3.0, 5.0, 0.0, 4.0, 2.0, 1.0, 5.0, 3.0, 0.0, 4.0, 2.0, 3.0, 1.0, 5.0, 0.0, 4.0, 2.0, 3.0, 5.0, 1.0, 0.0, 4.0, 2.0, 5.0, 1.0, 3.0, 0.0, 4.0, 2.0, 5.0, 3.0, 1.0, 0.0, 4.0, 3.0, 1.0, 2.0, 5.0, 0.0, 4.0, 3.0, 1.0, 5.0, 2.0, 0.0, 4.0, 3.0, 2.0, 1.0, 5.0, 0.0, 4.0, 3.0, 2.0, 5.0, 1.0, 0.0, 4.0, 3.0, 5.0, 1.0, 2.0, 0.0, 4.0, 3.0, 5.0, 2.0, 1.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 0.0, 4.0, 5.0, 1.0, 3.0, 2.0, 0.0, 4.0, 5.0, 2.0, 1.0, 3.0, 0.0, 4.0, 5.0, 2.0, 3.0, 1.0, 0.0, 4.0, 5.0, 3.0, 1.0, 2.0, 0.0, 4.0, 5.0, 3.0, 2.0, 1.0, 0.0, 5.0, 1.0, 2.0, 3.0, 4.0, 0.0, 5.0, 1.0, 2.0, 4.0, 3.0, 0.0, 5.0, 1.0, 3.0, 2.0, 4.0, 0.0, 5.0, 1.0, 3.0, 4.0, 2.0, 0.0, 5.0, 1.0, 4.0, 2.0, 3.0, 0.0, 5.0, 1.0, 4.0, 3.0, 2.0, 0.0, 5.0, 2.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0, 1.0, 4.0, 3.0, 0.0, 5.0, 2.0, 3.0, 1.0, 4.0, 0.0, 5.0, 2.0, 3.0, 4.0, 1.0, 0.0, 5.0, 2.0, 4.0, 1.0, 3.0, 0.0, 5.0, 2.0, 4.0, 3.0, 1.0, 0.0, 5.0, 3.0, 1.0, 2.0, 4.0, 0.0, 5.0, 3.0, 1.0, 4.0, 2.0, 0.0, 5.0, 3.0, 2.0, 1.0, 4.0, 0.0, 5.0, 3.0, 2.0, 4.0, 1.0, 0.0, 5.0, 3.0, 4.0, 1.0, 2.0, 0.0, 5.0, 3.0, 4.0, 2.0, 1.0, 0.0, 5.0, 4.0, 1.0, 2.0, 3.0, 0.0, 5.0, 4.0, 1.0, 3.0, 2.0, 0.0, 5.0, 4.0, 2.0, 1.0, 3.0, 0.0, 5.0, 4.0, 2.0, 3.0, 1.0, 0.0, 5.0, 4.0, 3.0, 1.0, 2.0, 0.0, 5.0, 4.0, 3.0, 2.0, 1.0, 1.0, 0.0, 2.0, 3.0, 4.0, 5.0, 1.0, 0.0, 2.0, 3.0, 5.0, 4.0, 1.0, 0.0, 2.0, 4.0, 3.0, 5.0, 1.0, 0.0, 2.0, 4.0, 5.0, 3.0, 1.0, 0.0, 2.0, 5.0, 3.0, 4.0, 1.0, 0.0, 2.0, 5.0, 4.0, 3.0, 1.0, 0.0, 3.0, 2.0, 4.0, 5.0, 1.0, 0.0, 3.0, 2.0, 5.0, 4.0, 1.0, 0.0, 3.0, 4.0, 2.0, 5.0, 1.0, 0.0, 3.0, 4.0, 5.0, 2.0, 1.0, 0.0, 3.0, 5.0, 2.0, 4.0, 1.0, 0.0, 3.0, 5.0, 4.0, 2.0, 1.0, 0.0, 4.0, 2.0, 3.0, 5.0, 1.0, 0.0, 4.0, 2.0, 5.0, 3.0, 1.0, 0.0, 4.0, 3.0, 2.0, 5.0, 1.0, 0.0, 4.0, 3.0, 5.0, 2.0, 1.0, 0.0, 4.0, 5.0, 2.0, 3.0, 1.0, 0.0, 4.0, 5.0, 3.0, 2.0, 1.0, 0.0, 5.0, 2.0, 3.0, 4.0, 1.0, 0.0, 5.0, 2.0, 4.0, 3.0, 1.0, 0.0, 5.0, 3.0, 2.0, 4.0, 1.0, 0.0, 5.0, 3.0, 4.0, 2.0, 1.0, 0.0, 5.0, 4.0, 2.0, 3.0, 1.0, 0.0, 5.0, 4.0, 3.0, 2.0, 1.0, 2.0, 0.0, 3.0, 4.0, 5.0, 1.0, 2.0, 0.0, 3.0, 5.0, 4.0, 1.0, 2.0, 0.0, 4.0, 3.0, 5.0, 1.0, 2.0, 0.0, 4.0, 5.0, 3.0, 1.0, 2.0, 0.0, 5.0, 3.0, 4.0, 1.0, 2.0, 0.0, 5.0, 4.0, 3.0, 1.0, 2.0, 3.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 0.0, 5.0, 4.0, 1.0, 2.0, 3.0, 4.0, 0.0, 5.0, 1.0, 2.0, 3.0, 4.0, 5.0, 0.0, 1.0, 2.0, 3.0, 5.0, 0.0, 4.0, 1.0, 2.0, 3.0, 5.0, 4.0, 0.0, 1.0, 2.0, 4.0, 0.0, 3.0, 5.0, 1.0, 2.0, 4.0, 0.0, 5.0, 3.0, 1.0, 2.0, 4.0, 3.0, 0.0, 5.0, 1.0, 2.0, 4.0, 3.0, 5.0, 0.0, 1.0, 2.0, 4.0, 5.0, 0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 3.0, 0.0, 1.0, 2.0, 5.0, 0.0, 3.0, 4.0, 1.0, 2.0, 5.0, 0.0, 4.0, 3.0, 1.0, 2.0, 5.0, 3.0, 0.0, 4.0, 1.0, 2.0, 5.0, 3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 4.0, 0.0, 3.0, 1.0, 2.0, 5.0, 4.0, 3.0, 0.0, 1.0, 3.0, 0.0, 2.0, 4.0, 5.0, 1.0, 3.0, 0.0, 2.0, 5.0, 4.0, 1.0, 3.0, 0.0, 4.0, 2.0, 5.0, 1.0, 3.0, 0.0, 4.0, 5.0, 2.0, 1.0, 3.0, 0.0, 5.0, 2.0, 4.0, 1.0, 3.0, 0.0, 5.0, 4.0, 2.0, 1.0, 3.0, 2.0, 0.0, 4.0, 5.0, 1.0, 3.0, 2.0, 0.0, 5.0, 4.0, 1.0, 3.0, 2.0, 4.0, 0.0, 5.0, 1.0, 3.0, 2.0, 4.0, 5.0, 0.0, 1.0, 3.0, 2.0, 5.0, 0.0, 4.0, 1.0, 3.0, 2.0, 5.0, 4.0, 0.0, 1.0, 3.0, 4.0, 0.0, 2.0, 5.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0, 1.0, 3.0, 4.0, 2.0, 0.0, 5.0, 1.0, 3.0, 4.0, 2.0, 5.0, 0.0, 1.0, 3.0, 4.0, 5.0, 0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 2.0, 0.0, 1.0, 3.0, 5.0, 0.0, 2.0, 4.0, 1.0, 3.0, 5.0, 0.0, 4.0, 2.0, 1.0, 3.0, 5.0, 2.0, 0.0, 4.0, 1.0, 3.0, 5.0, 2.0, 4.0, 0.0, 1.0, 3.0, 5.0, 4.0, 0.0, 2.0, 1.0, 3.0, 5.0, 4.0, 2.0, 0.0, 1.0, 4.0, 0.0, 2.0, 3.0, 5.0, 1.0, 4.0, 0.0, 2.0, 5.0, 3.0, 1.0, 4.0, 0.0, 3.0, 2.0, 5.0, 1.0, 4.0, 0.0, 3.0, 5.0, 2.0, 1.0, 4.0, 0.0, 5.0, 2.0, 3.0, 1.0, 4.0, 0.0, 5.0, 3.0, 2.0, 1.0, 4.0, 2.0, 0.0, 3.0, 5.0, 1.0, 4.0, 2.0, 0.0, 5.0, 3.0, 1.0, 4.0, 2.0, 3.0, 0.0, 5.0, 1.0, 4.0, 2.0, 3.0, 5.0, 0.0, 1.0, 4.0, 2.0, 5.0, 0.0, 3.0, 1.0, 4.0, 2.0, 5.0, 3.0, 0.0, 1.0, 4.0, 3.0, 0.0, 2.0, 5.0, 1.0, 4.0, 3.0, 0.0, 5.0, 2.0, 1.0, 4.0, 3.0, 2.0, 0.0, 5.0, 1.0, 4.0, 3.0, 2.0, 5.0, 0.0, 1.0, 4.0, 3.0, 5.0, 0.0, 2.0, 1.0, 4.0, 3.0, 5.0, 2.0, 0.0, 1.0, 4.0, 5.0, 0.0, 2.0, 3.0, 1.0, 4.0, 5.0, 0.0, 3.0, 2.0, 1.0, 4.0, 5.0, 2.0, 0.0, 3.0, 1.0, 4.0, 5.0, 2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 3.0, 0.0, 2.0, 1.0, 4.0, 5.0, 3.0, 2.0, 0.0, 1.0, 5.0, 0.0, 2.0, 3.0, 4.0, 1.0, 5.0, 0.0, 2.0, 4.0, 3.0, 1.0, 5.0, 0.0, 3.0, 2.0, 4.0, 1.0, 5.0, 0.0, 3.0, 4.0, 2.0, 1.0, 5.0, 0.0, 4.0, 2.0, 3.0, 1.0, 5.0, 0.0, 4.0, 3.0, 2.0, 1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 1.0, 5.0, 2.0, 0.0, 4.0, 3.0, 1.0, 5.0, 2.0, 3.0, 0.0, 4.0, 1.0, 5.0, 2.0, 3.0, 4.0, 0.0, 1.0, 5.0, 2.0, 4.0, 0.0, 3.0, 1.0, 5.0, 2.0, 4.0, 3.0, 0.0, 1.0, 5.0, 3.0, 0.0, 2.0, 4.0, 1.0, 5.0, 3.0, 0.0, 4.0, 2.0, 1.0, 5.0, 3.0, 2.0, 0.0, 4.0, 1.0, 5.0, 3.0, 2.0, 4.0, 0.0, 1.0, 5.0, 3.0, 4.0, 0.0, 2.0, 1.0, 5.0, 3.0, 4.0, 2.0, 0.0, 1.0, 5.0, 4.0, 0.0, 2.0, 3.0, 1.0, 5.0, 4.0, 0.0, 3.0, 2.0, 1.0, 5.0, 4.0, 2.0, 0.0, 3.0, 1.0, 5.0, 4.0, 2.0, 3.0, 0.0, 1.0, 5.0, 4.0, 3.0, 0.0, 2.0, 1.0, 5.0, 4.0, 3.0, 2.0, 0.0, 2.0, 0.0, 1.0, 3.0, 4.0, 5.0, 2.0, 0.0, 1.0, 3.0, 5.0, 4.0, 2.0, 0.0, 1.0, 4.0, 3.0, 5.0, 2.0, 0.0, 1.0, 4.0, 5.0, 3.0, 2.0, 0.0, 1.0, 5.0, 3.0, 4.0, 2.0, 0.0, 1.0, 5.0, 4.0, 3.0, 2.0, 0.0, 3.0, 1.0, 4.0, 5.0, 2.0, 0.0, 3.0, 1.0, 5.0, 4.0, 2.0, 0.0, 3.0, 4.0, 1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 5.0, 1.0, 2.0, 0.0, 3.0, 5.0, 1.0, 4.0, 2.0, 0.0, 3.0, 5.0, 4.0, 1.0, 2.0, 0.0, 4.0, 1.0, 3.0, 5.0, 2.0, 0.0, 4.0, 1.0, 5.0, 3.0, 2.0, 0.0, 4.0, 3.0, 1.0, 5.0, 2.0, 0.0, 4.0, 3.0, 5.0, 1.0, 2.0, 0.0, 4.0, 5.0, 1.0, 3.0, 2.0, 0.0, 4.0, 5.0, 3.0, 1.0, 2.0, 0.0, 5.0, 1.0, 3.0, 4.0, 2.0, 0.0, 5.0, 1.0, 4.0, 3.0, 2.0, 0.0, 5.0, 3.0, 1.0, 4.0, 2.0, 0.0, 5.0, 3.0, 4.0, 1.0, 2.0, 0.0, 5.0, 4.0, 1.0, 3.0, 2.0, 0.0, 5.0, 4.0, 3.0, 1.0, 2.0, 1.0, 0.0, 3.0, 4.0, 5.0, 2.0, 1.0, 0.0, 3.0, 5.0, 4.0, 2.0, 1.0, 0.0, 4.0, 3.0, 5.0, 2.0, 1.0, 0.0, 4.0, 5.0, 3.0, 2.0, 1.0, 0.0, 5.0, 3.0, 4.0, 2.0, 1.0, 0.0, 5.0, 4.0, 3.0, 2.0, 1.0, 3.0, 0.0, 4.0, 5.0, 2.0, 1.0, 3.0, 0.0, 5.0, 4.0, 2.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0, 1.0, 3.0, 4.0, 5.0, 0.0, 2.0, 1.0, 3.0, 5.0, 0.0, 4.0, 2.0, 1.0, 3.0, 5.0, 4.0, 0.0, 2.0, 1.0, 4.0, 0.0, 3.0, 5.0, 2.0, 1.0, 4.0, 0.0, 5.0, 3.0, 2.0, 1.0, 4.0, 3.0, 0.0, 5.0, 2.0, 1.0, 4.0, 3.0, 5.0, 0.0, 2.0, 1.0, 4.0, 5.0, 0.0, 3.0, 2.0, 1.0, 4.0, 5.0, 3.0, 0.0, 2.0, 1.0, 5.0, 0.0, 3.0, 4.0, 2.0, 1.0, 5.0, 0.0, 4.0, 3.0, 2.0, 1.0, 5.0, 3.0, 0.0, 4.0, 2.0, 1.0, 5.0, 3.0, 4.0, 0.0, 2.0, 1.0, 5.0, 4.0, 0.0, 3.0, 2.0, 1.0, 5.0, 4.0, 3.0, 0.0, 2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 2.0, 3.0, 0.0, 1.0, 5.0, 4.0, 2.0, 3.0, 0.0, 4.0, 1.0, 5.0, 2.0, 3.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 0.0, 5.0, 1.0, 4.0, 2.0, 3.0, 0.0, 5.0, 4.0, 1.0, 2.0, 3.0, 1.0, 0.0, 4.0, 5.0, 2.0, 3.0, 1.0, 0.0, 5.0, 4.0, 2.0, 3.0, 1.0, 4.0, 0.0, 5.0, 2.0, 3.0, 1.0, 4.0, 5.0, 0.0, 2.0, 3.0, 1.0, 5.0, 0.0, 4.0, 2.0, 3.0, 1.0, 5.0, 4.0, 0.0, 2.0, 3.0, 4.0, 0.0, 1.0, 5.0, 2.0, 3.0, 4.0, 0.0, 5.0, 1.0, 2.0, 3.0, 4.0, 1.0, 0.0, 5.0, 2.0, 3.0, 4.0, 1.0, 5.0, 0.0, 2.0, 3.0, 4.0, 5.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 1.0, 0.0, 2.0, 3.0, 5.0, 0.0, 1.0, 4.0, 2.0, 3.0, 5.0, 0.0, 4.0, 1.0, 2.0, 3.0, 5.0, 1.0, 0.0, 4.0, 2.0, 3.0, 5.0, 1.0, 4.0, 0.0, 2.0, 3.0, 5.0, 4.0, 0.0, 1.0, 2.0, 3.0, 5.0, 4.0, 1.0, 0.0, 2.0, 4.0, 0.0, 1.0, 3.0, 5.0, 2.0, 4.0, 0.0, 1.0, 5.0, 3.0, 2.0, 4.0, 0.0, 3.0, 1.0, 5.0, 2.0, 4.0, 0.0, 3.0, 5.0, 1.0, 2.0, 4.0, 0.0, 5.0, 1.0, 3.0, 2.0, 4.0, 0.0, 5.0, 3.0, 1.0, 2.0, 4.0, 1.0, 0.0, 3.0, 5.0, 2.0, 4.0, 1.0, 0.0, 5.0, 3.0, 2.0, 4.0, 1.0, 3.0, 0.0, 5.0, 2.0, 4.0, 1.0, 3.0, 5.0, 0.0, 2.0, 4.0, 1.0, 5.0, 0.0, 3.0, 2.0, 4.0, 1.0, 5.0, 3.0, 0.0, 2.0, 4.0, 3.0, 0.0, 1.0, 5.0, 2.0, 4.0, 3.0, 0.0, 5.0, 1.0, 2.0, 4.0, 3.0, 1.0, 0.0, 5.0, 2.0, 4.0, 3.0, 1.0, 5.0, 0.0, 2.0, 4.0, 3.0, 5.0, 0.0, 1.0, 2.0, 4.0, 3.0, 5.0, 1.0, 0.0, 2.0, 4.0, 5.0, 0.0, 1.0, 3.0, 2.0, 4.0, 5.0, 0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 1.0, 0.0, 3.0, 2.0, 4.0, 5.0, 1.0, 3.0, 0.0, 2.0, 4.0, 5.0, 3.0, 0.0, 1.0, 2.0, 4.0, 5.0, 3.0, 1.0, 0.0, 2.0, 5.0, 0.0, 1.0, 3.0, 4.0, 2.0, 5.0, 0.0, 1.0, 4.0, 3.0, 2.0, 5.0, 0.0, 3.0, 1.0, 4.0, 2.0, 5.0, 0.0, 3.0, 4.0, 1.0, 2.0, 5.0, 0.0, 4.0, 1.0, 3.0, 2.0, 5.0, 0.0, 4.0, 3.0, 1.0, 2.0, 5.0, 1.0, 0.0, 3.0, 4.0, 2.0, 5.0, 1.0, 0.0, 4.0, 3.0, 2.0, 5.0, 1.0, 3.0, 0.0, 4.0, 2.0, 5.0, 1.0, 3.0, 4.0, 0.0, 2.0, 5.0, 1.0, 4.0, 0.0, 3.0, 2.0, 5.0, 1.0, 4.0, 3.0, 0.0, 2.0, 5.0, 3.0, 0.0, 1.0, 4.0, 2.0, 5.0, 3.0, 0.0, 4.0, 1.0, 2.0, 5.0, 3.0, 1.0, 0.0, 4.0, 2.0, 5.0, 3.0, 1.0, 4.0, 0.0, 2.0, 5.0, 3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 3.0, 4.0, 1.0, 0.0, 2.0, 5.0, 4.0, 0.0, 1.0, 3.0, 2.0, 5.0, 4.0, 0.0, 3.0, 1.0, 2.0, 5.0, 4.0, 1.0, 0.0, 3.0, 2.0, 5.0, 4.0, 1.0, 3.0, 0.0, 2.0, 5.0, 4.0, 3.0, 0.0, 1.0, 2.0, 5.0, 4.0, 3.0, 1.0, 0.0, 3.0, 0.0, 1.0, 2.0, 4.0, 5.0, 3.0, 0.0, 1.0, 2.0, 5.0, 4.0, 3.0, 0.0, 1.0, 4.0, 2.0, 5.0, 3.0, 0.0, 1.0, 4.0, 5.0, 2.0, 3.0, 0.0, 1.0, 5.0, 2.0, 4.0, 3.0, 0.0, 1.0, 5.0, 4.0, 2.0, 3.0, 0.0, 2.0, 1.0, 4.0, 5.0, 3.0, 0.0, 2.0, 1.0, 5.0, 4.0, 3.0, 0.0, 2.0, 4.0, 1.0, 5.0, 3.0, 0.0, 2.0, 4.0, 5.0, 1.0, 3.0, 0.0, 2.0, 5.0, 1.0, 4.0, 3.0, 0.0, 2.0, 5.0, 4.0, 1.0, 3.0, 0.0, 4.0, 1.0, 2.0, 5.0, 3.0, 0.0, 4.0, 1.0, 5.0, 2.0, 3.0, 0.0, 4.0, 2.0, 1.0, 5.0, 3.0, 0.0, 4.0, 2.0, 5.0, 1.0, 3.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 0.0, 4.0, 5.0, 2.0, 1.0, 3.0, 0.0, 5.0, 1.0, 2.0, 4.0, 3.0, 0.0, 5.0, 1.0, 4.0, 2.0, 3.0, 0.0, 5.0, 2.0, 1.0, 4.0, 3.0, 0.0, 5.0, 2.0, 4.0, 1.0, 3.0, 0.0, 5.0, 4.0, 1.0, 2.0, 3.0, 0.0, 5.0, 4.0, 2.0, 1.0, 3.0, 1.0, 0.0, 2.0, 4.0, 5.0, 3.0, 1.0, 0.0, 2.0, 5.0, 4.0, 3.0, 1.0, 0.0, 4.0, 2.0, 5.0, 3.0, 1.0, 0.0, 4.0, 5.0, 2.0, 3.0, 1.0, 0.0, 5.0, 2.0, 4.0, 3.0, 1.0, 0.0, 5.0, 4.0, 2.0, 3.0, 1.0, 2.0, 0.0, 4.0, 5.0, 3.0, 1.0, 2.0, 0.0, 5.0, 4.0, 3.0, 1.0, 2.0, 4.0, 0.0, 5.0, 3.0, 1.0, 2.0, 4.0, 5.0, 0.0, 3.0, 1.0, 2.0, 5.0, 0.0, 4.0, 3.0, 1.0, 2.0, 5.0, 4.0, 0.0, 3.0, 1.0, 4.0, 0.0, 2.0, 5.0, 3.0, 1.0, 4.0, 0.0, 5.0, 2.0, 3.0, 1.0, 4.0, 2.0, 0.0, 5.0, 3.0, 1.0, 4.0, 2.0, 5.0, 0.0, 3.0, 1.0, 4.0, 5.0, 0.0, 2.0, 3.0, 1.0, 4.0, 5.0, 2.0, 0.0, 3.0, 1.0, 5.0, 0.0, 2.0, 4.0, 3.0, 1.0, 5.0, 0.0, 4.0, 2.0, 3.0, 1.0, 5.0, 2.0, 0.0, 4.0, 3.0, 1.0, 5.0, 2.0, 4.0, 0.0, 3.0, 1.0, 5.0, 4.0, 0.0, 2.0, 3.0, 1.0, 5.0, 4.0, 2.0, 0.0, 3.0, 2.0, 0.0, 1.0, 4.0, 5.0, 3.0, 2.0, 0.0, 1.0, 5.0, 4.0, 3.0, 2.0, 0.0, 4.0, 1.0, 5.0, 3.0, 2.0, 0.0, 4.0, 5.0, 1.0, 3.0, 2.0, 0.0, 5.0, 1.0, 4.0, 3.0, 2.0, 0.0, 5.0, 4.0, 1.0, 3.0, 2.0, 1.0, 0.0, 4.0, 5.0, 3.0, 2.0, 1.0, 0.0, 5.0, 4.0, 3.0, 2.0, 1.0, 4.0, 0.0, 5.0, 3.0, 2.0, 1.0, 4.0, 5.0, 0.0, 3.0, 2.0, 1.0, 5.0, 0.0, 4.0, 3.0, 2.0, 1.0, 5.0, 4.0, 0.0, 3.0, 2.0, 4.0, 0.0, 1.0, 5.0, 3.0, 2.0, 4.0, 0.0, 5.0, 1.0, 3.0, 2.0, 4.0, 1.0, 0.0, 5.0, 3.0, 2.0, 4.0, 1.0, 5.0, 0.0, 3.0, 2.0, 4.0, 5.0, 0.0, 1.0, 3.0, 2.0, 4.0, 5.0, 1.0, 0.0, 3.0, 2.0, 5.0, 0.0, 1.0, 4.0, 3.0, 2.0, 5.0, 0.0, 4.0, 1.0, 3.0, 2.0, 5.0, 1.0, 0.0, 4.0, 3.0, 2.0, 5.0, 1.0, 4.0, 0.0, 3.0, 2.0, 5.0, 4.0, 0.0, 1.0, 3.0, 2.0, 5.0, 4.0, 1.0, 0.0, 3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 3.0, 4.0, 0.0, 1.0, 5.0, 2.0, 3.0, 4.0, 0.0, 2.0, 1.0, 5.0, 3.0, 4.0, 0.0, 2.0, 5.0, 1.0, 3.0, 4.0, 0.0, 5.0, 1.0, 2.0, 3.0, 4.0, 0.0, 5.0, 2.0, 1.0, 3.0, 4.0, 1.0, 0.0, 2.0, 5.0, 3.0, 4.0, 1.0, 0.0, 5.0, 2.0, 3.0, 4.0, 1.0, 2.0, 0.0, 5.0, 3.0, 4.0, 1.0, 2.0, 5.0, 0.0, 3.0, 4.0, 1.0, 5.0, 0.0, 2.0, 3.0, 4.0, 1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 2.0, 0.0, 1.0, 5.0, 3.0, 4.0, 2.0, 0.0, 5.0, 1.0, 3.0, 4.0, 2.0, 1.0, 0.0, 5.0, 3.0, 4.0, 2.0, 1.0, 5.0, 0.0, 3.0, 4.0, 2.0, 5.0, 0.0, 1.0, 3.0, 4.0, 2.0, 5.0, 1.0, 0.0, 3.0, 4.0, 5.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 1.0, 0.0, 2.0, 3.0, 4.0, 5.0, 1.0, 2.0, 0.0, 3.0, 4.0, 5.0, 2.0, 0.0, 1.0, 3.0, 4.0, 5.0, 2.0, 1.0, 0.0, 3.0, 5.0, 0.0, 1.0, 2.0, 4.0, 3.0, 5.0, 0.0, 1.0, 4.0, 2.0, 3.0, 5.0, 0.0, 2.0, 1.0, 4.0, 3.0, 5.0, 0.0, 2.0, 4.0, 1.0, 3.0, 5.0, 0.0, 4.0, 1.0, 2.0, 3.0, 5.0, 0.0, 4.0, 2.0, 1.0, 3.0, 5.0, 1.0, 0.0, 2.0, 4.0, 3.0, 5.0, 1.0, 0.0, 4.0, 2.0, 3.0, 5.0, 1.0, 2.0, 0.0, 4.0, 3.0, 5.0, 1.0, 2.0, 4.0, 0.0, 3.0, 5.0, 1.0, 4.0, 0.0, 2.0, 3.0, 5.0, 1.0, 4.0, 2.0, 0.0, 3.0, 5.0, 2.0, 0.0, 1.0, 4.0, 3.0, 5.0, 2.0, 0.0, 4.0, 1.0, 3.0, 5.0, 2.0, 1.0, 0.0, 4.0, 3.0, 5.0, 2.0, 1.0, 4.0, 0.0, 3.0, 5.0, 2.0, 4.0, 0.0, 1.0, 3.0, 5.0, 2.0, 4.0, 1.0, 0.0, 3.0, 5.0, 4.0, 0.0, 1.0, 2.0, 3.0, 5.0, 4.0, 0.0, 2.0, 1.0, 3.0, 5.0, 4.0, 1.0, 0.0, 2.0, 3.0, 5.0, 4.0, 1.0, 2.0, 0.0, 3.0, 5.0, 4.0, 2.0, 0.0, 1.0, 3.0, 5.0, 4.0, 2.0, 1.0, 0.0, 4.0, 0.0, 1.0, 2.0, 3.0, 5.0, 4.0, 0.0, 1.0, 2.0, 5.0, 3.0, 4.0, 0.0, 1.0, 3.0, 2.0, 5.0, 4.0, 0.0, 1.0, 3.0, 5.0, 2.0, 4.0, 0.0, 1.0, 5.0, 2.0, 3.0, 4.0, 0.0, 1.0, 5.0, 3.0, 2.0, 4.0, 0.0, 2.0, 1.0, 3.0, 5.0, 4.0, 0.0, 2.0, 1.0, 5.0, 3.0, 4.0, 0.0, 2.0, 3.0, 1.0, 5.0, 4.0, 0.0, 2.0, 3.0, 5.0, 1.0, 4.0, 0.0, 2.0, 5.0, 1.0, 3.0, 4.0, 0.0, 2.0, 5.0, 3.0, 1.0, 4.0, 0.0, 3.0, 1.0, 2.0, 5.0, 4.0, 0.0, 3.0, 1.0, 5.0, 2.0, 4.0, 0.0, 3.0, 2.0, 1.0, 5.0, 4.0, 0.0, 3.0, 2.0, 5.0, 1.0, 4.0, 0.0, 3.0, 5.0, 1.0, 2.0, 4.0, 0.0, 3.0, 5.0, 2.0, 1.0, 4.0, 0.0, 5.0, 1.0, 2.0, 3.0, 4.0, 0.0, 5.0, 1.0, 3.0, 2.0, 4.0, 0.0, 5.0, 2.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0, 3.0, 1.0, 4.0, 0.0, 5.0, 3.0, 1.0, 2.0, 4.0, 0.0, 5.0, 3.0, 2.0, 1.0, 4.0, 1.0, 0.0, 2.0, 3.0, 5.0, 4.0, 1.0, 0.0, 2.0, 5.0, 3.0, 4.0, 1.0, 0.0, 3.0, 2.0, 5.0, 4.0, 1.0, 0.0, 3.0, 5.0, 2.0, 4.0, 1.0, 0.0, 5.0, 2.0, 3.0, 4.0, 1.0, 0.0, 5.0, 3.0, 2.0, 4.0, 1.0, 2.0, 0.0, 3.0, 5.0, 4.0, 1.0, 2.0, 0.0, 5.0, 3.0, 4.0, 1.0, 2.0, 3.0, 0.0, 5.0, 4.0, 1.0, 2.0, 3.0, 5.0, 0.0, 4.0, 1.0, 2.0, 5.0, 0.0, 3.0, 4.0, 1.0, 2.0, 5.0, 3.0, 0.0, 4.0, 1.0, 3.0, 0.0, 2.0, 5.0, 4.0, 1.0, 3.0, 0.0, 5.0, 2.0, 4.0, 1.0, 3.0, 2.0, 0.0, 5.0, 4.0, 1.0, 3.0, 2.0, 5.0, 0.0, 4.0, 1.0, 3.0, 5.0, 0.0, 2.0, 4.0, 1.0, 3.0, 5.0, 2.0, 0.0, 4.0, 1.0, 5.0, 0.0, 2.0, 3.0, 4.0, 1.0, 5.0, 0.0, 3.0, 2.0, 4.0, 1.0, 5.0, 2.0, 0.0, 3.0, 4.0, 1.0, 5.0, 2.0, 3.0, 0.0, 4.0, 1.0, 5.0, 3.0, 0.0, 2.0, 4.0, 1.0, 5.0, 3.0, 2.0, 0.0, 4.0, 2.0, 0.0, 1.0, 3.0, 5.0, 4.0, 2.0, 0.0, 1.0, 5.0, 3.0, 4.0, 2.0, 0.0, 3.0, 1.0, 5.0, 4.0, 2.0, 0.0, 3.0, 5.0, 1.0, 4.0, 2.0, 0.0, 5.0, 1.0, 3.0, 4.0, 2.0, 0.0, 5.0, 3.0, 1.0, 4.0, 2.0, 1.0, 0.0, 3.0, 5.0, 4.0, 2.0, 1.0, 0.0, 5.0, 3.0, 4.0, 2.0, 1.0, 3.0, 0.0, 5.0, 4.0, 2.0, 1.0, 3.0, 5.0, 0.0, 4.0, 2.0, 1.0, 5.0, 0.0, 3.0, 4.0, 2.0, 1.0, 5.0, 3.0, 0.0, 4.0, 2.0, 3.0, 0.0, 1.0, 5.0, 4.0, 2.0, 3.0, 0.0, 5.0, 1.0, 4.0, 2.0, 3.0, 1.0, 0.0, 5.0, 4.0, 2.0, 3.0, 1.0, 5.0, 0.0, 4.0, 2.0, 3.0, 5.0, 0.0, 1.0, 4.0, 2.0, 3.0, 5.0, 1.0, 0.0, 4.0, 2.0, 5.0, 0.0, 1.0, 3.0, 4.0, 2.0, 5.0, 0.0, 3.0, 1.0, 4.0, 2.0, 5.0, 1.0, 0.0, 3.0, 4.0, 2.0, 5.0, 1.0, 3.0, 0.0, 4.0, 2.0, 5.0, 3.0, 0.0, 1.0, 4.0, 2.0, 5.0, 3.0, 1.0, 0.0, 4.0, 3.0, 0.0, 1.0, 2.0, 5.0, 4.0, 3.0, 0.0, 1.0, 5.0, 2.0, 4.0, 3.0, 0.0, 2.0, 1.0, 5.0, 4.0, 3.0, 0.0, 2.0, 5.0, 1.0, 4.0, 3.0, 0.0, 5.0, 1.0, 2.0, 4.0, 3.0, 0.0, 5.0, 2.0, 1.0, 4.0, 3.0, 1.0, 0.0, 2.0, 5.0, 4.0, 3.0, 1.0, 0.0, 5.0, 2.0, 4.0, 3.0, 1.0, 2.0, 0.0, 5.0, 4.0, 3.0, 1.0, 2.0, 5.0, 0.0, 4.0, 3.0, 1.0, 5.0, 0.0, 2.0, 4.0, 3.0, 1.0, 5.0, 2.0, 0.0, 4.0, 3.0, 2.0, 0.0, 1.0, 5.0, 4.0, 3.0, 2.0, 0.0, 5.0, 1.0, 4.0, 3.0, 2.0, 1.0, 0.0, 5.0, 4.0, 3.0, 2.0, 1.0, 5.0, 0.0, 4.0, 3.0, 2.0, 5.0, 0.0, 1.0, 4.0, 3.0, 2.0, 5.0, 1.0, 0.0, 4.0, 3.0, 5.0, 0.0, 1.0, 2.0, 4.0, 3.0, 5.0, 0.0, 2.0, 1.0, 4.0, 3.0, 5.0, 1.0, 0.0, 2.0, 4.0, 3.0, 5.0, 1.0, 2.0, 0.0, 4.0, 3.0, 5.0, 2.0, 0.0, 1.0, 4.0, 3.0, 5.0, 2.0, 1.0, 0.0, 4.0, 5.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 0.0, 1.0, 3.0, 2.0, 4.0, 5.0, 0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 0.0, 2.0, 3.0, 1.0, 4.0, 5.0, 0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 0.0, 3.0, 2.0, 1.0, 4.0, 5.0, 1.0, 0.0, 2.0, 3.0, 4.0, 5.0, 1.0, 0.0, 3.0, 2.0, 4.0, 5.0, 1.0, 2.0, 0.0, 3.0, 4.0, 5.0, 1.0, 2.0, 3.0, 0.0, 4.0, 5.0, 1.0, 3.0, 0.0, 2.0, 4.0, 5.0, 1.0, 3.0, 2.0, 0.0, 4.0, 5.0, 2.0, 0.0, 1.0, 3.0, 4.0, 5.0, 2.0, 0.0, 3.0, 1.0, 4.0, 5.0, 2.0, 1.0, 0.0, 3.0, 4.0, 5.0, 2.0, 1.0, 3.0, 0.0, 4.0, 5.0, 2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 2.0, 3.0, 1.0, 0.0, 4.0, 5.0, 3.0, 0.0, 1.0, 2.0, 4.0, 5.0, 3.0, 0.0, 2.0, 1.0, 4.0, 5.0, 3.0, 1.0, 0.0, 2.0, 4.0, 5.0, 3.0, 1.0, 2.0, 0.0, 4.0, 5.0, 3.0, 2.0, 0.0, 1.0, 4.0, 5.0, 3.0, 2.0, 1.0, 0.0, 5.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 0.0, 1.0, 2.0, 4.0, 3.0, 5.0, 0.0, 1.0, 3.0, 2.0, 4.0, 5.0, 0.0, 1.0, 3.0, 4.0, 2.0, 5.0, 0.0, 1.0, 4.0, 2.0, 3.0, 5.0, 0.0, 1.0, 4.0, 3.0, 2.0, 5.0, 0.0, 2.0, 1.0, 3.0, 4.0, 5.0, 0.0, 2.0, 1.0, 4.0, 3.0, 5.0, 0.0, 2.0, 3.0, 1.0, 4.0, 5.0, 0.0, 2.0, 3.0, 4.0, 1.0, 5.0, 0.0, 2.0, 4.0, 1.0, 3.0, 5.0, 0.0, 2.0, 4.0, 3.0, 1.0, 5.0, 0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 0.0, 3.0, 1.0, 4.0, 2.0, 5.0, 0.0, 3.0, 2.0, 1.0, 4.0, 5.0, 0.0, 3.0, 2.0, 4.0, 1.0, 5.0, 0.0, 3.0, 4.0, 1.0, 2.0, 5.0, 0.0, 3.0, 4.0, 2.0, 1.0, 5.0, 0.0, 4.0, 1.0, 2.0, 3.0, 5.0, 0.0, 4.0, 1.0, 3.0, 2.0, 5.0, 0.0, 4.0, 2.0, 1.0, 3.0, 5.0, 0.0, 4.0, 2.0, 3.0, 1.0, 5.0, 0.0, 4.0, 3.0, 1.0, 2.0, 5.0, 0.0, 4.0, 3.0, 2.0, 1.0, 5.0, 1.0, 0.0, 2.0, 3.0, 4.0, 5.0, 1.0, 0.0, 2.0, 4.0, 3.0, 5.0, 1.0, 0.0, 3.0, 2.0, 4.0, 5.0, 1.0, 0.0, 3.0, 4.0, 2.0, 5.0, 1.0, 0.0, 4.0, 2.0, 3.0, 5.0, 1.0, 0.0, 4.0, 3.0, 2.0, 5.0, 1.0, 2.0, 0.0, 3.0, 4.0, 5.0, 1.0, 2.0, 0.0, 4.0, 3.0, 5.0, 1.0, 2.0, 3.0, 0.0, 4.0, 5.0, 1.0, 2.0, 3.0, 4.0, 0.0, 5.0, 1.0, 2.0, 4.0, 0.0, 3.0, 5.0, 1.0, 2.0, 4.0, 3.0, 0.0, 5.0, 1.0, 3.0, 0.0, 2.0, 4.0, 5.0, 1.0, 3.0, 0.0, 4.0, 2.0, 5.0, 1.0, 3.0, 2.0, 0.0, 4.0, 5.0, 1.0, 3.0, 2.0, 4.0, 0.0, 5.0, 1.0, 3.0, 4.0, 0.0, 2.0, 5.0, 1.0, 3.0, 4.0, 2.0, 0.0, 5.0, 1.0, 4.0, 0.0, 2.0, 3.0, 5.0, 1.0, 4.0, 0.0, 3.0, 2.0, 5.0, 1.0, 4.0, 2.0, 0.0, 3.0, 5.0, 1.0, 4.0, 2.0, 3.0, 0.0, 5.0, 1.0, 4.0, 3.0, 0.0, 2.0, 5.0, 1.0, 4.0, 3.0, 2.0, 0.0, 5.0, 2.0, 0.0, 1.0, 3.0, 4.0, 5.0, 2.0, 0.0, 1.0, 4.0, 3.0, 5.0, 2.0, 0.0, 3.0, 1.0, 4.0, 5.0, 2.0, 0.0, 3.0, 4.0, 1.0, 5.0, 2.0, 0.0, 4.0, 1.0, 3.0, 5.0, 2.0, 0.0, 4.0, 3.0, 1.0, 5.0, 2.0, 1.0, 0.0, 3.0, 4.0, 5.0, 2.0, 1.0, 0.0, 4.0, 3.0, 5.0, 2.0, 1.0, 3.0, 0.0, 4.0, 5.0, 2.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0, 1.0, 4.0, 0.0, 3.0, 5.0, 2.0, 1.0, 4.0, 3.0, 0.0, 5.0, 2.0, 3.0, 0.0, 1.0, 4.0, 5.0, 2.0, 3.0, 0.0, 4.0, 1.0, 5.0, 2.0, 3.0, 1.0, 0.0, 4.0, 5.0, 2.0, 3.0, 1.0, 4.0, 0.0, 5.0, 2.0, 3.0, 4.0, 0.0, 1.0, 5.0, 2.0, 3.0, 4.0, 1.0, 0.0, 5.0, 2.0, 4.0, 0.0, 1.0, 3.0, 5.0, 2.0, 4.0, 0.0, 3.0, 1.0, 5.0, 2.0, 4.0, 1.0, 0.0, 3.0, 5.0, 2.0, 4.0, 1.0, 3.0, 0.0, 5.0, 2.0, 4.0, 3.0, 0.0, 1.0, 5.0, 2.0, 4.0, 3.0, 1.0, 0.0, 5.0, 3.0, 0.0, 1.0, 2.0, 4.0, 5.0, 3.0, 0.0, 1.0, 4.0, 2.0, 5.0, 3.0, 0.0, 2.0, 1.0, 4.0, 5.0, 3.0, 0.0, 2.0, 4.0, 1.0, 5.0, 3.0, 0.0, 4.0, 1.0, 2.0, 5.0, 3.0, 0.0, 4.0, 2.0, 1.0, 5.0, 3.0, 1.0, 0.0, 2.0, 4.0, 5.0, 3.0, 1.0, 0.0, 4.0, 2.0, 5.0, 3.0, 1.0, 2.0, 0.0, 4.0, 5.0, 3.0, 1.0, 2.0, 4.0, 0.0, 5.0, 3.0, 1.0, 4.0, 0.0, 2.0, 5.0, 3.0, 1.0, 4.0, 2.0, 0.0, 5.0, 3.0, 2.0, 0.0, 1.0, 4.0, 5.0, 3.0, 2.0, 0.0, 4.0, 1.0, 5.0, 3.0, 2.0, 1.0, 0.0, 4.0, 5.0, 3.0, 2.0, 1.0, 4.0, 0.0, 5.0, 3.0, 2.0, 4.0, 0.0, 1.0, 5.0, 3.0, 2.0, 4.0, 1.0, 0.0, 5.0, 3.0, 4.0, 0.0, 1.0, 2.0, 5.0, 3.0, 4.0, 0.0, 2.0, 1.0, 5.0, 3.0, 4.0, 1.0, 0.0, 2.0, 5.0, 3.0, 4.0, 1.0, 2.0, 0.0, 5.0, 3.0, 4.0, 2.0, 0.0, 1.0, 5.0, 3.0, 4.0, 2.0, 1.0, 0.0, 5.0, 4.0, 0.0, 1.0, 2.0, 3.0, 5.0, 4.0, 0.0, 1.0, 3.0, 2.0, 5.0, 4.0, 0.0, 2.0, 1.0, 3.0, 5.0, 4.0, 0.0, 2.0, 3.0, 1.0, 5.0, 4.0, 0.0, 3.0, 1.0, 2.0, 5.0, 4.0, 0.0, 3.0, 2.0, 1.0, 5.0, 4.0, 1.0, 0.0, 2.0, 3.0, 5.0, 4.0, 1.0, 0.0, 3.0, 2.0, 5.0, 4.0, 1.0, 2.0, 0.0, 3.0, 5.0, 4.0, 1.0, 2.0, 3.0, 0.0, 5.0, 4.0, 1.0, 3.0, 0.0, 2.0, 5.0, 4.0, 1.0, 3.0, 2.0, 0.0, 5.0, 4.0, 2.0, 0.0, 1.0, 3.0, 5.0, 4.0, 2.0, 0.0, 3.0, 1.0, 5.0, 4.0, 2.0, 1.0, 0.0, 3.0, 5.0, 4.0, 2.0, 1.0, 3.0, 0.0, 5.0, 4.0, 2.0, 3.0, 0.0, 1.0, 5.0, 4.0, 2.0, 3.0, 1.0, 0.0, 5.0, 4.0, 3.0, 0.0, 1.0, 2.0, 5.0, 4.0, 3.0, 0.0, 2.0, 1.0, 5.0, 4.0, 3.0, 1.0, 0.0, 2.0, 5.0, 4.0, 3.0, 1.0, 2.0, 0.0, 5.0, 4.0, 3.0, 2.0, 0.0, 1.0, 5.0, 4.0, 3.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
  CM(permutations_list(-1), 0, 0, V{}, 1e-09, 0.0);
  CM(permutations_list(9), 0, 0, V{}, 1e-09, 0.0);
  CM(permutations_list(10), 0, 0, V{}, 1e-09, 0.0);
}

TEST(catalog_examples) {
  CI(catalan_number(10), 16796LL);
  CI(bell_number(10), 115975LL);
  CI(stirling2(10, 3), 9330LL);
  CI(stirling1(10, 3), 1172700LL);
  CI(derangements(10), 1334961LL);
  CI(eulerian_number(6, 2), 302LL);
  CI(narayana_number(6, 3), 50LL);
  CI(multinomial_coefficient(IV(V{2, 3, 4})), 1260LL);
  CI(partitions_into_k_parts(20, 4), 64LL);
  CI(necklace_count(6, 3), 130LL);
  CV(next_permutation(IV(V{1, 2, 3, 6, 5, 4})), V{1.0, 2.0, 4.0, 3.0, 5.0, 6.0}, 1e-09, 0.0);
  CI(permutation_rank(IV(V{2, 0, 3, 1})), 13LL);
  CV(permutation_unrank(4, 14), V{2.0, 1.0, 0.0, 3.0}, 1e-09, 0.0);
  CI(combination_rank(IV(V{1, 3, 4}), 6), 13LL);
  CV(combination_unrank(6, 3, 12), V{1.0, 2.0, 5.0}, 1e-09, 0.0);
  CM(combinations_list(4, 2), 6, 2, V{0.0, 1.0, 0.0, 2.0, 0.0, 3.0, 1.0, 2.0, 1.0, 3.0, 2.0, 3.0}, 1e-09, 0.0);
  CM(permutations_list(3), 6, 3, V{0.0, 1.0, 2.0, 0.0, 2.0, 1.0, 1.0, 0.0, 2.0, 1.0, 2.0, 0.0, 2.0, 0.0, 1.0, 2.0, 1.0, 0.0}, 1e-09, 0.0);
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

# ---- gen_combinatorics.py ----
# gen_combinatorics.py -- independent reference + test/catalog generator for combinatorics.hpp
import sys, os, re, math, itertools
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tg import *
import scipy.special as sps

BAD = -2 ** 63
MAXI = 2 ** 63 - 1
def fit(v): return v if 0 <= v <= MAXI else BAD
def ints_(v): return [int(i) for i in v]
# ----------------------------------------------------------------------------- reference (Python big integers, scipy.special, itertools brute force)
def catalan_number(n):
    if n < 0 or n > 60: return BAD
    return fit(math.comb(2 * n, n) // (n + 1))
def bell_number(n):
    if n < 0 or n > 60: return BAD
    return fit(sum(int(sps.stirling2(n, k, exact=True)) for k in range(n + 1)))
def stirling2(n, k):
    if n < 0 or k < 0 or n > 3000: return BAD
    if k > n: return 0
    return fit(int(sps.stirling2(n, k, exact=True)))
def stirling1(n, k):
    if n < 0 or k < 0 or n > 3000: return BAD
    if k > n: return 0
    poly = [1]                                   # coefficients of x(x+1)...(x+n-1), lowest power first
    for i in range(n):
        new = [0] * (len(poly) + 1)
        for d, c in enumerate(poly): new[d + 1] += c; new[d] += i * c
        poly = new
    return fit(poly[k])
def derangements(n):
    if n < 0 or n > 60: return BAD
    return fit(sum((-1) ** j * (math.factorial(n) // math.factorial(j)) for j in range(n + 1)))
def eulerian_number(n, k):
    if n < 0 or k < 0 or n > 3000: return BAD
    if n == 0: return 1 if k == 0 else 0
    if k >= n: return 0
    if n <= 7: return sum(1 for p in itertools.permutations(range(n)) if sum(p[i] < p[i + 1] for i in range(n - 1)) == k)
    return fit(sum((-1) ** j * math.comb(n + 1, j) * (k + 1 - j) ** n for j in range(k + 1)))
def narayana_number(n, k):
    if n < 1 or k < 0 or n > 60: return BAD
    if k < 1 or k > n: return 0
    if n <= 8:      # brute force over Dyck words
        cnt = 0
        for w in itertools.product((1, -1), repeat=2 * n):
            h = 0; ok = True
            for s in w:
                h += s
                if h < 0: ok = False; break
            if ok and h == 0 and sum(1 for i in range(2 * n - 1) if w[i] == 1 and w[i + 1] == -1) == k: cnt += 1
        return cnt
    return fit(math.comb(n, k) * math.comb(n, k - 1) // n)
def multinomial_coefficient(ks):
    if any(k < 0 for k in ks): return BAD
    r = math.factorial(sum(ks))
    for k in ks: r //= math.factorial(k)
    return fit(r)
def partitions_into_k_parts(n, k):
    if n < 0 or k < 0 or n > 3000: return BAD
    if k > n: return 0
    if k == 0: return 1 if n == 0 else 0
    if n <= 30:     # enumerate partitions
        def gen(rem, parts, mx):
            if parts == 0:
                if rem == 0: yield 1
                return
            for first in range(min(mx, rem), 0, -1): yield from gen(rem - first, parts - 1, first)
        return sum(gen(n, k, n))
    m = n - k                                    # partitions of n into k parts = partitions of n - k into parts of size <= k (coin change)
    ways = [1] + [0] * m
    for c in range(1, k + 1):
        for v in range(c, m + 1): ways[v] += ways[v - c]
    return fit(ways[m])
def necklace_count(n, k):
    if n < 0 or k < 0 or n > 400: return BAD
    if n == 0: return 1
    if n <= 8 and k <= 4:
        seen = set()
        for w in itertools.product(range(k), repeat=n): seen.add(min(w[i:] + w[:i] for i in range(n)))
        return len(seen)
    tot = sum(sum(1 for a in range(1, d + 1) if math.gcd(a, d) == 1) * k ** (n // d) for d in range(1, n + 1) if n % d == 0)
    return fit(tot // n)
def next_permutation(a):
    allp = sorted(set(itertools.permutations(a)))
    i = allp.index(tuple(a))
    return list(allp[i + 1]) if i + 1 < len(allp) else []
def permutation_rank(p):
    n = len(p)
    if n > 20 or sorted(p) != list(range(n)): return BAD
    if n <= 8: return list(itertools.permutations(range(n))).index(tuple(p))
    left = sorted(p); r = 0
    for i, x in enumerate(p):
        j = left.index(x); r += j * math.factorial(n - 1 - i); left.pop(j)
    return r
def permutation_unrank(n, rank):
    if n < 0 or n > 20 or rank < 0 or rank >= math.factorial(n): return []
    if n <= 8: return list(next(itertools.islice(itertools.permutations(range(n)), rank, None)))
    pool = list(range(n)); out = []
    for i in range(n, 0, -1):
        q, rank = divmod(rank, math.factorial(i - 1)); out.append(pool.pop(q))
    return out
def combination_rank(c, n):
    k = len(c)
    if n < 0 or n > 120 or k > n or any(v < 0 or v >= n for v in c) or any(c[i] <= c[i - 1] for i in range(1, k)): return BAD
    if n <= 14: return list(itertools.combinations(range(n), k)).index(tuple(c))
    # count combinations lexicographically below c
    r = 0; prev = -1
    for i, v in enumerate(c):
        r += sum(math.comb(n - 1 - u, k - 1 - i) for u in range(prev + 1, v)); prev = v
    return fit(r)
def combination_unrank(n, k, rank):
    if n < 0 or n > 120 or k < 0 or k > n or rank < 0 or rank >= math.comb(n, k): return []
    if n <= 14: return list(next(itertools.islice(itertools.combinations(range(n), k), rank, None)))
    out = []; v = 0
    for i in range(k):
        while rank >= math.comb(n - 1 - v, k - 1 - i): rank -= math.comb(n - 1 - v, k - 1 - i); v += 1
        out.append(v); v += 1
    return out
def combinations_list(n, k):
    if n < 1 or k < 1 or k > n or n > 120 or math.comb(n, k) * k > 2000000: return np.zeros((0, 0))
    return np.array(list(itertools.combinations(range(n), k)), float)
def permutations_list(n):
    if n < 1 or n > 9 or math.factorial(n) * n > 2000000: return np.zeros((0, 0))
    return np.array(list(itertools.permutations(range(n))), float)
def mat_from_rows(flat, cols): return np.array(flat, float).reshape(-1, cols)
true = True; false = False
import itertools as _it
NS = dict(globals())
G = Gen(NS)

def I(v): return 'ints_(%s)' % str(list(v))

G.group('counting_sequences')
for n in list(range(-2, 40)) + [50, 60, 61, 100]: G.case('catalan_number(%d)' % n)
for n in list(range(-2, 30)) + [40, 60, 61]: G.case('bell_number(%d)' % n)
for n in list(range(-1, 13)) + [20, 30, 50, 100, 200, 3000, 3001]:
    for k in sorted(set([-1, 0, 1, 2, 3, n // 2, n - 1, n, n + 1])):
        if n >= 0 and n <= 30 or k in (2, 3, n - 1, n, n + 1, -1): G.case('stirling2(%d, %d)' % (n, k))
for n in list(range(-1, 13)) + [20, 21, 25, 30, 60, 100, 200]:
    for k in sorted(set([-1, 0, 1, 2, 3, n // 2, n - 1, n, n + 1])):
        if n <= 12 or k in (1, 2, 3, n - 1, n, n + 1, -1): G.case('stirling1(%d, %d)' % (n, k))
for n in list(range(-2, 25)) + [60, 61]: G.case('derangements(%d)' % n)
for n in list(range(-1, 10)) + [12, 15, 20, 25, 30, 100]:
    for k in sorted(set([-1, 0, 1, 2, n // 2, n - 2, n - 1, n, n + 1])): G.case('eulerian_number(%d, %d)' % (n, k))
for n in list(range(0, 10)) + [12, 20, 30, 40, 60, 61]:
    for k in sorted(set([-1, 0, 1, 2, n // 2, n - 1, n, n + 1])): G.case('narayana_number(%d, %d)' % (n, k))
for ks in [[], [5], [0], [0, 0], [2, 3, 4], [1, 1, 1, 1, 1], [3, 0, 3], [10, 10], [20, 20, 20], [1, 200], [5, 5, 5, 5, 5], [30, 30, 30], [7, 8, 9, 10], [-1, 3], [3, -1], [34, 34, 34], [25, 25, 25, 25], [33, 33, 33, 1], [64, 1], [0, 62, 1]]:
    G.case('multinomial_coefficient(%s)' % I(ks))
for n, k in [(0, 0), (0, 1), (5, 0), (1, 1), (5, 5), (5, 6), (6, 3), (10, 3), (20, 4), (30, 7), (30, 29), (31, 3), (100, 5), (200, 7), (500, 20), (1000, 40), (3000, 3), (3001, 2), (-1, 2), (4, -1), (2000, 300), (300, 150)]:
    G.case('partitions_into_k_parts(%d, %d)' % (n, k))
for n in [0, 1, 2, 3, 4, 5, 6, 7, 8]:
    for k in [0, 1, 2, 3, 4]: G.case('necklace_count(%d, %d)' % (n, k))
for n, k in [(10, 2), (12, 3), (20, 2), (30, 5), (45, 3), (36, 2), (60, 2), (64, 2), (100, 2), (400, 2), (401, 2), (-1, 2), (5, -1), (30, 100), (13, 7)]: G.case('necklace_count(%d, %d)' % (n, k))

G.group('permutations_combinations')
for a in [[1, 2, 3], [3, 2, 1], [1, 3, 2], [2, 3, 1], [1, 2, 3, 6, 5, 4], [1, 1, 2], [1, 2, 2], [2, 1, 1], [5], [0, 0, 0], [1, 5, 1], [4, 3, 2, 1], [3, 1, 2, 2], [10, -5, 7, 7]]:
    G.case('next_permutation(%s)' % I(a))
G.case('next_permutation(ints_([]))', expect=[])
r = np.random.default_rng(7)
for n in range(0, 8):
    allp = list(itertools.permutations(range(n)))
    for idx in sorted(set([0, len(allp) - 1, len(allp) // 2, len(allp) // 3] + list(r.integers(0, len(allp), 4)))):
        G.case('permutation_rank(%s)' % I(allp[idx])); G.case('permutation_unrank(%d, %d)' % (n, idx))
for n in [8]:
    for idx in [0, 1, 2, 39999, 40319, 12345]: G.case('permutation_unrank(%d, %d)' % (n, idx)); G.case('permutation_rank(%s)' % I(permutation_unrank(n, idx)))
for n in [12, 20]:
    for idx in [0, 1, math.factorial(n) - 1, math.factorial(n) // 2, math.factorial(n) // 7, 123456789012345 % math.factorial(n)]:
        idx = min(idx, MAXI)
        G.case('permutation_unrank(%d, %d)' % (n, idx)); G.case('permutation_rank(%s)' % I(permutation_unrank(n, idx)))
for e in ['permutation_rank(ints_([0, 1, 1]))', 'permutation_rank(ints_([1, 2, 3]))', 'permutation_rank(ints_([0, -1, 2]))', 'permutation_rank(%s)' % I(range(21)), 'permutation_rank(ints_([]))']: G.case(e)
for e in ['permutation_unrank(3, 6)', 'permutation_unrank(3, -1)', 'permutation_unrank(-1, 0)', 'permutation_unrank(21, 0)', 'permutation_unrank(0, 0)', 'permutation_unrank(0, 1)', 'permutation_unrank(1, 0)']: G.case(e)
for n, k in [(4, 2), (5, 3), (6, 1), (6, 6), (7, 3), (10, 4), (12, 5), (14, 7)]:
    allc = list(itertools.combinations(range(n), k))
    for idx in sorted(i for i in set([0, len(allc) - 1, len(allc) // 2, len(allc) // 3, 1]) if i < len(allc)):
        G.case('combination_rank(%s, %d)' % (I(allc[idx]), n)); G.case('combination_unrank(%d, %d, %d)' % (n, k, idx))
for n, k, idx in [(40, 5, 0), (40, 5, 658007), (40, 5, 400000), (60, 8, 2 ** 31 + 5), (100, 10, 10 ** 12), (100, 50, 10 ** 28), (100, 3, 161699), (120, 60, 10 ** 34), (120, 2, 7139), (30, 15, 155117519), (16, 8, 12869), (16, 8, 0)]:
    c = combination_unrank(n, k, idx); G.case('combination_unrank(%d, %d, %d)' % (n, k, min(idx, MAXI)), expect=c) if idx <= MAXI else None
    if idx <= MAXI: G.case('combination_rank(%s, %d)' % (I(c), n))
for e in ['combination_rank(ints_([1, 1]), 5)', 'combination_rank(ints_([3, 1]), 5)', 'combination_rank(ints_([1, 5]), 5)', 'combination_rank(ints_([-1, 2]), 5)', 'combination_rank(ints_([0, 1, 2]), 2)', 'combination_rank(ints_([]), 5)', 'combination_rank(ints_([0]), -1)', 'combination_rank(ints_([0, 1]), 121)',
          'combination_rank(ints_([0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49]), 100)',
          'combination_unrank(5, 2, 10)', 'combination_unrank(5, 2, -1)', 'combination_unrank(5, 6, 0)', 'combination_unrank(5, -1, 0)', 'combination_unrank(-1, 0, 0)', 'combination_unrank(5, 0, 0)', 'combination_unrank(5, 0, 1)', 'combination_unrank(0, 0, 0)', 'combination_unrank(121, 1, 0)']: G.case(e)
for n, k in [(1, 1), (4, 1), (4, 2), (4, 4), (5, 3), (6, 3), (8, 4), (10, 3), (12, 2), (15, 5), (20, 2), (4, 0), (0, 0), (3, 4), (-1, 2), (2000, 2), (2000, 1), (130, 2), (25, 10)]: G.case('combinations_list(%d, %d)' % (n, k))
for n in [0, 1, 2, 3, 4, 5, 6, -1, 9, 10]: G.case('permutations_list(%d)' % n)

# ----------------------------------------------------------------------------- catalog
HDR = ('# Combinatorics: exact counting sequences, lexicographic ranking of permutations / combinations, listing of small sets.\n'
       '# Results are exact 64-bit integers (int_invalid on overflow / invalid arguments). Expected example results come from Python big integers, scipy.special and itertools (see tests/math/combinatorics_test.cpp). See docs/CATALOG.md.')
C = Catalog(NS, 'combinatorics', 'comb', HDR)
OV = ' Exact 64-bit integer; an invalid argument or a result above 2^63 - 1 gives the invalid-integer error value.'
C.fn('catalan_number', 'combinatorics/counting', '(n: int) -> int', 'Catalan number C(n) = binomial(2n, n) / (n + 1): 1, 1, 2, 5, 14, 42, ...', 'Counts Dyck paths, balanced parentheses and binary trees.' + OV + ' Fits up to n = 35.', ['catalan', 'dyck paths', 'balanced parentheses', 'binary trees'], 'catalan_number(10)', formula='C_n=\\frac1{n+1}\\binom{2n}n', see_also=['narayana_number', 'bell_number'])
C.fn('bell_number', 'combinatorics/counting', '(n: int) -> int', 'Bell number B(n): the number of set partitions of n items (1, 1, 2, 5, 15, 52, ...).', 'Computed with the Bell triangle.' + OV + ' Fits up to n = 25.', ['bell number', 'set partitions', 'partition a set'], 'bell_number(10)', see_also=['stirling2'])
C.fn('stirling2', 'combinatorics/counting', '(n: int, k: int) -> int', 'Stirling number of the second kind S(n, k): ways to split n items into k non-empty groups.', 'S(0, 0) = 1; S(n, 0) = 0 for n > 0; 0 when k > n. n <= 3000.' + OV, ['stirling second kind', 'set partition count', 'partition into groups'], 'stirling2(10, 3)', formula='S(n,k)=kS(n-1,k)+S(n-1,k-1)', see_also=['stirling1', 'bell_number'])
C.fn('stirling1', 'combinatorics/counting', '(n: int, k: int) -> int', 'Unsigned Stirling number of the first kind c(n, k): permutations of n items with k cycles.', 'The signed value is (-1)^(n - k) times the result. c(0, 0) = 1; 0 when k > n. n <= 3000.' + OV, ['stirling first kind', 'permutation cycles', 'cycle count'], 'stirling1(10, 3)', formula='c(n,k)=(n-1)c(n-1,k)+c(n-1,k-1)', see_also=['stirling2', 'derangements'])
C.fn('derangements', 'combinatorics/counting', '(n: int) -> int', 'Number of derangements (permutations with no fixed point) of n items: 1, 0, 1, 2, 9, 44, ...', 'Also called the subfactorial !n.' + OV + ' Fits up to n = 20.', ['derangements', 'subfactorial', 'no fixed point', 'hat check problem'], 'derangements(10)', formula='D_n=(n-1)(D_{n-1}+D_{n-2})', see_also=['stirling1'])
C.fn('eulerian_number', 'combinatorics/counting', '(n: int, k: int) -> int', 'Eulerian number A(n, k): permutations of n items with exactly k ascents.', 'k runs from 0 to n - 1 (0 outside that range, except A(0, 0) = 1). n <= 3000.' + OV, ['eulerian number', 'ascents', 'permutation descents'], 'eulerian_number(6, 2)', formula='A(n,k)=(k+1)A(n-1,k)+(n-k)A(n-1,k-1)', see_also=['stirling1'])
C.fn('narayana_number', 'combinatorics/counting', '(n: int, k: int) -> int', 'Narayana number N(n, k) = C(n, k) C(n, k-1) / n: Dyck paths of semilength n with k peaks.', '1 <= k <= n (0 otherwise); n <= 60.' + OV, ['narayana', 'dyck path peaks', 'catalan refinement'], 'narayana_number(6, 3)', formula='N(n,k)=\\frac1n\\binom nk\\binom n{k-1}', see_also=['catalan_number'])
C.fn('multinomial_coefficient', 'combinatorics/counting', '(ks: ints) -> int', 'Multinomial coefficient (k1 + k2 + ...)! / (k1! k2! ...): ways to split into given group sizes.', 'An empty list gives 1; any negative size gives the error value.' + OV, ['multinomial', 'arrangements with repeats', 'group sizes'], 'multinomial_coefficient([2, 3, 4])', formula='\\frac{(k_1+\\dots+k_m)!}{k_1!\\cdots k_m!}', see_also=['choose'])
C.fn('partitions_into_k_parts', 'combinatorics/counting', '(n: int, k: int) -> int', 'Number of ways to write n as a sum of exactly k positive integers, order ignored.', 'p(0, 0) = 1; 0 when k > n. n <= 3000.' + OV + ' See partition_count for all partitions of n.', ['integer partitions', 'partitions into k parts', 'sum of k integers'], 'partitions_into_k_parts(20, 4)', formula='p(n,k)=p(n-1,k-1)+p(n-k,k)', see_also=['partition_count'])
C.fn('necklace_count', 'combinatorics/counting', '(n: int, k: int) -> int', 'Number of necklaces of n beads in k colours, counting rotations as the same.', 'Burnside / Polya count (1/n) sum over d | n of phi(d) k^(n/d); n = 0 gives 1. n <= 400.' + OV, ['necklaces', 'burnside', 'polya counting', 'rotation symmetry'], 'necklace_count(6, 3)', formula='\\frac1n\\sum_{d|n}\\varphi(d)k^{n/d}', see_also=['multinomial_coefficient'])
PM = ' Permutations of 0 .. n-1 are ordered lexicographically like Python itertools.permutations; ranks are 0-based.'
C.fn('next_permutation', 'combinatorics/permutations', '(a: ints) -> ints', 'Next permutation of a sequence in lexicographic order (repeats allowed); empty after the last.', 'Applying it repeatedly walks through all distinct orderings.' + PM, ['next permutation', 'lexicographic order', 'iterate permutations'], 'next_permutation([1, 2, 3, 6, 5, 4])', see_also=['permutation_rank', 'permutations_list'])
C.fn('permutation_rank', 'combinatorics/permutations', '(p: ints) -> int', '0-based lexicographic rank of a permutation of 0 .. n-1 (n <= 20).', 'The error value is returned when p is not a permutation of 0 .. n-1.' + PM, ['permutation rank', 'lehmer code', 'index of permutation'], 'permutation_rank([2, 0, 3, 1])', see_also=['permutation_unrank', 'combination_rank'])
C.fn('permutation_unrank', 'combinatorics/permutations', '(n: int, rank: int) -> ints', 'Permutation of 0 .. n-1 with the given 0-based lexicographic rank (n <= 20).', 'Empty when rank is outside 0 .. n! - 1.' + PM, ['permutation unrank', 'kth permutation', 'factorial number system'], 'permutation_unrank(4, 14)', see_also=['permutation_rank', 'permutations_list'])
C.fn('combination_rank', 'combinatorics/permutations', '(c: ints, n: int) -> int', '0-based lexicographic rank of a combination (increasing values in 0 .. n-1) among all C(n, k).', 'Error value for non-increasing or out-of-range values, n > 120, or a rank above 2^63 - 1. Order matches itertools.combinations.', ['combination rank', 'combinadic', 'index of combination'], 'combination_rank([1, 3, 4], 6)', see_also=['combination_unrank', 'permutation_rank'])
C.fn('combination_unrank', 'combinatorics/permutations', '(n: int, k: int, rank: int) -> ints', 'The k-combination of 0 .. n-1 with the given 0-based lexicographic rank.', 'Empty when rank is outside 0 .. C(n, k) - 1 or n > 120. Order matches itertools.combinations.', ['combination unrank', 'kth combination', 'combinadic'], 'combination_unrank(6, 3, 12)', see_also=['combination_rank', 'combinations_list'])
C.fn('combinations_list', 'combinatorics/permutations', '(n: int, k: int) -> matrix', 'All k-combinations of 0 .. n-1, one per row, in lexicographic order.', 'Needs 1 <= k <= n. Empty matrix when the arguments are invalid or the result would exceed 2,000,000 cells.', ['list combinations', 'enumerate subsets', 'n choose k list'], 'combinations_list(4, 2)', see_also=['combination_unrank', 'permutations_list'])
C.fn('permutations_list', 'combinatorics/permutations', '(n: int) -> matrix', 'All n! permutations of 0 .. n-1, one per row, in lexicographic order.', 'Empty matrix for n < 1 or n > 8 (the result would exceed 2,000,000 cells).', ['list permutations', 'enumerate orderings', 'all permutations'], 'permutations_list(3)', see_also=['permutation_unrank', 'combinations_list'])

if __name__ == '__main__':
    for e in C.entries:
        if len(e['summary']) > 100: print('LONG', e['name'], len(e['summary']))
    here = os.path.dirname(os.path.abspath(__file__))
    root = r'C:\Users\b0owl\Projects\Scrub'
    G.group('catalog_examples')
    TESTX = {'multinomial_coefficient': 'multinomial_coefficient(ints_([2, 3, 4]))', 'next_permutation': 'next_permutation(ints_([1, 2, 3, 6, 5, 4]))', 'permutation_rank': 'permutation_rank(ints_([2, 0, 3, 1]))', 'combination_rank': 'combination_rank(ints_([1, 3, 4]), 6)'}
    toml = C.toml()
    for e in C.entries:
        if e['example']: G.case(TESTX.get(e['name'], e['example']), 1e-9)
    ref_src = open(os.path.join(here, 'tg.py'), encoding='utf-8').read() + '\n# ---- gen_combinatorics.py ----\n' + open(os.path.abspath(__file__), encoding='utf-8').read()
    hdr = ('// Tests for combinatorics.hpp: counting sequences (Catalan, Bell, Stirling, Eulerian, Narayana, derangements, multinomial, partitions, necklaces), ranking / unranking, listing.\n'
           '// Expected values come from Python big integers / scipy.special.stirling2 / itertools brute force (reference source at the end of this file); none from this C++.')
    cpp = G.emit_cpp(hdr, ['<scrub/math/combinatorics.hpp>'], ['using namespace scrub::math::comb;'], ref_src)
    open(os.path.join(root, 'tests', 'math', 'combinatorics_test.cpp'), 'w', encoding='utf-8', newline='\n').write(cpp)
    open(os.path.join(root, 'stdlib', 'math', 'combinatorics.toml'), 'w', encoding='utf-8', newline='\n').write(toml)
    print('cases', G.ncases, 'entries', len(C.entries))

#endif
