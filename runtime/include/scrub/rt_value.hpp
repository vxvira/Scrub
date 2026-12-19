// Dynamic values (`any`) for generated programs: conversions, operators, notebook session persistence.
// Included by generated code only when a program uses python results, `any`, or a notebook session.
#pragma once
#include <filesystem>
#include <fstream>
#include <tuple>

#include "rt.hpp"
#include "value.hpp"

namespace scrub::rt {

// ───────────────────────────── typed value -> Value ─────────────────────────────

template <class T> struct is_tuple_t : std::false_type {};
template <class... Ts> struct is_tuple_t<std::tuple<Ts...>> : std::true_type {};

inline Value to_value(const Value& v) { return v; }
inline Value to_value(Value&& v) { return std::move(v); }
inline Value to_value(const std::vector<double>& v) { return Value(Value::F64Array(v)); }
inline Value to_value(const std::vector<std::int64_t>& v) { return Value(Value::I64Array(v)); }
inline Value to_value(const std::vector<std::uint8_t>& v) { return Value(Value::BoolArray(v)); }
inline Value to_value(const std::vector<std::string>& v) { return Value(Value::TextArray(v)); }
inline Value to_value(const Matrix& m) { return Value::from_matrix(m); }
inline Value to_value(const Table& t) { return Value(t); }
inline Value to_value(const std::string& s) { return Value(s); }
inline Value to_value(std::string_view s) { return Value(s); }
inline Value to_value(const char* s) { return Value(s); }
template <class T>
  requires(std::is_arithmetic_v<T>)
inline Value to_value(T x) { return Value(x); }
template <class... Ts> inline Value to_value(const std::tuple<Ts...>& t) {
  std::vector<Value> items;
  items.reserve(sizeof...(Ts));
  std::apply([&](const auto&... e) { (items.push_back(to_value(e)), ...); }, t);
  return Value::tuple(std::move(items));
}
template <class... Ts> inline Value tuple_value(const std::tuple<Ts...>& t) { return to_value(t); }

// ───────────────────────────── Value -> typed value ─────────────────────────────

template <class T> inline T from_any(const Value& v) {
  if constexpr (std::is_same_v<T, Value>) return v;
  else if constexpr (std::is_same_v<T, bool>) return v.to_bool();
  else if constexpr (std::is_integral_v<T>) return static_cast<T>(v.to_i64());
  else if constexpr (std::is_floating_point_v<T>) return static_cast<T>(v.to_f64());
  else if constexpr (std::is_same_v<T, std::string>) return v.to_text();
  else if constexpr (std::is_same_v<T, std::vector<double>>) return v.to_vec_f64();
  else if constexpr (std::is_same_v<T, std::vector<std::int64_t>>) return v.to_vec_i64();
  else if constexpr (std::is_same_v<T, std::vector<std::uint8_t>>) return v.to_vec_bool();
  else if constexpr (std::is_same_v<T, std::vector<std::string>>) return v.to_vec_text();
  else if constexpr (std::is_same_v<T, Matrix>) return v.to_matrix();
  else if constexpr (std::is_same_v<T, Table>) return v.to_table();
  else if constexpr (is_tuple_t<T>::value) {
    constexpr std::size_t N = std::tuple_size_v<T>;
    if (v.len() != N) fail("expected " + std::to_string(N) + " values but python gave " + std::to_string(v.len()));
    return [&]<std::size_t... I>(std::index_sequence<I...>) { return T{from_any<std::tuple_element_t<I, T>>(v.at(static_cast<std::int64_t>(I)))...}; }(std::make_index_sequence<N>{});
  } else {
    static_assert(!sizeof(T*), "from_any: unsupported target type");
  }
}

// ───────────────────────────── operations on `any` ─────────────────────────────

inline bool truthy(const Value& v) {
  switch (v.kind()) {
    case Kind::Null: return false;
    case Kind::Bool: return v.as_bool();
    case Kind::Int: return v.as_int() != 0;
    case Kind::Float: return v.as_float() != 0.0;
    case Kind::Text: return !v.as_text().empty();
    default: return v.len() > 0;
  }
}

// `say "{x}"` where x is `any`: text as is, everything else in display form
inline std::string to_s(const Value& v) { return v.to_text(); }

inline Value any_field(const Value& v, std::string_view name) { return v.field(name); }
inline Value any_col(const Table& t, std::string_view name) { return column_to_value(t.at(name)); }
inline Value any_neg(const Value& v) { return dyn::neg(v); }
inline Value any_add(const Value& a, const Value& b) { return dyn::add(a, b); }
inline Value any_sub(const Value& a, const Value& b) { return dyn::sub(a, b); }
inline Value any_mul(const Value& a, const Value& b) { return dyn::mul(a, b); }
inline Value any_div(const Value& a, const Value& b) { return dyn::div(a, b); }
inline bool any_eq(const Value& a, const Value& b) { return dyn::eq(a, b); }
inline bool any_ne(const Value& a, const Value& b) { return dyn::ne(a, b); }
inline bool any_lt(const Value& a, const Value& b) { return dyn::lt(a, b); }
inline bool any_le(const Value& a, const Value& b) { return dyn::le(a, b); }
inline bool any_gt(const Value& a, const Value& b) { return dyn::gt(a, b); }
inline bool any_ge(const Value& a, const Value& b) { return dyn::ge(a, b); }

// ───────────────────────────── notebook session persistence ─────────────────────────────
// Globals of a notebook live between cells as encoded Values in <session>/vars/<name>.val.

inline std::filesystem::path sess_file(const std::string& name) {
  const std::string dir = env("SCRUB_SESSION_DIR");
  if (dir.empty()) fail("this cell needs a notebook session (SCRUB_SESSION_DIR is not set)");
  return std::filesystem::path(dir) / "vars" / (name + ".val");
}

inline Value sess_read(const std::string& name) {
  const auto p = sess_file(name);
  std::ifstream f(p, std::ios::binary);
  if (!f) fail("the saved value `" + name + "` is missing; run the cell that defines it again");
  std::string bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  return decode(bytes);
}

inline void sess_write(const std::string& name, const Value& v) {
  const auto p = sess_file(name);
  std::error_code ec;
  std::filesystem::create_directories(p.parent_path(), ec);
  const auto tmp = std::filesystem::path(p.string() + ".tmp");
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) fail("cannot save `" + name + "` to the notebook session");
    const std::string bytes = encode(v);
    f.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!f) fail("cannot save `" + name + "` to the notebook session");
  }
  std::filesystem::rename(tmp, p, ec);
  if (ec) {
    std::filesystem::remove(p, ec);
    std::filesystem::rename(tmp, p, ec);
    if (ec) fail("cannot save `" + name + "` to the notebook session");
  }
}

template <class T> inline void sess_load(const std::string& name, T& out) { out = from_any<T>(sess_read(name)); }
template <class T> inline void sess_save(const std::string& name, const T& v) { sess_write(name, to_value(v)); }
inline void sess_load_table(const std::string& name, Rec& r) { r.load(sess_read(name).to_table()); }
inline void sess_save_table(const std::string& name, const Rec& r) { sess_write(name, Value(r.table())); }

}  // namespace scrub::rt
