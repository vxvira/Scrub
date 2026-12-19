// Number theory on 64-bit ints: gcd/lcm, primes (deterministic Miller-Rabin, Pollard rho, Lucy prime counting),
// divisor functions, modular arithmetic, digits and bases, integer sequences, polygonal numbers, figurate tests.
// Int results use int_invalid (INT64_MIN, see bits.hpp) for invalid input or when the exact result does not fit.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"
#include "bits.hpp"

namespace scrub::math {

namespace detail::nt {
using u64 = std::uint64_t;
using u128 = unsigned __int128;
using i128 = __int128;
using i64 = std::int64_t;
inline constexpr i64 kInv = int_invalid;
inline constexpr i64 kMax = INT64_MAX;

inline u64 mulmod(u64 a, u64 b, u64 m) { return static_cast<u64>(static_cast<u128>(a) * b % m); }
inline u64 powmod(u64 b, u64 e, u64 m) {
  u64 r = 1 % m;
  b %= m;
  while (e) {
    if (e & 1) r = mulmod(r, b, m);
    b = mulmod(b, b, m);
    e >>= 1;
  }
  return r;
}
inline i64 fit(i128 v) { return (v > kMax || v < -static_cast<i128>(kMax)) ? kInv : static_cast<i64>(v); }

inline bool is_prime_u(u64 n) {
  if (n < 2) return false;
  static constexpr u64 sp[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37};
  for (u64 p : sp)
    if (n % p == 0) return n == p;
  u64 d = n - 1;
  int s = 0;
  while ((d & 1) == 0) { d >>= 1; ++s; }
  for (u64 a : sp) {  // these 12 bases are deterministic for all n < 3.3e24
    u64 x = powmod(a, d, n);
    if (x == 1 || x == n - 1) continue;
    bool comp = true;
    for (int i = 1; i < s; ++i) {
      x = mulmod(x, x, n);
      if (x == n - 1) { comp = false; break; }
    }
    if (comp) return false;
  }
  return true;
}

inline u64 gcd_u(u64 a, u64 b) { return std::gcd(a, b); }

// Brent's variant of Pollard rho; n must be an odd composite.
inline u64 rho(u64 n) {
  if ((n & 1) == 0) return 2;
  for (u64 c = 1;; ++c) {
    auto f = [&](u64 v) { return (mulmod(v, v, n) + c) % n; };
    u64 y = 2, x = 2, ys = 2, q = 1, g = 1, r = 1;
    const u64 m = 128;
    do {
      x = y;
      for (u64 i = 0; i < r; ++i) y = f(y);
      u64 k = 0;
      do {
        ys = y;
        for (u64 i = 0; i < m && i < r - k; ++i) {
          y = f(y);
          q = mulmod(q, x > y ? x - y : y - x, n);
        }
        g = gcd_u(q, n);
        k += m;
      } while (k < r && g == 1);
      r <<= 1;
    } while (g == 1);
    if (g == n) {
      do {
        ys = f(ys);
        g = gcd_u(x > ys ? x - ys : ys - x, n);
      } while (g == 1);
    }
    if (g != n) return g;
  }
}
inline void factor_into(u64 n, std::vector<u64>& out) {
  if (n == 1) return;
  if (is_prime_u(n)) { out.push_back(n); return; }
  u64 d = rho(n);
  factor_into(d, out);
  factor_into(n / d, out);
}
// Prime factors with multiplicity, ascending.
inline std::vector<u64> factorize(u64 n) {
  std::vector<u64> f;
  if (n < 2) return f;
  for (u64 p : {2ULL, 3ULL, 5ULL, 7ULL, 11ULL, 13ULL, 17ULL, 19ULL, 23ULL, 29ULL, 31ULL, 37ULL, 41ULL, 43ULL, 47ULL}) {
    while (n % p == 0) { f.push_back(p); n /= p; }
  }
  for (u64 p = 53; p < 3000 && p * p <= n; p += 2)
    while (n % p == 0) { f.push_back(p); n /= p; }
  if (n > 1) factor_into(n, f);
  std::sort(f.begin(), f.end());
  return f;
}
inline std::vector<std::pair<u64, int>> factor_pairs(u64 n) {
  std::vector<std::pair<u64, int>> r;
  for (u64 p : factorize(n)) {
    if (!r.empty() && r.back().first == p) ++r.back().second;
    else r.push_back({p, 1});
  }
  return r;
}

inline u64 isqrt_u(u64 n) {
  u64 r = static_cast<u64>(std::sqrt(static_cast<double>(n)));
  while (static_cast<u128>(r) * r > n) --r;
  while (static_cast<u128>(r + 1) * (r + 1) <= n) ++r;
  return r;
}
inline bool is_square_u(u64 n) { u64 r = isqrt_u(n); return r * r == n; }

inline i64 prime_pi_lucy(i64 n) {
  if (n < 2) return 0;
  i64 r = static_cast<i64>(isqrt_u(static_cast<u64>(n)));
  std::vector<i64> lo(static_cast<std::size_t>(r) + 2), hi(static_cast<std::size_t>(r) + 2);
  for (i64 i = 1; i <= r; ++i) { lo[i] = i - 1; hi[i] = n / i - 1; }
  for (i64 p = 2; p <= r; ++p) {
    if (lo[p] == lo[p - 1]) continue;
    i64 pc = lo[p - 1], p2 = p * p;
    i64 lim = std::min(r, n / p2);
    for (i64 i = 1; i <= lim; ++i) {
      i64 d = i * p;
      hi[i] -= (d <= r ? hi[d] : lo[n / d]) - pc;
    }
    for (i64 i = r; i >= p2; --i) lo[i] -= lo[i / p] - pc;
  }
  return hi[1];
}

// Odd-only bit sieve; bit i stands for 2i+1 and is set when composite.
inline std::vector<u64> odd_sieve(u64 n) {
  std::size_t half = static_cast<std::size_t>((n + 1) / 2);
  std::vector<u64> bits((half + 63) / 64 + 1, 0);
  auto get = [&](std::size_t i) { return (bits[i >> 6] >> (i & 63)) & 1; };
  for (u64 p = 3; p * p <= n; p += 2) {
    if (get(static_cast<std::size_t>(p >> 1))) continue;
    for (u64 m = p * p; m <= n; m += 2 * p) {
      std::size_t i = static_cast<std::size_t>(m >> 1);
      bits[i >> 6] |= u64{1} << (i & 63);
    }
  }
  return bits;
}

inline std::vector<i64> primes_to(u64 n) {
  std::vector<i64> out;
  if (n < 2) return out;
  out.push_back(2);
  auto bits = odd_sieve(n);
  for (u64 v = 3; v <= n; v += 2) {
    std::size_t i = static_cast<std::size_t>(v >> 1);
    if (!((bits[i >> 6] >> (i & 63)) & 1)) out.push_back(static_cast<i64>(v));
  }
  return out;
}

// n-th prime by segmented counting. Caller guarantees 1 <= n <= 1e8.
inline i64 nth_prime_seg(i64 n) {
  if (n == 1) return 2;
  double dn = static_cast<double>(n);
  u64 bound = n < 6 ? 15 : static_cast<u64>(dn * (std::log(dn) + std::log(std::log(dn)))) + 10;
  std::vector<i64> base = primes_to(isqrt_u(bound) + 1);
  const u64 seg = 1u << 21;  // numbers per segment (odd numbers only are stored)
  std::vector<char> comp(seg / 2);
  i64 count = 1;  // the prime 2
  for (u64 lo = 3;; lo += seg) {
    u64 hi = lo + seg;  // [lo, hi)
    std::fill(comp.begin(), comp.end(), 0);
    for (i64 pp : base) {
      u64 p = static_cast<u64>(pp);
      if (p == 2) continue;
      if (p * p >= hi) break;
      u64 start = std::max(p * p, ((lo + p - 1) / p) * p);
      if ((start & 1) == 0) start += p;
      for (u64 m = start; m < hi; m += 2 * p) comp[(m - lo) / 2] = 1;
    }
    for (u64 v = lo; v < hi; v += 2) {
      if (!comp[(v - lo) / 2]) {
        if (++count == n) return static_cast<i64>(v);
      }
    }
  }
}

inline i64 isqrt_signed(i64 n) { return static_cast<i64>(isqrt_u(static_cast<u64>(n))); }

// log-gamma by Stirling series with upward shift (about 1e-15 absolute for x > 0)
inline double lgamma_pos(double x) {
  double shift = 0.0;
  while (x < 15.0) { shift += std::log(x); x += 1.0; }
  double ix = 1.0 / x, ix2 = ix * ix;
  double series = ix * (1.0 / 12 - ix2 * (1.0 / 360 - ix2 * (1.0 / 1260 - ix2 * (1.0 / 1680 - ix2 * (1.0 / 1188)))));
  return (x - 0.5) * std::log(x) - x + 0.91893853320467274178 + series - shift;
}

inline i64 sigma_k(const std::vector<std::pair<u64, int>>& fp, i64 k) {
  i128 total = 1;
  for (auto& [p, e] : fp) {
    i128 term = 1, pw = 1;
    i128 pk = 1;
    for (i64 j = 0; j < k; ++j) { pk *= static_cast<i128>(p); if (pk > kMax) return kInv; }
    for (int i = 1; i <= e; ++i) {
      pw *= pk;
      if (pw > kMax) return kInv;
      term += pw;
      if (term > kMax) return kInv;
    }
    total *= term;
    if (total > kMax) return kInv;
  }
  return static_cast<i64>(total);
}
inline i64 divisor_sum_u(u64 n) { return sigma_k(factor_pairs(n), 1); }

inline u64 tonelli(u64 a, u64 p) {  // returns root or ~0 when a is a non-residue; p odd prime
  a %= p;
  if (a == 0) return 0;
  if (powmod(a, (p - 1) / 2, p) != 1) return ~u64{0};
  if (p % 4 == 3) return powmod(a, (p + 1) / 4, p);
  u64 q = p - 1;
  int s = 0;
  while ((q & 1) == 0) { q >>= 1; ++s; }
  u64 z = 2;
  while (powmod(z, (p - 1) / 2, p) != p - 1) ++z;
  u64 c = powmod(z, q, p), r = powmod(a, (q + 1) / 2, p), t = powmod(a, q, p);
  int m = s;
  while (t != 1) {
    int i = 0;
    u64 tt = t;
    while (tt != 1) { tt = mulmod(tt, tt, p); ++i; }
    u64 b = c;
    for (int j = 0; j < m - i - 1; ++j) b = mulmod(b, b, p);
    r = mulmod(r, b, p);
    c = mulmod(b, b, p);
    t = mulmod(t, c, p);
    m = i;
  }
  return r;
}

inline bool prime_power_has_root(u64 p, int e, u64 a) {  // x^2 = a (mod p^e) solvable?
  u128 mod = 1;
  for (int i = 0; i < e; ++i) mod *= p;
  u64 r = static_cast<u64>(static_cast<u128>(a) % mod);
  if (r == 0) return true;
  int k = 0;
  while (r % p == 0) { r /= p; ++k; }
  if (k & 1) return false;
  int rest = e - k;  // r is a unit modulo p^rest
  if (p == 2) {
    if (rest == 1) return true;
    if (rest == 2) return r % 4 == 1;
    return r % 8 == 1;
  }
  return powmod(r % p, (p - 1) / 2, p) == 1;
}

inline std::string to_base_u(u64 v, int base) {
  static const char* digits = "0123456789abcdefghijklmnopqrstuvwxyz";
  if (v == 0) return "0";
  std::string s;
  while (v) { s.push_back(digits[v % static_cast<u64>(base)]); v /= static_cast<u64>(base); }
  std::reverse(s.begin(), s.end());
  return s;
}

inline i64 digit_sum_u(u64 n, u64 base) {
  i64 s = 0;
  while (n) { s += static_cast<i64>(n % base); n /= base; }
  return s;
}
inline u64 abs_u(i64 x) { return x < 0 ? ~static_cast<u64>(x) + 1 : static_cast<u64>(x); }

inline const double kBernoulli[31] = {
    1.0, 0.16666666666666666, -0.03333333333333333, 0.023809523809523808, -0.03333333333333333, 0.07575757575757576,
    -0.2531135531135531, 1.1666666666666667, -7.092156862745098, 54.971177944862156, -529.1242424242424,
    6192.123188405797, -86580.25311355312, 1425517.1666666667, -27298231.067816094, 601580873.9006424,
    -15116315767.092157, 429614643061.1667, -13711655205088.332, 488332318973593.2, -1.9296579341940068e+16,
    8.416930475736826e+17, -4.0338071854059454e+19, 2.1150748638081993e+21, -1.2086626522296526e+23,
    7.500866746076964e+24, -5.038778101481069e+26, 3.6528776484818122e+28, -2.849876930245088e+30,
    2.3865427499683627e+32, -2.1399949257225335e+34};

inline i64 roman_value(char c) {
  switch (c) {
    case 'I': return 1; case 'V': return 5; case 'X': return 10; case 'L': return 50;
    case 'C': return 100; case 'D': return 500; case 'M': return 1000; default: return 0;
  }
}
inline std::string roman_of(i64 n) {
  static const std::pair<int, const char*> t[] = {{1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
                                                  {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
  std::string s;
  for (auto& [v, r] : t)
    while (n >= v) { s += r; n -= v; }
  return s;
}

inline bool add_ok(i64 a, i64 b, i64& r) { return !__builtin_add_overflow(a, b, &r); }
}  // namespace detail::nt

// ================================================================================================ gcd / lcm
inline std::int64_t gcd(std::int64_t a, std::int64_t b) {
  std::uint64_t g = std::gcd(detail::nt::abs_u(a), detail::nt::abs_u(b));
  return g > static_cast<std::uint64_t>(INT64_MAX) ? int_invalid : static_cast<std::int64_t>(g);
}
inline std::int64_t lcm(std::int64_t a, std::int64_t b) {
  if (a == 0 || b == 0) return 0;
  std::uint64_t ua = detail::nt::abs_u(a), ub = detail::nt::abs_u(b), g = std::gcd(ua, ub);
  detail::nt::u128 r = static_cast<detail::nt::u128>(ua / g) * ub;
  return r > static_cast<detail::nt::u128>(INT64_MAX) ? int_invalid : static_cast<std::int64_t>(r);
}
inline std::int64_t gcd_list(std::span<const std::int64_t> xs) {
  if (xs.empty()) return int_invalid;
  std::int64_t g = 0;
  for (auto x : xs) { g = gcd(g, x); if (g == int_invalid) return g; }
  return g;
}
inline std::int64_t lcm_list(std::span<const std::int64_t> xs) {
  if (xs.empty()) return int_invalid;
  std::int64_t l = 1;
  for (auto x : xs) { l = lcm(l, x); if (l == int_invalid) return l; }
  return l;
}
inline std::tuple<std::int64_t, std::int64_t, std::int64_t> extended_gcd(std::int64_t a, std::int64_t b) {
  using detail::nt::i128;
  i128 old_r = a, r = b, old_s = 1, s = 0, old_t = 0, t = 1;
  while (r != 0) {
    i128 q = old_r / r, tmp;
    tmp = old_r - q * r; old_r = r; r = tmp;
    tmp = old_s - q * s; old_s = s; s = tmp;
    tmp = old_t - q * t; old_t = t; t = tmp;
  }
  if (old_r < 0) { old_r = -old_r; old_s = -old_s; old_t = -old_t; }
  return {detail::nt::fit(old_r), detail::nt::fit(old_s), detail::nt::fit(old_t)};
}
inline bool is_coprime(std::int64_t a, std::int64_t b) { return gcd(a, b) == 1; }
inline bool is_even(std::int64_t n) { return (n & 1) == 0; }
inline bool is_odd(std::int64_t n) { return (n & 1) != 0; }

// ================================================================================================ primes
inline bool is_prime(std::int64_t n) { return n > 1 && detail::nt::is_prime_u(static_cast<std::uint64_t>(n)); }
inline std::int64_t next_prime(std::int64_t n) {
  if (n < 2) return 2;
  if (n >= 9223372036854775783LL) return int_invalid;
  std::uint64_t c = static_cast<std::uint64_t>(n) + 1;
  if (c == 2) return 2;
  if ((c & 1) == 0) ++c;
  while (!detail::nt::is_prime_u(c)) c += 2;
  return static_cast<std::int64_t>(c);
}
inline std::int64_t prev_prime(std::int64_t n) {
  if (n <= 2) return int_invalid;
  if (n == 3) return 2;
  std::int64_t c = n - 1;
  if ((c & 1) == 0) --c;
  while (c > 2 && !detail::nt::is_prime_u(static_cast<std::uint64_t>(c))) c -= 2;
  return c;
}
inline std::int64_t prime_pi(std::int64_t n) {
  if (n < 2) return 0;
  if (n > 1000000000000LL) return int_invalid;
  return detail::nt::prime_pi_lucy(n);
}
inline std::int64_t nth_prime(std::int64_t n) {
  if (n < 1 || n > 100000000LL) return int_invalid;
  return detail::nt::nth_prime_seg(n);
}
inline std::vector<std::int64_t> primes_up_to(std::int64_t n) {
  if (n < 2 || n > 200000000LL) return {};
  return detail::nt::primes_to(static_cast<std::uint64_t>(n));
}
inline std::vector<std::int64_t> primes_between(std::int64_t lo, std::int64_t hi) {
  std::vector<std::int64_t> out;
  std::int64_t from = std::max<std::int64_t>(lo, 2);
  if (hi < from) return out;
  if (hi - from <= 2000000LL) {
    for (std::int64_t v = from; v <= hi; ++v)
      if ((v == 2 || (v & 1)) && is_prime(v)) out.push_back(v);
  } else if (hi <= 200000000LL) {
    for (auto p : detail::nt::primes_to(static_cast<std::uint64_t>(hi))) if (p >= from) out.push_back(p);
  }
  return out;
}
inline std::int64_t smallest_prime_factor(std::int64_t n) {
  if (n < 2) return int_invalid;
  return static_cast<std::int64_t>(detail::nt::factorize(static_cast<std::uint64_t>(n)).front());
}
inline std::int64_t largest_prime_factor(std::int64_t n) {
  if (n < 2) return int_invalid;
  return static_cast<std::int64_t>(detail::nt::factorize(static_cast<std::uint64_t>(n)).back());
}
inline std::int64_t prime_factor_count(std::int64_t n) {
  if (n < 1) return int_invalid;
  return static_cast<std::int64_t>(detail::nt::factorize(static_cast<std::uint64_t>(n)).size());
}
inline std::int64_t distinct_prime_factor_count(std::int64_t n) {
  if (n < 1) return int_invalid;
  return static_cast<std::int64_t>(detail::nt::factor_pairs(static_cast<std::uint64_t>(n)).size());
}
inline std::vector<std::int64_t> prime_factors(std::int64_t n) {
  std::vector<std::int64_t> out;
  if (n < 2) return out;
  for (auto p : detail::nt::factorize(static_cast<std::uint64_t>(n))) out.push_back(static_cast<std::int64_t>(p));
  return out;
}
inline std::vector<std::int64_t> distinct_prime_factors(std::int64_t n) {
  std::vector<std::int64_t> out;
  if (n < 2) return out;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) out.push_back(static_cast<std::int64_t>(pr.first));
  return out;
}
inline std::int64_t radical(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t r = 1;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) r *= static_cast<std::int64_t>(pr.first);
  return r;
}
inline bool is_squarefree(std::int64_t n) {
  if (n < 1) return false;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) if (pr.second > 1) return false;
  return true;
}
inline bool is_semiprime(std::int64_t n) { return n > 3 && detail::nt::factorize(static_cast<std::uint64_t>(n)).size() == 2; }
inline bool is_prime_power(std::int64_t n) {
  if (n < 2) return false;
  auto fp = detail::nt::factor_pairs(static_cast<std::uint64_t>(n));
  return fp.size() == 1;
}
inline bool is_smooth(std::int64_t n, std::int64_t bound) {
  if (n < 1) return false;
  auto f = detail::nt::factorize(static_cast<std::uint64_t>(n));
  return f.empty() || static_cast<std::int64_t>(f.back()) <= bound;
}
inline bool is_twin_prime(std::int64_t n) { return is_prime(n) && (is_prime(n - 2) || (n < INT64_MAX - 2 && is_prime(n + 2))); }
inline bool is_sophie_germain(std::int64_t p) { return p < (INT64_MAX - 1) / 2 && is_prime(p) && is_prime(2 * p + 1); }
inline bool is_safe_prime(std::int64_t p) { return p > 4 && is_prime(p) && is_prime((p - 1) / 2); }
inline std::int64_t primorial(std::int64_t n) {
  if (n < 0) return int_invalid;
  detail::nt::i128 r = 1;
  for (std::int64_t p = 2; p <= n; ++p) {
    if (!is_prime(p)) continue;
    r *= p;
    if (r > INT64_MAX) return int_invalid;
  }
  return static_cast<std::int64_t>(r);
}
inline std::int64_t lcm_range(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t l = 1;
  for (std::int64_t k = 2; k <= n; ++k) { l = lcm(l, k); if (l == int_invalid) return l; }
  return l;
}

// ================================================================================================ divisor functions
inline std::vector<std::int64_t> divisors(std::int64_t n) {
  std::vector<std::int64_t> d;
  if (n < 1) return d;
  d.push_back(1);
  for (auto& [p, e] : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) {
    std::size_t sz = d.size();
    std::int64_t pw = 1;
    for (int i = 1; i <= e; ++i) {
      pw *= static_cast<std::int64_t>(p);
      for (std::size_t j = 0; j < sz; ++j) d.push_back(d[j] * pw);
    }
  }
  std::sort(d.begin(), d.end());
  return d;
}
inline std::int64_t divisor_count(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t c = 1;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) c *= pr.second + 1;
  return c;
}
inline std::int64_t divisor_sum(std::int64_t n) {
  if (n < 1) return int_invalid;
  return detail::nt::divisor_sum_u(static_cast<std::uint64_t>(n));
}
inline std::int64_t divisor_sigma(std::int64_t n, std::int64_t k) {
  if (n < 1 || k < 0) return int_invalid;
  return detail::nt::sigma_k(detail::nt::factor_pairs(static_cast<std::uint64_t>(n)), k);
}
inline std::int64_t aliquot_sum(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t s = divisor_sum(n);
  return s == int_invalid ? s : s - n;
}
inline std::int64_t euler_phi(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t r = n;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) r -= r / static_cast<std::int64_t>(pr.first);
  return r;
}
inline std::int64_t mobius(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t k = 0;
  for (auto& pr : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) {
    if (pr.second > 1) return 0;
    ++k;
  }
  return (k & 1) ? -1 : 1;
}
inline std::int64_t carmichael_lambda(std::int64_t n) {
  if (n < 1) return int_invalid;
  std::int64_t l = 1;
  for (auto& [pu, e] : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) {
    std::int64_t p = static_cast<std::int64_t>(pu), v;
    if (p == 2) v = e <= 2 ? (std::int64_t{1} << (e - 1)) : (std::int64_t{1} << (e - 2));
    else { v = p - 1; for (int i = 1; i < e; ++i) v *= p; }
    l = lcm(l, v);
  }
  return l;
}
inline bool is_perfect(std::int64_t n) { return n > 1 && aliquot_sum(n) == n; }
inline bool is_abundant(std::int64_t n) { std::int64_t a = aliquot_sum(n); return n > 0 && a != int_invalid && a > n; }
inline bool is_deficient(std::int64_t n) { std::int64_t a = aliquot_sum(n); return n > 0 && a != int_invalid && a < n; }
inline bool is_amicable(std::int64_t n) {
  std::int64_t m = aliquot_sum(n);
  return n > 1 && m != int_invalid && m != n && m > 0 && aliquot_sum(m) == n;
}
inline bool is_carmichael_number(std::int64_t n) {
  if (n < 561 || (n & 1) == 0) return false;
  auto fp = detail::nt::factor_pairs(static_cast<std::uint64_t>(n));
  if (fp.size() < 3) return false;
  for (auto& [p, e] : fp) {
    if (e > 1 || (static_cast<std::uint64_t>(n) - 1) % (p - 1) != 0) return false;
  }
  return true;
}

// ================================================================================================ roots, powers, squares
inline std::int64_t isqrt(std::int64_t n) { return n < 0 ? int_invalid : detail::nt::isqrt_signed(n); }
inline std::int64_t icbrt(std::int64_t n) {
  detail::nt::u64 a = detail::nt::abs_u(n);
  detail::nt::u64 r = static_cast<detail::nt::u64>(std::cbrt(static_cast<double>(a)));
  while (static_cast<detail::nt::u128>(r) * r * r > a) --r;
  while (static_cast<detail::nt::u128>(r + 1) * (r + 1) * (r + 1) <= a) ++r;
  return n < 0 ? -static_cast<std::int64_t>(r) : static_cast<std::int64_t>(r);
}
inline bool is_square(std::int64_t n) { return n >= 0 && detail::nt::is_square_u(static_cast<std::uint64_t>(n)); }
inline bool is_cube(std::int64_t n) { std::int64_t r = icbrt(n); return r * r * r == n; }
inline bool is_power_of(std::int64_t n, std::int64_t base) {
  if (n < 1 || base < 2) return false;
  while (n % base == 0) n /= base;
  return n == 1;
}
inline std::tuple<std::int64_t, std::int64_t> perfect_power_decompose(std::int64_t n) {
  if (n < 2) return {n, 1};
  auto fp = detail::nt::factor_pairs(static_cast<std::uint64_t>(n));
  int g = 0;
  for (auto& pr : fp) g = std::gcd(g, pr.second);
  std::int64_t base = 1;
  for (auto& [p, e] : fp) for (int i = 0; i < e / g; ++i) base *= static_cast<std::int64_t>(p);
  return {base, g};
}
inline bool is_perfect_power(std::int64_t n) { return n > 1 && std::get<1>(perfect_power_decompose(n)) > 1; }
inline bool is_sum_of_two_squares(std::int64_t n) {
  if (n < 0) return false;
  if (n == 0) return true;
  for (auto& [p, e] : detail::nt::factor_pairs(static_cast<std::uint64_t>(n)))
    if (p % 4 == 3 && (e & 1)) return false;
  return true;
}
inline std::tuple<std::int64_t, std::int64_t> sum_of_two_squares(std::int64_t n) {
  using namespace detail::nt;
  if (!is_sum_of_two_squares(n)) return {int_invalid, int_invalid};
  i128 a = 1, b = 0;  // running product of Gaussian integers a + bi
  auto mul = [&](i128 c, i128 d) {
    i128 na = a * c - b * d, nb = a * d + b * c;
    a = na < 0 ? -na : na;
    b = nb < 0 ? -nb : nb;
  };
  if (n == 0) return {0, 0};
  for (auto& [p, e] : factor_pairs(static_cast<u64>(n))) {
    if (p == 2) { for (int i = 0; i < e; ++i) mul(1, 1); continue; }
    if (p % 4 == 3) { for (int i = 0; i < e / 2; ++i) mul(static_cast<i128>(p), 0); continue; }
    u64 x = 0;  // x^2 = -1 (mod p)
    for (u64 c = 2;; ++c) {
      x = powmod(c, (p - 1) / 4, p);
      if (mulmod(x, x, p) == p - 1) break;
    }
    u64 r0 = p, r1 = x;
    while (static_cast<u128>(r1) * r1 > p) { u64 t = r0 % r1; r0 = r1; r1 = t; }
    u64 s = static_cast<u64>(isqrt_u(p - r1 * r1));
    for (int i = 0; i < e; ++i) mul(static_cast<i128>(r1), static_cast<i128>(s));
  }
  std::int64_t x = static_cast<std::int64_t>(a), y = static_cast<std::int64_t>(b);
  return x <= y ? std::tuple<std::int64_t, std::int64_t>{x, y} : std::tuple<std::int64_t, std::int64_t>{y, x};
}
inline bool is_sum_of_three_squares(std::int64_t n) {
  if (n < 0) return false;
  while (n > 0 && n % 4 == 0) n /= 4;
  return n % 8 != 7;
}

// ================================================================================================ modular arithmetic
inline std::int64_t mod_pow(std::int64_t base, std::int64_t exp, std::int64_t mod) {
  if (mod < 1 || exp < 0) return int_invalid;
  std::int64_t b = base % mod;
  if (b < 0) b += mod;
  return static_cast<std::int64_t>(detail::nt::powmod(static_cast<std::uint64_t>(b), static_cast<std::uint64_t>(exp), static_cast<std::uint64_t>(mod)));
}
inline std::int64_t mod_inverse(std::int64_t a, std::int64_t m) {
  if (m < 1) return int_invalid;
  if (m == 1) return 0;
  auto [g, x, y] = extended_gcd(((a % m) + m) % m, m);
  (void)y;
  if (g != 1) return int_invalid;
  return ((x % m) + m) % m;
}
inline std::int64_t jacobi(std::int64_t a, std::int64_t n) {
  if (n < 1 || (n & 1) == 0) return int_invalid;
  a %= n;
  if (a < 0) a += n;
  std::int64_t result = 1;
  while (a != 0) {
    while ((a & 1) == 0) {
      a >>= 1;
      std::int64_t r = n & 7;
      if (r == 3 || r == 5) result = -result;
    }
    std::swap(a, n);
    if ((a & 3) == 3 && (n & 3) == 3) result = -result;
    a %= n;
  }
  return n == 1 ? result : 0;
}
inline std::int64_t legendre(std::int64_t a, std::int64_t p) {
  if (p < 3 || (p & 1) == 0 || !is_prime(p)) return int_invalid;
  return jacobi(a, p);
}
inline bool is_quadratic_residue(std::int64_t a, std::int64_t n) {
  if (n < 1) return false;
  for (auto& [p, e] : detail::nt::factor_pairs(static_cast<std::uint64_t>(n))) {
    std::int64_t am = ((a % n) + n) % n;
    if (!detail::nt::prime_power_has_root(p, e, static_cast<std::uint64_t>(am))) return false;
  }
  return true;
}
inline std::int64_t mod_sqrt(std::int64_t a, std::int64_t p) {
  if (p < 2 || !is_prime(p)) return int_invalid;
  std::int64_t am = ((a % p) + p) % p;
  if (p == 2) return am;
  auto r = detail::nt::tonelli(static_cast<std::uint64_t>(am), static_cast<std::uint64_t>(p));
  if (r == ~std::uint64_t{0}) return int_invalid;
  std::int64_t x = static_cast<std::int64_t>(r);
  return std::min(x, p - x);
}
inline std::int64_t multiplicative_order(std::int64_t a, std::int64_t n) {
  if (n < 1) return int_invalid;
  if (n == 1) return 1;
  std::int64_t am = ((a % n) + n) % n;
  if (gcd(am, n) != 1) return int_invalid;
  std::int64_t ord = carmichael_lambda(n);
  for (auto q : detail::nt::factor_pairs(static_cast<std::uint64_t>(ord))) {
    std::int64_t qq = static_cast<std::int64_t>(q.first);
    while (ord % qq == 0 && mod_pow(am, ord / qq, n) == 1) ord /= qq;
  }
  return ord;
}
inline std::int64_t primitive_root(std::int64_t n) {
  if (n < 1) return int_invalid;
  if (n == 1) return 0;
  if (n == 2) return 1;
  if (n == 4) return 3;
  auto fp = detail::nt::factor_pairs(static_cast<std::uint64_t>(n));
  bool ok = false;
  if (fp.size() == 1 && fp[0].first != 2) ok = true;
  if (fp.size() == 2 && fp[0].first == 2 && fp[0].second == 1) ok = true;
  if (!ok) return int_invalid;
  std::int64_t phi = euler_phi(n);
  auto qs = distinct_prime_factors(phi);
  for (std::int64_t g = 2; g < n; ++g) {
    if (gcd(g, n) != 1) continue;
    bool good = true;
    for (auto q : qs) if (mod_pow(g, phi / q, n) == 1) { good = false; break; }
    if (good) return g;
  }
  return int_invalid;
}
inline std::int64_t chinese_remainder(std::int64_t r1, std::int64_t m1, std::int64_t r2, std::int64_t m2) {
  using detail::nt::i128;
  if (m1 < 1 || m2 < 1) return int_invalid;
  auto [g, x, y] = extended_gcd(m1, m2);
  (void)y;
  i128 diff = static_cast<i128>(r2) - r1;
  if (diff % g != 0) return int_invalid;
  i128 l = static_cast<i128>(m1) / g * m2;
  if (l > INT64_MAX) return int_invalid;
  i128 m2g = m2 / g;
  i128 k = (diff / g % m2g) * (x % m2g) % m2g;
  i128 res = (static_cast<i128>(r1) + static_cast<i128>(m1) * k) % l;
  if (res < 0) res += l;
  return static_cast<std::int64_t>(res);
}
inline std::int64_t crt(std::span<const std::int64_t> residues, std::span<const std::int64_t> moduli) {
  if (residues.size() != moduli.size() || residues.empty()) return int_invalid;
  std::int64_t r = ((residues[0] % moduli[0]) + moduli[0]) % moduli[0], m = moduli[0];
  if (moduli[0] < 1) return int_invalid;
  for (std::size_t i = 1; i < residues.size(); ++i) {
    r = chinese_remainder(r, m, residues[i], moduli[i]);
    if (r == int_invalid) return r;
    m = lcm(m, moduli[i]);
    if (m == int_invalid) return m;
  }
  return r;
}

// ================================================================================================ digits and bases
inline std::int64_t digit_sum(std::int64_t n, std::int64_t base) {
  if (base < 2) return int_invalid;
  return detail::nt::digit_sum_u(detail::nt::abs_u(n), static_cast<std::uint64_t>(base));
}
inline std::int64_t digital_root(std::int64_t n) {
  std::uint64_t a = detail::nt::abs_u(n);
  return a == 0 ? 0 : static_cast<std::int64_t>(1 + (a - 1) % 9);
}
inline std::int64_t digit_count(std::int64_t n, std::int64_t base) {
  if (base < 2) return int_invalid;
  std::uint64_t a = detail::nt::abs_u(n), b = static_cast<std::uint64_t>(base);
  std::int64_t c = 1;
  while (a >= b) { a /= b; ++c; }
  return c;
}
inline std::int64_t reverse_digits(std::int64_t n) {
  std::uint64_t a = detail::nt::abs_u(n), r = 0;
  while (a) {
    if (r > (static_cast<std::uint64_t>(INT64_MAX) - a % 10) / 10) return int_invalid;
    r = r * 10 + a % 10;
    a /= 10;
  }
  return n < 0 ? -static_cast<std::int64_t>(r) : static_cast<std::int64_t>(r);
}
inline bool is_palindrome(std::int64_t n, std::int64_t base) {
  if (n < 0 || base < 2 || base > 36) return false;
  std::string s = detail::nt::to_base_u(static_cast<std::uint64_t>(n), static_cast<int>(base));
  return std::equal(s.begin(), s.begin() + static_cast<std::ptrdiff_t>(s.size() / 2), s.rbegin());
}
inline std::string to_base(std::int64_t n, std::int64_t base) {
  if (base < 2 || base > 36) return "";
  std::string s = detail::nt::to_base_u(detail::nt::abs_u(n), static_cast<int>(base));
  return n < 0 ? "-" + s : s;
}
inline std::int64_t from_base(std::string_view text, std::int64_t base) {
  if (base < 2 || base > 36 || text.empty()) return int_invalid;
  bool neg = false;
  std::size_t i = 0;
  if (text[0] == '-' || text[0] == '+') { neg = text[0] == '-'; i = 1; }
  if (i >= text.size()) return int_invalid;
  detail::nt::u128 v = 0;
  for (; i < text.size(); ++i) {
    char c = text[i];
    int d = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'z') ? c - 'a' + 10 : (c >= 'A' && c <= 'Z') ? c - 'A' + 10 : 99;
    if (d >= base) return int_invalid;
    v = v * static_cast<std::uint64_t>(base) + static_cast<std::uint64_t>(d);
    if (v > static_cast<detail::nt::u128>(INT64_MAX)) return int_invalid;
  }
  return neg ? -static_cast<std::int64_t>(v) : static_cast<std::int64_t>(v);
}
inline std::string to_roman(std::int64_t n) { return (n >= 1 && n <= 3999) ? detail::nt::roman_of(n) : std::string(); }
inline std::int64_t from_roman(std::string_view text) {
  if (text.empty()) return int_invalid;
  std::int64_t total = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    std::int64_t v = detail::nt::roman_value(text[i]);
    if (v == 0) return int_invalid;
    std::int64_t nx = i + 1 < text.size() ? detail::nt::roman_value(text[i + 1]) : 0;
    total += v < nx ? -v : v;
  }
  if (total < 1 || total > 3999 || detail::nt::roman_of(total) != text) return int_invalid;  // reject non-canonical forms
  return total;
}
inline bool is_happy(std::int64_t n) {
  if (n < 1) return false;
  std::uint64_t x = static_cast<std::uint64_t>(n);
  for (int guard = 0; guard < 1000; ++guard) {
    if (x == 1) return true;
    if (x == 4) return false;
    std::uint64_t s = 0;
    while (x) { std::uint64_t d = x % 10; s += d * d; x /= 10; }
    x = s;
  }
  return false;
}
inline bool is_harshad(std::int64_t n) {
  if (n < 1) return false;
  return n % detail::nt::digit_sum_u(static_cast<std::uint64_t>(n), 10) == 0;
}
inline bool is_narcissistic(std::int64_t n) {
  if (n < 0) return false;
  std::int64_t k = digit_count(n, 10);
  detail::nt::i128 s = 0;
  std::uint64_t x = static_cast<std::uint64_t>(n);
  while (true) {
    std::int64_t d = static_cast<std::int64_t>(x % 10), p = 1;
    for (std::int64_t i = 0; i < k; ++i) p *= d;
    s += p;
    x /= 10;
    if (x == 0) break;
  }
  return s == n;
}
inline std::int64_t collatz_steps(std::int64_t n) {
  if (n < 1) return int_invalid;
  detail::nt::u128 x = static_cast<detail::nt::u128>(n);
  std::int64_t steps = 0;
  while (x != 1) {
    x = (x & 1) ? 3 * x + 1 : x >> 1;
    if (++steps > 100000) return int_invalid;
  }
  return steps;
}
inline std::int64_t collatz_peak(std::int64_t n) {
  if (n < 1) return int_invalid;
  detail::nt::u128 x = static_cast<detail::nt::u128>(n), peak = x;
  std::int64_t steps = 0;
  while (x != 1) {
    x = (x & 1) ? 3 * x + 1 : x >> 1;
    if (x > peak) peak = x;
    if (++steps > 100000) return int_invalid;
  }
  return peak > static_cast<detail::nt::u128>(INT64_MAX) ? int_invalid : static_cast<std::int64_t>(peak);
}

// ================================================================================================ integer sequences
inline std::int64_t fibonacci(std::int64_t n) {
  std::int64_t m = n < 0 ? -n : n;
  if (m > 92) return int_invalid;
  std::int64_t a = 0, b = 1;
  for (std::int64_t i = 0; i < m; ++i) { std::int64_t t = a + b; a = b; b = t; }
  return (n < 0 && m % 2 == 0) ? -a : a;
}
inline double fibonacci_f(std::int64_t n) {
  if (n < 0) return NaN;
  if (n > 1476) return Inf;
  // fast doubling on (F(k), F(k+1))
  double a = 0.0, b = 1.0;
  for (int bit = 62; bit >= 0; --bit) {
    double c = a * (2.0 * b - a), d = a * a + b * b;
    if ((n >> bit) & 1) { a = d; b = c + d; } else { a = c; b = d; }
  }
  return a;
}
inline std::int64_t lucas(std::int64_t n) {
  std::int64_t m = n < 0 ? -n : n;
  if (m > 90) return int_invalid;
  std::int64_t a = 2, b = 1;
  for (std::int64_t i = 0; i < m; ++i) { std::int64_t t = a + b; a = b; b = t; }
  return (n < 0 && m % 2 == 1) ? -a : a;
}
inline std::int64_t tribonacci(std::int64_t n) {
  if (n < 0) return int_invalid;
  std::int64_t a = 0, b = 0, c = 1;
  if (n == 0 || n == 1) return 0;
  for (std::int64_t i = 2; i < n; ++i) {
    std::int64_t t;
    if (__builtin_add_overflow(a, b, &t) || __builtin_add_overflow(t, c, &t)) return int_invalid;
    a = b; b = c; c = t;
  }
  return c;
}
inline std::int64_t pell(std::int64_t n) {
  if (n < 0) return int_invalid;
  std::int64_t a = 0, b = 1;
  for (std::int64_t i = 0; i < n; ++i) {
    std::int64_t t;
    if (__builtin_mul_overflow(b, std::int64_t{2}, &t) || __builtin_add_overflow(t, a, &t)) return int_invalid;
    a = b; b = t;
  }
  return a;
}
inline std::int64_t jacobsthal(std::int64_t n) {
  if (n < 0) return int_invalid;
  std::int64_t a = 0, b = 1;
  for (std::int64_t i = 0; i < n; ++i) {
    std::int64_t t, t2;
    if (__builtin_mul_overflow(a, std::int64_t{2}, &t2) || __builtin_add_overflow(b, t2, &t)) return int_invalid;
    a = b; b = t;
  }
  return a;
}
inline std::int64_t padovan(std::int64_t n) {
  if (n < 0) return int_invalid;
  std::int64_t a = 1, b = 1, c = 1;  // P(0), P(1), P(2)
  if (n < 3) return 1;
  for (std::int64_t i = 3; i <= n; ++i) {
    std::int64_t t;
    if (__builtin_add_overflow(a, b, &t)) return int_invalid;
    a = b; b = c; c = t;
  }
  return c;
}
inline double bernoulli_number(std::int64_t n) {
  if (n < 0) return NaN;
  if (n == 1) return -0.5;
  if (n > 1 && (n & 1)) return 0.0;
  if (n <= 60) return detail::nt::kBernoulli[n / 2];
  if (n > 260) return (n / 2) % 2 == 0 ? -Inf : Inf;
  // |B_2k| = 2 (2k)! zeta(2k) / (2 pi)^(2k)
  double x = static_cast<double>(n);
  double lg = 0.69314718055994531 + detail::nt::lgamma_pos(x + 1.0) - x * 1.8378770664093455;
  double zeta = 1.0 + std::pow(2.0, -x) + std::pow(3.0, -x);
  double mag = std::exp(lg) * zeta;
  return ((n / 2) % 2 == 0) ? -mag : mag;
}
inline std::int64_t partition_count(std::int64_t n) {
  if (n < 0 || n > 405) return int_invalid;
  std::vector<detail::nt::i128> p(static_cast<std::size_t>(n) + 1, 0);
  p[0] = 1;
  for (std::int64_t m = 1; m <= n; ++m) {
    detail::nt::i128 s = 0;
    for (std::int64_t k = 1;; ++k) {
      std::int64_t g1 = k * (3 * k - 1) / 2, g2 = k * (3 * k + 1) / 2;
      if (g1 > m) break;
      detail::nt::i128 t = p[static_cast<std::size_t>(m - g1)] + (g2 <= m ? p[static_cast<std::size_t>(m - g2)] : 0);
      s += (k & 1) ? t : -t;
    }
    p[static_cast<std::size_t>(m)] = s;
  }
  return detail::nt::fit(p[static_cast<std::size_t>(n)]);
}
inline std::int64_t partitions_distinct(std::int64_t n) {
  if (n < 0 || n > 600) return int_invalid;
  std::vector<detail::nt::i128> q(static_cast<std::size_t>(n) + 1, 0);
  q[0] = 1;
  for (std::int64_t part = 1; part <= n; ++part)
    for (std::int64_t s = n; s >= part; --s) q[static_cast<std::size_t>(s)] += q[static_cast<std::size_t>(s - part)];
  return detail::nt::fit(q[static_cast<std::size_t>(n)]);
}

// ================================================================================================ figurate numbers
inline std::int64_t polygonal_number(std::int64_t n, std::int64_t sides) {
  if (sides < 3) return int_invalid;
  detail::nt::i128 v = (static_cast<detail::nt::i128>(sides - 2) * n * n - static_cast<detail::nt::i128>(sides - 4) * n) / 2;
  return detail::nt::fit(v);
}
inline std::int64_t triangular(std::int64_t n) { return polygonal_number(n, 3); }
inline std::int64_t pentagonal(std::int64_t n) { return polygonal_number(n, 5); }
inline std::int64_t hexagonal(std::int64_t n) { return polygonal_number(n, 6); }
inline std::int64_t heptagonal(std::int64_t n) { return polygonal_number(n, 7); }
inline std::int64_t octagonal(std::int64_t n) { return polygonal_number(n, 8); }
inline std::int64_t pronic(std::int64_t n) { return detail::nt::fit(static_cast<detail::nt::i128>(n) * (n + 1)); }
inline std::int64_t tetrahedral(std::int64_t n) { return detail::nt::fit(static_cast<detail::nt::i128>(n) * (n + 1) * (n + 2) / 6); }
inline std::int64_t square_pyramidal(std::int64_t n) { return detail::nt::fit(static_cast<detail::nt::i128>(n) * (n + 1) * (2 * n + 1) / 6); }
inline bool is_polygonal(std::int64_t x, std::int64_t sides) {
  using namespace detail::nt;
  if (x < 1 || sides < 3) return false;
  i128 disc = static_cast<i128>(sides - 4) * (sides - 4) + 8 * static_cast<i128>(sides - 2) * x;
  i128 r = static_cast<i128>(std::sqrt(static_cast<long double>(disc)));
  while (r * r > disc) --r;
  while ((r + 1) * (r + 1) <= disc) ++r;
  if (r * r != disc) return false;
  i128 num = static_cast<i128>(sides - 4) + r, den = 2 * static_cast<i128>(sides - 2);
  return num > 0 && num % den == 0;
}
inline bool is_triangular(std::int64_t x) { return is_polygonal(x, 3); }
inline bool is_pentagonal(std::int64_t x) { return is_polygonal(x, 5); }
inline bool is_hexagonal(std::int64_t x) { return is_polygonal(x, 6); }
inline bool is_pronic(std::int64_t x) {
  if (x < 0) return false;
  std::uint64_t r = detail::nt::isqrt_u(static_cast<std::uint64_t>(x));
  return r * (r + 1) == static_cast<std::uint64_t>(x);
}

// ================================================================================================ rational approximation
inline std::vector<std::int64_t> continued_fraction(double x, std::int64_t terms) {
  std::vector<std::int64_t> out;
  if (!is_finite(x) || terms < 1) return out;
  double y = x;
  for (std::int64_t i = 0; i < terms; ++i) {
    double a = std::floor(y);
    if (std::fabs(a) > 9.0e18) break;
    out.push_back(static_cast<std::int64_t>(a));
    double fr = y - a;
    if (fr < 1e-12) break;
    y = 1.0 / fr;
  }
  return out;
}
// Best rational approximation p/q to x with q <= max_den (closest fraction; ties favour the smaller denominator).
inline std::tuple<std::int64_t, std::int64_t> rational_approx(double x, std::int64_t max_den) {
  if (!is_finite(x) || max_den < 1 || std::fabs(x) > 9.0e18) return {int_invalid, int_invalid};
  using detail::nt::i128;
  double ax = std::fabs(x);
  i128 p0 = 0, q0 = 1, p1 = 1, q1 = 0;
  double y = ax;
  for (int i = 0; i < 64; ++i) {
    double af = std::floor(y);
    i128 a = static_cast<i128>(af);
    i128 q2 = q0 + a * q1;
    if (q2 > max_den) {
      // best semiconvergent: largest k with q0 + k q1 <= max_den, compared with the last convergent
      i128 k = (max_den - q0) / q1;
      i128 ps = p0 + k * p1, qs = q0 + k * q1;
      double e1 = std::fabs(ax - static_cast<double>(p1) / static_cast<double>(q1));
      double e2 = std::fabs(ax - static_cast<double>(ps) / static_cast<double>(qs));
      if (k >= 1 && e2 < e1) { p1 = ps; q1 = qs; }
      break;
    }
    i128 p2 = p0 + a * p1;
    p0 = p1; q0 = q1; p1 = p2; q1 = q2;
    double fr = y - af;
    if (fr < 1e-13 * std::max(1.0, y)) break;
    y = 1.0 / fr;
  }
  std::int64_t p = static_cast<std::int64_t>(p1), q = static_cast<std::int64_t>(q1);
  return {x < 0 ? -p : p, q};
}

}  // namespace scrub::math
