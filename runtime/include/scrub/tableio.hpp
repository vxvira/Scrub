// Scrub table I/O: value formatting (shared by `say`, `show`, CSV and JSON), the terminal grid used by
// `show`, the table.json writer for the app, and `save` to CSV. Header-only, C++20.
//
// Conventions shared by every function here:
//   * Floats print as the shortest text that parses back to the same double (`format_f64`), except in the
//     terminal grid, which rounds to 6 significant digits so columns stay readable.
//   * NaN prints as `nan`, infinities as `inf` / `-inf`; JSON writes both as null (JSON has no spelling for them).
//   * Times print as ISO-8601 UTC with a space separator: `2024-03-15 09:30:00`, plus `.123` / `.123456` /
//     `.123456789` only when the sub-second part is non-zero (shortest of 3, 6, 9 digits that is exact).
//   * Text has no null value; an empty string is the "missing" text everywhere in the table runtime.
#pragma once
#include <charconv>
#include <climits>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>

#include "table.hpp"

namespace scrub {

namespace tbl_detail {

inline void append_padded(std::string& out, i64 v, int width) {
  char buf[24];
  int n = 0;
  unsigned long long u = v < 0 ? 0ull - static_cast<unsigned long long>(v) : static_cast<unsigned long long>(v);
  do { buf[n++] = static_cast<char>('0' + u % 10); u /= 10; } while (u);
  if (v < 0) out += '-';
  for (int i = n; i < width; ++i) out += '0';
  while (n) out += buf[--n];
}

inline i64 floor_div(i64 a, i64 b) {
  i64 q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}

// Days since 1970-01-01 -> proleptic Gregorian civil date (Howard Hinnant's algorithm).
inline void civil_from_days(i64 z, i64& y, unsigned& m, unsigned& d) {
  z += 719468;
  const i64 era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<i64>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y += (m <= 2);
}

inline void append_date(std::string& out, i64 days) {
  i64 y; unsigned m, d;
  civil_from_days(days, y, m, d);
  append_padded(out, y, 4); out += '-'; append_padded(out, m, 2); out += '-'; append_padded(out, d, 2);
}

// `HH:MM:SS` plus a fraction when `frac_ns` (0..1e9) is non-zero.
inline void append_hms(std::string& out, i64 sec_of_day, i64 frac_ns) {
  append_padded(out, sec_of_day / 3600, 2); out += ':';
  append_padded(out, (sec_of_day / 60) % 60, 2); out += ':';
  append_padded(out, sec_of_day % 60, 2);
  if (frac_ns != 0) {
    out += '.';
    if (frac_ns % 1'000'000 == 0) append_padded(out, frac_ns / 1'000'000, 3);
    else if (frac_ns % 1'000 == 0) append_padded(out, frac_ns / 1'000, 6);
    else append_padded(out, frac_ns, 9);
  }
}

inline void append_time_iso(std::string& out, i64 ns) {
  const i64 days = floor_div(ns, ns_per_day);
  const i64 rem = ns - days * ns_per_day;
  append_date(out, days);
  out += ' ';
  append_hms(out, rem / ns_per_sec, rem % ns_per_sec);
}

// Shortest round-trip rendering of a finite double/float, laid out like a plain decimal where that is
// short (1e-4 <= |v| < 1e16) and as `d.ddde[-]X` otherwise. Integral values print without ".0".
template <class T>
inline void append_shortest(std::string& out, T v) {
  if (v != v) { out += "nan"; return; }
  if (v - v != 0) { out += v < 0 ? "-inf" : "inf"; return; }
  if (v == 0) { out += '0'; return; }
  char buf[64];
  auto r = std::to_chars(buf, buf + sizeof buf, v, std::chars_format::scientific);
  const char* p = buf;
  bool neg = false;
  if (*p == '-') { neg = true; ++p; }
  char digits[40];
  int nd = 0;
  while (p < r.ptr && *p != 'e') { if (*p != '.') digits[nd++] = *p; ++p; }
  ++p;  // 'e'
  bool eneg = false;
  if (p < r.ptr && (*p == '+' || *p == '-')) { eneg = (*p == '-'); ++p; }
  int e10 = 0;
  while (p < r.ptr) e10 = e10 * 10 + (*p++ - '0');
  if (eneg) e10 = -e10;
  if (neg) out += '-';
  if (e10 >= -4 && e10 < 16) {
    if (e10 >= 0) {
      if (nd <= e10 + 1) {
        out.append(digits, static_cast<std::size_t>(nd));
        out.append(static_cast<std::size_t>(e10 + 1 - nd), '0');
      } else {
        out.append(digits, static_cast<std::size_t>(e10 + 1));
        out += '.';
        out.append(digits + e10 + 1, static_cast<std::size_t>(nd - e10 - 1));
      }
    } else {
      out += "0.";
      out.append(static_cast<std::size_t>(-e10 - 1), '0');
      out.append(digits, static_cast<std::size_t>(nd));
    }
  } else {
    out += digits[0];
    if (nd > 1) { out += '.'; out.append(digits + 1, static_cast<std::size_t>(nd - 1)); }
    out += 'e';
    out += std::to_string(e10);
  }
}

inline void append_i64(std::string& out, i64 v) {
  char buf[24];
  auto r = std::to_chars(buf, buf + sizeof buf, v);
  out.append(buf, static_cast<std::size_t>(r.ptr - buf));
}

// "-0", "-0.00" -> "0", "0.00"
inline void strip_negative_zero(std::string& s) {
  if (s.size() < 2 || s[0] != '-') return;
  for (std::size_t i = 1; i < s.size(); ++i) if (s[i] != '0' && s[i] != '.') return;
  s.erase(0, 1);
}

// Normalises printf exponents: "e+06" -> "e6", "e-05" -> "e-5".
inline std::string tidy_exponent(const std::string& s) {
  std::size_t e = s.find('e');
  if (e == std::string::npos) return s;
  std::string out = s.substr(0, e + 1);
  std::size_t i = e + 1;
  if (i < s.size() && (s[i] == '+' || s[i] == '-')) { if (s[i] == '-') out += '-'; ++i; }
  while (i + 1 < s.size() && s[i] == '0') ++i;
  out.append(s, i, std::string::npos);
  return out;
}

inline std::string group_digits(const std::string& digits) {
  std::string out;
  const std::size_t n = digits.size();
  for (std::size_t i = 0; i < n; ++i) {
    out += digits[i];
    const std::size_t left = n - 1 - i;
    if (left > 0 && left % 3 == 0) out += ',';
  }
  return out;
}

inline std::string fmt_fixed(double v, int places) {
  std::string buf(static_cast<std::size_t>(400 + places), '\0');
  int n = std::snprintf(buf.data(), buf.size(), "%.*f", places, v);
  buf.resize(n > 0 ? static_cast<std::size_t>(n) : 0);
  return buf;
}

// Terminal-grid float: up to `sig` significant digits, trailing zeros trimmed, no exponent for 1e-4 <= |v| < 1e15.
inline std::string format_f64_sig(double v, int sig) {
  if (v != v) return "nan";
  if (v - v != 0) return v < 0 ? "-inf" : "inf";
  if (v == 0) return "0";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.*g", sig, v);
  std::string s = buf;
  std::size_t e = s.find('e');
  if (e != std::string::npos) {
    const double a = std::fabs(v);
    if (a >= 1.0 && a < 1e15) {
      std::snprintf(buf, sizeof buf, "%.0f", v);
      s = buf;
    } else {
      s = tidy_exponent(s);
    }
  }
  strip_negative_zero(s);
  return s;
}

}  // namespace tbl_detail

// --- ScrubFormat helpers (string interpolation) --------------------------------------------------------------

// Shortest text that round-trips the double. 5.0 -> "5", 0.1 -> "0.1", 1e22 -> "1e22", NaN -> "nan".
inline std::string format_f64(double v) { std::string s; tbl_detail::append_shortest(s, v); return s; }
inline std::string format_f32(float v) { std::string s; tbl_detail::append_shortest(s, v); return s; }

// 0.123 -> "12.3%": up to two decimals, trailing zeros trimmed.
inline std::string format_percent(double v) {
  if (is_nan(v)) return "nan";
  if (!is_finite(v)) return v < 0 ? "-inf%" : "inf%";
  std::string s = tbl_detail::fmt_fixed(v * 100.0, 2);
  while (!s.empty() && s.back() == '0') s.pop_back();
  if (!s.empty() && s.back() == '.') s.pop_back();
  tbl_detail::strip_negative_zero(s);
  return s + "%";
}

// 1234.5 -> "$1,234.50", -3 -> "-$3.00".
inline std::string format_money(double v) {
  if (is_nan(v)) return "nan";
  if (!is_finite(v)) return v < 0 ? "-inf" : "inf";
  std::string s = tbl_detail::fmt_fixed(std::fabs(v), 2);
  const std::size_t dot = s.find('.');
  std::string ip = s.substr(0, dot), fp = s.substr(dot);
  std::string out = tbl_detail::group_digits(ip) + fp;
  const bool zero = out.find_first_of("123456789") == std::string::npos;
  return (v < 0 && !zero ? "-$" : "$") + out;
}

// Fixed decimals, no grouping: format_places(3.14159, 2) == "3.14". `places` is clamped to 0..30.
inline std::string format_places(double v, int places) {
  if (is_nan(v)) return "nan";
  if (!is_finite(v)) return v < 0 ? "-inf" : "inf";
  places = std::clamp(places, 0, 30);
  std::string s = tbl_detail::fmt_fixed(v, places);
  tbl_detail::strip_negative_zero(s);
  return s;
}

// Scientific notation, up to 6 significant digits: 12345.678 -> "1.23457e4", 0 -> "0".
inline std::string format_sci(double v) {
  if (is_nan(v)) return "nan";
  if (!is_finite(v)) return v < 0 ? "-inf" : "inf";
  if (v == 0) return "0";
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.5e", v);
  std::string s = buf;
  const std::size_t e = s.find('e');
  std::string mant = s.substr(0, e);
  if (mant.find('.') != std::string::npos) {
    while (mant.back() == '0') mant.pop_back();
    if (mant.back() == '.') mant.pop_back();
  }
  return tbl_detail::tidy_exponent(mant + s.substr(e));
}

// "1,234,567"; "-1,234".
inline std::string format_int_grouped(i64 v) {
  const bool neg = v < 0;
  unsigned long long u = neg ? 0ull - static_cast<unsigned long long>(v) : static_cast<unsigned long long>(v);
  std::string digits = std::to_string(u);
  return (neg ? "-" : "") + tbl_detail::group_digits(digits);
}

// `time` value (ns since the Unix epoch, UTC) -> "2024-03-15 09:30:00.123".
inline std::string format_time_iso(i64 ns) { std::string s; tbl_detail::append_time_iso(s, ns); return s; }

// `time` value -> "2024-03-15".
inline std::string format_date(i64 ns) {
  std::string s;
  tbl_detail::append_date(s, tbl_detail::floor_div(ns, ns_per_day));
  return s;
}

// `clock` value (ns since midnight) -> "09:30:00" (a fraction is appended when non-zero). Negative values get a "-".
inline std::string format_clock(i64 ns_since_midnight) {
  std::string s;
  i64 v = ns_since_midnight;
  if (v < 0) { s += '-'; v = -v; }
  tbl_detail::append_hms(s, v / ns_per_sec, v % ns_per_sec);
  return s;
}

// Clock part of a `time` value (the `{t as clock}` case).
inline std::string format_clock_of_time(i64 ns) {
  const i64 days = tbl_detail::floor_div(ns, ns_per_day);
  return format_clock(ns - days * ns_per_day);
}

// --- shared cell formatter -------------------------------------------------------------------------------

inline void append_value_text(std::string& out, const Column& c, i64 row) {
  using namespace tbl_detail;
  switch (c.dtype) {
    case Dtype::I64: case Dtype::I32: append_i64(out, c.get_i64(row)); break;
    case Dtype::F64: append_shortest(out, c.get_f64(row)); break;
    case Dtype::F32:
      if (row < 0 || row >= c.rows) out += "nan"; else append_shortest(out, c.ptr<float>()[row]);
      break;
    case Dtype::Bool: out += c.get_bool(row) ? "true" : "false"; break;
    case Dtype::Time: append_time_iso(out, c.get_i64(row)); break;
    case Dtype::Text: out += c.get_text(row); break;
  }
}

// One cell as full-precision text (what CSV and `as text` use). Out-of-range rows give "".
inline std::string format_value_text(const Column& c, i64 row) {
  std::string s;
  if (row < 0 || row >= c.rows) return s;
  append_value_text(s, c, row);
  return s;
}

// --- terminal grid ---------------------------------------------------------------------------------------

namespace tbl_detail {

// Decodes one UTF-8 sequence; an invalid byte decodes as U+FFFD with length 1.
inline int decode_utf8(const char* p, const char* end, char32_t& cp) {
  const unsigned char c = static_cast<unsigned char>(*p);
  if (c < 0x80) { cp = c; return 1; }
  int len = 0;
  char32_t v = 0;
  if ((c & 0xE0) == 0xC0) { len = 2; v = c & 0x1F; }
  else if ((c & 0xF0) == 0xE0) { len = 3; v = c & 0x0F; }
  else if ((c & 0xF8) == 0xF0) { len = 4; v = c & 0x07; }
  else { cp = 0xFFFD; return 1; }
  if (end - p < len) { cp = 0xFFFD; return 1; }
  for (int i = 1; i < len; ++i) {
    const unsigned char cc = static_cast<unsigned char>(p[i]);
    if ((cc & 0xC0) != 0x80) { cp = 0xFFFD; return 1; }
    v = (v << 6) | (cc & 0x3F);
  }
  static constexpr char32_t min_for_len[5] = {0, 0, 0x80, 0x800, 0x10000};
  if (v < min_for_len[len] || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) { cp = 0xFFFD; return 1; }
  cp = v;
  return len;
}

inline int cp_width(char32_t cp) {
  if ((cp >= 0x0300 && cp <= 0x036F) || (cp >= 0x200B && cp <= 0x200F) || (cp >= 0xFE00 && cp <= 0xFE0F)) return 0;
  if ((cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
      (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE30 && cp <= 0xFE6F) || (cp >= 0xFF00 && cp <= 0xFF60) ||
      (cp >= 0xFFE0 && cp <= 0xFFE6) || (cp >= 0x1F300 && cp <= 0x1F64F) || (cp >= 0x1F900 && cp <= 0x1F9FF) ||
      (cp >= 0x20000 && cp <= 0x3FFFD))
    return 2;
  return 1;
}

inline int display_width(std::string_view s) {
  int w = 0;
  const char* p = s.data();
  const char* end = p + s.size();
  while (p < end) { char32_t cp; p += decode_utf8(p, end, cp); w += cp_width(cp); }
  return w;
}

// Cuts to at most `maxw` columns, ending in "..." when something was dropped.
inline std::string truncate_display(std::string_view s, int maxw) {
  if (display_width(s) <= maxw) return std::string(s);
  const int budget = maxw - 3;
  int w = 0;
  const char* p = s.data();
  const char* end = p + s.size();
  while (p < end) {
    char32_t cp;
    const int len = decode_utf8(p, end, cp);
    const int cw = cp_width(cp);
    if (w + cw > budget) break;
    w += cw;
    p += len;
  }
  return std::string(s.data(), static_cast<std::size_t>(p - s.data())) + "...";
}

// Control characters would break the grid; show them as escapes.
inline std::string sanitize_cell(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (char ch : s) {
    const unsigned char c = static_cast<unsigned char>(ch);
    if (c == '\n') out += "\\n";
    else if (c == '\t') out += "\\t";
    else if (c == '\r') out += "\\r";
    else if (c < 0x20 || c == 0x7f) { char b[8]; std::snprintf(b, sizeof b, "\\x%02x", c); out += b; }
    else out += ch;
  }
  return out;
}

inline std::string display_cell(const Column& c, i64 row) {
  switch (c.dtype) {
    case Dtype::F64: case Dtype::F32: return format_f64_sig(c.get_f64(row), 6);
    case Dtype::Text: return sanitize_cell(c.get_text(row));
    default: return format_value_text(c, row);
  }
}

inline bool right_aligned(Dtype d) {
  return d == Dtype::I64 || d == Dtype::I32 || d == Dtype::F64 || d == Dtype::F32;
}

}  // namespace tbl_detail

// Pretty grid for `show` in a terminal. Long tables show the first and last rows around a "..." row.
// `max_rows < 0` shows everything; `max_col_width <= 0` disables cell truncation (otherwise at least 4).
inline std::string table_to_text(const Table& t, i64 max_rows = 20, int max_col_width = 24) {
  using namespace tbl_detail;
  const std::size_t nc = t.cols.size();
  if (nc == 0) return "(table with no columns)\n";
  const i64 n = t.rows;
  const int maxw = max_col_width <= 0 ? INT_MAX : std::max(max_col_width, 4);

  i64 head_n = n, tail_n = 0;
  bool elided = false;
  if (max_rows >= 0 && n > max_rows) { head_n = (max_rows + 1) / 2; tail_n = max_rows / 2; elided = true; }

  std::vector<std::vector<std::string>> cells(nc);
  std::vector<std::string> header(nc);
  std::vector<int> width(nc);
  for (std::size_t k = 0; k < nc; ++k) {
    const Column& c = t.cols[k];
    header[k] = truncate_display(sanitize_cell(c.name), maxw);
    width[k] = display_width(header[k]);
    auto& col = cells[k];
    auto add_row = [&](i64 r) {
      col.push_back(truncate_display(display_cell(c, r), maxw));
      width[k] = std::max(width[k], display_width(col.back()));
    };
    for (i64 r = 0; r < head_n; ++r) add_row(r);
    if (elided) { col.push_back("..."); width[k] = std::max(width[k], 3); }
    for (i64 r = n - tail_n; r < n; ++r) add_row(r);
  }

  std::string out;
  auto pad_cell = [&](std::string& line, const std::string& s, std::size_t k, bool right) {
    const int pad = width[k] - display_width(s);
    if (right) { line.append(static_cast<std::size_t>(pad), ' '); line += s; }
    else { line += s; line.append(static_cast<std::size_t>(pad), ' '); }
  };
  auto finish_line = [&](std::string& line) {
    while (!line.empty() && line.back() == ' ') line.pop_back();
    out += line;
    out += '\n';
  };

  std::string line;
  for (std::size_t k = 0; k < nc; ++k) {
    if (k) line += " | ";
    pad_cell(line, header[k], k, right_aligned(t.cols[k].dtype));
  }
  finish_line(line);
  line.clear();
  for (std::size_t k = 0; k < nc; ++k) {
    if (k) line += "-+-";
    line.append(static_cast<std::size_t>(width[k]), '-');
  }
  out += line;
  out += '\n';
  const std::size_t body = cells[0].size();
  for (std::size_t r = 0; r < body; ++r) {
    line.clear();
    for (std::size_t k = 0; k < nc; ++k) {
      if (k) line += " | ";
      pad_cell(line, cells[k][r], k, right_aligned(t.cols[k].dtype));
    }
    finish_line(line);
  }

  out += '(';
  if (elided) out += std::to_string(head_n + tail_n) + " of ";
  out += std::to_string(n) + (n == 1 ? " row" : " rows");
  if (elided) out += " shown";
  out += ", " + std::to_string(nc) + (nc == 1 ? " column: " : " columns: ");
  for (std::size_t k = 0; k < nc; ++k) {
    if (k) out += ", ";
    out += t.cols[k].name;
    out += " (";
    out += dtype_name(t.cols[k].dtype);
    out += ')';
  }
  out += ")\n";
  return out;
}

// --- JSON (table.json for the app) ------------------------------------------------------------------------

namespace tbl_detail {

// Appends `s` as a JSON string literal. Valid UTF-8 passes through; invalid bytes become U+FFFD.
inline void append_json_string(std::string& out, std::string_view s) {
  out += '"';
  const char* p = s.data();
  const char* end = p + s.size();
  while (p < end) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c < 0x80) {
      switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        default:
          if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); out += b; }
          else out += static_cast<char>(c);
      }
      ++p;
      continue;
    }
    char32_t cp;
    const int len = decode_utf8(p, end, cp);
    if (cp == 0xFFFD && !(len == 3 && static_cast<unsigned char>(p[0]) == 0xEF && static_cast<unsigned char>(p[1]) == 0xBF &&
                          static_cast<unsigned char>(p[2]) == 0xBD)) {
      out += "\\ufffd";
    } else {
      out.append(p, static_cast<std::size_t>(len));
    }
    p += len;
  }
  out += '"';
}

inline void append_json_cell(std::string& out, const Column& c, i64 row) {
  switch (c.dtype) {
    case Dtype::I64: case Dtype::I32: append_i64(out, c.get_i64(row)); break;
    case Dtype::F64: case Dtype::F32: {
      const double v = c.get_f64(row);
      if (!is_finite(v)) out += "null";
      else if (c.dtype == Dtype::F32) append_shortest(out, c.ptr<float>()[row]);
      else append_shortest(out, v);
      break;
    }
    case Dtype::Bool: out += c.get_bool(row) ? "true" : "false"; break;
    case Dtype::Time: { std::string s; append_time_iso(s, c.get_i64(row)); append_json_string(out, s); break; }
    case Dtype::Text: append_json_string(out, c.get_text(row)); break;
  }
}

}  // namespace tbl_detail

// The `table.json` of docs/FORMATS.md section 8: {"title","rows_total","columns":[{"name","dtype"}],"rows":[[...]]}.
// Only the first `max_rows` rows are written (`rows_total` is the full count). `dtype` is the Scrub name
// (int, float, bool, time, text, int32, float32). Compact output, no trailing newline.
inline std::string table_to_json(const Table& t, const std::string& title, i64 max_rows = 1000) {
  using namespace tbl_detail;
  const i64 shown = max_rows < 0 ? t.rows : std::min(t.rows, max_rows);
  std::string out;
  out.reserve(static_cast<std::size_t>(64 + shown * static_cast<i64>(t.cols.size()) * 8));
  out += "{\"title\":";
  append_json_string(out, title);
  out += ",\"rows_total\":";
  append_i64(out, t.rows);
  out += ",\"columns\":[";
  for (std::size_t k = 0; k < t.cols.size(); ++k) {
    if (k) out += ',';
    out += "{\"name\":";
    append_json_string(out, t.cols[k].name);
    out += ",\"dtype\":\"";
    out += dtype_name(t.cols[k].dtype);
    out += "\"}";
  }
  out += "],\"rows\":[";
  for (i64 r = 0; r < shown; ++r) {
    if (r) out += ',';
    out += '[';
    for (std::size_t k = 0; k < t.cols.size(); ++k) {
      if (k) out += ',';
      append_json_cell(out, t.cols[k], r);
    }
    out += ']';
  }
  out += "]}";
  return out;
}

// --- CSV --------------------------------------------------------------------------------------------------

namespace tbl_detail {

inline bool csv_needs_quotes(std::string_view s) {
  if (s.empty()) return false;
  if (s.front() == ' ' || s.back() == ' ') return true;
  for (char c : s) if (c == ',' || c == '"' || c == '\n' || c == '\r') return true;
  return false;
}

inline void append_csv_field(std::string& out, std::string_view s, bool force_quote) {
  if (!force_quote && !csv_needs_quotes(s)) { out += s; return; }
  out += '"';
  for (char c : s) { if (c == '"') out += '"'; out += c; }
  out += '"';
}

inline std::FILE* open_utf8(const std::string& path, const char* mode) {
#ifdef _WIN32
  std::wstring wp, wm;
  const char* p = path.data();
  const char* end = p + path.size();
  while (p < end) {
    char32_t cp;
    p += decode_utf8(p, end, cp);
    if (cp >= 0x10000) { cp -= 0x10000; wp += static_cast<wchar_t>(0xD800 + (cp >> 10)); wp += static_cast<wchar_t>(0xDC00 + (cp & 0x3FF)); }
    else wp += static_cast<wchar_t>(cp);
  }
  for (const char* m = mode; *m; ++m) wm += static_cast<wchar_t>(*m);
  return _wfopen(wp.c_str(), wm.c_str());
#else
  return std::fopen(path.c_str(), mode);
#endif
}

}  // namespace tbl_detail

// Writes `t` as RFC-4180 CSV: header row, LF line endings, UTF-8 without BOM. Fields are quoted when they hold
// a comma, quote, CR/LF or edge spaces. Floats round-trip exactly, times are ISO-8601 UTC, bools are
// true/false, NaN is an empty cell (`nan` when the table has a single column, so the row is not a blank line).
// Streams through a 1 MB buffer, so memory use does not depend on table size.
// `header_rename` maps column names to the header text written for them (used to turn `time_` back into `time`).
inline void write_csv(const Table& t, const std::string& path,
                      const std::vector<std::pair<std::string, std::string>>& header_rename = {}) {
  using namespace tbl_detail;
  std::FILE* f = open_utf8(path, "wb");
  if (!f) throw std::runtime_error("save: cannot open '" + path + "' for writing");
  struct Closer { std::FILE* f; ~Closer() { if (f) std::fclose(f); } } closer{f};
  const std::size_t nc = t.cols.size();
  std::string buf;
  buf.reserve((1u << 20) + 4096);
  bool ok = true;
  auto flush = [&] {
    if (!buf.empty() && std::fwrite(buf.data(), 1, buf.size(), f) != buf.size()) ok = false;
    buf.clear();
  };
  for (std::size_t k = 0; k < nc; ++k) {
    if (k) buf += ',';
    const std::string* head = &t.cols[k].name;
    for (const auto& rn : header_rename)
      if (rn.first == *head) { head = &rn.second; break; }
    append_csv_field(buf, *head, nc == 1 && head->empty());
  }
  if (nc) buf += '\n';
  for (i64 r = 0; r < t.rows && nc; ++r) {
    for (std::size_t k = 0; k < nc; ++k) {
      if (k) buf += ',';
      const Column& c = t.cols[k];
      switch (c.dtype) {
        case Dtype::Text: append_csv_field(buf, c.get_text(r), nc == 1 && c.get_text(r).empty()); break;
        case Dtype::F64: case Dtype::F32:
          if (is_nan(c.get_f64(r))) { if (nc == 1) buf += "nan"; }
          else append_value_text(buf, c, r);
          break;
        default: append_value_text(buf, c, r);
      }
    }
    buf += '\n';
    if (buf.size() >= (1u << 20)) flush();
  }
  flush();
  if (std::fflush(f) != 0) ok = false;
  if (!ok) throw std::runtime_error("save: error while writing '" + path + "' (disk full?)");
}

}  // namespace scrub
