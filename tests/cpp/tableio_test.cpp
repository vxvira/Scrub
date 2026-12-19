// Tests for runtime/include/scrub/tableio.hpp: value formatters, terminal grid, table.json, CSV writer.
#include <scrub/tableops.hpp>
#include <scrub/tableio.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>

#define SCRUB_NO_MAIN
#include "check.hpp"
using namespace scrub;

namespace {

Table mk(std::vector<Column> cols) { return make_table("t", std::move(cols)); }

// UTF-8 std::string <-> filesystem::path (narrow paths would be read in the Windows ANSI code page).
std::filesystem::path u8p(const std::string& s) {
  return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}
std::string u8s(const std::filesystem::path& p) {
  const auto u = p.u8string();
  return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}

std::string slurp(const std::string& path) {
  std::ifstream f(u8p(path), std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

std::string tmp_path(const char* name) {
  return u8s(std::filesystem::temp_directory_path() / (std::string("scrub_tableio_") + name));
}

// --- minimal JSON parser used to validate table_to_json output ----------------------------------------
struct J {
  enum K { Null, Bool, Num, Str, Arr, Obj } k = Null;
  bool b = false;
  double num = 0;
  std::string s, raw;
  std::vector<J> a;
  std::vector<std::pair<std::string, J>> o;
  const J* get(const std::string& key) const { for (auto& kv : o) if (kv.first == key) return &kv.second; return nullptr; }
};

struct JParser {
  std::string src;  // owned copy: callers pass temporaries
  const char* p;
  const char* e;
  bool ok = true;
  explicit JParser(std::string s) : src(std::move(s)), p(src.data()), e(src.data() + src.size()) {}
  JParser(const JParser&) = delete;
  void ws() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r')) ++p; }
  bool lit(const char* w) { std::size_t n = std::strlen(w); if (static_cast<std::size_t>(e - p) >= n && !std::memcmp(p, w, n)) { p += n; return true; } return false; }
  static void put_utf8(std::string& s, unsigned cp) {
    if (cp < 0x80) s += static_cast<char>(cp);
    else if (cp < 0x800) { s += static_cast<char>(0xC0 | (cp >> 6)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { s += static_cast<char>(0xE0 | (cp >> 12)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
    else { s += static_cast<char>(0xF0 | (cp >> 18)); s += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); s += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); s += static_cast<char>(0x80 | (cp & 0x3F)); }
  }
  bool str(std::string& out) {
    if (p >= e || *p != '"') return ok = false;
    ++p;
    while (p < e && *p != '"') {
      unsigned char c = static_cast<unsigned char>(*p);
      if (c < 0x20) return ok = false;  // raw control characters are illegal in JSON strings
      if (c == '\\') {
        ++p;
        if (p >= e) return ok = false;
        char x = *p++;
        switch (x) {
          case '"': out += '"'; break; case '\\': out += '\\'; break; case '/': out += '/'; break;
          case 'b': out += '\b'; break; case 'f': out += '\f'; break; case 'n': out += '\n'; break;
          case 'r': out += '\r'; break; case 't': out += '\t'; break;
          case 'u': {
            if (e - p < 4) return ok = false;
            unsigned v = static_cast<unsigned>(std::strtoul(std::string(p, 4).c_str(), nullptr, 16));
            p += 4;
            put_utf8(out, v);
            break;
          }
          default: return ok = false;
        }
      } else { out += *p++; }
    }
    if (p >= e) return ok = false;
    ++p;
    return true;
  }
  J val() {
    J j;
    ws();
    if (p >= e) { ok = false; return j; }
    if (*p == '{') {
      ++p; j.k = J::Obj; ws();
      if (p < e && *p == '}') { ++p; return j; }
      while (ok) {
        ws(); std::string key;
        if (!str(key)) return j;
        ws();
        if (p >= e || *p != ':') { ok = false; return j; }
        ++p;
        j.o.emplace_back(key, val());
        ws();
        if (p < e && *p == ',') { ++p; continue; }
        if (p < e && *p == '}') { ++p; break; }
        ok = false;
      }
    } else if (*p == '[') {
      ++p; j.k = J::Arr; ws();
      if (p < e && *p == ']') { ++p; return j; }
      while (ok) {
        j.a.push_back(val());
        ws();
        if (p < e && *p == ',') { ++p; continue; }
        if (p < e && *p == ']') { ++p; break; }
        ok = false;
      }
    } else if (*p == '"') { j.k = J::Str; str(j.s); }
    else if (lit("null")) j.k = J::Null;
    else if (lit("true")) { j.k = J::Bool; j.b = true; }
    else if (lit("false")) { j.k = J::Bool; j.b = false; }
    else {
      char* end = nullptr;
      const char* start = p;
      j.num = std::strtod(p, &end);
      if (end == p) { ok = false; return j; }
      j.raw.assign(start, static_cast<std::size_t>(end - start));
      j.k = J::Num;
      p = end;
    }
    return j;
  }
  J parse() { J j = val(); ws(); if (p != e) ok = false; return j; }
};

std::string rand_utf8(std::mt19937_64& rng, int max_len) {
  std::string s;
  const int n = static_cast<int>(rng() % static_cast<unsigned>(max_len + 1));
  for (int i = 0; i < n; ++i) {
    switch (rng() % 7) {
      case 0: s += static_cast<char>(rng() % 0x20); break;                                  // control
      case 1: s += "\"\\,\n\r\t "[rng() % 7]; break;                                        // specials
      case 2: JParser::put_utf8(s, 0x80 + static_cast<unsigned>(rng() % 0x700)); break;      // 2-byte
      case 3: { unsigned cp = 0x800 + static_cast<unsigned>(rng() % 0xF000); if (cp >= 0xD800 && cp <= 0xDFFF) cp = 0x4E00; JParser::put_utf8(s, cp); break; }
      case 4: JParser::put_utf8(s, 0x10000 + static_cast<unsigned>(rng() % 0xFFFF)); break;  // 4-byte
      default: s += static_cast<char>('a' + rng() % 26);
    }
  }
  return s;
}

}  // namespace

// --- number / time formatting ------------------------------------------------------------------------------

TEST(format_f64_literals) {
  CHECK(format_f64(5.0) == "5");
  CHECK(format_f64(-5.0) == "-5");
  CHECK(format_f64(0.0) == "0");
  CHECK(format_f64(-0.0) == "0");
  CHECK(format_f64(0.1) == "0.1");
  CHECK(format_f64(0.1 + 0.2) == "0.30000000000000004");
  CHECK(format_f64(3.5) == "3.5");
  CHECK(format_f64(4500.25) == "4500.25");
  CHECK(format_f64(100000.0) == "100000");
  CHECK(format_f64(1e15) == "1000000000000000");
  CHECK(format_f64(1e16) == "1e16");
  CHECK(format_f64(1.5e22) == "1.5e22");
  CHECK(format_f64(123456789012345680.0) == "1.2345678901234568e17");
  CHECK(format_f64(0.0001) == "0.0001");
  CHECK(format_f64(0.00001) == "1e-5");
  CHECK(format_f64(1.25e-7) == "1.25e-7");
  CHECK(format_f64(-2.5e-10) == "-2.5e-10");
  CHECK(format_f64(NaN) == "nan");
  CHECK(format_f64(Inf) == "inf");
  CHECK(format_f64(-Inf) == "-inf");
  CHECK(format_f64(1.7976931348623157e308) == "1.7976931348623157e308");
  CHECK(format_f64(5e-324) == "5e-324");
  CHECK(format_f32(0.1f) == "0.1");
  CHECK(format_f32(16777216.0f) == "16777216");
}

TEST(format_f64_round_trips) {
  std::mt19937_64 rng(12345);
  int bad = 0;
  for (int i = 0; i < 200000; ++i) {
    std::uint64_t bits = rng();
    double x;
    std::memcpy(&x, &bits, 8);
    if (!std::isfinite(x)) continue;
    const std::string s = format_f64(x);
    if (std::strtod(s.c_str(), nullptr) != x) ++bad;
  }
  CHECK(bad == 0);
  for (int i = 0; i < 100000; ++i) {  // "nice" decimals as they appear in price data
    const double x = static_cast<double>(static_cast<std::int64_t>(rng() % 20000000) - 10000000) / 100.0;
    const std::string s = format_f64(x);
    if (std::strtod(s.c_str(), nullptr) != x) ++bad;
  }
  CHECK(bad == 0);
}

TEST(format_percent_money_places_sci_grouped) {
  CHECK(format_percent(0.123) == "12.3%");
  CHECK(format_percent(0.5) == "50%");
  CHECK(format_percent(1.0) == "100%");
  CHECK(format_percent(0.12345) == "12.35%" || format_percent(0.12345) == "12.34%");
  CHECK(format_percent(-0.0001) == "-0.01%");
  CHECK(format_percent(0.0) == "0%");
  CHECK(format_percent(-0.000001) == "0%");
  CHECK(format_percent(NaN) == "nan");
  CHECK(format_percent(Inf) == "inf%");

  CHECK(format_money(1234.5) == "$1,234.50");
  CHECK(format_money(-3) == "-$3.00");
  CHECK(format_money(1234567.891) == "$1,234,567.89");
  CHECK(format_money(0) == "$0.00");
  CHECK(format_money(-0.001) == "$0.00");
  CHECK(format_money(999.999) == "$1,000.00");
  CHECK(format_money(12) == "$12.00");
  CHECK(format_money(NaN) == "nan");

  CHECK(format_places(3.14159, 2) == "3.14");
  CHECK(format_places(2.0, 3) == "2.000");
  CHECK(format_places(-0.001, 2) == "0.00");
  CHECK(format_places(1e10, 1) == "10000000000.0");
  CHECK(format_places(7.0, 0) == "7");
  CHECK(format_places(1.005, 2) == "1.00" || format_places(1.005, 2) == "1.01");  // binary representation decides
  CHECK(format_places(5.0, -3) == "5");  // negative places clamp to 0
  CHECK(format_places(NaN, 2) == "nan");

  CHECK(format_sci(12345.678) == "1.23457e4");
  CHECK(format_sci(0.00012) == "1.2e-4");
  CHECK(format_sci(0.0) == "0");
  CHECK(format_sci(-1e100) == "-1e100");
  CHECK(format_sci(1.0) == "1e0");
  CHECK(format_sci(Inf) == "inf");

  CHECK(format_int_grouped(1234567) == "1,234,567");
  CHECK(format_int_grouped(-1234) == "-1,234");
  CHECK(format_int_grouped(999) == "999");
  CHECK(format_int_grouped(1000) == "1,000");
  CHECK(format_int_grouped(0) == "0");
  CHECK(format_int_grouped(INT64_MIN) == "-9,223,372,036,854,775,808");
  CHECK(format_int_grouped(INT64_MAX) == "9,223,372,036,854,775,807");
}

TEST(format_time_and_clock) {
  CHECK(format_time_iso(0) == "1970-01-01 00:00:00");
  CHECK(format_time_iso(1710495000123000000LL) == "2024-03-15 09:30:00.123");
  CHECK(format_time_iso(1710495000123456000LL) == "2024-03-15 09:30:00.123456");
  CHECK(format_time_iso(1710495000123456789LL) == "2024-03-15 09:30:00.123456789");
  CHECK(format_time_iso(1710495000000000001LL) == "2024-03-15 09:30:00.000000001");
  CHECK(format_time_iso(1710495000500000000LL) == "2024-03-15 09:30:00.500");
  CHECK(format_time_iso(-1) == "1969-12-31 23:59:59.999999999");
  CHECK(format_time_iso(-ns_per_day) == "1969-12-31 00:00:00");
  CHECK(format_time_iso(1709164800LL * ns_per_sec) == "2024-02-29 00:00:00");   // leap day
  CHECK(format_time_iso(4107542400LL * ns_per_sec) == "2100-03-01 00:00:00");   // 2100 is not a leap year
  CHECK(format_time_iso(951782400LL * ns_per_sec) == "2000-02-29 00:00:00");    // 2000 is
  CHECK(format_time_iso(-2208988800LL * ns_per_sec) == "1900-01-01 00:00:00");
  CHECK(format_time_iso(INT64_MAX) == "2262-04-11 23:47:16.854775807");
  CHECK(format_time_iso(INT64_MIN) == "1677-09-21 00:12:43.145224192");
  CHECK(format_date(1710495000123000000LL) == "2024-03-15");
  CHECK(format_date(-1) == "1969-12-31");
  CHECK(format_clock(9 * ns_per_hour + 30 * ns_per_min) == "09:30:00");
  CHECK(format_clock(16 * ns_per_hour + 15 * ns_per_sec) == "16:00:15");
  CHECK(format_clock(9 * ns_per_hour + 30 * ns_per_min + 250'000'000) == "09:30:00.250");
  CHECK(format_clock(0) == "00:00:00");
  CHECK(format_clock(-ns_per_min) == "-00:01:00");
  CHECK(format_clock_of_time(1710495000123000000LL) == "09:30:00.123");
  CHECK(format_clock_of_time(-1) == "23:59:59.999999999");
}

TEST(format_value_text_all_dtypes) {
  Table t = mk({Column::from_f64("f", {1.5, NaN, 1e-7}), Column::from_i64("i", {-3, 0, 42}), Column::from_bool("b", {1, 0, 1}),
                Column::from_time("tm", {0, 1000000000, 1710495000123000000LL}), Column::from_text("s", {"a", "", "x,y"})});
  CHECK(format_value_text(t.at("f"), 0) == "1.5");
  CHECK(format_value_text(t.at("f"), 1) == "nan");
  CHECK(format_value_text(t.at("f"), 2) == "1e-7");
  CHECK(format_value_text(t.at("i"), 0) == "-3");
  CHECK(format_value_text(t.at("b"), 0) == "true");
  CHECK(format_value_text(t.at("b"), 1) == "false");
  CHECK(format_value_text(t.at("tm"), 1) == "1970-01-01 00:00:01");
  CHECK(format_value_text(t.at("tm"), 2) == "2024-03-15 09:30:00.123");
  CHECK(format_value_text(t.at("s"), 2) == "x,y");
  CHECK(format_value_text(t.at("s"), 9) == "");
  CHECK(format_value_text(t.at("s"), -1) == "");
}

// --- terminal grid -----------------------------------------------------------------------------------------

TEST(grid_basic_alignment) {
  Table t = mk({Column::from_text("name", {"Ann", "Bo", "Christopher"}), Column::from_i64("age", {31, 7, 1000}),
                Column::from_f64("score", {88.5, NaN, 92.123456789})});
  const std::string want =
      "name        |  age |   score\n"
      "------------+------+--------\n"
      "Ann         |   31 |    88.5\n"
      "Bo          |    7 |     nan\n"
      "Christopher | 1000 | 92.1235\n"
      "(3 rows, 3 columns: name (text), age (int), score (float))\n";
  CHECK(table_to_text(t) == want);
}

TEST(grid_float_formatting) {
  Table t = mk({Column::from_f64("x", {1234567.8, 0.000012345, 123456.78, 1e20, -0.1 - 0.2, 100.0, 1e-9, 4500.25})});
  const std::string s = table_to_text(t);
  CHECK(s.find("1234568\n") != std::string::npos);
  CHECK(s.find("1.2345e-5") != std::string::npos);
  CHECK(s.find("123457\n") != std::string::npos);
  CHECK(s.find("1e20") != std::string::npos);
  CHECK(s.find("-0.3\n") != std::string::npos);
  CHECK(s.find(" 100\n") != std::string::npos);
  CHECK(s.find("1e-9") != std::string::npos);
  CHECK(s.find("4500.25") != std::string::npos);
}

TEST(grid_truncated_rows) {
  std::vector<i64> v;
  for (i64 i = 0; i < 10; ++i) v.push_back(i);
  Table t = mk({Column::from_i64("n", v)});
  const std::string want =
      "  n\n"
      "---\n"
      "  0\n"
      "  1\n"
      "...\n"
      "  8\n"
      "  9\n"
      "(4 of 10 rows shown, 1 column: n (int))\n";
  CHECK(table_to_text(t, 4) == want);
  // odd limit: head gets the extra row
  const std::string w3 = table_to_text(t, 3);
  CHECK(w3 == "  n\n---\n  0\n  1\n...\n  9\n(3 of 10 rows shown, 1 column: n (int))\n");
  // exactly at the limit: no marker
  CHECK(table_to_text(t, 10).find("...") == std::string::npos);
  CHECK(table_to_text(t, -1).find("(10 rows, 1 column: n (int))") != std::string::npos);
  // zero rows allowed: only the marker
  CHECK(table_to_text(t, 0) == "  n\n---\n...\n(0 of 10 rows shown, 1 column: n (int))\n");
}

TEST(grid_cell_truncation_and_unicode) {
  Table t = mk({Column::from_text("s", {"abcdefghijklmnop", "short"})});
  const std::string s = table_to_text(t, 20, 8);
  CHECK(s == "s\n--------\nabcde...\nshort\n(2 rows, 1 column: s (text))\n");
  CHECK(table_to_text(t, 20, 0).find("abcdefghijklmnop") != std::string::npos);   // unlimited
  CHECK(table_to_text(t, 20, 2).find("a...") != std::string::npos);               // minimum width 4

  // width is measured in display columns: "e-acute" is 1 wide, CJK characters are 2 wide
  Table u = mk({Column::from_text("w", {"caf\xC3\xA9", "\xE6\x97\xA5\xE6\x9C\xAC", "ab"}), Column::from_i64("n", {1, 2, 3})});
  const std::string want =
      "w    | n\n"
      "-----+--\n"
      "caf\xC3\xA9 | 1\n"
      "\xE6\x97\xA5\xE6\x9C\xAC | 2\n"
      "ab   | 3\n"
      "(3 rows, 2 columns: w (text), n (int))\n";
  CHECK(table_to_text(u) == want);
  // truncation never splits a UTF-8 sequence
  Table v = mk({Column::from_text("w", {"\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9"})});
  CHECK(table_to_text(v, 20, 5).find("\xC3\xA9\xC3\xA9...") != std::string::npos);
}

TEST(grid_control_chars_and_edges) {
  Table t = mk({Column::from_text("s", {"a\nb", "x\ty", "\x01"})});
  const std::string s = table_to_text(t);
  CHECK(s.find("a\\nb") != std::string::npos);
  CHECK(s.find("x\\ty") != std::string::npos);
  CHECK(s.find("\\x01") != std::string::npos);
  CHECK(s.find('\n', s.find("a\\nb")) != std::string::npos);

  Table empty_rows = mk({Column::from_f64("a", {}), Column::from_text("b", {})});
  CHECK(table_to_text(empty_rows) == "a | b\n--+--\n(0 rows, 2 columns: a (float), b (text))\n");
  CHECK(table_to_text(Table{}) == "(table with no columns)\n");

  Table one = mk({Column::from_bool("flag", {1}), Column::from_time("tm", {0})});
  CHECK(table_to_text(one) == "flag | tm\n-----+--------------------\ntrue | 1970-01-01 00:00:00\n(1 row, 2 columns: flag (bool), tm (time))\n");
}

// --- JSON --------------------------------------------------------------------------------------------------

TEST(json_exact_shape) {
  Table t = mk({Column::from_i64("n", {1, -2}), Column::from_f64("x", {1.5, NaN}), Column::from_bool("b", {1, 0}),
                Column::from_time("tm", {0, 1710495000123000000LL}), Column::from_text("s", {"a", "q\"uote"})});
  const std::string want =
      "{\"title\":\"trades\",\"rows_total\":2,\"columns\":[{\"name\":\"n\",\"dtype\":\"int\"},{\"name\":\"x\",\"dtype\":\"float\"},"
      "{\"name\":\"b\",\"dtype\":\"bool\"},{\"name\":\"tm\",\"dtype\":\"time\"},{\"name\":\"s\",\"dtype\":\"text\"}],"
      "\"rows\":[[1,1.5,true,\"1970-01-01 00:00:00\",\"a\"],[-2,null,false,\"2024-03-15 09:30:00.123\",\"q\\\"uote\"]]}";
  CHECK(table_to_json(t, "trades") == want);
}

TEST(json_head_limit_and_empty) {
  std::vector<i64> v;
  for (i64 i = 0; i < 2500; ++i) v.push_back(i);
  Table t = mk({Column::from_i64("n", v)});
  JParser p(table_to_json(t, "big"));
  J j = p.parse();
  CHECK(p.ok);
  CHECK(j.get("rows_total")->num == 2500);
  CHECK(j.get("rows")->a.size() == 1000);
  CHECK(j.get("rows")->a[999].a[0].num == 999);
  JParser p2(table_to_json(t, "big", 3));
  J j2 = p2.parse();
  CHECK(j2.get("rows")->a.size() == 3);
  JParser p3(table_to_json(t, "big", -1));
  CHECK(p3.parse().get("rows")->a.size() == 2500);

  CHECK(table_to_json(Table{}, "") == "{\"title\":\"\",\"rows_total\":0,\"columns\":[],\"rows\":[]}");
  Table z = mk({Column::from_f64("a", {})});
  CHECK(table_to_json(z, "z") == "{\"title\":\"z\",\"rows_total\":0,\"columns\":[{\"name\":\"a\",\"dtype\":\"float\"}],\"rows\":[]}");
}

TEST(json_escaping_literals) {
  Table t = mk({Column::from_text("s", {"back\\slash", "tab\there", "nl\nx", "cr\rx", "\x01\x1f", "caf\xC3\xA9", "\xF0\x9F\x98\x80",
                                        "\xFF\xFE", "\xC3", "\xED\xA0\x80", "</script>", "\x7f"})});
  const std::string js = table_to_json(t, "t\"itle\\");
  CHECK(js.find("\"title\":\"t\\\"itle\\\\\"") != std::string::npos);
  CHECK(js.find("[\"back\\\\slash\"]") != std::string::npos);
  CHECK(js.find("[\"tab\\there\"]") != std::string::npos);
  CHECK(js.find("[\"nl\\nx\"]") != std::string::npos);
  CHECK(js.find("[\"cr\\rx\"]") != std::string::npos);
  CHECK(js.find("[\"\\u0001\\u001f\"]") != std::string::npos);
  CHECK(js.find("[\"caf\xC3\xA9\"]") != std::string::npos);            // valid UTF-8 passes through
  CHECK(js.find("[\"\xF0\x9F\x98\x80\"]") != std::string::npos);
  CHECK(js.find("[\"\\ufffd\\ufffd\"]") != std::string::npos);        // invalid bytes -> U+FFFD
  CHECK(js.find("[\"\\ufffd\"],[\"\\ufffd\\ufffd\\ufffd\"]") != std::string::npos);  // truncated seq, then surrogate (3 bad bytes)
  CHECK(js.find("[\"</script>\"]") != std::string::npos);
  JParser p(js);
  J j = p.parse();
  CHECK(p.ok);
  CHECK(j.get("title")->s == "t\"itle\\");
  CHECK(j.get("rows")->a[4].a[0].s == "\x01\x1f");
}

TEST(json_random_roundtrip) {
  std::mt19937_64 rng(777);
  for (int iter = 0; iter < 60; ++iter) {
    const int n = 1 + static_cast<int>(rng() % 30);
    std::vector<std::string> ss;
    std::vector<f64> ff;
    std::vector<i64> ii;
    for (int i = 0; i < n; ++i) {
      ss.push_back(rand_utf8(rng, 24));
      ff.push_back(rng() % 5 == 0 ? NaN : static_cast<f64>(static_cast<std::int64_t>(rng())) / 1e7);
      ii.push_back(static_cast<i64>(rng()));
    }
    Table t = mk({Column::from_text("we\"ird,name\n" + std::to_string(iter), ss), Column::from_f64("f", ff), Column::from_i64("i", ii)});
    JParser p(table_to_json(t, rand_utf8(rng, 10)));
    J j = p.parse();
    CHECK(p.ok);
    if (!p.ok) continue;
    const J& rows = *j.get("rows");
    CHECK(static_cast<int>(rows.a.size()) == n);
    bool all = true;
    for (int i = 0; i < n && all; ++i) {
      all &= rows.a[static_cast<std::size_t>(i)].a[0].s == ss[static_cast<std::size_t>(i)];
      const J& fj = rows.a[static_cast<std::size_t>(i)].a[1];
      if (std::isnan(ff[static_cast<std::size_t>(i)])) all &= fj.k == J::Null; else all &= fj.num == ff[static_cast<std::size_t>(i)];
      all &= rows.a[static_cast<std::size_t>(i)].a[2].raw == std::to_string(ii[static_cast<std::size_t>(i)]);
    }
    CHECK(all);
  }
}

TEST(json_nonfinite_is_null) {
  Table t = mk({Column::from_f64("x", {Inf, -Inf, NaN, 2.0})});
  CHECK(table_to_json(t, "t").find("\"rows\":[[null],[null],[null],[2]]") != std::string::npos);
}

// --- CSV ---------------------------------------------------------------------------------------------------

TEST(csv_literal_output) {
  Table t = mk({Column::from_text("name", {"plain", "has,comma", "has\"quote", "line\nbreak", " lead", "trail ", ""}),
                Column::from_f64("x", {1.5, NaN, 0.1 + 0.2, -3, 1e22, 1e-7, Inf}), Column::from_bool("b", {1, 0, 1, 0, 1, 0, 1}),
                Column::from_time("tm", {0, 1, 2, 3, 4, 5, 1710495000123000000LL}), Column::from_i64("n", {1, 2, 3, 4, 5, 6, 7})});
  const std::string path = tmp_path("lit.csv");
  write_csv(t, path);
  const std::string want =
      "name,x,b,tm,n\n"
      "plain,1.5,true,1970-01-01 00:00:00,1\n"
      "\"has,comma\",,false,1970-01-01 00:00:00.000000001,2\n"
      "\"has\"\"quote\",0.30000000000000004,true,1970-01-01 00:00:00.000000002,3\n"
      "\"line\nbreak\",-3,false,1970-01-01 00:00:00.000000003,4\n"
      "\" lead\",1e22,true,1970-01-01 00:00:00.000000004,5\n"
      "\"trail \",1e-7,false,1970-01-01 00:00:00.000000005,6\n"
      ",inf,true,2024-03-15 09:30:00.123,7\n";
  CHECK(slurp(path) == want);
  std::filesystem::remove(path);
}

TEST(csv_single_column_keeps_blank_rows) {
  Table t = mk({Column::from_f64("x", {1, NaN, 3})});
  const std::string p1 = tmp_path("one1.csv");
  write_csv(t, p1);
  CHECK(slurp(p1) == "x\n1\nnan\n3\n");
  Table s = mk({Column::from_text("s", {"a", "", "b"})});
  const std::string p2 = tmp_path("one2.csv");
  write_csv(s, p2);
  CHECK(slurp(p2) == "s\na\n\"\"\nb\n");
  std::filesystem::remove(p1);
  std::filesystem::remove(p2);
}

TEST(csv_header_rename_restores_reserved_names) {
  Table t = mk({Column::from_f64("time_", {1, 2}), Column::from_f64("close", {3, 4})});
  const std::string p = tmp_path("rename.csv");
  write_csv(t, p, {{"time_", "time"}});
  CHECK(slurp(p) == "time,close\n1,3\n2,4\n");
  write_csv(t, p);
  CHECK(slurp(p) == "time_,close\n1,3\n2,4\n");
  std::filesystem::remove(p);
}

TEST(csv_empty_tables_and_errors) {
  const std::string p = tmp_path("empty.csv");
  write_csv(mk({Column::from_f64("a", {}), Column::from_text("b", {})}), p);
  CHECK(slurp(p) == "a,b\n");
  write_csv(Table{}, p);
  CHECK(slurp(p).empty());
  std::filesystem::remove(p);
  bool threw = false;
  try { write_csv(mk({Column::from_f64("a", {1})}), (std::filesystem::temp_directory_path() / "no_such_dir_scrub" / "x.csv").string()); }
  catch (const std::runtime_error& e) { threw = std::string(e.what()).find("cannot open") != std::string::npos; }
  CHECK(threw);
}

TEST(csv_unicode_path) {
  const std::string path = u8s(std::filesystem::temp_directory_path() / u8p("scrub_caf\xC3\xA9_\xE6\x97\xA5.csv"));
  write_csv(mk({Column::from_i64("a", {1, 2})}), path);
  CHECK(slurp(path) == "a\n1\n2\n");
  std::filesystem::remove(u8p(path));
}

namespace {
// RFC 4180 reader for the tests.
std::vector<std::vector<std::string>> parse_csv(const std::string& s) {
  std::vector<std::vector<std::string>> rows;
  std::vector<std::string> row;
  std::string field;
  bool in_q = false, any = false;
  for (std::size_t i = 0; i < s.size(); ++i) {
    char c = s[i];
    if (in_q) {
      if (c == '"') { if (i + 1 < s.size() && s[i + 1] == '"') { field += '"'; ++i; } else in_q = false; }
      else field += c;
    } else if (c == '"') { in_q = true; any = true; }
    else if (c == ',') { row.push_back(field); field.clear(); any = true; }
    else if (c == '\n') { row.push_back(field); field.clear(); rows.push_back(row); row.clear(); any = false; }
    else { field += c; any = true; }
  }
  if (any) { row.push_back(field); rows.push_back(row); }
  return rows;
}
}  // namespace

TEST(csv_random_roundtrip) {
  std::mt19937_64 rng(4242);
  const int n = 3000;
  std::vector<std::string> ss;
  std::vector<f64> ff, fg;
  std::vector<i64> ii, tt;
  std::vector<std::uint8_t> bb;
  for (int i = 0; i < n; ++i) {
    std::string s = rand_utf8(rng, 12);
    if (s.empty()) s = "x";  // empty text cannot be told apart from a missing value in CSV
    ss.push_back(s);
    std::uint64_t bits = rng();
    double x;
    std::memcpy(&x, &bits, 8);
    if (!std::isfinite(x)) x = 0.5;
    ff.push_back(x);
    fg.push_back(static_cast<f64>(static_cast<std::int64_t>(rng() % 200000000) - 100000000) / 100.0);
    ii.push_back(static_cast<i64>(rng()));
    tt.push_back(static_cast<i64>(rng() % 4'000'000'000'000'000'000ULL));
    bb.push_back(rng() & 1);
  }
  Table t = mk({Column::from_text("s", ss), Column::from_f64("f", ff), Column::from_f64("g", fg), Column::from_i64("i", ii),
                Column::from_time("tm", tt), Column::from_bool("b", bb)});
  const std::string path = tmp_path("rt.csv");
  write_csv(t, path);
  auto rows = parse_csv(slurp(path));
  std::filesystem::remove(path);
  CHECK(static_cast<int>(rows.size()) == n + 1);
  if (static_cast<int>(rows.size()) != n + 1) return;
  CHECK(rows[0] == (std::vector<std::string>{"s", "f", "g", "i", "tm", "b"}));
  int bad = 0;
  for (int i = 0; i < n; ++i) {
    const auto& r = rows[static_cast<std::size_t>(i) + 1];
    const std::size_t k = static_cast<std::size_t>(i);
    if (r.size() != 6) { ++bad; continue; }
    if (r[0] != ss[k]) ++bad;
    if (std::strtod(r[1].c_str(), nullptr) != ff[k]) ++bad;
    if (std::strtod(r[2].c_str(), nullptr) != fg[k]) ++bad;
    if (r[3] != std::to_string(ii[k])) ++bad;
    if (r[4] != format_time_iso(tt[k])) ++bad;
    if (r[5] != (bb[k] ? "true" : "false")) ++bad;
  }
  CHECK(bad == 0);
}

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output visible if a test crashes
  return scrub_test::run_all();
}
