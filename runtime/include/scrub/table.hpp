// Table / Column: typed columnar data. Columns either borrow memory (mmap'd .scol files) or own it.
#pragma once
#include <memory>
#include <stdexcept>
#include <unordered_map>

#include "core.hpp"

namespace scrub {

enum class Dtype : std::uint8_t { I64 = 0, F64 = 1, Bool = 2, Time = 3, Text = 4, I32 = 5, F32 = 6 };

inline constexpr int dtype_width(Dtype d) {
  switch (d) {
    case Dtype::I64: case Dtype::F64: case Dtype::Time: return 8;
    case Dtype::I32: case Dtype::F32: return 4;
    case Dtype::Bool: return 1;
    default: return 0;  // text
  }
}
inline constexpr const char* dtype_name(Dtype d) {
  switch (d) {
    case Dtype::I64: return "int";
    case Dtype::F64: return "float";
    case Dtype::Bool: return "bool";
    case Dtype::Time: return "time";
    case Dtype::Text: return "text";
    case Dtype::I32: return "int32";
    case Dtype::F32: return "float32";
  }
  return "?";
}

// Backing store for an owned text column.
struct TextStore {
  std::vector<std::uint64_t> off{0};
  std::string bytes;
  void push(std::string_view s) { bytes.append(s); off.push_back(bytes.size()); }
};

struct Column {
  std::string name;
  Dtype dtype = Dtype::F64;
  i64 rows = 0;
  const void* data = nullptr;               // fixed-width storage: `rows` elements of dtype_width(dtype) bytes
  const std::uint64_t* offsets = nullptr;   // text: rows+1 byte offsets into `bytes`
  const char* bytes = nullptr;              // text: UTF-8
  std::shared_ptr<const void> owner;        // keeps the mapping / vector alive

  bool is_text() const { return dtype == Dtype::Text; }
  bool is_numeric() const { return dtype != Dtype::Text && dtype != Dtype::Bool; }

  template <class T> const T* ptr() const { return static_cast<const T*>(data); }

  // Widening reads. Out-of-range reads return NaN / 0 / "" (never crash).
  f64 get_f64(i64 i) const noexcept {
    if (i < 0 || i >= rows) return NaN;
    switch (dtype) {
      case Dtype::F64: return ptr<double>()[i];
      case Dtype::F32: return static_cast<f64>(ptr<float>()[i]);
      case Dtype::I64: case Dtype::Time: return static_cast<f64>(ptr<std::int64_t>()[i]);
      case Dtype::I32: return static_cast<f64>(ptr<std::int32_t>()[i]);
      case Dtype::Bool: return ptr<std::uint8_t>()[i] ? 1.0 : 0.0;
      default: return NaN;
    }
  }
  i64 get_i64(i64 i) const noexcept {
    if (i < 0 || i >= rows) return 0;
    switch (dtype) {
      case Dtype::I64: case Dtype::Time: return ptr<std::int64_t>()[i];
      case Dtype::I32: return ptr<std::int32_t>()[i];
      case Dtype::Bool: return ptr<std::uint8_t>()[i];
      case Dtype::F64: return static_cast<i64>(ptr<double>()[i]);
      case Dtype::F32: return static_cast<i64>(ptr<float>()[i]);
      default: return 0;
    }
  }
  bool get_bool(i64 i) const noexcept { return get_i64(i) != 0; }
  std::string_view get_text(i64 i) const noexcept {
    if (dtype != Dtype::Text || i < 0 || i >= rows) return {};
    return std::string_view(bytes + offsets[i], static_cast<std::size_t>(offsets[i + 1] - offsets[i]));
  }

  // Owned constructors ---------------------------------------------------
  template <class T>
  static Column owned_fixed(std::string name, Dtype dt, std::vector<T> v) {
    auto sp = std::make_shared<std::vector<T>>(std::move(v));
    Column c;
    c.name = std::move(name); c.dtype = dt; c.rows = static_cast<i64>(sp->size());
    c.data = sp->data(); c.owner = sp;
    return c;
  }
  static Column from_f64(std::string n, std::vector<f64> v) { return owned_fixed<f64>(std::move(n), Dtype::F64, std::move(v)); }
  static Column from_i64(std::string n, std::vector<i64> v) { return owned_fixed<i64>(std::move(n), Dtype::I64, std::move(v)); }
  static Column from_time(std::string n, std::vector<i64> v) { return owned_fixed<i64>(std::move(n), Dtype::Time, std::move(v)); }
  static Column from_bool(std::string n, std::vector<std::uint8_t> v) { return owned_fixed<std::uint8_t>(std::move(n), Dtype::Bool, std::move(v)); }
  static Column from_text(std::string n, std::vector<std::string> v) {
    auto st = std::make_shared<TextStore>();
    for (auto& s : v) st->push(s);
    Column c;
    c.name = std::move(n); c.dtype = Dtype::Text; c.rows = static_cast<i64>(v.size());
    c.offsets = st->off.data(); c.bytes = st->bytes.data(); c.owner = st;
    return c;
  }
};

struct Table {
  std::string name;
  i64 rows = 0;
  std::vector<Column> cols;

  int find(std::string_view n) const {
    for (std::size_t i = 0; i < cols.size(); ++i) if (cols[i].name == n) return static_cast<int>(i);
    return -1;
  }
  bool has(std::string_view n) const { return find(n) >= 0; }
  const Column& at(std::string_view n) const {
    int i = find(n);
    if (i < 0) throw std::runtime_error("no column named '" + std::string(n) + "' in table '" + name + "'");
    return cols[static_cast<std::size_t>(i)];
  }
  // Adds (or replaces) a column. The first column sets the row count; later ones must match.
  void add(Column c) {
    if (cols.empty()) rows = c.rows;
    else if (c.rows != rows) throw std::runtime_error("column '" + c.name + "' has " + std::to_string(c.rows) + " rows, table '" + name + "' has " + std::to_string(rows));
    int i = find(c.name);
    if (i >= 0) cols[static_cast<std::size_t>(i)] = std::move(c); else cols.push_back(std::move(c));
  }
};

// Row-at-a-time builder used by `record`. Schema is fixed at construction.
class TableBuilder {
 public:
  struct Field { std::string name; Dtype dtype; };
  TableBuilder(std::string name, std::vector<Field> fields) : name_(std::move(name)), fields_(std::move(fields)) {
    fixed_.resize(fields_.size());
    text_.resize(fields_.size());
  }
  i64 rows() const { return rows_; }
  // Append one row; arguments are converted to each field's dtype. Arity is checked at runtime.
  template <class... Ts> void row(const Ts&... vs) {
    if (sizeof...(Ts) != fields_.size()) throw std::runtime_error("record: wrong number of values for table '" + name_ + "'");
    std::size_t k = 0;
    (put(k++, vs), ...);
    ++rows_;
  }
  Table finish() const {
    Table t; t.name = name_;
    for (std::size_t k = 0; k < fields_.size(); ++k) {
      const auto& f = fields_[k];
      switch (f.dtype) {
        case Dtype::F64: case Dtype::F32: t.add(Column::from_f64(f.name, to_vec<f64>(k))); break;
        case Dtype::I64: case Dtype::I32: t.add(Column::from_i64(f.name, to_vec<i64>(k))); break;
        case Dtype::Time: t.add(Column::from_time(f.name, to_vec<i64>(k))); break;
        case Dtype::Bool: t.add(Column::from_bool(f.name, to_vec<std::uint8_t>(k))); break;
        case Dtype::Text: t.add(Column::from_text(f.name, text_[k])); break;
      }
    }
    if (fields_.empty()) t.rows = 0;
    return t;
  }

 private:
  // fixed-width values are staged as raw 8-byte slots (double or int64 bit patterns)
  template <class T> void put(std::size_t k, const T& v) {
    const Dtype d = fields_[k].dtype;
    if constexpr (std::is_convertible_v<T, std::string_view> && !std::is_arithmetic_v<T>) {
      if (d == Dtype::Text) { text_[k].push_back(std::string(std::string_view(v))); return; }
      throw std::runtime_error("record: text value for non-text field '" + fields_[k].name + "'");
    } else {
      if (d == Dtype::Text) { text_[k].push_back(std::to_string(static_cast<f64>(v))); return; }
      if (d == Dtype::F64 || d == Dtype::F32) fixed_[k].push_back(bits_of(static_cast<f64>(v)));
      else fixed_[k].push_back(static_cast<std::uint64_t>(static_cast<i64>(v)));
    }
  }
  static std::uint64_t bits_of(f64 x) { std::uint64_t b; static_assert(sizeof b == sizeof x); __builtin_memcpy(&b, &x, sizeof b); return b; }
  template <class T> std::vector<T> to_vec(std::size_t k) const {
    std::vector<T> out; out.reserve(fixed_[k].size());
    const Dtype d = fields_[k].dtype;
    for (std::uint64_t b : fixed_[k]) {
      if (d == Dtype::F64 || d == Dtype::F32) { f64 x; __builtin_memcpy(&x, &b, sizeof x); out.push_back(static_cast<T>(x)); }
      else out.push_back(static_cast<T>(static_cast<i64>(b)));
    }
    return out;
  }
  std::string name_;
  std::vector<Field> fields_;
  std::vector<std::vector<std::uint64_t>> fixed_;
  std::vector<std::vector<std::string>> text_;
  i64 rows_ = 0;
};

}  // namespace scrub
