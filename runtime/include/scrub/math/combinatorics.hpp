// Combinatorics: exact counting sequences (Catalan, Bell, Stirling, Eulerian, Narayana, derangements, multinomial, partitions into k parts,
// necklaces), lexicographic ranking / unranking of permutations and combinations, and listing of small combination / permutation sets.
//
// Conventions (namespace scrub::math::comb)
//  * Counting functions return exact integers; when the result does not fit in a signed 64-bit integer, or an argument is negative / out of range,
//    they return the invalid-integer sentinel (int_invalid, shown as an error value).  Overflow limits: catalan_number n <= 35, bell_number n <= 25,
//    derangements n <= 20, permutation ranking n <= 20.
//  * Ranks are 0-based in lexicographic order, matching Python itertools.permutations / combinations over 0..n-1.
//  * combinations_list / permutations_list return one row per item (0-based values) and give an empty matrix when the result would exceed
//    2,000,000 cells or the arguments are invalid.
//  * No exceptions, no IO; all functions are pure.
#pragma once
#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include "../core.hpp"
#include "bits.hpp"

namespace scrub::math::comb {

using scrub::f64;
using scrub::i64;
using scrub::Matrix;
using scrub::math::int_invalid;

namespace detail {
using i128 = __int128;
constexpr i128 kCap = static_cast<i128>(1) << 100;  // saturation value for intermediate DP entries (never read by contributing entries once big)
constexpr i128 kMax = static_cast<i128>(INT64_MAX);
inline i128 sat(i128 v) { return v > kCap ? kCap : v; }
inline i64 out(i128 v) { return (v >= 0 && v <= kMax) ? static_cast<i64>(v) : int_invalid; }
// exact binomial coefficient in 128-bit arithmetic (n <= 120 keeps every intermediate product below 2^127); returns -1 when out of range
inline i128 binom128(i64 n, i64 k) {
  if (n < 0 || k < 0 || k > n || n > 120) return -1;
  k = std::min(k, n - k);
  i128 r = 1;
  for (i64 j = 1; j <= k; ++j) r = r * (n - k + j) / j;
  return r;
}
inline std::vector<i64> factorials20() {
  std::vector<i64> f(21, 1);
  for (int i = 1; i <= 20; ++i) f[i] = f[i - 1] * i;
  return f;
}
}  // namespace detail

// Catalan number C(n) = binomial(2n, n) / (n + 1): 1, 1, 2, 5, 14, 42, ...
inline i64 catalan_number(i64 n) {
  if (n < 0 || n > 60) return int_invalid;
  detail::i128 c = 1;
  for (i64 i = 1; i <= n; ++i) {
    c = c * 2 * (2 * i - 1) / (i + 1);
    if (c > detail::kMax) return int_invalid;
  }
  return detail::out(c);
}
// Bell number B(n): number of set partitions of n items (1, 1, 2, 5, 15, 52, ...)
inline i64 bell_number(i64 n) {
  if (n < 0 || n > 60) return int_invalid;
  if (n <= 1) return 1;
  std::vector<detail::i128> row = {1}, nxt;
  for (i64 i = 1; i < n; ++i) {  // Bell triangle; B(n) is the last entry of row n - 1
    nxt.assign(i + 1, 0);
    nxt[0] = row.back();
    for (i64 j = 1; j <= i; ++j) nxt[j] = detail::sat(nxt[j - 1] + row[j - 1]);
    row.swap(nxt);
  }
  return detail::out(row.back());
}
// Stirling number of the second kind S(n, k): ways to partition n items into k non-empty sets
inline i64 stirling2(i64 n, i64 k) {
  if (n < 0 || k < 0 || n > 3000) return int_invalid;
  if (k > n) return 0;
  std::vector<detail::i128> prev(k + 2, 0), cur(k + 2, 0);
  prev[0] = 1;  // S(0, 0)
  for (i64 m = 1; m <= n; ++m) {
    cur[0] = 0;
    for (i64 j = 1; j <= std::min<i64>(k, m); ++j) cur[j] = detail::sat(static_cast<detail::i128>(j) * prev[j] + prev[j - 1]);
    for (i64 j = std::min<i64>(k, m) + 1; j <= k; ++j) cur[j] = 0;
    prev.swap(cur);
  }
  return detail::out(prev[k]);
}
// unsigned Stirling number of the first kind c(n, k): permutations of n items with k cycles (the signed value is (-1)^(n-k) c(n, k))
inline i64 stirling1(i64 n, i64 k) {
  if (n < 0 || k < 0 || n > 3000) return int_invalid;
  if (k > n) return 0;
  std::vector<detail::i128> prev(k + 2, 0), cur(k + 2, 0);
  prev[0] = 1;
  for (i64 m = 1; m <= n; ++m) {
    cur[0] = 0;
    for (i64 j = 1; j <= k; ++j) cur[j] = detail::sat(static_cast<detail::i128>(m - 1) * prev[j] + prev[j - 1]);
    prev.swap(cur);
  }
  return detail::out(prev[k]);
}
// number of derangements (permutations without a fixed point) of n items: 1, 0, 1, 2, 9, 44, ...
inline i64 derangements(i64 n) {
  if (n < 0 || n > 60) return int_invalid;
  detail::i128 a = 1, b = 0;  // D(0), D(1)
  if (n == 0) return 1;
  for (i64 i = 2; i <= n; ++i) {
    const detail::i128 c = detail::sat(static_cast<detail::i128>(i - 1) * (a + b));
    a = b;
    b = c;
  }
  return detail::out(b);
}
// Eulerian number A(n, k): permutations of n items with exactly k ascents (k = 0 .. n - 1; A(0, 0) = 1)
inline i64 eulerian_number(i64 n, i64 k) {
  if (n < 0 || k < 0 || n > 3000) return int_invalid;
  if (n == 0) return k == 0 ? 1 : 0;
  if (k >= n) return 0;
  std::vector<detail::i128> prev(n + 1, 0), cur(n + 1, 0);
  prev[0] = 1;  // A(1, 0)
  for (i64 m = 2; m <= n; ++m) {
    for (i64 j = 0; j < m; ++j) cur[j] = detail::sat((j + 1) * prev[j] + (j > 0 ? (m - j) * prev[j - 1] : 0));
    cur[m] = 0;
    prev.swap(cur);
  }
  return detail::out(prev[k]);
}
// Narayana number N(n, k) = C(n, k) C(n, k - 1) / n, 1 <= k <= n: Dyck paths of semilength n with k peaks (n <= 60)
inline i64 narayana_number(i64 n, i64 k) {
  if (n < 1 || k < 0 || n > 60) return int_invalid;
  if (k < 1 || k > n) return 0;
  return detail::out(detail::binom128(n, k) * detail::binom128(n, k - 1) / n);
}
// multinomial coefficient (k1 + k2 + ...)! / (k1! k2! ...): ways to split labelled items into groups of the given sizes (empty list gives 1)
inline i64 multinomial_coefficient(std::span<const i64> ks) {
  detail::i128 res = 1;
  i64 total = 0;
  for (const i64 k : ks) {
    if (k < 0 || k == int_invalid || total > INT64_MAX - k) return int_invalid;
    total += k;
    const i64 kk = std::min(k, total - k);  // C(total, kk) with every intermediate binomial checked against the 64-bit range
    detail::i128 bin = 1;
    for (i64 j = 1; j <= kk; ++j) {
      bin = bin * (total - kk + j) / j;
      if (bin > detail::kMax) return int_invalid;
    }
    res *= bin;
    if (res > detail::kMax) return int_invalid;
  }
  return detail::out(res);
}
// number of partitions of n into exactly k positive parts p(n, k)
inline i64 partitions_into_k_parts(i64 n, i64 k) {
  if (n < 0 || k < 0 || n > 3000) return int_invalid;
  if (k > n) return 0;
  if (k == 0) return n == 0 ? 1 : 0;
  // p(m, j) = p(m - 1, j - 1) + p(m - j, j)
  std::vector<std::vector<detail::i128>> p(n + 1, std::vector<detail::i128>(k + 1, 0));
  p[0][0] = 1;
  for (i64 m = 1; m <= n; ++m)
    for (i64 j = 1; j <= std::min(m, k); ++j) p[m][j] = detail::sat(p[m - 1][j - 1] + (m - j >= 0 ? p[m - j][j] : 0));
  return detail::out(p[n][k]);
}
// number of necklaces of n beads in k colours up to rotation: (1/n) sum_{d | n} phi(d) k^(n / d)  (n = 0 gives 1)
inline i64 necklace_count(i64 n, i64 k) {
  if (n < 0 || k < 0 || n > 400) return int_invalid;
  if (n == 0) return 1;
  detail::i128 sum = 0;
  for (i64 d = 1; d <= n; ++d) {
    if (n % d) continue;
    i64 phi = 0;  // Euler's totient by gcd counting (n is small)
    for (i64 a = 1; a <= d; ++a) {
      i64 x = a, y = d;
      while (y) { const i64 t = x % y; x = y; y = t; }
      if (x == 1) ++phi;
    }
    detail::i128 pw = 1;
    for (i64 e = 0; e < n / d; ++e) {
      pw *= k;
      if (pw > detail::kCap) return int_invalid;
    }
    sum += phi * pw;
    if (sum > detail::kCap) return int_invalid;
  }
  return detail::out(sum / n);
}

// ===============================================================================================================
// Permutations and combinations
// ===============================================================================================================
// next permutation in lexicographic order of the sequence (repeated values allowed); empty when the sequence is already the last one
inline std::vector<i64> next_permutation(std::span<const i64> a) {
  std::vector<i64> v(a.begin(), a.end());
  for (const i64 x : v)
    if (x == int_invalid) return {};
  if (!std::next_permutation(v.begin(), v.end())) return {};
  return v;
}
// 0-based lexicographic rank of a permutation of 0 .. n - 1 (n <= 20); int_invalid when the input is not such a permutation
inline i64 permutation_rank(std::span<const i64> p) {
  const i64 n = static_cast<i64>(p.size());
  if (n > 20) return int_invalid;
  std::vector<bool> seen(n, false);
  for (const i64 x : p) {
    if (x < 0 || x >= n || seen[x]) return int_invalid;
    seen[x] = true;
  }
  const std::vector<i64> f = detail::factorials20();
  i64 rank = 0;
  for (i64 i = 0; i < n; ++i) {
    i64 smaller = 0;
    for (i64 j = i + 1; j < n; ++j) smaller += p[j] < p[i];
    rank += smaller * f[n - 1 - i];
  }
  return rank;
}
// permutation of 0 .. n - 1 with the given 0-based lexicographic rank (n <= 20); empty when rank is outside 0 .. n! - 1
inline std::vector<i64> permutation_unrank(i64 n, i64 rank) {
  if (n < 0 || n > 20) return {};
  const std::vector<i64> f = detail::factorials20();
  if (rank < 0 || rank >= f[n]) return {};
  std::vector<i64> pool(n), out;
  for (i64 i = 0; i < n; ++i) pool[i] = i;
  for (i64 i = n; i >= 1; --i) {
    const i64 q = rank / f[i - 1];
    rank %= f[i - 1];
    out.push_back(pool[q]);
    pool.erase(pool.begin() + q);
  }
  return out;
}
// 0-based lexicographic rank of a k-combination (strictly increasing values in 0 .. n - 1) among all C(n, k); int_invalid for invalid input or overflow
inline i64 combination_rank(std::span<const i64> c, i64 n) {
  const i64 k = static_cast<i64>(c.size());
  if (n < 0 || n > 120 || k > n) return int_invalid;
  for (i64 i = 0; i < k; ++i)
    if (c[i] < 0 || c[i] >= n || (i > 0 && c[i] <= c[i - 1])) return int_invalid;
  detail::i128 rank = 0;
  i64 prev = -1;
  for (i64 i = 0; i < k; ++i) {
    for (i64 v = prev + 1; v < c[i]; ++v) rank += detail::binom128(n - 1 - v, k - 1 - i);
    prev = c[i];
  }
  return detail::out(rank);
}
// the k-combination of 0 .. n - 1 with the given 0-based lexicographic rank; empty when out of range
inline std::vector<i64> combination_unrank(i64 n, i64 k, i64 rank) {
  if (n < 0 || n > 120 || k < 0 || k > n || rank < 0) return {};
  if (static_cast<detail::i128>(rank) >= detail::binom128(n, k)) return {};
  std::vector<i64> out;
  detail::i128 r = rank;
  i64 v = 0;
  for (i64 i = 0; i < k; ++i) {
    for (;; ++v) {
      const detail::i128 cnt = detail::binom128(n - 1 - v, k - 1 - i);
      if (r < cnt) break;
      r -= cnt;
    }
    out.push_back(v++);
  }
  return out;
}
// all k-combinations of 0 .. n - 1 as rows in lexicographic order (k >= 1); empty matrix for invalid arguments or more than 2,000,000 cells
inline Matrix combinations_list(i64 n, i64 k) {
  if (n < 1 || k < 1 || k > n || n > 120) return Matrix{};
  const detail::i128 cnt = detail::binom128(n, k);
  if (cnt * k > 2000000) return Matrix{};
  Matrix m(static_cast<std::size_t>(cnt), static_cast<std::size_t>(k), 0.0);
  std::vector<i64> c(k);
  for (i64 i = 0; i < k; ++i) c[i] = i;
  for (std::size_t r = 0; r < static_cast<std::size_t>(cnt); ++r) {
    for (i64 i = 0; i < k; ++i) m(r, i) = static_cast<f64>(c[i]);
    i64 i = k - 1;
    while (i >= 0 && c[i] == n - k + i) --i;
    if (i < 0) break;
    ++c[i];
    for (i64 j = i + 1; j < k; ++j) c[j] = c[j - 1] + 1;
  }
  return m;
}
// all n! permutations of 0 .. n - 1 as rows in lexicographic order (n <= 8 keeps the result below 2,000,000 cells); empty matrix otherwise
inline Matrix permutations_list(i64 n) {
  if (n < 1 || n > 9) return Matrix{};
  std::size_t rows = 1;
  for (i64 i = 2; i <= n; ++i) rows *= static_cast<std::size_t>(i);
  if (rows * static_cast<std::size_t>(n) > 2000000) return Matrix{};
  Matrix m(rows, static_cast<std::size_t>(n), 0.0);
  std::vector<i64> p(n);
  for (i64 i = 0; i < n; ++i) p[i] = i;
  for (std::size_t r = 0; r < rows; ++r) {
    for (i64 i = 0; i < n; ++i) m(r, i) = static_cast<f64>(p[i]);
    std::next_permutation(p.begin(), p.end());
  }
  return m;
}

}  // namespace scrub::math::comb
