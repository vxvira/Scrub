// Tests for ml_distance.hpp: vector and probability distances, 1-D Wasserstein / energy, DTW / Frechet / LCSS / EDR, pdist / cdist / squareform, k-NN, kernels, KDE.
// Expected values come from scipy.spatial / scipy.stats / scikit-learn / numpy (reference source at the end of this file); none from this C++.
#include <scrub/math/ml_distance.hpp>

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
using namespace scrub::math::ml;

namespace {
const V a1{2.5};
const V b1{-1.0};
const V a2{2.004, -0.406};
const V b2{-0.463, 0.722};
const V a5{0.775, -2.023, 0.421, 1.453, -0.17};
const V b5{1.401, 0.889, 2.655, 0.37, 0.099};
const V a8{1.512, -0.73, 0.075, -1.649, -0.773, 1.287, -0.173, -0.072};
const V b8{0.449, -1.94, 1.47, 2.004, -0.171, -0.66, -0.901, 0.56};
const V a20{0.056, 3.015, -0.122, 0.05, -1.141, -2.523, 0.322, -0.512, -0.991, -0.995, 1.299, -0.031, 0.334, -0.298, -0.812, 0.218, -1.887, 1.474, -1.062, 2.036};
const V b20{0.233, 0.33, -0.167, 1.126, 0.606, -0.545, 0.736, -0.856, -0.074, -0.701, 0.376, 0.201, 1.551, -0.469, 2.047, 1.93, 0.522, 0.149, -0.163, -2.099};
const V z5{0.0, 0.0, 0.0, 0.0, 0.0};
const V c5{2.0, 2.0, 2.0, 2.0, 2.0};
const V bin1{1.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0, 0.0};
const V bin2{1.0, 1.0, 0.0, 1.0, 0.0, 1.0, 0.0, 0.0};
const V bin3{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
const V pp{0.1, 0.2, 0.3, 0.4};
const V qq{0.25, 0.25, 0.25, 0.25};
const V pd_{0.5, 0.5, 0.0, 0.0};
const V qd_{0.0, 0.0, 0.5, 0.5};
const V u7{0.535, -2.374, -0.719, 0.293, -0.124, -0.6, -1.134};
const V v11{-2.292, 2.209, 2.657, 0.459, -0.404, 1.089, 3.713, 1.729, 2.588, -1.663, -1.266};
const V var5{0.5, 1.0, 2.0, 4.0, 0.25};
const V s1{0.0, 0.479, 0.841, 0.997, 0.909, 0.598, 0.141, -0.351, -0.757, -0.978, -0.959, -0.706, -0.279, 0.215, 0.657};
const V s2{0.389, 0.876, 0.987, 0.675, 0.075, -0.558, -0.952, -0.938, -0.523, 0.117, 0.706};
const V s3{0.936, 1.591, 0.084, -0.753, 0.197, -0.235, -0.241, -0.12, 0.271};
const V M6{0.642, -0.497, 0.059, -0.733, -0.366, 0.452, -1.223, -0.506, -1.59, 1.347, -0.579, 0.395, -0.773, -0.219, -0.243, 1.614, 1.651, 0.158};
const V M5{-0.178, 1.262, -0.66, -1.558, 0.507, -0.132, -0.491, -2.584, -0.125, 0.277, 1.777, -2.33, -0.871, -0.866, -0.339};
const V Mbin{1.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0, 1.0, 0.0, 1.0, 0.0, 1.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 1.0, 0.0, 0.0, 1.0};
const V D12{-1.314, -1.988, 2.263, -3.923, -0.628, 0.251, -3.236, -1.575, 0.424, -1.673, 1.131, 0.184, -2.692, 3.751, -1.142, -0.301, 1.283, -2.314, 1.477, 2.758, 2.175, -5.32, 1.978, 2.304, 2.899, -3.789, 1.03, 2.353, -0.009, -1.977, -1.667, 2.631, 1.33, 1.467, -0.17, -3.857};
const V Q3{0.3, -0.7, 1.1};
const V Q3b{-2.0, 1.4, 0.2};
const V lab12{0.0, 1.0, 2.0, 0.0, 1.0, 2.0, 0.0, 1.0, 2.0, 1.0, 1.0, 0.0};
const V y12{-1.238, -0.0, 1.23, -2.08, -0.829, 0.717, 0.129, -5.482, 1.289, 1.521, 1.756, 1.896};
const V KD{0.804, 0.655, 0.104, 2.329, 2.527, 1.606, 1.629, 0.163, 2.675, 1.062, 1.406, -0.992, 1.75, 1.364, 1.306, 2.93, 1.472, 1.191, -0.582, -0.389, 0.443, 1.189, -0.511, 3.473, -0.53};
const V GRID{-4.0, -3.5, -3.0, -2.5, -2.0, -1.5, -1.0, -0.5, 0.0, 0.5, 1.0, 1.5, 2.0, 2.5, 3.0, 3.5, 4.0, 4.5, 5.0, 5.5, 6.0};
const V var8{0.5, 1.0, 2.0, 4.0, 0.25, 3.0, 1.5, 0.75};
}  // namespace

TEST(vector_distances) {
  CD(sq_euclidean(a1, b1), 12.25, 1e-12);
  CD(sq_euclidean(a2, b2), 7.358473000000001, 1e-12);
  CD(sq_euclidean(a5, b5), 15.107626, 1e-12);
  CD(sq_euclidean(a8, b8), 22.967124, 1e-12);
  CD(sq_euclidean(a20, b20), 55.568144999999994, 1e-12);
  CD(sq_euclidean(a5, a5), 0.0, 1e-12);
  CD(sq_euclidean(a5, z5), 7.010504000000002, 1e-12);
  CD(sq_euclidean(z5, c5), 20.0, 1e-12);
  CD(sq_euclidean(a5, c5), 25.186504, 1e-12);
  CD(sq_euclidean(bin1, bin2), 4.0, 1e-12);
  CD(sq_euclidean(V{}, V{}), NaN, 1e-09);
  CD(sq_euclidean(a5, a8), NaN, 1e-09);
  CD(sq_euclidean(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(manhattan_distance(a1, b1), 3.5, 1e-12);
  CD(manhattan_distance(a2, b2), 3.595, 1e-12);
  CD(manhattan_distance(a5, b5), 7.1240000000000006, 1e-12);
  CD(manhattan_distance(a8, b8), 11.23, 1e-12);
  CD(manhattan_distance(a20, b20), 25.558999999999997, 1e-12);
  CD(manhattan_distance(a5, a5), 0.0, 1e-12);
  CD(manhattan_distance(a5, z5), 4.842, 1e-12);
  CD(manhattan_distance(z5, c5), 10.0, 1e-12);
  CD(manhattan_distance(a5, c5), 9.543999999999999, 1e-12);
  CD(manhattan_distance(bin1, bin2), 4.0, 1e-12);
  CD(manhattan_distance(V{}, V{}), NaN, 1e-09);
  CD(manhattan_distance(a5, a8), NaN, 1e-09);
  CD(manhattan_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(chebyshev_distance(a1, b1), 3.5, 1e-12);
  CD(chebyshev_distance(a2, b2), 2.467, 1e-12);
  CD(chebyshev_distance(a5, b5), 2.912, 1e-12);
  CD(chebyshev_distance(a8, b8), 3.653, 1e-12);
  CD(chebyshev_distance(a20, b20), 4.135, 1e-12);
  CD(chebyshev_distance(a5, a5), 0.0, 1e-12);
  CD(chebyshev_distance(a5, z5), 2.023, 1e-12);
  CD(chebyshev_distance(z5, c5), 2.0, 1e-12);
  CD(chebyshev_distance(a5, c5), 4.023, 1e-12);
  CD(chebyshev_distance(bin1, bin2), 1.0, 1e-12);
  CD(chebyshev_distance(V{}, V{}), NaN, 1e-09);
  CD(chebyshev_distance(a5, a8), NaN, 1e-09);
  CD(chebyshev_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(canberra_distance(a1, b1), 1.0, 1e-12);
  CD(canberra_distance(a2, b2), 2.0, 1e-12);
  CD(canberra_distance(a5, b5), 3.60802740329012, 1e-12);
  CD(canberra_distance(a8, b8), 6.213718229648514, 1e-12);
  CD(canberra_distance(a20, b20), 13.57459270380387, 1e-12);
  CD(canberra_distance(a5, a5), 0.0, 1e-12);
  CD(canberra_distance(a5, z5), 5.0, 1e-12);
  CD(canberra_distance(z5, c5), 5.0, 1e-12);
  CD(canberra_distance(a5, c5), 3.252064246315245, 1e-12);
  CD(canberra_distance(bin1, bin2), 4.0, 1e-12);
  CD(canberra_distance(V{}, V{}), NaN, 1e-09);
  CD(canberra_distance(a5, a8), NaN, 1e-09);
  CD(canberra_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(braycurtis_distance(a1, b1), 2.3333333333333335, 1e-12);
  CD(braycurtis_distance(a2, b2), 1.935918147549812, 1e-12);
  CD(braycurtis_distance(a5, b5), 0.8603864734299518, 1e-12);
  CD(braycurtis_distance(a8, b8), 1.1620447019867548, 1e-12);
  CD(braycurtis_distance(a20, b20), 0.9813399884814743, 1e-12);
  CD(braycurtis_distance(a5, a5), 0.0, 1e-12);
  CD(braycurtis_distance(a5, z5), 1.0, 1e-12);
  CD(braycurtis_distance(z5, c5), 1.0, 1e-12);
  CD(braycurtis_distance(a5, c5), 0.9087792801371165, 1e-12);
  CD(braycurtis_distance(bin1, bin2), 0.5, 1e-12);
  CD(braycurtis_distance(V{}, V{}), NaN, 1e-09);
  CD(braycurtis_distance(a5, a8), NaN, 1e-09);
  CD(braycurtis_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(cosine_distance(a1, b1), 2.0, 1e-12);
  CD(cosine_distance(a2, b2), 1.6962113044900329, 1e-12);
  CD(cosine_distance(a5, b5), 0.8891372339106473, 1e-12);
  CD(cosine_distance(a8, b8), 1.1774336836384864, 1e-12);
  CD(cosine_distance(a20, b20), 1.0696779330946509, 1e-12);
  CD(cosine_distance(a5, a5), 0.0, 1e-12);
  CD(cosine_distance(a5, z5), NaN, 1e-12);
  CD(cosine_distance(z5, c5), NaN, 1e-12);
  CD(cosine_distance(a5, c5), 0.9229796975391878, 1e-12);
  CD(cosine_distance(bin1, bin2), 0.5, 1e-12);
  CD(cosine_distance(V{}, V{}), NaN, 1e-09);
  CD(cosine_distance(a5, a8), NaN, 1e-09);
  CD(cosine_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(correlation_distance(a1, b1), NaN, 1e-12);
  CD(correlation_distance(a2, b2), 2.0, 1e-12);
  CD(correlation_distance(a5, b5), 0.9190291962157565, 1e-12);
  CD(correlation_distance(a8, b8), 1.1728862334291568, 1e-12);
  CD(correlation_distance(a20, b20), 1.056678478195657, 1e-12);
  CD(correlation_distance(a5, a5), 0.0, 1e-12);
  CD(correlation_distance(a5, z5), NaN, 1e-12);
  CD(correlation_distance(z5, c5), NaN, 1e-12);
  CD(correlation_distance(a5, c5), NaN, 1e-12);
  CD(correlation_distance(bin1, bin2), 1.0, 1e-12);
  CD(correlation_distance(V{}, V{}), NaN, 1e-09);
  CD(correlation_distance(a5, a8), NaN, 1e-09);
  CD(correlation_distance(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(hamming_fraction(a1, b1), 1.0, 1e-12);
  CD(hamming_fraction(a2, b2), 1.0, 1e-12);
  CD(hamming_fraction(a5, b5), 1.0, 1e-12);
  CD(hamming_fraction(a8, b8), 1.0, 1e-12);
  CD(hamming_fraction(a20, b20), 1.0, 1e-12);
  CD(hamming_fraction(a5, a5), 0.0, 1e-12);
  CD(hamming_fraction(a5, z5), 1.0, 1e-12);
  CD(hamming_fraction(z5, c5), 1.0, 1e-12);
  CD(hamming_fraction(a5, c5), 1.0, 1e-12);
  CD(hamming_fraction(bin1, bin2), 0.5, 1e-12);
  CD(hamming_fraction(V{}, V{}), NaN, 1e-09);
  CD(hamming_fraction(a5, a8), NaN, 1e-09);
  CD(hamming_fraction(V{1.0, NaN, 3.0}, V{1.0, 2.0, 3.0}), NaN, 1e-09);
  CD(minkowski_distance(a1, b1, 0.5), 3.5, 1e-12);
  CD(minkowski_distance(a5, b5, 0.5), 30.82072943121246, 1e-12);
  CD(minkowski_distance(a20, b20, 0.5), 416.56220061119114, 1e-12);
  CD(minkowski_distance(a5, z5, 0.5), 20.877799509818963, 1e-12);
  CD(minkowski_distance(a1, b1, 1.0), 3.5, 1e-12);
  CD(minkowski_distance(a5, b5, 1.0), 7.1240000000000006, 1e-12);
  CD(minkowski_distance(a20, b20, 1.0), 25.558999999999997, 1e-12);
  CD(minkowski_distance(a5, z5, 1.0), 4.842, 1e-12);
  CD(minkowski_distance(a1, b1, 1.5), 3.4999999999999996, 1e-12);
  CD(minkowski_distance(a5, b5, 1.5), 4.663264226054512, 1e-12);
  CD(minkowski_distance(a20, b20, 1.5), 10.944554556596135, 1e-12);
  CD(minkowski_distance(a5, z5, 1.5), 3.173857941734055, 1e-12);
  CD(minkowski_distance(a1, b1, 2.0), 3.5, 1e-12);
  CD(minkowski_distance(a5, b5, 2.0), 3.886852968662437, 1e-12);
  CD(minkowski_distance(a20, b20, 2.0), 7.454404402767534, 1e-12);
  CD(minkowski_distance(a5, z5, 2.0), 2.647735636350427, 1e-12);
  CD(minkowski_distance(a1, b1, 3.0), 3.4999999999999996, 1e-12);
  CD(minkowski_distance(a5, b5, 3.0), 3.343512556723482, 1e-12);
  CD(minkowski_distance(a20, b20, 3.0), 5.352141613878264, 1e-12);
  CD(minkowski_distance(a5, z5, 3.0), 2.2825259708798473, 1e-12);
  CD(minkowski_distance(a1, b1, 7.0), 3.4999999999999996, 1e-12);
  CD(minkowski_distance(a5, b5, 7.0), 2.973451384166472, 1e-12);
  CD(minkowski_distance(a20, b20, 7.0), 4.222519581489049, 1e-12);
  CD(minkowski_distance(a5, z5, 7.0), 2.050687862226817, 1e-12);
  CD(minkowski_distance(a5, b5, 0.0), NaN, 1e-09);
  CD(minkowski_distance(a5, b5, -1.0), NaN, 1e-09);
  CD(minkowski_distance(a5, b5, NaN), NaN, 1e-09);
  CD(minkowski_distance(a5, b5, Inf), NaN, 1e-09);
  CD(jaccard_distance(bin1, bin2), 0.6666666666666666, 1e-12);
  CD(dice_distance(bin1, bin2), 0.5, 1e-12);
  CD(jaccard_distance(bin1, bin1), 0.0, 1e-12);
  CD(dice_distance(bin1, bin1), 0.0, 1e-12);
  CD(jaccard_distance(bin3, bin3), 0.0, 1e-12);
  CD(dice_distance(bin3, bin3), NaN, 1e-12);
  CD(jaccard_distance(bin1, bin3), 1.0, 1e-12);
  CD(dice_distance(bin1, bin3), 1.0, 1e-12);
  CD(jaccard_distance(a5, b5), 0.0, 1e-12);
  CD(dice_distance(a5, b5), 0.0, 1e-12);
  CD(jaccard_distance(a5, z5), 1.0, 1e-12);
  CD(dice_distance(a5, z5), 1.0, 1e-12);
  CD(seuclidean_distance(a1, b1, V{0.5}), 4.949747468305833, 1e-12);
  CD(seuclidean_distance(a5, b5, var5), 3.513052839056082, 1e-12);
  CD(seuclidean_distance(a8, b8, var8), 3.4106098794790354, 1e-12);
  CD(seuclidean_distance(a5, a5, var5), 0.0, 1e-12);
  CD(seuclidean_distance(a5, b5, V{1.0, 1.0, 0.0, 1.0, 1.0}), NaN, 1e-09);
  CD(seuclidean_distance(a5, b5, V{1.0, 1.0}), NaN, 1e-09);
  CD(seuclidean_distance(a5, b5, V{1.0, 1.0, -1.0, 1.0, 1.0}), NaN, 1e-09);
  CD(braycurtis_distance(V{1.0, -1.0}, V{-1.0, 1.0}), NaN, 1e-09);
  CD(wasserstein_1d(u7, v11), 1.455948051948052, 1e-12);
  CD(energy_distance(u7, v11), 1.0416183549824427, 1e-12);
  CD(wasserstein_1d(v11, u7), 1.455948051948052, 1e-12);
  CD(energy_distance(v11, u7), 1.0416183549824427, 1e-12);
  CD(wasserstein_1d(a5, b5), 0.9916, 1e-12);
  CD(energy_distance(a5, b5), 0.676697864633841, 1e-12);
  CD(wasserstein_1d(a1, b1), 3.5, 1e-12);
  CD(energy_distance(a1, b1), 2.6457513110645907, 1e-12);
  CD(wasserstein_1d(a5, a5), 0.0, 1e-12);
  CD(energy_distance(a5, a5), 0.0, 1e-12);
  CD(wasserstein_1d(u7, u7), 0.0, 1e-12);
  CD(energy_distance(u7, u7), 0.0, 1e-12);
  CD(wasserstein_1d(V{}, u7), NaN, 1e-09);
  CD(energy_distance(u7, V{}), NaN, 1e-09);
  CD(wasserstein_1d(V{1.0, NaN}, u7), NaN, 1e-09);
  CD(wasserstein_1d(V{0.0, 1.0}, V{5.0, 6.0}), 5.0, 1e-12);
  CD(energy_distance(V{0.0, 1.0}, V{5.0, 6.0}), 3.0, 1e-12);
  CD(hellinger_distance(pp, qq), 0.16789959640267477, 1e-12);
  CD(hellinger_distance(pp, pp), 0.0, 1e-12);
  CD(hellinger_distance(pd_, qd_), 1.0, 1e-12);
  CD(hellinger_distance(pd_, pp), 0.6783549485580415, 1e-12);
  CD(hellinger_distance(qq, pd_), 0.541196100146197, 1e-12);
  CD(hellinger_distance(V{0.5, -0.5}, V{0.5, 0.5}), NaN, 1e-09);
  CD(hellinger_distance(V{}, V{}), NaN, 1e-09);
  CD(hellinger_distance(pp, V{0.5, 0.5}), NaN, 1e-09);
  CD(total_variation_distance(pp, qq), 0.2, 1e-12);
  CD(total_variation_distance(pp, pp), 0.0, 1e-12);
  CD(total_variation_distance(pd_, qd_), 1.0, 1e-12);
  CD(total_variation_distance(pd_, pp), 0.7, 1e-12);
  CD(total_variation_distance(qq, pd_), 0.5, 1e-12);
  CD(total_variation_distance(V{0.5, -0.5}, V{0.5, 0.5}), NaN, 1e-09);
  CD(total_variation_distance(V{}, V{}), NaN, 1e-09);
  CD(total_variation_distance(pp, V{0.5, 0.5}), NaN, 1e-09);
  CD(bhattacharyya_distance(pp, qq), 0.028595249314148107, 1e-12);
  CD(bhattacharyya_distance(pp, pp), -0.0, 1e-12);
  CD(bhattacharyya_distance(pd_, qd_), Inf, 1e-12);
  CD(bhattacharyya_distance(pd_, pp), 0.6164925497574524, 1e-12);
  CD(bhattacharyya_distance(qq, pd_), 0.3465735902799726, 1e-12);
  CD(bhattacharyya_distance(V{0.5, -0.5}, V{0.5, 0.5}), NaN, 1e-09);
  CD(bhattacharyya_distance(V{}, V{}), NaN, 1e-09);
  CD(bhattacharyya_distance(pp, V{0.5, 0.5}), NaN, 1e-09);
  CD(chi_square_distance(pp, qq), 0.05450105450105451, 1e-12);
  CD(chi_square_distance(pp, pp), 0.0, 1e-12);
  CD(chi_square_distance(pd_, qd_), 1.0, 1e-12);
  CD(chi_square_distance(pd_, pp), 0.5476190476190477, 1e-12);
  CD(chi_square_distance(qq, pd_), 0.3333333333333333, 1e-12);
  CD(chi_square_distance(V{0.5, -0.5}, V{0.5, 0.5}), NaN, 1e-09);
  CD(chi_square_distance(V{}, V{}), NaN, 1e-09);
  CD(chi_square_distance(pp, V{0.5, 0.5}), NaN, 1e-09);
  CD(chi_square_distance(V{0.0, 1.0}, V{0.0, 3.0}), 0.5, 1e-12);
}

TEST(alignment) {
  CD(dtw_distance(s1, s2, -1), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s1, s2, -1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s2, 0), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s1, s2, 0);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s2, 1), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s1, s2, 1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s2, 3), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s1, s2, 3);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s2, 10), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s1, s2, 10);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s2), 1.7679999999999998, 1e-12);
  CD(dtw_distance(s2, s1, -1), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s2, s1, -1);
    CV(std::get<0>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s2, s1, 0), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s2, s1, 0);
    CV(std::get<0>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s2, s1, 1), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s2, s1, 1);
    CV(std::get<0>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s2, s1, 3), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s2, s1, 3);
    CV(std::get<0>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s2, s1, 10), 1.7679999999999998, 1e-12);
  { auto r_ = dtw_path(s2, s1, 10);
    CV(std::get<0>(r_), V{0.0, 0.0, 1.0, 2.0, 2.0, 3.0, 4.0, 5.0, 6.0, 6.0, 7.0, 8.0, 8.0, 9.0, 10.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s2, s1), 1.7679999999999998, 1e-12);
  CD(dtw_distance(s1, s3, -1), 4.669000000000001, 1e-12);
  { auto r_ = dtw_path(s1, s3, -1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 12.0, 12.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 3.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s3, 0), 5.523000000000001, 1e-12);
  { auto r_ = dtw_path(s1, s3, 0);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s3, 1), 5.523000000000001, 1e-12);
  { auto r_ = dtw_path(s1, s3, 1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s3, 3), 5.523000000000001, 1e-12);
  { auto r_ = dtw_path(s1, s3, 3);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s3, 10), 4.669000000000001, 1e-12);
  { auto r_ = dtw_path(s1, s3, 10);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 12.0, 12.0, 12.0, 13.0, 14.0}, 1e-12, 14.0);
    CV(std::get<1>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 3.0, 3.0, 3.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 8.0}, 1e-12, 14.0);
  }
  CD(dtw_distance(s1, s3), 4.669000000000001, 1e-12);
  CD(dtw_distance(a5, b5, -1), 6.017, 1e-12);
  { auto r_ = dtw_path(a5, b5, -1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, b5, 0), 7.1240000000000006, 1e-12);
  { auto r_ = dtw_path(a5, b5, 0);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, b5, 1), 6.017, 1e-12);
  { auto r_ = dtw_path(a5, b5, 1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, b5, 3), 6.017, 1e-12);
  { auto r_ = dtw_path(a5, b5, 3);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, b5, 10), 6.017, 1e-12);
  { auto r_ = dtw_path(a5, b5, 10);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, b5), 6.017, 1e-12);
  CD(dtw_distance(a1, b1, -1), 3.5, 1e-12);
  { auto r_ = dtw_path(a1, b1, -1);
    CV(std::get<0>(r_), V{0.0}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{0.0}, 1e-12, 0.0);
  }
  CD(dtw_distance(a1, b1, 0), 3.5, 1e-12);
  { auto r_ = dtw_path(a1, b1, 0);
    CV(std::get<0>(r_), V{0.0}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{0.0}, 1e-12, 0.0);
  }
  CD(dtw_distance(a1, b1, 1), 3.5, 1e-12);
  { auto r_ = dtw_path(a1, b1, 1);
    CV(std::get<0>(r_), V{0.0}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{0.0}, 1e-12, 0.0);
  }
  CD(dtw_distance(a1, b1, 3), 3.5, 1e-12);
  { auto r_ = dtw_path(a1, b1, 3);
    CV(std::get<0>(r_), V{0.0}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{0.0}, 1e-12, 0.0);
  }
  CD(dtw_distance(a1, b1, 10), 3.5, 1e-12);
  { auto r_ = dtw_path(a1, b1, 10);
    CV(std::get<0>(r_), V{0.0}, 1e-12, 0.0);
    CV(std::get<1>(r_), V{0.0}, 1e-12, 0.0);
  }
  CD(dtw_distance(a1, b1), 3.5, 1e-12);
  CD(dtw_distance(a5, a5, -1), 0.0, 1e-12);
  { auto r_ = dtw_path(a5, a5, -1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, a5, 0), 0.0, 1e-12);
  { auto r_ = dtw_path(a5, a5, 0);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, a5, 1), 0.0, 1e-12);
  { auto r_ = dtw_path(a5, a5, 1);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, a5, 3), 0.0, 1e-12);
  { auto r_ = dtw_path(a5, a5, 3);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, a5, 10), 0.0, 1e-12);
  { auto r_ = dtw_path(a5, a5, 10);
    CV(std::get<0>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-12, 4.0);
  }
  CD(dtw_distance(a5, a5), 0.0, 1e-12);
  CD(dtw_distance(a8, b5, -1), 7.252, 1e-12);
  { auto r_ = dtw_path(a8, b5, -1);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0, 4.0, 4.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a8, b5, 0), 7.252, 1e-12);
  { auto r_ = dtw_path(a8, b5, 0);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0, 4.0, 4.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a8, b5, 1), 7.252, 1e-12);
  { auto r_ = dtw_path(a8, b5, 1);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0, 4.0, 4.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a8, b5, 3), 7.252, 1e-12);
  { auto r_ = dtw_path(a8, b5, 3);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0, 4.0, 4.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a8, b5, 10), 7.252, 1e-12);
  { auto r_ = dtw_path(a8, b5, 10);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 4.0, 4.0, 4.0, 4.0, 4.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a8, b5), 7.252, 1e-12);
  CD(dtw_distance(a1, a8, -1), 20.523, 1e-12);
  { auto r_ = dtw_path(a1, a8, -1);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a1, a8, 0), 20.523, 1e-12);
  { auto r_ = dtw_path(a1, a8, 0);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a1, a8, 1), 20.523, 1e-12);
  { auto r_ = dtw_path(a1, a8, 1);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a1, a8, 3), 20.523, 1e-12);
  { auto r_ = dtw_path(a1, a8, 3);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a1, a8, 10), 20.523, 1e-12);
  { auto r_ = dtw_path(a1, a8, 10);
    CV(std::get<0>(r_), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-12, 7.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0}, 1e-12, 7.0);
  }
  CD(dtw_distance(a1, a8), 20.523, 1e-12);
  CD(dtw_distance(V{}, s1), NaN, 1e-09);
  CD(dtw_distance(s1, V{1.0, NaN}), NaN, 1e-09);
  { auto r_ = dtw_path(V{}, s1);
    CV(std::get<0>(r_), V{}, 1e-09, 0.0);
    CV(std::get<1>(r_), V{}, 1e-09, 0.0);
  }
  CD(dtw_distance(V{1.0, 2.0, 3.0}, V{1.0, 2.0, 2.0, 3.0}), 0.0, 1e-12);
  CD(discrete_frechet(s1, s2), 0.389, 1e-12);
  CD(discrete_frechet(s2, s1), 0.389, 1e-12);
  CD(discrete_frechet(a5, b5), 2.1220000000000003, 1e-12);
  CD(discrete_frechet(a1, b1), 3.5, 1e-12);
  CD(discrete_frechet(a8, b5), 1.748, 1e-12);
  CD(discrete_frechet(a5, a5), 0.0, 1e-12);
  CD(discrete_frechet(s3, s1), 0.936, 1e-12);
  CD(discrete_frechet(V{}, s1), NaN, 1e-09);
  CD(discrete_frechet(s1, V{NaN}), NaN, 1e-09);
  CI(lcss_length(s1, s2, 0.0), 0LL);
  CI(edr_distance(s1, s2, 0.0), 15LL);
  CI(lcss_length(s1, s2, 0.1), 9LL);
  CI(edr_distance(s1, s2, 0.1), 6LL);
  CI(lcss_length(s1, s2, 0.5), 11LL);
  CI(edr_distance(s1, s2, 0.5), 4LL);
  CI(lcss_length(s1, s2, 2.0), 11LL);
  CI(edr_distance(s1, s2, 2.0), 4LL);
  CI(lcss_length(a5, b5, 0.0), 0LL);
  CI(edr_distance(a5, b5, 0.0), 5LL);
  CI(lcss_length(a5, b5, 0.1), 1LL);
  CI(edr_distance(a5, b5, 0.1), 5LL);
  CI(lcss_length(a5, b5, 0.5), 3LL);
  CI(edr_distance(a5, b5, 0.5), 3LL);
  CI(lcss_length(a5, b5, 2.0), 4LL);
  CI(edr_distance(a5, b5, 2.0), 2LL);
  CI(lcss_length(a8, b5, 0.0), 0LL);
  CI(edr_distance(a8, b5, 0.0), 8LL);
  CI(lcss_length(a8, b5, 0.1), 1LL);
  CI(edr_distance(a8, b5, 0.1), 8LL);
  CI(lcss_length(a8, b5, 0.5), 3LL);
  CI(edr_distance(a8, b5, 0.5), 6LL);
  CI(lcss_length(a8, b5, 2.0), 5LL);
  CI(edr_distance(a8, b5, 2.0), 3LL);
  CI(lcss_length(a5, a5, 0.0), 5LL);
  CI(edr_distance(a5, a5, 0.0), 0LL);
  CI(lcss_length(a5, a5, 0.1), 5LL);
  CI(edr_distance(a5, a5, 0.1), 0LL);
  CI(lcss_length(a5, a5, 0.5), 5LL);
  CI(edr_distance(a5, a5, 0.5), 0LL);
  CI(lcss_length(a5, a5, 2.0), 5LL);
  CI(edr_distance(a5, a5, 2.0), 0LL);
  CI(lcss_length(a1, b1, 0.0), 0LL);
  CI(edr_distance(a1, b1, 0.0), 1LL);
  CI(lcss_length(a1, b1, 0.1), 0LL);
  CI(edr_distance(a1, b1, 0.1), 1LL);
  CI(lcss_length(a1, b1, 0.5), 0LL);
  CI(edr_distance(a1, b1, 0.5), 1LL);
  CI(lcss_length(a1, b1, 2.0), 0LL);
  CI(edr_distance(a1, b1, 2.0), 1LL);
  CI(lcss_length(V{}, s1, 0.1), INT64_MIN);
  CI(lcss_length(s1, s2, -1.0), INT64_MIN);
  CI(edr_distance(V{}, V{1.0, 2.0, 3.0}, 0.1), 3LL);
  CI(edr_distance(V{1.0, NaN}, s1, 0.1), INT64_MIN);
  CI(edr_distance(V{}, V{}, 0.1), 0LL);
}

TEST(pairwise_and_neighbours) {
  CV(pdist(MR(M6, 3), "euclidean"), V{1.43604839751312, 2.489479262817829, 0.7852674703564384, 1.473333974358835, 2.3597646069046805, 2.104629183490527, 2.091654369153757, 0.7115012297951424, 3.108558186683981, 3.248146240550139, 1.4488885395364268, 3.9694737686499453, 2.242998885421034, 2.2583972192685677, 3.0586712801476397}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "euclidean"), V{1.6592796629863213, 3.895627035536128, 1.8058654434923993, 2.2609011477727194, 3.2699876146554443, 3.132304104010337, 1.5491762327120824, 4.9467332654995655, 1.7724897743005459, 3.502489685923429}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "euclidean"), 6, 5, V{2.069647796123775, 2.4257982191435463, 2.3818299687425215, 3.3183764102343787, 1.6073997635933632, 2.048158441136818, 1.3355935010324063, 2.304564383999718, 3.6540488502481736, 0.9458990432387592, 2.2544952871984454, 1.8066980932076064, 2.6457764455826576, 2.830139395860211, 1.3485195586271637, 2.613030998668022, 3.1458146798563966, 2.7692361762767725, 3.7578266325098078, 2.353858321989665, 1.6496287461122883, 1.0749986046502573, 2.3846746109270343, 3.0727975852633054, 0.6613841546332964, 2.007911601639873, 3.384437914927677, 4.737756747660226, 2.8272935822089647, 3.571767489633109}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "sqeuclidean"), V{2.062235, 6.197507000000002, 0.6166449999999999, 2.170713, 5.568489000000001, 4.429464000000001, 4.375018000000001, 0.5062340000000001, 9.663134000000001, 10.550454000000002, 2.099278, 15.756722, 5.0310440000000005, 5.100358, 9.35547}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "sqeuclidean"), V{2.753209, 15.175910000000002, 3.2611499999999998, 5.111674000000001, 10.692819000000002, 9.811329, 2.399947, 24.470169999999996, 3.1417200000000003, 12.267434}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "sqeuclidean"), 6, 5, V{4.283442, 5.884497000000001, 5.673114000000001, 11.011622000000003, 2.5837339999999998, 4.194953, 1.7838100000000001, 5.311017, 13.352073, 0.894725, 5.082749000000001, 3.2641580000000006, 7.000133000000002, 8.009689, 1.8185050000000005, 6.8279309999999995, 9.896150000000002, 7.668669, 14.121261, 5.540649, 2.7212750000000003, 1.1556220000000001, 5.686673000000002, 9.442085, 0.437429, 4.031709, 11.45442, 22.446339000000002, 7.993589, 12.757523}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "cityblock"), V{1.899, 3.523, 1.123, 1.995, 3.2190000000000003, 2.6720000000000006, 2.35, 0.8820000000000001, 4.6579999999999995, 4.628, 2.084, 6.742, 3.118, 2.734, 4.6579999999999995}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "cityblock"), V{2.6630000000000003, 4.694, 2.6399999999999997, 3.1420000000000003, 4.165, 5.303, 2.267, 7.334, 2.312, 5.782}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "cityblock"), 6, 5, V{3.298, 3.395, 3.4040000000000004, 5.0280000000000005, 2.28, 3.295, 2.282, 3.037, 5.935, 1.429, 3.7430000000000003, 2.806, 4.275, 4.523, 1.963, 4.420999999999999, 4.518, 4.3629999999999995, 6.151, 3.239, 2.4930000000000003, 1.622, 2.765, 5.133000000000001, 0.841, 2.999, 4.606000000000001, 6.623, 3.951, 5.4990000000000006}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "manhattan"), V{1.899, 3.523, 1.123, 1.995, 3.2190000000000003, 2.6720000000000006, 2.35, 0.8820000000000001, 4.6579999999999995, 4.628, 2.084, 6.742, 3.118, 2.734, 4.6579999999999995}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "manhattan"), V{2.6630000000000003, 4.694, 2.6399999999999997, 3.1420000000000003, 4.165, 5.303, 2.267, 7.334, 2.312, 5.782}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "manhattan"), 6, 5, V{3.298, 3.395, 3.4040000000000004, 5.0280000000000005, 2.28, 3.295, 2.282, 3.037, 5.935, 1.429, 3.7430000000000003, 2.806, 4.275, 4.523, 1.963, 4.420999999999999, 4.518, 4.3629999999999995, 6.151, 3.239, 2.4930000000000003, 1.622, 2.765, 5.133000000000001, 0.841, 2.999, 4.606000000000001, 6.623, 3.951, 5.4990000000000006}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "chebyshev"), V{1.375, 1.8650000000000002, 0.705, 1.415, 2.148, 2.0420000000000003, 2.08, 0.6950000000000001, 2.347, 2.5700000000000003, 1.347, 2.837, 2.12, 2.23, 2.387}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "chebyshev"), V{1.3800000000000001, 3.846, 1.67, 2.128, 3.091, 2.198, 1.373, 4.361, 1.718, 2.643}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "chebyshev"), 6, 5, V{1.759, 2.2, 2.087, 2.3890000000000002, 1.513, 1.6280000000000001, 0.873, 2.218, 2.782, 0.791, 1.768, 1.4580000000000002, 2.0780000000000003, 2.283, 1.2510000000000001, 1.841, 2.9050000000000002, 2.005, 2.725, 2.218, 1.481, 0.785, 2.365, 2.087, 0.647, 1.792, 3.172, 4.235, 2.488, 2.517}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "canberra"), V{1.920876295088584, 2.008973080757727, 1.170745756262065, 2.388268156424581, 1.8870722619864693, 1.411061706159359, 1.2926931654204383, 1.2778424762488507, 2.4819672131147543, 2.0672811059907836, 1.3561738545661783, 3.0, 2.451127819548872, 1.518743667679838, 3.0}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "canberra"), V{1.8883923415643542, 2.1493911437357784, 1.7279920674486964, 1.981950491960025, 1.547979179366228, 2.448812137128842, 1.722322887193755, 2.8981670061099796, 1.238179379473259, 2.7459722742600228}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "canberra"), 6, 5, V{3.0, 3.0, 2.677377474845829, 2.3971708378672467, 2.2707263389581804, 2.6092206366630077, 2.3601047577477083, 1.9495768250803145, 3.0, 1.4918790685623602, 2.1592291220556747, 1.9671501615617175, 1.9537904931626817, 2.188775510204082, 1.0790125525213732, 3.0, 3.0, 2.6338918748024027, 2.6588669950738915, 2.1986159169550175, 2.087451222877824, 1.6327653367653367, 1.3874922909666525, 2.8111154294597744, 0.8208725232596541, 2.1335393065568145, 2.5301204819277108, 3.0, 1.743789441726979, 3.0}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "braycurtis"), V{1.2962457337883961, 1.1309791332263242, 0.31912475134981527, 1.9350145489815715, 0.8875103391232424, 0.6737266767523955, 0.976724854530341, 0.3834782608695652, 1.6779538904899132, 1.9251247920133112, 0.45761967501097933, 2.2715633423180592, 2.0459317585301835, 0.5961622328826864, 1.97540288379983}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "braycurtis"), V{0.6197346986269492, 1.6909221902017288, 0.4308093994778067, 1.2855973813420623, 0.9502623773671004, 0.8798739007798241, 0.695612150966554, 2.109896432681243, 0.43821076573161477, 1.3852419741255393}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "braycurtis"), 6, 5, V{1.8021857923497266, 3.398398398398398, 1.0321406913280777, 1.1248322147651009, 1.2179487179487178, 1.6352357320099253, 0.8292151162790699, 0.6747389469006887, 1.5847797062750333, 0.4845710410308579, 0.8493306103925574, 0.6230017761989344, 0.6557754256787851, 0.7370050513280103, 0.36385542168674695, 2.088332546055739, 8.274725274725274, 1.017253439030077, 1.2930418330880808, 1.6383409205867476, 0.8605453917846048, 0.541750167000668, 0.6234498308906425, 1.1093581154095529, 0.25400181214134704, 0.6182230467944754, 2.0562500000000004, 3.1704164672091912, 0.5274329195034041, 3.2176711527208894}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "cosine"), V{1.3439886967859211, 1.3726071037507803, 0.048724062337415, 1.5879911157079438, 0.8805854933392552, 0.8124912880148747, 1.42010719797418, 0.3163678225996741, 1.7923994930773992, 1.631087670801986, 0.16925595958534723, 1.6392541642148628, 1.7927718491905367, 0.635595970792775, 1.8481735320953148}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "cosine"), V{0.5743051891933917, 1.8179070929036336, 0.11678992772951602, 1.3904927480859612, 1.1221297131367804, 0.8394128223672267, 0.540342183308973, 1.5724207089533342, 0.19295015786645675, 1.2640498254658592}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "cosine"), 6, 5, V{1.6679816359860309, 1.941669696595233, 0.5513686583540456, 1.351755227944584, 1.1434417276879971, 1.468914488675789, 0.4169309519249742, 0.49302230110060674, 1.6922649723940828, 0.32718111153986507, 0.7883201942922002, 0.4533850390336761, 0.613265529186471, 0.594892798056525, 0.2251716448648452, 1.564925062355159, 1.9793304676214545, 0.8035741962370387, 1.3526512688172865, 1.4164480729841598, 0.9820735299842216, 0.18432726947859912, 0.5585006585875834, 1.015014401240757, 0.11611652088916291, 0.490597376542253, 1.4464806351471795, 1.8333597670244401, 0.5577055064877343, 1.979775855768633}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "correlation"), V{1.3155035824891785, 1.6397800177359656, 0.0002056322238472852, 1.8908496472062082, 1.0080426507524891, 1.5274506202580074, 1.296195833987302, 0.2878390507315589, 1.9463562096774791, 1.6552337506460155, 0.7792067947965411, 0.2263212456794288, 1.8814539210769559, 1.0283189545013136, 1.4471187709453404}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "correlation"), V{0.44595377319863694, 1.994490286099858, 0.09295450091668811, 1.6880635663930952, 1.6382620631882212, 0.8479585800568478, 0.7771252796340989, 1.8579116071008386, 0.39179650715574543, 1.9296274536300422}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "correlation"), 6, 5, V{1.7104351888755414, 1.979486406051, 0.2197045352192889, 1.3480900193591487, 1.0218610781794395, 1.4436726760467633, 0.49975054089660587, 0.6527182135302336, 1.7797560624847522, 0.044405141773321666, 0.004595301912631133, 0.5282165005248921, 1.9798821685672388, 0.05680564413581335, 1.754388131799441, 1.7245604308791904, 1.9751986436438207, 0.2071825200861832, 1.3670288523611072, 1.0015828156185598, 0.686827199567345, 0.035879125993521166, 1.411002787513841, 1.1157910784593363, 0.5263353785534388, 0.2905463472864177, 1.1936260643210088, 1.6316664714044564, 0.05976964049098099, 1.9995528621480854}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "hamming"), V{1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "hamming"), V{1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "hamming"), 6, 5, V{1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0, 1.0}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "Euclidean"), V{1.43604839751312, 2.489479262817829, 0.7852674703564384, 1.473333974358835, 2.3597646069046805, 2.104629183490527, 2.091654369153757, 0.7115012297951424, 3.108558186683981, 3.248146240550139, 1.4488885395364268, 3.9694737686499453, 2.242998885421034, 2.2583972192685677, 3.0586712801476397}, 1e-12, 0.0);
  CV(pdist(MR(M5, 3), "Euclidean"), V{1.6592796629863213, 3.895627035536128, 1.8058654434923993, 2.2609011477727194, 3.2699876146554443, 3.132304104010337, 1.5491762327120824, 4.9467332654995655, 1.7724897743005459, 3.502489685923429}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "Euclidean"), 6, 5, V{2.069647796123775, 2.4257982191435463, 2.3818299687425215, 3.3183764102343787, 1.6073997635933632, 2.048158441136818, 1.3355935010324063, 2.304564383999718, 3.6540488502481736, 0.9458990432387592, 2.2544952871984454, 1.8066980932076064, 2.6457764455826576, 2.830139395860211, 1.3485195586271637, 2.613030998668022, 3.1458146798563966, 2.7692361762767725, 3.7578266325098078, 2.353858321989665, 1.6496287461122883, 1.0749986046502573, 2.3846746109270343, 3.0727975852633054, 0.6613841546332964, 2.007911601639873, 3.384437914927677, 4.737756747660226, 2.8272935822089647, 3.571767489633109}, 1e-12, 0.0);
  CV(pdist(MR(Mbin, 4), "jaccard"), V{0.3333333333333333, 0.75, 0.75, 0.75, 0.3333333333333333, 0.6666666666666666, 1.0, 0.6666666666666666, 0.6666666666666666, 0.6666666666666666, 0.0, 0.6666666666666666, 0.6666666666666666, 0.6666666666666666, 0.6666666666666666}, 1e-12, 0.0);
  CM(cdist(MR(Mbin, 4), MR(Mbin, 4), "jaccard"), 6, 6, V{0.0, 0.3333333333333333, 0.75, 0.75, 0.75, 0.3333333333333333, 0.3333333333333333, 0.0, 0.6666666666666666, 1.0, 0.6666666666666666, 0.6666666666666666, 0.75, 0.6666666666666666, 0.0, 0.6666666666666666, 0.0, 0.6666666666666666, 0.75, 1.0, 0.6666666666666666, 0.0, 0.6666666666666666, 0.6666666666666666, 0.75, 0.6666666666666666, 0.0, 0.6666666666666666, 0.0, 0.6666666666666666, 0.3333333333333333, 0.6666666666666666, 0.6666666666666666, 0.6666666666666666, 0.6666666666666666, 0.0}, 1e-12, 0.0);
  CV(pdist(MR(Mbin, 4), "dice"), V{0.2, 0.6, 0.6, 0.6, 0.2, 0.5, 1.0, 0.5, 0.5, 0.5, 0.0, 0.5, 0.5, 0.5, 0.5}, 1e-12, 0.0);
  CM(cdist(MR(Mbin, 4), MR(Mbin, 4), "dice"), 6, 6, V{0.0, 0.2, 0.6, 0.6, 0.6, 0.2, 0.2, 0.0, 0.5, 1.0, 0.5, 0.5, 0.6, 0.5, 0.0, 0.5, 0.0, 0.5, 0.6, 1.0, 0.5, 0.0, 0.5, 0.5, 0.6, 0.5, 0.0, 0.5, 0.0, 0.5, 0.2, 0.5, 0.5, 0.5, 0.5, 0.0}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "minkowski", 1.0), V{1.899, 3.523, 1.123, 1.995, 3.2190000000000003, 2.6720000000000006, 2.35, 0.8820000000000001, 4.6579999999999995, 4.628, 2.084, 6.742, 3.118, 2.734, 4.6579999999999995}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "minkowski", 1.0), 6, 5, V{3.298, 3.395, 3.4040000000000004, 5.0280000000000005, 2.28, 3.295, 2.282, 3.037, 5.935, 1.429, 3.7430000000000003, 2.806, 4.275, 4.523, 1.963, 4.420999999999999, 4.518, 4.3629999999999995, 6.151, 3.239, 2.4930000000000003, 1.622, 2.765, 5.133000000000001, 0.841, 2.999, 4.606000000000001, 6.623, 3.951, 5.4990000000000006}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "minkowski", 3.0), V{1.3860096246278544, 2.222014026179074, 0.7299187055277941, 1.4231157095453875, 2.2124613853645596, 2.0515792778292727, 2.08075853667449, 0.6972291128308725, 2.7658865391942253, 2.916055561161163, 1.367762313289784, 3.3681740450363615, 2.1424816228096115, 2.232166061222042, 2.7236270638090274}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "minkowski", 3.0), 6, 5, V{1.8532983708087405, 2.2680533379863483, 2.1932798823418422, 2.941166482145169, 1.5293196026339928, 1.802959735072167, 1.1255798679103457, 2.231889297771391, 3.188083116899559, 0.85386555105075, 1.9549931172369064, 1.6104097929385524, 2.3213773371770667, 2.502899206514289, 1.269938711779803, 2.221313903179999, 2.9603126520246676, 2.433442179653924, 3.2565911253982014, 2.2460401817287625, 1.5228392552893846, 0.9538207833148981, 2.3664335329325987, 2.63040216295573, 0.6484507093735277, 1.8528363979138929, 3.221628467595856, 4.402093540347737, 2.6106593168539542, 3.155307086610721}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "minkowski", 0.5), V{4.671824093167672, 7.533116289499709, 2.909256496616736, 5.136297199375507, 7.651579929524194, 6.26576689582274, 4.590248266764772, 2.0080941592946373, 12.210978736363634, 10.772885129558173, 5.603387258754903, 20.026806542796773, 8.149717461097762, 6.234336513124018, 12.572108692645804}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "minkowski", 0.5), 6, 5, V{9.48486107421375, 8.539680474709693, 8.63197459008026, 13.379282139522356, 6.092834479140576, 9.458259597637566, 6.795608129582115, 7.512177872761284, 17.113274070529062, 3.872914191814138, 10.997707083687857, 7.799438957324301, 12.302337364192415, 12.930765481628223, 5.344312860306361, 13.096259046212461, 12.058026712107347, 12.199785037243817, 17.80917778444389, 8.304523086331512, 6.938383962018077, 4.289973905660286, 5.819691382901202, 15.071003236862207, 2.0370462351989, 8.21847465247723, 11.48604480795903, 16.32766717891503, 9.539397335278897, 14.960465837391846}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3)), V{1.43604839751312, 2.489479262817829, 0.7852674703564384, 1.473333974358835, 2.3597646069046805, 2.104629183490527, 2.091654369153757, 0.7115012297951424, 3.108558186683981, 3.248146240550139, 1.4488885395364268, 3.9694737686499453, 2.242998885421034, 2.2583972192685677, 3.0586712801476397}, 1e-12, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3)), 6, 5, V{2.069647796123775, 2.4257982191435463, 2.3818299687425215, 3.3183764102343787, 1.6073997635933632, 2.048158441136818, 1.3355935010324063, 2.304564383999718, 3.6540488502481736, 0.9458990432387592, 2.2544952871984454, 1.8066980932076064, 2.6457764455826576, 2.830139395860211, 1.3485195586271637, 2.613030998668022, 3.1458146798563966, 2.7692361762767725, 3.7578266325098078, 2.353858321989665, 1.6496287461122883, 1.0749986046502573, 2.3846746109270343, 3.0727975852633054, 0.6613841546332964, 2.007911601639873, 3.384437914927677, 4.737756747660226, 2.8272935822089647, 3.571767489633109}, 1e-12, 0.0);
  CV(pdist(MR(M6, 3), "nosuch"), V{}, 1e-09, 0.0);
  CV(pdist(MR(V{1.0, 2.0, 3.0}, 3)), V{}, 1e-09, 0.0);
  CV(pdist(MR(M6, 3), "minkowski", 0.0), V{}, 1e-09, 0.0);
  CM(cdist(MR(V{1.0, 2.0, 3.0, 4.0}, 2), MR(V{1.0, 2.0, 3.0}, 3)), 0, 0, V{}, 1e-09, 0.0);
  CM(cdist(MR(M6, 3), MR(M5, 3), "nosuch"), 0, 0, V{}, 1e-09, 0.0);
  CV(pdist(MR(V{1.0, NaN, 3.0, 4.0}, 2)), V{}, 1e-09, 0.0);
  CM(squareform(V{0.56}), 2, 2, V{0.0, 0.56, 0.56, 0.0}, 1e-12, 0.0);
  CM(squareform(V{-0.203, 2.229, 0.901}), 3, 3, V{0.0, -0.203, 2.229, -0.203, 0.0, 0.901, 2.229, 0.901, 0.0}, 1e-12, 0.0);
  CM(squareform(V{1.453, 1.21, 0.104, 0.556, -0.239, 0.172}), 4, 4, V{0.0, 1.453, 1.21, 0.104, 1.453, 0.0, 0.556, -0.239, 1.21, 0.556, 0.0, 0.172, 0.104, -0.239, 0.172, 0.0}, 1e-12, 0.0);
  CM(squareform(V{2.834, -0.681, -0.687, -1.233, 0.323, 0.594, -0.489, -2.253, -0.997, 0.559}), 5, 5, V{0.0, 2.834, -0.681, -0.687, -1.233, 2.834, 0.0, 0.323, 0.594, -0.489, -0.681, 0.323, 0.0, -2.253, -0.997, -0.687, 0.594, -2.253, 0.0, 0.559, -1.233, -0.489, -0.997, 0.559, 0.0}, 1e-12, 0.0);
  CM(squareform(V{-1.6, 0.766, -0.862, -0.759, 0.306, 0.382, 0.936, 0.482, 1.322, 0.73, 1.341, -0.118, -0.465, -0.604, -0.884}), 6, 6, V{0.0, -1.6, 0.766, -0.862, -0.759, 0.306, -1.6, 0.0, 0.382, 0.936, 0.482, 1.322, 0.766, 0.382, 0.0, 0.73, 1.341, -0.118, -0.862, 0.936, 0.73, 0.0, -0.465, -0.604, -0.759, 0.482, 1.341, -0.465, 0.0, -0.884, 0.306, 1.322, -0.118, -0.604, -0.884, 0.0}, 1e-12, 0.0);
  CM(squareform(V{}), 0, 0, V{}, 1e-09, 0.0);
  CM(squareform(V{1.0, 2.0}), 0, 0, V{}, 1e-09, 0.0);
  CI(nearest_neighbor(Q3, MR(D12, 3), "euclidean"), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 1, "euclidean"), V{0.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 3, "euclidean"), V{0.0, 3.0, 2.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 5, "euclidean"), V{0.0, 3.0, 2.0, 9.0, 6.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 12, "euclidean"), V{0.0, 3.0, 2.0, 9.0, 6.0, 10.0, 5.0, 8.0, 1.0, 11.0, 4.0, 7.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 40, "euclidean"), V{0.0, 3.0, 2.0, 9.0, 6.0, 10.0, 5.0, 8.0, 1.0, 11.0, 4.0, 7.0}, 1e-09, 0.0);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 1, "euclidean"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 1, "euclidean"), -1.238, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 3, "euclidean"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 3, "euclidean"), -0.6960000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 4, "euclidean"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 4, "euclidean"), -0.14175000000000004, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 5, "euclidean"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 5, "euclidean"), -0.08760000000000004, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 7, "euclidean"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 7, "euclidean"), 0.29071428571428565, 1e-12);
  CI(nearest_neighbor(Q3b, MR(D12, 3), "euclidean"), 3LL);
  CV(knn_indices(Q3b, MR(D12, 3), 1, "euclidean"), V{3.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 3, "euclidean"), V{3.0, 10.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 5, "euclidean"), V{3.0, 10.0, 4.0, 1.0, 5.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 12, "euclidean"), V{3.0, 10.0, 4.0, 1.0, 5.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 40, "euclidean"), V{3.0, 10.0, 4.0, 1.0, 5.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 1, "euclidean"), 0LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 1, "euclidean"), -2.08, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 3, "euclidean"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 3, "euclidean"), -0.38433333333333336, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 4, "euclidean"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 4, "euclidean"), -0.28825, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 5, "euclidean"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 5, "euclidean"), -0.08720000000000001, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 7, "euclidean"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 7, "euclidean"), -0.6697142857142858, 1e-12);
  CI(nearest_neighbor(Q3, MR(D12, 3), "manhattan"), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 1, "manhattan"), V{0.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 3, "manhattan"), V{0.0, 3.0, 2.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 5, "manhattan"), V{0.0, 3.0, 2.0, 1.0, 10.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 12, "manhattan"), V{0.0, 3.0, 2.0, 1.0, 10.0, 6.0, 8.0, 9.0, 5.0, 11.0, 7.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 40, "manhattan"), V{0.0, 3.0, 2.0, 1.0, 10.0, 6.0, 8.0, 9.0, 5.0, 11.0, 7.0, 4.0}, 1e-09, 0.0);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 1, "manhattan"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 1, "manhattan"), -1.238, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 3, "manhattan"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 3, "manhattan"), -0.6960000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 4, "manhattan"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 4, "manhattan"), -0.522, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 5, "manhattan"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 5, "manhattan"), -0.06640000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 7, "manhattan"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 7, "manhattan"), 0.1551428571428571, 1e-12);
  CI(nearest_neighbor(Q3b, MR(D12, 3), "manhattan"), 3LL);
  CV(knn_indices(Q3b, MR(D12, 3), 1, "manhattan"), V{3.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 3, "manhattan"), V{3.0, 10.0, 1.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 5, "manhattan"), V{3.0, 10.0, 1.0, 5.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 12, "manhattan"), V{3.0, 10.0, 1.0, 5.0, 4.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 40, "manhattan"), V{3.0, 10.0, 1.0, 5.0, 4.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 1, "manhattan"), 0LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 1, "manhattan"), -2.08, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 3, "manhattan"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 3, "manhattan"), -0.10800000000000003, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 4, "manhattan"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 4, "manhattan"), 0.09824999999999998, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 5, "manhattan"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 5, "manhattan"), -0.08720000000000001, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 7, "manhattan"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 7, "manhattan"), -0.6697142857142858, 1e-12);
  CI(nearest_neighbor(Q3, MR(D12, 3), "cityblock"), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 1, "cityblock"), V{0.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 3, "cityblock"), V{0.0, 3.0, 2.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 5, "cityblock"), V{0.0, 3.0, 2.0, 1.0, 10.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 12, "cityblock"), V{0.0, 3.0, 2.0, 1.0, 10.0, 6.0, 8.0, 9.0, 5.0, 11.0, 7.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 40, "cityblock"), V{0.0, 3.0, 2.0, 1.0, 10.0, 6.0, 8.0, 9.0, 5.0, 11.0, 7.0, 4.0}, 1e-09, 0.0);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 1, "cityblock"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 1, "cityblock"), -1.238, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 3, "cityblock"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 3, "cityblock"), -0.6960000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 4, "cityblock"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 4, "cityblock"), -0.522, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 5, "cityblock"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 5, "cityblock"), -0.06640000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 7, "cityblock"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 7, "cityblock"), 0.1551428571428571, 1e-12);
  CI(nearest_neighbor(Q3b, MR(D12, 3), "cityblock"), 3LL);
  CV(knn_indices(Q3b, MR(D12, 3), 1, "cityblock"), V{3.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 3, "cityblock"), V{3.0, 10.0, 1.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 5, "cityblock"), V{3.0, 10.0, 1.0, 5.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 12, "cityblock"), V{3.0, 10.0, 1.0, 5.0, 4.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 40, "cityblock"), V{3.0, 10.0, 1.0, 5.0, 4.0, 2.0, 7.0, 0.0, 6.0, 9.0, 11.0, 8.0}, 1e-09, 0.0);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 1, "cityblock"), 0LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 1, "cityblock"), -2.08, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 3, "cityblock"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 3, "cityblock"), -0.10800000000000003, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 4, "cityblock"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 4, "cityblock"), 0.09824999999999998, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 5, "cityblock"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 5, "cityblock"), -0.08720000000000001, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 7, "cityblock"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 7, "cityblock"), -0.6697142857142858, 1e-12);
  CI(nearest_neighbor(Q3, MR(D12, 3), "chebyshev"), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 1, "chebyshev"), V{0.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 3, "chebyshev"), V{0.0, 3.0, 9.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 5, "chebyshev"), V{0.0, 3.0, 9.0, 8.0, 10.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 12, "chebyshev"), V{0.0, 3.0, 9.0, 8.0, 10.0, 5.0, 6.0, 2.0, 1.0, 4.0, 11.0, 7.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 40, "chebyshev"), V{0.0, 3.0, 9.0, 8.0, 10.0, 5.0, 6.0, 2.0, 1.0, 4.0, 11.0, 7.0}, 1e-09, 0.0);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 1, "chebyshev"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 1, "chebyshev"), -1.238, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 3, "chebyshev"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 3, "chebyshev"), -0.5990000000000001, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 4, "chebyshev"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 4, "chebyshev"), -0.12700000000000006, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 5, "chebyshev"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 5, "chebyshev"), 0.24959999999999996, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 7, "chebyshev"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 7, "chebyshev"), 0.2991428571428571, 1e-12);
  CI(nearest_neighbor(Q3b, MR(D12, 3), "chebyshev"), 3LL);
  CV(knn_indices(Q3b, MR(D12, 3), 1, "chebyshev"), V{3.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 3, "chebyshev"), V{3.0, 10.0, 1.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 5, "chebyshev"), V{3.0, 10.0, 1.0, 4.0, 5.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 12, "chebyshev"), V{3.0, 10.0, 1.0, 4.0, 5.0, 2.0, 7.0, 0.0, 6.0, 11.0, 9.0, 8.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 40, "chebyshev"), V{3.0, 10.0, 1.0, 4.0, 5.0, 2.0, 7.0, 0.0, 6.0, 11.0, 9.0, 8.0}, 1e-09, 0.0);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 1, "chebyshev"), 0LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 1, "chebyshev"), -2.08, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 3, "chebyshev"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 3, "chebyshev"), -0.10800000000000003, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 4, "chebyshev"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 4, "chebyshev"), -0.28825, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 5, "chebyshev"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 5, "chebyshev"), -0.08720000000000001, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 7, "chebyshev"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 7, "chebyshev"), -0.6697142857142858, 1e-12);
  CI(nearest_neighbor(Q3, MR(D12, 3), "cosine"), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 1, "cosine"), V{0.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 3, "cosine"), V{0.0, 8.0, 6.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 5, "cosine"), V{0.0, 8.0, 6.0, 2.0, 7.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 12, "cosine"), V{0.0, 8.0, 6.0, 2.0, 7.0, 1.0, 10.0, 9.0, 3.0, 11.0, 4.0, 5.0}, 1e-09, 0.0);
  CV(knn_indices(Q3, MR(D12, 3), 40, "cosine"), V{0.0, 8.0, 6.0, 2.0, 7.0, 1.0, 10.0, 9.0, 3.0, 11.0, 4.0, 5.0}, 1e-09, 0.0);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 1, "cosine"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 1, "cosine"), -1.238, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 3, "cosine"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 3, "cosine"), 0.05999999999999998, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 4, "cosine"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 4, "cosine"), 0.3525, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 5, "cosine"), 0LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 5, "cosine"), -0.8144, 1e-12);
  CI(knn_classify(Q3, MR(D12, 3), IV(lab12), 7, "cosine"), 1LL);
  CD(knn_regress(Q3, MR(D12, 3), y12, 7, "cosine"), -0.33085714285714285, 1e-12);
  CI(nearest_neighbor(Q3b, MR(D12, 3), "cosine"), 3LL);
  CV(knn_indices(Q3b, MR(D12, 3), 1, "cosine"), V{3.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 3, "cosine"), V{3.0, 7.0, 4.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 5, "cosine"), V{3.0, 7.0, 4.0, 10.0, 1.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 12, "cosine"), V{3.0, 7.0, 4.0, 10.0, 1.0, 2.0, 5.0, 6.0, 0.0, 11.0, 9.0, 8.0}, 1e-09, 0.0);
  CV(knn_indices(Q3b, MR(D12, 3), 40, "cosine"), V{3.0, 7.0, 4.0, 10.0, 1.0, 2.0, 5.0, 6.0, 0.0, 11.0, 9.0, 8.0}, 1e-09, 0.0);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 1, "cosine"), 0LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 1, "cosine"), -2.08, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 3, "cosine"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 3, "cosine"), -2.797, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 4, "cosine"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 4, "cosine"), -1.65875, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 5, "cosine"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 5, "cosine"), -1.327, 1e-12);
  CI(knn_classify(Q3b, MR(D12, 3), IV(lab12), 7, "cosine"), 1LL);
  CD(knn_regress(Q3b, MR(D12, 3), y12, 7, "cosine"), -0.6697142857142857, 1e-12);
  CI(nearest_neighbor(Q3, MR(D12, 3)), 0LL);
  CV(knn_indices(Q3, MR(D12, 3), 0), V{}, 1e-09, 0.0);
  CV(knn_indices(V{1.0, 2.0}, MR(D12, 3), 2), V{}, 1e-09, 0.0);
  CI(nearest_neighbor(V{1.0, 2.0}, MR(D12, 3)), INT64_MIN);
  CI(nearest_neighbor(Q3, MR(D12, 3), "nosuch"), INT64_MIN);
  CI(knn_classify(Q3, MR(D12, 3), IV(V{0, 1}), 3), INT64_MIN);
  CD(knn_regress(Q3, MR(D12, 3), V{1.0, 2.0}, 3), NaN, 1e-09);
  CV(knn_indices(V{NaN, 0.0, 0.0}, MR(D12, 3), 2), V{}, 1e-09, 0.0);
  CI(knn_classify(V{0.5}, MR(V{0.0, 0.0, 1.0, 1.0}, 1), IV(V{5, 7, 7, 5}), 2), 5LL);
}

TEST(kernels_and_kde) {
  CD(rbf_kernel(a1, b1, 0.0), 1.0, 1e-12);
  CD(laplacian_kernel(a1, b1, 0.0), 1.0, 1e-12);
  CD(rbf_kernel(a1, b1, 0.1), 0.29375770032353277, 1e-12);
  CD(laplacian_kernel(a1, b1, 0.1), 0.7046880897187134, 1e-12);
  CD(rbf_kernel(a1, b1, 1.0), 4.785117392129009e-06, 1e-12);
  CD(laplacian_kernel(a1, b1, 1.0), 0.0301973834223185, 1e-12);
  CD(rbf_kernel(a1, b1, 2.5), 5.008774637843506e-14, 1e-12);
  CD(laplacian_kernel(a1, b1, 2.5), 0.00015846132511575126, 1e-12);
  CD(polynomial_kernel(a1, b1, 1.0, 1.0, 0.0), -2.5, 1e-12);
  CD(polynomial_kernel(a1, b1, 2.0, 0.5, 1.0), 0.0625, 1e-12);
  CD(polynomial_kernel(a1, b1, 3.0, 0.1, 2.0), 5.359375, 1e-12);
  CD(polynomial_kernel(a1, b1, 2.0, 1.0, -0.5), 9.0, 1e-12);
  CD(polynomial_kernel(a1, b1, 0.0, 1.0, 1.0), 1.0, 1e-12);
  CD(sigmoid_kernel(a1, b1, 0.1, 0.0), -0.24491866240370913, 1e-12);
  CD(sigmoid_kernel(a1, b1, 0.5, 1.0), -0.24491866240370913, 1e-12);
  CD(sigmoid_kernel(a1, b1, 2.0, -1.0), -0.9999877116507956, 1e-12);
  CD(rbf_kernel(a5, b5, 0.0), 1.0, 1e-12);
  CD(laplacian_kernel(a5, b5, 0.0), 1.0, 1e-12);
  CD(rbf_kernel(a5, b5, 0.1), 0.2207415762299271, 1e-12);
  CD(laplacian_kernel(a5, b5, 0.1), 0.4904656661902785, 1e-12);
  CD(rbf_kernel(a5, b5, 1.0), 2.7468907920135776e-07, 1e-12);
  CD(laplacian_kernel(a5, b5, 1.0), 0.0008055381456353982, 1e-12);
  CD(rbf_kernel(a5, b5, 2.5), 3.9546083940198795e-17, 1e-12);
  CD(laplacian_kernel(a5, b5, 2.5), 1.8416846878621793e-08, 1e-12);
  CD(polynomial_kernel(a5, b5, 1.0, 1.0, 0.0), 0.9258629999999999, 1e-12);
  CD(polynomial_kernel(a5, b5, 2.0, 0.5, 1.0), 2.1401685736922493, 1e-12);
  CD(polynomial_kernel(a5, b5, 3.0, 0.1, 2.0), 9.163262608091639, 1e-12);
  CD(polynomial_kernel(a5, b5, 2.0, 1.0, -0.5), 0.1813592947689999, 1e-12);
  CD(polynomial_kernel(a5, b5, 0.0, 1.0, 1.0), 1.0, 1e-12);
  CD(sigmoid_kernel(a5, b5, 0.1, 0.0), 0.09232264719751875, 1e-12);
  CD(sigmoid_kernel(a5, b5, 0.5, 1.0), 0.898220457616666, 1e-12);
  CD(sigmoid_kernel(a5, b5, 2.0, -1.0), 0.6919700967605351, 1e-12);
  CD(rbf_kernel(a8, b8, 0.0), 1.0, 1e-12);
  CD(laplacian_kernel(a8, b8, 0.0), 1.0, 1e-12);
  CD(rbf_kernel(a8, b8, 0.1), 0.1005889971061917, 1e-12);
  CD(laplacian_kernel(a8, b8, 0.1), 0.3253024220310876, 1e-12);
  CD(rbf_kernel(a8, b8, 1.0), 1.0604856143279605e-10, 1e-12);
  CD(laplacian_kernel(a8, b8, 1.0), 1.3270062496806658e-05, 1e-12);
  CD(rbf_kernel(a8, b8, 2.5), 1.1581423798733142e-25, 1e-12);
  CD(laplacian_kernel(a8, b8, 2.5), 6.414789661083205e-13, 1e-12);
  CD(polynomial_kernel(a8, b8, 1.0, 1.0, 0.0), -1.7009419999999997, 1e-12);
  CD(polynomial_kernel(a8, b8, 2.0, 0.5, 1.0), 0.02235892184100004, 1e-12);
  CD(polynomial_kernel(a8, b8, 3.0, 0.1, 2.0), 6.127540649575449, 1e-12);
  CD(polynomial_kernel(a8, b8, 2.0, 1.0, -0.5), 4.844145687363998, 1e-12);
  CD(polynomial_kernel(a8, b8, 0.0, 1.0, 1.0), 1.0, 1e-12);
  CD(sigmoid_kernel(a8, b8, 0.1, 0.0), -0.16847257364374016, 1e-12);
  CD(sigmoid_kernel(a8, b8, 0.5, 1.0), 0.14842444189922618, 1e-12);
  CD(sigmoid_kernel(a8, b8, 2.0, -1.0), -0.9996997127298595, 1e-12);
  CD(rbf_kernel(a5, a5, 0.0), 1.0, 1e-12);
  CD(laplacian_kernel(a5, a5, 0.0), 1.0, 1e-12);
  CD(rbf_kernel(a5, a5, 0.1), 1.0, 1e-12);
  CD(laplacian_kernel(a5, a5, 0.1), 1.0, 1e-12);
  CD(rbf_kernel(a5, a5, 1.0), 1.0, 1e-12);
  CD(laplacian_kernel(a5, a5, 1.0), 1.0, 1e-12);
  CD(rbf_kernel(a5, a5, 2.5), 1.0, 1e-12);
  CD(laplacian_kernel(a5, a5, 2.5), 1.0, 1e-12);
  CD(polynomial_kernel(a5, a5, 1.0, 1.0, 0.0), 7.010504000000002, 1e-12);
  CD(polynomial_kernel(a5, a5, 2.0, 0.5, 1.0), 20.297295583504003, 1e-12);
  CD(polynomial_kernel(a5, a5, 3.0, 0.1, 2.0), 19.70598118621425, 1e-12);
  CD(polynomial_kernel(a5, a5, 2.0, 1.0, -0.5), 42.38666233401602, 1e-12);
  CD(polynomial_kernel(a5, a5, 0.0, 1.0, 1.0), 1.0, 1e-12);
  CD(sigmoid_kernel(a5, a5, 0.1, 0.0), 0.6050340843469985, 1e-12);
  CD(sigmoid_kernel(a5, a5, 0.5, 1.0), 0.9997557892393312, 1e-12);
  CD(sigmoid_kernel(a5, a5, 2.0, -1.0), 0.9999999999902023, 1e-12);
  CD(rbf_kernel(a5, z5, 0.0), 1.0, 1e-12);
  CD(laplacian_kernel(a5, z5, 0.0), 1.0, 1e-12);
  CD(rbf_kernel(a5, z5, 0.1), 0.4960639644436669, 1e-12);
  CD(laplacian_kernel(a5, z5, 0.1), 0.6161899515973496, 1e-12);
  CD(rbf_kernel(a5, z5, 1.0), 0.0009023536875122129, 1e-12);
  CD(laplacian_kernel(a5, z5, 1.0), 0.00789125574706089, 1e-12);
  CD(rbf_kernel(a5, z5, 2.5), 2.4459185659129547e-08, 1e-12);
  CD(laplacian_kernel(a5, z5, 2.5), 5.531785053678863e-06, 1e-12);
  CD(polynomial_kernel(a5, z5, 1.0, 1.0, 0.0), 0.0, 1e-12);
  CD(polynomial_kernel(a5, z5, 2.0, 0.5, 1.0), 1.0, 1e-12);
  CD(polynomial_kernel(a5, z5, 3.0, 0.1, 2.0), 8.0, 1e-12);
  CD(polynomial_kernel(a5, z5, 2.0, 1.0, -0.5), 0.25, 1e-12);
  CD(polynomial_kernel(a5, z5, 0.0, 1.0, 1.0), 1.0, 1e-12);
  CD(sigmoid_kernel(a5, z5, 0.1, 0.0), 0.0, 1e-12);
  CD(sigmoid_kernel(a5, z5, 0.5, 1.0), 0.7615941559557649, 1e-12);
  CD(sigmoid_kernel(a5, z5, 2.0, -1.0), -0.7615941559557649, 1e-12);
  CD(rbf_kernel(a5, a8, 1.0), NaN, 1e-09);
  CD(rbf_kernel(a5, b5, -1.0), NaN, 1e-09);
  CD(rbf_kernel(V{}, V{}, 1.0), NaN, 1e-09);
  CD(laplacian_kernel(a5, b5, NaN), NaN, 1e-09);
  CD(polynomial_kernel(a5, b5, -1.0, 1.0, 0.0), NaN, 1e-09);
  CD(sigmoid_kernel(a5, V{NaN, 0.0, 0.0, 0.0, 0.0}, 1.0, 0.0), NaN, 1e-09);
  CM(kernel_matrix(MR(M6, 3), "linear"), 6, 6, V{0.662654, -0.26201599999999997, -0.627494, 1.1758419999999998, -0.40176, 0.2249630000000001, -0.26201599999999997, 0.875549, 0.362975, -0.596897, 0.5369269999999999, -1.715912, -0.627494, 0.362975, 4.279865000000001, -1.982457, 1.4425630000000003, -3.0605480000000003, 1.1758419999999998, -0.596897, -1.982457, 2.305675, -1.010415, 1.280539, -0.40176, 0.5369269999999999, 1.4425630000000003, -1.010415, 0.704539, -1.647585, 0.2249630000000001, -1.715912, -3.0605480000000003, 1.280539, -1.647585, 5.355761}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "linear", 0.7, 2.0, 0.5), 6, 6, V{0.662654, -0.26201599999999997, -0.627494, 1.1758419999999998, -0.40176, 0.2249630000000001, -0.26201599999999997, 0.875549, 0.362975, -0.596897, 0.5369269999999999, -1.715912, -0.627494, 0.362975, 4.279865000000001, -1.982457, 1.4425630000000003, -3.0605480000000003, 1.1758419999999998, -0.596897, -1.982457, 2.305675, -1.010415, 1.280539, -0.40176, 0.5369269999999999, 1.4425630000000003, -1.010415, 0.704539, -1.647585, 0.2249630000000001, -1.715912, -3.0605480000000003, 1.280539, -1.647585, 5.355761}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "rbf"), 6, 6, V{1.0, 0.5028759967221278, 0.12671235701857664, 0.8142007405803119, 0.4850171635053468, 0.15627109366831798, 0.5028759967221277, 1.0, 0.22843855744832456, 0.2326222621795324, 0.8447245621906346, 0.03991334033758009, 0.12671235701857664, 0.22843855744832456, 1.0, 0.029693770578638246, 0.4967048297035631, 0.005235773622600118, 0.8142007405803119, 0.2326222621795324, 0.029693770578638274, 1.0, 0.1869311958120885, 0.18266172511955986, 0.4850171635053468, 0.8447245621906346, 0.4967048297035631, 0.1869311958120885, 1.0, 0.044223896110734524, 0.15627109366831807, 0.03991334033758009, 0.005235773622600118, 0.18266172511955986, 0.044223896110734504, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "rbf", 0.7, 2.0, 0.5), 6, 6, V{1.0, 0.23608473306131167, 0.013059298110909745, 0.6494356655814719, 0.21882146717846565, 0.02028360610982977, 0.23608473306131156, 1.0, 0.04502106444311336, 0.04677003307782959, 0.7016196716833685, 0.0011543777785964012, 0.013059298110909745, 0.04502106444311336, 1.0, 0.0006202935030026452, 0.23004171889672156, 1.6212866541559167e-05, 0.6494356655814719, 0.04677003307782959, 0.0006202935030026463, 1.0, 0.029548248774985974, 0.02814879870739283, 0.21882146717846565, 0.7016196716833685, 0.23004171889672156, 0.029548248774985974, 1.0, 0.0014317912445729053, 0.020283606109829787, 0.0011543777785964012, 1.6212866541559167e-05, 0.02814879870739283, 0.0014317912445729027, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "laplacian"), 6, 6, V{1.0, 0.5309964198721143, 0.3090249276495047, 0.6877476244083962, 0.5142735277066319, 0.3419810338623976, 0.5309964198721143, 1.0, 0.41038207348706857, 0.45688053514029203, 0.7452764914432886, 0.21168273321897285, 0.3090249276495047, 0.41038207348706857, 1.0, 0.21381018005665686, 0.49924083386390355, 0.10568066424683023, 0.6877476244083962, 0.45688053514029203, 0.21381018005665686, 1.0, 0.35369039697636173, 0.40198788270859914, 0.5142735277066319, 0.7452764914432886, 0.49924083386390355, 0.35369039697636173, 1.0, 0.21168273321897285, 0.3419810338623976, 0.21168273321897285, 0.10568066424683023, 0.40198788270859914, 0.21168273321897285, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "laplacian", 0.7, 2.0, 0.5), 6, 6, V{1.0, 0.2646624601947848, 0.0849153840565877, 0.45561824596493994, 0.24746156548548998, 0.10505198038881976, 0.2646624601947848, 1.0, 0.15406202467865446, 0.19301256279376172, 0.539344912961463, 0.03836537188727143, 0.0849153840565877, 0.15406202467865446, 1.0, 0.03917956379055607, 0.23251512553645648, 0.008920529260621753, 0.45561824596493994, 0.19301256279376172, 0.03917956379055607, 1.0, 0.11274800441023708, 0.147518748913832, 0.24746156548548998, 0.539344912961463, 0.23251512553645648, 0.11274800441023708, 1.0, 0.03836537188727143, 0.10505198038881976, 0.03836537188727143, 0.008920529260621753, 0.147518748913832, 0.03836537188727143, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "polynomial"), 6, 6, V{1.8198010787368777, 0.7602019050070659, 0.4946046489256937, 2.696922148671149, 0.6496419020677119, 1.2422541173655566, 0.7602019050070659, 2.1559363375306337, 1.408663145208541, 0.5139884887356436, 1.6387568681012825, 0.07841887329683593, 0.4946046489256937, 1.408663145208541, 14.289144001704871, 0.039020654426866766, 3.2474092365149385, -8.221208121725648e-06, 2.696922148671149, 0.5139884887356436, 0.039020654426866766, 5.531694240822385, 0.29169147050413985, 2.904902836416526, 0.6496419020677119, 1.6387568681012825, 3.2474092365149385, 0.29169147050413985, 1.8829498337591828, 0.09161491285541014, 1.2422541173655566, 0.07841887329683593, -8.221208121725648e-06, 2.904902836416526, 0.09161491285541014, 21.60698964985865}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "polynomial", 0.7, 2.0, 0.5), 6, 6, V{0.92902185862084, 0.10022846828544, 0.0036910728176400044, 1.7505655603923593, 0.047859437824000005, 0.4322721921708101, 0.10022846828544, 1.23851146518649, 0.56864041680625, 0.0067522540184100045, 0.7671112956312098, 0.49159505595456005, 0.0036910728176400044, 0.56864041680625, 12.221355264930255, 0.7880466208560096, 2.2794782243948104, 2.6974238895489604, 1.7505655603923593, 0.0067522540184100045, 0.7880466208560096, 4.4688797307562504, 0.042969351390250016, 1.9498695639552905, 0.047859437824000005, 0.7671112956312098, 2.2794782243948104, 0.042969351390250016, 0.9864011492352899, 0.42681330279025, 0.4322721921708101, 0.49159505595456005, 2.6974238895489604, 1.9498695639552905, 0.42681330279025, 18.054278885669287}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "sigmoid"), 6, 6, V{0.8399149416245588, 0.7224071598631885, 0.6588819900043272, 0.8835985840242617, 0.6993769989123352, 0.7913329437035335, 0.7224071598631885, 0.8596101997208312, 0.8079135742915045, 0.6646146225675401, 0.8271283404101737, 0.4036730793172035, 0.6588819900043272, 0.8079135742915045, 0.9845147743769012, 0.32674602955988064, 0.9016279286345279, -0.020179926710396128, 0.8835985840242617, 0.6646146225675401, 0.32674602955988064, 0.9434512004509346, 0.58048574299176, 0.8910184956645871, 0.6993769989123352, 0.8271283404101737, 0.9016279286345279, 0.58048574299176, 0.8439793257438816, 0.4225604914370702, 0.7913329437035335, 0.4036730793172035, -0.020179926710396128, 0.8910184956645871, 0.4225604914370702, 0.9924118045264074}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "sigmoid", 0.7, 2.0, 0.5), 6, 6, V{0.7459927113883561, 0.3064192475693251, 0.060679560805485075, 0.8675501639119853, 0.21534350502146468, 0.5766799815732421, 0.3064192475693251, 0.8050795825096119, 0.637578201421617, 0.08198764920329768, 0.7043336324643413, -0.605089867547386, 0.060679560805485075, 0.637578201421617, 0.9981629289147079, -0.7102657194657298, 0.9069025048117134, -0.9278050460989455, 0.8675501639119853, 0.08198764920329768, -0.7102657194657298, 0.9712545230104845, -0.20437161271999774, 0.8845660765116492, 0.21534350502146468, 0.7043336324643413, 0.9069025048117134, -0.20437161271999774, 0.7587138753989764, -0.573893684543051, 0.5766799815732421, -0.605089867547386, -0.9278050460989455, 0.8845660765116492, -0.573893684543051, 0.9995923583429559}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "RBF"), 6, 6, V{1.0, 0.5028759967221278, 0.12671235701857664, 0.8142007405803119, 0.4850171635053468, 0.15627109366831798, 0.5028759967221277, 1.0, 0.22843855744832456, 0.2326222621795324, 0.8447245621906346, 0.03991334033758009, 0.12671235701857664, 0.22843855744832456, 1.0, 0.029693770578638246, 0.4967048297035631, 0.005235773622600118, 0.8142007405803119, 0.2326222621795324, 0.029693770578638274, 1.0, 0.1869311958120885, 0.18266172511955986, 0.4850171635053468, 0.8447245621906346, 0.4967048297035631, 0.1869311958120885, 1.0, 0.044223896110734524, 0.15627109366831807, 0.03991334033758009, 0.005235773622600118, 0.18266172511955986, 0.044223896110734504, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "RBF", 0.7, 2.0, 0.5), 6, 6, V{1.0, 0.23608473306131167, 0.013059298110909745, 0.6494356655814719, 0.21882146717846565, 0.02028360610982977, 0.23608473306131156, 1.0, 0.04502106444311336, 0.04677003307782959, 0.7016196716833685, 0.0011543777785964012, 0.013059298110909745, 0.04502106444311336, 1.0, 0.0006202935030026452, 0.23004171889672156, 1.6212866541559167e-05, 0.6494356655814719, 0.04677003307782959, 0.0006202935030026463, 1.0, 0.029548248774985974, 0.02814879870739283, 0.21882146717846565, 0.7016196716833685, 0.23004171889672156, 0.029548248774985974, 1.0, 0.0014317912445729053, 0.020283606109829787, 0.0011543777785964012, 1.6212866541559167e-05, 0.02814879870739283, 0.0014317912445729027, 1.0}, 1e-12, 0.0);
  CM(kernel_matrix(MR(M6, 3), "nosuch"), 0, 0, V{}, 1e-09, 0.0);
  CM(kernel_matrix(MR(V{1.0, NaN}, 2), "rbf"), 0, 0, V{}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "gaussian"), V{7.855225545081589e-24, 3.544193122918468e-17, 9.943134180760372e-12, 1.7353322056871253e-07, 0.00018942155716598335, 0.013748967201840243, 0.10978052587549447, 0.2329125180908314, 0.17529862235262733, 0.20223294214921714, 0.3297139607612816, 0.4175842185483146, 0.16127472662996872, 0.16642131909580904, 0.11641210661603123, 0.06324116806679772, 0.011465307894620237, 0.00015178463874709314, 1.2588813665077437e-07, 6.49419232892718e-12, 2.0830493450513433e-17}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "gaussian"), V{0.00032566106360816966, 0.001472761163897369, 0.005311919295217926, 0.015365889889186626, 0.03597257965473449, 0.06918156108440655, 0.11194167963492611, 0.1576001094276677, 0.2001393407458635, 0.2344072159543661, 0.252714558979656, 0.2468794575742398, 0.21630544200439744, 0.17044656255276786, 0.12172179619587382, 0.07863407524987533, 0.04516378694291107, 0.022464517667403323, 0.009431105923665585, 0.0032736884763058366, 0.0009252311843898913}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "gaussian"), V{0.026549287968576873, 0.03653957106599881, 0.048610076864358594, 0.0625256833846622, 0.0777799309895099, 0.09359450029487545, 0.10896602592079802, 0.12276112824211702, 0.1338494626799922, 0.1412541791798125, 0.14429254643596123, 0.14267899017441657, 0.13656916942785582, 0.12653568621909467, 0.1134805516914407, 0.09850272949458264, 0.08274745720731344, 0.06726563307176892, 0.0529064513724871, 0.040256680925121094, 0.029628605916006807}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "gaussian"), V{2.1830153687797898e-07, 2.8239088007558222e-06, 2.8449256445844318e-05, 0.00022321200720010217, 0.001363925236238903, 0.006490676390993361, 0.02405557421476297, 0.06943331154367416, 0.15607969556042087, 0.2732444308722162, 0.3725483193479334, 0.39558542083768744, 0.32713297701655447, 0.21068555173601536, 0.10567483084876365, 0.04127953042633042, 0.012558110926378211, 0.002975365075068252, 0.0005490129473569589, 7.889532901429313e-05, 8.829708704374101e-06}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "tophat"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0666666666666667, 0.2666666666666667, 0.13333333333333341, 0.13333333333333341, 0.2666666666666667, 0.46666666666666673, 0.0666666666666667, 0.20000000000000007, 0.0666666666666667, 0.0666666666666667, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "tophat"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.08000000000000002, 0.10000000000000002, 0.15999999999999998, 0.19999999999999998, 0.2599999999999999, 0.29999999999999977, 0.2599999999999999, 0.27999999999999986, 0.15999999999999998, 0.10000000000000002, 0.08000000000000002, 0.02, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "tophat"), V{0.0, 0.0, 0.031999999999999994, 0.03999999999999999, 0.06399999999999999, 0.07999999999999999, 0.1359999999999999, 0.15999999999999992, 0.16799999999999993, 0.19199999999999995, 0.19999999999999998, 0.19999999999999998, 0.16799999999999993, 0.15999999999999992, 0.1359999999999999, 0.1199999999999999, 0.06399999999999999, 0.03999999999999999, 0.031999999999999994, 0.008000000000000004, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "tophat"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.5, 0.5, 0.5, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "epanechnikov"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.09992888888888894, 0.3777044444444447, 0.15846111111111116, 0.1696955555555556, 0.27282000000000006, 0.5265233333333337, 0.03055555555555557, 0.23267222222222247, 0.09455555555555563, 0.09919000000000001, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "epanechnikov"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.02940573000000001, 0.11975610000000007, 0.18132708000000003, 0.20024385000000008, 0.22169418000000002, 0.3304124999999999, 0.3172242900000002, 0.24684990000000023, 0.14062197000000004, 0.11975328000000006, 0.061410510000000015, 0.02166813, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "epanechnikov"), V{0.0, 0.0, 0.005424366720000007, 0.02496743040000001, 0.04785837312000001, 0.07522520640000005, 0.11125439424000004, 0.16045367040000008, 0.19686792768000014, 0.22417944000000026, 0.23519116032000004, 0.2271732403200001, 0.20153895360000001, 0.17184676992, 0.13210590720000004, 0.08790835392000003, 0.04885324608000001, 0.03032404992, 0.013175072640000006, 0.004111240319999998, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "epanechnikov"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.18232499999999988, 0.647325, 0.7373250000000001, 0.4523250000000002, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "exponential"), V{5.514263250886097e-06, 2.9195211917488993e-05, 0.0001545737590185097, 0.0008183892291872517, 0.004332953631343746, 0.022940779890297445, 0.12145973087920273, 0.2571758774204058, 0.17493959183824329, 0.2110505220725871, 0.29957125440514015, 0.3914772610746014, 0.16040618066451925, 0.17626645721490578, 0.11417512853150276, 0.07989140417401659, 0.015089537124906698, 0.002850045421006521, 0.0005383040470070397, 0.00010167250138835374, 1.9203454991728134e-05}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "exponential"), V{0.005693991840003453, 0.009387805461806661, 0.015477874550075483, 0.025518700995937622, 0.042073225132638885, 0.06936702120313695, 0.11436688334271863, 0.16315161225921274, 0.18024578084430512, 0.20662381805057778, 0.23475558322595094, 0.24280018450077842, 0.18999428181635178, 0.15928464240859166, 0.12016823937420938, 0.08479399647146829, 0.05143015861951035, 0.031193968036616993, 0.018920098012304112, 0.011475619529230499, 0.006960315083675354}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "exponential"), V{0.029083246806256898, 0.03552235786541512, 0.043387105873170635, 0.0529931307820779, 0.06472595610077256, 0.07905646130603762, 0.0965597798895771, 0.11398191751698263, 0.12456466458687657, 0.13436281460712285, 0.14152292380550158, 0.1417294499546972, 0.1283253012924937, 0.1158688062805056, 0.10037163527125498, 0.08467061952450225, 0.06932244008687499, 0.05675641357753046, 0.04646822123033692, 0.038044961762108004, 0.031148580194313703}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "exponential"), V{0.002327065655141636, 0.003836682643947744, 0.006325620284002652, 0.010429184712607358, 0.017194818671736355, 0.02834946328992345, 0.046740363139029226, 0.0770618309075657, 0.12705347977640014, 0.2094757746238195, 0.34536716531867734, 0.43904771546028076, 0.26629590050344865, 0.1615166282111265, 0.09796478706345468, 0.05941864692620482, 0.03603923111938305, 0.02185889862637547, 0.01325809220444709, 0.008041439411294215, 0.004877379551171451}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "linear"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.1297777777777778, 0.42933333333333346, 0.14800000000000005, 0.1724444444444445, 0.24977777777777777, 0.5168888888888891, 0.022222222222222227, 0.23422222222222241, 0.10222222222222231, 0.12133333333333331, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "linear"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.024600000000000004, 0.12015999999999998, 0.20256000000000002, 0.19308000000000008, 0.21487999999999996, 0.3277600000000001, 0.34540000000000026, 0.22056000000000003, 0.14836000000000005, 0.11952000000000003, 0.06420000000000001, 0.018920000000000003, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "linear"), V{0.0, 0.0, 0.0039360000000000055, 0.019225600000000002, 0.04028160000000001, 0.069344, 0.11100800000000001, 0.16403200000000012, 0.1985471999999999, 0.2291904, 0.24803839999999996, 0.24471040000000008, 0.20685440000000002, 0.17195520000000003, 0.1275008000000001, 0.08261760000000005, 0.04428160000000002, 0.025177600000000005, 0.010272, 0.0030271999999999986, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "linear"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.1299999999999999, 0.6299999999999999, 0.8700000000000001, 0.3700000000000001, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "cosine"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.10462789810241394, 0.390717116618259, 0.15841371062340112, 0.17217473305690975, 0.2675651064953335, 0.5281717597142572, 0.02710346702344017, 0.23289964063267599, 0.09776431364729456, 0.10367503499874782, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "cosine"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.027991565402348973, 0.12015230643720927, 0.18435861912521256, 0.19949881727643112, 0.21921819142569157, 0.33160197434101074, 0.32405591499881814, 0.2411838371144092, 0.14131497552661312, 0.120431489524273, 0.06088980408351224, 0.0212525745113502, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "cosine"), V{0.0, 0.0, 0.004793967292234093, 0.02294314472493473, 0.045907691137923326, 0.07418295702118362, 0.11064685225349871, 0.1598040112116511, 0.1984855714351703, 0.2270979432484646, 0.23863968388916693, 0.2305016330809769, 0.20459444371974203, 0.17248460177447295, 0.1305519690768859, 0.08564448417354235, 0.04780369448442527, 0.028807694657609042, 0.012158928265474916, 0.0036799235106253865, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "cosine"), V{0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.15926876933334064, 0.6564415665727068, 0.7690797970192224, 0.43120151291902437, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.3, "Gaussian"), V{7.855225545081589e-24, 3.544193122918468e-17, 9.943134180760372e-12, 1.7353322056871253e-07, 0.00018942155716598335, 0.013748967201840243, 0.10978052587549447, 0.2329125180908314, 0.17529862235262733, 0.20223294214921714, 0.3297139607612816, 0.4175842185483146, 0.16127472662996872, 0.16642131909580904, 0.11641210661603123, 0.06324116806679772, 0.011465307894620237, 0.00015178463874709314, 1.2588813665077437e-07, 6.49419232892718e-12, 2.0830493450513433e-17}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "Gaussian"), V{0.00032566106360816966, 0.001472761163897369, 0.005311919295217926, 0.015365889889186626, 0.03597257965473449, 0.06918156108440655, 0.11194167963492611, 0.1576001094276677, 0.2001393407458635, 0.2344072159543661, 0.252714558979656, 0.2468794575742398, 0.21630544200439744, 0.17044656255276786, 0.12172179619587382, 0.07863407524987533, 0.04516378694291107, 0.022464517667403323, 0.009431105923665585, 0.0032736884763058366, 0.0009252311843898913}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 2.5, "Gaussian"), V{0.026549287968576873, 0.03653957106599881, 0.048610076864358594, 0.0625256833846622, 0.0777799309895099, 0.09359450029487545, 0.10896602592079802, 0.12276112824211702, 0.1338494626799922, 0.1412541791798125, 0.14429254643596123, 0.14267899017441657, 0.13656916942785582, 0.12653568621909467, 0.1134805516914407, 0.09850272949458264, 0.08274745720731344, 0.06726563307176892, 0.0529064513724871, 0.040256680925121094, 0.029628605916006807}, 1e-09, 0.0);
  CV(kde_pdf(V{1.37}, GRID, 1.0, "Gaussian"), V{2.1830153687797898e-07, 2.8239088007558222e-06, 2.8449256445844318e-05, 0.00022321200720010217, 0.001363925236238903, 0.006490676390993361, 0.02405557421476297, 0.06943331154367416, 0.15607969556042087, 0.2732444308722162, 0.3725483193479334, 0.39558542083768744, 0.32713297701655447, 0.21068555173601536, 0.10567483084876365, 0.04127953042633042, 0.012558110926378211, 0.002975365075068252, 0.0005490129473569589, 7.889532901429313e-05, 8.829708704374101e-06}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0), V{0.00032566106360816966, 0.001472761163897369, 0.005311919295217926, 0.015365889889186626, 0.03597257965473449, 0.06918156108440655, 0.11194167963492611, 0.1576001094276677, 0.2001393407458635, 0.2344072159543661, 0.252714558979656, 0.2468794575742398, 0.21630544200439744, 0.17044656255276786, 0.12172179619587382, 0.07863407524987533, 0.04516378694291107, 0.022464517667403323, 0.009431105923665585, 0.0032736884763058366, 0.0009252311843898913}, 1e-09, 0.0);
  CV(kde_pdf(V{}, GRID, 1.0), V{}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 0.0), V{}, 1e-09, 0.0);
  CV(kde_pdf(KD, GRID, 1.0, "nosuch"), V{}, 1e-09, 0.0);
  CV(kde_pdf(KD, V{}, 1.0), V{}, 1e-09, 0.0);
  CV(kde_pdf(V{1.0, NaN}, GRID, 1.0), V{}, 1e-09, 0.0);
}

TEST(catalog_examples) {
  CD(sq_euclidean(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 18.0, 1e-09);
  CD(manhattan_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 8.0, 1e-09);
  CD(chebyshev_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 3.0, 1e-09);
  CD(minkowski_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}, 3.0), 3.530348335326063, 1e-09);
  CD(canberra_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 1.4393939393939392, 1e-09);
  CD(braycurtis_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 0.3333333333333333, 1e-09);
  CD(cosine_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 0.10530665003243111, 1e-09);
  CD(correlation_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}), 0.41445995623088006, 1e-09);
  CD(jaccard_distance(V{1, 0, 1, 1, 0}, V{1, 1, 0, 1, 0}), 0.5, 1e-09);
  CD(dice_distance(V{1, 0, 1, 1, 0}, V{1, 1, 0, 1, 0}), 0.3333333333333333, 1e-09);
  CD(hamming_fraction(V{1, 0, 1, 1, 0}, V{1, 1, 0, 1, 0}), 0.4, 1e-09);
  CD(seuclidean_distance(V{1, 2, 3, 4}, V{2, 4, 1, 7}, V{1, 4, 9, 16}), 1.7340543372237343, 1e-09);
  CD(wasserstein_1d(V{0, 1, 3}, V{5, 6, 8, 9}), 5.666666666666666, 1e-09);
  CD(energy_distance(V{0, 1, 3}, V{5, 6, 8, 9}), 2.8722813232690148, 1e-09);
  CD(hellinger_distance(V{0.1, 0.2, 0.3, 0.4}, V{0.25, 0.25, 0.25, 0.25}), 0.16789959640267477, 1e-09);
  CD(total_variation_distance(V{0.1, 0.2, 0.3, 0.4}, V{0.25, 0.25, 0.25, 0.25}), 0.2, 1e-09);
  CD(bhattacharyya_distance(V{0.1, 0.2, 0.3, 0.4}, V{0.25, 0.25, 0.25, 0.25}), 0.028595249314148107, 1e-09);
  CD(chi_square_distance(V{0.1, 0.2, 0.3, 0.4}, V{0.25, 0.25, 0.25, 0.25}), 0.05450105450105451, 1e-09);
  CD(dtw_distance(V{1, 2, 3, 4}, V{1, 2, 2, 3, 5}, 2), 1.0, 1e-09);
  { auto r_ = dtw_path(V{1, 2, 3, 4}, V{1, 2, 2, 3, 5}, 2);
    CV(std::get<0>(r_), V{0.0, 1.0, 1.0, 2.0, 3.0}, 1e-09, 4.0);
    CV(std::get<1>(r_), V{0.0, 1.0, 2.0, 3.0, 4.0}, 1e-09, 4.0);
  }
  CD(discrete_frechet(V{1, 2, 3, 4}, V{1, 2, 2, 3, 5}), 1.0, 1e-09);
  CI(lcss_length(V{1, 2, 3, 4}, V{1.1, 2.2, 2.9, 5, 4}, 0.25), 4LL);
  CI(edr_distance(V{1, 2, 3, 4}, V{1.1, 2.2, 2.9, 5, 4}, 0.25), 1LL);
  CV(pdist(MR(V{0, 0, 3, 4, 6, 8}, 2), "euclidean"), V{5.0, 10.0, 5.0}, 1e-09, 0.0);
  CM(cdist(MR(V{0, 0, 3, 4}, 2), MR(V{0, 1, 1, 1, 6, 8}, 2), "cityblock"), 2, 3, V{1.0, 2.0, 14.0, 6.0, 5.0, 7.0}, 1e-09, 0.0);
  CM(squareform(V{1, 2, 3}), 3, 3, V{0.0, 1.0, 2.0, 1.0, 0.0, 3.0, 2.0, 3.0, 0.0}, 1e-09, 0.0);
  CI(nearest_neighbor(V{0.3, 0.5}, MR(V{0, 0, 1, 1, 5, 5}, 2)), 0LL);
  CV(knn_indices(V{0.3, 0.5}, MR(V{0, 0, 1, 1, 5, 5, 0.4, 0.9}, 2), 2), V{3.0, 0.0}, 1e-09, 0.0);
  CI(knn_classify(V{0.3, 0.5}, MR(V{0, 0, 1, 1, 5, 5, 6, 6}, 2), IV(V{0, 0, 1, 1}), 3), 0LL);
  CD(knn_regress(V{0.3, 0.5}, MR(V{0, 0, 1, 1, 5, 5, 6, 6}, 2), V{1, 2, 10, 12}, 2), 1.5, 1e-09);
  CD(rbf_kernel(V{1, 2, 3, 4}, V{2, 4, 1, 7}, 0.1), 0.16529888822158653, 1e-09);
  CD(laplacian_kernel(V{1, 2, 3, 4}, V{2, 4, 1, 7}, 0.1), 0.44932896411722156, 1e-09);
  CD(polynomial_kernel(V{1, 2, 3, 4}, V{2, 4, 1, 7}, 2.0, 0.1, 1.0), 26.010000000000005, 1e-09);
  CD(sigmoid_kernel(V{1, 2, 3, 4}, V{2, 4, 1, 7}, 0.05, 0.5), 0.9878803970168318, 1e-09);
  CM(kernel_matrix(MR(V{0, 0, 1, 1, 2, 0}, 2), "rbf", 0.5), 3, 3, V{1.0, 0.36787944117144233, 0.1353352832366127, 0.36787944117144233, 1.0, 0.36787944117144233, 0.1353352832366127, 0.36787944117144233, 1.0}, 1e-09, 0.0);
  CV(kde_pdf(V{1, 2, 2.5, 4}, V{0, 1, 2, 3, 4}, 0.8, "epanechnikov"), V{0.0, 0.23437500000000003, 0.37719726562500006, 0.14282226562500003, 0.23437500000000003}, 1e-09, 0.0);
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

# ---- gen_ml_distance.py ----
# gen_ml_distance.py -- independent reference + test/catalog generator for ml_distance.hpp
import sys, os, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tg import *
import scipy.spatial.distance as sd
import scipy.stats as sst
from sklearn.neighbors import NearestNeighbors, KNeighborsClassifier, KNeighborsRegressor, KernelDensity
import sklearn.metrics.pairwise as skp

# ----------------------------------------------------------------------------- reference functions (same names as the C++ API)
def _A(x): return np.asarray(x, float)
def _ok(a, b): return len(a) > 0 and len(a) == len(b) and not (np.isnan(_A(a)).any() or np.isnan(_A(b)).any())
def _w(f):
    def g(a, b, *r):
        if not _ok(a, b): return NAN
        with np.errstate(all='ignore'):
            return float(f(_A(a), _A(b), *r))
    return g
sq_euclidean = _w(sd.sqeuclidean); manhattan_distance = _w(sd.cityblock); chebyshev_distance = _w(sd.chebyshev)
def minkowski_distance(a, b, p):
    if not _ok(a, b) or not (p > 0 and math.isfinite(p)): return NAN
    return float(sd.minkowski(_A(a), _A(b), p))
def canberra_distance(a, b): return _w(sd.canberra)(a, b)
def braycurtis_distance(a, b):
    if not _ok(a, b) or np.sum(np.abs(_A(a) + _A(b))) == 0: return NAN
    return float(sd.braycurtis(_A(a), _A(b)))
def cosine_distance(a, b):
    if not _ok(a, b) or not np.any(_A(a)) or not np.any(_A(b)): return NAN
    return float(sd.cosine(_A(a), _A(b)))
def correlation_distance(a, b):
    if not _ok(a, b) or np.ptp(_A(a)) == 0 or np.ptp(_A(b)) == 0: return NAN
    return float(sd.correlation(_A(a), _A(b)))
def jaccard_distance(a, b):
    if not _ok(a, b): return NAN
    if not np.any(_A(a)) and not np.any(_A(b)): return 0.0
    return float(sd.jaccard(_A(a) != 0, _A(b) != 0))
def dice_distance(a, b):
    if not _ok(a, b): return NAN
    if not np.any(_A(a)) and not np.any(_A(b)): return NAN
    return float(sd.dice(_A(a) != 0, _A(b) != 0))
def hamming_fraction(a, b): return _w(sd.hamming)(a, b)
def seuclidean_distance(a, b, var):
    if not _ok(a, b) or len(var) != len(a) or not all(v > 0 and math.isfinite(v) for v in var): return NAN
    return float(sd.seuclidean(_A(a), _A(b), _A(var)))
def wasserstein_1d(u, v):
    if len(u) == 0 or len(v) == 0 or np.isnan(_A(u)).any() or np.isnan(_A(v)).any(): return NAN
    return float(sst.wasserstein_distance(_A(u), _A(v)))
def energy_distance(u, v):
    if len(u) == 0 or len(v) == 0 or np.isnan(_A(u)).any() or np.isnan(_A(v)).any(): return NAN
    return float(sst.energy_distance(_A(u), _A(v)))
def _pq(p, q): return _ok(p, q) and (_A(p) >= 0).all() and (_A(q) >= 0).all()
def hellinger_distance(p, q): return float(np.sqrt(0.5 * np.sum((np.sqrt(_A(p)) - np.sqrt(_A(q))) ** 2))) if _pq(p, q) else NAN
def total_variation_distance(p, q): return float(0.5 * np.sum(np.abs(_A(p) - _A(q)))) if _pq(p, q) else NAN
def bhattacharyya_distance(p, q):
    if not _pq(p, q): return NAN
    bc = float(np.sum(np.sqrt(_A(p) * _A(q)))); return INF if bc <= 0 else float(-np.log(bc))
def chi_square_distance(p, q):
    if not _pq(p, q): return NAN
    p, q = _A(p), _A(q); s = p + q; m = s > 0
    return float(0.5 * np.sum((p[m] - q[m]) ** 2 / s[m]))
def _dtw_D(a, b, window):
    n, m = len(a), len(b); w = max(n, m) if window < 0 else max(window, abs(n - m))
    D = np.full((n + 1, m + 1), np.inf); D[0, 0] = 0
    for i in range(1, n + 1):
        for j in range(1, m + 1):
            if abs(i - j) <= w: D[i, j] = abs(a[i - 1] - b[j - 1]) + min(D[i - 1, j - 1], D[i - 1, j], D[i, j - 1])
    return D
def _bad(a, b): return len(a) == 0 or len(b) == 0 or np.isnan(_A(a)).any() or np.isnan(_A(b)).any()
def dtw_distance(a, b, window=-1): return NAN if _bad(a, b) else float(_dtw_D(a, b, window)[-1, -1])
def dtw_path(a, b, window=-1):
    if _bad(a, b): return ([], [])
    D = _dtw_D(a, b, window); i, j = len(a), len(b); pi, pj = [], []
    while i > 0 and j > 0:
        pi.append(i - 1); pj.append(j - 1)
        d, u, l = D[i - 1, j - 1], D[i - 1, j], D[i, j - 1]
        if d <= u and d <= l: i -= 1; j -= 1
        elif u <= l: i -= 1
        else: j -= 1
    return (pi[::-1], pj[::-1])
def discrete_frechet(a, b):
    if _bad(a, b): return NAN
    n, m = len(a), len(b); ca = np.full((n, m), -1.0)
    def c(i, j):
        if ca[i, j] > -1: return ca[i, j]
        d = abs(a[i] - b[j])
        if i == 0 and j == 0: r = d
        elif i == 0: r = max(c(0, j - 1), d)
        elif j == 0: r = max(c(i - 1, 0), d)
        else: r = max(min(c(i - 1, j), c(i - 1, j - 1), c(i, j - 1)), d)
        ca[i, j] = r; return r
    sys.setrecursionlimit(10000)
    return float(c(n - 1, m - 1))
def lcss_length(a, b, eps):
    if _bad(a, b) or not eps >= 0: return -2**63
    L = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
    for i, x in enumerate(a):
        for j, y in enumerate(b): L[i + 1][j + 1] = L[i][j] + 1 if abs(x - y) <= eps else max(L[i][j + 1], L[i + 1][j])
    return L[-1][-1]
def edr_distance(a, b, eps):
    if (len(a) and np.isnan(_A(a)).any()) or (len(b) and np.isnan(_A(b)).any()) or not eps >= 0: return -2**63
    E = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
    for i in range(len(a) + 1): E[i][0] = i
    for j in range(len(b) + 1): E[0][j] = j
    for i in range(1, len(a) + 1):
        for j in range(1, len(b) + 1):
            E[i][j] = min(E[i - 1][j - 1] + (0 if abs(a[i - 1] - b[j - 1]) <= eps else 1), E[i - 1][j] + 1, E[i][j - 1] + 1)
    return E[-1][-1]
_MET = {'euclidean': 'euclidean', 'sqeuclidean': 'sqeuclidean', 'cityblock': 'cityblock', 'manhattan': 'cityblock', 'chebyshev': 'chebyshev', 'minkowski': 'minkowski',
        'canberra': 'canberra', 'braycurtis': 'braycurtis', 'cosine': 'cosine', 'correlation': 'correlation', 'hamming': 'hamming', 'jaccard': 'jaccard', 'dice': 'dice'}
def _mok(m): return m.size > 0 and not np.isnan(m).any()
def pdist(m, metric="euclidean", p=2.0):
    k = _MET.get(metric.lower())
    if k is None or not _mok(m) or (k == 'minkowski' and not p > 0): return []
    if m.shape[0] == 1: return []
    kw = {'p': p} if k == 'minkowski' else {}
    X = m != 0 if k in ('jaccard', 'dice') else m
    return sd.pdist(X, k, **kw).tolist()
def cdist(a, b, metric="euclidean", p=2.0):
    k = _MET.get(metric.lower())
    if k is None or not _mok(a) or not _mok(b) or a.shape[1] != b.shape[1] or (k == 'minkowski' and not p > 0): return np.zeros((0, 0))
    kw = {'p': p} if k == 'minkowski' else {}
    X, Y = (a != 0, b != 0) if k in ('jaccard', 'dice') else (a, b)
    return sd.cdist(X, Y, k, **kw)
def squareform(d):
    L = len(d); n = 1
    while n * (n - 1) // 2 < L: n += 1
    if L == 0 or n * (n - 1) // 2 != L: return np.zeros((0, 0))
    return sd.squareform(_A(d))
def ints_(v): return [int(i) for i in v]
_SKM = {'euclidean': 'euclidean', 'manhattan': 'manhattan', 'cityblock': 'manhattan', 'chebyshev': 'chebyshev', 'cosine': 'cosine'}
def _nn(q, data, metric):
    return NearestNeighbors(n_neighbors=len(data), algorithm='brute', metric=_SKM[metric]).fit(data).kneighbors(np.asarray([q], float))[1][0]
def nearest_neighbor(q, data, metric="euclidean"): return int(_nn(q, data, metric)[0])
def knn_indices(q, data, k, metric="euclidean"):
    if k < 1: return []
    return [int(i) for i in _nn(q, data, metric)[:k]]
def knn_classify(q, data, labels, k, metric="euclidean"):
    return int(KNeighborsClassifier(n_neighbors=min(k, len(data)), algorithm='brute', metric=_SKM[metric]).fit(data, labels).predict(np.asarray([q], float))[0])
def knn_regress(q, data, y, k, metric="euclidean"):
    return float(KNeighborsRegressor(n_neighbors=min(k, len(data)), algorithm='brute', metric=_SKM[metric]).fit(data, y).predict(np.asarray([q], float))[0])
def _k1(f, a, b, **kw):
    if not _ok(a, b): return NAN
    return float(f(np.asarray([a], float), np.asarray([b], float), **kw)[0, 0])
def rbf_kernel(a, b, gamma): return NAN if not gamma >= 0 or not _ok(a, b) else (1.0 if gamma == 0 else _k1(skp.rbf_kernel, a, b, gamma=gamma))   # sklearn rejects gamma = 0
def laplacian_kernel(a, b, gamma): return NAN if not gamma >= 0 or not _ok(a, b) else (1.0 if gamma == 0 else _k1(skp.laplacian_kernel, a, b, gamma=gamma))
def polynomial_kernel(a, b, degree, gamma, coef0):
    if not degree >= 0 or not _ok(a, b): return NAN
    return 1.0 if degree == 0 else _k1(skp.polynomial_kernel, a, b, degree=degree, gamma=gamma, coef0=coef0)   # sklearn needs degree >= 1; x^0 = 1
def sigmoid_kernel(a, b, gamma, coef0): return _k1(skp.sigmoid_kernel, a, b, gamma=gamma, coef0=coef0)
def kernel_matrix(m, kernel, gamma=0.0, degree=3.0, coef0=1.0):
    k = kernel.lower()
    if not _mok(m) or k not in ('linear', 'rbf', 'laplacian', 'polynomial', 'sigmoid'): return np.zeros((0, 0))
    g = gamma if gamma > 0 else 1.0 / m.shape[1]
    return {'linear': lambda: skp.linear_kernel(m), 'rbf': lambda: skp.rbf_kernel(m, gamma=g), 'laplacian': lambda: skp.laplacian_kernel(m, gamma=g),
            'polynomial': lambda: skp.polynomial_kernel(m, degree=degree, gamma=g, coef0=coef0), 'sigmoid': lambda: skp.sigmoid_kernel(m, gamma=g, coef0=coef0)}[k]()
def kde_pdf(data, grid, bandwidth, kernel="gaussian"):
    if len(data) == 0 or not bandwidth > 0 or np.isnan(_A(data)).any() or kernel.lower() not in ('gaussian', 'tophat', 'epanechnikov', 'exponential', 'linear', 'cosine'): return []
    if len(grid) == 0: return []
    kd = KernelDensity(kernel=kernel.lower(), bandwidth=bandwidth).fit(_A(data)[:, None])
    return np.exp(kd.score_samples(_A(grid)[:, None])).tolist()
def mat_from_rows(flat, cols): return np.asarray(flat, float).reshape(-1, cols)
true = True; false = False; nan = NAN; inf = INF

NS = dict(globals())
G = Gen(NS)
rng = np.random.default_rng(20261221)
def d(name, n, scale=1.0): return G.dat(name, np.round(rng.normal(size=n) * scale, 3))
a1 = G.dat('a1', [2.5]); b1 = G.dat('b1', [-1.0]); a2 = d('a2', 2); b2 = d('b2', 2); a5 = d('a5', 5); b5 = d('b5', 5); a8 = d('a8', 8); b8 = d('b8', 8); a20 = d('a20', 20); b20 = d('b20', 20)
z5 = G.dat('z5', [0.0] * 5); c5 = G.dat('c5', [2.0] * 5)
bin1 = G.dat('bin1', [1, 0, 1, 1, 0, 0, 1, 0]); bin2 = G.dat('bin2', [1, 1, 0, 1, 0, 1, 0, 0]); bin3 = G.dat('bin3', [0, 0, 0, 0, 0, 0, 0, 0])
pp = G.dat('pp', [0.1, 0.2, 0.3, 0.4]); qq = G.dat('qq', [0.25, 0.25, 0.25, 0.25]); pd_ = G.dat('pd_', [0.5, 0.5, 0.0, 0.0]); qd_ = G.dat('qd_', [0.0, 0.0, 0.5, 0.5])
u7 = d('u7', 7); v11 = d('v11', 11, 2.0)
var5 = G.dat('var5', [0.5, 1.0, 2.0, 4.0, 0.25])
s1 = G.dat('s1', np.round(np.sin(np.arange(15) / 2.0), 3)); s2 = G.dat('s2', np.round(np.sin(np.arange(11) / 1.5 + 0.4), 3)); s3 = d('s3', 9)
M6 = G.dat('M6', np.round(rng.normal(size=18), 3)); M5 = G.dat('M5', np.round(rng.normal(size=15), 3)); Mbin = G.dat('Mbin', [1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 1, 1, 1, 0, 0, 0, 1, 0, 1, 1, 0, 0, 1])
D12 = G.dat('D12', np.round(rng.normal(size=36) * 2, 3)); Q3 = G.dat('Q3', [0.3, -0.7, 1.1]); Q3b = G.dat('Q3b', [-2.0, 1.4, 0.2])
lab12 = G.dat('lab12', [0, 1, 2, 0, 1, 2, 0, 1, 2, 1, 1, 0]); y12 = d('y12', 12, 3.0)
KD = G.dat('KD', np.round(rng.normal(size=25) * 1.5 + 1, 3)); GRID = G.dat('GRID', np.round(np.linspace(-4, 6, 21), 3))
NS.update({k: v for k, v in dict(a1=a1, b1=b1, a2=a2, b2=b2, a5=a5, b5=b5, a8=a8, b8=b8, a20=a20, b20=b20, z5=z5, c5=c5, bin1=bin1, bin2=bin2, bin3=bin3, pp=pp, qq=qq, pd_=pd_, qd_=qd_,
                                u7=u7, v11=v11, var5=var5, s1=s1, s2=s2, s3=s3, M6=M6, M5=M5, Mbin=Mbin, D12=D12, Q3=Q3, Q3b=Q3b, lab12=lab12, y12=y12, KD=KD, GRID=GRID).items()})

G.group('vector_distances')
PAIRS = [('a1', 'b1'), ('a2', 'b2'), ('a5', 'b5'), ('a8', 'b8'), ('a20', 'b20'), ('a5', 'a5'), ('a5', 'z5'), ('z5', 'c5'), ('a5', 'c5'), ('bin1', 'bin2')]
for fn in ['sq_euclidean', 'manhattan_distance', 'chebyshev_distance', 'canberra_distance', 'braycurtis_distance', 'cosine_distance', 'correlation_distance', 'hamming_fraction']:
    for x, y in PAIRS: G.case('%s(%s, %s)' % (fn, x, y), 1e-12)
    G.case('%s([], [])' % fn, expect=NAN); G.case('%s(a5, a8)' % fn, expect=NAN); G.case('%s([1.0, nan, 3.0], [1.0, 2.0, 3.0])' % fn, expect=NAN)
for p in [0.5, 1.0, 1.5, 2.0, 3.0, 7.0]:
    for x, y in [('a1', 'b1'), ('a5', 'b5'), ('a20', 'b20'), ('a5', 'z5')]: G.case('minkowski_distance(%s, %s, %s)' % (x, y, p), 1e-12)
for e in ['minkowski_distance(a5, b5, 0.0)', 'minkowski_distance(a5, b5, -1.0)', 'minkowski_distance(a5, b5, nan)', 'minkowski_distance(a5, b5, inf)']: G.case(e, expect=NAN)
for x, y in [('bin1', 'bin2'), ('bin1', 'bin1'), ('bin3', 'bin3'), ('bin1', 'bin3'), ('a5', 'b5'), ('a5', 'z5')]:
    G.case('jaccard_distance(%s, %s)' % (x, y), 1e-12); G.case('dice_distance(%s, %s)' % (x, y), 1e-12)
var8 = G.dat('var8', [0.5, 1.0, 2.0, 4.0, 0.25, 3.0, 1.5, 0.75]); NS['var8'] = var8
G.case('seuclidean_distance(a1, b1, [0.5])', 1e-12); G.case('seuclidean_distance(a5, b5, var5)', 1e-12); G.case('seuclidean_distance(a8, b8, var8)', 1e-12); G.case('seuclidean_distance(a5, a5, var5)', 1e-12)
G.case('seuclidean_distance(a5, b5, [1.0, 1.0, 0.0, 1.0, 1.0])', expect=NAN); G.case('seuclidean_distance(a5, b5, [1.0, 1.0])', expect=NAN); G.case('seuclidean_distance(a5, b5, [1.0, 1.0, -1.0, 1.0, 1.0])', expect=NAN)
G.case('braycurtis_distance([1.0, -1.0], [-1.0, 1.0])', expect=NAN)
for x, y in [('u7', 'v11'), ('v11', 'u7'), ('a5', 'b5'), ('a1', 'b1'), ('a5', 'a5'), ('u7', 'u7')]:
    G.case('wasserstein_1d(%s, %s)' % (x, y), 1e-12); G.case('energy_distance(%s, %s)' % (x, y), 1e-12)
G.case('wasserstein_1d([], u7)', expect=NAN); G.case('energy_distance(u7, [])', expect=NAN); G.case('wasserstein_1d([1.0, nan], u7)', expect=NAN)
G.case('wasserstein_1d([0.0, 1.0], [5.0, 6.0])', 1e-12); G.case('energy_distance([0.0, 1.0], [5.0, 6.0])', 1e-12)
for fn in ['hellinger_distance', 'total_variation_distance', 'bhattacharyya_distance', 'chi_square_distance']:
    for x, y in [('pp', 'qq'), ('pp', 'pp'), ('pd_', 'qd_'), ('pd_', 'pp'), ('qq', 'pd_')]: G.case('%s(%s, %s)' % (fn, x, y), 1e-12)
    G.case('%s([0.5, -0.5], [0.5, 0.5])' % fn, expect=NAN); G.case('%s([], [])' % fn, expect=NAN); G.case('%s(pp, [0.5, 0.5])' % fn, expect=NAN)
G.case('chi_square_distance([0.0, 1.0], [0.0, 3.0])', 1e-12)

G.group('alignment')
for x, y in [('s1', 's2'), ('s2', 's1'), ('s1', 's3'), ('a5', 'b5'), ('a1', 'b1'), ('a5', 'a5'), ('a8', 'b5'), ('a1', 'a8')]:
    for w in [-1, 0, 1, 3, 10]:
        G.case('dtw_distance(%s, %s, %d)' % (x, y, w), 1e-12)
        G.case('dtw_path(%s, %s, %d)' % (x, y, w), 1e-12)
    G.case('dtw_distance(%s, %s)' % (x, y), 1e-12)
G.case('dtw_distance([], s1)', expect=NAN); G.case('dtw_distance(s1, [1.0, nan])', expect=NAN); G.case('dtw_path([], s1)', expect=([], []))
G.case('dtw_distance([1.0, 2.0, 3.0], [1.0, 2.0, 2.0, 3.0])', 1e-12)
for x, y in [('s1', 's2'), ('s2', 's1'), ('a5', 'b5'), ('a1', 'b1'), ('a8', 'b5'), ('a5', 'a5'), ('s3', 's1')]: G.case('discrete_frechet(%s, %s)' % (x, y), 1e-12)
G.case('discrete_frechet([], s1)', expect=NAN); G.case('discrete_frechet(s1, [nan])', expect=NAN)
for x, y in [('s1', 's2'), ('a5', 'b5'), ('a8', 'b5'), ('a5', 'a5'), ('a1', 'b1')]:
    for e in [0.0, 0.1, 0.5, 2.0]: G.case('lcss_length(%s, %s, %s)' % (x, y, e), expect=lcss_length(NS[x], NS[y], e)); G.case('edr_distance(%s, %s, %s)' % (x, y, e), expect=edr_distance(NS[x], NS[y], e))
G.case('lcss_length([], s1, 0.1)', expect=-2**63); G.case('lcss_length(s1, s2, -1.0)', expect=-2**63); G.case('edr_distance([], [1.0, 2.0, 3.0], 0.1)', expect=3); G.case('edr_distance([1.0, nan], s1, 0.1)', expect=-2**63)
G.case('edr_distance([], [], 0.1)', expect=0)

G.group('pairwise_and_neighbours')
METS = ['euclidean', 'sqeuclidean', 'cityblock', 'manhattan', 'chebyshev', 'canberra', 'braycurtis', 'cosine', 'correlation', 'hamming', 'Euclidean']
for mt in METS:
    G.case('pdist(mat_from_rows(M6, 3), "%s")' % mt, 1e-12); G.case('pdist(mat_from_rows(M5, 3), "%s")' % mt, 1e-12)
    G.case('cdist(mat_from_rows(M6, 3), mat_from_rows(M5, 3), "%s")' % mt, 1e-12)
for mt in ['jaccard', 'dice']:
    G.case('pdist(mat_from_rows(Mbin, 4), "%s")' % mt, 1e-12); G.case('cdist(mat_from_rows(Mbin, 4), mat_from_rows(Mbin, 4), "%s")' % mt, 1e-12)
for p in [1.0, 3.0, 0.5]: G.case('pdist(mat_from_rows(M6, 3), "minkowski", %s)' % p, 1e-12); G.case('cdist(mat_from_rows(M6, 3), mat_from_rows(M5, 3), "minkowski", %s)' % p, 1e-12)
G.case('pdist(mat_from_rows(M6, 3))', 1e-12); G.case('cdist(mat_from_rows(M6, 3), mat_from_rows(M5, 3))', 1e-12)
G.case('pdist(mat_from_rows(M6, 3), "nosuch")', expect=[]); G.case('pdist(mat_from_rows([1.0, 2.0, 3.0], 3))', expect=[]); G.case('pdist(mat_from_rows(M6, 3), "minkowski", 0.0)', expect=[])
G.case('cdist(mat_from_rows([1.0, 2.0, 3.0, 4.0], 2), mat_from_rows([1.0, 2.0, 3.0], 3))', expect=np.zeros((0, 0))); G.case('cdist(mat_from_rows(M6, 3), mat_from_rows(M5, 3), "nosuch")', expect=np.zeros((0, 0)))
G.case('pdist(mat_from_rows([1.0, nan, 3.0, 4.0], 2))', expect=[])
for L in [1, 3, 6, 10, 15]: G.case('squareform(%s)' % np.round(rng.normal(size=L), 3).tolist(), 1e-12)
G.case('squareform([])', expect=np.zeros((0, 0))); G.case('squareform([1.0, 2.0])', expect=np.zeros((0, 0)))
for mt in ['euclidean', 'manhattan', 'cityblock', 'chebyshev', 'cosine']:
    for q in ['Q3', 'Q3b']:
        G.case('nearest_neighbor(%s, mat_from_rows(D12, 3), "%s")' % (q, mt), expect=nearest_neighbor(NS[q], np.asarray(D12).reshape(-1, 3), mt))
        for k in [1, 3, 5, 12, 40]:
            G.case('knn_indices(%s, mat_from_rows(D12, 3), %d, "%s")' % (q, k, mt), expect=knn_indices(NS[q], np.asarray(D12).reshape(-1, 3), k, mt))
        for k in [1, 3, 4, 5, 7]:
            G.case('knn_classify(%s, mat_from_rows(D12, 3), ints_(lab12), %d, "%s")' % (q, k, mt), expect=knn_classify(NS[q], np.asarray(D12).reshape(-1, 3), lab12, k, mt))
            G.case('knn_regress(%s, mat_from_rows(D12, 3), y12, %d, "%s")' % (q, k, mt), 1e-12, expect=knn_regress(NS[q], np.asarray(D12).reshape(-1, 3), y12, k, mt))
G.case('nearest_neighbor(Q3, mat_from_rows(D12, 3))', expect=nearest_neighbor(Q3, np.asarray(D12).reshape(-1, 3)))
G.case('knn_indices(Q3, mat_from_rows(D12, 3), 0)', expect=[]); G.case('knn_indices([1.0, 2.0], mat_from_rows(D12, 3), 2)', expect=[]); G.case('nearest_neighbor([1.0, 2.0], mat_from_rows(D12, 3))', expect=-2**63)
G.case('nearest_neighbor(Q3, mat_from_rows(D12, 3), "nosuch")', expect=-2**63); G.case('knn_classify(Q3, mat_from_rows(D12, 3), ints_([0, 1]), 3)', expect=-2**63)
G.case('knn_regress(Q3, mat_from_rows(D12, 3), [1.0, 2.0], 3)', expect=NAN); G.case('knn_indices([nan, 0.0, 0.0], mat_from_rows(D12, 3), 2)', expect=[])
G.case('knn_classify([0.5], mat_from_rows([0.0, 0.0, 1.0, 1.0], 1), ints_([5, 7, 7, 5]), 2)', expect=5)   # tie -> smaller label (hand-derived from the documented rule)

G.group('kernels_and_kde')
for x, y in [('a1', 'b1'), ('a5', 'b5'), ('a8', 'b8'), ('a5', 'a5'), ('a5', 'z5')]:
    for g in [0.0, 0.1, 1.0, 2.5]:
        G.case('rbf_kernel(%s, %s, %s)' % (x, y, g), 1e-12); G.case('laplacian_kernel(%s, %s, %s)' % (x, y, g), 1e-12)
    for dg, gm, c0 in [(1.0, 1.0, 0.0), (2.0, 0.5, 1.0), (3.0, 0.1, 2.0), (2.0, 1.0, -0.5), (0.0, 1.0, 1.0)]:
        G.case('polynomial_kernel(%s, %s, %s, %s, %s)' % (x, y, dg, gm, c0), 1e-12)
    for gm, c0 in [(0.1, 0.0), (0.5, 1.0), (2.0, -1.0)]: G.case('sigmoid_kernel(%s, %s, %s, %s)' % (x, y, gm, c0), 1e-12)
for e in ['rbf_kernel(a5, a8, 1.0)', 'rbf_kernel(a5, b5, -1.0)', 'rbf_kernel([], [], 1.0)', 'laplacian_kernel(a5, b5, nan)', 'polynomial_kernel(a5, b5, -1.0, 1.0, 0.0)', 'sigmoid_kernel(a5, [nan, 0.0, 0.0, 0.0, 0.0], 1.0, 0.0)']:
    G.case(e, expect=NAN)
for kn in ['linear', 'rbf', 'laplacian', 'polynomial', 'sigmoid', 'RBF']:
    G.case('kernel_matrix(mat_from_rows(M6, 3), "%s")' % kn, 1e-12); G.case('kernel_matrix(mat_from_rows(M6, 3), "%s", 0.7, 2.0, 0.5)' % kn, 1e-12)
G.case('kernel_matrix(mat_from_rows(M6, 3), "nosuch")', expect=np.zeros((0, 0))); G.case('kernel_matrix(mat_from_rows([1.0, nan], 2), "rbf")', expect=np.zeros((0, 0)))
for kn in ['gaussian', 'tophat', 'epanechnikov', 'exponential', 'linear', 'cosine', 'Gaussian']:
    for h in [0.3, 1.0, 2.5]: G.case('kde_pdf(KD, GRID, %s, "%s")' % (h, kn), 1e-9)
    G.case('kde_pdf([1.37], GRID, 1.0, "%s")' % kn, 1e-9)
G.case('kde_pdf(KD, GRID, 1.0)', 1e-9)
G.case('kde_pdf([], GRID, 1.0)', expect=[]); G.case('kde_pdf(KD, GRID, 0.0)', expect=[]); G.case('kde_pdf(KD, GRID, 1.0, "nosuch")', expect=[]); G.case('kde_pdf(KD, [], 1.0)', expect=[]); G.case('kde_pdf([1.0, nan], GRID, 1.0)', expect=[])

# ----------------------------------------------------------------------------- catalog entries
HDR = ('# Distances and machine-learning helpers: vector distances, probability distances, DTW / Frechet / LCSS / EDR, pairwise matrices, k-nearest neighbours, kernels, KDE.\n'
       '# Vector distances take two equal-length series (empty, mismatched or NaN input gives NaN). Matrices hold one observation per row. Probability distances do not\n'
       '# normalise their inputs. Expected example results come from scipy.spatial / scipy.stats / scikit-learn (see tests/math/ml_distance_test.cpp). See docs/CATALOG.md.')
C = Catalog(NS, 'ml_distance', 'ml', HDR)
VD = ' Equal-length series; an empty input, different lengths or any NaN gives NaN.'
EX = '[1, 2, 3, 4], [2, 4, 1, 7]'
def vd(name, summary, desc, kw, formula=None, ex=EX, see=None):
    C.fn(name, 'ml/distance', '(a: series, b: series) -> float', summary, desc + VD, kw, '%s(%s)' % (name, ex), formula=formula, see_also=see or ['pdist', 'cdist'])
vd('sq_euclidean', 'Squared Euclidean distance sum (a - b)^2.', 'Skips the square root (cheaper, same ordering as the Euclidean distance; use euclidean_distance for the root).', ['squared euclidean', 'sqeuclidean', 'l2 squared'], 'd=\\sum (a_i-b_i)^2', see=['euclidean_distance'])
vd('manhattan_distance', 'Manhattan (city-block, L1) distance sum |a - b|.', 'Matches scipy cityblock.', ['manhattan', 'cityblock', 'l1 distance', 'taxicab'], 'd=\\sum |a_i-b_i|')
vd('chebyshev_distance', 'Chebyshev (L-infinity) distance max |a - b|.', 'The largest coordinate difference.', ['chebyshev', 'linf', 'chessboard', 'max norm distance'], 'd=\\max_i |a_i-b_i|')
C.fn('minkowski_distance', 'ml/distance', '(a: series, b: series, p: float) -> float', 'Minkowski distance (sum |a - b|^p)^(1/p) of order p.', 'p = 1 Manhattan, p = 2 Euclidean; a metric for p >= 1. p must be finite and > 0, otherwise NaN.' + VD, ['minkowski', 'lp distance', 'p norm distance'],
     'minkowski_distance(%s, 3.0)' % EX, formula='d=\\left(\\sum |a_i-b_i|^p\\right)^{1/p}', see_also=['manhattan_distance', 'euclidean_distance'])
vd('canberra_distance', 'Canberra distance sum |a - b| / (|a| + |b|).', 'Terms where both values are 0 count as 0 (scipy). Very sensitive to values near zero.', ['canberra', 'weighted l1', 'relative difference'], 'd=\\sum \\frac{|a_i-b_i|}{|a_i|+|b_i|}')
vd('braycurtis_distance', 'Bray-Curtis dissimilarity sum |a - b| / sum |a + b|.', 'Ecology dissimilarity in [0, 1] for non-negative data; NaN when the denominator is 0.', ['bray curtis', 'dissimilarity', 'ecology distance'], 'd=\\frac{\\sum |a_i-b_i|}{\\sum |a_i+b_i|}')
vd('cosine_distance', 'Cosine distance 1 - cos(angle), clipped to [0, 2].', 'NaN if either vector is all zeros. Compare vec_cosine_similarity.', ['cosine distance', 'angular distance', 'cosine dissimilarity'], 'd=1-\\frac{a\\cdot b}{\\|a\\|\\|b\\|}', see=['vec_cosine_similarity'])
vd('correlation_distance', 'Correlation distance 1 - Pearson r, clipped to [0, 2].', 'Cosine distance of the mean-centred vectors; NaN if either vector is constant.', ['correlation distance', 'pearson distance', '1 - r'], 'd=1-r_{ab}')
vd('jaccard_distance', 'Jaccard distance of the nonzero patterns: (TF + FT) / (TT + TF + FT).', 'Values are treated as booleans (nonzero = true). Two all-zero vectors have distance 0.', ['jaccard', 'binary distance', 'set dissimilarity'], 'd=1-\\frac{|A\\cap B|}{|A\\cup B|}', ex='[1, 0, 1, 1, 0], [1, 1, 0, 1, 0]')
vd('dice_distance', 'Dice distance of the nonzero patterns: (TF + FT) / (2 TT + TF + FT).', 'Values are treated as booleans (nonzero = true). NaN when both vectors are all zeros.', ['dice', 'sorensen', 'binary distance'], 'd=1-\\frac{2|A\\cap B|}{|A|+|B|}', ex='[1, 0, 1, 1, 0], [1, 1, 0, 1, 0]')
vd('hamming_fraction', 'Fraction of positions where a and b differ (vector Hamming distance).', 'For the number of differing characters in text use hamming_distance.', ['hamming', 'mismatch fraction', 'vector hamming'], 'd=\\frac1n\\sum [a_i\\ne b_i]', ex='[1, 0, 1, 1, 0], [1, 1, 0, 1, 0]', see=['hamming_distance'])
C.fn('seuclidean_distance', 'ml/distance', '(a: series, b: series, var: series) -> float', 'Standardised Euclidean distance sqrt(sum (a - b)^2 / var).', 'var holds a positive finite variance per component (same length), otherwise NaN.' + VD, ['standardized euclidean', 'seuclidean', 'variance weighted distance'],
     'seuclidean_distance(%s, [1, 4, 9, 16])' % EX, formula='d=\\sqrt{\\sum \\frac{(a_i-b_i)^2}{v_i}}', see_also=['mahalanobis', 'euclidean_distance'])
C.fn('wasserstein_1d', 'ml/distance', '(u: series, v: series) -> float', 'First Wasserstein (earth mover) distance between two 1-D samples (scipy wasserstein_distance).', 'Integral of |F_u - F_v| for the empirical distributions; the samples may have different sizes. NaN for an empty sample or NaN values.', ['wasserstein', 'earth mover', 'emd', 'optimal transport'],
     'wasserstein_1d([0, 1, 3], [5, 6, 8, 9])', formula='W_1=\\int |F_u(x)-F_v(x)|\\,dx', see_also=['energy_distance'])
C.fn('energy_distance', 'ml/distance', '(u: series, v: series) -> float', 'Energy distance between two 1-D samples (scipy energy_distance).', 'sqrt(2) times the square root of the integral of (F_u - F_v)^2. Samples may have different sizes. NaN for an empty sample or NaN values.', ['energy distance', 'two sample distance', 'distribution distance'],
     'energy_distance([0, 1, 3], [5, 6, 8, 9])', see_also=['wasserstein_1d'])
def pdn(name, summary, desc, kw, formula=None):
    C.fn(name, 'ml/distance', '(p: series, q: series) -> float', summary, desc + ' Probability vectors (not normalised here), non-negative entries and equal length, otherwise NaN.', kw, '%s([0.1, 0.2, 0.3, 0.4], [0.25, 0.25, 0.25, 0.25])' % name, formula=formula, see_also=['kl_divergence', 'js_divergence'])
pdn('hellinger_distance', 'Hellinger distance sqrt(0.5 sum (sqrt p - sqrt q)^2), in [0, 1].', 'Zero for equal distributions, 1 for disjoint supports.', ['hellinger', 'probability distance', 'distribution distance'], 'H=\\sqrt{\\tfrac12\\sum(\\sqrt{p_i}-\\sqrt{q_i})^2}')
pdn('total_variation_distance', 'Total variation distance 0.5 sum |p - q|, in [0, 1].', 'The largest difference in probability the two distributions assign to any event.', ['total variation', 'tv distance', 'statistical distance'], 'TV=\\tfrac12\\sum|p_i-q_i|')
pdn('bhattacharyya_distance', 'Bhattacharyya distance -ln sum sqrt(p q).', 'Infinite for disjoint supports.', ['bhattacharyya', 'overlap distance', 'probability distance'], 'D_B=-\\ln\\sum\\sqrt{p_iq_i}')
pdn('chi_square_distance', 'Chi-square distance 0.5 sum (p - q)^2 / (p + q) between histograms.', 'Bins where p + q = 0 are skipped.', ['chi square distance', 'histogram distance', 'chi2'], '\\chi^2=\\tfrac12\\sum\\frac{(p_i-q_i)^2}{p_i+q_i}')
DT = 'window is the Sakoe-Chiba band half-width in samples (-1 = unconstrained; always widened to |len(a) - len(b)|). Series may have different lengths; empty or NaN input gives NaN / empty. '
C.fn('dtw_distance', 'ml/distance', '(a: series, b: series, window: int = -1) -> float', 'Dynamic time warping distance with |a_i - b_j| local cost (sum along the optimal path).', DT + 'Not normalised by path length.', ['dtw', 'dynamic time warping', 'time series alignment', 'elastic distance'],
     'dtw_distance([1, 2, 3, 4], [1, 2, 2, 3, 5], 2)', formula='D_{ij}=|a_i-b_j|+\\min(D_{i-1,j-1},D_{i-1,j},D_{i,j-1})', see_also=['dtw_path', 'discrete_frechet'])
C.fn('dtw_path', 'ml/distance', '(a: series, b: series, window: int = -1) -> (path_a: ints, path_b: ints)', 'Optimal DTW warping path as index pairs (path_a[k], path_b[k]) from (0, 0) to the last samples.', DT + 'Ties prefer the diagonal step, then the step along a.', ['dtw path', 'warping path', 'alignment indices'],
     'dtw_path([1, 2, 3, 4], [1, 2, 2, 3, 5], 2)', see_also=['dtw_distance'])
C.fn('discrete_frechet', 'ml/distance', '(a: series, b: series) -> float', 'Discrete Frechet ("dog leash") distance between two 1-D curves.', 'Minimum over monotone couplings of the maximum |a_i - b_j|. Different lengths allowed; empty or NaN input gives NaN.', ['frechet', 'discrete frechet', 'curve similarity', 'leash distance'],
     'discrete_frechet([1, 2, 3, 4], [1, 2, 2, 3, 5])', see_also=['dtw_distance'])
C.fn('lcss_length', 'ml/distance', '(a: series, b: series, eps: float) -> int', 'Longest common subsequence length where values match when |a_i - b_j| <= eps.', 'Dynamic programming in O(n m). eps >= 0; empty or NaN input gives the invalid integer.', ['lcss', 'longest common subsequence', 'trajectory similarity'],
     'lcss_length([1, 2, 3, 4], [1.1, 2.2, 2.9, 5, 4], 0.25)', see_also=['edr_distance', 'dtw_distance'])
C.fn('edr_distance', 'ml/distance', '(a: series, b: series, eps: float) -> int', 'Edit distance on real sequences: indels cost 1, substitution 0 when |a_i - b_j| <= eps else 1.', 'An integer edit count (EDR, Chen et al.). eps >= 0; NaN input gives the invalid integer; empty series are allowed.', ['edr', 'edit distance real', 'numeric edit distance'],
     'edr_distance([1, 2, 3, 4], [1.1, 2.2, 2.9, 5, 4], 0.25)', see_also=['lcss_length', 'edit_distance'])
MT = 'metric is one of euclidean, sqeuclidean, cityblock (manhattan), chebyshev, minkowski (order p), canberra, braycurtis, cosine, correlation, hamming, jaccard, dice (case-insensitive); an unknown metric or NaN data gives an empty result. '
C.fn('pdist', 'ml/distance', '(m: matrix, metric: text = "euclidean", p: float = 2.0) -> series', 'Condensed pairwise distances between the rows of a matrix (scipy pdist order).', MT + 'Output order (0,1), (0,2), ..., (1,2), ...: n (n - 1) / 2 values; use squareform for the full matrix.', ['pdist', 'pairwise distances', 'distance matrix', 'condensed'],
     'pdist(mat_from_rows([0, 0, 3, 4, 6, 8], 2), "euclidean")', see_also=['cdist', 'squareform'])
C.fn('cdist', 'ml/distance', '(a: matrix, b: matrix, metric: text = "euclidean", p: float = 2.0) -> matrix', 'Distance matrix between the rows of a and the rows of b (scipy cdist).', MT + 'a and b must have the same number of columns.', ['cdist', 'cross distance', 'distance matrix', 'pairwise'],
     'cdist(mat_from_rows([0, 0, 3, 4], 2), mat_from_rows([0, 1, 1, 1, 6, 8], 2), "cityblock")', see_also=['pdist'])
C.fn('squareform', 'ml/distance', '(d: series) -> matrix', 'Condensed distance vector to a full symmetric matrix with a zero diagonal (scipy squareform).', 'The length must be n (n - 1) / 2 for some n >= 2, otherwise an empty matrix.', ['squareform', 'condensed to square', 'distance matrix'],
     'squareform([1, 2, 3])', see_also=['pdist'])
KN = ' Rows of data are the reference points, query has one value per column. metric as in pdist (euclidean, manhattan / cityblock, chebyshev, cosine, ...). Ties go to the smaller row index.'
C.fn('nearest_neighbor', 'ml/distance', '(query: series, data: matrix, metric: text = "euclidean") -> int', 'Row index of the nearest row of data to the query point.', 'Bad input gives the invalid integer.' + KN, ['nearest neighbor', 'closest point', 'nn search'],
     'nearest_neighbor([0.3, 0.5], mat_from_rows([0, 0, 1, 1, 5, 5], 2))', see_also=['knn_indices'])
C.fn('knn_indices', 'ml/distance', '(query: series, data: matrix, k: int, metric: text = "euclidean") -> ints', 'Indices of the k nearest rows of data, nearest first.', 'k is capped at the number of rows; k < 1 or bad input gives an empty result.' + KN, ['knn', 'k nearest neighbors', 'neighbor search'],
     'knn_indices([0.3, 0.5], mat_from_rows([0, 0, 1, 1, 5, 5, 0.4, 0.9], 2), 2)', see_also=['knn_classify', 'knn_regress'])
C.fn('knn_classify', 'ml/distance', '(query: series, data: matrix, labels: ints, k: int, metric: text = "euclidean") -> int', 'Majority label among the k nearest rows of data (ties: smaller label).', 'labels has one entry per row of data. Bad input gives the invalid integer.' + KN, ['knn classifier', 'nearest neighbor classification', 'knn vote'],
     'knn_classify([0.3, 0.5], mat_from_rows([0, 0, 1, 1, 5, 5, 6, 6], 2), [0, 0, 1, 1], 3)', see_also=['knn_indices', 'knn_regress'])
C.fn('knn_regress', 'ml/distance', '(query: series, data: matrix, y: series, k: int, metric: text = "euclidean") -> float', 'Mean of y over the k nearest rows of data (k-NN regression).', 'y has one value per row of data. Bad input gives NaN.' + KN, ['knn regression', 'nearest neighbor regression', 'knn average'],
     'knn_regress([0.3, 0.5], mat_from_rows([0, 0, 1, 1, 5, 5, 6, 6], 2), [1, 2, 10, 12], 2)', see_also=['knn_classify'])
C.fn('rbf_kernel', 'ml/distance', '(a: series, b: series, gamma: float) -> float', 'Gaussian RBF kernel exp(-gamma |a - b|^2).', 'gamma >= 0.' + VD, ['rbf kernel', 'gaussian kernel', 'squared exponential'], 'rbf_kernel(%s, 0.1)' % EX, formula='k=e^{-\\gamma\\|a-b\\|^2}', see_also=['kernel_matrix'])
C.fn('laplacian_kernel', 'ml/distance', '(a: series, b: series, gamma: float) -> float', 'Laplacian kernel exp(-gamma |a - b|_1).', 'gamma >= 0.' + VD, ['laplacian kernel', 'exponential kernel', 'l1 kernel'], 'laplacian_kernel(%s, 0.1)' % EX, formula='k=e^{-\\gamma\\|a-b\\|_1}', see_also=['rbf_kernel'])
C.fn('polynomial_kernel', 'ml/distance', '(a: series, b: series, degree: float, gamma: float, coef0: float) -> float', 'Polynomial kernel (gamma a.b + coef0)^degree.', 'degree >= 0.' + VD, ['polynomial kernel', 'poly kernel', 'svm kernel'], 'polynomial_kernel(%s, 2.0, 0.1, 1.0)' % EX, formula='k=(\\gamma a\\cdot b+c_0)^d', see_also=['kernel_matrix'])
C.fn('sigmoid_kernel', 'ml/distance', '(a: series, b: series, gamma: float, coef0: float) -> float', 'Sigmoid (tanh) kernel tanh(gamma a.b + coef0).', 'Not positive semi-definite for all parameters.' + VD, ['sigmoid kernel', 'tanh kernel', 'neural kernel'], 'sigmoid_kernel(%s, 0.05, 0.5)' % EX, formula='k=\\tanh(\\gamma a\\cdot b+c_0)', see_also=['kernel_matrix'])
C.fn('kernel_matrix', 'ml/distance', '(m: matrix, kernel: text, gamma: float = 0.0, degree: float = 3.0, coef0: float = 1.0) -> matrix', 'Gram matrix of the rows of m for a named kernel (sklearn pairwise kernels).', 'kernel: linear, rbf, laplacian, polynomial or sigmoid; gamma <= 0 uses 1 / number of columns (scikit-learn default); degree and coef0 only matter for polynomial / sigmoid. Unknown kernel or NaN data gives an empty matrix.',
     ['gram matrix', 'kernel matrix', 'similarity matrix', 'svm kernel'], 'kernel_matrix(mat_from_rows([0, 0, 1, 1, 2, 0], 2), "rbf", 0.5)', see_also=['rbf_kernel', 'polynomial_kernel'])
C.fn('kde_pdf', 'ml/distance', '(data: series, grid: series, bandwidth: float, kernel: text = "gaussian") -> series', 'Kernel density estimate of a 1-D sample evaluated at the grid points.', 'f(x) = 1 / (n h) sum K((x - x_i) / h) with kernel gaussian, tophat, epanechnikov, exponential, linear or cosine (all integrate to 1; scikit-learn KernelDensity). bandwidth h > 0; empty data, NaN data or an unknown kernel give an empty series. See bandwidth_scott / bandwidth_silverman for h.',
     ['kde', 'kernel density', 'density estimate', 'smoothed histogram'], 'kde_pdf([1, 2, 2.5, 4], [0, 1, 2, 3, 4], 0.8, "epanechnikov")', formula='\\hat f(x)=\\frac1{nh}\\sum K\\left(\\frac{x-x_i}{h}\\right)', see_also=['bandwidth_scott', 'bandwidth_silverman'])

if __name__ == '__main__':
    for e in C.entries:
        if len(e['summary']) > 100: print('LONG', e['name'], len(e['summary']))
    here = os.path.dirname(os.path.abspath(__file__))
    root = r'C:\Users\b0owl\Projects\Scrub'
    G.group('catalog_examples')
    TESTX = {'knn_classify': 'knn_classify([0.3, 0.5], mat_from_rows([0, 0, 1, 1, 5, 5, 6, 6], 2), ints_([0, 0, 1, 1]), 3)'}
    toml = C.toml()
    for e in C.entries:
        if e['example']: G.case(TESTX.get(e['name'], e['example']), 1e-9)
    ref_src = open(os.path.join(here, 'tg.py'), encoding='utf-8').read() + '\n# ---- gen_ml_distance.py ----\n' + open(os.path.abspath(__file__), encoding='utf-8').read()
    hdr = ('// Tests for ml_distance.hpp: vector and probability distances, 1-D Wasserstein / energy, DTW / Frechet / LCSS / EDR, pdist / cdist / squareform, k-NN, kernels, KDE.\n'
           '// Expected values come from scipy.spatial / scipy.stats / scikit-learn / numpy (reference source at the end of this file); none from this C++.')
    cpp = G.emit_cpp(hdr, ['<scrub/math/ml_distance.hpp>'], ['using namespace scrub::math::ml;'], ref_src)
    open(os.path.join(root, 'tests', 'math', 'ml_distance_test.cpp'), 'w', encoding='utf-8', newline='\n').write(cpp)
    open(os.path.join(root, 'stdlib', 'math', 'ml_distance.toml'), 'w', encoding='utf-8', newline='\n').write(toml)
    print('cases', G.ncases, 'entries', len(C.entries))

#endif
