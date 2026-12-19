// scrub::Value: the dynamic `any` type, plus its binary wire encoding (shared with runtime/python/scrub_value.py).
// Header-only, C++20, standard library only.
//
// Wire encoding (little-endian; every length/count is u32; one tag byte starts each value):
//   0  null        -
//   1  bool        u8 (0/1)
//   2  int         i64
//   3  float       f64 (IEEE bits, NaN payload kept)
//   4  text        u32 nbytes, UTF-8 bytes
//   5  list        u8 is_tuple, u32 count, count values
//   6  record      u32 count, count x (u32 keylen, key bytes, value)         (ordered)
//   7  f64 array   u32 count, count x f64 raw
//   8  i64 array   u32 count, count x i64 raw
//   9  text array  u32 count, u32 total_bytes, count x u32 len, UTF-8 bytes of all items concatenated
//   10 table       text-body name (u32 len, bytes), u32 rows, u32 ncols,
//                  per column: u32 keylen+name, u8 dtype (0 i64, 1 f64, 2 bool, 3 time, 4 text), data:
//                    i64/time: rows x i64 | f64: rows x f64 | bool: rows x u8 | text: u32 total_bytes, rows x u32 len, bytes
//   11 bool array  u32 count, count x u8 (0/1)
// Tag 11 is an addition to the list in FORMATS.md section 10 so numpy bool arrays stay exact and compact.
// I32/F32 table columns are widened to i64/f64 on encode; `time` columns are i64 ns since the Unix epoch.
#pragma once
#include <bit>
#include <cctype>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <charconv>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "core.hpp"
#include "table.hpp"

static_assert(std::endian::native == std::endian::little, "scrub::Value wire encoding assumes a little-endian host");

namespace scrub {

struct ValueError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// The numeric value of each enumerator is its wire tag.
enum class Kind : std::uint8_t { Null = 0, Bool = 1, Int = 2, Float = 3, Text = 4, List = 5, Record = 6,
                                 F64Array = 7, I64Array = 8, TextArray = 9, TableV = 10, BoolArray = 11 };

inline const char* kind_name(Kind k) {
  switch (k) {
    case Kind::Null: return "none";
    case Kind::Bool: return "bool";
    case Kind::Int: return "int";
    case Kind::Float: return "float";
    case Kind::Text: return "text";
    case Kind::List: return "list";
    case Kind::Record: return "record";
    case Kind::F64Array: return "list of float";
    case Kind::I64Array: return "list of int";
    case Kind::TextArray: return "list of text";
    case Kind::TableV: return "table";
    case Kind::BoolArray: return "list of bool";
  }
  return "?";
}

class Value;
namespace detail {
inline std::string display_string(const Value& v, int max_items);
inline std::string debug_string(const Value& v, int max_items);
[[noreturn]] inline void conv_fail(const Value& v, const char* to, const char* hint = nullptr);
}  // namespace detail

class Value {
 public:
  using F64Array = std::vector<double>;
  using I64Array = std::vector<std::int64_t>;
  using BoolArray = std::vector<std::uint8_t>;
  using TextArray = std::vector<std::string>;
  struct List {
    std::vector<Value> items;
    bool is_tuple = false;
  };
  // Parallel vectors keep this declarable while Value is still incomplete. Field lookup is linear (records are small).
  struct Record {
    std::vector<std::string> keys;
    std::vector<Value> vals;
  };

 private:
  using Storage = std::variant<std::monostate, bool, std::int64_t, double, std::string, List, Record, F64Array, I64Array,
                               TextArray, Table, BoolArray>;
  Storage v_;

 public:
  // ---- construction ------------------------------------------------------
  Value() = default;
  Value(std::nullptr_t) {}
  Value(bool b) : v_(std::in_place_type<bool>, b) {}
  template <std::integral T>
    requires(!std::same_as<T, bool>)
  Value(T i) {
    if constexpr (std::is_unsigned_v<T> && sizeof(T) >= 8) {
      if (i > static_cast<std::make_unsigned_t<std::int64_t>>(std::numeric_limits<std::int64_t>::max()))
        throw ValueError("integer " + std::to_string(i) + " does not fit in int (64-bit)");
    }
    v_.template emplace<std::int64_t>(static_cast<std::int64_t>(i));
  }
  template <std::floating_point T>
  Value(T f) : v_(std::in_place_type<double>, static_cast<double>(f)) {}
  Value(const char* s) : v_(std::in_place_type<std::string>, s) {}
  Value(std::string s) : v_(std::in_place_type<std::string>, std::move(s)) {}
  Value(std::string_view s) : v_(std::in_place_type<std::string>, s) {}
  Value(F64Array a) : v_(std::in_place_type<F64Array>, std::move(a)) {}
  Value(I64Array a) : v_(std::in_place_type<I64Array>, std::move(a)) {}
  Value(BoolArray a) : v_(std::in_place_type<BoolArray>, std::move(a)) {}
  Value(TextArray a) : v_(std::in_place_type<TextArray>, std::move(a)) {}
  Value(Table t) : v_(std::in_place_type<Table>, std::move(t)) {}

  static Value list(std::vector<Value> items = {}, bool is_tuple = false) {
    Value v;
    List l;
    l.items = std::move(items);
    l.is_tuple = is_tuple;
    v.v_.template emplace<List>(std::move(l));
    return v;
  }
  static Value tuple(std::vector<Value> items) { return list(std::move(items), true); }
  static Value record() {
    Value v;
    v.v_.template emplace<Record>();
    return v;
  }
  static inline Value record(std::vector<std::pair<std::string, Value>> fields);
  static inline Value from_matrix(const Matrix& m);  // list (rows) of float arrays

  // ---- inspection --------------------------------------------------------
  Kind kind() const { return static_cast<Kind>(v_.index()); }
  const char* kind_name() const { return scrub::kind_name(kind()); }
  bool is_null() const { return v_.index() == 0; }
  bool is_bool() const { return kind() == Kind::Bool; }
  bool is_int() const { return kind() == Kind::Int; }
  bool is_float() const { return kind() == Kind::Float; }
  bool is_number() const { return kind() == Kind::Int || kind() == Kind::Float; }
  bool is_text() const { return kind() == Kind::Text; }
  bool is_list() const { return kind() == Kind::List; }
  bool is_tuple() const { return kind() == Kind::List && std::get<List>(v_).is_tuple; }
  bool is_record() const { return kind() == Kind::Record; }
  bool is_table() const { return kind() == Kind::TableV; }
  bool is_array() const {
    Kind k = kind();
    return k == Kind::F64Array || k == Kind::I64Array || k == Kind::TextArray || k == Kind::BoolArray;
  }
  // list, array or table-free sequence
  bool is_sequence() const { return is_list() || is_array(); }

  // ---- strict accessors (throw ValueError when the kind differs) ---------
  bool as_bool() const { return acc<bool>("bool"); }
  std::int64_t as_int() const { return acc<std::int64_t>("int"); }
  double as_float() const { return acc<double>("float"); }
  const std::string& as_text() const { return acc<std::string>("text"); }
  const List& as_list() const { return acc<List>("list"); }
  List& as_list() { return acc<List>("list"); }
  const Record& as_record() const { return acc<Record>("record"); }
  Record& as_record() { return acc<Record>("record"); }
  const F64Array& as_f64s() const { return acc<F64Array>("list of float"); }
  F64Array& as_f64s() { return acc<F64Array>("list of float"); }
  const I64Array& as_i64s() const { return acc<I64Array>("list of int"); }
  I64Array& as_i64s() { return acc<I64Array>("list of int"); }
  const BoolArray& as_bools() const { return acc<BoolArray>("list of bool"); }
  BoolArray& as_bools() { return acc<BoolArray>("list of bool"); }
  const TextArray& as_texts() const { return acc<TextArray>("list of text"); }
  TextArray& as_texts() { return acc<TextArray>("list of text"); }
  const Table& as_table() const { return acc<Table>("table"); }
  Table& as_table() { return acc<Table>("table"); }
  const std::vector<Value>& items() const { return as_list().items; }

  // ---- conversions (throw ValueError with a plain-words message) ---------
  inline double to_f64() const;
  inline std::int64_t to_i64() const;
  inline bool to_bool() const;
  inline std::string to_text() const;  // never throws: text as is, everything else as to_display()
  inline std::vector<double> to_vec_f64() const;
  inline std::vector<std::int64_t> to_vec_i64() const;
  inline std::vector<std::uint8_t> to_vec_bool() const;
  inline std::vector<std::string> to_vec_text() const;
  inline Table to_table() const;    // table, record of equal-length columns, or list of records (rows)
  inline Matrix to_matrix() const;  // list of equal-length numeric rows, or one numeric array (a single column)

  // ---- containers --------------------------------------------------------
  inline std::size_t len() const;          // text: characters; list/array: items; record: fields; table: rows
  inline Value at(std::int64_t i) const;   // 0-based; throws when out of range
  Value get(std::int64_t i) const {        // out of range gives none (never throws for range reasons)
    if (i < 0 || static_cast<std::size_t>(i) >= len_or_zero()) return Value();
    return at(i);
  }
  inline bool has_field(std::string_view name) const;
  inline const Value* find_field(std::string_view name) const;  // record field or null (not for tables)
  inline Value field(std::string_view name) const;              // record field, or a table column as an array
  inline void set_field(std::string name, Value v);             // record only: replaces or appends
  inline void push_back(Value v);                               // list only
  inline std::vector<std::string> keys() const;                 // record fields / table column names
  // Calls f(Value) for each element (typed arrays are materialised one scalar at a time).
  template <class F> void each(F&& f) const;
  inline std::vector<Value> to_list() const;  // elements as a plain vector of Values

  // ---- text --------------------------------------------------------------
  // Human text used by `say`/`show`: lists "[1, 2, 3]", records "{a: 1}", top-level text unquoted, floats shortest
  // round-trip ("2" for 2.0, "nan", "inf"). Long containers are cut after `max_items` elements.
  std::string to_display(int max_items = 100) const { return detail::display_string(*this, max_items); }
  // JSON-ish dump that keeps the exact kind (floats keep ".0", arrays tagged f64[...], tuples in parentheses).
  std::string to_debug(int max_items = 100) const { return detail::debug_string(*this, max_items); }

 private:
  template <class T> const T& acc(const char* want) const {
    if (const T* p = std::get_if<T>(&v_)) return *p;
    throw ValueError(std::string("expected ") + want + ", found " + kind_name());
  }
  template <class T> T& acc(const char* want) {
    if (T* p = std::get_if<T>(&v_)) return *p;
    throw ValueError(std::string("expected ") + want + ", found " + kind_name());
  }
  inline std::size_t len_or_zero() const;
};

// ---------------------------------------------------------------------------
// implementation details
// ---------------------------------------------------------------------------
namespace detail {

inline std::string fmt_f64(double x, bool force_point = false) {
  if (x != x) return "nan";
  if (std::isinf(x)) return x < 0 ? "-inf" : "inf";
  char buf[64];
  auto r = std::to_chars(buf, buf + sizeof buf, x);
  std::string s(buf, r.ptr);
  if (force_point && s.find_first_of(".eE") == std::string::npos) s += ".0";
  return s;
}

inline std::string quote(std::string_view s) {
  std::string o = "\"";
  for (char c : s) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default: o += c;
    }
  }
  o += '"';
  return o;
}

inline std::string short_text(std::string_view s, std::size_t n = 40) {
  if (s.size() <= n) return std::string(s);
  return std::string(s.substr(0, n)) + "...";
}

// "2024-03-15 09:30:00.123" for ns since the epoch (proleptic Gregorian, UTC)
inline std::string fmt_time_ns(std::int64_t ns) {
  std::int64_t secs = ns / ns_per_sec, frac = ns % ns_per_sec;
  if (frac < 0) { frac += ns_per_sec; --secs; }
  std::int64_t days = secs / 86400, rem = secs % 86400;
  if (rem < 0) { rem += 86400; --days; }
  std::int64_t z = days + 719468;  // civil_from_days (H. Hinnant)
  std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  std::int64_t doe = z - era * 146097;
  std::int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  std::int64_t y = yoe + era * 400;
  std::int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  std::int64_t mp = (5 * doy + 2) / 153;
  std::int64_t d = doy - (153 * mp + 2) / 5 + 1;
  std::int64_t m = mp < 10 ? mp + 3 : mp - 9;
  if (m <= 2) ++y;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%04lld-%02lld-%02lld %02lld:%02lld:%02lld", (long long)y, (long long)m, (long long)d,
                (long long)(rem / 3600), (long long)(rem % 3600 / 60), (long long)(rem % 60));
  std::string s = buf;
  if (frac) {
    char f[16];
    std::snprintf(f, sizeof f, ".%09lld", (long long)frac);
    std::string fs = f;
    while (fs.back() == '0') fs.pop_back();
    s += fs;
  }
  return s;
}

inline std::string cell_text(const Column& c, std::int64_t i) {
  switch (c.dtype) {
    case Dtype::Text: return std::string(c.get_text(i));
    case Dtype::Bool: return c.get_bool(i) ? "true" : "false";
    case Dtype::Time: return fmt_time_ns(c.get_i64(i));
    case Dtype::F64: case Dtype::F32: return fmt_f64(c.get_f64(i));
    default: return std::to_string(c.get_i64(i));
  }
}

inline std::string table_grid(const Table& t, int max_rows) {
  std::vector<std::vector<std::string>> cells;
  std::vector<std::size_t> w;
  std::int64_t shown = std::min<std::int64_t>(t.rows, max_rows);
  std::vector<std::string> head;
  for (const auto& c : t.cols) { head.push_back(c.name); w.push_back(c.name.size()); }
  for (std::int64_t r = 0; r < shown; ++r) {
    std::vector<std::string> row;
    for (std::size_t k = 0; k < t.cols.size(); ++k) {
      row.push_back(cell_text(t.cols[k], r));
      w[k] = std::max(w[k], row.back().size());
    }
    cells.push_back(std::move(row));
  }
  auto line = [&](const std::vector<std::string>& r) {
    std::string o;
    for (std::size_t k = 0; k < r.size(); ++k) {
      if (k) o += "  ";
      o += r[k];
      if (k + 1 < r.size()) o.append(w[k] - r[k].size(), ' ');
    }
    return o;
  };
  std::string o = line(head);
  for (auto& r : cells) o += "\n" + line(r);
  if (t.rows > shown) o += "\n... " + std::to_string(t.rows - shown) + " more rows";
  return o;
}

template <class Elem, class Put>
inline void put_seq(std::string& o, const std::vector<Elem>& a, int max_items, char open, char close, Put put) {
  o += open;
  std::size_t n = a.size(), lim = max_items < 0 ? n : std::min<std::size_t>(n, static_cast<std::size_t>(max_items));
  for (std::size_t i = 0; i < lim; ++i) {
    if (i) o += ", ";
    put(o, a[i]);
  }
  if (lim < n) o += (lim ? ", ... " : "... ") + std::to_string(n - lim) + " more";
  o += close;
}

inline void display_to(std::string& o, const Value& v, bool nested, int max_items);
inline void debug_to(std::string& o, const Value& v, int max_items);

inline void display_to(std::string& o, const Value& v, bool nested, int max_items) {
  switch (v.kind()) {
    case Kind::Null: o += "none"; break;
    case Kind::Bool: o += v.as_bool() ? "true" : "false"; break;
    case Kind::Int: o += std::to_string(v.as_int()); break;
    case Kind::Float: o += fmt_f64(v.as_float()); break;
    case Kind::Text: o += nested ? quote(v.as_text()) : v.as_text(); break;
    case Kind::List: {
      const auto& l = v.as_list();
      put_seq(o, l.items, max_items, l.is_tuple ? '(' : '[', l.is_tuple ? ')' : ']',
              [&](std::string& s, const Value& e) { display_to(s, e, true, max_items); });
      if (l.is_tuple && l.items.size() == 1) o.insert(o.size() - 1, ",");
      break;
    }
    case Kind::Record: {
      const auto& r = v.as_record();
      o += '{';
      for (std::size_t i = 0; i < r.keys.size(); ++i) {
        if (i) o += ", ";
        o += r.keys[i];
        o += ": ";
        display_to(o, r.vals[i], true, max_items);
      }
      o += '}';
      break;
    }
    case Kind::F64Array: put_seq(o, v.as_f64s(), max_items, '[', ']', [](std::string& s, double x) { s += fmt_f64(x); }); break;
    case Kind::I64Array: put_seq(o, v.as_i64s(), max_items, '[', ']', [](std::string& s, std::int64_t x) { s += std::to_string(x); }); break;
    case Kind::BoolArray: put_seq(o, v.as_bools(), max_items, '[', ']', [](std::string& s, std::uint8_t x) { s += x ? "true" : "false"; }); break;
    case Kind::TextArray: put_seq(o, v.as_texts(), max_items, '[', ']', [](std::string& s, const std::string& x) { s += quote(x); }); break;
    case Kind::TableV: o += table_grid(v.as_table(), max_items < 0 ? 1 << 30 : std::min(max_items, 20)); break;
  }
}

inline void debug_to(std::string& o, const Value& v, int max_items) {
  switch (v.kind()) {
    case Kind::Null: o += "null"; break;
    case Kind::Bool: o += v.as_bool() ? "true" : "false"; break;
    case Kind::Int: o += std::to_string(v.as_int()); break;
    case Kind::Float: o += fmt_f64(v.as_float(), true); break;
    case Kind::Text: o += quote(v.as_text()); break;
    case Kind::List: {
      const auto& l = v.as_list();
      put_seq(o, l.items, max_items, l.is_tuple ? '(' : '[', l.is_tuple ? ')' : ']',
              [&](std::string& s, const Value& e) { debug_to(s, e, max_items); });
      if (l.is_tuple && l.items.size() == 1) o.insert(o.size() - 1, ",");
      break;
    }
    case Kind::Record: {
      const auto& r = v.as_record();
      o += '{';
      for (std::size_t i = 0; i < r.keys.size(); ++i) {
        if (i) o += ", ";
        o += quote(r.keys[i]);
        o += ": ";
        debug_to(o, r.vals[i], max_items);
      }
      o += '}';
      break;
    }
    case Kind::F64Array: o += "f64"; put_seq(o, v.as_f64s(), max_items, '[', ']', [](std::string& s, double x) { s += fmt_f64(x, true); }); break;
    case Kind::I64Array: o += "i64"; put_seq(o, v.as_i64s(), max_items, '[', ']', [](std::string& s, std::int64_t x) { s += std::to_string(x); }); break;
    case Kind::BoolArray: o += "bool"; put_seq(o, v.as_bools(), max_items, '[', ']', [](std::string& s, std::uint8_t x) { s += x ? "true" : "false"; }); break;
    case Kind::TextArray: o += "text"; put_seq(o, v.as_texts(), max_items, '[', ']', [](std::string& s, const std::string& x) { s += quote(x); }); break;
    case Kind::TableV: {
      const Table& t = v.as_table();
      o += "table " + quote(t.name) + " rows=" + std::to_string(t.rows) + " {";
      for (std::size_t k = 0; k < t.cols.size(); ++k) {
        if (k) o += ", ";
        o += quote(t.cols[k].name) + ": " + dtype_name(t.cols[k].dtype) + "[";
        std::int64_t lim = max_items < 0 ? t.rows : std::min<std::int64_t>(t.rows, max_items);
        for (std::int64_t i = 0; i < lim; ++i) {
          if (i) o += ", ";
          const Column& c = t.cols[k];
          if (c.dtype == Dtype::Text) o += quote(c.get_text(i));
          else if (c.dtype == Dtype::F64 || c.dtype == Dtype::F32) o += fmt_f64(c.get_f64(i), true);
          else if (c.dtype == Dtype::Bool) o += c.get_bool(i) ? "true" : "false";
          else o += std::to_string(c.get_i64(i));
        }
        if (lim < t.rows) o += ", ... " + std::to_string(t.rows - lim) + " more";
        o += "]";
      }
      o += "}";
      break;
    }
  }
}

inline std::string display_string(const Value& v, int max_items) {
  std::string o;
  display_to(o, v, false, max_items);
  return o;
}
inline std::string debug_string(const Value& v, int max_items) {
  std::string o;
  debug_to(o, v, max_items);
  return o;
}

// "text 'abc'", "float 2.5", "list of 3 items", ...
inline std::string describe(const Value& v) {
  switch (v.kind()) {
    case Kind::Null: return "none";
    case Kind::Bool: return std::string("bool ") + (v.as_bool() ? "true" : "false");
    case Kind::Int: return "int " + std::to_string(v.as_int());
    case Kind::Float: return "float " + fmt_f64(v.as_float());
    case Kind::Text: return "text '" + short_text(v.as_text()) + "'";
    case Kind::List: return std::string(v.is_tuple() ? "tuple" : "list") + " of " + std::to_string(v.as_list().items.size()) + " items";
    case Kind::Record: {
      std::string o = "record";
      const auto& k = v.as_record().keys;
      if (!k.empty()) {
        o += " with fields ";
        for (std::size_t i = 0; i < k.size() && i < 6; ++i) o += (i ? ", " : "") + k[i];
        if (k.size() > 6) o += ", ...";
      }
      return o;
    }
    case Kind::TableV: return "table (" + std::to_string(v.as_table().rows) + " rows x " + std::to_string(v.as_table().cols.size()) + " columns)";
    default: return std::string(v.kind_name()) + " (" + std::to_string(v.len()) + " items)";
  }
}

[[noreturn]] inline void conv_fail(const Value& v, const char* to, const char* hint) {
  std::string m = "cannot convert " + describe(v) + " to " + to;
  if (hint) m += std::string(" (") + hint + ")";
  throw ValueError(m);
}

inline bool parse_f64(std::string_view s, double& out) {
  std::size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  if (b == e) return false;
  std::string t(s.substr(b, e - b));
  // reject things strtod accepts but a plain-English number is not (hex floats, "1,5")
  for (char c : t)
    if (!(std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == '-' || c == '+' || c == 'e' || c == 'E' ||
          std::isalpha(static_cast<unsigned char>(c)) || c == '_'))
      return false;
  std::string low;
  for (char c : t) low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  std::string_view body = low;
  bool neg = false;
  if (!body.empty() && (body[0] == '-' || body[0] == '+')) { neg = body[0] == '-'; body.remove_prefix(1); }
  if (body == "nan") { out = NaN; return true; }
  if (body == "inf" || body == "infinity") { out = neg ? -Inf : Inf; return true; }
  if (low.find_first_of("xpni") != std::string::npos) return false;
  std::string clean;
  for (char c : t) if (c != '_') clean += c;
  char* end = nullptr;
  double d = std::strtod(clean.c_str(), &end);
  if (end != clean.c_str() + clean.size()) return false;
  out = d;
  return true;
}

inline bool parse_i64(std::string_view s, std::int64_t& out) {
  std::size_t b = 0, e = s.size();
  while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
  while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
  if (b < e && s[b] == '+') ++b;
  if (b == e) return false;
  auto r = std::from_chars(s.data() + b, s.data() + e, out);
  return r.ec == std::errc() && r.ptr == s.data() + e;
}

inline bool f64_fits_i64(double d) { return d >= -9223372036854775808.0 && d < 9223372036854775808.0; }

inline Column column_of_values(const std::string& name, const std::vector<Value>& items);

}  // namespace detail

// ---- Value members ---------------------------------------------------------

inline Value Value::record(std::vector<std::pair<std::string, Value>> fields) {
  Value v = record();
  for (auto& f : fields) v.set_field(std::move(f.first), std::move(f.second));
  return v;
}

inline Value Value::from_matrix(const Matrix& m) {
  std::vector<Value> rows;
  rows.reserve(static_cast<std::size_t>(m.rows));
  for (i64 r = 0; r < m.rows; ++r)
    rows.emplace_back(F64Array(m.a.begin() + r * m.cols, m.a.begin() + (r + 1) * m.cols));
  return list(std::move(rows));
}

inline double Value::to_f64() const {
  switch (kind()) {
    case Kind::Bool: return as_bool() ? 1.0 : 0.0;
    case Kind::Int: return static_cast<double>(as_int());
    case Kind::Float: return as_float();
    case Kind::Text: {
      double d;
      if (detail::parse_f64(as_text(), d)) return d;
      detail::conv_fail(*this, "float");
    }
    default: detail::conv_fail(*this, "float");
  }
}

inline std::int64_t Value::to_i64() const {
  switch (kind()) {
    case Kind::Bool: return as_bool() ? 1 : 0;
    case Kind::Int: return as_int();
    case Kind::Float: {
      double d = as_float();
      if (d != d) detail::conv_fail(*this, "int", "nan is not a whole number");
      if (d != std::floor(d)) detail::conv_fail(*this, "int", "it has a fractional part; use round(x) or floor(x)");
      if (!detail::f64_fits_i64(d)) detail::conv_fail(*this, "int", "out of range");
      return static_cast<std::int64_t>(d);
    }
    case Kind::Text: {
      std::int64_t i;
      if (detail::parse_i64(as_text(), i)) return i;
      double d;
      if (detail::parse_f64(as_text(), d) && d == std::floor(d) && detail::f64_fits_i64(d)) return static_cast<std::int64_t>(d);
      detail::conv_fail(*this, "int");
    }
    default: detail::conv_fail(*this, "int");
  }
}

inline bool Value::to_bool() const {
  switch (kind()) {
    case Kind::Bool: return as_bool();
    case Kind::Int: return as_int() != 0;
    case Kind::Float: {
      double d = as_float();
      if (d != d) detail::conv_fail(*this, "bool", "nan is neither true nor false");
      return d != 0.0;
    }
    case Kind::Text: {
      std::string t;
      for (char c : as_text()) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      if (t == "true" || t == "yes" || t == "on" || t == "1") return true;
      if (t == "false" || t == "no" || t == "off" || t == "0") return false;
      detail::conv_fail(*this, "bool", "use true or false");
    }
    default: detail::conv_fail(*this, "bool");
  }
}

inline std::string Value::to_text() const {
  if (is_text()) return as_text();
  return to_display(-1);
}

inline std::size_t Value::len_or_zero() const {
  switch (kind()) {
    case Kind::Text: case Kind::List: case Kind::Record: case Kind::F64Array: case Kind::I64Array:
    case Kind::TextArray: case Kind::TableV: case Kind::BoolArray: return len();
    default: return 0;
  }
}

inline std::size_t Value::len() const {
  switch (kind()) {
    case Kind::Text: {
      std::size_t n = 0;
      for (unsigned char c : as_text()) n += (c & 0xC0) != 0x80;
      return n;
    }
    case Kind::List: return as_list().items.size();
    case Kind::Record: return as_record().keys.size();
    case Kind::F64Array: return as_f64s().size();
    case Kind::I64Array: return as_i64s().size();
    case Kind::TextArray: return as_texts().size();
    case Kind::BoolArray: return as_bools().size();
    case Kind::TableV: return static_cast<std::size_t>(as_table().rows);
    default: throw ValueError(std::string("a ") + kind_name() + " has no length");
  }
}

inline Value Value::at(std::int64_t i) const {
  auto range_fail = [&](std::size_t n) {
    return ValueError("index " + std::to_string(i) + " is out of range for " + kind_name() + " of " + std::to_string(n) + " items");
  };
  auto chk = [&](std::size_t n) { if (i < 0 || static_cast<std::size_t>(i) >= n) throw range_fail(n); };
  switch (kind()) {
    case Kind::List: chk(as_list().items.size()); return as_list().items[static_cast<std::size_t>(i)];
    case Kind::F64Array: chk(as_f64s().size()); return Value(as_f64s()[static_cast<std::size_t>(i)]);
    case Kind::I64Array: chk(as_i64s().size()); return Value(as_i64s()[static_cast<std::size_t>(i)]);
    case Kind::BoolArray: chk(as_bools().size()); return Value(as_bools()[static_cast<std::size_t>(i)] != 0);
    case Kind::TextArray: chk(as_texts().size()); return Value(as_texts()[static_cast<std::size_t>(i)]);
    case Kind::Record: chk(as_record().vals.size()); return as_record().vals[static_cast<std::size_t>(i)];
    case Kind::Text: {  // i-th character (code point)
      const std::string& s = as_text();
      std::size_t pos = 0;
      std::int64_t n = 0;
      while (pos < s.size()) {
        std::size_t e = pos + 1;
        while (e < s.size() && (static_cast<unsigned char>(s[e]) & 0xC0) == 0x80) ++e;
        if (n == i) return Value(std::string_view(s).substr(pos, e - pos));
        pos = e;
        ++n;
      }
      throw range_fail(static_cast<std::size_t>(n));
    }
    case Kind::TableV: {  // one row as a record
      const Table& t = as_table();
      chk(static_cast<std::size_t>(t.rows));
      Value r = record();
      for (const Column& c : t.cols) {
        switch (c.dtype) {
          case Dtype::F64: case Dtype::F32: r.set_field(c.name, Value(c.get_f64(i))); break;
          case Dtype::Bool: r.set_field(c.name, Value(c.get_bool(i))); break;
          case Dtype::Text: r.set_field(c.name, Value(c.get_text(i))); break;
          default: r.set_field(c.name, Value(c.get_i64(i)));
        }
      }
      return r;
    }
    default: throw ValueError(std::string("a ") + kind_name() + " cannot be indexed");
  }
}

inline const Value* Value::find_field(std::string_view name) const {
  if (const Record* r = std::get_if<Record>(&v_)) {
    for (std::size_t i = 0; i < r->keys.size(); ++i)
      if (r->keys[i] == name) return &r->vals[i];
  }
  return nullptr;
}

inline bool Value::has_field(std::string_view name) const {
  if (is_table()) return as_table().has(name);
  return find_field(name) != nullptr;
}

inline Value column_to_value(const Column& c) {
  switch (c.dtype) {
    case Dtype::F64: case Dtype::F32: {
      Value::F64Array a(static_cast<std::size_t>(c.rows));
      for (i64 i = 0; i < c.rows; ++i) a[static_cast<std::size_t>(i)] = c.get_f64(i);
      return Value(std::move(a));
    }
    case Dtype::Bool: {
      Value::BoolArray a(static_cast<std::size_t>(c.rows));
      for (i64 i = 0; i < c.rows; ++i) a[static_cast<std::size_t>(i)] = c.get_bool(i) ? 1 : 0;
      return Value(std::move(a));
    }
    case Dtype::Text: {
      Value::TextArray a;
      a.reserve(static_cast<std::size_t>(c.rows));
      for (i64 i = 0; i < c.rows; ++i) a.emplace_back(c.get_text(i));
      return Value(std::move(a));
    }
    default: {
      Value::I64Array a(static_cast<std::size_t>(c.rows));
      for (i64 i = 0; i < c.rows; ++i) a[static_cast<std::size_t>(i)] = c.get_i64(i);
      return Value(std::move(a));
    }
  }
}

inline Value Value::field(std::string_view name) const {
  if (is_table()) {
    const Table& t = as_table();
    int i = t.find(name);
    if (i < 0) {
      std::string m = "table has no column '" + std::string(name) + "' (columns:";
      for (const Column& c : t.cols) m += " " + c.name;
      throw ValueError(m + ")");
    }
    return column_to_value(t.cols[static_cast<std::size_t>(i)]);
  }
  if (!is_record()) throw ValueError("cannot read field '" + std::string(name) + "' of " + detail::describe(*this));
  if (const Value* p = find_field(name)) return *p;
  std::string m = "record has no field '" + std::string(name) + "'";
  const auto& k = as_record().keys;
  if (!k.empty()) {
    m += " (fields:";
    for (const auto& s : k) m += " " + s;
    m += ")";
  }
  throw ValueError(m);
}

inline void Value::set_field(std::string name, Value v) {
  Record& r = as_record();
  for (std::size_t i = 0; i < r.keys.size(); ++i)
    if (r.keys[i] == name) { r.vals[i] = std::move(v); return; }
  r.keys.push_back(std::move(name));
  r.vals.push_back(std::move(v));
}

inline void Value::push_back(Value v) { as_list().items.push_back(std::move(v)); }

inline std::vector<std::string> Value::keys() const {
  if (is_record()) return as_record().keys;
  if (is_table()) {
    std::vector<std::string> k;
    for (const Column& c : as_table().cols) k.push_back(c.name);
    return k;
  }
  throw ValueError(std::string("a ") + kind_name() + " has no fields");
}

template <class F> void Value::each(F&& f) const {
  switch (kind()) {
    case Kind::List: for (const Value& e : as_list().items) f(e); break;
    case Kind::F64Array: for (double x : as_f64s()) f(Value(x)); break;
    case Kind::I64Array: for (std::int64_t x : as_i64s()) f(Value(x)); break;
    case Kind::BoolArray: for (std::uint8_t x : as_bools()) f(Value(x != 0)); break;
    case Kind::TextArray: for (const std::string& s : as_texts()) f(Value(s)); break;
    case Kind::Record: for (const Value& e : as_record().vals) f(e); break;
    case Kind::TableV: for (std::int64_t i = 0; i < as_table().rows; ++i) f(at(i)); break;
    case Kind::Text: for (std::size_t i = 0, n = len(); i < n; ++i) f(at(static_cast<std::int64_t>(i))); break;
    default: throw ValueError(std::string("cannot iterate over ") + detail::describe(*this));
  }
}

inline std::vector<Value> Value::to_list() const {
  std::vector<Value> out;
  if (is_list()) return as_list().items;
  out.reserve(len());
  each([&](const Value& e) { out.push_back(e); });
  return out;
}

inline std::vector<double> Value::to_vec_f64() const {
  switch (kind()) {
    case Kind::F64Array: return as_f64s();
    case Kind::I64Array: return std::vector<double>(as_i64s().begin(), as_i64s().end());
    case Kind::BoolArray: return std::vector<double>(as_bools().begin(), as_bools().end());
    case Kind::List: {
      std::vector<double> out;
      out.reserve(as_list().items.size());
      std::size_t i = 0;
      for (const Value& e : as_list().items) {
        if (e.is_sequence() || e.is_record() || e.is_table())
          throw ValueError("cannot convert " + detail::describe(*this) + " to list of float: element " + std::to_string(i) + " is " + detail::describe(e));
        try { out.push_back(e.to_f64()); }
        catch (const ValueError& ex) { throw ValueError("cannot convert list to list of float: element " + std::to_string(i) + ": " + ex.what()); }
        ++i;
      }
      return out;
    }
    case Kind::TextArray: {
      std::vector<double> out;
      std::size_t i = 0;
      for (const std::string& s : as_texts()) {
        double d;
        if (!detail::parse_f64(s, d)) throw ValueError("cannot convert list of text to list of float: element " + std::to_string(i) + ": cannot convert text '" + detail::short_text(s) + "' to float");
        out.push_back(d);
        ++i;
      }
      return out;
    }
    default: detail::conv_fail(*this, "list of float");
  }
}

inline std::vector<std::int64_t> Value::to_vec_i64() const {
  switch (kind()) {
    case Kind::I64Array: return as_i64s();
    case Kind::BoolArray: return std::vector<std::int64_t>(as_bools().begin(), as_bools().end());
    case Kind::F64Array: {
      std::vector<std::int64_t> out;
      out.reserve(as_f64s().size());
      std::size_t i = 0;
      for (double d : as_f64s()) {
        if (d != std::floor(d) || !detail::f64_fits_i64(d))
          throw ValueError("cannot convert list of float to list of int: element " + std::to_string(i) + " is " + detail::fmt_f64(d) + " (not a whole number; use round(x))");
        out.push_back(static_cast<std::int64_t>(d));
        ++i;
      }
      return out;
    }
    case Kind::List: {
      std::vector<std::int64_t> out;
      out.reserve(as_list().items.size());
      std::size_t i = 0;
      for (const Value& e : as_list().items) {
        if (e.is_sequence() || e.is_record() || e.is_table())
          throw ValueError("cannot convert " + detail::describe(*this) + " to list of int: element " + std::to_string(i) + " is " + detail::describe(e));
        try { out.push_back(e.to_i64()); }
        catch (const ValueError& ex) { throw ValueError("cannot convert list to list of int: element " + std::to_string(i) + ": " + ex.what()); }
        ++i;
      }
      return out;
    }
    case Kind::TextArray: {
      std::vector<std::int64_t> out;
      for (const std::string& s : as_texts()) out.push_back(Value(s).to_i64());
      return out;
    }
    default: detail::conv_fail(*this, "list of int");
  }
}

inline std::vector<std::uint8_t> Value::to_vec_bool() const {
  switch (kind()) {
    case Kind::BoolArray: return as_bools();
    case Kind::I64Array: {
      std::vector<std::uint8_t> out;
      for (auto x : as_i64s()) out.push_back(x != 0);
      return out;
    }
    case Kind::F64Array: {
      std::vector<std::uint8_t> out;
      for (double x : as_f64s()) out.push_back(Value(x).to_bool());
      return out;
    }
    case Kind::List: case Kind::TextArray: {
      std::vector<std::uint8_t> out;
      std::size_t i = 0;
      for (const Value& e : to_list()) {
        try { out.push_back(e.to_bool()); }
        catch (const ValueError& ex) { throw ValueError("cannot convert list to list of bool: element " + std::to_string(i) + ": " + ex.what()); }
        ++i;
      }
      return out;
    }
    default: detail::conv_fail(*this, "list of bool");
  }
}

inline std::vector<std::string> Value::to_vec_text() const {
  switch (kind()) {
    case Kind::TextArray: return as_texts();
    case Kind::List: case Kind::F64Array: case Kind::I64Array: case Kind::BoolArray: {
      std::vector<std::string> out;
      out.reserve(len());
      std::size_t i = 0;
      for (const Value& e : to_list()) {
        if (e.is_sequence() || e.is_record() || e.is_table())
          throw ValueError("cannot convert " + detail::describe(*this) + " to list of text: element " + std::to_string(i) + " is " + detail::describe(e));
        out.push_back(e.to_text());
        ++i;
      }
      return out;
    }
    default: detail::conv_fail(*this, "list of text");
  }
}

inline Column detail::column_of_values(const std::string& name, const std::vector<Value>& items) {
  bool all_bool = true, all_int = true, all_num = true, all_text = true;
  std::size_t bad = 0;
  bool first_bad_set = false;
  for (std::size_t i = 0; i < items.size(); ++i) {
    const Value& e = items[i];
    Kind k = e.kind();
    bool is_null = k == Kind::Null;
    all_bool = all_bool && k == Kind::Bool;
    all_int = all_int && k == Kind::Int;
    all_num = all_num && (k == Kind::Int || k == Kind::Float || is_null);
    all_text = all_text && (k == Kind::Text || is_null);
    if (!first_bad_set && !(k == Kind::Bool || k == Kind::Int || k == Kind::Float || k == Kind::Text || is_null)) { bad = i; first_bad_set = true; }
  }
  if (items.empty()) return Column::from_f64(name, {});
  if (all_bool) { std::vector<std::uint8_t> v; for (auto& e : items) v.push_back(e.as_bool()); return Column::from_bool(name, std::move(v)); }
  if (all_int) { std::vector<i64> v; for (auto& e : items) v.push_back(e.as_int()); return Column::from_i64(name, std::move(v)); }
  if (all_num) { std::vector<f64> v; for (auto& e : items) v.push_back(e.is_null() ? NaN : e.to_f64()); return Column::from_f64(name, std::move(v)); }
  if (all_text) { std::vector<std::string> v; for (auto& e : items) v.push_back(e.is_null() ? std::string() : e.as_text()); return Column::from_text(name, std::move(v)); }
  std::size_t at = first_bad_set ? bad : 0;
  if (!first_bad_set) {  // mixed scalars: report the first element that differs from the first
    for (std::size_t i = 1; i < items.size(); ++i) if (items[i].kind() != items[0].kind()) { at = i; break; }
  }
  throw ValueError("column '" + name + "' mixes types: element " + std::to_string(at) + " is " + describe(items[at]) + " but element 0 is " + describe(items[0]));
}

inline Table Value::to_table() const {
  if (is_table()) return as_table();
  Table t;
  auto set_cols = [&](const std::vector<std::string>& names, const std::vector<const Value*>& cols) {
    std::size_t n = 0;
    for (std::size_t k = 0; k < cols.size(); ++k) {
      const Value& c = *cols[k];
      if (!c.is_sequence()) throw ValueError("cannot convert record to table: field '" + names[k] + "' is " + detail::describe(c) + ", expected a list or array");
      if (k == 0) n = c.len();
      else if (c.len() != n)
        throw ValueError("cannot convert record to table: column '" + names[k] + "' has " + std::to_string(c.len()) + " values but column '" + names[0] + "' has " + std::to_string(n));
    }
    for (std::size_t k = 0; k < cols.size(); ++k) {
      const Value& c = *cols[k];
      switch (c.kind()) {
        case Kind::F64Array: t.add(Column::from_f64(names[k], c.as_f64s())); break;
        case Kind::I64Array: t.add(Column::from_i64(names[k], c.as_i64s())); break;
        case Kind::BoolArray: t.add(Column::from_bool(names[k], c.as_bools())); break;
        case Kind::TextArray: t.add(Column::from_text(names[k], c.as_texts())); break;
        default: t.add(detail::column_of_values(names[k], c.as_list().items));
      }
    }
    if (cols.empty()) t.rows = 0;
  };
  if (is_record()) {
    const Record& r = as_record();
    std::vector<const Value*> cols;
    for (const Value& v : r.vals) cols.push_back(&v);
    set_cols(r.keys, cols);
    return t;
  }
  if (is_list()) {  // rows as records
    const auto& rows = as_list().items;
    if (rows.empty()) return t;
    if (!rows[0].is_record()) throw ValueError("cannot convert " + detail::describe(*this) + " to table: rows must be records, element 0 is " + detail::describe(rows[0]));
    const std::vector<std::string>& names = rows[0].as_record().keys;
    std::vector<Value> colvals(names.size());
    for (auto& c : colvals) c = Value::list();
    for (std::size_t i = 0; i < rows.size(); ++i) {
      if (!rows[i].is_record() || rows[i].as_record().keys.size() != names.size())
        throw ValueError("cannot convert list to table: row " + std::to_string(i) + " does not have the same fields as row 0");
      for (std::size_t k = 0; k < names.size(); ++k) {
        const Value* f = rows[i].find_field(names[k]);
        if (!f) throw ValueError("cannot convert list to table: row " + std::to_string(i) + " has no field '" + names[k] + "'");
        colvals[k].push_back(*f);
      }
    }
    std::vector<const Value*> cols;
    for (const Value& c : colvals) cols.push_back(&c);
    set_cols(names, cols);
    return t;
  }
  detail::conv_fail(*this, "table");
}

inline Matrix Value::to_matrix() const {
  if (is_array() || (is_list() && (as_list().items.empty() || !as_list().items[0].is_sequence()))) {
    std::vector<double> col = to_vec_f64();
    Matrix m(static_cast<i64>(col.size()), 1, 0.0);
    m.a = std::move(col);
    return m;
  }
  if (is_table()) {
    const Table& t = as_table();
    Matrix m(t.rows, static_cast<i64>(t.cols.size()), 0.0);
    for (std::size_t k = 0; k < t.cols.size(); ++k) {
      if (t.cols[k].is_text()) throw ValueError("cannot convert table to matrix: column '" + t.cols[k].name + "' is text");
      for (i64 r = 0; r < t.rows; ++r) m(r, static_cast<i64>(k)) = t.cols[k].get_f64(r);
    }
    return m;
  }
  if (!is_list()) detail::conv_fail(*this, "matrix");
  const auto& rows = as_list().items;
  std::vector<std::vector<double>> r;
  for (std::size_t i = 0; i < rows.size(); ++i) {
    if (!rows[i].is_sequence()) throw ValueError("cannot convert list to matrix: row " + std::to_string(i) + " is " + detail::describe(rows[i]));
    r.push_back(rows[i].to_vec_f64());
    if (r.back().size() != r.front().size())
      throw ValueError("cannot convert list to matrix: row " + std::to_string(i) + " has " + std::to_string(r.back().size()) + " values but row 0 has " + std::to_string(r.front().size()));
  }
  Matrix m(static_cast<i64>(r.size()), r.empty() ? 0 : static_cast<i64>(r[0].size()), 0.0);
  for (std::size_t i = 0; i < r.size(); ++i)
    for (std::size_t j = 0; j < r[i].size(); ++j) m(static_cast<i64>(i), static_cast<i64>(j)) = r[i][j];
  return m;
}

// ---------------------------------------------------------------------------
// dynamic arithmetic and comparison for `any`
// ---------------------------------------------------------------------------
namespace dyn {

enum class Op { Add, Sub, Mul, Div, IDiv, Mod, Pow };

inline const char* op_name(Op op) {
  switch (op) {
    case Op::Add: return "add"; case Op::Sub: return "subtract"; case Op::Mul: return "multiply";
    case Op::Div: return "divide"; case Op::IDiv: return "div"; case Op::Mod: return "mod"; case Op::Pow: return "raise to a power";
  }
  return "?";
}

inline bool is_scalar_num(const Value& v) { return v.is_bool() || v.is_int() || v.is_float(); }

// numeric array-like: typed arrays or a list whose elements are all numeric scalars
inline bool is_num_seq(const Value& v) {
  switch (v.kind()) {
    case Kind::F64Array: case Kind::I64Array: case Kind::BoolArray: return true;
    case Kind::List:
      for (const Value& e : v.as_list().items) if (!is_scalar_num(e)) return false;
      return true;
    default: return false;
  }
}
inline bool is_int_like(const Value& v) {
  switch (v.kind()) {
    case Kind::Bool: case Kind::Int: case Kind::I64Array: case Kind::BoolArray: return true;
    case Kind::List:
      for (const Value& e : v.as_list().items) if (!(e.is_int() || e.is_bool())) return false;
      return true;
    default: return false;
  }
}

inline std::int64_t floor_div(std::int64_t a, std::int64_t b) {
  if (b == 0) throw ValueError("division by zero");
  if (a == std::numeric_limits<std::int64_t>::min() && b == -1) throw ValueError("integer overflow in div");
  std::int64_t q = a / b;
  if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
  return q;
}
inline std::int64_t floor_mod(std::int64_t a, std::int64_t b) {
  if (b == 0) throw ValueError("division by zero");
  if (b == -1) return 0;
  std::int64_t m = a % b;
  if (m != 0 && ((m < 0) != (b < 0))) m += b;
  return m;
}

inline std::int64_t int_op(Op op, std::int64_t a, std::int64_t b) {
  std::int64_t r = 0;
  switch (op) {
    case Op::Add: if (__builtin_add_overflow(a, b, &r)) throw ValueError("integer overflow in add"); return r;
    case Op::Sub: if (__builtin_sub_overflow(a, b, &r)) throw ValueError("integer overflow in subtract"); return r;
    case Op::Mul: if (__builtin_mul_overflow(a, b, &r)) throw ValueError("integer overflow in multiply"); return r;
    case Op::IDiv: return floor_div(a, b);
    case Op::Mod: return floor_mod(a, b);
    default: throw ValueError("internal: bad integer op");
  }
}

inline double f64_op(Op op, double a, double b) {
  switch (op) {
    case Op::Add: return a + b;
    case Op::Sub: return a - b;
    case Op::Mul: return a * b;
    case Op::Div: return a / b;
    case Op::IDiv: return std::floor(a / b);
    case Op::Mod: { double m = std::fmod(a, b); if (m != 0 && ((m < 0) != (b < 0))) m += b; return m; }
    case Op::Pow: return std::pow(a, b);
  }
  return NaN;
}

inline Value arith(Op op, const Value& a, const Value& b) {
  // text and list concatenation
  if (op == Op::Add && (a.is_text() || b.is_text())) {
    if ((a.is_text() || is_scalar_num(a) || a.is_null()) && (b.is_text() || is_scalar_num(b) || b.is_null()))
      return Value(a.to_text() + b.to_text());
  }
  if (op == Op::Add && a.is_list() && b.is_list()) {
    std::vector<Value> out = a.as_list().items;
    out.insert(out.end(), b.as_list().items.begin(), b.as_list().items.end());
    return Value::list(std::move(out), a.is_tuple() && b.is_tuple());
  }
  const bool sa = is_scalar_num(a), sb = is_scalar_num(b);
  if (sa && sb) {
    if (op == Op::Div) return Value(a.to_f64() / b.to_f64());
    if (op == Op::Pow) {
      if (!a.is_float() && !b.is_float()) {
        std::int64_t base = a.to_i64(), e = b.to_i64();
        if (e >= 0) {  // exact integer power while it fits
          std::int64_t r = 1;
          bool ok = true;
          for (std::int64_t i = 0; i < e && ok; ++i) ok = !__builtin_mul_overflow(r, base, &r);
          if (ok) return Value(r);
        }
      }
      return Value(std::pow(a.to_f64(), b.to_f64()));
    }
    if (!a.is_float() && !b.is_float()) return Value(int_op(op, a.to_i64(), b.to_i64()));
    return Value(f64_op(op, a.to_f64(), b.to_f64()));
  }
  const bool qa = sa || is_num_seq(a), qb = sb || is_num_seq(b);
  if (qa && qb) {  // element-wise with scalar broadcast
    const std::size_t na = sa ? 1 : a.len(), nb = sb ? 1 : b.len();
    if (!sa && !sb && na != nb)
      throw ValueError(std::string("cannot ") + op_name(op) + " lists of different lengths (" + std::to_string(na) + " and " + std::to_string(nb) + ")");
    const std::size_t n = sa ? nb : na;
    const bool ints = op != Op::Div && op != Op::Pow && is_int_like(a) && is_int_like(b);
    if (ints) {
      auto x = sa ? std::vector<std::int64_t>{a.to_i64()} : a.to_vec_i64();
      auto y = sb ? std::vector<std::int64_t>{b.to_i64()} : b.to_vec_i64();
      std::vector<std::int64_t> out(n);
      for (std::size_t i = 0; i < n; ++i) out[i] = int_op(op, x[sa ? 0 : i], y[sb ? 0 : i]);
      return Value(std::move(out));
    }
    auto x = sa ? std::vector<double>{a.to_f64()} : a.to_vec_f64();
    auto y = sb ? std::vector<double>{b.to_f64()} : b.to_vec_f64();
    std::vector<double> out(n);
    for (std::size_t i = 0; i < n; ++i) out[i] = f64_op(op, x[sa ? 0 : i], y[sb ? 0 : i]);
    return Value(std::move(out));
  }
  throw ValueError(std::string("cannot ") + op_name(op) + " " + detail::describe(a) + " and " + detail::describe(b));
}

inline Value add(const Value& a, const Value& b) { return arith(Op::Add, a, b); }
inline Value sub(const Value& a, const Value& b) { return arith(Op::Sub, a, b); }
inline Value mul(const Value& a, const Value& b) { return arith(Op::Mul, a, b); }
inline Value div(const Value& a, const Value& b) { return arith(Op::Div, a, b); }   // always float
inline Value idiv(const Value& a, const Value& b) { return arith(Op::IDiv, a, b); }  // Scrub `div`, floors
inline Value mod(const Value& a, const Value& b) { return arith(Op::Mod, a, b); }
inline Value pow(const Value& a, const Value& b) { return arith(Op::Pow, a, b); }

inline Value neg(const Value& a) {
  switch (a.kind()) {
    case Kind::Bool: return Value(-static_cast<std::int64_t>(a.as_bool()));
    case Kind::Int:
      if (a.as_int() == std::numeric_limits<std::int64_t>::min()) throw ValueError("integer overflow in negate");
      return Value(-a.as_int());
    case Kind::Float: return Value(-a.as_float());
    case Kind::F64Array: { auto v = a.as_f64s(); for (auto& x : v) x = -x; return Value(std::move(v)); }
    case Kind::I64Array: case Kind::BoolArray: {
      auto v = a.to_vec_i64();
      for (auto& x : v) {
        if (x == std::numeric_limits<std::int64_t>::min()) throw ValueError("integer overflow in negate");
        x = -x;
      }
      return Value(std::move(v));
    }
    case Kind::List:
      if (is_num_seq(a)) return is_int_like(a) ? neg(Value(a.to_vec_i64())) : neg(Value(a.to_vec_f64()));
      [[fallthrough]];
    default: throw ValueError("cannot negate " + detail::describe(a));
  }
}

inline Value abs(const Value& a) {
  switch (a.kind()) {
    case Kind::Bool: return Value(static_cast<std::int64_t>(a.as_bool()));
    case Kind::Int:
      if (a.as_int() == std::numeric_limits<std::int64_t>::min()) throw ValueError("integer overflow in abs");
      return Value(a.as_int() < 0 ? -a.as_int() : a.as_int());
    case Kind::Float: return Value(std::fabs(a.as_float()));
    default:
      if (is_num_seq(a)) {
        if (is_int_like(a)) { auto v = a.to_vec_i64(); for (auto& x : v) x = x < 0 ? -x : x; return Value(std::move(v)); }
        auto v = a.to_vec_f64(); for (auto& x : v) x = std::fabs(x); return Value(std::move(v));
      }
      throw ValueError("cannot take the absolute value of " + detail::describe(a));
  }
}

// Equality: numbers compare by value across bool/int/float (nan never equals anything); sequences element-wise.
inline bool eq(const Value& a, const Value& b) {
  if (is_scalar_num(a) && is_scalar_num(b)) {
    if (!a.is_float() && !b.is_float()) return a.to_i64() == b.to_i64();
    return a.to_f64() == b.to_f64();
  }
  if (a.is_null() || b.is_null()) return a.is_null() && b.is_null();
  if (a.is_text() || b.is_text()) return a.is_text() && b.is_text() && a.as_text() == b.as_text();
  if (a.is_sequence() && b.is_sequence()) {
    if (a.len() != b.len()) return false;
    if (a.kind() == b.kind() && a.kind() == Kind::F64Array) {
      const auto &x = a.as_f64s(), &y = b.as_f64s();
      for (std::size_t i = 0; i < x.size(); ++i) if (!(x[i] == y[i])) return false;
      return true;
    }
    for (std::size_t i = 0, n = a.len(); i < n; ++i)
      if (!eq(a.at(static_cast<std::int64_t>(i)), b.at(static_cast<std::int64_t>(i)))) return false;
    return true;
  }
  if (a.is_record() && b.is_record()) {
    if (a.len() != b.len()) return false;
    for (std::size_t i = 0; i < a.as_record().keys.size(); ++i) {
      const Value* o = b.find_field(a.as_record().keys[i]);
      if (!o || !eq(a.as_record().vals[i], *o)) return false;
    }
    return true;
  }
  if (a.is_table() && b.is_table()) {
    const Table &x = a.as_table(), &y = b.as_table();
    if (x.rows != y.rows || x.cols.size() != y.cols.size()) return false;
    for (std::size_t k = 0; k < x.cols.size(); ++k) {
      if (x.cols[k].name != y.cols[k].name) return false;
      if (!eq(column_to_value(x.cols[k]), column_to_value(y.cols[k]))) return false;
    }
    return true;
  }
  return false;
}

// Ordering for numbers (nan compares false), text (byte order) and bool. Anything else is an error.
inline int cmp3(const Value& a, const Value& b, bool& unordered) {
  unordered = false;
  if (is_scalar_num(a) && is_scalar_num(b)) {
    if (!a.is_float() && !b.is_float()) {
      std::int64_t x = a.to_i64(), y = b.to_i64();
      return x < y ? -1 : (x > y ? 1 : 0);
    }
    double x = a.to_f64(), y = b.to_f64();
    if (x != x || y != y) { unordered = true; return 0; }
    return x < y ? -1 : (x > y ? 1 : 0);
  }
  if (a.is_text() && b.is_text()) {
    int c = a.as_text().compare(b.as_text());
    return c < 0 ? -1 : (c > 0 ? 1 : 0);
  }
  throw ValueError("cannot compare " + detail::describe(a) + " with " + detail::describe(b));
}
inline bool lt(const Value& a, const Value& b) { bool u; int c = cmp3(a, b, u); return !u && c < 0; }
inline bool le(const Value& a, const Value& b) { bool u; int c = cmp3(a, b, u); return !u && c <= 0; }
inline bool gt(const Value& a, const Value& b) { bool u; int c = cmp3(a, b, u); return !u && c > 0; }
inline bool ge(const Value& a, const Value& b) { bool u; int c = cmp3(a, b, u); return !u && c >= 0; }
inline bool ne(const Value& a, const Value& b) { return !eq(a, b); }

}  // namespace dyn

inline Value operator+(const Value& a, const Value& b) { return dyn::add(a, b); }
inline Value operator-(const Value& a, const Value& b) { return dyn::sub(a, b); }
inline Value operator*(const Value& a, const Value& b) { return dyn::mul(a, b); }
inline Value operator/(const Value& a, const Value& b) { return dyn::div(a, b); }
inline Value operator-(const Value& a) { return dyn::neg(a); }
inline bool operator==(const Value& a, const Value& b) { return dyn::eq(a, b); }
inline bool operator!=(const Value& a, const Value& b) { return dyn::ne(a, b); }
inline bool operator<(const Value& a, const Value& b) { return dyn::lt(a, b); }
inline bool operator<=(const Value& a, const Value& b) { return dyn::le(a, b); }
inline bool operator>(const Value& a, const Value& b) { return dyn::gt(a, b); }
inline bool operator>=(const Value& a, const Value& b) { return dyn::ge(a, b); }

// Exact structural equality: same kinds, same tuple flags, nan equals nan. Used to verify round trips.
inline bool identical(const Value& a, const Value& b) {
  if (a.kind() != b.kind()) return false;
  auto same_f = [](double x, double y) { return (x != x && y != y) || x == y; };
  switch (a.kind()) {
    case Kind::Null: return true;
    case Kind::Bool: return a.as_bool() == b.as_bool();
    case Kind::Int: return a.as_int() == b.as_int();
    case Kind::Float: return same_f(a.as_float(), b.as_float());
    case Kind::Text: return a.as_text() == b.as_text();
    case Kind::List: {
      const auto &x = a.as_list(), &y = b.as_list();
      if (x.is_tuple != y.is_tuple || x.items.size() != y.items.size()) return false;
      for (std::size_t i = 0; i < x.items.size(); ++i) if (!identical(x.items[i], y.items[i])) return false;
      return true;
    }
    case Kind::Record: {
      const auto &x = a.as_record(), &y = b.as_record();
      if (x.keys != y.keys) return false;
      for (std::size_t i = 0; i < x.vals.size(); ++i) if (!identical(x.vals[i], y.vals[i])) return false;
      return true;
    }
    case Kind::F64Array: {
      const auto &x = a.as_f64s(), &y = b.as_f64s();
      if (x.size() != y.size()) return false;
      for (std::size_t i = 0; i < x.size(); ++i) if (!same_f(x[i], y[i])) return false;
      return true;
    }
    case Kind::I64Array: return a.as_i64s() == b.as_i64s();
    case Kind::BoolArray: return a.as_bools() == b.as_bools();
    case Kind::TextArray: return a.as_texts() == b.as_texts();
    case Kind::TableV: {
      const Table &x = a.as_table(), &y = b.as_table();
      if (x.name != y.name || x.rows != y.rows || x.cols.size() != y.cols.size()) return false;
      for (std::size_t k = 0; k < x.cols.size(); ++k) {
        if (x.cols[k].name != y.cols[k].name) return false;
        Dtype dx = x.cols[k].dtype, dy = y.cols[k].dtype;
        if (dx == Dtype::I32) dx = Dtype::I64;
        if (dy == Dtype::I32) dy = Dtype::I64;
        if (dx == Dtype::F32) dx = Dtype::F64;
        if (dy == Dtype::F32) dy = Dtype::F64;
        if (dx != dy) return false;
        Value cx = column_to_value(x.cols[k]), cy = column_to_value(y.cols[k]);
        if (!identical(cx, cy)) return false;
      }
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------------------
// binary encoding
// ---------------------------------------------------------------------------
namespace detail {

inline void put_u8(std::string& o, std::uint8_t v) { o.push_back(static_cast<char>(v)); }
inline void put_u32(std::string& o, std::uint32_t v) { o.append(reinterpret_cast<const char*>(&v), 4); }
inline void put_i64(std::string& o, std::int64_t v) { o.append(reinterpret_cast<const char*>(&v), 8); }
inline void put_f64(std::string& o, double v) { o.append(reinterpret_cast<const char*>(&v), 8); }
inline std::uint32_t checked_u32(std::size_t n, const char* what) {
  if (n > 0xFFFFFFFFull) throw ValueError(std::string(what) + " is too large to encode (more than 4 GiB)");
  return static_cast<std::uint32_t>(n);
}
inline void put_str(std::string& o, std::string_view s) {
  put_u32(o, checked_u32(s.size(), "text"));
  o.append(s);
}

inline std::size_t text_block_size(const std::vector<std::string>& a) {
  std::size_t n = 8 + 4 * a.size();
  for (const auto& s : a) n += s.size();
  return n;
}
inline void put_text_block(std::string& o, std::size_t count, const std::string* items) {
  std::size_t total = 0;
  for (std::size_t i = 0; i < count; ++i) total += items[i].size();
  put_u32(o, checked_u32(count, "list"));
  put_u32(o, checked_u32(total, "text array"));
  for (std::size_t i = 0; i < count; ++i) put_u32(o, static_cast<std::uint32_t>(items[i].size()));
  for (std::size_t i = 0; i < count; ++i) o.append(items[i]);
}

inline std::size_t column_encoded_size(const Column& c) {
  std::size_t n = 4 + c.name.size() + 1;
  switch (c.dtype) {
    case Dtype::Bool: return n + static_cast<std::size_t>(c.rows);
    case Dtype::Text: {
      n += 4 + 4 * static_cast<std::size_t>(c.rows);
      if (c.rows > 0) n += static_cast<std::size_t>(c.offsets[c.rows] - c.offsets[0]);
      return n;
    }
    default: return n + 8 * static_cast<std::size_t>(c.rows);
  }
}

}  // namespace detail

inline std::size_t encoded_size(const Value& v) {
  switch (v.kind()) {
    case Kind::Null: return 1;
    case Kind::Bool: return 2;
    case Kind::Int: case Kind::Float: return 9;
    case Kind::Text: return 5 + v.as_text().size();
    case Kind::List: {
      std::size_t n = 6;
      for (const Value& e : v.as_list().items) n += encoded_size(e);
      return n;
    }
    case Kind::Record: {
      std::size_t n = 5;
      const auto& r = v.as_record();
      for (std::size_t i = 0; i < r.keys.size(); ++i) n += 4 + r.keys[i].size() + encoded_size(r.vals[i]);
      return n;
    }
    case Kind::F64Array: return 5 + 8 * v.as_f64s().size();
    case Kind::I64Array: return 5 + 8 * v.as_i64s().size();
    case Kind::BoolArray: return 5 + v.as_bools().size();
    case Kind::TextArray: return 1 + detail::text_block_size(v.as_texts());
    case Kind::TableV: {
      const Table& t = v.as_table();
      std::size_t n = 1 + 4 + t.name.size() + 8;
      for (const Column& c : t.cols) n += detail::column_encoded_size(c);
      return n;
    }
  }
  return 1;
}

inline void encode_to(std::string& o, const Value& v) {
  using namespace detail;
  put_u8(o, static_cast<std::uint8_t>(v.kind()));
  switch (v.kind()) {
    case Kind::Null: break;
    case Kind::Bool: put_u8(o, v.as_bool() ? 1 : 0); break;
    case Kind::Int: put_i64(o, v.as_int()); break;
    case Kind::Float: put_f64(o, v.as_float()); break;
    case Kind::Text: put_str(o, v.as_text()); break;
    case Kind::List: {
      const auto& l = v.as_list();
      put_u8(o, l.is_tuple ? 1 : 0);
      put_u32(o, checked_u32(l.items.size(), "list"));
      for (const Value& e : l.items) encode_to(o, e);
      break;
    }
    case Kind::Record: {
      const auto& r = v.as_record();
      put_u32(o, checked_u32(r.keys.size(), "record"));
      for (std::size_t i = 0; i < r.keys.size(); ++i) {
        put_str(o, r.keys[i]);
        encode_to(o, r.vals[i]);
      }
      break;
    }
    case Kind::F64Array: {
      const auto& a = v.as_f64s();
      put_u32(o, checked_u32(a.size(), "list"));
      o.append(reinterpret_cast<const char*>(a.data()), a.size() * 8);
      break;
    }
    case Kind::I64Array: {
      const auto& a = v.as_i64s();
      put_u32(o, checked_u32(a.size(), "list"));
      o.append(reinterpret_cast<const char*>(a.data()), a.size() * 8);
      break;
    }
    case Kind::BoolArray: {
      const auto& a = v.as_bools();
      put_u32(o, checked_u32(a.size(), "list"));
      o.append(reinterpret_cast<const char*>(a.data()), a.size());
      break;
    }
    case Kind::TextArray: {
      const auto& a = v.as_texts();
      put_text_block(o, a.size(), a.data());
      break;
    }
    case Kind::TableV: {
      const Table& t = v.as_table();
      put_str(o, t.name);
      put_u32(o, checked_u32(static_cast<std::size_t>(t.rows), "table"));
      put_u32(o, checked_u32(t.cols.size(), "table"));
      for (const Column& c : t.cols) {
        if (c.rows != t.rows) throw ValueError("table '" + t.name + "' column '" + c.name + "' has " + std::to_string(c.rows) + " rows, expected " + std::to_string(t.rows));
        put_str(o, c.name);
        const std::size_t n = static_cast<std::size_t>(c.rows);
        switch (c.dtype) {
          case Dtype::I64: case Dtype::Time:
            put_u8(o, static_cast<std::uint8_t>(c.dtype));
            if (n) o.append(static_cast<const char*>(c.data), n * 8);
            break;
          case Dtype::F64:
            put_u8(o, static_cast<std::uint8_t>(Dtype::F64));
            if (n) o.append(static_cast<const char*>(c.data), n * 8);
            break;
          case Dtype::I32:
            put_u8(o, static_cast<std::uint8_t>(Dtype::I64));
            for (std::size_t i = 0; i < n; ++i) put_i64(o, c.ptr<std::int32_t>()[i]);
            break;
          case Dtype::F32:
            put_u8(o, static_cast<std::uint8_t>(Dtype::F64));
            for (std::size_t i = 0; i < n; ++i) put_f64(o, static_cast<double>(c.ptr<float>()[i]));
            break;
          case Dtype::Bool:
            put_u8(o, static_cast<std::uint8_t>(Dtype::Bool));
            for (std::size_t i = 0; i < n; ++i) put_u8(o, c.ptr<std::uint8_t>()[i] ? 1 : 0);
            break;
          case Dtype::Text: {
            put_u8(o, static_cast<std::uint8_t>(Dtype::Text));
            std::size_t total = n ? static_cast<std::size_t>(c.offsets[n] - c.offsets[0]) : 0;
            put_u32(o, checked_u32(total, "text column"));
            for (std::size_t i = 0; i < n; ++i) put_u32(o, static_cast<std::uint32_t>(c.offsets[i + 1] - c.offsets[i]));
            if (n) o.append(c.bytes + c.offsets[0], total);
            break;
          }
        }
      }
      break;
    }
  }
}

inline std::string encode(const Value& v) {
  std::string s;
  s.reserve(encoded_size(v));
  encode_to(s, v);
  return s;
}

namespace detail {
class Reader {
 public:
  Reader(const char* p, std::size_t n) : base_(p), p_(p), end_(p + n) {}
  std::size_t pos() const { return static_cast<std::size_t>(p_ - base_); }
  std::size_t remaining() const { return static_cast<std::size_t>(end_ - p_); }
  void need(std::size_t n, const char* what) const {
    if (remaining() < n)
      throw ValueError(std::string("corrupt value data: truncated ") + what + " at byte " + std::to_string(pos()) + " (need " + std::to_string(n) + " more, have " + std::to_string(remaining()) + ")");
  }
  std::uint8_t u8(const char* what = "byte") { need(1, what); return static_cast<std::uint8_t>(*p_++); }
  std::uint32_t u32(const char* what = "length") { need(4, what); std::uint32_t v; std::memcpy(&v, p_, 4); p_ += 4; return v; }
  std::int64_t i64() { need(8, "int"); std::int64_t v; std::memcpy(&v, p_, 8); p_ += 8; return v; }
  double f64() { need(8, "float"); double v; std::memcpy(&v, p_, 8); p_ += 8; return v; }
  const char* take(std::size_t n, const char* what) { need(n, what); const char* r = p_; p_ += n; return r; }
  std::string str(const char* what = "text") { std::uint32_t n = u32(); return std::string(take(n, what), n); }
  // Count of fixed-size items, validated against the bytes that remain so a corrupt count cannot trigger a huge allocation.
  std::size_t count(std::size_t min_item_bytes, const char* what) {
    std::uint32_t n = u32("count");
    if (min_item_bytes && static_cast<std::uint64_t>(n) * min_item_bytes > remaining())
      throw ValueError(std::string("corrupt value data: ") + what + " claims " + std::to_string(n) + " items but only " + std::to_string(remaining()) + " bytes remain");
    return n;
  }
 private:
  const char* base_;
  const char* p_;
  const char* end_;
};

inline std::vector<std::string> read_text_block(Reader& r, std::size_t n, const char* what) {
  std::uint32_t total = r.u32("text total");
  r.need(static_cast<std::size_t>(n) * 4, what);
  std::vector<std::uint32_t> lens(n);
  if (n) std::memcpy(lens.data(), r.take(n * 4, what), n * 4);
  std::uint64_t sum = 0;
  for (std::uint32_t l : lens) sum += l;
  if (sum != total) throw ValueError(std::string("corrupt value data: ") + what + " lengths add up to " + std::to_string(sum) + " bytes but the block says " + std::to_string(total));
  const char* data = r.take(total, what);
  std::vector<std::string> out;
  out.reserve(n);
  std::size_t off = 0;
  for (std::uint32_t l : lens) { out.emplace_back(data + off, l); off += l; }
  return out;
}

inline Value decode_value(Reader& r, int depth) {
  if (depth > 256) throw ValueError("corrupt value data: nesting deeper than 256 levels");
  std::uint8_t tag = r.u8("tag");
  switch (tag) {
    case 0: return Value();
    case 1: return Value(r.u8("bool") != 0);
    case 2: return Value(r.i64());
    case 3: return Value(r.f64());
    case 4: return Value(r.str());
    case 5: {
      bool tup = r.u8("tuple flag") != 0;
      std::size_t n = r.count(1, "list");
      std::vector<Value> items;
      items.reserve(n);
      for (std::size_t i = 0; i < n; ++i) items.push_back(decode_value(r, depth + 1));
      return Value::list(std::move(items), tup);
    }
    case 6: {
      std::size_t n = r.count(5, "record");
      Value rec = Value::record();
      Value::Record& rr = rec.as_record();
      rr.keys.reserve(n);
      rr.vals.reserve(n);
      for (std::size_t i = 0; i < n; ++i) {
        std::string k = r.str("field name");
        rr.keys.push_back(std::move(k));
        rr.vals.push_back(decode_value(r, depth + 1));
      }
      return rec;
    }
    case 7: {
      std::size_t n = r.count(8, "float array");
      Value::F64Array a(n);
      if (n) std::memcpy(a.data(), r.take(n * 8, "float array"), n * 8);
      return Value(std::move(a));
    }
    case 8: {
      std::size_t n = r.count(8, "int array");
      Value::I64Array a(n);
      if (n) std::memcpy(a.data(), r.take(n * 8, "int array"), n * 8);
      return Value(std::move(a));
    }
    case 9: {
      std::size_t n = r.count(4, "text array");
      return Value(read_text_block(r, n, "text array"));
    }
    case 11: {
      std::size_t n = r.count(1, "bool array");
      Value::BoolArray a(n);
      if (n) std::memcpy(a.data(), r.take(n, "bool array"), n);
      return Value(std::move(a));
    }
    case 10: {
      Table t;
      t.name = r.str("table name");
      std::size_t rows = r.u32("rows");
      std::size_t ncols = r.count(5, "table");
      for (std::size_t k = 0; k < ncols; ++k) {
        std::string name = r.str("column name");
        std::uint8_t dt = r.u8("dtype");
        switch (dt) {
          case 0: case 3: {  // i64, time
            r.need(rows * 8, "int column");
            std::vector<std::int64_t> v(rows);
            if (rows) std::memcpy(v.data(), r.take(rows * 8, "int column"), rows * 8);
            t.add(dt == 0 ? Column::from_i64(name, std::move(v)) : Column::from_time(name, std::move(v)));
            break;
          }
          case 1: {
            r.need(rows * 8, "float column");
            std::vector<double> v(rows);
            if (rows) std::memcpy(v.data(), r.take(rows * 8, "float column"), rows * 8);
            t.add(Column::from_f64(name, std::move(v)));
            break;
          }
          case 2: {
            r.need(rows, "bool column");
            std::vector<std::uint8_t> v(rows);
            if (rows) std::memcpy(v.data(), r.take(rows, "bool column"), rows);
            t.add(Column::from_bool(name, std::move(v)));
            break;
          }
          case 4: t.add(Column::from_text(name, read_text_block(r, rows, "text column"))); break;
          default: throw ValueError("corrupt value data: unknown column type " + std::to_string(dt) + " for column '" + name + "'");
        }
      }
      if (ncols == 0) t.rows = static_cast<i64>(rows);
      return Value(std::move(t));
    }
    default: throw ValueError("corrupt value data: unknown tag " + std::to_string(tag) + " at byte " + std::to_string(r.pos() - 1));
  }
}
}  // namespace detail

inline Value decode(const char* data, std::size_t n) {
  detail::Reader r(data, n);
  Value v = detail::decode_value(r, 0);
  if (r.remaining() != 0) throw ValueError("corrupt value data: " + std::to_string(r.remaining()) + " trailing bytes");
  return v;
}
inline Value decode(std::string_view s) { return decode(s.data(), s.size()); }

}  // namespace scrub
