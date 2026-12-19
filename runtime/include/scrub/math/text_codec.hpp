// Encodings, checksums and hashes over the UTF-8 bytes of a text: base64, hex, percent-encoding, CSV and JSON
// quoting, CRC-32, Adler-32, FNV-1a, djb2, SHA-1, SHA-256, plus Caesar/ROT13 and Luhn. Decoders return empty
// text for malformed input. Hashes are not for security-sensitive use beyond SHA-256 itself.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "../core.hpp"
#include "text_ops.hpp"

namespace scrub::math {
namespace detail::text {

inline constexpr std::array<std::uint32_t, 256> kCrcTable = [] {
  std::array<std::uint32_t, 256> t{};
  for (std::uint32_t i = 0; i < 256; ++i) {
    std::uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
    t[i] = c;
  }
  return t;
}();

inline constexpr char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
inline constexpr char kB64Url[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

inline std::string b64_encode(std::string_view s, const char* alpha, bool pad) {
  std::string out;
  out.reserve((s.size() + 2) / 3 * 4);
  std::size_t i = 0;
  for (; i + 2 < s.size(); i += 3) {
    const std::uint32_t v = (static_cast<unsigned char>(s[i]) << 16) | (static_cast<unsigned char>(s[i + 1]) << 8) | static_cast<unsigned char>(s[i + 2]);
    out.push_back(alpha[v >> 18]); out.push_back(alpha[(v >> 12) & 63]); out.push_back(alpha[(v >> 6) & 63]); out.push_back(alpha[v & 63]);
  }
  const std::size_t rest = s.size() - i;
  if (rest == 1) {
    const std::uint32_t v = static_cast<unsigned char>(s[i]) << 16;
    out.push_back(alpha[v >> 18]); out.push_back(alpha[(v >> 12) & 63]);
    if (pad) out += "==";
  } else if (rest == 2) {
    const std::uint32_t v = (static_cast<unsigned char>(s[i]) << 16) | (static_cast<unsigned char>(s[i + 1]) << 8);
    out.push_back(alpha[v >> 18]); out.push_back(alpha[(v >> 12) & 63]); out.push_back(alpha[(v >> 6) & 63]);
    if (pad) out += "=";
  }
  return out;
}
inline std::string b64_decode(std::string_view s, const char* alpha) {
  std::string clean;
  for (char ch : s) if (!(ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r')) clean.push_back(ch);
  std::size_t pads = 0;
  while (!clean.empty() && clean.back() == '=') { clean.pop_back(); ++pads; }
  if (pads > 2 || (pads > 0 && (clean.size() + pads) % 4 != 0) || clean.size() % 4 == 1) return {};
  std::string out;
  out.reserve(clean.size() / 4 * 3 + 2);
  std::uint32_t acc = 0;
  int bits = 0;
  for (char ch : clean) {
    const char* p = static_cast<const char*>(std::char_traits<char>::find(alpha, 64, ch));
    if (!p) return {};
    acc = (acc << 6) | static_cast<std::uint32_t>(p - alpha);
    bits += 6;
    if (bits >= 8) { bits -= 8; out.push_back(static_cast<char>((acc >> bits) & 0xFF)); }
  }
  return out;
}

inline int hex_val(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
inline std::string to_hex(const unsigned char* p, std::size_t n) {
  static const char* d = "0123456789abcdef";
  std::string out;
  out.reserve(n * 2);
  for (std::size_t i = 0; i < n; ++i) { out.push_back(d[p[i] >> 4]); out.push_back(d[p[i] & 15]); }
  return out;
}
inline std::uint32_t rotl(std::uint32_t x, int k) { return (x << k) | (x >> (32 - k)); }
inline std::uint32_t rotr(std::uint32_t x, int k) { return (x >> k) | (x << (32 - k)); }

inline std::array<unsigned char, 32> sha256_digest(std::string_view msg) {
  static constexpr std::uint32_t K[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
      0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
      0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
      0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
      0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
      0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
  std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::string data(msg);
  data.push_back(static_cast<char>(0x80));
  while (data.size() % 64 != 56) data.push_back('\0');
  const std::uint64_t bitlen = static_cast<std::uint64_t>(msg.size()) * 8;
  for (int i = 7; i >= 0; --i) data.push_back(static_cast<char>((bitlen >> (8 * i)) & 0xFF));
  for (std::size_t off = 0; off < data.size(); off += 64) {
    std::uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
      const unsigned char* p = reinterpret_cast<const unsigned char*>(data.data()) + off + 4 * static_cast<std::size_t>(i);
      w[i] = (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    }
    for (int i = 16; i < 64; ++i) {
      const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
      const std::uint32_t ch = (e & f) ^ (~e & g);
      const std::uint32_t t1 = hh + S1 + ch + K[i] + w[i];
      const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
      const std::uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
      const std::uint32_t t2 = S0 + mj;
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  std::array<unsigned char, 32> out{};
  for (int i = 0; i < 8; ++i)
    for (int k = 0; k < 4; ++k) out[static_cast<std::size_t>(4 * i + k)] = static_cast<unsigned char>(h[i] >> (24 - 8 * k));
  return out;
}

inline std::array<unsigned char, 20> sha1_digest(std::string_view msg) {
  std::uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
  std::string data(msg);
  data.push_back(static_cast<char>(0x80));
  while (data.size() % 64 != 56) data.push_back('\0');
  const std::uint64_t bitlen = static_cast<std::uint64_t>(msg.size()) * 8;
  for (int i = 7; i >= 0; --i) data.push_back(static_cast<char>((bitlen >> (8 * i)) & 0xFF));
  for (std::size_t off = 0; off < data.size(); off += 64) {
    std::uint32_t w[80];
    for (int i = 0; i < 16; ++i) {
      const unsigned char* p = reinterpret_cast<const unsigned char*>(data.data()) + off + 4 * static_cast<std::size_t>(i);
      w[i] = (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | std::uint32_t(p[3]);
    }
    for (int i = 16; i < 80; ++i) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; ++i) {
      std::uint32_t f, k;
      if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
      else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
      else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
      else { f = b ^ c ^ d; k = 0xCA62C1D6; }
      const std::uint32_t t = rotl(a, 5) + f + e + k + w[i];
      e = d; d = c; c = rotl(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
  }
  std::array<unsigned char, 20> out{};
  for (int i = 0; i < 5; ++i)
    for (int k = 0; k < 4; ++k) out[static_cast<std::size_t>(4 * i + k)] = static_cast<unsigned char>(h[i] >> (24 - 8 * k));
  return out;
}

}  // namespace detail::text

// ---------------------------------------------------------------------------------------------- base64 / hex / url

inline std::string base64_encode(std::string_view s) { return detail::text::b64_encode(s, detail::text::kB64, true); }
inline std::string base64_decode(std::string_view s) { return detail::text::b64_decode(s, detail::text::kB64); }
inline std::string base64url_encode(std::string_view s) { return detail::text::b64_encode(s, detail::text::kB64Url, false); }
inline std::string base64url_decode(std::string_view s) { return detail::text::b64_decode(s, detail::text::kB64Url); }
inline std::string hex_encode(std::string_view s) {
  return detail::text::to_hex(reinterpret_cast<const unsigned char*>(s.data()), s.size());
}
inline std::string hex_decode(std::string_view s) {
  using namespace detail::text;
  if (s.size() % 2 != 0) return {};
  std::string out;
  out.reserve(s.size() / 2);
  for (std::size_t i = 0; i < s.size(); i += 2) {
    const int a = hex_val(s[i]), b = hex_val(s[i + 1]);
    if (a < 0 || b < 0) return {};
    out.push_back(static_cast<char>(a * 16 + b));
  }
  return out;
}
inline std::string url_encode(std::string_view s) {
  static const char* d = "0123456789ABCDEF";
  std::string out;
  for (char ch : s) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~') out.push_back(ch);
    else { out.push_back('%'); out.push_back(d[c >> 4]); out.push_back(d[c & 15]); }
  }
  return out;
}
namespace detail::text {
inline std::string url_decode_impl(std::string_view s, bool plus) {
  std::string out;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size() && hex_val(s[i + 1]) >= 0 && hex_val(s[i + 2]) >= 0) {
      out.push_back(static_cast<char>(hex_val(s[i + 1]) * 16 + hex_val(s[i + 2])));
      i += 2;
    } else if (plus && s[i] == '+') out.push_back(' ');
    else out.push_back(s[i]);
  }
  return out;
}
}  // namespace detail::text
inline std::string url_decode(std::string_view s) { return detail::text::url_decode_impl(s, false); }
inline std::string url_decode_form(std::string_view s) { return detail::text::url_decode_impl(s, true); }

// ---------------------------------------------------------------------------------------------- CSV / JSON quoting

inline std::string csv_field(std::string_view s) {
  const bool need = !s.empty() && (s.find_first_of(",\"\r\n") != std::string_view::npos || s.front() == ' ' || s.back() == ' ');
  if (!need) return std::string(s);
  std::string out = "\"";
  for (char ch : s) { if (ch == '"') out.push_back('"'); out.push_back(ch); }
  out.push_back('"');
  return out;
}
inline std::string csv_line(std::span<const std::string> fields) {
  std::string out;
  for (std::size_t i = 0; i < fields.size(); ++i) {
    if (i) out.push_back(',');
    out += csv_field(fields[i]);
  }
  return out;
}
inline std::vector<std::string> csv_parse_line(std::string_view line) {
  std::vector<std::string> out;
  std::string cur;
  bool quoted = false, was_quoted = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    const char ch = line[i];
    if (quoted) {
      if (ch == '"') {
        if (i + 1 < line.size() && line[i + 1] == '"') { cur.push_back('"'); ++i; }
        else quoted = false;
      } else cur.push_back(ch);
    } else if (ch == '"' && cur.empty() && !was_quoted) { quoted = true; was_quoted = true; }
    else if (ch == ',') { out.push_back(std::move(cur)); cur.clear(); was_quoted = false; }
    else cur.push_back(ch);
  }
  out.push_back(std::move(cur));
  return out;
}
inline std::string json_quote(std::string_view s) {
  static const char* d = "0123456789abcdef";
  std::string out = "\"";
  for (char ch : s) {
    const unsigned char c = static_cast<unsigned char>(ch);
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      default:
        if (c < 0x20) { out += "\\u00"; out.push_back(d[c >> 4]); out.push_back(d[c & 15]); }
        else out.push_back(ch);
    }
  }
  out.push_back('"');
  return out;
}

// ---------------------------------------------------------------------------------------------- checksums and hashes

inline std::int64_t crc32(std::string_view s) {
  std::uint32_t c = 0xFFFFFFFFu;
  for (char ch : s) c = detail::text::kCrcTable[(c ^ static_cast<unsigned char>(ch)) & 0xFF] ^ (c >> 8);
  return static_cast<std::int64_t>(c ^ 0xFFFFFFFFu);
}
inline std::int64_t adler32(std::string_view s) {
  std::uint32_t a = 1, b = 0;
  for (char ch : s) { a = (a + static_cast<unsigned char>(ch)) % 65521u; b = (b + a) % 65521u; }
  return static_cast<std::int64_t>((b << 16) | a);
}
inline std::int64_t fnv1a(std::string_view s) {
  std::uint32_t h = 2166136261u;
  for (char ch : s) { h ^= static_cast<unsigned char>(ch); h *= 16777619u; }
  return static_cast<std::int64_t>(h);
}
inline std::int64_t fnv1a_64(std::string_view s) {
  std::uint64_t h = 14695981039346656037ull;
  for (char ch : s) { h ^= static_cast<unsigned char>(ch); h *= 1099511628211ull; }
  return static_cast<std::int64_t>(h);
}
inline std::int64_t djb2(std::string_view s) {
  std::uint32_t h = 5381u;
  for (char ch : s) h = h * 33u + static_cast<unsigned char>(ch);
  return static_cast<std::int64_t>(h);
}
inline std::string sha256(std::string_view s) {
  const auto d = detail::text::sha256_digest(s);
  return detail::text::to_hex(d.data(), d.size());
}
inline std::string sha1(std::string_view s) {
  const auto d = detail::text::sha1_digest(s);
  return detail::text::to_hex(d.data(), d.size());
}

// ---------------------------------------------------------------------------------------------- ciphers, bytes, Luhn

inline std::string caesar(std::string_view s, std::int64_t shift) {
  const int k = static_cast<int>(((shift % 26) + 26) % 26);
  std::string out(s);
  for (char& ch : out) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>('a' + (ch - 'a' + k) % 26);
    else if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>('A' + (ch - 'A' + k) % 26);
  }
  return out;
}
inline std::string rot13(std::string_view s) { return caesar(s, 13); }
inline std::string atbash(std::string_view s) {
  std::string out(s);
  for (char& ch : out) {
    if (ch >= 'a' && ch <= 'z') ch = static_cast<char>('z' - (ch - 'a'));
    else if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>('Z' - (ch - 'A'));
  }
  return out;
}
inline std::vector<std::int64_t> text_to_bytes(std::string_view s) {
  std::vector<std::int64_t> out;
  out.reserve(s.size());
  for (char ch : s) out.push_back(static_cast<unsigned char>(ch));
  return out;
}
inline std::string bytes_to_text(std::span<const std::int64_t> bytes) {
  std::string out;
  out.reserve(bytes.size());
  for (std::int64_t b : bytes) {
    if (b < 0 || b > 255) return {};
    out.push_back(static_cast<char>(static_cast<unsigned char>(b)));
  }
  return out;
}
inline bool luhn_valid(std::string_view s) {
  int sum = 0;
  std::size_t digits = 0;
  bool dbl = false;
  for (std::size_t i = s.size(); i-- > 0;) {
    const char ch = s[i];
    if (ch == ' ' || ch == '-') continue;
    if (ch < '0' || ch > '9') return false;
    int d = ch - '0';
    if (dbl) { d *= 2; if (d > 9) d -= 9; }
    sum += d;
    dbl = !dbl;
    ++digits;
  }
  return digits >= 2 && sum % 10 == 0;
}

}  // namespace scrub::math
