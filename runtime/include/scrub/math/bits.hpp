// Bit-level integer operations. All functions view an int as its 64-bit two's complement pattern.
// Invalid input (bad bit index, negative shift, overflow) returns int_invalid (INT64_MIN) for int results.
#pragma once
#include <bit>
#include <cstdint>
#include <limits>

#include "../core.hpp"

namespace scrub::math {

// Marker returned by int-valued functions when the input is invalid or the exact result does not fit in 64 bits.
inline constexpr std::int64_t int_invalid = std::numeric_limits<std::int64_t>::min();

namespace detail::bits {
inline constexpr std::uint64_t u(std::int64_t x) { return static_cast<std::uint64_t>(x); }
inline constexpr std::int64_t s(std::uint64_t x) { return static_cast<std::int64_t>(x); }
}  // namespace detail::bits

inline std::int64_t popcount(std::int64_t x) { return std::popcount(detail::bits::u(x)); }
inline std::int64_t parity(std::int64_t x) { return std::popcount(detail::bits::u(x)) & 1; }
inline std::int64_t clz(std::int64_t x) { return std::countl_zero(detail::bits::u(x)); }
inline std::int64_t ctz(std::int64_t x) { return std::countr_zero(detail::bits::u(x)); }
inline std::int64_t leading_ones(std::int64_t x) { return std::countl_one(detail::bits::u(x)); }
inline std::int64_t trailing_ones(std::int64_t x) { return std::countr_one(detail::bits::u(x)); }

inline std::int64_t bit_length(std::int64_t x) {
  std::uint64_t m = x < 0 ? (~detail::bits::u(x) + 1) : detail::bits::u(x);  // |x|, INT64_MIN -> 2^63
  return 64 - std::countl_zero(m);
}

inline std::int64_t highest_bit_index(std::int64_t x) { return x == 0 ? -1 : 63 - std::countl_zero(detail::bits::u(x)); }
inline std::int64_t lowest_bit_index(std::int64_t x) { return x == 0 ? -1 : std::countr_zero(detail::bits::u(x)); }
inline std::int64_t lowest_set_bit(std::int64_t x) { return detail::bits::s(detail::bits::u(x) & (~detail::bits::u(x) + 1)); }
inline std::int64_t highest_set_bit(std::int64_t x) {
  return x == 0 ? 0 : detail::bits::s(std::uint64_t{1} << (63 - std::countl_zero(detail::bits::u(x))));
}

inline std::int64_t rotl(std::int64_t x, std::int64_t k) {
  return detail::bits::s(std::rotl(detail::bits::u(x), static_cast<int>(((k % 64) + 64) % 64)));
}
inline std::int64_t rotr(std::int64_t x, std::int64_t k) {
  return detail::bits::s(std::rotr(detail::bits::u(x), static_cast<int>(((k % 64) + 64) % 64)));
}

inline std::int64_t shift_left(std::int64_t x, std::int64_t k) {
  if (k < 0) return int_invalid;
  if (k >= 64) return 0;
  return detail::bits::s(detail::bits::u(x) << k);
}
inline std::int64_t shift_right(std::int64_t x, std::int64_t k) {
  if (k < 0) return int_invalid;
  if (k >= 64) return x < 0 ? -1 : 0;
  return x >> k;  // arithmetic on all supported compilers
}
inline std::int64_t shift_right_logical(std::int64_t x, std::int64_t k) {
  if (k < 0) return int_invalid;
  if (k >= 64) return 0;
  return detail::bits::s(detail::bits::u(x) >> k);
}

inline std::int64_t bit_and(std::int64_t a, std::int64_t b) { return a & b; }
inline std::int64_t bit_or(std::int64_t a, std::int64_t b) { return a | b; }
inline std::int64_t bit_xor(std::int64_t a, std::int64_t b) { return a ^ b; }
inline std::int64_t bit_not(std::int64_t a) { return ~a; }
inline std::int64_t bit_andnot(std::int64_t a, std::int64_t b) { return a & ~b; }
inline std::int64_t bit_xnor(std::int64_t a, std::int64_t b) { return ~(a ^ b); }

inline std::int64_t gray_code(std::int64_t n) {
  if (n < 0) return int_invalid;
  return n ^ (n >> 1);
}
inline std::int64_t gray_decode(std::int64_t g) {
  if (g < 0) return int_invalid;
  std::uint64_t x = detail::bits::u(g);
  for (int sh = 1; sh < 64; sh <<= 1) x ^= x >> sh;
  return detail::bits::s(x);
}

inline std::int64_t bit_reverse(std::int64_t x) {
  std::uint64_t v = detail::bits::u(x), r = 0;
  for (int i = 0; i < 64; ++i) { r = (r << 1) | (v & 1); v >>= 1; }
  return detail::bits::s(r);
}
inline std::int64_t bit_reverse_n(std::int64_t x, std::int64_t nbits) {
  if (nbits < 0 || nbits > 64) return int_invalid;
  std::uint64_t v = detail::bits::u(x), r = 0;
  for (std::int64_t i = 0; i < nbits; ++i) { r = (r << 1) | (v & 1); v >>= 1; }
  return detail::bits::s(r);
}
inline std::int64_t byte_swap(std::int64_t x) {
  std::uint64_t v = detail::bits::u(x), r = 0;
  for (int i = 0; i < 8; ++i) { r = (r << 8) | (v & 0xFF); v >>= 8; }
  return detail::bits::s(r);
}

inline bool is_power_of_two(std::int64_t x) { return x > 0 && (x & (x - 1)) == 0; }
inline std::int64_t next_power_of_two(std::int64_t x) {
  if (x <= 1) return 1;
  if (x > (std::int64_t{1} << 62)) return int_invalid;
  return detail::bits::s(std::bit_ceil(detail::bits::u(x)));
}
inline std::int64_t prev_power_of_two(std::int64_t x) {
  if (x < 1) return int_invalid;
  return detail::bits::s(std::bit_floor(detail::bits::u(x)));
}

inline bool get_bit(std::int64_t x, std::int64_t i) { return i >= 0 && i < 64 && ((detail::bits::u(x) >> i) & 1) != 0; }
inline std::int64_t set_bit(std::int64_t x, std::int64_t i) {
  if (i < 0 || i > 63) return int_invalid;
  return detail::bits::s(detail::bits::u(x) | (std::uint64_t{1} << i));
}
inline std::int64_t clear_bit(std::int64_t x, std::int64_t i) {
  if (i < 0 || i > 63) return int_invalid;
  return detail::bits::s(detail::bits::u(x) & ~(std::uint64_t{1} << i));
}
inline std::int64_t flip_bit(std::int64_t x, std::int64_t i) {
  if (i < 0 || i > 63) return int_invalid;
  return detail::bits::s(detail::bits::u(x) ^ (std::uint64_t{1} << i));
}
inline std::int64_t bit_mask(std::int64_t n) {
  if (n < 0 || n > 64) return int_invalid;
  return n == 64 ? std::int64_t{-1} : detail::bits::s((std::uint64_t{1} << n) - 1);
}
inline std::int64_t extract_bits(std::int64_t x, std::int64_t lo, std::int64_t count) {
  if (lo < 0 || count < 0 || lo + count > 64) return int_invalid;
  if (count == 0) return 0;
  std::uint64_t v = detail::bits::u(x) >> lo;
  if (count < 64) v &= (std::uint64_t{1} << count) - 1;
  return detail::bits::s(v);
}
inline std::int64_t hamming_distance(std::int64_t a, std::int64_t b) { return std::popcount(detail::bits::u(a ^ b)); }

}  // namespace scrub::math
