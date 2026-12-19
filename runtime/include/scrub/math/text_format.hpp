// Numbers <-> text: strict and tolerant parsing, number extraction, fixed/grouped/percent/money/compact
// formatting, roman numerals, ordinals and English number words. All functions are locale independent
// ("." decimal point, no thousands separator unless asked for). Invalid input gives NaN (float results),
// INT64_MIN (to_int), 0 (from_roman) or empty text, as documented per function.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "../core.hpp"
#include "text_ops.hpp"

namespace scrub::math {
namespace detail::text {

inline bool ieq(std::string_view a, std::string_view b) {
  if (a.size() != b.size()) return false;
  for (std::size_t i = 0; i < a.size(); ++i) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x = static_cast<char>(x + 32);
    if (y >= 'A' && y <= 'Z') y = static_cast<char>(y + 32);
    if (x != y) return false;
  }
  return true;
}

inline std::string fixed(double x, int decimals) {
  char small[128];
  int n = std::snprintf(small, sizeof small, "%.*f", decimals, x);
  if (n < 0) return {};
  if (static_cast<std::size_t>(n) < sizeof small) return std::string(small, static_cast<std::size_t>(n));
  std::string big(static_cast<std::size_t>(n) + 1, '\0');
  std::snprintf(big.data(), big.size(), "%.*f", decimals, x);
  big.resize(static_cast<std::size_t>(n));
  return big;
}
// "-0.00" -> "0.00": a rounded negative zero prints without a sign.
inline void drop_negative_zero(std::string& f) {
  if (f.empty() || f[0] != '-') return;
  for (std::size_t i = 1; i < f.size(); ++i)
    if (f[i] >= '1' && f[i] <= '9') return;
  f.erase(0, 1);
}
inline std::string tidy_exponent(std::string s) {
  const std::size_t e = s.find('e');
  if (e == std::string::npos) return s;
  std::string mant = s.substr(0, e);
  std::string ex = s.substr(e + 1);
  bool neg = false;
  if (!ex.empty() && (ex[0] == '+' || ex[0] == '-')) { neg = ex[0] == '-'; ex.erase(0, 1); }
  std::size_t nz = 0;
  while (nz + 1 < ex.size() && ex[nz] == '0') ++nz;
  ex.erase(0, nz);
  return mant + "e" + (neg ? "-" : "") + ex;
}
inline std::string shortest(double x) {
  char buf[48];
  for (int p = 15; p <= 17; ++p) {
    std::snprintf(buf, sizeof buf, "%.*g", p, x);
    if (std::strtod(buf, nullptr) == x) break;
  }
  std::string s = tidy_exponent(buf);
  if (s == "-0") s = "0";
  return s;
}
inline std::string nonfinite(double x) { return x != x ? "nan" : (x > 0 ? "inf" : "-inf"); }

inline std::string group_int(std::string_view digits, std::string_view sep) {
  std::string out;
  const std::size_t n = digits.size();
  for (std::size_t i = 0; i < n; ++i) {
    if (i > 0 && (n - i) % 3 == 0) out.append(sep);
    out.push_back(digits[i]);
  }
  return out;
}
inline std::string grouped(double x, int decimals, std::string_view thousands, std::string_view point) {
  if (!is_finite(x)) return nonfinite(x);
  if (decimals < 0 || decimals > 30) return {};
  std::string f = fixed(x, decimals);
  drop_negative_zero(f);
  const bool neg = !f.empty() && f[0] == '-';
  if (neg) f.erase(0, 1);
  const std::size_t dot = f.find('.');
  const std::string ip = f.substr(0, dot);
  std::string out = neg ? "-" : "";
  out += group_int(ip, thousands);
  if (dot != std::string::npos) { out.append(point); out.append(f.substr(dot + 1)); }
  return out;
}

// Strict decimal/scientific literal (surrounding whitespace allowed); also inf, infinity, nan.
inline bool parse_strict(std::string_view s, double& out) {
  s = trim_view(s, true, true);
  if (s.empty()) return false;
  std::size_t i = 0;
  const bool neg = s[0] == '-';
  if (s[0] == '+' || s[0] == '-') ++i;
  const std::string_view rest = s.substr(i);
  if (ieq(rest, "inf") || ieq(rest, "infinity")) { out = neg ? -Inf : Inf; return true; }
  if (ieq(s, "nan")) { out = NaN; return true; }
  std::size_t digits = 0;
  while (i < s.size() && s[i] >= '0' && s[i] <= '9') { ++i; ++digits; }
  if (i < s.size() && s[i] == '.') {
    ++i;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') { ++i; ++digits; }
  }
  if (digits == 0) return false;
  if (i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    ++i;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
    std::size_t ed = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9') { ++i; ++ed; }
    if (ed == 0) return false;
  }
  if (i != s.size()) return false;
  const std::string tmp(s);
  out = std::strtod(tmp.c_str(), nullptr);
  return true;
}

inline bool parse_int_strict(std::string_view s, std::int64_t& out) {
  s = trim_view(s, true, true);
  if (s.empty()) return false;
  std::size_t i = 0;
  const bool neg = s[0] == '-';
  if (s[0] == '+' || s[0] == '-') ++i;
  if (i >= s.size()) return false;
  std::uint64_t mag = 0;
  const std::uint64_t limit = neg ? (std::uint64_t(1) << 63) : static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
  for (; i < s.size(); ++i) {
    if (s[i] < '0' || s[i] > '9') return false;
    const std::uint64_t d = static_cast<std::uint64_t>(s[i] - '0');
    if (mag > (limit - d) / 10) return false;
    mag = mag * 10 + d;
  }
  out = neg ? static_cast<std::int64_t>(0 - mag) : static_cast<std::int64_t>(mag);
  return true;
}

// Tolerant parse: currency symbols, grouping separators, percent sign, accounting parentheses, trailing minus.
// eu: "." groups thousands and "," is the decimal point.
inline bool is_currency_cp(cp_t c) noexcept { return c == '$' || c == 0x20AC || c == 0xA3 || c == 0xA5 || c == 0x20B9; }
inline bool parse_tolerant(std::string_view in, bool eu, double& out) {
  if (!eu && parse_strict(in, out)) return true;
  std::string_view s = trim_view(in, true, true);
  if (s.empty()) return false;
  bool neg = false, pct = false, sign_seen = false, started = false, in_suffix = false, ws_sep = false;
  if (s.size() >= 2 && s.front() == '(' && s.back() == ')') {
    neg = true;
    sign_seen = true;
    s = trim_view(s.substr(1, s.size() - 2), true, true);
  }
  const cp_t dec = eu ? ',' : '.', grp = eu ? '.' : ',';
  std::string body;  // ASCII digits, one '.' and '|' group marks
  char gkind = 0;
  for (std::size_t i = 0; i < s.size();) {
    cp_t c;
    i += decode(s, i, c);
    if (!in_suffix) {
      if (c >= '0' && c <= '9') { started = true; ws_sep = false; body.push_back(static_cast<char>(c)); continue; }
      if (c == dec) {
        if (body.find('.') != std::string::npos) return false;
        started = true;
        ws_sep = false;
        body.push_back('.');
        continue;
      }
      const bool space_like = c == ' ' || c == 0xA0 || c == 0x202F;
      if (started && (c == grp || space_like || c == '_' || c == '\'')) {
        const char kind = c == grp ? 'g' : (space_like ? 's' : static_cast<char>(c));
        if (gkind != 0 && gkind != kind) return false;
        gkind = kind;
        ws_sep = space_like;
        body.push_back('|');
        continue;
      }
      if (!started) {
        if (c == '-' || c == 0x2212) { if (sign_seen) return false; sign_seen = neg = true; continue; }
        if (c == '+') { if (sign_seen) return false; sign_seen = true; continue; }
        if (is_currency_cp(c) || is_space_cp(c)) continue;
        return false;
      }
      in_suffix = true;
      if (ws_sep) { body.pop_back(); ws_sep = false; }
    }
    if (c == '%') { if (pct) return false; pct = true; continue; }
    if (c == '-' || c == 0x2212) { if (sign_seen) return false; sign_seen = neg = true; continue; }
    if (is_currency_cp(c) || is_space_cp(c)) continue;
    return false;
  }
  if (ws_sep && !body.empty() && body.back() == '|') body.pop_back();
  if (body.empty() || body.back() == '|') return false;
  const std::size_t dot = body.find('.');
  const std::string ip = body.substr(0, dot);
  const std::string fp = dot == std::string::npos ? std::string() : body.substr(dot + 1);
  if (fp.find('|') != std::string::npos) return false;
  std::string digits;
  if (ip.find('|') == std::string::npos) digits = ip;
  else {
    std::size_t glen = 0;
    bool first = true;
    for (char ch : ip + "|") {
      if (ch == '|') {
        if (first ? (glen < 1 || glen > 3) : glen != 3) return false;
        first = false;
        glen = 0;
      } else { digits.push_back(ch); ++glen; }
    }
  }
  if (digits.empty() && fp.empty()) return false;
  const std::string num = (digits.empty() ? "0" : digits) + (fp.empty() ? "" : "." + fp);
  double v = std::strtod(num.c_str(), nullptr);
  if (pct) v /= 100.0;
  out = neg ? -v : v;
  return true;
}

inline std::string repeat_str(const char* s, int n) {
  std::string o;
  for (int i = 0; i < n; ++i) o += s;
  return o;
}

inline const char* const kOnes[20] = {"zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten",
                                      "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"};
inline const char* const kTens[10] = {"", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety"};
inline const char* const kScales[7] = {"", "thousand", "million", "billion", "trillion", "quadrillion", "quintillion"};

inline std::string below_thousand(unsigned n) {
  std::string out;
  if (n >= 100) { out = std::string(kOnes[n / 100]) + " hundred"; n %= 100; if (n) out += " "; }
  if (n >= 20) { out += kTens[n / 10]; if (n % 10) { out += "-"; out += kOnes[n % 10]; } }
  else if (n > 0 || out.empty()) out += kOnes[n];
  return out;
}

inline std::string roman_of(std::int64_t n) {
  static const std::pair<int, const char*> t[] = {{1000, "M"}, {900, "CM"}, {500, "D"}, {400, "CD"}, {100, "C"}, {90, "XC"},
                                                  {50, "L"}, {40, "XL"}, {10, "X"}, {9, "IX"}, {5, "V"}, {4, "IV"}, {1, "I"}};
  std::string out;
  for (const auto& [v, s] : t)
    while (n >= v) { out += s; n -= v; }
  return out;
}

}  // namespace detail::text

// ---------------------------------------------------------------------------------------------- parsing

inline double to_number(std::string_view s) {
  double v;
  return detail::text::parse_strict(s, v) ? v : NaN;
}
inline double to_number_or(std::string_view s, double fallback) {
  double v;
  return detail::text::parse_strict(s, v) ? v : fallback;
}
inline std::int64_t to_int(std::string_view s) {
  std::int64_t v;
  return detail::text::parse_int_strict(s, v) ? v : std::numeric_limits<std::int64_t>::min();
}
inline std::int64_t to_int_or(std::string_view s, std::int64_t fallback) {
  std::int64_t v;
  return detail::text::parse_int_strict(s, v) ? v : fallback;
}
inline bool is_numeric(std::string_view s) {
  double v;
  return detail::text::parse_strict(s, v) && is_finite(v);
}
inline bool is_integer_text(std::string_view s) {
  std::int64_t v;
  return detail::text::parse_int_strict(s, v);
}
inline double parse_number(std::string_view s) {
  double v;
  return detail::text::parse_tolerant(s, false, v) ? v : NaN;
}
inline double parse_number_eu(std::string_view s) {
  double v;
  return detail::text::parse_tolerant(s, true, v) ? v : NaN;
}
inline double parse_short_number(std::string_view s) {
  using namespace detail::text;
  s = trim_view(s, true, true);
  double mult = 1.0;
  if (!s.empty()) {
    const char c = static_cast<char>(s.back() | 0x20);
    if (c == 'k') mult = 1e3;
    else if (c == 'm') mult = 1e6;
    else if (c == 'b') mult = 1e9;
    else if (c == 't') mult = 1e12;
    if (mult != 1.0) s.remove_suffix(1);
  }
  double v;
  if (!parse_tolerant(s, false, v)) return NaN;
  return v * mult;
}
inline std::vector<double> to_numbers(std::span<const std::string> xs) {
  std::vector<double> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(to_number(x));
  return out;
}
inline std::vector<double> parse_numbers(std::span<const std::string> xs) {
  std::vector<double> out;
  out.reserve(xs.size());
  for (const auto& x : xs) out.push_back(parse_number(x));
  return out;
}

namespace detail::text {
inline void scan_numbers(std::string_view s, bool first_only, std::vector<double>& out) {
  const std::size_t n = s.size();
  auto dig = [&](std::size_t k) { return k < n && s[k] >= '0' && s[k] <= '9'; };
  std::size_t i = 0;
  while (i < n) {
    std::size_t j;
    const char c = s[i];
    if ((c == '-' || c == '+') && (dig(i + 1) || (i + 1 < n && s[i + 1] == '.' && dig(i + 2)))) {
      const char p = i == 0 ? ' ' : s[i - 1];
      const bool prev_alnum = (p >= '0' && p <= '9') || (p >= 'a' && p <= 'z') || (p >= 'A' && p <= 'Z') || p == ')' || p == ']' || p == '.' || (static_cast<unsigned char>(p) >= 0x80);
      if (prev_alnum) { ++i; continue; }
      j = i + 1;
    } else if (dig(i) || (c == '.' && dig(i + 1))) j = i;
    else { ++i; continue; }
    std::size_t k = j;
    while (dig(k)) ++k;
    if (k - j >= 1 && k - j <= 3) {
      while (k < n && s[k] == ',' && dig(k + 1) && dig(k + 2) && dig(k + 3) && !dig(k + 4)) k += 4;
    }
    if (k < n && s[k] == '.' && dig(k + 1)) { ++k; while (dig(k)) ++k; }
    if (k < n && (s[k] == 'e' || s[k] == 'E')) {
      std::size_t m = k + 1;
      if (m < n && (s[m] == '+' || s[m] == '-')) ++m;
      if (dig(m)) { while (dig(m)) ++m; k = m; }
    }
    std::string num;
    for (std::size_t q = i; q < k; ++q) if (s[q] != ',') num.push_back(s[q]);
    out.push_back(std::strtod(num.c_str(), nullptr));
    if (first_only) return;
    i = k;
  }
}
}  // namespace detail::text

inline double extract_number(std::string_view s) {
  std::vector<double> v;
  detail::text::scan_numbers(s, true, v);
  return v.empty() ? NaN : v[0];
}
inline std::vector<double> extract_all_numbers(std::string_view s) {
  std::vector<double> v;
  detail::text::scan_numbers(s, false, v);
  return v;
}

// ---------------------------------------------------------------------------------------------- formatting

inline std::string to_text(double x, std::int64_t decimals = -1) {
  using namespace detail::text;
  if (!is_finite(x)) return nonfinite(x);
  if (decimals < -1 || decimals > 30) return {};
  if (decimals == -1) return shortest(x);
  std::string f = fixed(x, static_cast<int>(decimals));
  drop_negative_zero(f);
  return f;
}
inline std::string int_to_text(std::int64_t n) { return std::to_string(n); }
inline std::string format_number(double x, std::int64_t decimals = 2) { return detail::text::grouped(x, static_cast<int>(std::clamp<std::int64_t>(decimals, -1, 31)), ",", "."); }
inline std::string format_number_sep(double x, std::int64_t decimals, std::string_view thousands, std::string_view point) {
  return detail::text::grouped(x, static_cast<int>(std::clamp<std::int64_t>(decimals, -1, 31)), thousands, point);
}
inline std::string format_percent(double x, std::int64_t decimals = 1) {
  const std::string body = detail::text::grouped(x * 100.0, static_cast<int>(std::clamp<std::int64_t>(decimals, -1, 31)), ",", ".");
  if (body.empty() || !is_finite(x)) return body;
  return body + "%";
}
inline std::string format_money(double x, std::int64_t decimals = 2, std::string_view symbol = "$") {
  std::string body = detail::text::grouped(x, static_cast<int>(std::clamp<std::int64_t>(decimals, -1, 31)), ",", ".");
  if (body.empty() || !is_finite(x)) return body;
  if (body[0] == '-') return "-" + std::string(symbol) + body.substr(1);
  return std::string(symbol) + body;
}
inline std::string format_scientific(double x, std::int64_t decimals = 3) {
  using namespace detail::text;
  if (!is_finite(x)) return nonfinite(x);
  if (decimals < 0 || decimals > 30) return {};
  char buf[96];
  std::snprintf(buf, sizeof buf, "%.*e", static_cast<int>(decimals), x);
  return tidy_exponent(buf);
}
inline std::string format_bytes(double n, std::int64_t decimals = 1) {
  using namespace detail::text;
  if (!is_finite(n)) return nonfinite(n);
  if (decimals < 0 || decimals > 30) return {};
  static const char* const units[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"};
  const double a = std::fabs(n);
  std::size_t u = 0;
  double v = a;
  while (u < 6 && v >= 1024.0) { v /= 1024.0; ++u; }
  std::string f = u == 0 ? fixed(v, 0) : fixed(v, static_cast<int>(decimals));
  if (n < 0 && f.find_first_not_of("0.") != std::string::npos) f = "-" + f;
  return f + " " + units[u];
}
inline std::string format_compact(double x, std::int64_t decimals = 1) {
  using namespace detail::text;
  if (!is_finite(x)) return nonfinite(x);
  if (decimals < 0 || decimals > 30) return {};
  static const char* const units[] = {"", "K", "M", "B", "T"};
  double v = std::fabs(x);
  std::size_t u = 0;
  while (u < 4 && v >= 1000.0) { v /= 1000.0; ++u; }
  std::string f = fixed(v, static_cast<int>(decimals));
  if (u < 4 && std::strtod(f.c_str(), nullptr) >= 1000.0) { v /= 1000.0; ++u; f = fixed(v, static_cast<int>(decimals)); }
  if (f.find('.') != std::string::npos) {
    while (f.back() == '0') f.pop_back();
    if (f.back() == '.') f.pop_back();
  }
  if (x < 0 && f != "0") f = "-" + f;
  return f + units[u];
}

// ---------------------------------------------------------------------------------------------- numerals

inline std::string ordinal_suffix(std::int64_t n) {
  const std::uint64_t a = n < 0 ? 0 - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
  const std::uint64_t m100 = a % 100, m10 = a % 10;
  if (m100 >= 11 && m100 <= 13) return "th";
  if (m10 == 1) return "st";
  if (m10 == 2) return "nd";
  if (m10 == 3) return "rd";
  return "th";
}
inline std::string ordinal(std::int64_t n) { return std::to_string(n) + ordinal_suffix(n); }
inline std::string number_to_words(std::int64_t n) {
  using namespace detail::text;
  if (n == 0) return "zero";
  std::uint64_t a = n < 0 ? 0 - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
  unsigned chunks[7];
  int count = 0;
  while (a > 0) { chunks[count++] = static_cast<unsigned>(a % 1000); a /= 1000; }
  std::string out = n < 0 ? "minus" : "";
  for (int i = count - 1; i >= 0; --i) {
    if (chunks[i] == 0) continue;
    if (!out.empty()) out.push_back(' ');
    out += below_thousand(chunks[i]);
    if (i > 0) { out.push_back(' '); out += kScales[i]; }
  }
  return out;
}
inline std::string ordinal_words(std::int64_t n) {
  std::string w = number_to_words(n);
  const std::size_t cut = w.find_last_of(" -");
  const std::string head = cut == std::string::npos ? "" : w.substr(0, cut + 1);
  const std::string last = cut == std::string::npos ? w : w.substr(cut + 1);
  std::string o;
  if (last == "one") o = "first";
  else if (last == "two") o = "second";
  else if (last == "three") o = "third";
  else if (last == "five") o = "fifth";
  else if (last == "eight") o = "eighth";
  else if (last == "nine") o = "ninth";
  else if (last == "twelve") o = "twelfth";
  else if (last.size() > 1 && last.back() == 'y') o = last.substr(0, last.size() - 1) + "ieth";
  else o = last + "th";
  return head + o;
}
inline double words_to_number(std::string_view s) {
  using namespace detail::text;
  std::string t = lower(s);
  for (char& ch : t) if (ch == '-' || ch == ',') ch = ' ';
  const auto toks = split_ws(t);
  if (toks.empty()) return NaN;
  bool neg = false, any = false;
  double total = 0, cur = 0;
  std::size_t i = 0;
  if (toks[0] == "minus" || toks[0] == "negative") { neg = true; i = 1; }
  for (; i < toks.size(); ++i) {
    const std::string& w = toks[i];
    if (w == "and") continue;
    int val = -1;
    for (int k = 0; k < 20; ++k) if (w == kOnes[k]) { val = k; break; }
    if (val >= 0) { cur += val; any = true; continue; }
    for (int k = 2; k < 10; ++k) if (w == kTens[k]) { val = k * 10; break; }
    if (val >= 0) { cur += val; any = true; continue; }
    if (w == "hundred") { if (!any) return NaN; cur = (cur == 0 ? 1 : cur) * 100; continue; }
    int sc = -1;
    for (int k = 1; k < 7; ++k) if (w == kScales[k]) { sc = k; break; }
    if (sc < 0 || !any) return NaN;
    double mult = 1;
    for (int k = 0; k < sc; ++k) mult *= 1000.0;
    total += (cur == 0 ? 1 : cur) * mult;
    cur = 0;
  }
  if (!any) return NaN;
  const double v = total + cur;
  return neg ? -v : v;
}

}  // namespace scrub::math
