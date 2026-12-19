// Core text operations: UTF-8 aware case, trimming, searching, slicing, padding, splitting, predicates,
// identifier styles, cleaning and comparison. Text is std::string_view in, std::string out. Indexes count
// Unicode code points, not bytes. Invalid UTF-8 never crashes: a stray byte is treated as one code point
// and is copied through unchanged. Case mapping covers ASCII, Latin-1, Latin Extended-A, Latin Extended
// Additional (Vietnamese), Greek and Cyrillic; other scripts pass through unchanged.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "../core.hpp"

namespace scrub::math {
namespace detail::text {

using cp_t = std::uint32_t;
inline constexpr cp_t kStray = 0x110000u;                 // stray byte b is held as kStray + b
inline constexpr std::size_t kMaxOut = std::size_t(64) << 20;  // outputs above 64 MiB become empty

// Decodes the code point at s[i] (i < s.size()); returns its byte length (>= 1).
inline std::size_t decode(std::string_view s, std::size_t i, cp_t& cp) noexcept {
  const unsigned char c = static_cast<unsigned char>(s[i]);
  if (c < 0x80) { cp = c; return 1; }
  std::size_t need = 0;
  cp_t v = 0, minv = 0;
  if (c >= 0xC2 && c <= 0xDF) { need = 1; v = c & 0x1Fu; minv = 0x80; }
  else if (c >= 0xE0 && c <= 0xEF) { need = 2; v = c & 0x0Fu; minv = 0x800; }
  else if (c >= 0xF0 && c <= 0xF4) { need = 3; v = c & 0x07u; minv = 0x10000; }
  else { cp = kStray + c; return 1; }
  if (i + need >= s.size()) { cp = kStray + c; return 1; }
  for (std::size_t k = 1; k <= need; ++k) {
    const unsigned char d = static_cast<unsigned char>(s[i + k]);
    if ((d & 0xC0) != 0x80) { cp = kStray + c; return 1; }
    v = (v << 6) | (d & 0x3Fu);
  }
  if (v < minv || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) { cp = kStray + c; return 1; }
  cp = v;
  return need + 1;
}

inline void append_cp(std::string& out, cp_t cp) {
  if (cp >= kStray) { out.push_back(static_cast<char>(cp - kStray)); return; }
  if (cp < 0x80) out.push_back(static_cast<char>(cp));
  else if (cp < 0x800) { out.push_back(static_cast<char>(0xC0 | (cp >> 6))); out.push_back(static_cast<char>(0x80 | (cp & 0x3F))); }
  else if (cp < 0x10000) {
    out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  } else {
    out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
    out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
  }
}

inline std::vector<cp_t> to_cps(std::string_view s) {
  std::vector<cp_t> v;
  v.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); v.push_back(c); }
  return v;
}
inline std::string from_cps(const cp_t* b, const cp_t* e) {
  std::string out;
  out.reserve(static_cast<std::size_t>(e - b));
  for (; b != e; ++b) append_cp(out, *b);
  return out;
}
inline std::string from_cps(const std::vector<cp_t>& v) { return from_cps(v.data(), v.data() + v.size()); }

inline std::size_t count_cps(std::string_view s) noexcept {
  std::size_t n = 0;
  for (std::size_t i = 0; i < s.size(); ++n) { cp_t c; i += decode(s, i, c); }
  return n;
}
// Byte offset of code point index k (0 <= k <= count; k == count gives s.size()); npos when k > count.
inline std::size_t byte_of(std::string_view s, std::int64_t k) noexcept {
  if (k < 0) return std::string_view::npos;
  std::size_t i = 0;
  for (std::int64_t n = 0; n < k; ++n) {
    if (i >= s.size()) return std::string_view::npos;
    cp_t c;
    i += decode(s, i, c);
  }
  return i;
}
// Code point index of the byte offset `off` (counts code points before it).
inline std::int64_t index_of_byte(std::string_view s, std::size_t off) noexcept {
  return static_cast<std::int64_t>(count_cps(s.substr(0, off)));
}

inline bool is_space_cp(cp_t c) noexcept {
  return (c >= 9 && c <= 13) || c == 32 || c == 0x85 || c == 0xA0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200A) ||
         c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}
inline bool is_digit_cp(cp_t c) noexcept { return c >= '0' && c <= '9'; }

inline cp_t lower_cp(cp_t c) noexcept {
  if (c < 0x80) return (c >= 'A' && c <= 'Z') ? c + 32 : c;
  if (c >= 0xC0 && c <= 0xDE) return c == 0xD7 ? c : c + 32;
  if (c >= 0x100 && c <= 0x137) return c == 0x130 ? c : ((c & 1) ? c : c + 1);
  if (c >= 0x139 && c <= 0x148) return (c & 1) ? c + 1 : c;
  if (c >= 0x14A && c <= 0x177) return (c & 1) ? c : c + 1;
  if (c == 0x178) return 0xFF;
  if (c >= 0x179 && c <= 0x17E) return (c & 1) ? c + 1 : c;
  if (c == 0x386) return 0x3AC;
  if (c >= 0x388 && c <= 0x38A) return c + 37;
  if (c == 0x38C) return 0x3CC;
  if (c == 0x38E || c == 0x38F) return c + 63;
  if (c >= 0x391 && c <= 0x3AB && c != 0x3A2) return c + 32;
  if (c >= 0x400 && c <= 0x40F) return c + 80;
  if (c >= 0x410 && c <= 0x42F) return c + 32;
  if ((c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) || (c >= 0x4D0 && c <= 0x52F)) return (c & 1) ? c : c + 1;
  if (c == 0x4C0) return 0x4CF;
  if (c >= 0x4C1 && c <= 0x4CE) return (c & 1) ? c + 1 : c;
  if ((c >= 0x1E00 && c <= 0x1E95) || (c >= 0x1EA0 && c <= 0x1EFF)) return (c & 1) ? c : c + 1;
  return c;
}
inline cp_t upper_cp(cp_t c) noexcept {
  if (c < 0x80) return (c >= 'a' && c <= 'z') ? c - 32 : c;
  if (c >= 0xE0 && c <= 0xFE) return c == 0xF7 ? c : c - 32;
  if (c == 0xFF) return 0x178;
  if (c >= 0x100 && c <= 0x137) return c == 0x131 ? 'I' : ((c & 1) ? c - 1 : c);
  if (c >= 0x139 && c <= 0x148) return (c & 1) ? c : c - 1;
  if (c >= 0x14A && c <= 0x177) return (c & 1) ? c - 1 : c;
  if (c >= 0x179 && c <= 0x17E) return (c & 1) ? c : c - 1;
  if (c == 0x17F) return 'S';
  if (c == 0x3AC) return 0x386;
  if (c >= 0x3AD && c <= 0x3AF) return c - 37;
  if (c == 0x3C2) return 0x3A3;
  if (c == 0x3CC) return 0x38C;
  if (c == 0x3CD || c == 0x3CE) return c - 63;
  if (c >= 0x3B1 && c <= 0x3CB) return c - 32;
  if (c >= 0x430 && c <= 0x44F) return c - 32;
  if (c >= 0x450 && c <= 0x45F) return c - 80;
  if ((c >= 0x460 && c <= 0x481) || (c >= 0x48A && c <= 0x4BF) || (c >= 0x4D0 && c <= 0x52F)) return (c & 1) ? c - 1 : c;
  if (c == 0x4CF) return 0x4C0;
  if (c >= 0x4C1 && c <= 0x4CE) return (c & 1) ? c : c - 1;
  if ((c >= 0x1E00 && c <= 0x1E95) || (c >= 0x1EA0 && c <= 0x1EFF)) return (c & 1) ? c - 1 : c;
  return c;
}
inline bool is_upper_cp(cp_t c) noexcept { return lower_cp(c) != c; }
inline bool is_lower_cp(cp_t c) noexcept { return upper_cp(c) != c || c == 0xDF || c == 0xB5; }
inline bool is_alpha_cp(cp_t c) noexcept {
  if (c < 0x80) return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
  if (c == 0xAA || c == 0xB5 || c == 0xBA) return true;
  if (c >= 0xC0 && c <= 0x2C1) return c != 0xD7 && c != 0xF7;
  if (c >= 0x370 && c <= 0x3FF) {
    if (c <= 0x374 || c == 0x376 || c == 0x377 || c == 0x37A || (c >= 0x37B && c <= 0x37D) || c == 0x37F || c == 0x386) return true;
    return c >= 0x388 && c != 0x38B && c != 0x38D && c != 0x3A2 && c != 0x3F6;
  }
  if (c >= 0x400 && c <= 0x52F) return c <= 0x481 || c >= 0x48A;
  if (c >= 0x5D0 && c <= 0x5EA) return true;
  if (c >= 0x620 && c <= 0x64A) return true;
  if (c >= 0x3041 && c <= 0x3096) return true;
  if (c >= 0x30A1 && c <= 0x30FA) return true;
  if (c >= 0x3400 && c <= 0x4DBF) return true;
  if (c >= 0x4E00 && c <= 0x9FFF) return true;
  if (c >= 0xAC00 && c <= 0xD7A3) return true;
  if (c >= 0x1E00 && c <= 0x1EFF) return true;
  return false;
}
inline bool is_punct_ascii(cp_t c) noexcept {
  return (c >= 33 && c <= 47) || (c >= 58 && c <= 64) || (c >= 91 && c <= 96) || (c >= 123 && c <= 126);
}

// Latin-1 (U+00C0..U+00FF) and Latin Extended-A (U+0100..U+017F) to ASCII; nullptr = keep as is.
inline constexpr const char* kLatin1Ascii[64] = {
    "A", "A", "A", "A", "A", "A", "AE", "C", "E", "E", "E", "E", "I", "I", "I", "I",
    "D", "N", "O", "O", "O", "O", "O", nullptr, "O", "U", "U", "U", "U", "Y", "Th", "ss",
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", nullptr, "o", "u", "u", "u", "u", "y", "th", "y"};
inline constexpr const char* kExtAAscii[128] = {
    "A", "a", "A", "a", "A", "a", "C", "c", "C", "c", "C", "c", "C", "c", "D", "d",
    "D", "d", "E", "e", "E", "e", "E", "e", "E", "e", "E", "e", "G", "g", "G", "g",
    "G", "g", "G", "g", "H", "h", "H", "h", "I", "i", "I", "i", "I", "i", "I", "i",
    "I", "i", "IJ", "ij", "J", "j", "K", "k", "k", "L", "l", "L", "l", "L", "l", "L",
    "l", "L", "l", "N", "n", "N", "n", "N", "n", "'n", "N", "n", "O", "o", "O", "o",
    "O", "o", "OE", "oe", "R", "r", "R", "r", "R", "r", "S", "s", "S", "s", "S", "s",
    "S", "s", "T", "t", "T", "t", "T", "t", "U", "u", "U", "u", "U", "u", "U", "u",
    "U", "u", "U", "u", "W", "w", "Y", "y", "Y", "Z", "z", "Z", "z", "Z", "z", "s"};

inline const char* ascii_of(cp_t c) noexcept {
  if (c >= 0xC0 && c <= 0xFF) return kLatin1Ascii[c - 0xC0];
  if (c >= 0x100 && c <= 0x17F) return kExtAAscii[c - 0x100];
  switch (c) {
    case 0x218: return "S";
    case 0x219: return "s";
    case 0x21A: return "T";
    case 0x21B: return "t";
    default: return nullptr;
  }
}

// Start offset of the last code point that ends exactly at `end` (end > 0).
inline std::size_t prev_start(std::string_view s, std::size_t end) noexcept {
  std::size_t j = end - 1;
  const std::size_t lim = end >= 4 ? end - 4 : 0;
  while (j > lim && (static_cast<unsigned char>(s[j]) & 0xC0) == 0x80) --j;
  cp_t c;
  const std::size_t len = decode(s, j, c);
  return (j + len == end) ? j : end - 1;
}

inline std::vector<std::string> split_on(std::string_view s, std::string_view sep) {
  std::vector<std::string> out;
  if (sep.empty()) {
    for (std::size_t i = 0; i < s.size();) { cp_t c; const std::size_t l = decode(s, i, c); out.emplace_back(s.substr(i, l)); i += l; }
    return out;
  }
  std::size_t pos = 0;
  while (true) {
    const std::size_t f = s.find(sep, pos);
    if (f == std::string_view::npos) { out.emplace_back(s.substr(pos)); break; }
    out.emplace_back(s.substr(pos, f - pos));
    pos = f + sep.size();
  }
  return out;
}
inline std::vector<std::string> split_ws(std::string_view s) {
  std::vector<std::string> out;
  std::size_t start = std::string_view::npos;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    const std::size_t l = decode(s, i, c);
    if (is_space_cp(c)) {
      if (start != std::string_view::npos) { out.emplace_back(s.substr(start, i - start)); start = std::string_view::npos; }
    } else if (start == std::string_view::npos) start = i;
    i += l;
  }
  if (start != std::string_view::npos) out.emplace_back(s.substr(start));
  return out;
}

// Word pieces for snake_case & co: split at non-alphanumerics, lower->Upper, digit->Upper and ACRONYMWord boundaries.
inline std::vector<std::vector<cp_t>> identifier_words(std::string_view s) {
  const std::vector<cp_t> v = to_cps(s);
  std::vector<std::vector<cp_t>> words;
  std::vector<cp_t> cur;
  auto flush = [&] { if (!cur.empty()) { words.push_back(std::move(cur)); cur.clear(); } };
  for (std::size_t i = 0; i < v.size(); ++i) {
    const cp_t c = v[i];
    if (!(is_alpha_cp(c) || is_digit_cp(c))) { flush(); continue; }
    if (!cur.empty() && is_upper_cp(c)) {
      const cp_t p = v[i - 1];
      const bool next_lower = i + 1 < v.size() && is_lower_cp(v[i + 1]);
      if (is_lower_cp(p) || is_digit_cp(p) || (is_upper_cp(p) && next_lower)) flush();
    }
    cur.push_back(c);
  }
  flush();
  return words;
}

inline int natural_cmp(std::string_view a, std::string_view b, bool icase) {
  std::size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    const unsigned char x = static_cast<unsigned char>(a[i]), y = static_cast<unsigned char>(b[j]);
    if (x >= '0' && x <= '9' && y >= '0' && y <= '9') {
      std::size_t i2 = i, j2 = j;
      while (i2 < a.size() && a[i2] == '0') ++i2;
      while (j2 < b.size() && b[j2] == '0') ++j2;
      std::size_t i3 = i2, j3 = j2;
      while (i3 < a.size() && a[i3] >= '0' && a[i3] <= '9') ++i3;
      while (j3 < b.size() && b[j3] >= '0' && b[j3] <= '9') ++j3;
      const std::size_t la = i3 - i2, lb = j3 - j2;
      if (la != lb) return la < lb ? -1 : 1;
      const int c = a.substr(i2, la).compare(b.substr(j2, lb));
      if (c != 0) return c < 0 ? -1 : 1;
      i = i3;
      j = j3;
      continue;
    }
    cp_t ca, cb;
    const std::size_t la = decode(a, i, ca), lb = decode(b, j, cb);
    if (icase) { ca = lower_cp(ca); cb = lower_cp(cb); }
    if (ca != cb) return ca < cb ? -1 : 1;
    i += la;
    j += lb;
  }
  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return 0;
}

}  // namespace detail::text

// ---------------------------------------------------------------------------------------------- basics

inline std::int64_t text_length(std::string_view s) { return static_cast<std::int64_t>(detail::text::count_cps(s)); }
inline std::int64_t byte_length(std::string_view s) { return static_cast<std::int64_t>(s.size()); }

inline std::string upper(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (c == 0xDF) out += "SS";
    else append_cp(out, upper_cp(c));
  }
  return out;
}
inline std::string lower(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); append_cp(out, lower_cp(c)); }
  return out;
}
inline std::string title_case(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  bool in_word = false;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    const bool wc = is_alpha_cp(c) || is_digit_cp(c) || (in_word && (c == '\'' || c == 0x2019));
    if (!wc) { append_cp(out, c); in_word = false; }
    else if (!in_word) { append_cp(out, upper_cp(c)); in_word = true; }
    else append_cp(out, lower_cp(c));
  }
  return out;
}
inline std::string capitalize(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  bool first = true;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    append_cp(out, first ? upper_cp(c) : lower_cp(c));
    first = false;
  }
  return out;
}
inline std::string swapcase(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (is_upper_cp(c)) append_cp(out, lower_cp(c));
    else if (is_lower_cp(c)) append_cp(out, c == 0xDF || c == 0xB5 ? c : upper_cp(c));
    else append_cp(out, c);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------- trimming

namespace detail::text {
inline std::string_view trim_view(std::string_view s, bool left, bool right) {
  std::size_t b = 0, e = s.size();
  if (left) {
    while (b < e) { cp_t c; const std::size_t l = decode(s, b, c); if (!is_space_cp(c)) break; b += l; }
  }
  if (right) {
    while (e > b) { const std::size_t st = prev_start(s, e); cp_t c; decode(s, st, c); if (!is_space_cp(c)) break; e = st; }
  }
  return s.substr(b, e - b);
}
inline std::string strip_set(std::string_view s, std::string_view chars, bool left, bool right) {
  const std::vector<cp_t> set = to_cps(chars), v = to_cps(s);
  auto in_set = [&](cp_t c) { return std::find(set.begin(), set.end(), c) != set.end(); };
  std::size_t b = 0, e = v.size();
  if (left) while (b < e && in_set(v[b])) ++b;
  if (right) while (e > b && in_set(v[e - 1])) --e;
  return from_cps(v.data() + b, v.data() + e);
}
}  // namespace detail::text

inline std::string trim(std::string_view s) { return std::string(detail::text::trim_view(s, true, true)); }
inline std::string ltrim(std::string_view s) { return std::string(detail::text::trim_view(s, true, false)); }
inline std::string rtrim(std::string_view s) { return std::string(detail::text::trim_view(s, false, true)); }
inline std::string strip_chars(std::string_view s, std::string_view chars) { return detail::text::strip_set(s, chars, true, true); }
inline std::string lstrip_chars(std::string_view s, std::string_view chars) { return detail::text::strip_set(s, chars, true, false); }
inline std::string rstrip_chars(std::string_view s, std::string_view chars) { return detail::text::strip_set(s, chars, false, true); }
inline std::string remove_prefix(std::string_view s, std::string_view prefix) {
  return std::string(!prefix.empty() && s.starts_with(prefix) ? s.substr(prefix.size()) : s);
}
inline std::string remove_suffix(std::string_view s, std::string_view suffix) {
  return std::string(!suffix.empty() && s.ends_with(suffix) ? s.substr(0, s.size() - suffix.size()) : s);
}

// ---------------------------------------------------------------------------------------------- replace / remove

inline std::string replace_text(std::string_view s, std::string_view old_text, std::string_view new_text) {
  if (old_text.empty()) return std::string(s);
  std::string out;
  std::size_t pos = 0;
  while (true) {
    const std::size_t f = s.find(old_text, pos);
    if (f == std::string_view::npos) break;
    out.append(s.substr(pos, f - pos));
    out.append(new_text);
    pos = f + old_text.size();
    if (out.size() > detail::text::kMaxOut) return {};
  }
  out.append(s.substr(pos));
  return out;
}
inline std::string replace_first(std::string_view s, std::string_view old_text, std::string_view new_text) {
  const std::size_t f = old_text.empty() ? std::string_view::npos : s.find(old_text);
  if (f == std::string_view::npos) return std::string(s);
  std::string out(s.substr(0, f));
  out.append(new_text);
  out.append(s.substr(f + old_text.size()));
  return out;
}
inline std::string replace_last(std::string_view s, std::string_view old_text, std::string_view new_text) {
  const std::size_t f = old_text.empty() ? std::string_view::npos : s.rfind(old_text);
  if (f == std::string_view::npos) return std::string(s);
  std::string out(s.substr(0, f));
  out.append(new_text);
  out.append(s.substr(f + old_text.size()));
  return out;
}
inline std::string remove_text(std::string_view s, std::string_view sub) { return replace_text(s, sub, ""); }

inline std::string translate_chars(std::string_view s, std::string_view from_chars, std::string_view to_chars) {
  using namespace detail::text;
  const std::vector<cp_t> from = to_cps(from_chars), to = to_cps(to_chars);
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    const auto it = std::find(from.begin(), from.end(), c);
    if (it == from.end()) { append_cp(out, c); continue; }
    const std::size_t k = static_cast<std::size_t>(it - from.begin());
    if (k < to.size()) append_cp(out, to[k]);
  }
  return out;
}
inline std::string delete_chars(std::string_view s, std::string_view chars) {
  using namespace detail::text;
  const std::vector<cp_t> set = to_cps(chars);
  std::string out;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (std::find(set.begin(), set.end(), c) == set.end()) append_cp(out, c);
  }
  return out;
}
inline std::string keep_chars(std::string_view s, std::string_view chars) {
  using namespace detail::text;
  const std::vector<cp_t> set = to_cps(chars);
  std::string out;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (std::find(set.begin(), set.end(), c) != set.end()) append_cp(out, c);
  }
  return out;
}
inline std::string only_digits(std::string_view s) {
  std::string out;
  for (char ch : s) if (ch >= '0' && ch <= '9') out.push_back(ch);
  return out;
}
inline std::string only_letters(std::string_view s) {
  using namespace detail::text;
  std::string out;
  for (std::size_t i = 0; i < s.size();) { cp_t c; const std::size_t l = decode(s, i, c); if (is_alpha_cp(c)) out.append(s.substr(i, l)); i += l; }
  return out;
}
inline std::string only_alnum(std::string_view s) {
  using namespace detail::text;
  std::string out;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    const std::size_t l = decode(s, i, c);
    if (is_alpha_cp(c) || is_digit_cp(c)) out.append(s.substr(i, l));
    i += l;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------- searching

inline bool contains_text(std::string_view s, std::string_view sub) { return s.find(sub) != std::string_view::npos; }
inline bool contains_ignore_case(std::string_view s, std::string_view sub) { return lower(s).find(lower(sub)) != std::string::npos; }
inline bool starts_with(std::string_view s, std::string_view prefix) { return s.starts_with(prefix); }
inline bool ends_with(std::string_view s, std::string_view suffix) { return s.ends_with(suffix); }
inline bool contains_any_text(std::string_view s, std::span<const std::string> subs) {
  for (const auto& x : subs) if (!x.empty() && s.find(x) != std::string_view::npos) return true;
  return false;
}
inline bool contains_all_text(std::string_view s, std::span<const std::string> subs) {
  if (subs.empty()) return false;
  for (const auto& x : subs) if (s.find(x) == std::string_view::npos) return false;
  return true;
}
inline std::int64_t find(std::string_view s, std::string_view sub) {
  const std::size_t f = s.find(sub);
  return f == std::string_view::npos ? -1 : detail::text::index_of_byte(s, f);
}
inline std::int64_t rfind(std::string_view s, std::string_view sub) {
  const std::size_t f = s.rfind(sub);
  return f == std::string_view::npos ? -1 : detail::text::index_of_byte(s, f);
}
inline std::int64_t find_from(std::string_view s, std::string_view sub, std::int64_t start) {
  const std::size_t b = detail::text::byte_of(s, start < 0 ? 0 : start);
  if (b == std::string_view::npos) return -1;
  const std::size_t f = s.find(sub, b);
  return f == std::string_view::npos ? -1 : detail::text::index_of_byte(s, f);
}
inline std::int64_t count_substring(std::string_view s, std::string_view sub, bool overlap = false) {
  if (sub.empty()) return 0;
  std::int64_t n = 0;
  std::size_t pos = 0;
  while (true) {
    const std::size_t f = s.find(sub, pos);
    if (f == std::string_view::npos) break;
    ++n;
    pos = overlap ? f + 1 : f + sub.size();
  }
  return n;
}

// ---------------------------------------------------------------------------------------------- slicing

inline std::string substr(std::string_view s, std::int64_t start, std::int64_t n) {
  using namespace detail::text;
  if (n <= 0) return {};
  if (start < 0) {
    start += static_cast<std::int64_t>(count_cps(s));
    if (start < 0) { n += start; start = 0; if (n <= 0) return {}; }
  }
  const std::size_t b = byte_of(s, start);
  if (b == std::string_view::npos) return {};
  std::size_t e = b;
  for (std::int64_t k = 0; k < n && e < s.size(); ++k) { cp_t c; e += decode(s, e, c); }
  return std::string(s.substr(b, e - b));
}
inline std::string slice_text(std::string_view s, std::int64_t start, std::int64_t stop) {
  using namespace detail::text;
  const std::int64_t n = static_cast<std::int64_t>(count_cps(s));
  if (start < 0) start = std::max<std::int64_t>(0, start + n);
  if (stop < 0) stop = std::max<std::int64_t>(0, stop + n);
  start = std::min(start, n);
  stop = std::min(stop, n);
  if (start >= stop) return {};
  return substr(s, start, stop - start);
}
inline std::string left_chars(std::string_view s, std::int64_t n) { return n <= 0 ? std::string() : substr(s, 0, n); }
inline std::string right_chars(std::string_view s, std::int64_t n) {
  if (n <= 0) return {};
  const std::int64_t len = text_length(s);
  if (n >= len) return std::string(s);
  return substr(s, len - n, n);
}
inline std::string mid_chars(std::string_view s, std::int64_t start, std::int64_t n) {
  if (start < 1 || n < 0) return {};
  return substr(s, start - 1, n);
}
inline std::string char_at(std::string_view s, std::int64_t i) {
  const std::int64_t len = text_length(s);
  if (i < 0) i += len;
  if (i < 0 || i >= len) return {};
  return substr(s, i, 1);
}
inline std::string insert_text(std::string_view s, std::int64_t pos, std::string_view ins) {
  const std::int64_t len = text_length(s);
  if (pos < 0) pos = 0;
  if (pos > len) pos = len;
  const std::size_t b = detail::text::byte_of(s, pos);
  std::string out(s.substr(0, b));
  out.append(ins);
  out.append(s.substr(b));
  return out;
}
inline std::string text_before(std::string_view s, std::string_view sep) {
  const std::size_t f = sep.empty() ? std::string_view::npos : s.find(sep);
  return f == std::string_view::npos ? std::string() : std::string(s.substr(0, f));
}
inline std::string text_after(std::string_view s, std::string_view sep) {
  const std::size_t f = sep.empty() ? std::string_view::npos : s.find(sep);
  return f == std::string_view::npos ? std::string() : std::string(s.substr(f + sep.size()));
}
inline std::string text_before_last(std::string_view s, std::string_view sep) {
  const std::size_t f = sep.empty() ? std::string_view::npos : s.rfind(sep);
  return f == std::string_view::npos ? std::string() : std::string(s.substr(0, f));
}
inline std::string text_after_last(std::string_view s, std::string_view sep) {
  const std::size_t f = sep.empty() ? std::string_view::npos : s.rfind(sep);
  return f == std::string_view::npos ? std::string() : std::string(s.substr(f + sep.size()));
}
inline std::string text_between(std::string_view s, std::string_view open_text, std::string_view close_text) {
  if (open_text.empty() || close_text.empty()) return {};
  const std::size_t a = s.find(open_text);
  if (a == std::string_view::npos) return {};
  const std::size_t b = s.find(close_text, a + open_text.size());
  if (b == std::string_view::npos) return {};
  return std::string(s.substr(a + open_text.size(), b - a - open_text.size()));
}

// ---------------------------------------------------------------------------------------------- padding

namespace detail::text {
inline std::string fill_of(std::string_view fill, std::size_t count) {
  if (fill.empty()) return {};
  cp_t c;
  const std::size_t l = decode(fill, 0, c);
  std::string out;
  out.reserve(count * l);
  for (std::size_t i = 0; i < count; ++i) out.append(fill.substr(0, l));
  return out;
}
}  // namespace detail::text

inline std::string pad_left(std::string_view s, std::int64_t width, std::string_view fill = " ") {
  const std::int64_t len = text_length(s);
  if (width <= len || fill.empty()) return std::string(s);
  if (static_cast<std::size_t>(width - len) > detail::text::kMaxOut / 4) return {};
  return detail::text::fill_of(fill, static_cast<std::size_t>(width - len)) + std::string(s);
}
inline std::string pad_right(std::string_view s, std::int64_t width, std::string_view fill = " ") {
  const std::int64_t len = text_length(s);
  if (width <= len || fill.empty()) return std::string(s);
  if (static_cast<std::size_t>(width - len) > detail::text::kMaxOut / 4) return {};
  return std::string(s) + detail::text::fill_of(fill, static_cast<std::size_t>(width - len));
}
inline std::string center(std::string_view s, std::int64_t width, std::string_view fill = " ") {
  const std::int64_t len = text_length(s);
  if (width <= len || fill.empty()) return std::string(s);
  const std::int64_t pad = width - len;
  if (static_cast<std::size_t>(pad) > detail::text::kMaxOut / 4) return {};
  const std::int64_t left = pad / 2 + (pad & width & 1);
  return detail::text::fill_of(fill, static_cast<std::size_t>(left)) + std::string(s) +
         detail::text::fill_of(fill, static_cast<std::size_t>(pad - left));
}
inline std::string zfill(std::string_view s, std::int64_t width) {
  const std::int64_t len = text_length(s);
  if (width <= len) return std::string(s);
  if (static_cast<std::size_t>(width - len) > detail::text::kMaxOut / 4) return {};
  const std::size_t zeros = static_cast<std::size_t>(width - len);
  if (!s.empty() && (s[0] == '+' || s[0] == '-')) return std::string(1, s[0]) + std::string(zeros, '0') + std::string(s.substr(1));
  return std::string(zeros, '0') + std::string(s);
}
inline std::string truncate_text(std::string_view s, std::int64_t max_chars, std::string_view ellipsis = "...") {
  if (max_chars < 0) return {};
  const std::int64_t len = text_length(s);
  if (len <= max_chars) return std::string(s);
  const std::int64_t el = text_length(ellipsis);
  if (max_chars <= el) return substr(ellipsis, 0, max_chars);
  return substr(s, 0, max_chars - el) + std::string(ellipsis);
}
inline std::string repeat_text(std::string_view s, std::int64_t n) {
  if (n <= 0 || s.empty()) return {};
  if (static_cast<std::uint64_t>(n) > detail::text::kMaxOut / s.size()) return {};
  std::string out;
  out.reserve(s.size() * static_cast<std::size_t>(n));
  for (std::int64_t i = 0; i < n; ++i) out.append(s);
  return out;
}
inline std::string reverse_text(std::string_view s) {
  using namespace detail::text;
  std::vector<cp_t> v = to_cps(s);
  std::reverse(v.begin(), v.end());
  return from_cps(v);
}

// ---------------------------------------------------------------------------------------------- split / join

inline std::vector<std::string> split_text(std::string_view s, std::string_view sep) { return detail::text::split_on(s, sep); }
inline std::vector<std::string> split_whitespace(std::string_view s) { return detail::text::split_ws(s); }
inline std::vector<std::string> split_chars(std::string_view s) { return detail::text::split_on(s, ""); }
inline std::vector<std::string> split_and_trim(std::string_view s, std::string_view sep) {
  std::vector<std::string> out;
  for (const auto& part : detail::text::split_on(s, sep)) {
    std::string t = trim(part);
    if (!t.empty()) out.push_back(std::move(t));
  }
  return out;
}
inline std::vector<std::string> lines(std::string_view s) {
  std::vector<std::string> out;
  std::size_t start = 0;
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '\n' || s[i] == '\r') {
      out.emplace_back(s.substr(start, i - start));
      if (s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n') ++i;
      start = i + 1;
    }
  }
  if (start < s.size()) out.emplace_back(s.substr(start));
  return out;
}
inline std::string join_texts(std::span<const std::string> xs, std::string_view sep) {
  std::string out;
  for (std::size_t i = 0; i < xs.size(); ++i) {
    if (i) out.append(sep);
    out.append(xs[i]);
  }
  return out;
}
inline std::string concat_text(std::string_view a, std::string_view b) {
  std::string out(a);
  out.append(b);
  return out;
}
inline std::string concat_texts(std::span<const std::string> xs) { return join_texts(xs, ""); }
inline std::vector<std::string> wrap_text(std::string_view s, std::int64_t width) {
  std::vector<std::string> out;
  if (width < 1) return out;
  std::string cur;
  std::int64_t cur_len = 0;
  for (const auto& w : detail::text::split_ws(s)) {
    const std::int64_t wl = text_length(w);
    if (cur.empty()) { cur = w; cur_len = wl; }
    else if (cur_len + 1 + wl <= width) { cur += ' '; cur += w; cur_len += 1 + wl; }
    else { out.push_back(std::move(cur)); cur = w; cur_len = wl; }
  }
  if (!cur.empty()) out.push_back(std::move(cur));
  return out;
}
inline std::string nth_field(std::string_view s, std::string_view sep, std::int64_t n) {
  const std::vector<std::string> parts = detail::text::split_on(s, sep);
  const std::int64_t k = static_cast<std::int64_t>(parts.size());
  if (n < 0) n += k;
  if (n < 0 || n >= k) return {};
  return parts[static_cast<std::size_t>(n)];
}
inline std::int64_t word_count(std::string_view s) { return static_cast<std::int64_t>(detail::text::split_ws(s).size()); }
inline std::string nth_word(std::string_view s, std::int64_t n) {
  const auto w = detail::text::split_ws(s);
  const std::int64_t k = static_cast<std::int64_t>(w.size());
  if (n < 0) n += k;
  if (n < 0 || n >= k) return {};
  return w[static_cast<std::size_t>(n)];
}
inline std::string first_word(std::string_view s) { return nth_word(s, 0); }
inline std::string last_word(std::string_view s) { return nth_word(s, -1); }
inline std::int64_t line_count(std::string_view s) { return static_cast<std::int64_t>(lines(s).size()); }

// ---------------------------------------------------------------------------------------------- predicates

inline bool is_empty_text(std::string_view s) { return s.empty(); }
inline bool is_blank(std::string_view s) {
  using namespace detail::text;
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); if (!is_space_cp(c)) return false; }
  return true;
}
inline bool is_space(std::string_view s) { return !s.empty() && is_blank(s); }
inline bool is_alpha(std::string_view s) {
  using namespace detail::text;
  if (s.empty()) return false;
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); if (!is_alpha_cp(c)) return false; }
  return true;
}
inline bool is_digit(std::string_view s) {
  if (s.empty()) return false;
  for (char ch : s) if (ch < '0' || ch > '9') return false;
  return true;
}
inline bool is_alnum(std::string_view s) {
  using namespace detail::text;
  if (s.empty()) return false;
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); if (!is_alpha_cp(c) && !is_digit_cp(c)) return false; }
  return true;
}
inline bool is_upper(std::string_view s) {
  using namespace detail::text;
  bool cased = false;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (is_lower_cp(c)) return false;
    if (is_upper_cp(c)) cased = true;
  }
  return cased;
}
inline bool is_lower(std::string_view s) {
  using namespace detail::text;
  bool cased = false;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (is_upper_cp(c)) return false;
    if (is_lower_cp(c)) cased = true;
  }
  return cased;
}
inline bool is_ascii(std::string_view s) {
  for (char ch : s) if (static_cast<unsigned char>(ch) >= 0x80) return false;
  return true;
}
inline bool is_valid_utf8(std::string_view s) {
  using namespace detail::text;
  for (std::size_t i = 0; i < s.size();) { cp_t c; i += decode(s, i, c); if (c >= kStray) return false; }
  return true;
}
inline bool is_punct(std::string_view s) {
  if (s.empty()) return false;
  for (char ch : s) if (!detail::text::is_punct_ascii(static_cast<unsigned char>(ch))) return false;
  return true;
}
inline bool is_hex_text(std::string_view s) {
  if (s.empty()) return false;
  for (char ch : s) if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) return false;
  return true;
}
inline bool is_identifier(std::string_view s) {
  if (s.empty() || (s[0] >= '0' && s[0] <= '9')) return false;
  for (char ch : s) if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')) return false;
  return true;
}
inline bool is_palindrome_text(std::string_view s) {
  using namespace detail::text;
  std::vector<cp_t> v;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (is_alpha_cp(c) || is_digit_cp(c)) v.push_back(lower_cp(c));
  }
  for (std::size_t i = 0, j = v.size(); i + 1 < j; ++i, --j)
    if (v[i] != v[j - 1]) return false;
  return true;
}
inline bool is_anagram(std::string_view a, std::string_view b) {
  using namespace detail::text;
  auto prep = [](std::string_view s) {
    std::vector<cp_t> v;
    for (std::size_t i = 0; i < s.size();) {
      cp_t c;
      i += decode(s, i, c);
      if (is_alpha_cp(c) || is_digit_cp(c)) v.push_back(lower_cp(c));
    }
    std::sort(v.begin(), v.end());
    return v;
  };
  return prep(a) == prep(b);
}

// ---------------------------------------------------------------------------------------------- cleaning and styles

inline std::string normalize_whitespace(std::string_view s) {
  std::string out;
  for (const auto& w : detail::text::split_ws(s)) {
    if (!out.empty()) out.push_back(' ');
    out.append(w);
  }
  return out;
}
inline std::string remove_accents(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    const std::size_t l = decode(s, i, c);
    if (c >= 0x300 && c <= 0x36F) { i += l; continue; }
    if (const char* a = ascii_of(c)) out.append(a);
    else out.append(s.substr(i, l));
    i += l;
  }
  return out;
}

namespace detail::text {
inline std::string style_join(std::string_view s, int mode) {
  // mode: 0 snake, 1 kebab, 2 camel, 3 pascal, 4 CONSTANT, 5 dot
  const auto words = identifier_words(s);
  std::string out;
  for (std::size_t k = 0; k < words.size(); ++k) {
    const bool cap = (mode == 3) || (mode == 2 && k > 0);
    if (k > 0 && mode != 2 && mode != 3) out.push_back(mode == 1 ? '-' : mode == 5 ? '.' : '_');
    for (std::size_t j = 0; j < words[k].size(); ++j) {
      const cp_t c = words[k][j];
      append_cp(out, mode == 4 ? upper_cp(c) : ((cap && j == 0) ? upper_cp(c) : lower_cp(c)));
    }
  }
  return out;
}
}  // namespace detail::text

inline std::string snake_case(std::string_view s) { return detail::text::style_join(s, 0); }
inline std::string kebab_case(std::string_view s) { return detail::text::style_join(s, 1); }
inline std::string camel_case(std::string_view s) { return detail::text::style_join(s, 2); }
inline std::string pascal_case(std::string_view s) { return detail::text::style_join(s, 3); }
inline std::string constant_case(std::string_view s) { return detail::text::style_join(s, 4); }
inline std::string dot_case(std::string_view s) { return detail::text::style_join(s, 5); }
inline std::string slugify(std::string_view s, std::string_view sep = "-") {
  const std::string base = lower(remove_accents(s));
  std::string out;
  bool pending = false;
  for (char ch : base) {
    if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
      if (pending && !out.empty()) out.append(sep);
      pending = false;
      out.push_back(ch);
    } else pending = true;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------- comparison, codes, escapes

inline std::int64_t compare_text(std::string_view a, std::string_view b) {
  const int c = a.compare(b);
  return c < 0 ? -1 : (c > 0 ? 1 : 0);
}
inline std::int64_t compare_ignore_case(std::string_view a, std::string_view b) {
  using namespace detail::text;
  std::size_t i = 0, j = 0;
  while (i < a.size() && j < b.size()) {
    cp_t ca, cb;
    i += decode(a, i, ca);
    j += decode(b, j, cb);
    ca = lower_cp(ca);
    cb = lower_cp(cb);
    if (ca != cb) return ca < cb ? -1 : 1;
  }
  if (i < a.size()) return 1;
  if (j < b.size()) return -1;
  return 0;
}
inline bool equals_ignore_case(std::string_view a, std::string_view b) { return compare_ignore_case(a, b) == 0; }
inline std::int64_t natural_compare(std::string_view a, std::string_view b, bool ignore_case = false) {
  const int c = detail::text::natural_cmp(a, b, ignore_case);
  if (c != 0) return c;
  return compare_text(a, b);
}
inline std::int64_t char_code(std::string_view s) {
  using namespace detail::text;
  if (s.empty()) return -1;
  cp_t c;
  decode(s, 0, c);
  return c >= kStray ? -1 : static_cast<std::int64_t>(c);
}
inline std::string char_from_code(std::int64_t n) {
  if (n < 0 || n > 0x10FFFF || (n >= 0xD800 && n <= 0xDFFF)) return {};
  std::string out;
  detail::text::append_cp(out, static_cast<detail::text::cp_t>(n));
  return out;
}
inline std::string escape_html(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char ch : s) {
    switch (ch) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      case '\'': out += "&#39;"; break;
      default: out.push_back(ch);
    }
  }
  return out;
}
inline std::string unescape_html(std::string_view s) {
  using namespace detail::text;
  std::string out;
  out.reserve(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) {
    if (s[i] != '&') { out.push_back(s[i]); continue; }
    const std::size_t semi = s.find(';', i);
    if (semi == std::string_view::npos || semi - i > 10) { out.push_back('&'); continue; }
    const std::string_view ent = s.substr(i + 1, semi - i - 1);
    cp_t code = 0;
    bool ok = true;
    if (ent == "amp") code = '&';
    else if (ent == "lt") code = '<';
    else if (ent == "gt") code = '>';
    else if (ent == "quot") code = '"';
    else if (ent == "apos") code = '\'';
    else if (ent == "nbsp") code = 0xA0;
    else if (ent.size() >= 2 && ent[0] == '#') {
      const bool hex = ent[1] == 'x' || ent[1] == 'X';
      const std::string_view digits = ent.substr(hex ? 2 : 1);
      ok = !digits.empty();
      cp_t v = 0;
      for (char ch : digits) {
        int d;
        if (ch >= '0' && ch <= '9') d = ch - '0';
        else if (hex && ch >= 'a' && ch <= 'f') d = ch - 'a' + 10;
        else if (hex && ch >= 'A' && ch <= 'F') d = ch - 'A' + 10;
        else { ok = false; break; }
        v = v * (hex ? 16u : 10u) + static_cast<cp_t>(d);
        if (v > 0x10FFFF) { ok = false; break; }
      }
      if (ok && (v == 0 || (v >= 0xD800 && v <= 0xDFFF))) ok = false;
      code = v;
    } else ok = false;
    if (!ok) { out.push_back('&'); continue; }
    append_cp(out, code);
    i = semi;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------- list-of-text helpers

inline std::vector<std::string> upper_texts(std::span<const std::string> xs) {
  std::vector<std::string> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(upper(x));
  return out;
}
inline std::vector<std::string> lower_texts(std::span<const std::string> xs) {
  std::vector<std::string> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(lower(x));
  return out;
}
inline std::vector<std::string> trim_texts(std::span<const std::string> xs) {
  std::vector<std::string> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(trim(x));
  return out;
}
inline std::vector<std::string> replace_texts(std::span<const std::string> xs, std::string_view old_text, std::string_view new_text) {
  std::vector<std::string> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(replace_text(x, old_text, new_text));
  return out;
}
inline std::vector<std::int64_t> text_lengths(std::span<const std::string> xs) {
  std::vector<std::int64_t> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(text_length(x));
  return out;
}
inline std::vector<std::int64_t> contains_flags(std::span<const std::string> xs, std::string_view sub) {
  std::vector<std::int64_t> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(x.find(sub) != std::string::npos ? 1 : 0);
  return out;
}
inline std::vector<std::int64_t> starts_with_flags(std::span<const std::string> xs, std::string_view prefix) {
  std::vector<std::int64_t> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(std::string_view(x).starts_with(prefix) ? 1 : 0);
  return out;
}
inline std::vector<std::string> filter_texts_containing(std::span<const std::string> xs, std::string_view sub) {
  std::vector<std::string> out;
  for (const auto& x : xs) if (x.find(sub) != std::string::npos) out.push_back(x);
  return out;
}

}  // namespace scrub::math
