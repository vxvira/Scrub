// Generated from the catalog definitions; expected values come from numpy/scipy (see the generator in the repo history of this file).
// Decomposition outputs with free signs are compared after the documented sign normalisation or through reconstruction.
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <vector>
#include <scrub/math/linalg.hpp>
#include <scrub/math/linalg_decomp.hpp>
#include <scrub/math/linalg_stats.hpp>
#include "check.hpp"

using scrub::Inf;
using scrub::Matrix;
using scrub::NaN;
using scrub::Vec;

namespace {
[[maybe_unused]] bool close_to(double a, double e, double tol) {
  if (std::isnan(a) && std::isnan(e)) return true;
  if (std::isinf(a) || std::isinf(e)) return a == e;
  const double d = std::fabs(a - e);
  return d <= 1e-12 || d <= tol * std::fmax(std::fabs(a), std::fabs(e));
}
[[maybe_unused]] void chk(const char* label, double a, double e, double tol) {
  ++scrub_test::checks();
  if (!close_to(a, e, tol)) {
    ++scrub_test::failures();
    std::printf("  %s: got %.17g expected %.17g (tol %g)\n", label, a, e, tol);
  }
}
[[maybe_unused]] void chk_vec(const char* label, const std::vector<double>& a, const std::vector<double>& e, double tol) {
  ++scrub_test::checks();
  if (a.size() != e.size()) {
    ++scrub_test::failures();
    std::printf("  %s: size %zu expected %zu\n", label, a.size(), e.size());
    return;
  }
  for (std::size_t i = 0; i < a.size(); ++i)
    if (!close_to(a[i], e[i], tol)) {
      ++scrub_test::failures();
      std::printf("  %s[%zu]: got %.17g expected %.17g (tol %g)\n", label, i, a[i], e[i], tol);
      return;
    }
}
[[maybe_unused]] void chk_i(const char* label, std::int64_t a, std::int64_t e) {
  ++scrub_test::checks();
  if (a != e) {
    ++scrub_test::failures();
    std::printf("  %s: got %lld expected %lld\n", label, static_cast<long long>(a), static_cast<long long>(e));
  }
}
[[maybe_unused]] void chk_mat(const char* label, const Matrix& m, long r, long c, const std::vector<double>& e, double tol) {
  ++scrub_test::checks();
  if (m.rows != r || m.cols != c) {
    ++scrub_test::failures();
    std::printf("  %s: shape %lldx%lld expected %ldx%ld\n", label, static_cast<long long>(m.rows), static_cast<long long>(m.cols), r, c);
    return;
  }
  for (std::size_t i = 0; i < e.size(); ++i)
    if (!close_to(m.a[i], e[i], tol)) {
      ++scrub_test::failures();
      std::printf("  %s[%zu]: got %.17g expected %.17g (tol %g)\n", label, i, m.a[i], e[i], tol);
      return;
    }
}
[[maybe_unused]] Matrix mk(long r, long c, std::initializer_list<double> v) {
  Matrix m(r, c, 0.0);
  std::size_t i = 0;
  for (double d : v) m.a[i++] = d;
  return m;
}
[[maybe_unused]] bool all_nan(const std::vector<double>& v) {
  for (double d : v) if (!std::isnan(d)) return false;
  return true;
}
[[maybe_unused]] bool invalid_mat(const Matrix& m) { return m.empty() || all_nan(m.a); }
[[maybe_unused]] bool invalid_vec(const Vec& v) { return v.empty() || all_nan(v); }

// deterministic test data (same linear congruential generator as the numpy side of the generator)
[[maybe_unused]] Matrix rand_mat(unsigned long seed, long r, long c) {
  Matrix m(r, c, 0.0);
  std::uint64_t x = seed;
  for (double& v : m.a) {
    x = (x * 1103515245ULL + 12345ULL) & 0x7fffffffULL;
    v = static_cast<double>(x) / 2147483648.0 - 0.5;
  }
  return m;
}
[[maybe_unused]] Vec rvec(unsigned long seed, long n) { return rand_mat(seed, n, 1).a; }
[[maybe_unused]] Matrix sym_of(const Matrix& a) {
  Matrix s = a;
  for (long i = 0; i < a.rows; ++i)
    for (long j = 0; j < a.cols; ++j) s(i, j) = 0.5 * (a(i, j) + a(j, i));
  return s;
}
[[maybe_unused]] Matrix scaled_of(const Matrix& a, double k) {
  Matrix s = a;
  for (double& v : s.a) v *= k;
  return s;
}
[[maybe_unused]] Matrix mm(const Matrix& a, const Matrix& b) { return scrub::math::mat_mul(a, b); }
[[maybe_unused]] Matrix tr(const Matrix& a) { return scrub::math::mat_transpose(a); }
[[maybe_unused]] Matrix spd_of(const Matrix& a) {
  Matrix g = mm(tr(a), a);
  for (long i = 0; i < g.rows; ++i) g(i, i) += 1.0;
  return g;
}
// max |a - b|, infinity when the shapes differ
[[maybe_unused]] double maxdiff(const Matrix& a, const Matrix& b) {
  if (a.rows != b.rows || a.cols != b.cols) return Inf;
  double d = 0.0;
  for (std::size_t i = 0; i < a.a.size(); ++i) d = std::fmax(d, std::fabs(a.a[i] - b.a[i]));
  return d;
}
[[maybe_unused]] Matrix diag_rc(const Vec& s, long rows, long cols) {
  Matrix d(rows, cols, 0.0);
  for (std::size_t i = 0; i < s.size() && static_cast<long>(i) < rows && static_cast<long>(i) < cols; ++i) d(static_cast<long>(i), static_cast<long>(i)) = s[i];
  return d;
}
}  // namespace


TEST(mat_from_rows) {
  // case 0
  chk_mat("mat_from_rows#0", scrub::math::mat_from_rows(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 3), 2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09);
  // case 1
  chk_mat("mat_from_rows#1", scrub::math::mat_from_rows(Vec{1.5, -2.0, 0.0, 4.0}, 1), 4, 1, {1.5, -2.0, 0.0, 4.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_from_rows(Vec{1.0, 2.0, 3.0}, 2)).empty());
  // case 3
  CHECK((scrub::math::mat_from_rows(Vec{}, 2)).empty());
  // case 4
  CHECK((scrub::math::mat_from_rows(Vec{1.0, 2.0}, 0)).empty());
  // case 5
  chk_mat("mat_from_rows#5", scrub::math::mat_from_rows(Vec{1.0, NaN}, 2), 1, 2, {1.0, NaN}, 1e-09);
}
TEST(mat_from_cols) {
  // case 0
  chk_mat("mat_from_cols#0", scrub::math::mat_from_cols(Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 3), 3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_from_cols(Vec{1.0, 2.0, 3.0, 4.0, 5.0}, 2)).empty());
}
TEST(mat_to_list) {
  // case 0
  chk_vec("mat_to_list#0", scrub::math::mat_to_list(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09);
  // case 1
  chk_vec("mat_to_list#1", scrub::math::mat_to_list(Matrix{}), Vec{}, 1e-09);
}
TEST(mat_vectorize) {
  // case 0
  chk_vec("mat_vectorize#0", scrub::math::mat_vectorize(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{1.0, 4.0, 2.0, 5.0, 3.0, 6.0}, 1e-09);
}
TEST(mat_rows) {
  // case 0
  chk_i("mat_rows#0", scrub::math::mat_rows(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 2);
  // case 1
  chk_i("mat_rows#1", scrub::math::mat_rows(Matrix{}), 0);
}
TEST(mat_cols) {
  // case 0
  chk_i("mat_cols#0", scrub::math::mat_cols(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 3);
  // case 1
  chk_i("mat_cols#1", scrub::math::mat_cols(Matrix{}), 0);
}
TEST(mat_get) {
  // case 0
  chk("mat_get#0", scrub::math::mat_get(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 1, 2), 6.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mat_get(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 2, 0));
  // case 2
  CHECK_NAN(scrub::math::mat_get(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), -1, 0));
  // case 3
  CHECK_NAN(scrub::math::mat_get(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0, 3));
}
TEST(mat_set) {
  // case 0
  chk_mat("mat_set#0", scrub::math::mat_set(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0, 1, 9.0), 2, 3, {1.0, 9.0, 3.0, 4.0, 5.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_set(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 2, 1, 9.0)).empty());
}
TEST(mat_row) {
  // case 0
  chk_vec("mat_row#0", scrub::math::mat_row(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 1), Vec{4.0, 5.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_row(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 2)).empty());
}
TEST(mat_col) {
  // case 0
  chk_vec("mat_col#0", scrub::math::mat_col(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 2), Vec{3.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_col(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), -1)).empty());
}
TEST(mat_diagonal) {
  // case 0
  chk_vec("mat_diagonal#0", scrub::math::mat_diagonal(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 1), Vec{2.0, 6.0}, 1e-09);
  // case 1
  chk_vec("mat_diagonal#1", scrub::math::mat_diagonal(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0), Vec{1.0, 5.0}, 1e-09);
  // case 2
  chk_vec("mat_diagonal#2", scrub::math::mat_diagonal(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), -1), Vec{4.0}, 1e-09);
  // case 3
  CHECK((scrub::math::mat_diagonal(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 5)).empty());
}
TEST(mat_identity) {
  // case 0
  chk_mat("mat_identity#0", scrub::math::mat_identity(3), 3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-09);
  // case 1
  chk_mat("mat_identity#1", scrub::math::mat_identity(1), 1, 1, {1.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_identity(0)).empty());
  // case 3
  CHECK((scrub::math::mat_identity(100000)).empty());
}
TEST(mat_zeros) {
  // case 0
  chk_mat("mat_zeros#0", scrub::math::mat_zeros(2, 3), 2, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_zeros(100000, 100000)).empty());
  // case 2
  CHECK((scrub::math::mat_zeros(0, 3)).empty());
}
TEST(mat_ones) {
  // case 0
  chk_mat("mat_ones#0", scrub::math::mat_ones(2, 2), 2, 2, {1.0, 1.0, 1.0, 1.0}, 1e-09);
}
TEST(mat_full) {
  // case 0
  chk_mat("mat_full#0", scrub::math::mat_full(2, 3, 7.5), 2, 3, {7.5, 7.5, 7.5, 7.5, 7.5, 7.5}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_full(5000, 5001, 1.0)).empty());
}
TEST(mat_diag) {
  // case 0
  chk_mat("mat_diag#0", scrub::math::mat_diag(Vec{1.0, 2.0, 3.0}, 0), 3, 3, {1.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 3.0}, 1e-09);
  // case 1
  chk_mat("mat_diag#1", scrub::math::mat_diag(Vec{1.0, 2.0}, 1), 3, 3, {0.0, 1.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 2
  chk_mat("mat_diag#2", scrub::math::mat_diag(Vec{1.0, 2.0}, -1), 3, 3, {0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 2.0, 0.0}, 1e-09);
  // case 3
  CHECK((scrub::math::mat_diag(Vec{}, 0)).empty());
}
TEST(mat_transpose) {
  // case 0
  chk_mat("mat_transpose#0", scrub::math::mat_transpose(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_transpose(Matrix{})).empty());
}
TEST(mat_reshape) {
  // case 0
  chk_mat("mat_reshape#0", scrub::math::mat_reshape(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 3, 2), 3, 2, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09);
  // case 1
  chk_mat("mat_reshape#1", scrub::math::mat_reshape(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), -1, 2), 3, 2, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_reshape(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 4, 2)).empty());
}
TEST(mat_hstack) {
  // case 0
  chk_mat("mat_hstack#0", scrub::math::mat_hstack(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(2, 1, {7.0, 8.0})), 2, 4, {1.0, 2.0, 3.0, 7.0, 4.0, 5.0, 6.0, 8.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_hstack(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}))).empty());
}
TEST(mat_vstack) {
  // case 0
  chk_mat("mat_vstack#0", scrub::math::mat_vstack(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(1, 3, {7.0, 8.0, 9.0})), 3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_vstack(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}))).empty());
}
TEST(mat_submatrix) {
  // case 0
  chk_mat("mat_submatrix#0", scrub::math::mat_submatrix(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0, 2, 1, 3), 2, 2, {2.0, 3.0, 5.0, 6.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_submatrix(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 2, 2, 0, 1)).empty());
  // case 2
  CHECK((scrub::math::mat_submatrix(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0, 4, 0, 1)).empty());
}
TEST(mat_triu) {
  // case 0
  chk_mat("mat_triu#0", scrub::math::mat_triu(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0), 3, 3, {1.0, 2.0, 3.0, 0.0, 5.0, 6.0, 0.0, 0.0, 9.0}, 1e-09);
  // case 1
  chk_mat("mat_triu#1", scrub::math::mat_triu(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 1), 3, 3, {0.0, 2.0, 3.0, 0.0, 0.0, 6.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 2
  chk_mat("mat_triu#2", scrub::math::mat_triu(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), -1), 3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 0.0, 8.0, 9.0}, 1e-09);
}
TEST(mat_tril) {
  // case 0
  chk_mat("mat_tril#0", scrub::math::mat_tril(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0), 3, 3, {1.0, 0.0, 0.0, 4.0, 5.0, 0.0, 7.0, 8.0, 9.0}, 1e-09);
  // case 1
  chk_mat("mat_tril#1", scrub::math::mat_tril(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), -1), 3, 3, {0.0, 0.0, 0.0, 4.0, 0.0, 0.0, 7.0, 8.0, 0.0}, 1e-09);
  // case 2
  chk_mat("mat_tril#2", scrub::math::mat_tril(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 1), 3, 3, {1.0, 2.0, 0.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}, 1e-09);
}
TEST(mat_swap_rows) {
  // case 0
  chk_mat("mat_swap_rows#0", scrub::math::mat_swap_rows(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0, 2), 3, 3, {7.0, 8.0, 9.0, 4.0, 5.0, 6.0, 1.0, 2.0, 3.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_swap_rows(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0, 3)).empty());
}
TEST(mat_swap_cols) {
  // case 0
  chk_mat("mat_swap_cols#0", scrub::math::mat_swap_cols(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0, 1), 3, 3, {2.0, 1.0, 3.0, 5.0, 4.0, 6.0, 8.0, 7.0, 9.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_swap_cols(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), -1, 1)).empty());
}
TEST(mat_drop_row) {
  // case 0
  chk_mat("mat_drop_row#0", scrub::math::mat_drop_row(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 1), 2, 3, {1.0, 2.0, 3.0, 7.0, 8.0, 9.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_drop_row(mk(1, 2, {1.0, 2.0}), 0)).empty());
}
TEST(mat_drop_col) {
  // case 0
  chk_mat("mat_drop_col#0", scrub::math::mat_drop_col(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0), 3, 2, {2.0, 3.0, 5.0, 6.0, 8.0, 9.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_drop_col(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 3)).empty());
}
TEST(mat_flip_lr) {
  // case 0
  chk_mat("mat_flip_lr#0", scrub::math::mat_flip_lr(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 2, 3, {3.0, 2.0, 1.0, 6.0, 5.0, 4.0}, 1e-09);
}
TEST(mat_flip_ud) {
  // case 0
  chk_mat("mat_flip_ud#0", scrub::math::mat_flip_ud(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 2, 3, {4.0, 5.0, 6.0, 1.0, 2.0, 3.0}, 1e-09);
}
TEST(mat_vandermonde) {
  // case 0
  chk_mat("mat_vandermonde#0", scrub::math::mat_vandermonde(Vec{1.0, 2.0, 3.0}, 3, false), 3, 3, {1.0, 1.0, 1.0, 4.0, 2.0, 1.0, 9.0, 3.0, 1.0}, 1e-09);
  // case 1
  chk_mat("mat_vandermonde#1", scrub::math::mat_vandermonde(Vec{1.0, 2.0, 3.0}, 3, true), 3, 3, {1.0, 1.0, 1.0, 1.0, 2.0, 4.0, 1.0, 3.0, 9.0}, 1e-09);
  // case 2
  chk_mat("mat_vandermonde#2", scrub::math::mat_vandermonde(Vec{0.5, -2.0, 4.0, 7.0}, 2, false), 4, 2, {0.5, 1.0, -2.0, 1.0, 4.0, 1.0, 7.0, 1.0}, 1e-09);
  // case 3
  CHECK((scrub::math::mat_vandermonde(Vec{}, 3, false)).empty());
}
TEST(mat_hilbert) {
  // case 0
  chk_mat("mat_hilbert#0", scrub::math::mat_hilbert(3), 3, 3, {1.0, 0.5, 0.33333333333333331, 0.5, 0.33333333333333331, 0.25, 0.33333333333333331, 0.25, 0.20000000000000001}, 1e-09);
  // case 1
  chk_mat("mat_hilbert#1", scrub::math::mat_hilbert(6), 6, 6, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_hilbert(0)).empty());
}
TEST(mat_toeplitz) {
  // case 0
  chk_mat("mat_toeplitz#0", scrub::math::mat_toeplitz(Vec{1.0, 2.0, 3.0}, Vec{1.0, 5.0, 6.0, 7.0}), 3, 4, {1.0, 5.0, 6.0, 7.0, 2.0, 1.0, 5.0, 6.0, 3.0, 2.0, 1.0, 5.0}, 1e-09);
  // case 1
  chk_mat("mat_toeplitz#1", scrub::math::mat_toeplitz(Vec{4.0}, Vec{4.0}), 1, 1, {4.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_toeplitz(Vec{}, Vec{1.0})).empty());
}
TEST(mat_circulant) {
  // case 0
  chk_mat("mat_circulant#0", scrub::math::mat_circulant(Vec{1.0, 2.0, 3.0}), 3, 3, {1.0, 3.0, 2.0, 2.0, 1.0, 3.0, 3.0, 2.0, 1.0}, 1e-09);
  // case 1
  chk_mat("mat_circulant#1", scrub::math::mat_circulant(Vec{1.0, 0.0, 0.0, 2.0}), 4, 4, {1.0, 2.0, 0.0, 0.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0, 1.0, 2.0, 2.0, 0.0, 0.0, 1.0}, 1e-09);
}
TEST(mat_hankel) {
  // case 0
  chk_mat("mat_hankel#0", scrub::math::mat_hankel(Vec{1.0, 2.0, 3.0}, Vec{3.0, 4.0, 5.0}), 3, 3, {1.0, 2.0, 3.0, 2.0, 3.0, 4.0, 3.0, 4.0, 5.0}, 1e-09);
  // case 1
  chk_mat("mat_hankel#1", scrub::math::mat_hankel(Vec{1.0, 2.0, 3.0, 4.0}, Vec{4.0, 9.0}), 4, 2, {1.0, 2.0, 2.0, 3.0, 3.0, 4.0, 4.0, 9.0}, 1e-09);
}
TEST(mat_companion) {
  // case 0
  chk_mat("mat_companion#0", scrub::math::mat_companion(Vec{1.0, -6.0, 11.0, -6.0}), 3, 3, {6.0, -11.0, 6.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0}, 1e-09);
  // case 1
  chk_mat("mat_companion#1", scrub::math::mat_companion(Vec{2.0, 4.0, 6.0}), 2, 2, {-2.0, -3.0, 1.0, 0.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_companion(Vec{0.0, 1.0, 2.0})).empty());
  // case 3
  CHECK((scrub::math::mat_companion(Vec{5.0})).empty());
}
TEST(mat_pascal) {
  // case 0
  chk_mat("mat_pascal#0", scrub::math::mat_pascal(4), 4, 4, {1.0, 1.0, 1.0, 1.0, 1.0, 2.0, 3.0, 4.0, 1.0, 3.0, 6.0, 10.0, 1.0, 4.0, 10.0, 20.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_pascal(0)).empty());
}
TEST(mat_rotation) {
  // case 0
  chk_mat("mat_rotation#0", scrub::math::mat_rotation(0.5), 2, 2, {0.87758256189037276, -0.47942553860420301, 0.47942553860420301, 0.87758256189037276}, 1e-09);
  // case 1
  chk_mat("mat_rotation#1", scrub::math::mat_rotation(0.0), 2, 2, {1.0, -0.0, 0.0, 1.0}, 1e-09);
  // case 2
  chk_mat("mat_rotation#2", scrub::math::mat_rotation(NaN), 2, 2, {NaN, NaN, NaN, NaN}, 1e-09);
}
TEST(mat_tridiagonal) {
  // case 0
  chk_mat("mat_tridiagonal#0", scrub::math::mat_tridiagonal(Vec{1.0, 1.0}, Vec{2.0, 2.0, 2.0}, Vec{3.0, 3.0}), 3, 3, {2.0, 3.0, 0.0, 1.0, 2.0, 3.0, 0.0, 1.0, 2.0}, 1e-09);
  // case 1
  chk_mat("mat_tridiagonal#1", scrub::math::mat_tridiagonal(Vec{}, Vec{5.0}, Vec{}), 1, 1, {5.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_tridiagonal(Vec{1.0}, Vec{2.0, 2.0, 2.0}, Vec{3.0, 3.0})).empty());
}
TEST(mat_add) {
  // case 0
  chk_mat("mat_add#0", scrub::math::mat_add(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {6.0, 0.0, 2.0, 2.0, 6.0, 4.0, 2.0, 5.0, 3.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_add(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
}
TEST(mat_sub) {
  // case 0
  chk_mat("mat_sub#0", scrub::math::mat_sub(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {2.0, 2.0, 2.0, 0.0, 0.0, -4.0, 2.0, -5.0, 7.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_sub(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}))).empty());
}
TEST(mat_mul) {
  // case 0
  chk_mat("mat_mul#0", scrub::math::mat_mul(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0})), 2, 2, {14.0, 32.0, 32.0, 77.0}, 1e-09);
  // case 1
  chk_mat("mat_mul#1", scrub::math::mat_mul(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}), mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 3, 3, {17.0, 22.0, 27.0, 22.0, 29.0, 36.0, 27.0, 36.0, 45.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_mul(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 3
  chk_mat("mat_mul#3", scrub::math::mat_mul(mk(2, 2, {NaN, 1.0, 1.0, 1.0}), mk(2, 2, {1.0, 0.0, 0.0, 1.0})), 2, 2, {NaN, NaN, 1.0, 1.0}, 1e-09);
  // case 4
  chk_mat("mat_mul#4", scrub::math::mat_mul(mk(1, 1, {2.0}), mk(1, 1, {3.0})), 1, 1, {6.0}, 1e-09);
  // case 5
  chk_mat("mat_mul#5", scrub::math::mat_mul(rand_mat(1, 11, 7), rand_mat(2, 7, 5)), 11, 5, {-0.32249417345119763, -0.35519375707862166, 0.099319729434344292, 0.20115490039160988, -0.055403417840717076, 0.11426806617049728, -0.27631738831261832, 0.15698583951266087, 0.1574992097889934, 0.21318203097934466, -0.18522126226764044, 0.29137320107155718, -0.15005869547322254, 0.057892063910040328, -0.0053727717265957438, -0.04981962894437035, -0.3365017950706522, 0.12496518925889792, 0.2760715000609904, 0.17742830856901806, 0.0035315097781090316, 0.32229646907438558, 0.022078770157149624, 0.048974439995607695, -0.080213616834111282, -0.22157537951724185, -0.27885855097440065, 0.0077370645549449833, 0.24396912172030596, 0.22497965935222344, -0.55020016974908603, -0.15769917657442292, -0.088404995061251115, -0.10384782971444684, -0.21842441552664016, -0.16484738542438401, -0.07972827740452057, 0.30254558442720231, 0.2698156910345621, 0.53039724297922308, 0.46323729330120872, 0.096271093472369867, 0.11273761319429783, 0.28672597285031842, 0.26449579543376039, 0.22443972956904346, -0.086227996922886546, 0.10422551649386233, -0.065992786540588697, -0.062364105588660984, 0.0091906753926411823, 0.15556178201006035, 0.042756333177782047, -0.16287505307615699, 0.08473852207284828}, 1e-09);
}
TEST(mat_hadamard) {
  // case 0
  chk_mat("mat_hadamard#0", scrub::math::mat_hadamard(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {8.0, -1.0, 0.0, 1.0, 9.0, 0.0, 0.0, 0.0, -10.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_hadamard(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
}
TEST(mat_hdiv) {
  // case 0
  chk_mat("mat_hdiv#0", scrub::math::mat_hdiv(mk(2, 2, {1.0, 2.0, 3.0, 4.0}), mk(2, 2, {2.0, 4.0, 8.0, 0.5})), 2, 2, {0.5, 0.5, 0.375, 8.0}, 1e-09);
  // case 1
  chk_mat("mat_hdiv#1", scrub::math::mat_hdiv(mk(1, 2, {1.0, 0.0}), mk(1, 2, {0.0, 0.0})), 1, 2, {Inf, NaN}, 1e-09);
}
TEST(mat_scale) {
  // case 0
  chk_mat("mat_scale#0", scrub::math::mat_scale(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), -2.5), 3, 3, {-10.0, -2.5, -5.0, -2.5, -7.5, -0.0, -5.0, -0.0, -12.5}, 1e-09);
  // case 1
  chk_mat("mat_scale#1", scrub::math::mat_scale(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 0.0), 3, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09);
}
TEST(mat_add_scalar) {
  // case 0
  chk_mat("mat_add_scalar#0", scrub::math::mat_add_scalar(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0.5), 2, 3, {1.5, 2.5, 3.5, 4.5, 5.5, 6.5}, 1e-09);
}
TEST(mat_abs) {
  // case 0
  chk_mat("mat_abs#0", scrub::math::mat_abs(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {2.0, 1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, 2.0}, 1e-09);
}
TEST(mat_lincomb) {
  // case 0
  chk_mat("mat_lincomb#0", scrub::math::mat_lincomb(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 2.0, mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), -0.5), 3, 3, {7.0, 2.5, 4.0, 1.5, 4.5, -2.0, 4.0, -2.5, 11.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_lincomb(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 1.0, mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 1.0)).empty());
}
TEST(mat_commutator) {
  // case 0
  chk_mat("mat_commutator#0", scrub::math::mat_commutator(mk(2, 2, {0.0, 1.0, 0.0, 0.0}), mk(2, 2, {0.0, 0.0, 1.0, 0.0})), 2, 2, {1.0, 0.0, 0.0, -1.0}, 1e-09);
  // case 1
  chk_mat("mat_commutator#1", scrub::math::mat_commutator(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {2.0, 10.0, -4.0, -10.0, -2.0, -10.0, 3.0, 8.0, 0.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_commutator(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}))).empty());
}
TEST(mat_kron) {
  // case 0
  chk_mat("mat_kron#0", scrub::math::mat_kron(mk(2, 2, {1.0, 2.0, 3.0, 4.0}), mk(2, 2, {0.0, 5.0, 6.0, 7.0})), 4, 4, {0.0, 5.0, 0.0, 10.0, 6.0, 7.0, 12.0, 14.0, 0.0, 15.0, 0.0, 20.0, 18.0, 21.0, 24.0, 28.0}, 1e-09);
  // case 1
  chk_mat("mat_kron#1", scrub::math::mat_kron(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(2, 1, {1.0, -1.0})), 4, 3, {1.0, 2.0, 3.0, -1.0, -2.0, -3.0, 4.0, 5.0, 6.0, -4.0, -5.0, -6.0}, 1e-09);
  // case 2
  CHECK((scrub::math::mat_kron(Matrix{}, mk(2, 2, {1.0, 0.0, 0.0, 1.0}))).empty());
}
TEST(mat_power) {
  // case 0
  chk_mat("mat_power#0", scrub::math::mat_power(mk(2, 2, {4.0, 7.0, 2.0, 6.0}), 3), 2, 2, {260.0, 630.0, 180.0, 440.0}, 1e-09);
  // case 1
  chk_mat("mat_power#1", scrub::math::mat_power(mk(2, 2, {4.0, 7.0, 2.0, 6.0}), -2), 2, 2, {0.5, -0.70000000000000007, -0.20000000000000001, 0.30000000000000004}, 1e-09);
  // case 2
  chk_mat("mat_power#2", scrub::math::mat_power(mk(2, 2, {4.0, 7.0, 2.0, 6.0}), 0), 2, 2, {1.0, 0.0, 0.0, 1.0}, 1e-09);
  // case 3
  chk_mat("mat_power#3", scrub::math::mat_power(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), 5), 3, 3, {-247.0, -1129.0, -444.0, 1129.0, 3102.0, 2740.0, 555.0, 3425.0, -212.0}, 1e-09);
  // case 4
  CHECK(invalid_mat(scrub::math::mat_power(mk(2, 2, {1.0, 2.0, 2.0, 4.0}), -1)));
  // case 5
  CHECK((scrub::math::mat_power(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 2)).empty());
  // case 6
  chk_mat("mat_power#6", scrub::math::mat_power(mk(2, 2, {0.90000000000000002, 0.10000000000000001, 0.5, 0.5}), 50), 2, 2, {0.83333333333333415, 0.16666666666666685, 0.83333333333333404, 0.16666666666666682}, 1e-09);
}
TEST(mat_dot) {
  // case 0
  chk("mat_dot#0", scrub::math::mat_dot(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}), 32.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mat_dot(Vec{1.0, 2.0}, Vec{1.0, 2.0, 3.0}));
  // case 2
  CHECK_NAN(scrub::math::mat_dot(Vec{}, Vec{}));
}
TEST(mat_outer) {
  // case 0
  chk_mat("mat_outer#0", scrub::math::mat_outer(Vec{1.0, 2.0}, Vec{3.0, 4.0, 5.0}), 2, 3, {3.0, 4.0, 5.0, 6.0, 8.0, 10.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_outer(Vec{}, Vec{1.0})).empty());
}
TEST(mat_apply_vec) {
  // case 0
  chk_vec("mat_apply_vec#0", scrub::math::mat_apply_vec(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), Vec{1.0, 0.0, -1.0}), Vec{-2.0, -2.0}, 1e-09);
  // case 1
  CHECK((scrub::math::mat_apply_vec(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), Vec{1.0, 0.0})).empty());
}
TEST(vec_apply_mat) {
  // case 0
  chk_vec("vec_apply_mat#0", scrub::math::vec_apply_mat(Vec{1.0, 2.0}, mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{9.0, 12.0, 15.0}, 1e-09);
  // case 1
  CHECK((scrub::math::vec_apply_mat(Vec{1.0, 2.0, 3.0}, mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
}
TEST(mat_bilinear_form) {
  // case 0
  chk("mat_bilinear_form#0", scrub::math::mat_bilinear_form(Vec{1.0, 2.0}, mk(2, 2, {4.0, 7.0, 2.0, 6.0}), Vec{3.0, 4.0}), 100.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mat_bilinear_form(Vec{1.0, 2.0, 3.0}, mk(2, 2, {4.0, 7.0, 2.0, 6.0}), Vec{3.0, 4.0}));
}
TEST(mat_quadratic_form) {
  // case 0
  chk("mat_quadratic_form#0", scrub::math::mat_quadratic_form(Vec{1.0, 2.0, 3.0}, mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 77.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mat_quadratic_form(Vec{1.0, 2.0}, mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})));
}
TEST(cross3) {
  // case 0
  chk_vec("cross3#0", scrub::math::cross3(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}), Vec{-3.0, 6.0, -3.0}, 1e-09);
  // case 1
  chk_vec("cross3#1", scrub::math::cross3(Vec{1.0, 0.0, 0.0}, Vec{0.0, 1.0, 0.0}), Vec{0.0, 0.0, 1.0}, 1e-09);
  // case 2
  CHECK((scrub::math::cross3(Vec{1.0, 2.0}, Vec{3.0, 4.0})).empty());
}
TEST(triple_product) {
  // case 0
  chk("triple_product#0", scrub::math::triple_product(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}, Vec{7.0, 8.0, 10.0}), -3.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::triple_product(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}, Vec{7.0, 8.0}));
}
TEST(vec_norm) {
  // case 0
  chk("vec_norm#0", scrub::math::vec_norm(Vec{3.0, 4.0}, 2.0), 5.0, 1e-09);
  // case 1
  chk("vec_norm#1", scrub::math::vec_norm(Vec{1.0, -2.0, 3.0}, 1.0), 6.0, 1e-09);
  // case 2
  chk("vec_norm#2", scrub::math::vec_norm(Vec{1.0, -2.0, 3.0}, Inf), 3.0, 1e-09);
  // case 3
  chk("vec_norm#3", scrub::math::vec_norm(Vec{1.0, -2.0, 3.0}, -Inf), 1.0, 1e-09);
  // case 4
  chk("vec_norm#4", scrub::math::vec_norm(Vec{1.0, 0.0, -2.0, 0.0}, 0.0), 2.0, 1e-09);
  // case 5
  chk("vec_norm#5", scrub::math::vec_norm(Vec{1.0, -2.0, 3.0}, 3.0), 3.3019272488946263, 1e-09);
  // case 6
  chk("vec_norm#6", scrub::math::vec_norm(Vec{9.9999999999999997e+199, 9.9999999999999997e+199}, 2.0), 1.414213562373095e+200, 1e-09);
  // case 7
  chk("vec_norm#7", scrub::math::vec_norm(Vec{9.9999999999999998e-201, 9.9999999999999998e-201}, 2.0), 0.0, 1e-09);
  // case 8
  CHECK_NAN(scrub::math::vec_norm(Vec{}, 2.0));
  // case 9
  CHECK_NAN(scrub::math::vec_norm(Vec{1.0, NaN}, 2.0));
  // case 10
  CHECK_NAN(scrub::math::vec_norm(Vec{1.0, 2.0}, NaN));
}
TEST(vec_normalize) {
  // case 0
  chk_vec("vec_normalize#0", scrub::math::vec_normalize(Vec{3.0, 4.0}, 2.0), Vec{0.59999999999999998, 0.80000000000000004}, 1e-09);
  // case 1
  chk_vec("vec_normalize#1", scrub::math::vec_normalize(Vec{1.0, -1.0, 2.0}, 1.0), Vec{0.25, -0.25, 0.5}, 1e-09);
  // case 2
  CHECK(invalid_vec(scrub::math::vec_normalize(Vec{0.0, 0.0}, 2.0)));
}
TEST(vec_angle) {
  // case 0
  chk("vec_angle#0", scrub::math::vec_angle(Vec{1.0, 0.0}, Vec{0.0, 1.0}), 1.5707963267948966, 1e-09);
  // case 1
  chk("vec_angle#1", scrub::math::vec_angle(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}), 0.22572612855273419, 1e-09);
  // case 2
  chk("vec_angle#2", scrub::math::vec_angle(Vec{1.0, 2.0, 3.0}, Vec{-1.0, -2.0, -3.0}), 3.1415926535897931, 1e-09);
  // case 3
  CHECK_NAN(scrub::math::vec_angle(Vec{0.0, 0.0}, Vec{1.0, 1.0}));
  // case 4
  CHECK_NAN(scrub::math::vec_angle(Vec{1.0, 2.0}, Vec{1.0}));
}
TEST(vec_cosine_similarity) {
  // case 0
  chk("vec_cosine_similarity#0", scrub::math::vec_cosine_similarity(Vec{1.0, 2.0, 3.0}, Vec{4.0, 5.0, 6.0}), 0.97463184619707621, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::vec_cosine_similarity(Vec{1.0, 0.0}, Vec{0.0, 0.0}));
}
TEST(vec_project) {
  // case 0
  chk_vec("vec_project#0", scrub::math::vec_project(Vec{3.0, 4.0}, Vec{1.0, 0.0}), Vec{3.0, 0.0}, 1e-09);
  // case 1
  chk_vec("vec_project#1", scrub::math::vec_project(Vec{1.0, 2.0, 3.0}, Vec{1.0, 1.0, 1.0}), Vec{2.0, 2.0, 2.0}, 1e-09);
  // case 2
  CHECK(invalid_vec(scrub::math::vec_project(Vec{1.0, 2.0}, Vec{0.0, 0.0})));
}
TEST(vec_distance) {
  // case 0
  chk("vec_distance#0", scrub::math::vec_distance(Vec{1.0, 2.0, 3.0}, Vec{4.0, 6.0, 3.0}, 2.0), 5.0, 1e-09);
  // case 1
  chk("vec_distance#1", scrub::math::vec_distance(Vec{1.0, 2.0, 3.0}, Vec{4.0, 6.0, 3.0}, 1.0), 7.0, 1e-09);
  // case 2
  chk("vec_distance#2", scrub::math::vec_distance(Vec{1.0, 2.0, 3.0}, Vec{4.0, 6.0, 3.0}, Inf), 4.0, 1e-09);
  // case 3
  CHECK_NAN(scrub::math::vec_distance(Vec{1.0, 2.0}, Vec{1.0}, 2.0));
}
TEST(mat_trace) {
  // case 0
  chk("mat_trace#0", scrub::math::mat_trace(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 12.0, 1e-09);
  // case 1
  chk("mat_trace#1", scrub::math::mat_trace(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 6.0, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::mat_trace(Matrix{}));
}
TEST(mat_det) {
  // case 0
  chk("mat_det#0", scrub::math::mat_det(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), -54.000000000000007, 1e-09);
  // case 1
  chk("mat_det#1", scrub::math::mat_det(mk(2, 2, {4.0, 7.0, 2.0, 6.0})), 10.000000000000002, 1e-09);
  // case 2
  chk("mat_det#2", scrub::math::mat_det(mk(2, 2, {1.0, 2.0, 2.0, 4.0})), 0.0, 1e-09);
  // case 3
  chk("mat_det#3", scrub::math::mat_det(mk(1, 1, {5.0})), 4.9999999999999991, 1e-09);
  // case 4
  chk("mat_det#4", scrub::math::mat_det(mk(4, 4, {2.0, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 0.0, 2.0})), 15.999999999999998, 1e-09);
  // case 5
  CHECK_NAN(scrub::math::mat_det(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})));
  // case 6
  CHECK_NAN(scrub::math::mat_det(mk(2, 2, {NaN, 1.0, 1.0, 1.0})));
  // case 7
  CHECK_NAN(scrub::math::mat_det(Matrix{}));
  // case 8
  chk("mat_det#8", scrub::math::mat_det(rand_mat(11, 8, 8)), -0.00072895217049219897, 1e-09);
}
TEST(mat_slogdet) {
  // case 0
  { auto t_ = scrub::math::mat_slogdet(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}));
    chk("mat_slogdet#0.0", std::get<0>(t_), -1.0, 1e-09);
    chk("mat_slogdet#0.1", std::get<1>(t_), 3.9889840465642745, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::mat_slogdet(mk(3, 3, {9.9999999999999998e-201, 0.0, 0.0, 0.0, 9.9999999999999998e-201, 0.0, 0.0, 0.0, 9.9999999999999998e-201}));
    chk("mat_slogdet#1.0", std::get<0>(t_), 1.0, 1e-09);
    chk("mat_slogdet#1.1", std::get<1>(t_), -1381.5510557964276, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::mat_slogdet(mk(2, 2, {1.0, 2.0, 2.0, 4.0}));
    chk("mat_slogdet#2.0", std::get<0>(t_), 0.0, 1e-09);
    chk("mat_slogdet#2.1", std::get<1>(t_), -Inf, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::mat_slogdet(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    CHECK_NAN(std::get<0>(t_));
    CHECK_NAN(std::get<1>(t_));
  }
}
TEST(mat_sum) {
  // case 0
  chk("mat_sum#0", scrub::math::mat_sum(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 12.0, 1e-09);
  // case 1
  chk("mat_sum#1", scrub::math::mat_sum(mk(2, 2, {1.0, NaN, 2.0, 4.0})), 7.0, 1e-09);
  // case 2
  chk("mat_sum#2", scrub::math::mat_sum(mk(1, 1, {NaN})), 0.0, 1e-09);
}
TEST(mat_min) {
  // case 0
  chk("mat_min#0", scrub::math::mat_min(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), -2.0, 1e-09);
  // case 1
  chk("mat_min#1", scrub::math::mat_min(mk(2, 2, {NaN, 3.0, -1.5, 4.0})), -1.5, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::mat_min(mk(1, 1, {NaN})));
}
TEST(mat_max) {
  // case 0
  chk("mat_max#0", scrub::math::mat_max(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 5.0, 1e-09);
  // case 1
  chk("mat_max#1", scrub::math::mat_max(mk(2, 2, {NaN, 3.0, -1.5, 4.0})), 4.0, 1e-09);
}
TEST(mat_mean) {
  // case 0
  chk("mat_mean#0", scrub::math::mat_mean(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 1.3333333333333333, 1e-09);
  // case 1
  chk("mat_mean#1", scrub::math::mat_mean(mk(2, 2, {NaN, 3.0, -1.5, 4.0})), 1.8333333333333333, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::mat_mean(mk(1, 1, {NaN})));
}
TEST(mat_row_sums) {
  // case 0
  chk_vec("mat_row_sums#0", scrub::math::mat_row_sums(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{6.0, 15.0}, 1e-09);
  // case 1
  chk_vec("mat_row_sums#1", scrub::math::mat_row_sums(mk(2, 2, {1.0, NaN, 2.0, 4.0})), Vec{1.0, 6.0}, 1e-09);
}
TEST(mat_col_sums) {
  // case 0
  chk_vec("mat_col_sums#0", scrub::math::mat_col_sums(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{5.0, 7.0, 9.0}, 1e-09);
  // case 1
  chk_vec("mat_col_sums#1", scrub::math::mat_col_sums(mk(2, 2, {1.0, NaN, 2.0, 4.0})), Vec{3.0, 4.0}, 1e-09);
}
TEST(mat_row_means) {
  // case 0
  chk_vec("mat_row_means#0", scrub::math::mat_row_means(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{2.0, 5.0}, 1e-09);
  // case 1
  chk_vec("mat_row_means#1", scrub::math::mat_row_means(mk(2, 2, {1.0, NaN, NaN, NaN})), Vec{1.0, NaN}, 1e-09);
}
TEST(mat_col_means) {
  // case 0
  chk_vec("mat_col_means#0", scrub::math::mat_col_means(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), Vec{2.5, 3.5, 4.5}, 1e-09);
  // case 1
  chk_vec("mat_col_means#1", scrub::math::mat_col_means(mk(2, 2, {1.0, NaN, 3.0, NaN})), Vec{2.0, NaN}, 1e-09);
}
TEST(mat_norm_fro) {
  // case 0
  chk("mat_norm_fro#0", scrub::math::mat_norm_fro(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 7.745966692414834, 1e-09);
  // case 1
  chk("mat_norm_fro#1", scrub::math::mat_norm_fro(mk(2, 2, {9.9999999999999997e+199, 9.9999999999999997e+199, 9.9999999999999997e+199, 9.9999999999999997e+199})), 1.9999999999999999e+200, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::mat_norm_fro(Matrix{}));
}
TEST(mat_norm_1) {
  // case 0
  chk("mat_norm_1#0", scrub::math::mat_norm_1(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 9.0, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mat_norm_1(mk(1, 2, {1.0, NaN})));
}
TEST(mat_norm_inf) {
  // case 0
  chk("mat_norm_inf#0", scrub::math::mat_norm_inf(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 8.0, 1e-09);
}
TEST(mat_norm_max) {
  // case 0
  chk("mat_norm_max#0", scrub::math::mat_norm_max(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 5.0, 1e-09);
}
TEST(mat_is_square) {
  // case 0
  CHECK((scrub::math::mat_is_square(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}))) == true);
  // case 1
  CHECK((scrub::math::mat_is_square(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))) == false);
  // case 2
  CHECK((scrub::math::mat_is_square(Matrix{})) == false);
}
TEST(mat_has_nan) {
  // case 0
  CHECK((scrub::math::mat_has_nan(mk(1, 2, {1.0, NaN}))) == true);
  // case 1
  CHECK((scrub::math::mat_has_nan(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}))) == false);
}
TEST(mat_is_symmetric) {
  // case 0
  CHECK((scrub::math::mat_is_symmetric(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 9.9999999999999998e-13)) == true);
  // case 1
  CHECK((scrub::math::mat_is_symmetric(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), 9.9999999999999998e-13)) == false);
  // case 2
  CHECK((scrub::math::mat_is_symmetric(mk(2, 2, {1.0, 2.0, 2.0000000999999998, 1.0}), 9.9999999999999995e-07)) == true);
  // case 3
  CHECK((scrub::math::mat_is_symmetric(mk(2, 2, {1.0, 2.0, 2.0000000999999998, 1.0}), 0.0)) == false);
  // case 4
  CHECK((scrub::math::mat_is_symmetric(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 9.9999999999999998e-13)) == false);
}
TEST(mat_is_diagonal) {
  // case 0
  CHECK((scrub::math::mat_is_diagonal(mk(3, 3, {1.0, 0.0, 0.0, 0.0, 2.0, 0.0, 0.0, 0.0, 3.0}), 0.0)) == true);
  // case 1
  CHECK((scrub::math::mat_is_diagonal(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 0.0)) == false);
  // case 2
  CHECK((scrub::math::mat_is_diagonal(mk(2, 2, {1.0, 1.0000000000000001e-09, 0.0, 2.0}), 9.9999999999999995e-07)) == true);
}
TEST(mat_is_triangular) {
  // case 0
  CHECK((scrub::math::mat_is_triangular(mk(3, 3, {1.0, 2.0, 3.0, 0.0, 5.0, 6.0, 0.0, 0.0, 9.0}), true, 0.0)) == true);
  // case 1
  CHECK((scrub::math::mat_is_triangular(mk(3, 3, {1.0, 2.0, 3.0, 0.0, 5.0, 6.0, 0.0, 0.0, 9.0}), false, 0.0)) == false);
  // case 2
  CHECK((scrub::math::mat_is_triangular(mk(3, 3, {1.0, 0.0, 0.0, 4.0, 5.0, 0.0, 7.0, 8.0, 9.0}), false, 0.0)) == true);
  // case 3
  CHECK((scrub::math::mat_is_triangular(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), true, 0.0)) == false);
}
TEST(mat_is_orthogonal) {
  // case 0
  CHECK((scrub::math::mat_is_orthogonal(mk(2, 2, {0.59999999999999998, -0.80000000000000004, 0.80000000000000004, 0.59999999999999998}), 9.9999999999999998e-13)) == true);
  // case 1
  CHECK((scrub::math::mat_is_orthogonal(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 9.9999999999999998e-13)) == false);
  // case 2
  CHECK((scrub::math::mat_is_orthogonal(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 9.9999999999999998e-13)) == false);
}
TEST(mat_inverse) {
  // case 0
  chk_mat("mat_inverse#0", scrub::math::mat_inverse(mk(2, 2, {4.0, 7.0, 2.0, 6.0})), 2, 2, {0.59999999999999998, -0.70000000000000007, -0.20000000000000001, 0.40000000000000002}, 1e-09);
  // case 1
  chk_mat("mat_inverse#1", scrub::math::mat_inverse(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3, 3, {0.48148148148148151, 0.037037037037037035, 0.07407407407407407, -0.037037037037037035, 0.07407407407407407, 0.14814814814814814, -0.092592592592592587, 0.18518518518518517, -0.12962962962962962}, 1e-09);
  // case 2
  chk_mat("mat_inverse#2", scrub::math::mat_inverse(mk(1, 1, {4.0})), 1, 1, {0.25}, 1e-09);
  // case 3
  chk_mat("mat_inverse#3", scrub::math::mat_inverse(mk(6, 6, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912})), 6, 6, {36.0, -630.0, 3360.0, -7560.0, 7560.0, -2772.0, -630.0, 14700.0, -88200.0, 211680.0, -220500.0, 83160.0, 3360.0, -88200.0, 564480.0, -1411200.0, 1512000.0, -582120.0, -7560.0, 211680.0, -1411200.0, 3628800.0, -3969000.0, 1552320.0, 7560.0, -220500.0, 1512000.0, -3969000.0, 4410000.0, -1746360.0, -2772.0, 83160.0, -582120.0, 1552320.0, -1746360.0, 698544.0}, 1e-06);
  // case 4
  CHECK(invalid_mat(scrub::math::mat_inverse(mk(2, 2, {1.0, 2.0, 2.0, 4.0}))));
  // case 5
  CHECK((scrub::math::mat_inverse(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 6
  CHECK(invalid_mat(scrub::math::mat_inverse(mk(2, 2, {NaN, 1.0, 1.0, 1.0}))));
  // case 7
  CHECK((scrub::math::mat_inverse(Matrix{})).empty());
  // case 8
  chk_mat("mat_inverse#8", scrub::math::mat_inverse(rand_mat(5, 6, 6)), 6, 6, {-2.4236724465765924, -0.53313243094397933, -0.55253634202802493, 1.7213086937610524, 0.86821633936454856, 2.1650171715364519, 0.24898316888120101, -0.17561862016762089, 0.62902413979867633, 0.94405678693702932, -1.3460894778105039, -1.6541033484117289, 1.9005569373789117, 1.7169073262734178, 0.45290995054692945, -0.83280804831534372, 0.67381335413914234, -1.3175461948437557, 4.3607882643975753, 1.0856897205640466, 1.9875048910570925, -0.86002420433160509, -0.37621757153865176, -2.2855836362653648, -2.0128531874326718, 0.42872769578755016, -0.37350932869663189, 0.020207102983284101, 0.0034223120488823403, 1.8905840268881196, -3.007825492681822, -0.46408157872422451, -2.5313637488270735, 1.2754781283802676, -0.30336817035312591, 2.2427898797645738}, 1e-08);
}
TEST(mat_solve) {
  // case 0
  chk_mat("mat_solve#0", scrub::math::mat_solve(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), mk(3, 2, {1.0, 0.0, 2.0, 1.0, 3.0, -1.0})), 3, 2, {0.77777777777777779, -0.037037037037037035, 0.55555555555555558, -0.07407407407407407, -0.11111111111111112, 0.31481481481481483}, 1e-09);
  // case 1
  chk_mat("mat_solve#1", scrub::math::mat_solve(mk(2, 2, {3.0, 2.0, 1.0, 2.0}), mk(2, 1, {5.0, 5.0})), 2, 1, {0.0, 2.5}, 1e-09);
  // case 2
  CHECK(invalid_mat(scrub::math::mat_solve(mk(2, 2, {1.0, 2.0, 2.0, 4.0}), mk(2, 1, {1.0, 1.0}))));
  // case 3
  CHECK((scrub::math::mat_solve(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), mk(2, 1, {1.0, 2.0}))).empty());
  // case 4
  CHECK((scrub::math::mat_solve(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(2, 1, {1.0, 2.0}))).empty());
  // case 5
  chk_mat("mat_solve#5", scrub::math::mat_solve(mk(2, 2, {1.0, 1.0, 1.0, 1.0000000001}), mk(2, 1, {2.0, 2.0000000001})), 2, 1, {1.0, 1.0}, 0.0001);
  // case 6
  chk_mat("mat_solve#6", scrub::math::mat_solve(rand_mat(5, 9, 9), rand_mat(6, 9, 2)), 9, 2, {-3.0349071391836979, 4.4794488105831016, 1.9263880298014211, -4.0693220819424063, -2.08784267144092, 3.5080116525754792, 2.3865271941951671, -4.3578620927240053, 1.4964180836056586, -2.4920885088822557, -1.6254940241822717, 3.5891073454913283, 0.13379543691334408, 0.44952932449036703, -3.0514939277365594, 5.0907402729029911, 0.39053016533296209, -2.0517854191925315}, 1e-08);
}
TEST(solve_vec) {
  // case 0
  chk_vec("solve_vec#0", scrub::math::solve_vec(mk(2, 2, {2.0, 1.0, 1.0, 3.0}), Vec{3.0, 5.0}), Vec{0.80000000000000004, 1.3999999999999999}, 1e-09);
  // case 1
  chk_vec("solve_vec#1", scrub::math::solve_vec(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), Vec{1.0, 2.0, 3.0}), Vec{0.77777777777777779, 0.55555555555555558, -0.11111111111111115}, 1e-09);
  // case 2
  CHECK(invalid_vec(scrub::math::solve_vec(mk(2, 2, {1.0, 2.0, 2.0, 4.0}), Vec{1.0, 1.0})));
  // case 3
  CHECK((scrub::math::solve_vec(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), Vec{1.0, 2.0})).empty());
  // case 4
  chk_vec("solve_vec#4", scrub::math::solve_vec(rand_mat(15, 12, 12), rvec(16, 12)), Vec{-1.4744545204632131, -2.5242100299891357, -4.7149325771733208, 0.28178959890454086, 0.66123017659276706, 0.039202017876283114, -3.818430455603913, 0.088611472019959281, -1.073249518226941, -0.7566379874701743, 1.938331768785815, -1.1942491357816247}, 1e-08);
}
TEST(mat_solve_triangular) {
  // case 0
  chk_mat("mat_solve_triangular#0", scrub::math::mat_solve_triangular(mk(3, 3, {2.0, 0.0, 0.0, 1.0, 3.0, 0.0, 4.0, 5.0, 6.0}), mk(3, 1, {2.0, 7.0, 32.0}), true), 3, 1, {1.0, 2.0, 3.0}, 1e-09);
  // case 1
  chk_mat("mat_solve_triangular#1", scrub::math::mat_solve_triangular(mk(3, 3, {2.0, 1.0, 4.0, 0.0, 3.0, 5.0, 0.0, 0.0, 6.0}), mk(3, 2, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), false), 3, 2, {-0.97222222222222221, -0.83333333333333337, -0.38888888888888867, -0.33333333333333331, 0.83333333333333326, 1.0}, 1e-09);
  // case 2
  CHECK(invalid_mat(scrub::math::mat_solve_triangular(mk(2, 2, {0.0, 1.0, 0.0, 1.0}), mk(2, 1, {1.0, 1.0}), false)));
}
TEST(tridiagonal_solve) {
  // case 0
  chk_vec("tridiagonal_solve#0", scrub::math::tridiagonal_solve(Vec{1.0, 1.0}, Vec{4.0, 4.0, 4.0}, Vec{1.0, 1.0}, Vec{1.0, 2.0, 3.0}), Vec{0.17857142857142855, 0.28571428571428575, 0.67857142857142849}, 1e-09);
  // case 1
  chk_vec("tridiagonal_solve#1", scrub::math::tridiagonal_solve(Vec{}, Vec{2.0}, Vec{}, Vec{4.0}), Vec{2.0}, 1e-09);
  // case 2
  chk_vec("tridiagonal_solve#2", scrub::math::tridiagonal_solve(Vec{1.0, 2.0, 3.0}, Vec{5.0, 6.0, 7.0, 8.0}, Vec{-1.0, -2.0, -3.0}, Vec{1.0, 0.0, 2.0, 3.0}), Vec{0.21701149425287358, 0.085057471264367815, 0.36367816091954019, 0.23862068965517241}, 1e-09);
  // case 3
  CHECK(invalid_vec(scrub::math::tridiagonal_solve(Vec{1.0}, Vec{0.0, 1.0}, Vec{1.0}, Vec{1.0, 1.0})));
  // case 4
  CHECK((scrub::math::tridiagonal_solve(Vec{1.0}, Vec{2.0, 2.0, 2.0}, Vec{1.0}, Vec{1.0, 1.0, 1.0})).empty());
}
TEST(mat_rref) {
  // case 0
  chk_mat("mat_rref#0", scrub::math::mat_rref(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 9.9999999999999998e-13), 3, 3, {1.0, 0.0, -1.0, 0.0, 1.0, 2.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 1
  chk_mat("mat_rref#1", scrub::math::mat_rref(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 10.0}), 9.9999999999999998e-13), 3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0}, 1e-09);
  // case 2
  chk_mat("mat_rref#2", scrub::math::mat_rref(mk(2, 4, {2.0, 4.0, 2.0, 6.0, 1.0, 2.0, 3.0, 5.0}), 9.9999999999999998e-13), 2, 4, {1.0, 2.0, 0.0, 2.0, 0.0, 0.0, 1.0, 1.0}, 1e-09);
  // case 3
  chk_mat("mat_rref#3", scrub::math::mat_rref(mk(2, 2, {0.0, 0.0, 0.0, 0.0}), 9.9999999999999998e-13), 2, 2, {0.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 4
  CHECK(invalid_mat(scrub::math::mat_rref(mk(1, 2, {NaN, 1.0}), 9.9999999999999998e-13)));
}
TEST(conjugate_gradient) {
  // case 0
  chk_vec("conjugate_gradient#0", scrub::math::conjugate_gradient(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), Vec{1.0, 2.0, 3.0}, 9.9999999999999998e-13, 0), Vec{-0.30232558139534887, 0.76744186046511631, 0.72093023255813959}, 1e-09);
  // case 1
  CHECK(invalid_vec(scrub::math::conjugate_gradient(mk(2, 2, {0.0, 1.0, 1.0, 0.0}), Vec{1.0, 0.0}, 1e-10, 0)));
  // case 2
  CHECK((scrub::math::conjugate_gradient(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), Vec{1.0, 2.0}, 1e-10, 0)).empty());
  // case 3
  chk_vec("conjugate_gradient#3", scrub::math::conjugate_gradient(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), Vec{0.0, 0.0, 0.0}, 1e-10, 0), Vec{0.0, 0.0, 0.0}, 1e-09);
}
TEST(gauss_seidel) {
  // case 0
  chk_vec("gauss_seidel#0", scrub::math::gauss_seidel(mk(3, 3, {10.0, 1.0, 1.0, 2.0, 10.0, 1.0, 2.0, 2.0, 10.0}), Vec{12.0, 13.0, 14.0}, 1e-13, 10000), Vec{1.0, 0.99999999999999978, 1.0}, 1e-09);
  // case 1
  CHECK(invalid_vec(scrub::math::gauss_seidel(mk(2, 2, {1.0, 3.0, 3.0, 1.0}), Vec{1.0, 1.0}, 9.9999999999999998e-13, 200)));
  // case 2
  CHECK(invalid_vec(scrub::math::gauss_seidel(mk(2, 2, {0.0, 1.0, 1.0, 1.0}), Vec{1.0, 1.0}, 9.9999999999999998e-13, 200)));
}
TEST(lu) {
  // case 0
  { auto t_ = scrub::math::lu(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}));
    chk_mat("lu#0.0", std::get<0>(t_), 3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.5, 0.70000000000000007, 1.0}, 1e-09);
    chk_mat("lu#0.1", std::get<1>(t_), 3, 3, {2.0, -1.0, 0.0, 0.0, 5.0, -2.0, 0.0, 0.0, 5.4000000000000004}, 1e-09);
    chk_mat("lu#0.2", std::get<2>(t_), 3, 3, {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 0.0}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::lu(mk(2, 2, {1.0, 2.0, 3.0, 4.0}));
    chk_mat("lu#1.0", std::get<0>(t_), 2, 2, {1.0, 0.0, 0.33333333333333331, 1.0}, 1e-09);
    chk_mat("lu#1.1", std::get<1>(t_), 2, 2, {3.0, 4.0, 0.0, 0.66666666666666674}, 1e-09);
    chk_mat("lu#1.2", std::get<2>(t_), 2, 2, {0.0, 1.0, 1.0, 0.0}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::lu(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    chk_mat("lu#2.0", std::get<0>(t_), 2, 2, {1.0, 0.0, 0.25, 1.0}, 1e-09);
    chk_mat("lu#2.1", std::get<1>(t_), 2, 3, {4.0, 5.0, 6.0, 0.0, 0.75, 1.5}, 1e-09);
    chk_mat("lu#2.2", std::get<2>(t_), 2, 2, {0.0, 1.0, 1.0, 0.0}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::lu(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}));
    chk_mat("lu#3.0", std::get<0>(t_), 3, 2, {1.0, 0.0, 0.33333333333333331, 1.0, 0.66666666666666663, 0.5}, 1e-09);
    chk_mat("lu#3.1", std::get<1>(t_), 2, 2, {3.0, 6.0, 0.0, 2.0}, 1e-09);
    chk_mat("lu#3.2", std::get<2>(t_), 3, 3, {0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 1.0, 0.0, 0.0}, 1e-09);
  }
  // case 4
  { auto t_ = scrub::math::lu(mk(2, 2, {1.0, 2.0, 2.0, 4.0}));
    chk_mat("lu#4.0", std::get<0>(t_), 2, 2, {1.0, 0.0, 0.5, 1.0}, 1e-09);
    chk_mat("lu#4.1", std::get<1>(t_), 2, 2, {2.0, 4.0, 0.0, 0.0}, 1e-09);
    chk_mat("lu#4.2", std::get<2>(t_), 2, 2, {0.0, 1.0, 1.0, 0.0}, 1e-09);
  }
  // case 5
  { auto t_ = scrub::math::lu(mk(2, 2, {NaN, 1.0, 1.0, 1.0}));
    CHECK(invalid_mat(std::get<0>(t_)));
    CHECK(invalid_mat(std::get<1>(t_)));
    CHECK(invalid_mat(std::get<2>(t_)));
  }
  // case 6
  { auto t_ = scrub::math::lu(Matrix{});
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
    CHECK((std::get<2>(t_)).empty());
  }
  // case 7
  { auto t_ = scrub::math::lu(rand_mat(17, 9, 9));
    chk_mat("lu#7.0", std::get<0>(t_), 9, 9, {1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.76570432354387608, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.23281211118157957, -0.24035786563027484, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.75867077046922626, 0.44575736508727104, -0.45071244622969753, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.76688999444453643, 0.16392408763368843, -0.78149031703389127, 0.17731575207469963, 1.0, 0.0, 0.0, 0.0, 0.0, 0.99562695627415498, -0.16983101532145231, -0.20239261973106065, -0.82749385170743017, -0.88078241007816394, 1.0, 0.0, 0.0, 0.0, 0.25963943431865016, -0.38616581858722765, 0.29529055720306802, 0.18881830512996783, 0.74597034988144861, -0.9956953416234009, 1.0, 0.0, 0.0, -0.48455186830770175, 0.046272137525678408, -0.33860298505521519, 0.15082690514034952, -0.18597888791175798, 0.34444633962418714, 0.43338154717714322, 1.0, 0.0, 0.030432809166691381, 0.041181305406116447, 0.12905445816151084, 0.076156467933069599, -0.51346196105072761, -0.36827145937781064, 0.061332886389094572, -0.45445308416845753, 1.0}, 1e-08);
    chk_mat("lu#7.1", std::get<1>(t_), 9, 9, {-0.48642749385908246, -0.060635628178715706, -0.08535861736163497, 0.44931988138705492, -0.0077874013222754002, -0.078058313578367233, -0.032712995540350676, -0.28838823456317186, -0.3190903184004128, 0.0, -0.52393791317009775, 0.41975885132697888, 0.13242909300922162, -0.0036401674760947016, 0.051429949562284687, 0.12762516934296542, -0.3201609913689607, -0.38773320471135486, 0.0, 0.0, 0.56330635780364502, 0.21941573431780209, -0.13179214125284711, 0.38329324378592794, -0.25190293283268034, -0.31596450812771937, 0.041115281583497115, 0.0, 0.0, 0.0, 0.48792201544021796, -0.55914463594667974, 0.099943969579151443, -0.046244369750780223, 0.1869205764087935, -0.32570489819868531, 0.0, 0.0, 0.0, 0.0, 0.33615175114899132, 0.33769043153973821, -0.39807019315923797, -0.24563061132539132, 0.46221702017366179, 0.0, 0.0, 0.0, 0.0, 0.0, 0.84668103498073599, -0.75797096734030123, -0.29150812258718373, 0.8701965093751215, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.71475292095452636, 0.19913024205113575, 0.37748012526104791, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.58190985469556011, -0.45912159647540352, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.85998121130882854}, 1e-08);
    chk_mat("lu#7.2", std::get<2>(t_), 9, 9, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0}, 1e-08);
  }
}
TEST(qr) {
  // case 0
  { auto t_ = scrub::math::qr(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}));
    chk_mat("qr#0.0", std::get<0>(t_), 3, 3, {-0.87287156094396945, 0.12038585308576917, -0.47286624374346042, -0.21821789023599239, -0.96308682468615348, 0.15762208124782012, -0.43643578047198478, 0.2407717061715384, 0.86692144686301076}, 1e-09);
    chk_mat("qr#0.1", std::get<1>(t_), 3, 3, {-4.5825756949558398, -1.5275252316519468, -3.927922024247863, 0.0, -2.7688746209726918, 1.4446302370292305, 0.0, 0.0, 3.3888747468281326}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::qr(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}));
    chk_mat("qr#1.0", std::get<0>(t_), 3, 2, {-0.26726124191242429, 0.87287156094396956, -0.53452248382484879, 0.21821789023599236, -0.80178372573727319, -0.43643578047198456}, 1e-09);
    chk_mat("qr#1.1", std::get<1>(t_), 2, 2, {-3.7416573867739413, -8.5523597411975807, 0.0, 1.963961012123933}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::qr(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    chk_mat("qr#2.0", std::get<0>(t_), 2, 2, {-0.24253562503633308, -0.97014250014533199, -0.97014250014533199, 0.24253562503633289}, 1e-09);
    chk_mat("qr#2.1", std::get<1>(t_), 2, 3, {-4.1231056256176606, -5.335783750799326, -6.5484618759809905, 0.0, -0.72760687510899946, -1.455213750217998}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::qr(mk(2, 1, {3.0, 4.0}));
    chk_mat("qr#3.0", std::get<0>(t_), 2, 1, {-0.60000000000000009, -0.80000000000000004}, 1e-09);
    chk_mat("qr#3.1", std::get<1>(t_), 1, 1, {-5.0}, 1e-09);
  }
  // case 4
  { auto t_ = scrub::math::qr(mk(2, 2, {0.0, 0.0, 0.0, 1.0}));
    chk_mat("qr#4.0", std::get<0>(t_), 2, 2, {1.0, 0.0, -0.0, 1.0}, 1e-09);
    chk_mat("qr#4.1", std::get<1>(t_), 2, 2, {0.0, 0.0, 0.0, 1.0}, 1e-09);
  }
  // case 5
  { auto t_ = scrub::math::qr(mk(2, 2, {NaN, 1.0, 1.0, 1.0}));
    CHECK(invalid_mat(std::get<0>(t_)));
    CHECK(invalid_mat(std::get<1>(t_)));
  }
  // case 6
  { auto t_ = scrub::math::qr(Matrix{});
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
  }
  // case 7
  { auto t_ = scrub::math::qr(rand_mat(13, 12, 7));
    chk_mat("qr#7.0", std::get<0>(t_), 12, 7, {-0.15515279014685612, 0.13807139060815538, -0.14077883789252951, -0.32632858794510811, -0.33852289323917478, 0.41032299717627013, -0.40556775641372794, -0.18415361673317224, -0.47893615887317187, -0.035520762231926455, -0.13606635027812544, -0.3329830685274191, -0.18997693987728698, 0.37641726323519847, 0.37675985235477577, -0.11173134196332493, -0.43247631217217314, -0.37032334645380882, 0.43545032592179211, -0.35287297635194548, -0.34675163115587115, -0.40906776979198911, -0.062992230138441088, -0.029698230897021737, -0.23020168353174356, 0.4942157676916677, 0.26896671499383651, 0.13864855569834261, 0.42254790510944107, 0.25484895202348862, 0.50716880792868846, -0.29728516636567509, 0.082612222955040324, -0.18694048136877223, 0.24990562095856059, -0.33319783895608518, -0.30137087598214196, 0.32163779426045075, 0.11888583611095391, 0.17510422085255234, -0.17959988410722533, -0.55230489073547984, 0.36896150365460872, -0.26856605088126395, -0.47490798083851626, 0.34364607289232857, -0.075174427231823826, 0.23669047175611119, 0.071862257257482742, 0.039521224637380115, -0.11376381468842904, 0.094483876635938019, 0.3210685007755556, -0.23769306102892609, -0.4642580730695543, -0.24383147511444275, 0.21546330112342693, -0.29964237372506314, 0.18413139117043814, -0.44418395621279877, -0.38074767514161251, 0.12679313236384943, -0.20630719578976373, 0.27417570518191631, -0.23336149255056546, 0.17492299754311808, -0.077965951473076944, 0.031925188846207729, 0.28790463305990338, -0.0760971907054004, -0.12680041632313324, 0.56548256807005748, -0.25700902779107893, -0.095380235814533559, -0.29825879714696707, -0.2120528627635738, -0.12335080751744069, -0.26037181707845675, -0.17392106658005074, -0.25555805691248062, -0.38561382402437749, -0.077952179248129208, -0.3405709567105859, 0.24224858310180106}, 1e-08);
    chk_mat("qr#7.1", std::get<1>(t_), 7, 7, {-1.1617066800628384, -0.31116780462384819, -0.034717591529257463, -0.04376068541170397, -0.2411982087608078, -0.41677491067324623, 0.37724118427383346, 0.0, -0.90887903653857616, -0.14206109919891197, 0.10154829909169855, 0.029143042995254775, 0.32925955744510049, 0.048531706701688493, 0.0, 0.0, 0.93106413337658334, 0.17516178404641519, 0.72228194135373047, 0.059688608884456248, 0.57663633336908104, 0.0, 0.0, 0.0, -1.0825330676593445, 0.26409194119450685, 0.18705264668120963, 0.20812357007697693, 0.0, 0.0, 0.0, 0.0, 0.93241082157357746, 0.19384127274867108, 0.4690259553176544, 0.0, 0.0, 0.0, 0.0, 0.0, -1.0756972852830753, 0.59458107600337262, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.32364779784429343}, 1e-08);
  }
  // case 8
  { auto t_ = scrub::math::qr(rand_mat(14, 5, 9));
    chk_mat("qr#8.0", std::get<0>(t_), 5, 5, {-0.65877189986369422, 0.57057755067795946, 0.39624206720668342, -0.10268552497317272, 0.27001620275286736, -0.1950885746582782, -0.23108481515953594, -0.50428816543759136, 0.1235430663191059, 0.79935649944473863, 0.44062844625387254, 0.50658450092128615, 0.063428022202116491, 0.71521843877321023, 0.18346167615218525, -0.20041664755414923, 0.47398215725273923, -0.76387881190019491, -0.04528526365470506, -0.3867977347592228, 0.54188538614990744, 0.37383702986380951, -0.033936957801744667, -0.67867858626892952, 0.32380513092744651}, 1e-08);
    chk_mat("qr#8.1", std::get<1>(t_), 5, 9, {0.46433923148344131, 0.022121162110746106, -0.087067540621072317, -0.23920865980064104, -0.056908887673396469, -0.28986033219112373, -0.35433269184231037, 0.30462687661632432, 0.35497200541501628, 0.0, 0.80260503563417707, -0.096082006609025661, 0.31892352828910298, 0.088799944359275351, -0.02066949500026069, -0.22193192768366926, -0.026425960468416054, 0.088560638704621331, 0.0, 0.0, -0.36341519793576255, -0.20841822601173887, 0.64461283489465504, 0.024450200882279005, -0.022094159309384631, -0.20670289218251647, -0.55359546117977743, 0.0, 0.0, 0.0, 0.46729375881404983, 0.027266164245199981, -0.34325918374128611, -0.021849446748498702, -0.17356956220019534, -0.24728953166993578, 0.0, 0.0, 0.0, 0.0, 0.14080841240171857, -0.13056191180247151, -0.49889633616690654, 0.43601070994616498, -0.019643174401628855}, 1e-08);
  }
}
TEST(qr_full) {
  // case 0
  { auto t_ = scrub::math::qr_full(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}));
    chk_mat("qr_full#0.0", std::get<0>(t_), 3, 3, {-0.26726124191242429, 0.87287156094396956, 0.40824829046386291, -0.53452248382484879, 0.21821789023599236, -0.81649658092772603, -0.80178372573727319, -0.43643578047198456, 0.40824829046386313}, 1e-09);
    chk_mat("qr_full#0.1", std::get<1>(t_), 3, 2, {-3.7416573867739413, -8.5523597411975807, 0.0, 1.963961012123933, 0.0, 0.0}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::qr_full(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    chk_mat("qr_full#1.0", std::get<0>(t_), 2, 2, {-0.24253562503633308, -0.97014250014533199, -0.97014250014533199, 0.24253562503633289}, 1e-09);
    chk_mat("qr_full#1.1", std::get<1>(t_), 2, 3, {-4.1231056256176606, -5.335783750799326, -6.5484618759809905, 0.0, -0.72760687510899946, -1.455213750217998}, 1e-09);
  }
}
TEST(cholesky) {
  // case 0
  chk_mat("cholesky#0", scrub::math::cholesky(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 3, 3, {2.0, 0.0, 0.0, 0.5, 1.6583123951776999, 0.0, 1.0, -0.30151134457776363, 1.9771421064483223}, 1e-09);
  // case 1
  chk_mat("cholesky#1", scrub::math::cholesky(mk(5, 5, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111})), 5, 5, {1.0, 0.0, 0.0, 0.0, 0.0, 0.5, 0.28867513459481287, 0.0, 0.0, 0.0, 0.33333333333333331, 0.28867513459481292, 0.074535599249993048, 0.0, 0.0, 0.25, 0.25980762113533162, 0.11180339887498901, 0.018898223650463678, 0.0, 0.20000000000000001, 0.23094010767585027, 0.12777531299998782, 0.037796447300922215, 0.0047619047619148289}, 1e-09);
  // case 2
  CHECK(invalid_mat(scrub::math::cholesky(mk(2, 2, {1.0, 2.0, 2.0, 1.0}))));
  // case 3
  CHECK(invalid_mat(scrub::math::cholesky(mk(2, 2, {1.0, 1.0, 1.0, 1.0}))));
  // case 4
  CHECK((scrub::math::cholesky(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 5
  CHECK(invalid_mat(scrub::math::cholesky(mk(1, 1, {NaN}))));
  // case 6
  chk_mat("cholesky#6", scrub::math::cholesky(spd_of(rand_mat(3, 9, 9))), 9, 9, {1.3130589071700056, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.042857593022859776, 1.3735922416963553, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.13403313518714743, -0.085653327159398635, 1.3536266024108223, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.16335059852633996, -0.20260730873278945, 0.048080032459291162, 1.2269080596916007, 0.0, 0.0, 0.0, 0.0, 0.0, -0.08374333846799123, 0.3556594921716284, -0.046614663593932112, -0.28137267854978293, 1.2420805836168973, 0.0, 0.0, 0.0, 0.0, -0.1707152719457305, -0.32081978194666644, 0.16384303868686226, 0.026255678799909164, -0.13755867261416099, 1.240650470847676, 0.0, 0.0, 0.0, -0.22683106405260189, -0.14568974028088261, 0.044824486502626638, -0.051193585805734243, -0.18587517341532278, 0.18976830526847832, 1.3733824726766954, 0.0, 0.0, -0.06540978055449867, -0.31395623819543383, -0.01054371386033157, -0.083486714898058714, -0.26714093891238422, -0.019664897477895349, 0.33567612876720077, 1.2151634236489162, 0.0, -0.063754012997990828, -0.33884914785931464, -0.014245009230284026, 0.024722254928115688, 0.012741195522807721, 0.09367450164031503, 0.10550318822932028, 0.052293763699575002, 1.1628921783431727}, 1e-09);
}
TEST(cholesky_solve) {
  // case 0
  chk_vec("cholesky_solve#0", scrub::math::cholesky_solve(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), Vec{1.0, 2.0, 3.0}), Vec{-0.30232558139534887, 0.76744186046511631, 0.72093023255813959}, 1e-09);
  // case 1
  CHECK(invalid_vec(scrub::math::cholesky_solve(mk(2, 2, {1.0, 2.0, 2.0, 1.0}), Vec{1.0, 1.0})));
  // case 2
  CHECK((scrub::math::cholesky_solve(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), Vec{1.0, 2.0})).empty());
}
TEST(mat_is_positive_definite) {
  // case 0
  CHECK((scrub::math::mat_is_positive_definite(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}), 1e-10)) == true);
  // case 1
  CHECK((scrub::math::mat_is_positive_definite(mk(2, 2, {1.0, 2.0, 2.0, 1.0}), 1e-10)) == false);
  // case 2
  CHECK((scrub::math::mat_is_positive_definite(mk(2, 2, {1.0, 1.0, 1.0, 1.0}), 1e-10)) == false);
  // case 3
  CHECK((scrub::math::mat_is_positive_definite(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), 1e-10)) == false);
}
TEST(eig_sym) {
  // case 0
  { auto t_ = scrub::math::eig_sym(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}));
    chk_vec("eig_sym#0.0", std::get<0>(t_), Vec{1.8548973087995761, 3.4760236029181333, 6.6690790882822872}, 1e-09);
    chk_mat("eig_sym#0.1", std::get<1>(t_), 3, 3, {0.67931306198633634, 0.37436195478307199, 0.63117896877648316, -0.59323331191738515, 0.78643569875137809, 0.17202653679290769, -0.43198148275855291, -0.49129626351156858, 0.75632002486599093}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::eig_sym(mk(2, 2, {2.0, 1.0, 1.0, 2.0}));
    chk_vec("eig_sym#1.0", std::get<0>(t_), Vec{1.0, 3.0}, 1e-09);
    chk_mat("eig_sym#1.1", std::get<1>(t_), 2, 2, {0.70710678118654746, 0.70710678118654746, -0.70710678118654746, 0.70710678118654746}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::eig_sym(mk(1, 1, {5.0}));
    chk_vec("eig_sym#2.0", std::get<0>(t_), Vec{5.0}, 1e-09);
    chk_mat("eig_sym#2.1", std::get<1>(t_), 1, 1, {1.0}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::eig_sym(mk(2, 2, {0.0, 1.0, 1.0, 0.0}));
    chk_vec("eig_sym#3.0", std::get<0>(t_), Vec{-1.0, 1.0}, 1e-09);
    chk_mat("eig_sym#3.1", std::get<1>(t_), 2, 2, {0.70710678118654746, 0.70710678118654746, -0.70710678118654746, 0.70710678118654746}, 1e-09);
  }
  // case 4
  { auto t_ = scrub::math::eig_sym(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}));
    CHECK(invalid_vec(std::get<0>(t_)));
    CHECK(invalid_mat(std::get<1>(t_)));
  }
  // case 5
  { auto t_ = scrub::math::eig_sym(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
  }
  // case 6
  { auto t_ = scrub::math::eig_sym(sym_of(rand_mat(6, 8, 8)));
    chk_vec("eig_sym#6.0", std::get<0>(t_), Vec{-0.89577657261104948, -0.598660970730856, -0.47082861332781889, -0.10503406654813151, 0.024518103112426533, 0.37365140745128056, 0.59026703627502153, 0.86771703436474268}, 1e-08);
    chk_mat("eig_sym#6.1", std::get<1>(t_), 8, 8, {-0.43297504219126315, 0.60568889078727772, -0.38456194735689003, 0.35009662729473107, 0.20637397686133802, 0.35431995207542216, -0.055444965651934276, -0.063332848016207755, -0.15588638617883754, -0.14264704696008706, 0.30223432611937223, 0.76365237773574401, 0.20344058882263982, -0.46229460120177657, 0.0044705260112784806, 0.16036319904439769, 0.57351671812079996, 0.24763978852235732, -0.47245573994758555, 0.17937475478236592, -0.23218331176795007, -0.23301561660855893, -0.22325791516749816, 0.44307326231894961, -0.24930489757538796, -0.33055232598383655, -0.10264277044718381, -0.20614824159293646, 0.41770123773700973, 0.21232651948209041, -0.17126425026950212, 0.72571431961336197, 0.1056321812808407, 0.15899512755785916, 0.40409449949601117, 0.19246613167165394, -0.38374764600428179, 0.47618804442641627, 0.46800195271619949, 0.41253324485727294, 0.44861576166883343, 0.35434510578752298, 0.50340372943946721, -0.049611610271145357, 0.49481648362678077, 0.18243984895400051, -0.36932350715212947, -0.052719197728921537, 0.31167751540443983, -0.53912782250012636, -0.22793925612538193, 0.42200441947795414, 0.053940185478699415, 0.53819571700597202, -0.12939262799761958, -0.26990305159907008, 0.29597391198534284, 0.026528643412028034, -0.24156277115123245, -0.044752023384801026, 0.54094652446549141, -0.10801973364867155, 0.73862182286625522, -0.038558476323879105}, 1e-08);
  }
}
TEST(eigenvalues_sym) {
  // case 0
  chk_vec("eigenvalues_sym#0", scrub::math::eigenvalues_sym(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), Vec{1.8548973087995759, 3.4760236029181333, 6.6690790882822872}, 1e-09);
  // case 1
  chk_vec("eigenvalues_sym#1", scrub::math::eigenvalues_sym(mk(5, 5, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111})), Vec{3.2879287721753372e-06, 0.00030589804015117918, 0.011407491623419841, 0.20853421861101346, 1.5670506910982307}, 1e-07);
  // case 2
  chk_vec("eigenvalues_sym#2", scrub::math::eigenvalues_sym(mk(10, 10, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666, 0.0625, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666, 0.0625, 0.058823529411764705, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666, 0.0625, 0.058823529411764705, 0.055555555555555552, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666, 0.0625, 0.058823529411764705, 0.055555555555555552, 0.052631578947368418})), Vec{1.0932613652711021e-13, 2.2667453533866614e-11, 2.147438827061374e-09, 1.2289677387049755e-07, 4.7296892931893828e-06, 0.00012874961427642215, 0.0025308907686701822, 0.035741816271639568, 0.34292954848350909, 1.7519196702651785}, 1e-07);
  // case 3
  CHECK(invalid_vec(scrub::math::eigenvalues_sym(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}))));
  // case 4
  CHECK((scrub::math::eigenvalues_sym(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 5
  chk_vec("eigenvalues_sym#5", scrub::math::eigenvalues_sym(sym_of(rand_mat(5, 12, 12))), Vec{-1.4272395472434731, -1.0983983177095726, -0.61728498280545896, -0.57108573494759274, -0.1992606699602579, 0.039285720641779244, 0.12859751328828439, 0.38000100376285767, 0.51530320989915657, 0.71745499368008048, 1.0971982062281014, 1.2139154897377062}, 1e-09);
}
TEST(eigen) {
  // case 0
  { auto t_ = scrub::math::eigen(mk(2, 2, {0.0, 1.0, -2.0, -3.0}));
    chk_vec("eigen#0.0", std::get<0>(t_), Vec{-2.0, -1.0}, 1e-09);
    chk_vec("eigen#0.1", std::get<1>(t_), Vec{0.0, 0.0}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::eigen(mk(2, 2, {0.0, -1.0, 1.0, 0.0}));
    chk_vec("eigen#1.0", std::get<0>(t_), Vec{0.0, 0.0}, 1e-09);
    chk_vec("eigen#1.1", std::get<1>(t_), Vec{-1.0, 1.0}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::eigen(mk(3, 3, {6.0, -11.0, 6.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0}));
    chk_vec("eigen#2.0", std::get<0>(t_), Vec{1.0000000000000002, 1.999999999999998, 3.0000000000000018}, 1e-09);
    chk_vec("eigen#2.1", std::get<1>(t_), Vec{0.0, 0.0, 0.0}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::eigen(mk(3, 3, {1.0, 2.0, 0.0, -2.0, 1.0, 0.0, 0.0, 0.0, 4.0}));
    chk_vec("eigen#3.0", std::get<0>(t_), Vec{1.0, 1.0, 4.0}, 1e-09);
    chk_vec("eigen#3.1", std::get<1>(t_), Vec{-2.0000000000000004, 2.0000000000000004, 0.0}, 1e-09);
  }
  // case 4
  { auto t_ = scrub::math::eigen(mk(2, 2, {2.0, 1.0, 0.0, 2.0}));
    chk_vec("eigen#4.0", std::get<0>(t_), Vec{2.0, 2.0}, 1e-06);
    chk_vec("eigen#4.1", std::get<1>(t_), Vec{0.0, 0.0}, 1e-06);
  }
  // case 5
  { auto t_ = scrub::math::eigen(mk(1, 1, {3.0}));
    chk_vec("eigen#5.0", std::get<0>(t_), Vec{3.0}, 1e-09);
    chk_vec("eigen#5.1", std::get<1>(t_), Vec{0.0}, 1e-09);
  }
  // case 6
  { auto t_ = scrub::math::eigen(mk(2, 2, {NaN, 1.0, 1.0, 1.0}));
    CHECK(invalid_vec(std::get<0>(t_)));
    CHECK(invalid_vec(std::get<1>(t_)));
  }
  // case 7
  { auto t_ = scrub::math::eigen(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}));
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
  }
  // case 8
  { auto t_ = scrub::math::eigen(rand_mat(9, 10, 10));
    chk_vec("eigen#8.0", std::get<0>(t_), Vec{-0.94665112340666857, -0.13125786636030384, -0.13125786636030384, -0.09553353388259106, -0.09553353388259106, 0.01821030473480266, 0.25058049435549951, 0.25058049435549951, 0.3377111272352879, 1.0246058229976491}, 1e-08);
    chk_vec("eigen#8.1", std::get<1>(t_), Vec{0.0, -0.13645094242190944, 0.13645094242190944, -0.90492158529170763, 0.90492158529170763, 0.0, -0.40989257472101576, 0.40989257472101576, 0.0, 0.0}, 1e-08);
  }
  // case 9
  { auto t_ = scrub::math::eigen(rand_mat(19, 25, 25));
    chk_vec("eigen#9.0", std::get<0>(t_), Vec{-1.3191764612571459, -1.3191764612571459, -0.96400979199154768, -0.80552762457292504, -0.80552762457292504, -0.58734246399868673, -0.58734246399868673, -0.4584765024174336, -0.4584765024174336, -0.23017859114689165, -0.23017859114689165, -0.12233702391072686, -0.12233702391072686, 0.19251762568896316, 0.21020583822340977, 0.21020583822340977, 0.44096595157017082, 0.44096595157017082, 0.63470011843764373, 0.63470011843764373, 0.72713543799055425, 0.99637685151862876, 1.0472669286149623, 1.0472669286149623, 1.2684352333556639}, 1e-07);
    chk_vec("eigen#9.1", std::get<1>(t_), Vec{-0.58489393267109679, 0.58489393267109679, 0.0, -0.23982415454132897, 0.23982415454132897, -1.1258375725117871, 1.1258375725117871, -0.9358663288441017, 0.9358663288441017, -0.11386980709258376, 0.11386980709258376, -0.88459512448921584, 0.88459512448921584, 0.0, -0.46075363903472194, 0.46075363903472194, -1.0668320530487179, 1.0668320530487179, -0.46745672311445402, 0.46745672311445402, 0.0, 0.0, -0.88701440590283143, 0.88701440590283143, 0.0}, 1e-07);
  }
}
TEST(eigenvalues_real) {
  // case 0
  chk_vec("eigenvalues_real#0", scrub::math::eigenvalues_real(mk(2, 2, {4.0, 1.0, 2.0, 3.0})), Vec{2.0, 5.0}, 1e-09);
  // case 1
  chk_vec("eigenvalues_real#1", scrub::math::eigenvalues_real(mk(2, 2, {0.0, -1.0, 1.0, 0.0})), Vec{0.0, 0.0}, 1e-09);
  // case 2
  CHECK((scrub::math::eigenvalues_real(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
}
TEST(spectral_radius) {
  // case 0
  chk("spectral_radius#0", scrub::math::spectral_radius(mk(2, 2, {0.5, 0.20000000000000001, 0.10000000000000001, 0.40000000000000002})), 0.59999999999999998, 1e-09);
  // case 1
  chk("spectral_radius#1", scrub::math::spectral_radius(mk(2, 2, {0.0, -2.0, 2.0, 0.0})), 2.0000000000000004, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::spectral_radius(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})));
}
TEST(hessenberg) {
  // case 0
  chk_mat("hessenberg#0", scrub::math::hessenberg(mk(4, 4, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 17.0})), 4, 4, {1.0, -5.3669019334841908, 0.43659083189611309, -0.07584248062857013, -16.583123951777001, 33.701818181818169, -9.1099441969450421, 1.2577052570738139, 0.0, -1.8699043154023396, 0.068143924782526719, -0.1738422832638464, 0.0, 0.0, -0.17384228326384871, 0.23003789339928712}, 1e-09);
  // case 1
  chk_mat("hessenberg#1", scrub::math::hessenberg(mk(2, 2, {1.0, 2.0, 3.0, 4.0})), 2, 2, {1.0, 2.0, 3.0, 4.0}, 1e-09);
  // case 2
  CHECK((scrub::math::hessenberg(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 3
  chk_mat("hessenberg#3", scrub::math::hessenberg(rand_mat(23, 9, 9)), 9, 9, {0.3188853282481432, -0.13981397131589571, -0.061766223735046803, 0.11467606139759384, -0.27154257384446434, -0.079531460668484974, -0.17157915273928201, -0.30664792681356784, 0.29778983357354122, 0.44731664966991225, 0.20386357389571402, 0.40039144827960654, -0.071053963550701218, -0.38647561475021652, -0.23026538101368485, -0.041900186305517541, 0.26674445252542001, -0.25153150931581703, 0.0, -0.81355012119761105, -0.017227114601257476, -0.38249535800383372, -0.41076025390274173, -0.031339612443288145, 0.018703967734183237, 0.30736535110953284, -0.14374495979556257, 0.0, 0.0, 0.84726407247108426, 0.12066488327290653, 0.4421451412527807, 0.61044159286179644, 0.75556726925659812, 0.11736147976907059, -0.28065969443471317, 0.0, 0.0, 0.0, -0.5808623159229005, -0.3644417018254954, -0.19825967479834686, 0.35345640791120786, -0.52271224246502501, -0.31130725087178357, 0.0, 0.0, 0.0, 0.0, -0.54038803287631976, -0.2671004061455115, 0.12929218938491877, 0.23107697242715236, 0.49873957344113001, 0.0, 0.0, 0.0, 0.0, 0.0, 0.38092497597085817, -0.15321637682348449, -0.14601218021311374, -0.11365327161932599, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.27395382646776639, -0.5125932753495257, 0.033302561027021449, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, -0.097250321419293378, -0.25944944357432592}, 1e-08);
}
TEST(svd) {
  // case 0
  { auto t_ = scrub::math::svd(mk(2, 3, {3.0, 2.0, 2.0, 2.0, 3.0, -2.0}));
    chk_mat("svd#0.0", std::get<0>(t_), 2, 2, {0.70710678118654779, 0.70710678118654757, 0.70710678118654746, -0.70710678118654757}, 1e-09);
    chk_vec("svd#0.1", std::get<1>(t_), Vec{4.9999999999999991, 2.9999999999999991}, 1e-09);
    chk_mat("svd#0.2", std::get<2>(t_), 2, 3, {0.70710678118654768, 0.70710678118654757, 6.479323342567787e-17, 0.23570226039551587, -0.23570226039551584, 0.94280904158206347}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::svd(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}));
    chk_mat("svd#1.0", std::get<0>(t_), 3, 3, {0.63117896877648272, 0.37436195478307144, 0.67931306198633701, 0.17202653679290819, 0.7864356987513782, -0.59323331191738471, 0.75632002486599093, -0.49129626351156835, -0.43198148275855303}, 1e-09);
    chk_vec("svd#1.1", std::get<1>(t_), Vec{6.6690790882822899, 3.4760236029181342, 1.8548973087995773}, 1e-09);
    chk_mat("svd#1.2", std::get<2>(t_), 3, 3, {0.63117896877648316, 0.17202653679290836, 0.75632002486599104, 0.3743619547830716, 0.78643569875137842, -0.49129626351156841, 0.67931306198633701, -0.59323331191738482, -0.43198148275855291}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::svd(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}));
    chk_mat("svd#2.0", std::get<0>(t_), 3, 2, {0.42866713354862607, -0.80596390858929745, 0.56630691884803508, -0.11238241409659365, 0.70394670414744409, 0.5811990803961099}, 1e-09);
    chk_vec("svd#2.1", std::get<1>(t_), Vec{9.5080320006957262, 0.77286963567348477}, 1e-09);
    chk_mat("svd#2.2", std::get<2>(t_), 2, 2, {0.38631770311861136, 0.92236578007705827, 0.92236578007705827, -0.38631770311861136}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::svd(mk(2, 2, {3.0, 0.0, 0.0, -2.0}));
    chk_mat("svd#3.0", std::get<0>(t_), 2, 2, {1.0, -0.0, 0.0, -1.0}, 1e-09);
    chk_vec("svd#3.1", std::get<1>(t_), Vec{3.0, 2.0}, 1e-09);
    chk_mat("svd#3.2", std::get<2>(t_), 2, 2, {1.0, 0.0, 0.0, 1.0}, 1e-09);
  }
  // case 4
  { auto t_ = scrub::math::svd(mk(1, 1, {2.0}));
    chk_mat("svd#4.0", std::get<0>(t_), 1, 1, {1.0}, 1e-09);
    chk_vec("svd#4.1", std::get<1>(t_), Vec{2.0}, 1e-09);
    chk_mat("svd#4.2", std::get<2>(t_), 1, 1, {1.0}, 1e-09);
  }
  // case 5
  { auto t_ = scrub::math::svd(mk(2, 2, {NaN, 1.0, 1.0, 1.0}));
    CHECK(invalid_mat(std::get<0>(t_)));
    CHECK(invalid_vec(std::get<1>(t_)));
    CHECK(invalid_mat(std::get<2>(t_)));
  }
  // case 6
  { auto t_ = scrub::math::svd(Matrix{});
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
    CHECK((std::get<2>(t_)).empty());
  }
  // case 7
  { auto t_ = scrub::math::svd(rand_mat(21, 6, 4));
    chk_mat("svd#7.0", std::get<0>(t_), 6, 4, {-0.23062487629910167, 0.35078294287949308, 0.51897442418396555, 0.2192435886265568, 0.13576507647859798, 0.79364492968214628, -0.53952489481730803, -0.13246522379741935, -0.47507818837928756, 0.43350448014878507, 0.3879024582379843, -0.17707484262064083, 0.38843223570252217, -0.0016989776728163412, 0.29771840873137889, -0.84956805489871701, 0.39361171526787625, 0.14883739325688949, -0.047937761825881733, 0.26317069970797957, -0.62997693706838176, -0.19234724356984412, -0.44516944852696655, -0.33467150513921412}, 1e-08);
    chk_vec("svd#7.1", std::get<1>(t_), Vec{0.94676219410171791, 0.68846934345327648, 0.42710310449474009, 0.17696978008603723}, 1e-08);
    chk_mat("svd#7.2", std::get<2>(t_), 4, 4, {-0.58844580334159913, 0.29826521565180314, 0.74938359740417337, 0.056512136779839579, 0.64893431911263011, -0.12410224484097504, 0.51799301903375305, 0.54329192386373226, 0.10908689517892861, 0.88322503823332232, -0.29227991358111233, 0.35012288307819167, -0.46980403926287012, -0.33992650057822849, -0.29099812420511428, 0.76095612922561828}, 1e-08);
  }
  // case 8
  { auto t_ = scrub::math::svd(rand_mat(22, 3, 7));
    chk_mat("svd#8.0", std::get<0>(t_), 3, 3, {-0.25525931356513321, -0.94582245422359257, 0.20065534611546376, -0.57304376900390808, 0.31514590483035954, 0.75650769822550357, -0.77875767838529375, 0.078121339946991955, -0.62244159131667443}, 1e-08);
    chk_vec("svd#8.1", std::get<1>(t_), Vec{1.1269415073064402, 0.68912438226416228, 0.53010274423569026}, 1e-08);
    chk_mat("svd#8.2", std::get<2>(t_), 3, 7, {0.39240742375035681, 0.49412653909847387, 0.37515954625075831, -0.205598992176318, 0.36814326258002239, -0.32237877277782895, -0.42353537219030196, 0.14675253867770896, 0.32783234635648695, 0.039950792793146443, 0.095542232264649515, -0.30846070445756085, -0.56398290121383676, 0.66861090480720087, 0.12742149773163969, -0.3394550872235062, 0.21802931018507504, 0.83392152601263858, 0.098956031605461514, -0.28391080498987281, -0.18754858742678052}, 1e-08);
  }
}
TEST(svd_full) {
  // case 0
  { auto t_ = scrub::math::svd_full(mk(2, 2, {4.0, 0.0, 3.0, -5.0}));
    chk_mat("svd_full#0.0", std::get<0>(t_), 2, 2, {0.44721359549995798, 0.89442719099991574, 0.89442719099991586, -0.44721359549995798}, 1e-09);
    chk_vec("svd_full#0.1", std::get<1>(t_), Vec{6.324555320336759, 3.1622776601683791}, 1e-09);
    chk_mat("svd_full#0.2", std::get<2>(t_), 2, 2, {0.70710678118654746, -0.70710678118654746, 0.70710678118654746, 0.70710678118654746}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::svd_full(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0}));
    chk_mat("svd_full#1.0", std::get<0>(t_), 3, 3, {0.63117896877648272, 0.37436195478307144, 0.67931306198633701, 0.17202653679290819, 0.7864356987513782, -0.59323331191738471, 0.75632002486599093, -0.49129626351156835, -0.43198148275855303}, 1e-09);
    chk_vec("svd_full#1.1", std::get<1>(t_), Vec{6.6690790882822899, 3.4760236029181342, 1.8548973087995773}, 1e-09);
    chk_mat("svd_full#1.2", std::get<2>(t_), 3, 3, {0.63117896877648316, 0.17202653679290836, 0.75632002486599104, 0.3743619547830716, 0.78643569875137842, -0.49129626351156841, 0.67931306198633701, -0.59323331191738482, -0.43198148275855291}, 1e-09);
  }
}
TEST(singular_values) {
  // case 0
  chk_vec("singular_values#0", scrub::math::singular_values(mk(2, 3, {3.0, 2.0, 2.0, 2.0, 3.0, -2.0})), Vec{4.9999999999999982, 3.0}, 1e-09);
  // case 1
  chk_vec("singular_values#1", scrub::math::singular_values(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0})), Vec{16.84810335261421, 1.0683695145547096, 3.3347528650314325e-16}, 1e-09);
  // case 2
  chk_vec("singular_values#2", scrub::math::singular_values(mk(6, 6, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912})), Vec{1.6188998589243393, 0.2423608705752095, 0.016321521319875826, 0.00061574835418264594, 1.2570757122632557e-05, 1.0827994844460361e-07}, 1e-07);
  // case 3
  chk_vec("singular_values#3", scrub::math::singular_values(mk(2, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0})), Vec{0.0, 0.0}, 1e-09);
  // case 4
  CHECK(invalid_vec(scrub::math::singular_values(mk(2, 2, {NaN, 1.0, 1.0, 1.0}))));
  // case 5
  CHECK((scrub::math::singular_values(Matrix{})).empty());
  // case 6
  chk_vec("singular_values#6", scrub::math::singular_values(rand_mat(7, 30, 20)), Vec{2.6500853031929488, 2.3177388423327647, 2.2614632876787155, 2.1598203442469721, 2.0704947298371326, 1.8507349622278699, 1.8185451523281533, 1.7508386076429081, 1.6395806226277159, 1.4466969233533504, 1.3771744166825919, 1.2625308438695848, 1.2241341076191341, 0.98744772814615689, 0.89842270024540527, 0.79400174773232468, 0.73971930286426413, 0.60132086410711372, 0.40117466610251507, 0.32463360079416392}, 1e-09);
  // case 7
  chk_vec("singular_values#7", scrub::math::singular_values(rand_mat(8, 12, 25)), Vec{2.2092136222309771, 2.0714236440603622, 1.7584659245685323, 1.6580029578825881, 1.5376922993113551, 1.4382250651608097, 1.3197323020404614, 1.2056765196457206, 1.1088672930999577, 0.92515088757965269, 0.87504700006146297, 0.61463667323527704}, 1e-09);
}
TEST(mat_rank) {
  // case 0
  chk_i("mat_rank#0", scrub::math::mat_rank(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0})), 2);
  // case 1
  chk_i("mat_rank#1", scrub::math::mat_rank(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 3);
  // case 2
  chk_i("mat_rank#2", scrub::math::mat_rank(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 2);
  // case 3
  chk_i("mat_rank#3", scrub::math::mat_rank(mk(8, 8, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912, 0.083333333333333329, 0.076923076923076927, 0.071428571428571425, 0.066666666666666666})), 8);
  // case 4
  chk_i("mat_rank#4", scrub::math::mat_rank(mk(3, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0})), 0);
  // case 5
  chk_i("mat_rank#5", scrub::math::mat_rank(mk(2, 2, {NaN, 1.0, 1.0, 1.0})), -1);
  // case 6
  chk_i("mat_rank#6", scrub::math::mat_rank(Matrix{}), 0);
  // case 7
  chk_i("mat_rank#7", scrub::math::mat_rank(rand_mat(3, 30, 20)), 20);
}
TEST(mat_rank_tol) {
  // case 0
  chk_i("mat_rank_tol#0", scrub::math::mat_rank_tol(mk(3, 3, {5.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.001}), 0.01), 2);
  // case 1
  chk_i("mat_rank_tol#1", scrub::math::mat_rank_tol(mk(3, 3, {5.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.001}), 0.0001), 3);
  // case 2
  chk_i("mat_rank_tol#2", scrub::math::mat_rank_tol(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), -1.0), -1);
}
TEST(mat_nullity) {
  // case 0
  chk_i("mat_nullity#0", scrub::math::mat_nullity(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0})), 1);
  // case 1
  chk_i("mat_nullity#1", scrub::math::mat_nullity(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 1);
}
TEST(mat_cond) {
  // case 0
  chk("mat_cond#0", scrub::math::mat_cond(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 3.5953899208567384, 1e-09);
  // case 1
  chk("mat_cond#1", scrub::math::mat_cond(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 2.9752127061576932, 1e-09);
  // case 2
  chk("mat_cond#2", scrub::math::mat_cond(mk(6, 6, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912})), 14951058.641781438, 1e-07);
  // case 3
  chk("mat_cond#3", scrub::math::mat_cond(mk(4, 4, {1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 0.0, 1.0})), 1.0, 1e-09);
  // case 4
  chk("mat_cond#4", scrub::math::mat_cond(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 12.302245504069202, 1e-09);
  // case 5
  CHECK_NAN(scrub::math::mat_cond(mk(1, 1, {NaN})));
  // case 6
  chk("mat_cond#6", scrub::math::mat_cond(rand_mat(4, 10, 10)), 890.25613095942856, 1e-07);
}
TEST(mat_cond_1) {
  // case 0
  chk("mat_cond_1#0", scrub::math::mat_cond_1(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0})), 5.5, 1e-09);
  // case 1
  chk("mat_cond_1#1", scrub::math::mat_cond_1(mk(2, 2, {4.0, 7.0, 2.0, 6.0})), 14.300000000000001, 1e-09);
  // case 2
  chk("mat_cond_1#2", scrub::math::mat_cond_1(mk(6, 6, {1.0, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.5, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.33333333333333331, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.25, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.20000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.16666666666666666, 0.14285714285714285, 0.125, 0.1111111111111111, 0.10000000000000001, 0.090909090909090912})), 29070279.010209024, 1e-06);
  // case 3
  chk("mat_cond_1#3", scrub::math::mat_cond_1(mk(2, 2, {1.0, 2.0, 2.0, 4.0})), Inf, 1e-09);
}
TEST(mat_norm) {
  // case 0
  chk("mat_norm#0", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "fro"), 7.745966692414834, 1e-09);
  // case 1
  chk("mat_norm#1", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "1"), 9.0, 1e-09);
  // case 2
  chk("mat_norm#2", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "inf"), 8.0, 1e-09);
  // case 3
  chk("mat_norm#3", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "2"), 5.9447270537499461, 1e-09);
  // case 4
  chk("mat_norm#4", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "max"), 5.0, 1e-09);
  // case 5
  chk("mat_norm#5", scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "nuc"), 12.489005535547708, 1e-09);
  // case 6
  chk("mat_norm#6", scrub::math::mat_norm(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), "2"), 9.5080320006957244, 1e-09);
  // case 7
  CHECK_NAN(scrub::math::mat_norm(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), "bogus"));
  // case 8
  CHECK_NAN(scrub::math::mat_norm(Matrix{}, "fro"));
}
TEST(mat_pinv) {
  // case 0
  chk_mat("mat_pinv#0", scrub::math::mat_pinv(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 3, 2, {-0.94444444444444464, 0.44444444444444442, -0.11111111111111086, 0.11111111111111099, 0.72222222222222199, -0.22222222222222202}, 1e-09);
  // case 1
  chk_mat("mat_pinv#1", scrub::math::mat_pinv(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0})), 3, 3, {-0.63888888888888862, -0.16666666666666596, 0.30555555555555497, -0.05555555555555531, 1.3013651799423059e-16, 0.055555555555555421, 0.52777777777777724, 0.16666666666666602, -0.19444444444444384}, 1e-09);
  // case 2
  chk_mat("mat_pinv#2", scrub::math::mat_pinv(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0})), 2, 3, {-0.94444444444444364, -0.1111111111111109, 0.72222222222222143, 0.44444444444444392, 0.11111111111111097, -0.22222222222222179}, 1e-09);
  // case 3
  chk_mat("mat_pinv#3", scrub::math::mat_pinv(mk(2, 2, {4.0, 7.0, 2.0, 6.0})), 2, 2, {0.59999999999999987, -0.69999999999999984, -0.19999999999999998, 0.39999999999999991}, 1e-09);
  // case 4
  chk_mat("mat_pinv#4", scrub::math::mat_pinv(mk(2, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0})), 3, 2, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 5
  CHECK((scrub::math::mat_pinv(Matrix{})).empty());
  // case 6
  chk_mat("mat_pinv#6", scrub::math::mat_pinv(rand_mat(6, 9, 5)), 5, 9, {-0.53835895026317282, -0.018092475713844824, 0.1585699223425569, -0.36749733013966562, 0.61788526469891125, 0.72402924555033521, 0.32892697914949537, 0.16626597664024884, 0.43065637979186022, 0.50894499782091185, 0.47584265504248646, -0.5097652015838301, 0.084954981927843884, 0.53060706658651025, 0.79884017143101671, 0.02717740802482814, 0.27011102360234818, -0.44290398137840797, 0.0095685961730314437, -0.080555944502237103, 0.17598773290477396, 0.019093378992693606, 0.16830041846568916, 0.55621407871821904, 0.79356419708037274, -0.49432376610280904, -0.42532915658124948, 0.44539131287041239, -0.47920895357805149, 0.26481380653142855, -0.29834327272428157, -0.25086494321979891, 0.44579537644925199, -0.51265457733480613, -0.31255449997068574, 0.10663893964536207, -0.57357463870690484, -0.049611465546710448, 0.20939713357404766, 0.69295621197193447, -0.66071725998835273, -0.095149585445303123, -0.69900908005420948, 0.5697671982957595, 0.051872564805875467}, 1e-08);
  // case 7
  chk_mat("mat_pinv#7", scrub::math::mat_pinv(rand_mat(12, 4, 9)), 9, 4, {-0.51813492907296854, 0.40742143889454957, -0.28590428762027625, -0.37948225405290542, 0.22425450938243502, 0.56128200389308525, 0.50860005862941682, -0.59982992676906, -0.079351365619559938, 0.3218090409797762, 1.0717972031561589, -0.65340327442001023, 0.39370632383342324, -0.30239431341735451, -0.20817977705976096, -0.26383424516264065, -0.096679409328121579, -0.49286557853942636, -0.0013377336135729078, 0.28709558581594524, -0.085915448854737606, 0.4218275822915783, 0.3196884240580431, 0.21391996243709632, -0.5703284331684616, 0.53263396014856379, -0.32192656737920755, 0.11066928090053109, -0.38063613851141714, -0.15623237569794951, -0.24308466623767622, -0.028228631716137088, 0.20219800156742132, 0.51378256823091129, -0.67242642635710215, 0.81210522289028408}, 1e-08);
}
TEST(lstsq) {
  // case 0
  chk_vec("lstsq#0", scrub::math::lstsq(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), Vec{2.1000000000000001, 3.8999999999999999, 6.2000000000000002, 7.7999999999999998}), Vec{0.15000000000000072, 1.9399999999999995}, 1e-09);
  // case 1
  chk_vec("lstsq#1", scrub::math::lstsq(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), Vec{1.0, 2.0}), Vec{-0.055555555555555997, 0.11111111111111112, 0.27777777777777807}, 1e-09);
  // case 2
  chk_vec("lstsq#2", scrub::math::lstsq(mk(3, 2, {1.0, 1.0, 1.0, 1.0, 1.0, 1.0}), Vec{1.0, 2.0, 3.0}), Vec{0.99999999999999978, 0.99999999999999978}, 1e-09);
  // case 3
  chk_vec("lstsq#3", scrub::math::lstsq(mk(2, 2, {2.0, 0.0, 0.0, 3.0}), Vec{4.0, 9.0}), Vec{2.0, 3.0}, 1e-09);
  // case 4
  CHECK((scrub::math::lstsq(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), Vec{1.0, 2.0, 3.0})).empty());
  // case 5
  CHECK(invalid_vec(scrub::math::lstsq(mk(2, 2, {NaN, 1.0, 1.0, 1.0}), Vec{1.0, 2.0})));
  // case 6
  chk_vec("lstsq#6", scrub::math::lstsq(rand_mat(8, 40, 6), rvec(9, 40)), Vec{-0.013901519718369162, -0.028235345660443494, -0.093544843725316754, 0.010780558471189789, 0.094806301966925938, -0.093113729867666431}, 1e-08);
}
TEST(lstsq_matrix) {
  // case 0
  chk_mat("lstsq_matrix#0", scrub::math::lstsq_matrix(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), mk(4, 2, {2.1000000000000001, 1.0, 3.8999999999999999, 2.0, 6.2000000000000002, 3.0, 7.7999999999999998, 4.0})), 2, 2, {0.15000000000000072, 5.5371282585248122e-16, 1.9399999999999995, 0.99999999999999967}, 1e-09);
  // case 1
  chk_mat("lstsq_matrix#1", scrub::math::lstsq_matrix(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), mk(2, 1, {1.0, 2.0})), 3, 1, {-0.055555555555555997, 0.11111111111111112, 0.27777777777777807}, 1e-09);
  // case 2
  CHECK((scrub::math::lstsq_matrix(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), mk(2, 1, {1.0, 2.0}))).empty());
}
TEST(lstsq_weighted) {
  // case 0
  chk_vec("lstsq_weighted#0", scrub::math::lstsq_weighted(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), Vec{2.1000000000000001, 3.8999999999999999, 6.2000000000000002, 7.7999999999999998}, Vec{1.0, 2.0, 2.0, 1.0}), Vec{0.084848484848487227, 1.972727272727272}, 1e-09);
  // case 1
  chk_vec("lstsq_weighted#1", scrub::math::lstsq_weighted(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), Vec{2.1000000000000001, 3.8999999999999999, 6.2000000000000002, 7.7999999999999998}, Vec{1.0, 0.0, 0.0, 1.0}), Vec{0.19999999999999937, 1.8999999999999997}, 1e-09);
  // case 2
  CHECK(invalid_vec(scrub::math::lstsq_weighted(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0}), Vec{2.1000000000000001, 3.8999999999999999, 6.2000000000000002, 7.7999999999999998}, Vec{1.0, -1.0, 1.0, 1.0})));
}
TEST(null_space) {
  // case 0
  chk_mat("null_space#0", scrub::math::null_space(mk(2, 2, {1.0, 2.0, 2.0, 4.0}), 0.0), 2, 1, {0.89442719099991597, -0.44721359549995798}, 1e-09);
  // case 1
  chk_mat("null_space#1", scrub::math::null_space(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0.0), 3, 1, {-0.40824829046386268, 0.81649658092772603, -0.40824829046386324}, 1e-09);
  // case 2
  chk_mat("null_space#2", scrub::math::null_space(mk(2, 3, {1.0, 1.0, 0.0, 0.0, 1.0, 1.0}), 0.0), 3, 1, {0.57735026918962584, -0.57735026918962584, 0.57735026918962562}, 1e-09);
  // case 3
  chk_mat("null_space#3", scrub::math::null_space(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), 0.0), 3, 0, {}, 1e-09);
}
TEST(column_space) {
  // case 0
  chk_mat("column_space#0", scrub::math::column_space(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0.0), 3, 2, {0.21483723836839674, -0.88723068834637087, 0.52058738946473715, -0.24964395298829717, 0.82633754056107811, 0.3879427823697742}, 1e-09);
  // case 1
  chk_mat("column_space#1", scrub::math::column_space(mk(2, 2, {1.0, 2.0, 2.0, 4.0}), 0.0), 2, 1, {0.44721359549995787, 0.89442719099991574}, 1e-09);
  // case 2
  chk_mat("column_space#2", scrub::math::column_space(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0.0), 2, 2, {0.38631770311861147, -0.92236578007705849, 0.92236578007705849, 0.38631770311861147}, 1e-09);
}
TEST(row_space) {
  // case 0
  chk_mat("row_space#0", scrub::math::row_space(mk(3, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0}), 0.0), 3, 2, {0.47967117787777147, 0.77669099032155953, 0.57236779397206228, 0.075686470104558146, 0.66506441006635308, -0.62531805011244235}, 1e-09);
  // case 1
  chk_mat("row_space#1", scrub::math::row_space(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 0.0), 3, 2, {0.42866713354862618, 0.80596390858929778, 0.56630691884803519, 0.11238241409659352, 0.7039467041474442, -0.5811990803961099}, 1e-09);
}
TEST(polar) {
  // case 0
  { auto t_ = scrub::math::polar(mk(2, 2, {1.0, 2.0, 3.0, 4.0}));
    chk_mat("polar#0.0", std::get<0>(t_), 2, 2, {-0.51449575542752657, 0.85749292571254432, 0.85749292571254432, 0.51449575542752657}, 1e-09);
    chk_mat("polar#0.1", std::get<1>(t_), 2, 2, {2.0579830217101063, 2.4009801919951244, 2.4009801919951244, 3.7729688731351945}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::polar(mk(2, 2, {2.0, 0.0, 0.0, 3.0}));
    chk_mat("polar#1.0", std::get<0>(t_), 2, 2, {1.0, 0.0, 0.0, 1.0}, 1e-09);
    chk_mat("polar#1.1", std::get<1>(t_), 2, 2, {2.0, 0.0, 0.0, 3.0}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::polar(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0}));
    chk_mat("polar#2.0", std::get<0>(t_), 3, 2, {-0.57779182682497798, 0.70674602099169082, 0.11511669510440316, 0.56575743905102394, 0.80802521703378405, 0.42476885711035717}, 1e-09);
    chk_mat("polar#2.1", std::get<1>(t_), 2, 2, {2.0765172144851811, 3.1125674704248092, 3.1125674704248092, 8.2043844218840292}, 1e-09);
  }
}
TEST(mat_orthonormalize) {
  // case 0
  chk_mat("mat_orthonormalize#0", scrub::math::mat_orthonormalize(mk(3, 2, {1.0, 1.0, 1.0, 0.0, 0.0, 1.0}), 9.9999999999999998e-13), 3, 2, {0.70710678118654746, 0.40824829046386307, 0.70710678118654746, -0.40824829046386307, 0.0, 0.81649658092772615}, 1e-09);
  // case 1
  chk_mat("mat_orthonormalize#1", scrub::math::mat_orthonormalize(mk(3, 3, {1.0, 2.0, 0.0, 1.0, 2.0, 1.0, 0.0, 0.0, 1.0}), 9.9999999999999998e-13), 3, 2, {0.70710678118654746, -0.40824829046386307, 0.70710678118654746, 0.40824829046386307, 0.0, 0.81649658092772615}, 1e-09);
  // case 2
  chk_mat("mat_orthonormalize#2", scrub::math::mat_orthonormalize(mk(3, 3, {2.0, -1.0, 0.0, 1.0, 3.0, 4.0, 0.0, 5.0, -2.0}), 9.9999999999999998e-13), 3, 3, {0.89442719099991586, -0.23732222626728364, -0.37904902178945166, 0.44721359549995793, 0.47464445253456727, 0.75809804357890342, 0.0, 0.84757937952601303, -0.53066863050523239}, 1e-09);
  // case 3
  CHECK(invalid_mat(scrub::math::mat_orthonormalize(mk(2, 2, {NaN, 1.0, 1.0, 1.0}), 9.9999999999999998e-13)));
}
TEST(mat_expm) {
  // case 0
  chk_mat("mat_expm#0", scrub::math::mat_expm(mk(2, 2, {0.0, 1.0, -1.0, 0.0})), 2, 2, {0.54030230586813965, 0.84147098480789662, -0.8414709848078965, 0.54030230586813965}, 1e-09);
  // case 1
  chk_mat("mat_expm#1", scrub::math::mat_expm(mk(2, 2, {0.0, 1.0, 0.0, 0.0})), 2, 2, {1.0, 1.0, 0.0, 1.0}, 1e-09);
  // case 2
  chk_mat("mat_expm#2", scrub::math::mat_expm(mk(2, 2, {0.0, 0.0, 0.0, 0.0})), 2, 2, {1.0, 0.0, 0.0, 1.0}, 1e-09);
  // case 3
  chk_mat("mat_expm#3", scrub::math::mat_expm(mk(2, 2, {1.0, 2.0, 3.0, 4.0})), 2, 2, {51.968956198707545, 74.736564567006923, 112.10484685051041, 164.07380304921799}, 1e-09);
  // case 4
  chk_mat("mat_expm#4", scrub::math::mat_expm(mk(2, 2, {10.0, 5.0, -3.0, 2.0})), 2, 2, {2518.9631574172936, 2370.5499983147179, -1422.3299989888301, -1273.9168398862537}, 1e-09);
  // case 5
  chk_mat("mat_expm#5", scrub::math::mat_expm(mk(2, 2, {-80.0, 40.0, 40.0, -80.0})), 2, 2, {2.1241771276457879e-18, 2.1241771276457914e-18, 2.1241771276457883e-18, 2.1241771276457917e-18}, 1e-09);
  // case 6
  chk_mat("mat_expm#6", scrub::math::mat_expm(mk(1, 1, {1.0})), 1, 1, {2.7182818284590451}, 1e-09);
  // case 7
  CHECK(invalid_mat(scrub::math::mat_expm(mk(2, 2, {NaN, 0.0, 0.0, 1.0}))));
  // case 8
  chk_mat("mat_expm#8", scrub::math::mat_expm(scaled_of(rand_mat(2, 6, 6), 3.0)), 6, 6, {1.4186662036446533, 2.0815215114611956, 0.082011502382996995, 0.66379913054870399, 0.8959915341543373, 2.1403596234794899, 2.6818504847668514, 5.195712078992976, 0.19535643749474985, 2.430239778102695, 1.6868363449172024, 5.5788001460848502, -0.13678369818614702, -0.17986849409855266, 0.81944281995807366, -0.49910982443137236, 0.084516859421946727, -0.57208354756686097, -0.96735773335709818, -1.6421736875988, -0.62544883183382027, 0.080564418901767687, -0.94565386617642067, -0.61769559869907931, 0.87876552051138235, 0.91324353556889071, 0.63635058017697566, -0.79312016796708373, 1.5795027724228863, -0.22624144381985886, 1.8219636302173101, 3.5503002825888994, 0.15048403393490031, 2.1908711133927556, 0.28664738201039358, 4.980816855911657}, 1e-09);
}
TEST(mat_sqrtm) {
  // case 0
  chk_mat("mat_sqrtm#0", scrub::math::mat_sqrtm(mk(2, 2, {4.0, 0.0, 0.0, 9.0})), 2, 2, {2.0, 0.0, 0.0, 3.0}, 1e-09);
  // case 1
  chk_mat("mat_sqrtm#1", scrub::math::mat_sqrtm(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 3, 3, {1.9185999786010615, 0.2804534977062329, 0.49022439528886985, 0.28045349770623279, 1.7088290810184263, -0.035341300061798676, 0.49022439528886974, -0.035341300061798683, 2.1813828262763986}, 1e-09);
  // case 2
  chk_mat("mat_sqrtm#2", scrub::math::mat_sqrtm(mk(2, 2, {5.0, 2.0, 1.0, 4.0})), 2, 2, {2.2103434310450778, 0.47829262347620061, 0.23914631173810028, 1.9711971193069775}, 1e-09);
  // case 3
  chk_mat("mat_sqrtm#3", scrub::math::mat_sqrtm(mk(2, 2, {1.0, 1.0, 1.0, 1.0})), 2, 2, {0.70710678118654746, 0.70710678118654746, 0.70710678118654746, 0.70710678118654746}, 1e-09);
  // case 4
  CHECK(invalid_mat(scrub::math::mat_sqrtm(mk(2, 2, {1.0, 2.0, 2.0, 1.0}))));
  // case 5
  CHECK(invalid_mat(scrub::math::mat_sqrtm(mk(2, 2, {-1.0, 0.0, 0.0, -1.0}))));
  // case 6
  CHECK((scrub::math::mat_sqrtm(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
  // case 7
  chk_mat("mat_sqrtm#7", scrub::math::mat_sqrtm(spd_of(rand_mat(4, 6, 6))), 6, 6, {1.1287985551330835, -0.041318903122491202, -0.034338520668591471, 0.12399958997585196, -0.0034673677536825485, 0.067369676606153964, -0.041318903122491306, 1.1704789429425095, -0.05644966486457563, -0.12740893410267365, 0.036096844015498973, 0.0063693983960620452, -0.034338520668591492, -0.056449664864575602, 1.2241453577682564, -0.031987587174824916, 0.026457608104153516, 0.042113815503500796, 0.12399958997585185, -0.12740893410267368, -0.031987587174824882, 1.2337008837997023, -0.11210983495184709, -0.046232702241200498, -0.0034673677536826769, 0.036096844015499015, 0.026457608104153565, -0.11210983495184719, 1.1660383938573702, 0.093088787282498336, 0.067369676606153839, 0.0063693983960621831, 0.042113815503500948, -0.046232702241200477, 0.093088787282498309, 1.2575631394863047}, 1e-08);
}
TEST(mat_logm) {
  // case 0
  chk_mat("mat_logm#0", scrub::math::mat_logm(mk(2, 2, {2.0, 0.0, 0.0, 5.0})), 2, 2, {0.69314718055994529, 0.0, 0.0, 1.6094379124341003}, 1e-09);
  // case 1
  chk_mat("mat_logm#1", scrub::math::mat_logm(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 3, 3, {1.2156466927832534, 0.32385211747849613, 0.49535751849859766, 0.3238521174784959, 1.0441412917631534, -0.076173358229197699, 0.49535751849859738, -0.076173358229197685, 1.5014121311471533}, 1e-09);
  // case 2
  chk_mat("mat_logm#2", scrub::math::mat_logm(mk(2, 2, {2.0, 1.0, 0.5, 3.0})), 2, 2, {0.6437435629862357, 0.41726096626595383, 0.20863048313297688, 1.0610045292521895}, 1e-08);
  // case 3
  chk_mat("mat_logm#3", scrub::math::mat_logm(mk(3, 3, {1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0})), 3, 3, {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0}, 1e-09);
  // case 4
  CHECK(invalid_mat(scrub::math::mat_logm(mk(2, 2, {1.0, 2.0, 2.0, 1.0}))));
  // case 5
  CHECK(invalid_mat(scrub::math::mat_logm(mk(2, 2, {-1.0, 0.0, 0.0, 2.0}))));
  // case 6
  chk_mat("mat_logm#6", scrub::math::mat_logm(spd_of(rand_mat(7, 6, 6))), 6, 6, {0.28407086151374905, 0.19678818212083601, -0.21636670996498322, -0.12874296994539158, -0.01620203804115224, 0.10150123033138787, 0.19678818212083607, 0.31873854802412094, -0.053804563143438337, -0.14958027377899252, -0.084553856582717191, 0.058171506446182464, -0.21636670996498336, -0.053804563143438101, 0.57464194143144776, 0.047098843321542787, 0.22649809301111729, -0.11303648650404391, -0.12874296994539156, -0.14958027377899244, 0.04709884332154271, 0.32565095510000225, -0.01637103606068056, -0.18868979075053841, -0.016202038041152281, -0.084553856582717218, 0.22649809301111723, -0.016371036060680574, 0.41643436644748361, -0.19913120349461774, 0.1015012303313879, 0.058171506446182505, -0.11303648650404388, -0.18868979075053818, -0.19913120349461791, 0.35099328491203269}, 1e-08);
}
TEST(matrix_sign) {
  // case 0
  chk_mat("matrix_sign#0", scrub::math::matrix_sign(mk(2, 2, {2.0, 1.0, 0.0, -3.0})), 2, 2, {1.0, 0.40000000000000002, 0.0, -1.0}, 1e-09);
  // case 1
  chk_mat("matrix_sign#1", scrub::math::matrix_sign(mk(3, 3, {4.0, 1.0, 2.0, 1.0, 3.0, 0.0, 2.0, 0.0, 5.0})), 3, 3, {0.99999999999999944, -1.3034326284300078e-16, 2.1192905482758277e-17, -1.3034326284300078e-16, 0.99999999999999967, -1.2957077322267623e-16, 2.1192905482758277e-17, -1.2957077322267623e-16, 1.0000000000000002}, 1e-09);
  // case 2
  CHECK(invalid_mat(scrub::math::matrix_sign(mk(2, 2, {0.0, 1.0, -1.0, 0.0}))));
}
TEST(mahalanobis) {
  // case 0
  chk("mahalanobis#0", scrub::math::mahalanobis(Vec{1.0, 2.0, 3.0}, Vec{0.0, 0.0, 0.0}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), 2.3275143038541501, 1e-09);
  // case 1
  chk("mahalanobis#1", scrub::math::mahalanobis(Vec{0.5, -1.0}, Vec{0.0, 0.0}, mk(2, 2, {1.0, 0.5, 0.5, 2.0})), 1.0690449676496976, 1e-09);
  // case 2
  CHECK_NAN(scrub::math::mahalanobis(Vec{1.0, 2.0}, Vec{0.0, 0.0, 0.0}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})));
  // case 3
  CHECK_NAN(scrub::math::mahalanobis(Vec{1.0, 2.0}, Vec{0.0, 0.0}, mk(2, 2, {1.0, 2.0, 2.0, 1.0})));
}
TEST(mahalanobis_sq) {
  // case 0
  chk("mahalanobis_sq#0", scrub::math::mahalanobis_sq(Vec{1.0, 2.0, 3.0}, Vec{0.0, 0.0, 0.0}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), 5.4173228346456694, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::mahalanobis_sq(Vec{1.0, 2.0}, Vec{0.0, 0.0, 0.0}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})));
}
TEST(gram_matrix) {
  // case 0
  chk_mat("gram_matrix#0", scrub::math::gram_matrix(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 3, 3, {17.0, 22.0, 27.0, 22.0, 29.0, 36.0, 27.0, 36.0, 45.0}, 1e-09);
  // case 1
  chk_mat("gram_matrix#1", scrub::math::gram_matrix(mk(3, 2, {1.0, 4.0, 2.0, 5.0, 3.0, 6.0})), 2, 2, {14.0, 32.0, 32.0, 77.0}, 1e-09);
  // case 2
  CHECK((scrub::math::gram_matrix(Matrix{})).empty());
}
TEST(hat_matrix) {
  // case 0
  chk_mat("hat_matrix#0", scrub::math::hat_matrix(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0})), 4, 4, {0.70000000000000007, 0.40000000000000002, 0.099999999999999964, -0.20000000000000007, 0.40000000000000013, 0.30000000000000004, 0.19999999999999993, 0.099999999999999867, 0.1000000000000002, 0.20000000000000007, 0.29999999999999993, 0.3999999999999998, -0.19999999999999973, 0.10000000000000009, 0.39999999999999991, 0.69999999999999973}, 1e-09);
  // case 1
  chk_mat("hat_matrix#1", scrub::math::hat_matrix(mk(3, 2, {1.0, 1.0, 1.0, 1.0, 1.0, 1.0})), 3, 3, {0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332, 0.3333333333333332}, 1e-09);
  // case 2
  CHECK((scrub::math::hat_matrix(Matrix{})).empty());
  // case 3
  chk_mat("hat_matrix#3", scrub::math::hat_matrix(rand_mat(32, 12, 4)), 12, 12, {0.27743212146292839, -0.066617058128077347, -0.0072671970224982329, -0.11606583959849361, 0.12923008290502572, 0.030678997107236778, -0.13367993636651404, -0.12374875764903567, 0.21167855884904196, 0.15867960415872473, 0.24642776096469599, 0.031020150086192039, -0.066617058128077306, 0.34492276529306609, 0.18882705697496666, 0.034944285889759924, -0.20365406164109109, -0.1759386631891208, -0.13095902341465496, 0.09456945072558276, -0.082867253598679885, -0.098701502090354346, 0.18363798252611085, -0.18916010300206335, -0.007267197022497977, 0.18882705697496655, 0.47219254131880856, 0.023839855113760706, -0.049687079295774816, 0.3243517637729188, 0.025239953406638756, 0.040837003280321478, 0.0073933474513201243, -0.021291927390776278, 0.11950617571537971, -0.29695557674904549, -0.11606583959849358, 0.034944285889759931, 0.023839855113760796, 0.04966492163498596, -0.064030829276890883, 0.0010595122602078564, 0.063618122199991176, 0.049511713586201468, -0.083134495248442797, -0.061100461550121679, -0.099796947238257452, -0.027088926991398588, 0.12923008290502572, -0.20365406164109115, -0.049687079295774941, -0.06403082927689091, 0.55905227846592942, 0.24606629138092828, -0.2365344886950855, 0.079609321314599871, -0.09755751402944364, -0.16077459150377482, 0.049120526093575187, 0.14544790226640353, 0.030678997107236924, -0.17593866318912085, 0.3243517637729188, 0.0010595122602077972, 0.24606629138092828, 0.59207738029613488, 0.14307727763149961, -0.010424918540469624, 0.03040094776462202, 0.012504748507202484, -0.097937218172892873, -0.11233993778726427, -0.13367993636651404, -0.13095902341465496, 0.025239953406638885, 0.063618122199991176, -0.23653448869508542, 0.14307727763149974, 0.3712230106720526, -0.090191732035704575, 0.073355480086832139, 0.14422534754516592, -0.28662937283786244, -0.028617829193093552, -0.12374875764903567, 0.094569450725582788, 0.040837003280321589, 0.049511713586201475, 0.079609321314599898, -0.010424918540469596, -0.090191732035704672, 0.14108626893425552, -0.19350615211866018, -0.197538947552968, -0.034959195729901499, -0.023139650700830357, 0.21167855884904196, -0.082867253598679941, 0.0073933474513199742, -0.083134495248442797, -0.09755751402944364, 0.030400947764621981, 0.073355480086832195, -0.19350615211866015, 0.28517234282443499, 0.27429492082483786, 0.12891142177823217, -0.0092236673829936989, 0.1586796041587247, -0.098701502090354401, -0.021291927390776413, -0.061100461550121693, -0.16077459150377479, 0.012504748507202483, 0.144225347545166, -0.19753894755296797, 0.27429492082483786, 0.2831752258474925, 0.053047533314430358, -0.00017995793556207398, 0.24642776096469593, 0.18363798252611083, 0.11950617571537954, -0.099796947238257452, 0.049120526093575159, -0.097937218172893026, -0.28662937283786244, -0.03495919572990152, 0.1289114217782322, 0.053047533314430385, 0.40858446234831486, -0.090206594997460671, 0.03102015008619198, -0.18916010300206332, -0.2969555767490456, -0.027088926991398581, 0.1454479022664035, -0.11233993778726431, -0.028617829193093556, -0.023139650700830336, -0.0092236673829937076, -0.00017995793556211705, -0.090206594997460698, 0.21541668090159682}, 1e-08);
}
TEST(leverage) {
  // case 0
  chk_vec("leverage#0", scrub::math::leverage(mk(4, 2, {1.0, 1.0, 1.0, 2.0, 1.0, 3.0, 1.0, 4.0})), Vec{0.70000000000000007, 0.30000000000000004, 0.29999999999999993, 0.69999999999999973}, 1e-09);
  // case 1
  chk_vec("leverage#1", scrub::math::leverage(mk(3, 2, {1.0, 0.0, 1.0, 0.0, 1.0, 10.0})), Vec{0.5, 0.5, 1.0000000000000002}, 1e-09);
}
TEST(pca) {
  // case 0
  { auto t_ = scrub::math::pca(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 2);
    chk_mat("pca#0.0", std::get<0>(t_), 5, 2, {0.46868128754338806, 0.13855166085060944, -2.2288560634048764, -0.29800575716640509, 0.58443442189923689, 0.14548747246955204, -0.050994742096183605, 0.65061464425158144, 1.2267350960584358, -0.63664802040533797}, 1e-09);
    chk_mat("pca#0.1", std::get<1>(t_), 2, 3, {0.71754656939866934, 0.68606685150079327, 0.12016320574947133, -0.22968726106436399, 0.070205088867159607, 0.97072911133946393}, 1e-09);
    chk_vec("pca#0.2", std::get<2>(t_), Vec{0.86062922624677796, 0.11714661397688486}, 1e-09);
  }
  // case 1
  { auto t_ = scrub::math::pca(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 3);
    chk_mat("pca#1.0", std::get<0>(t_), 5, 3, {0.46868128754338806, 0.13855166085060944, -0.23651910701296383, -2.2288560634048764, -0.29800575716640509, 0.013900263270852427, 0.58443442189923689, 0.14548747246955204, 0.34361286625172671, -0.050994742096183605, 0.65061464425158144, -0.070000864022752504, 1.2267350960584358, -0.63664802040533797, -0.050993158486861978}, 1e-09);
    chk_mat("pca#1.1", std::get<1>(t_), 3, 3, {0.71754656939866934, 0.68606685150079327, 0.12016320574947133, -0.22968726106436399, 0.070205088867159607, 0.97072911133946393, -0.65754899653862409, 0.72414330126636128, -0.20795623669922786}, 1e-09);
    chk_vec("pca#1.2", std::get<2>(t_), Vec{0.86062922624677796, 0.11714661397688486, 0.022224159776337321}, 1e-09);
  }
  // case 2
  { auto t_ = scrub::math::pca(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 1);
    chk_mat("pca#2.0", std::get<0>(t_), 5, 1, {0.468681287543388, -2.2288560634048764, 0.58443442189923689, -0.050994742096183605, 1.2267350960584358}, 1e-09);
    chk_mat("pca#2.1", std::get<1>(t_), 1, 3, {0.71754656939866934, 0.68606685150079327, 0.12016320574947133}, 1e-09);
    chk_vec("pca#2.2", std::get<2>(t_), Vec{0.86062922624677796}, 1e-09);
  }
  // case 3
  { auto t_ = scrub::math::pca(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 0);
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
    CHECK((std::get<2>(t_)).empty());
  }
  // case 4
  { auto t_ = scrub::math::pca(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 4);
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
    CHECK((std::get<2>(t_)).empty());
  }
  // case 5
  { auto t_ = scrub::math::pca(mk(1, 2, {1.0, 2.0}), 1);
    CHECK((std::get<0>(t_)).empty());
    CHECK((std::get<1>(t_)).empty());
    CHECK((std::get<2>(t_)).empty());
  }
  // case 6
  { auto t_ = scrub::math::pca(mk(3, 2, {NaN, 2.0, 1.0, 3.0, 2.0, 5.0}), 1);
    CHECK(invalid_mat(std::get<0>(t_)));
    CHECK(invalid_mat(std::get<1>(t_)));
    CHECK(invalid_vec(std::get<2>(t_)));
  }
  // case 7
  { auto t_ = scrub::math::pca(rand_mat(31, 20, 5), 3);
    chk_mat("pca#7.0", std::get<0>(t_), 20, 3, {-0.59727592047506672, 0.022445624124123587, -0.018269536973015251, -0.20212984188281274, 0.65997285183944465, -0.43544691161321464, -0.035718322543364683, 0.092581473534274622, -0.056332357034388457, -0.0011917017248049809, -0.043741186774998941, -0.29343951957304371, -0.15468370211359989, -0.04699112024064997, -0.44109539130237357, -0.28184263091753542, -0.19079077170912478, 0.20882195563772696, 0.13631409055979046, 0.28695993400863584, 0.35954978914545327, -0.016628341837205303, -0.27485931953710735, 0.23249603604179264, 0.57458678870178725, -0.29392510434521668, -0.054672119949165425, 0.29937050618138705, 0.10126265525849552, -0.20934904505340787, -0.24927067596627159, 0.45027994762946705, 0.66903659016484163, 0.50624293277664212, 0.45013224573725508, 0.12017353143870078, 0.36452743983098473, -0.24581454712598463, -0.18898147854706587, 0.32118592044642807, -0.61496115434884868, 0.22961435649948089, -0.33377057345326139, -0.16682517019661794, 0.15360612105279201, -0.12215650671061179, 0.46615310472517801, -0.45506751901639808, 0.09560607633860882, -0.41739827924250555, -0.54029987947150782, -0.3564628370350047, -0.22924961570984626, 0.19615504223510524, 0.62325695919288182, 0.2613594338721329, 0.38130647332753603, -0.56995965936897108, -0.26659100149810622, 0.14219386299015097}, 1e-08);
    chk_mat("pca#7.1", std::get<1>(t_), 3, 5, {-0.37760973106711931, -0.54174992660268961, 0.037994819055210495, 0.57165056743421239, 0.48547907319111305, 0.10885384480057356, -0.27370576105524852, 0.87577788728173855, 0.073096448216965926, -0.37537447734721857, -0.42420369193352742, 0.72102486446168346, 0.18091148630585091, 0.50076305952348699, -0.12915790690956766}, 1e-08);
    chk_vec("pca#7.2", std::get<2>(t_), Vec{0.27648292495060273, 0.24558081194243919, 0.22653481121434296}, 1e-08);
  }
}
TEST(ridge_solve) {
  // case 0
  chk_vec("ridge_solve#0", scrub::math::ridge_solve(mk(6, 3, {1.0, 2.0, 0.5, 1.0, 3.5, 0.10000000000000001, 1.0, 1.0, 0.90000000000000002, 1.0, 4.2000000000000002, 0.40000000000000002, 1.0, 2.7999999999999998, 0.80000000000000004, 1.0, 0.5, 0.29999999999999999}), Vec{1.0, 2.0, 1.5, 3.1000000000000001, 2.3999999999999999, 0.90000000000000002}, 0.5), Vec{0.27390528447767903, 0.54647300138895494, 0.48966454381657221}, 1e-09);
  // case 1
  chk_vec("ridge_solve#1", scrub::math::ridge_solve(mk(6, 3, {1.0, 2.0, 0.5, 1.0, 3.5, 0.10000000000000001, 1.0, 1.0, 0.90000000000000002, 1.0, 4.2000000000000002, 0.40000000000000002, 1.0, 2.7999999999999998, 0.80000000000000004, 1.0, 0.5, 0.29999999999999999}), Vec{1.0, 2.0, 1.5, 3.1000000000000001, 2.3999999999999999, 0.90000000000000002}, 0.0), Vec{0.034275838445490564, 0.56950456201538302, 0.90709370037056603}, 1e-09);
  // case 2
  chk_vec("ridge_solve#2", scrub::math::ridge_solve(mk(6, 3, {1.0, 2.0, 0.5, 1.0, 3.5, 0.10000000000000001, 1.0, 1.0, 0.90000000000000002, 1.0, 4.2000000000000002, 0.40000000000000002, 1.0, 2.7999999999999998, 0.80000000000000004, 1.0, 0.5, 0.29999999999999999}), Vec{1.0, 2.0, 1.5, 3.1000000000000001, 2.3999999999999999, 0.90000000000000002}, 100.0), Vec{0.074573455311838704, 0.2056281620731063, 0.038806489307203332}, 1e-09);
  // case 3
  chk_vec("ridge_solve#3", scrub::math::ridge_solve(mk(3, 2, {1.0, 1.0, 2.0, 2.0, 3.0, 3.0}), Vec{1.0, 2.0, 3.0}, 1.0), Vec{0.4827586206896553, 0.48275862068965503}, 1e-09);
  // case 4
  CHECK((scrub::math::ridge_solve(mk(6, 3, {1.0, 2.0, 0.5, 1.0, 3.5, 0.10000000000000001, 1.0, 1.0, 0.90000000000000002, 1.0, 4.2000000000000002, 0.40000000000000002, 1.0, 2.7999999999999998, 0.80000000000000004, 1.0, 0.5, 0.29999999999999999}), Vec{1.0, 2.0, 1.5, 3.1000000000000001, 2.3999999999999999, 0.90000000000000002}, -1.0)).empty());
  // case 5
  CHECK((scrub::math::ridge_solve(mk(6, 3, {1.0, 2.0, 0.5, 1.0, 3.5, 0.10000000000000001, 1.0, 1.0, 0.90000000000000002, 1.0, 4.2000000000000002, 0.40000000000000002, 1.0, 2.7999999999999998, 0.80000000000000004, 1.0, 0.5, 0.29999999999999999}), Vec{1.0, 2.0}, 1.0)).empty());
}
TEST(mat_center) {
  // case 0
  chk_mat("mat_center#0", scrub::math::mat_center(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0})), 2, 3, {-1.5, -1.5, -1.5, 1.5, 1.5, 1.5}, 1e-09);
  // case 1
  chk_mat("mat_center#1", scrub::math::mat_center(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999})), 5, 3, {0.45999999999999996, 0.16000000000000014, 0.23999999999999999, -1.54, -1.5399999999999998, -0.56000000000000005, 0.16000000000000014, 0.66000000000000014, 0.14000000000000001, -0.14000000000000012, -0.039999999999999591, 0.6399999999999999, 1.0600000000000001, 0.76000000000000023, -0.46000000000000002}, 1e-09);
  // case 2
  chk_mat("mat_center#2", scrub::math::mat_center(mk(3, 2, {1.0, NaN, 3.0, 2.0, 5.0, 4.0})), 3, 2, {-2.0, NaN, 0.0, -1.0, 2.0, 1.0}, 1e-09);
}
TEST(mat_standardize) {
  // case 0
  chk_mat("mat_standardize#0", scrub::math::mat_standardize(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}), 1), 2, 3, {-0.70710678118654757, -0.70710678118654757, -0.70710678118654757, 0.70710678118654757, 0.70710678118654757, 0.70710678118654757}, 1e-09);
  // case 1
  chk_mat("mat_standardize#1", scrub::math::mat_standardize(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 1), 5, 3, {0.47495931819953052, 0.17323891978832473, 0.47714566349252641, -1.590081195711472, -1.6674246029626238, -1.1133398814825619, 0.16520324111288034, 0.71461054412683911, 0.27833497037064048, -0.14455283597377031, -0.043309729947080704, 1.2723884359800703, 1.0944714723728313, 0.82288486899454205, -0.91452918836067576}, 1e-09);
  // case 2
  chk_mat("mat_standardize#2", scrub::math::mat_standardize(mk(5, 3, {2.5, 2.3999999999999999, 1.0, 0.5, 0.69999999999999996, 0.20000000000000001, 2.2000000000000002, 2.8999999999999999, 0.90000000000000002, 1.8999999999999999, 2.2000000000000002, 1.3999999999999999, 3.1000000000000001, 3.0, 0.29999999999999999}), 0), 5, 3, {0.53102066102055168, 0.19368700049766377, 0.53346506936926452, -1.7777648216774993, -1.864237379790012, -1.2447518285282839, 0.18470283861584424, 0.7989588770528625, 0.31118795713207098, -0.16161498378886371, -0.048421750124415408, 1.4225735183180384, 1.223656305829967, 0.92001325236390241, -1.0224747162910903}, 1e-09);
  // case 3
  chk_mat("mat_standardize#3", scrub::math::mat_standardize(mk(3, 2, {1.0, 5.0, 2.0, 5.0, 3.0, 5.0}), 1), 3, 2, {-1.0, NaN, 0.0, NaN, 1.0, NaN}, 1e-09);
}
TEST(portfolio_variance) {
  // case 0
  chk("portfolio_variance#0", scrub::math::portfolio_variance(Vec{0.5, 0.29999999999999999, 0.20000000000000001}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), 2.1180000000000003, 1e-09);
  // case 1
  CHECK_NAN(scrub::math::portfolio_variance(Vec{0.5, 0.5}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})));
}
TEST(min_variance_weights) {
  // case 0
  chk_vec("min_variance_weights#0", scrub::math::min_variance_weights(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), Vec{0.096774193548387108, 0.31182795698924726, 0.59139784946236551}, 1e-09);
  // case 1
  chk_vec("min_variance_weights#1", scrub::math::min_variance_weights(mk(2, 2, {0.040000000000000001, 0.0, 0.0, 0.089999999999999997})), Vec{0.69230769230769229, 0.30769230769230765}, 1e-09);
  // case 2
  CHECK(invalid_vec(scrub::math::min_variance_weights(mk(2, 2, {1.0, 1.0, 1.0, 1.0}))));
}
TEST(risk_contributions) {
  // case 0
  chk_vec("risk_contributions#0", scrub::math::risk_contributions(Vec{0.5, 0.29999999999999999, 0.20000000000000001}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), Vec{0.9344927373230556, 0.40815344556609923, 0.11268883008895672}, 1e-09);
  // case 1
  CHECK(invalid_vec(scrub::math::risk_contributions(Vec{0.0, 0.0, 0.0}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}))));
  // case 2
  CHECK((scrub::math::risk_contributions(Vec{0.5, 0.5}, mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}))).empty());
}
TEST(covariance_shrunk) {
  // case 0
  chk_mat("covariance_shrunk#0", scrub::math::covariance_shrunk(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}), 0.29999999999999999), 3, 3, {3.6999999999999997, 1.3999999999999999, 0.41999999999999998, 1.3999999999999999, 2.9999999999999996, 0.27999999999999997, 0.41999999999999998, 0.27999999999999997, 2.2999999999999998}, 1e-09);
  // case 1
  chk_mat("covariance_shrunk#1", scrub::math::covariance_shrunk(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}), 0.0), 3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}, 1e-09);
  // case 2
  chk_mat("covariance_shrunk#2", scrub::math::covariance_shrunk(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}), 1.0), 3, 3, {3.0, 0.0, 0.0, 0.0, 3.0, 0.0, 0.0, 0.0, 3.0}, 1e-09);
  // case 3
  CHECK(invalid_mat(scrub::math::covariance_shrunk(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0}), 1.5)));
}
TEST(whitening_matrix) {
  // case 0
  chk_mat("whitening_matrix#0", scrub::math::whitening_matrix(mk(2, 2, {4.0, 2.0, 2.0, 3.0})), 2, 2, {0.57921991783809046, -0.19875685341551341, -0.19875685341551336, 0.67859834454584711}, 1e-09);
  // case 1
  chk_mat("whitening_matrix#1", scrub::math::whitening_matrix(mk(3, 3, {4.0, 2.0, 0.59999999999999998, 2.0, 3.0, 0.40000000000000002, 0.59999999999999998, 0.40000000000000002, 2.0})), 3, 3, {0.584594138449539, -0.19625834124543645, -0.054170624138582188, -0.19625834124543645, 0.67978151017535193, -0.026307753102703224, -0.054170624138582181, -0.026307753102703234, 0.72201650175686627}, 1e-09);
  // case 2
  CHECK(invalid_mat(scrub::math::whitening_matrix(mk(2, 2, {1.0, 2.0, 2.0, 1.0}))));
  // case 3
  CHECK((scrub::math::whitening_matrix(mk(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0}))).empty());
}

// ---------------------------------------------------------------------------------------------------------------
// Hand written tests: reconstruction, orthogonality, ill-conditioning, size guards, the eigenvalues() API used by polynomial.hpp
// ---------------------------------------------------------------------------------------------------------------
#include <complex>

namespace {
Matrix ident(long n) { return Matrix::identity(n); }
Matrix outer_sum(long m, long n, long rank, unsigned long seed) {
  Matrix a(m, n, 0.0);
  for (long t = 0; t < rank; ++t) {
    const Matrix u = rand_mat(seed + 2 * t, m, 1), v = rand_mat(seed + 2 * t + 1, 1, n);
    a = scrub::math::mat_add(a, mm(u, v));
  }
  return a;
}
}  // namespace

TEST(eigenvalues_pair_api) {
  using namespace scrub::math;
  auto p = eigenvalues(mk(3, 3, {0, 0, 6, 1, 0, -11, 0, 1, 6}));
  chk_vec("eigenvalues.re", p.first, Vec{1, 2, 3}, 1e-9);
  chk_vec("eigenvalues.im", p.second, Vec{0, 0, 0}, 1e-9);
  auto q = eigenvalues(mk(2, 2, {0, -1, 1, 0}));
  chk_vec("rot.re", q.first, Vec{0, 0}, 1e-12);
  chk_vec("rot.im", q.second, Vec{-1, 1}, 1e-12);
  auto s = eigenvalues(mk(1, 1, {-4.5}));
  chk_vec("1x1.re", s.first, Vec{-4.5}, 1e-15);
  CHECK(eigenvalues(mk(2, 3, {1, 2, 3, 4, 5, 6})).first.empty());
  CHECK(eigenvalues(mk(2, 2, {1, NaN, 3, 4})).first.empty());
  CHECK(eigenvalues(mk(2, 2, {1, Inf, 3, 4})).second.empty());
  CHECK(eigenvalues(Matrix{}).first.empty());
  // zero and nilpotent matrices
  auto z = eigenvalues(Matrix(4, 4, 0.0));
  chk_vec("zero.re", z.first, Vec{0, 0, 0, 0}, 1e-15);
  Matrix shift(4, 4, 0.0);
  for (long i = 0; i + 1 < 4; ++i) shift(i, i + 1) = 1.0;
  chk_vec("shift.re", eigenvalues(shift).first, Vec{0, 0, 0, 0}, 1e-15);
  // cyclic permutation: fifth roots of unity
  Matrix cyc(5, 5, 0.0);
  for (long i = 0; i < 5; ++i) cyc(i, (i + 1) % 5) = 1.0;
  auto c = eigenvalues(cyc);
  CHECK(c.first.size() == 5);
  for (std::size_t i = 0; i < c.first.size(); ++i) {
    const std::complex<double> z5 = std::pow(std::complex<double>(c.first[i], c.second[i]), 5);
    chk("cyc |lambda|", std::abs(std::complex<double>(c.first[i], c.second[i])), 1.0, 1e-12);
    chk("cyc lambda^5 re", z5.real(), 1.0, 1e-10);
    chk("cyc lambda^5 im", z5.imag() + 1.0, 1.0, 1e-10);
  }
  // trace identities on a random non-symmetric matrix
  const Matrix a = rand_mat(77, 15, 15);
  auto e = eigenvalues(a);
  CHECK(e.first.size() == 15);
  double sre = 0.0, s2 = 0.0;
  for (std::size_t i = 0; i < e.first.size(); ++i) sre += e.first[i], s2 += e.first[i] * e.first[i] - e.second[i] * e.second[i];
  chk("sum eig = trace", sre, scrub::math::mat_trace(a), 1e-10);
  chk("sum eig^2 = trace(A^2)", s2, scrub::math::mat_trace(mm(a, a)), 1e-9);
  // companion of (x-1)...(x-6): classic sensitivity test
  auto r6 = eigenvalues(scrub::math::mat_companion(Vec{1, -21, 175, -735, 1624, -1764, 720}));
  chk_vec("roots 1..6", r6.first, Vec{1, 2, 3, 4, 5, 6}, 1e-8);
  // Jordan block: eigenvalue 3 with multiplicity 5 is only determined to about eps^(1/5)
  Matrix jb(5, 5, 0.0);
  for (long i = 0; i < 5; ++i) {
    jb(i, i) = 3.0;
    if (i < 4) jb(i, i + 1) = 1.0;
  }
  auto j = eigenvalues(jb);
  for (std::size_t i = 0; i < j.first.size(); ++i) CHECK(std::hypot(j.first[i] - 3.0, j.second[i]) < 1e-2);
}

TEST(qr_reconstruction) {
  using namespace scrub::math;
  const long shapes[][2] = {{12, 7}, {7, 12}, {1, 1}, {5, 5}, {8, 1}, {1, 8}, {30, 30}};
  unsigned long seed = 100;
  for (auto& sh : shapes) {
    const Matrix a = rand_mat(seed++, sh[0], sh[1]);
    auto [q, r] = qr(a);
    const long k = std::min(sh[0], sh[1]);
    CHECK(q.rows == sh[0] && q.cols == k && r.rows == k && r.cols == sh[1]);
    CHECK(maxdiff(mm(q, r), a) < 1e-13);
    CHECK(maxdiff(mm(tr(q), q), ident(k)) < 1e-13);
    CHECK(mat_is_triangular(r, true, 0.0));
    auto [qf, rf] = qr_full(a);
    CHECK(qf.rows == sh[0] && qf.cols == sh[0] && rf.rows == sh[0] && rf.cols == sh[1]);
    CHECK(maxdiff(mm(qf, rf), a) < 1e-13);
    CHECK(maxdiff(mm(tr(qf), qf), ident(sh[0])) < 1e-13);
  }
  // rank deficient and zero columns
  Matrix z(4, 3, 0.0);
  z(0, 0) = 1; z(1, 2) = 2;
  auto [qz, rz] = qr(z);
  CHECK(maxdiff(mm(qz, rz), z) < 1e-15);
  CHECK(maxdiff(mm(tr(qz), qz), ident(3)) < 1e-14);
}

TEST(svd_reconstruction) {
  using namespace scrub::math;
  const long shapes[][2] = {{15, 9}, {9, 15}, {1, 1}, {1, 6}, {6, 1}, {5, 5}, {40, 3}};
  unsigned long seed = 200;
  for (auto& sh : shapes) {
    const Matrix a = rand_mat(seed++, sh[0], sh[1]);
    const long k = std::min(sh[0], sh[1]);
    auto [u, s, vt] = svd(a);
    CHECK(u.rows == sh[0] && u.cols == k && vt.rows == k && vt.cols == sh[1] && static_cast<long>(s.size()) == k);
    CHECK(maxdiff(mm(mm(u, diag_rc(s, k, k)), vt), a) < 1e-13);
    CHECK(maxdiff(mm(tr(u), u), ident(k)) < 1e-13);
    CHECK(maxdiff(mm(vt, tr(vt)), ident(k)) < 1e-13);
    bool sorted = true;
    for (std::size_t i = 0; i < s.size(); ++i) sorted = sorted && s[i] >= 0.0 && (i == 0 || s[i] <= s[i - 1]);
    CHECK(sorted);
    chk_vec("singular_values = svd.s", singular_values(a), s, 1e-12);
    auto [uf, sf, vtf] = svd_full(a);
    CHECK(uf.rows == sh[0] && uf.cols == sh[0] && vtf.rows == sh[1] && vtf.cols == sh[1]);
    CHECK(maxdiff(mm(mm(uf, diag_rc(sf, sh[0], sh[1])), vtf), a) < 1e-13);
    CHECK(maxdiff(mm(tr(uf), uf), ident(sh[0])) < 1e-13);
    CHECK(maxdiff(mm(vtf, tr(vtf)), ident(sh[1])) < 1e-13);
  }
  // rank deficient (rank 2 of a 6 x 5 matrix) and the zero matrix: U must still be orthonormal
  const Matrix d = outer_sum(6, 5, 2, 300);
  auto [u, s, vt] = svd(d);
  CHECK(s[2] < 1e-14 && s[0] > 0.1);
  CHECK(maxdiff(mm(mm(u, diag_rc(s, 5, 5)), vt), d) < 1e-14);
  CHECK(maxdiff(mm(tr(u), u), ident(5)) < 1e-13);
  CHECK(mat_rank(d) == 2);
  CHECK(mat_nullity(d) == 3);
  auto [uz, sz, vtz] = svd(Matrix(3, 2, 0.0));
  chk_vec("zero svd s", sz, Vec{0, 0}, 0);
  CHECK(maxdiff(mm(tr(uz), uz), ident(2)) < 1e-14);
  CHECK(maxdiff(mm(vtz, tr(vtz)), ident(2)) < 1e-14);
  // wildly different scales: relative accuracy of every singular value
  chk_vec("diag scales", singular_values(mk(3, 3, {1e8, 0, 0, 0, 1, 0, 0, 0, 1e-8})), Vec{1e8, 1, 1e-8}, 1e-12);
  chk("cond scales", mat_cond(mk(3, 3, {1e8, 0, 0, 0, 1, 0, 0, 0, 1e-8})), 1e16, 1e-12);
  // scale invariance far from 1
  const Matrix r = rand_mat(321, 4, 4);
  const Vec s1 = singular_values(r), sb = singular_values(scaled_of(r, 1e200)), ss = singular_values(scaled_of(r, 1e-200));
  for (std::size_t i = 0; i < s1.size(); ++i) {
    chk("huge scale", sb[i] / 1e200, s1[i], 1e-12);
    chk("tiny scale", ss[i] / 1e-200, s1[i], 1e-12);
  }
  // singular matrices
  CHECK(mat_cond(mk(2, 2, {1, 2, 2, 4})) > 1e15);
  CHECK(mat_rank(mk(2, 2, {1, 2, 2, 4})) == 1);
  CHECK(mat_rank_tol(mk(2, 2, {1, 0, 0, 1e-9}), 1e-6) == 1);
}

TEST(eig_sym_reconstruction) {
  using namespace scrub::math;
  const Matrix a = sym_of(rand_mat(400, 20, 20));
  auto [w, v] = eig_sym(a);
  CHECK(w.size() == 20 && v.rows == 20 && v.cols == 20);
  bool asc = true;
  for (std::size_t i = 1; i < w.size(); ++i) asc = asc && w[i] >= w[i - 1];
  CHECK(asc);
  CHECK(maxdiff(mm(tr(v), v), ident(20)) < 1e-13);
  CHECK(maxdiff(mm(a, v), mm(v, diag_rc(w, 20, 20))) < 1e-13);
  chk_vec("eigenvalues_sym = eig_sym", eigenvalues_sym(a), w, 1e-13);
  // repeated eigenvalues: any orthonormal basis, but the decomposition must hold
  const Matrix id3 = scaled_of(ident(3), 2.0);
  auto [w3, v3] = eig_sym(id3);
  chk_vec("repeated", w3, Vec{2, 2, 2}, 1e-15);
  CHECK(maxdiff(mm(tr(v3), v3), ident(3)) < 1e-15);
  // Hilbert matrix: extremely small eigenvalues, check the residual relative to the norm
  const Matrix h = mat_hilbert(10);
  auto [wh, vh] = eig_sym(h);
  CHECK(maxdiff(mm(h, vh), mm(vh, diag_rc(wh, 10, 10))) < 1e-14);
  CHECK(wh[0] > -1e-15 && wh[0] < 1e-12);
  // non symmetric input is rejected
  CHECK(invalid_vec(eigenvalues_sym(mk(2, 2, {1, 2, 3, 4}))));
  // negative definite and indefinite
  auto [wi, vi] = eig_sym(mk(2, 2, {0, 3, 3, 0}));
  chk_vec("indefinite", wi, Vec{-3, 3}, 1e-14);
}

TEST(lu_reconstruction) {
  using namespace scrub::math;
  const long shapes[][2] = {{9, 9}, {5, 8}, {8, 5}, {1, 1}, {1, 4}, {4, 1}};
  unsigned long seed = 500;
  for (auto& sh : shapes) {
    const Matrix a = rand_mat(seed++, sh[0], sh[1]);
    auto [l, u, p] = lu(a);
    CHECK(maxdiff(mm(mm(p, l), u), a) < 1e-14);
    CHECK(maxdiff(mm(tr(p), p), ident(sh[0])) < 1e-15);
    CHECK(mat_is_triangular(l, false, 0.0));
    CHECK(mat_is_triangular(u, true, 0.0));
    bool unit = true;
    for (long i = 0; i < l.cols; ++i) unit = unit && l(i, i) == 1.0;
    CHECK(unit);
  }
  const Matrix sing = outer_sum(5, 5, 2, 600);
  auto [l, u, p] = lu(sing);
  CHECK(maxdiff(mm(mm(p, l), u), sing) < 1e-14);
  chk("det singular tiny", mat_det(sing), 0.0, 1e-9);
}

TEST(cholesky_and_solvers) {
  using namespace scrub::math;
  const Matrix a = spd_of(rand_mat(700, 12, 12));
  const Matrix l = cholesky(a);
  CHECK(maxdiff(mm(l, tr(l)), a) < 1e-13);
  CHECK(mat_is_triangular(l, false, 0.0));
  CHECK(mat_is_positive_definite(a, 1e-12));
  const Vec b = rvec(701, 12);
  chk_vec("cholesky_solve = solve_vec", cholesky_solve(a, b), solve_vec(a, b), 1e-10);
  // conjugate gradient and Gauss-Seidel on larger systems
  const Matrix big = spd_of(rand_mat(702, 40, 40));
  const Vec bb = rvec(703, 40);
  chk_vec("cg", conjugate_gradient(big, bb, 1e-13, 0), solve_vec(big, bb), 1e-9);
  Matrix dd = scaled_of(rand_mat(704, 10, 10), 1.0);
  for (long i = 0; i < 10; ++i) dd(i, i) += 10.0;
  chk_vec("gauss-seidel", gauss_seidel(dd, rvec(705, 10), 1e-14, 100000), solve_vec(dd, rvec(705, 10)), 1e-9);
  // Thomas algorithm on a long system: residual check
  const std::size_t n = 1000;
  Vec lo(n - 1, -1.0), di(n, 2.5), up(n - 1, -1.0), rhs = rvec(706, 1000);
  const Vec x = tridiagonal_solve(lo, di, up, rhs);
  const Vec back = mat_apply_vec(mat_tridiagonal(lo, di, up), x);
  chk_vec("tridiagonal residual", back, rhs, 1e-11);
  // Hilbert inverse (cond 1.5e7) against the exact integer inverse
  const Matrix h = mat_hilbert(6);
  CHECK(maxdiff(mm(h, mat_inverse(h)), ident(6)) < 1e-8);
  // nearly singular system: solution accurate to about cond * eps
  const Matrix ns = mk(2, 2, {1, 1, 1, 1 + 1e-10});
  const Vec xs = solve_vec(ns, Vec{2, 2 + 1e-10});
  chk_vec("near singular", xs, Vec{1, 1}, 1e-4);
  // inverse of identity-like extremes
  chk_mat("inverse tiny scale", mat_inverse(mk(2, 2, {1e-200, 0, 0, 2e-200})), 2, 2, {1e200, 0, 0, 5e199}, 1e-12);
}

TEST(null_and_column_space) {
  using namespace scrub::math;
  const Matrix a = outer_sum(4, 6, 2, 800);
  const Matrix ns = null_space(a, 0.0);
  CHECK(ns.rows == 6 && ns.cols == 4);
  CHECK(maxdiff(mm(a, ns), Matrix(4, 4, 0.0)) < 1e-14);
  CHECK(maxdiff(mm(tr(ns), ns), ident(4)) < 1e-14);
  const Matrix cs = column_space(a, 0.0), rs = row_space(a, 0.0);
  CHECK(cs.rows == 4 && cs.cols == 2 && rs.rows == 6 && rs.cols == 2);
  CHECK(maxdiff(mm(mm(cs, tr(cs)), a), a) < 1e-14);
  CHECK(maxdiff(mm(a, mm(rs, tr(rs))), a) < 1e-14);
  CHECK(maxdiff(mm(tr(cs), cs), ident(2)) < 1e-14);
  // full rank: empty null space with the right number of rows
  const Matrix full = null_space(mat_hilbert(4), 0.0);
  CHECK(full.rows == 4 && full.cols == 0);
  // zero matrix: everything is null
  const Matrix zn = null_space(Matrix(2, 3, 0.0), 0.0);
  CHECK(zn.rows == 3 && zn.cols == 3);
  CHECK(maxdiff(mm(tr(zn), zn), ident(3)) < 1e-15);
}

TEST(matrix_function_identities) {
  using namespace scrub::math;
  const Matrix a = scaled_of(rand_mat(900, 5, 5), 3.0);
  CHECK(maxdiff(mm(mat_expm(a), mat_expm(scaled_of(a, -1.0))), ident(5)) < 1e-10);
  chk("det expm = exp trace", mat_det(mat_expm(a)), std::exp(mat_trace(a)), 1e-10);
  // sqrtm and logm of a perturbation of the identity (non symmetric)
  Matrix p = ident(4);
  const Matrix pert = scaled_of(rand_mat(901, 4, 4), 0.6);
  p = mat_add(p, pert);
  const Matrix s = mat_sqrtm(p);
  CHECK(maxdiff(mm(s, s), p) < 1e-12);
  const Matrix lg = mat_logm(p);
  CHECK(maxdiff(mat_expm(lg), p) < 1e-11);
  // matrix sign of a diagonally dominant positive matrix is the identity
  Matrix d = mat_add(scaled_of(ident(6), 3.0), scaled_of(rand_mat(902, 6, 6), 0.2));
  CHECK(maxdiff(matrix_sign(d), ident(6)) < 1e-12);
  // Hessenberg form: zero below the first sub-diagonal, same trace
  const Matrix hh = hessenberg(a);
  CHECK(maxdiff(mat_tril(hh, -2), Matrix(5, 5, 0.0)) < 1e-300);
  chk("hess trace", mat_trace(hh), mat_trace(a), 1e-12);
}

TEST(stats_invariants) {
  using namespace scrub::math;
  const Matrix a = rand_mat(1000, 14, 4);
  const Matrix h = hat_matrix(a);
  CHECK(maxdiff(mm(h, h), h) < 1e-13);
  CHECK(maxdiff(h, tr(h)) < 1e-14);
  chk("trace hat = rank", mat_trace(h), 4.0, 1e-12);
  const Vec lv = leverage(a);
  double sum = 0.0;
  for (double v : lv) {
    sum += v;
    CHECK(v >= -1e-15 && v <= 1.0 + 1e-14);
  }
  chk("leverage sum", sum, 4.0, 1e-12);
  auto [scores, comps, ratio] = pca(rand_mat(1001, 30, 5), 5);
  CHECK(maxdiff(mm(comps, tr(comps)), ident(5)) < 1e-13);
  const Matrix sc = mm(tr(scores), scores);
  bool diag = true;
  for (long i = 0; i < 5; ++i)
    for (long j = 0; j < 5; ++j)
      if (i != j && std::fabs(sc(i, j)) > 1e-12) diag = false;
  CHECK(diag);
  double tot = 0.0;
  for (double r : ratio) tot += r;
  chk("explained sums to 1", tot, 1.0, 1e-13);
  bool desc = true;
  for (std::size_t i = 1; i < ratio.size(); ++i) desc = desc && ratio[i] <= ratio[i - 1];
  CHECK(desc);
  // whitening: W C W = I
  const Matrix c = spd_of(rand_mat(1002, 6, 6));
  const Matrix w = whitening_matrix(c);
  CHECK(maxdiff(mm(mm(w, c), w), ident(6)) < 1e-11);
  // mahalanobis with identity covariance is the Euclidean distance
  chk("maha identity", mahalanobis(Vec{3, 4}, Vec{0, 0}, ident(2)), 5.0, 1e-14);
  // risk contributions add up to the volatility
  const Vec wts{0.2, 0.3, 0.5};
  const Matrix cov = mk(3, 3, {0.04, 0.01, 0.0, 0.01, 0.09, 0.02, 0.0, 0.02, 0.16});
  const Vec rc = risk_contributions(wts, cov);
  chk("rc sum", rc[0] + rc[1] + rc[2], std::sqrt(portfolio_variance(wts, cov)), 1e-13);
  const Vec mv = min_variance_weights(cov);
  chk("mv sum", mv[0] + mv[1] + mv[2], 1.0, 1e-13);
}

TEST(size_guards_and_malformed) {
  using namespace scrub::math;
  CHECK(mat_hilbert(6000).empty());
  CHECK(mat_pascal(10000).empty());
  CHECK(mat_circulant(Vec(6000, 1.0)).empty());
  CHECK(mat_toeplitz(Vec(10000, 1.0), Vec(10000, 1.0)).empty());
  CHECK(mat_vandermonde(Vec(100000, 1.0), 1000, false).empty());
  CHECK(mat_diag(Vec{1.0}, 100000).empty());
  Matrix bad(2, 2, 0.0);
  bad.a.pop_back();
  CHECK_NAN(mat_trace(bad));
  CHECK_NAN(mat_det(bad));
  CHECK(mat_inverse(bad).empty());
  CHECK(mat_mul(bad, bad).empty());
  CHECK(mat_to_list(bad).empty());
  CHECK(eigenvalues(bad).first.empty());
  CHECK(mat_rank(bad) == -1);
  Matrix neg;
  neg.rows = -1;
  neg.cols = 3;
  CHECK(mat_transpose(neg).empty());
  CHECK_NAN(mat_get(neg, 0, 0));
  // huge integer powers terminate quickly
  chk_mat("power identity min", mat_power(ident(2), INT64_MIN), 2, 2, {1, 0, 0, 1}, 1e-15);
  const double th = 0.001;
  const Matrix rot = mk(2, 2, {std::cos(th), -std::sin(th), std::sin(th), std::cos(th)});
  const Matrix r2 = mat_power(rot, 1000);
  chk("rot^1000 cos", r2(0, 0), std::cos(1.0), 1e-12);
  chk("rot^1000 sin", r2(1, 0), std::sin(1.0), 1e-12);
}

