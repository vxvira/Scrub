// Scrub table operations: the runtime behind `where`, `sort`, `first/last n of`, `with`, `select`, `drop`,
// `rename`, `summarize ... by`, `join`, `stack`, `describe` and friends. Header-only, C++20.
//
// Model notes (read these before using the API):
//   * Tables are immutable values. Every operation returns a new Table; unchanged columns are shared, not
//     copied (Column holds a shared_ptr owner). `head`, `tail`, `slice_table` and any selection that turns out
//     to be one contiguous ascending run of rows return zero-copy views of the source columns.
//   * Missing values: floats use NaN, text uses the empty string. int, bool and time have no missing value;
//     operations that must invent a value for them (outer/left joins) fill with 0 / false / 0.
//   * Errors are std::runtime_error with a plain-words message naming the table / column involved.
//   * Aggregates skip NaN (float) and "" is counted as a value (text has no null); sum of nothing is 0, every
//     other aggregate of nothing is NaN. std/var are the sample versions (n - 1) unless a ddof is given.
//   * Sorting is stable, NaN sorts last in both directions, text compares by raw bytes (so "Z" < "a").
//   * Group order defaults to Sorted (by key); pass GroupOrder::FirstSeen to keep order of first appearance.
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <functional>
#include <numeric>
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include "tableio.hpp"

namespace scrub {

enum class JoinKind { Inner, Left, Right, Outer };
enum class GroupOrder { FirstSeen, Sorted };
enum class FillMethod { Forward, Backward, Mean, Median };

struct SortKey {
  std::string column;
  bool desc = false;
};

// One aggregate for summarize_builtin. fn_name: count, sum, mean (avg), min, max, first, last, median,
// std (stdev), var (variance), nunique, percentile (uses `arg` in 0..1), or pNN (p90 = percentile 0.9).
// `count` with an empty in_column counts rows; with a column it counts non-missing values.
struct AggSpec {
  std::string out_name;
  std::string fn_name;
  std::string in_column;
  double arg = NaN;
};

// =====================================================================================================
// Column construction helpers
// =====================================================================================================

// Builds an owned text column without a heap allocation per row.
class TextColumnBuilder {
 public:
  explicit TextColumnBuilder(std::string name, i64 reserve_rows = 0, std::size_t reserve_bytes = 0)
      : name_(std::move(name)), st_(std::make_shared<TextStore>()) {
    st_->off.reserve(static_cast<std::size_t>(reserve_rows) + 1);
    st_->bytes.reserve(reserve_bytes);
  }
  void push(std::string_view s) { st_->push(s); }
  i64 size() const { return static_cast<i64>(st_->off.size()) - 1; }
  Column finish() {
    Column c;
    c.name = std::move(name_);
    c.dtype = Dtype::Text;
    c.rows = size();
    c.offsets = st_->off.data();
    c.bytes = st_->bytes.data();
    c.owner = st_;
    return c;
  }

 private:
  std::string name_;
  std::shared_ptr<TextStore> st_;
};

// Derived columns for generated code: fn(i) is called once per row i in [0, rows).
template <class F> Column make_f64_column(std::string name, i64 rows, F&& fn) {
  std::vector<f64> v(static_cast<std::size_t>(rows));
  for (i64 i = 0; i < rows; ++i) v[static_cast<std::size_t>(i)] = static_cast<f64>(fn(i));
  return Column::from_f64(std::move(name), std::move(v));
}
template <class F> Column make_i64_column(std::string name, i64 rows, F&& fn) {
  std::vector<i64> v(static_cast<std::size_t>(rows));
  for (i64 i = 0; i < rows; ++i) v[static_cast<std::size_t>(i)] = static_cast<i64>(fn(i));
  return Column::from_i64(std::move(name), std::move(v));
}
template <class F> Column make_time_column(std::string name, i64 rows, F&& fn) {
  std::vector<i64> v(static_cast<std::size_t>(rows));
  for (i64 i = 0; i < rows; ++i) v[static_cast<std::size_t>(i)] = static_cast<i64>(fn(i));
  return Column::from_time(std::move(name), std::move(v));
}
template <class F> Column make_bool_column(std::string name, i64 rows, F&& fn) {
  std::vector<std::uint8_t> v(static_cast<std::size_t>(rows));
  for (i64 i = 0; i < rows; ++i) v[static_cast<std::size_t>(i)] = fn(i) ? 1 : 0;
  return Column::from_bool(std::move(name), std::move(v));
}
template <class F> Column make_text_column(std::string name, i64 rows, F&& fn) {
  TextColumnBuilder b(std::move(name), rows);
  for (i64 i = 0; i < rows; ++i) b.push(std::string_view(fn(i)));
  return b.finish();
}
// Copying variants (explicit values).
inline Column make_f64_column(std::string name, std::span<const f64> v) { return Column::from_f64(std::move(name), std::vector<f64>(v.begin(), v.end())); }
inline Column make_f64_column(std::string name, std::vector<f64>&& v) { return Column::from_f64(std::move(name), std::move(v)); }
inline Column make_i64_column(std::string name, std::span<const i64> v) { return Column::from_i64(std::move(name), std::vector<i64>(v.begin(), v.end())); }
inline Column make_i64_column(std::string name, std::vector<i64>&& v) { return Column::from_i64(std::move(name), std::move(v)); }
inline Column make_time_column(std::string name, std::span<const i64> v) { return Column::from_time(std::move(name), std::vector<i64>(v.begin(), v.end())); }
inline Column make_time_column(std::string name, std::vector<i64>&& v) { return Column::from_time(std::move(name), std::move(v)); }
inline Column make_bool_column(std::string name, std::span<const std::uint8_t> v) { return Column::from_bool(std::move(name), std::vector<std::uint8_t>(v.begin(), v.end())); }
inline Column make_bool_column(std::string name, std::vector<std::uint8_t>&& v) { return Column::from_bool(std::move(name), std::move(v)); }
inline Column make_text_column(std::string name, const std::vector<std::string>& v) {
  TextColumnBuilder b(std::move(name), static_cast<i64>(v.size()));
  for (const auto& s : v) b.push(s);
  return b.finish();
}

// Constant columns (`with flag = true`, `with scale = 2.5`).
inline Column const_f64_column(std::string name, i64 rows, f64 v) { return Column::from_f64(std::move(name), std::vector<f64>(static_cast<std::size_t>(rows), v)); }
inline Column const_i64_column(std::string name, i64 rows, i64 v) { return Column::from_i64(std::move(name), std::vector<i64>(static_cast<std::size_t>(rows), v)); }
inline Column const_time_column(std::string name, i64 rows, i64 v) { return Column::from_time(std::move(name), std::vector<i64>(static_cast<std::size_t>(rows), v)); }
inline Column const_bool_column(std::string name, i64 rows, bool v) { return Column::from_bool(std::move(name), std::vector<std::uint8_t>(static_cast<std::size_t>(rows), v ? 1 : 0)); }
inline Column const_text_column(std::string name, i64 rows, std::string_view v) {
  TextColumnBuilder b(std::move(name), rows, static_cast<std::size_t>(rows) * v.size());
  for (i64 i = 0; i < rows; ++i) b.push(v);
  return b.finish();
}

inline Column renamed(Column c, std::string name) { c.name = std::move(name); return c; }

// Assembles a table from columns. Row counts must agree and names must be unique.
inline Table make_table(std::string name, std::vector<Column> cols) {
  Table t;
  t.name = std::move(name);
  t.rows = cols.empty() ? 0 : cols.front().rows;
  for (auto& c : cols) {
    if (c.rows != t.rows)
      throw std::runtime_error("column '" + c.name + "' has " + std::to_string(c.rows) + " rows but '" + cols.front().name + "' has " + std::to_string(t.rows));
    if (t.has(c.name)) throw std::runtime_error("duplicate column name '" + c.name + "'");
    t.cols.push_back(std::move(c));
  }
  return t;
}

// =====================================================================================================
// Internals
// =====================================================================================================
namespace tbl_detail {

using u64 = std::uint64_t;

[[noreturn]] inline void fail(const std::string& msg) { throw std::runtime_error(msg); }

template <class T>
inline Column gather_fixed(const Column& c, const i64* rows, i64 n, T fill) {
  const T* src = c.ptr<T>();
  std::vector<T> out(static_cast<std::size_t>(n));
  for (i64 k = 0; k < n; ++k) {
    const i64 r = rows[k];
    out[static_cast<std::size_t>(k)] = r >= 0 ? src[r] : fill;
  }
  return Column::owned_fixed<T>(c.name, c.dtype, std::move(out));
}

inline Column gather_text(const Column& c, const i64* rows, i64 n) {
  auto st = std::make_shared<TextStore>();
  st->off.assign(static_cast<std::size_t>(n) + 1, 0);
  u64 total = 0;
  for (i64 k = 0; k < n; ++k) {
    const i64 r = rows[k];
    if (r >= 0) total += c.offsets[r + 1] - c.offsets[r];
    st->off[static_cast<std::size_t>(k) + 1] = total;
  }
  st->bytes.resize(static_cast<std::size_t>(total));
  char* dst = st->bytes.data();
  for (i64 k = 0; k < n; ++k) {
    const i64 r = rows[k];
    if (r < 0) continue;
    const u64 len = c.offsets[r + 1] - c.offsets[r];
    if (len) std::memcpy(dst + st->off[static_cast<std::size_t>(k)], c.bytes + c.offsets[r], static_cast<std::size_t>(len));
  }
  Column o;
  o.name = c.name; o.dtype = Dtype::Text; o.rows = n;
  o.offsets = st->off.data(); o.bytes = st->bytes.data(); o.owner = st;
  return o;
}

// Unchecked gather: rows must be < c.rows; negative rows produce the null fill (NaN / 0 / "" / false).
inline Column gather_col(const Column& c, const i64* rows, i64 n) {
  switch (c.dtype) {
    case Dtype::F64: return gather_fixed<double>(c, rows, n, NaN);
    case Dtype::F32: return gather_fixed<float>(c, rows, n, std::numeric_limits<float>::quiet_NaN());
    case Dtype::I64: case Dtype::Time: return gather_fixed<std::int64_t>(c, rows, n, 0);
    case Dtype::I32: return gather_fixed<std::int32_t>(c, rows, n, 0);
    case Dtype::Bool: return gather_fixed<std::uint8_t>(c, rows, n, 0);
    case Dtype::Text: return gather_text(c, rows, n);
  }
  fail("internal: unknown dtype");
}

inline void check_rows(std::span<const i64> rows, i64 n, bool allow_null, const char* what, const std::string& tname) {
  for (i64 r : rows)
    if (r >= n || (r < 0 && !allow_null))
      fail(std::string(what) + ": row " + std::to_string(r) + " is out of range (table '" + tname + "' has " + std::to_string(n) + " rows)");
}

inline bool is_contiguous_run(std::span<const i64> rows) {
  if (rows.empty() || rows[0] < 0) return false;
  const i64 s = rows[0];
  for (std::size_t i = 1; i < rows.size(); ++i)
    if (rows[i] != s + static_cast<i64>(i)) return false;
  return true;
}

inline bool is_int_like(Dtype d) { return d == Dtype::I64 || d == Dtype::I32; }
inline bool is_float_like(Dtype d) { return d == Dtype::F64 || d == Dtype::F32; }

// --- hashing / equality / ordering of cells --------------------------------------------------------------

inline u64 mix64(u64 x) {
  x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull;
  x ^= x >> 27; x *= 0x94d049bb133111ebull;
  x ^= x >> 31;
  return x;
}

inline u64 hash_bytes(const char* p, std::size_t n) {
  u64 h = 0x9E3779B97F4A7C15ull ^ (n * 0xff51afd7ed558ccdull);
  while (n >= 8) {
    u64 w; std::memcpy(&w, p, 8);
    h = (h ^ w) * 0xff51afd7ed558ccdull; h ^= h >> 32;
    p += 8; n -= 8;
  }
  u64 w = 0;
  if (n) std::memcpy(&w, p, n);
  h = (h ^ w) * 0xc4ceb9fe1a85ec53ull;
  return mix64(h);
}

// Equal numeric values hash equal across int and float columns (needed for int-vs-float join keys).
inline u64 hash_f64(double v) {
  if (v != v) return 0x7ff8c0de7ff8c0deull;
  if (v >= -9.2e18 && v <= 9.2e18) {
    const i64 i = static_cast<i64>(v);
    if (static_cast<double>(i) == v) return mix64(static_cast<u64>(i));
  }
  u64 b; std::memcpy(&b, &v, 8);
  return mix64(b);
}

inline u64 hash_cell(const Column& c, i64 r) {
  switch (c.dtype) {
    case Dtype::I64: case Dtype::Time: return mix64(static_cast<u64>(c.ptr<std::int64_t>()[r]));
    case Dtype::I32: return mix64(static_cast<u64>(static_cast<i64>(c.ptr<std::int32_t>()[r])));
    case Dtype::Bool: return mix64(c.ptr<std::uint8_t>()[r]);
    case Dtype::F64: return hash_f64(c.ptr<double>()[r]);
    case Dtype::F32: return hash_f64(static_cast<double>(c.ptr<float>()[r]));
    case Dtype::Text: { const auto s = c.get_text(r); return hash_bytes(s.data(), s.size()); }
  }
  return 0;
}

// Equality within one column; NaN equals NaN so NaN keys group together.
inline bool cell_eq(const Column& c, i64 a, i64 b) {
  switch (c.dtype) {
    case Dtype::I64: case Dtype::Time: return c.ptr<std::int64_t>()[a] == c.ptr<std::int64_t>()[b];
    case Dtype::I32: return c.ptr<std::int32_t>()[a] == c.ptr<std::int32_t>()[b];
    case Dtype::Bool: return c.ptr<std::uint8_t>()[a] == c.ptr<std::uint8_t>()[b];
    case Dtype::F64: { const double x = c.ptr<double>()[a], y = c.ptr<double>()[b]; return x == y || (x != x && y != y); }
    case Dtype::F32: { const float x = c.ptr<float>()[a], y = c.ptr<float>()[b]; return x == y || (x != x && y != y); }
    case Dtype::Text: return c.get_text(a) == c.get_text(b);
  }
  return false;
}

// Three-way compare within one column. NaN is greater than everything and equal to itself.
inline int cell_cmp(const Column& c, i64 a, i64 b) {
  auto cmp = [](auto x, auto y) { return x < y ? -1 : (y < x ? 1 : 0); };
  switch (c.dtype) {
    case Dtype::I64: case Dtype::Time: return cmp(c.ptr<std::int64_t>()[a], c.ptr<std::int64_t>()[b]);
    case Dtype::I32: return cmp(c.ptr<std::int32_t>()[a], c.ptr<std::int32_t>()[b]);
    case Dtype::Bool: return cmp(c.ptr<std::uint8_t>()[a], c.ptr<std::uint8_t>()[b]);
    case Dtype::F64: case Dtype::F32: {
      const double x = c.get_f64(a), y = c.get_f64(b);
      if (x != x) return y != y ? 0 : 1;
      if (y != y) return -1;
      return cmp(x, y);
    }
    case Dtype::Text: { const int r = c.get_text(a).compare(c.get_text(b)); return r < 0 ? -1 : (r > 0 ? 1 : 0); }
  }
  return 0;
}

inline u64 row_hash(const std::vector<const Column*>& cols, i64 r) {
  u64 h = hash_cell(*cols[0], r);
  for (std::size_t k = 1; k < cols.size(); ++k) h = mix64(h + 0x9E3779B97F4A7C15ull + hash_cell(*cols[k], r));
  return h;
}
inline bool row_eq(const std::vector<const Column*>& cols, i64 a, i64 b) {
  for (const Column* c : cols) if (!cell_eq(*c, a, b)) return false;
  return true;
}

// Open-addressing map from key-row to dense group id, ids assigned in order of first appearance.
struct GroupHash {
  std::vector<i64> slot = std::vector<i64>(1024, -1);
  std::vector<u64> ghash;
  std::vector<i64> reps;
  u64 mask = 1023;

  template <class Eq>
  i64 find_or_add(u64 h, i64 row, Eq&& eq) {
    u64 pos = h & mask;
    while (true) {
      const i64 g = slot[pos];
      if (g < 0) break;
      if (ghash[static_cast<std::size_t>(g)] == h && eq(reps[static_cast<std::size_t>(g)], row)) return g;
      pos = (pos + 1) & mask;
    }
    const i64 g = static_cast<i64>(reps.size());
    slot[pos] = g;
    reps.push_back(row);
    ghash.push_back(h);
    if (reps.size() * 2 > slot.size()) grow();
    return g;
  }
  void grow() {
    slot.assign(slot.size() * 2, -1);
    mask = slot.size() - 1;
    for (std::size_t g = 0; g < reps.size(); ++g) {
      u64 pos = ghash[g] & mask;
      while (slot[pos] >= 0) pos = (pos + 1) & mask;
      slot[pos] = static_cast<i64>(g);
    }
  }
};

// --- sort keys ---------------------------------------------------------------------------------------------

struct KeyIdx { u64 key; i64 idx; };

inline u64 key_i64(i64 v) { return static_cast<u64>(v) ^ 0x8000000000000000ull; }
inline u64 key_f64(double v) {
  if (v != v) return ~0ull;
  if (v == 0.0) v = 0.0;  // -0.0 sorts equal to +0.0
  u64 b; std::memcpy(&b, &v, 8);
  return (b >> 63) ? ~b : (b | 0x8000000000000000ull);
}

// Calls f(getter) where getter(i) is the order-preserving u64 key of row i (descending already applied;
// NaN is always the maximum key so it sorts last either way).
template <class F>
inline void with_sort_keys(const Column& c, bool desc, F&& f) {
  switch (c.dtype) {
    case Dtype::F64: { const double* p = c.ptr<double>(); f([p, desc](i64 i) { u64 k = key_f64(p[i]); return (desc && k != ~0ull) ? ~k : k; }); return; }
    case Dtype::F32: { const float* p = c.ptr<float>(); f([p, desc](i64 i) { u64 k = key_f64(static_cast<double>(p[i])); return (desc && k != ~0ull) ? ~k : k; }); return; }
    case Dtype::I64: case Dtype::Time: { const std::int64_t* p = c.ptr<std::int64_t>(); f([p, desc](i64 i) { u64 k = key_i64(p[i]); return desc ? ~k : k; }); return; }
    case Dtype::I32: { const std::int32_t* p = c.ptr<std::int32_t>(); f([p, desc](i64 i) { u64 k = key_i64(p[i]); return desc ? ~k : k; }); return; }
    case Dtype::Bool: { const std::uint8_t* p = c.ptr<std::uint8_t>(); f([p, desc](i64 i) { u64 k = p[i]; return desc ? ~k : k; }); return; }
    case Dtype::Text: break;
  }
  fail("internal: text column has no numeric sort key");
}

inline u64 text_prefix(std::string_view s) {
  u64 k = 0;
  const std::size_t m = std::min<std::size_t>(8, s.size());
  for (std::size_t j = 0; j < m; ++j) k |= static_cast<u64>(static_cast<unsigned char>(s[j])) << (56 - 8 * j);
  return k;
}

// Stable LSD radix sort of (key, idx) pairs by key. 8-bit digits, constant digits are skipped.
inline void radix_sort_pairs(std::vector<KeyIdx>& a, std::vector<KeyIdx>& tmp) {
  const std::size_t n = a.size();
  if (n < 2) return;
  if (n < 2048) {
    std::stable_sort(a.begin(), a.end(), [](const KeyIdx& x, const KeyIdx& y) { return x.key < y.key; });
    return;
  }
  std::array<std::array<std::size_t, 256>, 8> cnt{};
  for (const KeyIdx& e : a) {
    const u64 k = e.key;
    for (int b = 0; b < 8; ++b) ++cnt[static_cast<std::size_t>(b)][(k >> (8 * b)) & 255];
  }
  tmp.resize(n);
  KeyIdx* src = a.data();
  KeyIdx* dst = tmp.data();
  for (int b = 0; b < 8; ++b) {
    auto& c = cnt[static_cast<std::size_t>(b)];
    if (c[(src[0].key >> (8 * b)) & 255] == n) continue;
    std::size_t sum = 0;
    for (std::size_t i = 0; i < 256; ++i) { const std::size_t t = c[i]; c[i] = sum; sum += t; }
    for (std::size_t i = 0; i < n; ++i) dst[c[(src[i].key >> (8 * b)) & 255]++] = src[i];
    std::swap(src, dst);
  }
  if (src != a.data()) a.swap(tmp);
}

// Order of group representatives by key (NaN last). Returns group ids in sorted order.
inline std::vector<i64> sorted_group_order(const std::vector<const Column*>& cols, const std::vector<i64>& reps) {
  std::vector<i64> ord(reps.size());
  std::iota(ord.begin(), ord.end(), i64{0});
  std::sort(ord.begin(), ord.end(), [&](i64 x, i64 y) {
    for (const Column* c : cols) {
      const int r = cell_cmp(*c, reps[static_cast<std::size_t>(x)], reps[static_cast<std::size_t>(y)]);
      if (r != 0) return r < 0;
    }
    return x < y;
  });
  return ord;
}

}  // namespace tbl_detail

// =====================================================================================================
// Column-level operations
// =====================================================================================================

// Zero-copy window [start, start+count) of a column.
inline Column slice_column(const Column& c, i64 start, i64 count) {
  if (start < 0 || count < 0 || start + count > c.rows)
    tbl_detail::fail("slice: range " + std::to_string(start) + ".." + std::to_string(start + count) + " is outside column '" + c.name + "' (" + std::to_string(c.rows) + " rows)");
  Column o = c;
  o.rows = count;
  if (c.dtype == Dtype::Text) o.offsets = c.offsets + start;  // offsets are absolute into `bytes`
  else o.data = static_cast<const char*>(c.data) + start * dtype_width(c.dtype);
  return o;
}

// Gather rows into a new owned column. Out-of-range rows throw. take_column_nullable also accepts negative
// rows, which produce the null fill (NaN / 0 / "" / false).
inline Column take_column(const Column& c, std::span<const i64> rows) {
  tbl_detail::check_rows(rows, c.rows, false, "take", c.name);
  return tbl_detail::gather_col(c, rows.data(), static_cast<i64>(rows.size()));
}
inline Column take_column_nullable(const Column& c, std::span<const i64> rows) {
  tbl_detail::check_rows(rows, c.rows, true, "take", c.name);
  return tbl_detail::gather_col(c, rows.data(), static_cast<i64>(rows.size()));
}

// Widening conversions only: int32->int, bool->int, int/int32/float32/bool->float. Same dtype returns `c`.
inline Column cast_column(const Column& c, Dtype to) {
  if (c.dtype == to) return c;
  const i64 n = c.rows;
  if (to == Dtype::F64 && c.dtype != Dtype::Text && c.dtype != Dtype::Time) {
    std::vector<f64> v(static_cast<std::size_t>(n));
    for (i64 i = 0; i < n; ++i) v[static_cast<std::size_t>(i)] = c.get_f64(i);
    return Column::from_f64(c.name, std::move(v));
  }
  if (to == Dtype::I64 && (c.dtype == Dtype::I32 || c.dtype == Dtype::Bool)) {
    std::vector<i64> v(static_cast<std::size_t>(n));
    for (i64 i = 0; i < n; ++i) v[static_cast<std::size_t>(i)] = c.get_i64(i);
    return Column::from_i64(c.name, std::move(v));
  }
  tbl_detail::fail(std::string("cannot convert column '") + c.name + "' from " + dtype_name(c.dtype) + " to " + dtype_name(to));
}

// Every column as text (what `as text` does); used by melt when value columns mix kinds.
inline Column column_as_text(const Column& c) {
  if (c.dtype == Dtype::Text) return c;
  TextColumnBuilder b(c.name, c.rows);
  std::string s;
  for (i64 i = 0; i < c.rows; ++i) { s.clear(); append_value_text(s, c, i); b.push(s); }
  return b.finish();
}

// The dtype two columns widen to when stacked, or nullopt if they are incompatible.
inline std::optional<Dtype> common_dtype(Dtype a, Dtype b) {
  using tbl_detail::is_int_like; using tbl_detail::is_float_like;
  if (a == b) return a;
  if (is_int_like(a) && is_int_like(b)) return Dtype::I64;
  if ((is_int_like(a) || is_float_like(a)) && (is_int_like(b) || is_float_like(b))) return Dtype::F64;
  return std::nullopt;
}

// Row-concatenates columns (widening as common_dtype says). The result is named after the first part.
inline Column concat_columns(const std::vector<const Column*>& parts) {
  if (parts.empty()) tbl_detail::fail("concat: no columns");
  Dtype d = parts[0]->dtype;
  for (const Column* p : parts) {
    auto cd = common_dtype(d, p->dtype);
    if (!cd) tbl_detail::fail(std::string("column '") + parts[0]->name + "' is " + dtype_name(parts[0]->dtype) + " in one table but " + dtype_name(p->dtype) + " in another");
    d = *cd;
  }
  std::vector<Column> cs;
  cs.reserve(parts.size());
  i64 total = 0;
  for (const Column* p : parts) { cs.push_back(cast_column(*p, d)); total += p->rows; }
  auto fixed = [&](auto tag) {
    using T = decltype(tag);
    std::vector<T> out(static_cast<std::size_t>(total));
    std::size_t pos = 0;
    for (const Column& c : cs) {
      if (c.rows) std::memcpy(out.data() + pos, c.data, static_cast<std::size_t>(c.rows) * sizeof(T));
      pos += static_cast<std::size_t>(c.rows);
    }
    return Column::owned_fixed<T>(parts[0]->name, d, std::move(out));
  };
  switch (d) {
    case Dtype::F64: return fixed(double{});
    case Dtype::F32: return fixed(float{});
    case Dtype::I64: case Dtype::Time: return fixed(std::int64_t{});
    case Dtype::I32: return fixed(std::int32_t{});
    case Dtype::Bool: return fixed(std::uint8_t{});
    case Dtype::Text: {
      std::size_t bytes = 0;
      for (const Column& c : cs) if (c.rows) bytes += static_cast<std::size_t>(c.offsets[c.rows] - c.offsets[0]);
      TextColumnBuilder b(parts[0]->name, total, bytes);
      for (const Column& c : cs) for (i64 i = 0; i < c.rows; ++i) b.push(c.get_text(i));
      return b.finish();
    }
  }
  tbl_detail::fail("internal: unknown dtype");
}

// Builds a column of the given dtype from computed values (for generated aggregation code).
// Numeric T converts to numeric dtypes; text dtype needs std::string / string_view values.
template <class T>
Column agg_to_column(std::string name, Dtype dtype, std::vector<T> values) {
  auto num = [&](auto tag) {
    using N = decltype(tag);
    std::vector<N> out(values.size());
    for (std::size_t i = 0; i < values.size(); ++i) out[i] = static_cast<N>(values[i]);
    return Column::owned_fixed<N>(std::move(name), dtype, std::move(out));
  };
  if constexpr (std::is_arithmetic_v<T>) {
    switch (dtype) {
      case Dtype::F64: return num(double{});
      case Dtype::F32: return num(float{});
      case Dtype::I64: case Dtype::Time: return num(std::int64_t{});
      case Dtype::I32: return num(std::int32_t{});
      case Dtype::Bool: {
        std::vector<std::uint8_t> out(values.size());
        for (std::size_t i = 0; i < values.size(); ++i) out[i] = values[i] != 0 ? 1 : 0;
        return Column::from_bool(std::move(name), std::move(out));
      }
      case Dtype::Text: break;
    }
    tbl_detail::fail("agg_to_column: cannot store numbers in a text column");
  } else if constexpr (std::is_convertible_v<const T&, std::string_view>) {
    if (dtype != Dtype::Text) tbl_detail::fail("agg_to_column: cannot store text in a non-text column");
    TextColumnBuilder b(std::move(name), static_cast<i64>(values.size()));
    for (const auto& v : values) b.push(std::string_view(v));
    return b.finish();
  } else {
    static_assert(std::is_arithmetic_v<T> || std::is_convertible_v<const T&, std::string_view>, "agg_to_column: unsupported value type");
  }
}

// =====================================================================================================
// Row selection
// =====================================================================================================

inline Table slice_table(const Table& t, i64 start, i64 count) {
  if (start < 0 || count < 0 || start + count > t.rows)
    tbl_detail::fail("slice: range " + std::to_string(start) + ".." + std::to_string(start + count) + " is outside table '" + t.name + "' (" + std::to_string(t.rows) + " rows)");
  Table o;
  o.name = t.name;
  o.rows = count;
  o.cols.reserve(t.cols.size());
  for (const Column& c : t.cols) o.cols.push_back(slice_column(c, start, count));
  return o;
}

// Rows in the given order (repeats allowed). A contiguous ascending run is returned as a view, not a copy.
inline Table take(const Table& t, std::span<const i64> rows) {
  tbl_detail::check_rows(rows, t.rows, false, "take", t.name);
  if (tbl_detail::is_contiguous_run(rows)) return slice_table(t, rows[0], static_cast<i64>(rows.size()));
  Table o;
  o.name = t.name;
  o.rows = static_cast<i64>(rows.size());
  o.cols.reserve(t.cols.size());
  for (const Column& c : t.cols) o.cols.push_back(tbl_detail::gather_col(c, rows.data(), o.rows));
  return o;
}

// Like take, but negative rows produce a row of null fill (NaN / 0 / "" / false). Used by joins.
inline Table take_nullable(const Table& t, std::span<const i64> rows) {
  tbl_detail::check_rows(rows, t.rows, true, "take", t.name);
  Table o;
  o.name = t.name;
  o.rows = static_cast<i64>(rows.size());
  for (const Column& c : t.cols) o.cols.push_back(tbl_detail::gather_col(c, rows.data(), o.rows));
  return o;
}

// Keeps rows where keep[i] != 0. keep.size() must equal t.rows.
inline Table filter_mask(const Table& t, std::span<const std::uint8_t> keep) {
  if (static_cast<i64>(keep.size()) != t.rows)
    tbl_detail::fail("where: condition has " + std::to_string(keep.size()) + " values but table '" + t.name + "' has " + std::to_string(t.rows) + " rows");
  std::size_t kept = 0;
  for (std::uint8_t k : keep) kept += (k != 0);
  if (kept == keep.size()) return t;
  std::vector<i64> rows;
  rows.reserve(kept);
  for (std::size_t i = 0; i < keep.size(); ++i) if (keep[i]) rows.push_back(static_cast<i64>(i));
  return take(t, rows);
}

// `t where <bool column>`.
inline Table filter_column(const Table& t, const Column& cond) {
  if (cond.dtype != Dtype::Bool) tbl_detail::fail(std::string("where: condition column '") + cond.name + "' is " + dtype_name(cond.dtype) + ", expected bool");
  return filter_mask(t, std::span<const std::uint8_t>(cond.ptr<std::uint8_t>(), static_cast<std::size_t>(cond.rows)));
}

// `t where <expr>` for generated code: pred(i) -> bool, called once per row in order.
template <class F>
Table filter_rows(const Table& t, F&& pred) {
  std::vector<std::uint8_t> keep(static_cast<std::size_t>(t.rows));
  for (i64 i = 0; i < t.rows; ++i) keep[static_cast<std::size_t>(i)] = pred(i) ? 1 : 0;
  return filter_mask(t, keep);
}

// `first n of t` / `last n of t`. n is clamped to the row count; negative n is an error.
inline Table head(const Table& t, i64 n) {
  if (n < 0) tbl_detail::fail("first: the number of rows cannot be negative (got " + std::to_string(n) + ")");
  return slice_table(t, 0, std::min(n, t.rows));
}
inline Table tail(const Table& t, i64 n) {
  if (n < 0) tbl_detail::fail("last: the number of rows cannot be negative (got " + std::to_string(n) + ")");
  const i64 m = std::min(n, t.rows);
  return slice_table(t, t.rows - m, m);
}

// =====================================================================================================
// Sorting
// =====================================================================================================

// Row order that sorts `t` by the keys (first key most significant). Stable.
inline std::vector<i64> sort_order(const Table& t, const std::vector<SortKey>& keys) {
  using namespace tbl_detail;
  if (keys.empty()) fail("sort: needs at least one column to sort by");
  const i64 n = t.rows;
  std::vector<const Column*> cols;
  bool any_text = false;
  for (const SortKey& k : keys) { cols.push_back(&t.at(k.column)); any_text |= cols.back()->is_text(); }
  std::vector<i64> order(static_cast<std::size_t>(n));
  if (n == 0) return order;
  if (!any_text) {
    // One stable radix pass per key, least significant key first.
    std::vector<KeyIdx> a, tmp;
    for (std::size_t kk = keys.size(); kk-- > 0;) {
      const bool first_pass = (kk == keys.size() - 1);
      a.resize(static_cast<std::size_t>(n));
      with_sort_keys(*cols[kk], keys[kk].desc, [&](auto get) {
        if (first_pass) for (i64 i = 0; i < n; ++i) a[static_cast<std::size_t>(i)] = {get(i), i};
        else for (i64 i = 0; i < n; ++i) { const i64 r = order[static_cast<std::size_t>(i)]; a[static_cast<std::size_t>(i)] = {get(r), r}; }
      });
      radix_sort_pairs(a, tmp);
      for (i64 i = 0; i < n; ++i) order[static_cast<std::size_t>(i)] = a[static_cast<std::size_t>(i)].idx;
    }
    return order;
  }
  struct KeyView { const Column* col; bool text; bool desc; std::vector<u64> keys; };
  std::vector<KeyView> views;
  views.reserve(keys.size());
  for (std::size_t k = 0; k < keys.size(); ++k) {
    KeyView v{cols[k], cols[k]->is_text(), keys[k].desc, std::vector<u64>(static_cast<std::size_t>(n))};
    if (v.text) {
      for (i64 i = 0; i < n; ++i) v.keys[static_cast<std::size_t>(i)] = text_prefix(cols[k]->get_text(i));
    } else {
      with_sort_keys(*cols[k], keys[k].desc, [&](auto get) { for (i64 i = 0; i < n; ++i) v.keys[static_cast<std::size_t>(i)] = get(i); });
    }
    views.push_back(std::move(v));
  }
  std::iota(order.begin(), order.end(), i64{0});
  std::sort(order.begin(), order.end(), [&](i64 a, i64 b) {
    for (const KeyView& v : views) {
      const u64 ka = v.keys[static_cast<std::size_t>(a)], kb = v.keys[static_cast<std::size_t>(b)];
      if (ka != kb) return (v.text && v.desc) ? ka > kb : ka < kb;
      if (v.text) {
        const int c = v.col->get_text(a).compare(v.col->get_text(b));
        if (c != 0) return v.desc ? c > 0 : c < 0;
      }
    }
    return a < b;  // stability
  });
  return order;
}

inline Table sort_by(const Table& t, const std::vector<SortKey>& keys) { return take(t, sort_order(t, keys)); }
inline Table sort_by(const Table& t, const std::string& column, bool desc = false) { return sort_by(t, std::vector<SortKey>{{column, desc}}); }

// =====================================================================================================
// Column operations
// =====================================================================================================

// Replaces columns that share a name, appends the rest (in order). Row counts must match the table.
inline Table with_columns(const Table& t, std::vector<Column> cols) {
  Table o = t;
  for (Column& c : cols) {
    if (!o.cols.empty() && c.rows != o.rows)
      tbl_detail::fail("with: column '" + c.name + "' has " + std::to_string(c.rows) + " rows but table '" + t.name + "' has " + std::to_string(o.rows));
    o.add(std::move(c));
  }
  return o;
}

inline Table select(const Table& t, const std::vector<std::string>& names) {
  Table o;
  o.name = t.name;
  o.rows = t.rows;
  for (const std::string& n : names) {
    if (o.has(n)) tbl_detail::fail("select: column '" + n + "' is listed twice");
    o.cols.push_back(t.at(n));
  }
  return o;
}

inline Table drop(const Table& t, const std::vector<std::string>& names) {
  for (const std::string& n : names) if (!t.has(n)) tbl_detail::fail("drop: no column named '" + n + "' in table '" + t.name + "'");
  Table o;
  o.name = t.name;
  o.rows = t.rows;
  for (const Column& c : t.cols)
    if (std::find(names.begin(), names.end(), c.name) == names.end()) o.cols.push_back(c);
  return o;
}

// `rename t: old to new, ...` applied simultaneously (so two columns can swap names).
inline Table rename(const Table& t, const std::vector<std::pair<std::string, std::string>>& renames) {
  Table o = t;
  for (const auto& [from, to] : renames) {
    (void)to;
    if (!t.has(from)) tbl_detail::fail("rename: no column named '" + from + "' in table '" + t.name + "'");
  }
  for (const auto& [from, to] : renames) o.cols[static_cast<std::size_t>(t.find(from))].name = to;
  for (std::size_t i = 0; i < o.cols.size(); ++i)
    for (std::size_t j = i + 1; j < o.cols.size(); ++j)
      if (o.cols[i].name == o.cols[j].name) tbl_detail::fail("rename: would create two columns named '" + o.cols[i].name + "'");
  return o;
}

// =====================================================================================================
// Aggregators (NaN-skipping, usable on a row-index list from group_by)
// =====================================================================================================

namespace tbl_detail {

inline void require_numeric(const Column& c, const char* what) {
  if (c.dtype == Dtype::Text) fail(std::string("cannot take the ") + what + " of text column '" + c.name + "'");
}

// Calls f(getter) with getter(row) -> double (NaN out of range) specialised on the column's dtype.
template <class F>
inline void visit_f64(const Column& c, F&& f) {
  const i64 n = c.rows;
  auto in = [n](i64 i) { return static_cast<u64>(i) < static_cast<u64>(n); };
  switch (c.dtype) {
    case Dtype::F64: { const double* p = c.ptr<double>(); f([=](i64 i) -> double { return in(i) ? p[i] : NaN; }); return; }
    case Dtype::F32: { const float* p = c.ptr<float>(); f([=](i64 i) -> double { return in(i) ? static_cast<double>(p[i]) : NaN; }); return; }
    case Dtype::I64: case Dtype::Time: { const std::int64_t* p = c.ptr<std::int64_t>(); f([=](i64 i) -> double { return in(i) ? static_cast<double>(p[i]) : NaN; }); return; }
    case Dtype::I32: { const std::int32_t* p = c.ptr<std::int32_t>(); f([=](i64 i) -> double { return in(i) ? static_cast<double>(p[i]) : NaN; }); return; }
    case Dtype::Bool: { const std::uint8_t* p = c.ptr<std::uint8_t>(); f([=](i64 i) -> double { return in(i) ? static_cast<double>(p[i]) : NaN; }); return; }
    case Dtype::Text: break;
  }
  fail("internal: visit_f64 on text column");
}

inline std::vector<f64> collect_valid(const Column& c, std::span<const i64> rows) {
  std::vector<f64> v;
  v.reserve(rows.size());
  visit_f64(c, [&](auto get) { for (i64 r : rows) { const f64 x = get(r); if (x == x) v.push_back(x); } });
  return v;
}

// Neumaier compensated sum of a vector (skips nothing; caller filtered NaN).
inline f64 sum_compensated(const std::vector<f64>& v) {
  f64 s = 0, comp = 0;
  for (f64 x : v) {
    const f64 t = s + x;
    if (!is_finite(t)) { s = t; continue; }
    if (std::fabs(s) >= std::fabs(x)) comp += (s - t) + x; else comp += (x - t) + s;
    s = t;
  }
  return s + comp;
}

// Linear-interpolated quantile (numpy default) of an ascending vector, p in [0, 1].
inline f64 quantile_sorted(const std::vector<f64>& v, f64 p) {
  if (v.empty() || p != p) return NaN;
  if (p <= 0) return v.front();
  if (p >= 1) return v.back();
  const f64 pos = p * static_cast<f64>(v.size() - 1);
  const std::size_t lo = static_cast<std::size_t>(pos);
  const f64 frac = pos - static_cast<f64>(lo);
  if (lo + 1 >= v.size()) return v.back();
  return v[lo] + (v[lo + 1] - v[lo]) * frac;
}

// Index (into the table) of the first min/max among non-missing values of `rows`, or -1 if none.
inline i64 arg_extreme(const Column& c, std::span<const i64> rows, bool want_max) {
  i64 best = -1;
  auto better = [&](auto x, auto y) { return want_max ? x > y : x < y; };
  const i64 n = c.rows;
  switch (c.dtype) {
    case Dtype::Text: {
      for (i64 r : rows) {
        if (static_cast<u64>(r) >= static_cast<u64>(n)) continue;
        if (best < 0) { best = r; continue; }
        const int cmp = c.get_text(r).compare(c.get_text(best));
        if (want_max ? cmp > 0 : cmp < 0) best = r;
      }
      return best;
    }
    case Dtype::I64: case Dtype::Time: case Dtype::I32: case Dtype::Bool: {
      for (i64 r : rows) {
        if (static_cast<u64>(r) >= static_cast<u64>(n)) continue;
        if (best < 0 || better(c.get_i64(r), c.get_i64(best))) best = r;
      }
      return best;
    }
    default: {
      visit_f64(c, [&](auto get) {
        f64 bv = 0;
        for (i64 r : rows) {
          const f64 x = get(r);
          if (x != x) continue;
          if (best < 0 || better(x, bv)) { best = r; bv = x; }
        }
      });
      return best;
    }
  }
}

}  // namespace tbl_detail

inline f64 agg_sum(const Column& c, std::span<const i64> rows) {
  tbl_detail::require_numeric(c, "sum");
  f64 out = 0;
  tbl_detail::visit_f64(c, [&](auto get) {
    f64 s = 0, comp = 0;
    for (i64 r : rows) {
      const f64 x = get(r);
      if (x != x) continue;
      const f64 t = s + x;
      if (!is_finite(t)) { s = t; continue; }
      if (std::fabs(s) >= std::fabs(x)) comp += (s - t) + x; else comp += (x - t) + s;
      s = t;
    }
    out = s + comp;
  });
  return out;
}
inline f64 agg_count(const Column& c, std::span<const i64> rows) {
  i64 n = 0;
  if (c.is_text()) { for (i64 r : rows) n += (static_cast<std::uint64_t>(r) < static_cast<std::uint64_t>(c.rows)); return static_cast<f64>(n); }
  tbl_detail::visit_f64(c, [&](auto get) { for (i64 r : rows) { const f64 x = get(r); n += (x == x); } });
  return static_cast<f64>(n);
}
inline f64 agg_mean(const Column& c, std::span<const i64> rows) {
  tbl_detail::require_numeric(c, "mean");
  const auto v = tbl_detail::collect_valid(c, rows);
  return v.empty() ? NaN : tbl_detail::sum_compensated(v) / static_cast<f64>(v.size());
}
inline f64 agg_min(const Column& c, std::span<const i64> rows) {
  const i64 r = tbl_detail::arg_extreme(c, rows, false);
  return r < 0 ? NaN : c.get_f64(r);
}
inline f64 agg_max(const Column& c, std::span<const i64> rows) {
  const i64 r = tbl_detail::arg_extreme(c, rows, true);
  return r < 0 ? NaN : c.get_f64(r);
}
// first / last are positional (not NaN-skipping): the value on the group's first / last row.
inline f64 agg_first(const Column& c, std::span<const i64> rows) { return rows.empty() ? NaN : c.get_f64(rows.front()); }
inline f64 agg_last(const Column& c, std::span<const i64> rows) { return rows.empty() ? NaN : c.get_f64(rows.back()); }
inline f64 agg_median(const Column& c, std::span<const i64> rows) {
  tbl_detail::require_numeric(c, "median");
  auto v = tbl_detail::collect_valid(c, rows);
  if (v.empty()) return NaN;
  const std::size_t mid = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid), v.end());
  const f64 hi = v[mid];
  if (v.size() % 2 == 1) return hi;
  const f64 lo = *std::max_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(mid));
  return (lo + hi) / 2.0;
}
// p in [0, 1], linear interpolation between order statistics.
inline f64 agg_percentile(const Column& c, std::span<const i64> rows, f64 p) {
  tbl_detail::require_numeric(c, "percentile");
  auto v = tbl_detail::collect_valid(c, rows);
  std::sort(v.begin(), v.end());
  return tbl_detail::quantile_sorted(v, p);
}
// Variance with `ddof` degrees of freedom removed (1 = sample, 0 = population). NaN if n <= ddof.
inline f64 agg_var(const Column& c, std::span<const i64> rows, int ddof = 1) {
  tbl_detail::require_numeric(c, "variance");
  const auto v = tbl_detail::collect_valid(c, rows);
  const f64 n = static_cast<f64>(v.size());
  if (n <= ddof || v.empty()) return NaN;
  const f64 m = tbl_detail::sum_compensated(v) / n;
  std::vector<f64> d(v.size());
  for (std::size_t i = 0; i < v.size(); ++i) d[i] = (v[i] - m) * (v[i] - m);
  return tbl_detail::sum_compensated(d) / (n - ddof);
}
inline f64 agg_std(const Column& c, std::span<const i64> rows, int ddof = 1) { return std::sqrt(agg_var(c, rows, ddof)); }
// Distinct non-missing values (text: distinct strings, "" included).
inline f64 agg_nunique(const Column& c, std::span<const i64> rows) {
  if (c.is_text()) {
    std::vector<std::string_view> v;
    v.reserve(rows.size());
    for (i64 r : rows) if (static_cast<std::uint64_t>(r) < static_cast<std::uint64_t>(c.rows)) v.push_back(c.get_text(r));
    std::sort(v.begin(), v.end());
    return static_cast<f64>(std::unique(v.begin(), v.end()) - v.begin());
  }
  if (c.dtype == Dtype::I64 || c.dtype == Dtype::Time || c.dtype == Dtype::I32 || c.dtype == Dtype::Bool) {
    std::vector<i64> v;
    v.reserve(rows.size());
    for (i64 r : rows) if (static_cast<std::uint64_t>(r) < static_cast<std::uint64_t>(c.rows)) v.push_back(c.get_i64(r));
    std::sort(v.begin(), v.end());
    return static_cast<f64>(std::unique(v.begin(), v.end()) - v.begin());
  }
  auto v = tbl_detail::collect_valid(c, rows);
  std::sort(v.begin(), v.end());
  return static_cast<f64>(std::unique(v.begin(), v.end()) - v.begin());
}
// Exact integer sum for int / int32 / bool columns; throws on overflow.
inline i64 agg_sum_i64(const Column& c, std::span<const i64> rows) {
  if (!(c.dtype == Dtype::I64 || c.dtype == Dtype::I32 || c.dtype == Dtype::Bool))
    tbl_detail::fail(std::string("exact integer sum needs an int column, '") + c.name + "' is " + dtype_name(c.dtype));
  i64 s = 0;
  for (i64 r : rows)
    if (__builtin_add_overflow(s, c.get_i64(r), &s)) tbl_detail::fail("integer overflow while summing column '" + c.name + "'");
  return s;
}
// Row index of the extreme value / the first / last row of a group, for building typed results (-1 = none).
inline i64 agg_arg_min(const Column& c, std::span<const i64> rows) { return tbl_detail::arg_extreme(c, rows, false); }
inline i64 agg_arg_max(const Column& c, std::span<const i64> rows) { return tbl_detail::arg_extreme(c, rows, true); }

// Aggregate by name (same names as AggSpec). `arg` is the percentile for "percentile".
namespace tbl_detail {
enum class AggFn { Count, Sum, Mean, Min, Max, First, Last, Median, Std, Var, Nunique, Percentile };
struct AggKind { AggFn fn; f64 arg; };
inline AggKind parse_agg(const std::string& name, f64 arg) {
  static const std::unordered_map<std::string, AggFn> table = {
      {"count", AggFn::Count}, {"n", AggFn::Count}, {"sum", AggFn::Sum}, {"total", AggFn::Sum}, {"mean", AggFn::Mean}, {"avg", AggFn::Mean},
      {"average", AggFn::Mean}, {"min", AggFn::Min}, {"max", AggFn::Max}, {"first", AggFn::First}, {"last", AggFn::Last},
      {"median", AggFn::Median}, {"std", AggFn::Std}, {"stdev", AggFn::Std}, {"stddev", AggFn::Std}, {"var", AggFn::Var},
      {"variance", AggFn::Var}, {"nunique", AggFn::Nunique}, {"unique", AggFn::Nunique}, {"percentile", AggFn::Percentile},
      {"quantile", AggFn::Percentile}};
  auto it = table.find(name);
  if (it != table.end()) return {it->second, arg};
  if (name.size() >= 2 && name[0] == 'p' && std::isdigit(static_cast<unsigned char>(name[1]))) {
    char* end = nullptr;
    const f64 v = std::strtod(name.c_str() + 1, &end);
    if (end && *end == 0 && v >= 0 && v <= 100) return {AggFn::Percentile, v / 100.0};
  }
  fail("unknown aggregate '" + name + "' (known: count, sum, mean, min, max, first, last, median, std, var, nunique, percentile, p0..p100)");
}
}  // namespace tbl_detail

inline f64 agg_by_name(const std::string& fn, const Column& c, std::span<const i64> rows, f64 arg = NaN) {
  using tbl_detail::AggFn;
  const auto k = tbl_detail::parse_agg(fn, arg);
  switch (k.fn) {
    case AggFn::Count: return agg_count(c, rows);
    case AggFn::Sum: return agg_sum(c, rows);
    case AggFn::Mean: return agg_mean(c, rows);
    case AggFn::Min: return agg_min(c, rows);
    case AggFn::Max: return agg_max(c, rows);
    case AggFn::First: return agg_first(c, rows);
    case AggFn::Last: return agg_last(c, rows);
    case AggFn::Median: return agg_median(c, rows);
    case AggFn::Std: return agg_std(c, rows);
    case AggFn::Var: return agg_var(c, rows);
    case AggFn::Nunique: return agg_nunique(c, rows);
    case AggFn::Percentile: return agg_percentile(c, rows, k.arg);
  }
  return NaN;
}

// =====================================================================================================
// Grouping
// =====================================================================================================

// Dense group id per row plus one representative (first) row per group, in order of first appearance.
struct GroupIds {
  std::vector<i64> gid;
  std::vector<i64> reps;
};

inline GroupIds compute_group_ids(const std::vector<const Column*>& cols, i64 n) {
  using namespace tbl_detail;
  GroupIds g;
  g.gid.resize(static_cast<std::size_t>(n));
  GroupHash ht;
  if (cols.size() == 1) {
    const Column& c = *cols[0];
    for (i64 i = 0; i < n; ++i)
      g.gid[static_cast<std::size_t>(i)] = ht.find_or_add(hash_cell(c, i), i, [&](i64 a, i64 b) { return cell_eq(c, a, b); });
  } else {
    for (i64 i = 0; i < n; ++i)
      g.gid[static_cast<std::size_t>(i)] = ht.find_or_add(row_hash(cols, i), i, [&](i64 a, i64 b) { return row_eq(cols, a, b); });
  }
  g.reps = std::move(ht.reps);
  return g;
}

// Groups stored flat: group g owns rows[offsets[g] .. offsets[g+1]) in ascending row order.
struct FlatGroups {
  Table keys;                  // one row per group, the key columns
  std::vector<i64> offsets;    // count()+1 entries
  std::vector<i64> rows;
  i64 count() const { return static_cast<i64>(offsets.size()) - 1; }
  std::span<const i64> group(i64 g) const {
    return std::span<const i64>(rows.data() + offsets[static_cast<std::size_t>(g)],
                                static_cast<std::size_t>(offsets[static_cast<std::size_t>(g) + 1] - offsets[static_cast<std::size_t>(g)]));
  }
};

// Hash grouping on one or more key columns (any dtype; NaN keys form one group; -0.0 == 0.0).
// With no key columns there is exactly one group holding every row (even when the table is empty).
inline FlatGroups group_flat(const Table& t, const std::vector<std::string>& key_columns, GroupOrder order = GroupOrder::Sorted) {
  using namespace tbl_detail;
  FlatGroups fg;
  fg.keys.name = t.name;
  const i64 n = t.rows;
  if (key_columns.empty()) {
    fg.keys.rows = 1;
    fg.offsets = {0, n};
    fg.rows.resize(static_cast<std::size_t>(n));
    std::iota(fg.rows.begin(), fg.rows.end(), i64{0});
    return fg;
  }
  std::vector<const Column*> cols;
  for (const std::string& k : key_columns) {
    for (const Column* c : cols) if (c->name == k) fail("group by: column '" + k + "' is listed twice");
    cols.push_back(&t.at(k));
  }
  GroupIds g = compute_group_ids(cols, n);
  const std::size_t ng = g.reps.size();
  if (order == GroupOrder::Sorted && ng > 1) {
    const std::vector<i64> ord = sorted_group_order(cols, g.reps);
    std::vector<i64> rank(ng), reps2(ng);
    for (std::size_t r = 0; r < ng; ++r) { rank[static_cast<std::size_t>(ord[r])] = static_cast<i64>(r); reps2[r] = g.reps[static_cast<std::size_t>(ord[r])]; }
    for (auto& id : g.gid) id = rank[static_cast<std::size_t>(id)];
    g.reps = std::move(reps2);
  }
  fg.offsets.assign(ng + 1, 0);
  for (i64 id : g.gid) ++fg.offsets[static_cast<std::size_t>(id) + 1];
  for (std::size_t i = 0; i < ng; ++i) fg.offsets[i + 1] += fg.offsets[i];
  std::vector<i64> pos(fg.offsets.begin(), fg.offsets.end() - 1);
  fg.rows.resize(static_cast<std::size_t>(n));
  for (i64 i = 0; i < n; ++i) fg.rows[static_cast<std::size_t>(pos[static_cast<std::size_t>(g.gid[static_cast<std::size_t>(i)])]++)] = i;
  fg.keys.rows = static_cast<i64>(ng);
  for (const Column* c : cols) fg.keys.cols.push_back(gather_col(*c, g.reps.data(), static_cast<i64>(ng)));
  return fg;
}

// Convenience form for generated code: `rows[g]` is the row-index list of group g (ascending).
struct Groups {
  Table keys;
  std::vector<std::vector<i64>> rows;
};

inline Groups group_by(const Table& t, const std::vector<std::string>& key_columns, GroupOrder order = GroupOrder::Sorted) {
  FlatGroups f = group_flat(t, key_columns, order);
  Groups g;
  g.keys = std::move(f.keys);
  const i64 ng = f.count();
  g.rows.reserve(static_cast<std::size_t>(ng));
  for (i64 i = 0; i < ng; ++i) { auto s = f.group(i); g.rows.emplace_back(s.begin(), s.end()); }
  return g;
}

// `summarize t by keys: out = fn(col), ...` for the built-in aggregates. Result: key columns, then one column
// per spec. Result dtypes: count/nunique -> int; sum -> int for int/bool input (exact, overflow throws),
// float otherwise; mean/median/std/var/percentile -> float; min/max/first/last keep the input dtype (text
// included). Groups with no non-missing values give NaN / 0 / "".
inline Table summarize_builtin(const Table& t, const std::vector<std::string>& keys, const std::vector<AggSpec>& specs, GroupOrder order = GroupOrder::Sorted) {
  using namespace tbl_detail;
  const FlatGroups g = group_flat(t, keys, order);
  const i64 ng = g.count();
  Table out;
  out.name = t.name;
  out.rows = ng;
  for (const Column& c : g.keys.cols) out.cols.push_back(c);
  for (const AggSpec& s : specs) {
    if (out.has(s.out_name)) fail("summarize: result column '" + s.out_name + "' is defined twice");
    const AggKind kind = parse_agg(s.fn_name, s.arg);
    const bool no_col = s.in_column.empty() || s.in_column == "*";
    if (no_col && kind.fn != AggFn::Count) fail("summarize: '" + s.fn_name + "' needs a column, e.g. " + s.fn_name + "(price)");
    std::vector<f64> fv;
    std::vector<i64> iv;
    Column col;
    switch (kind.fn) {
      case AggFn::Count: {
        iv.resize(static_cast<std::size_t>(ng));
        const Column* c = no_col ? nullptr : &t.at(s.in_column);
        for (i64 i = 0; i < ng; ++i) iv[static_cast<std::size_t>(i)] = c ? static_cast<i64>(agg_count(*c, g.group(i))) : static_cast<i64>(g.group(i).size());
        col = Column::from_i64(s.out_name, std::move(iv));
        break;
      }
      case AggFn::Nunique: {
        const Column& c = t.at(s.in_column);
        iv.resize(static_cast<std::size_t>(ng));
        for (i64 i = 0; i < ng; ++i) iv[static_cast<std::size_t>(i)] = static_cast<i64>(agg_nunique(c, g.group(i)));
        col = Column::from_i64(s.out_name, std::move(iv));
        break;
      }
      case AggFn::Sum: {
        const Column& c = t.at(s.in_column);
        if (c.dtype == Dtype::I64 || c.dtype == Dtype::I32 || c.dtype == Dtype::Bool) {
          iv.resize(static_cast<std::size_t>(ng));
          for (i64 i = 0; i < ng; ++i) iv[static_cast<std::size_t>(i)] = agg_sum_i64(c, g.group(i));
          col = Column::from_i64(s.out_name, std::move(iv));
        } else {
          if (c.dtype == Dtype::Time) fail("summarize: cannot sum time column '" + c.name + "'");
          fv.resize(static_cast<std::size_t>(ng));
          for (i64 i = 0; i < ng; ++i) fv[static_cast<std::size_t>(i)] = agg_sum(c, g.group(i));
          col = Column::from_f64(s.out_name, std::move(fv));
        }
        break;
      }
      case AggFn::Mean: case AggFn::Median: case AggFn::Std: case AggFn::Var: case AggFn::Percentile: {
        const Column& c = t.at(s.in_column);
        if (c.dtype == Dtype::Text || c.dtype == Dtype::Time) fail("summarize: cannot take '" + s.fn_name + "' of " + dtype_name(c.dtype) + " column '" + c.name + "'");
        fv.resize(static_cast<std::size_t>(ng));
        for (i64 i = 0; i < ng; ++i) {
          const auto rows = g.group(i);
          f64 v = NaN;
          switch (kind.fn) {
            case AggFn::Mean: v = agg_mean(c, rows); break;
            case AggFn::Median: v = agg_median(c, rows); break;
            case AggFn::Std: v = agg_std(c, rows); break;
            case AggFn::Var: v = agg_var(c, rows); break;
            default: v = agg_percentile(c, rows, kind.arg); break;
          }
          fv[static_cast<std::size_t>(i)] = v;
        }
        col = Column::from_f64(s.out_name, std::move(fv));
        break;
      }
      case AggFn::Min: case AggFn::Max: case AggFn::First: case AggFn::Last: {
        const Column& c = t.at(s.in_column);
        iv.resize(static_cast<std::size_t>(ng));
        for (i64 i = 0; i < ng; ++i) {
          const auto rows = g.group(i);
          i64 r = -1;
          if (kind.fn == AggFn::Min) r = agg_arg_min(c, rows);
          else if (kind.fn == AggFn::Max) r = agg_arg_max(c, rows);
          else if (!rows.empty()) r = kind.fn == AggFn::First ? rows.front() : rows.back();
          iv[static_cast<std::size_t>(i)] = r;
        }
        col = renamed(gather_col(c, iv.data(), ng), s.out_name);
        break;
      }
    }
    out.cols.push_back(std::move(col));
  }
  return out;
}

// =====================================================================================================
// Joins and stacking
// =====================================================================================================

namespace tbl_detail {

enum class KeyClass { Int, Float, Text, Bool, Time };

inline KeyClass key_class_of(Dtype d) {
  switch (d) {
    case Dtype::I64: case Dtype::I32: return KeyClass::Int;
    case Dtype::F64: case Dtype::F32: return KeyClass::Float;
    case Dtype::Text: return KeyClass::Text;
    case Dtype::Bool: return KeyClass::Bool;
    case Dtype::Time: return KeyClass::Time;
  }
  return KeyClass::Int;
}

struct JoinKey {
  const Column* a;
  const Column* b;
  KeyClass kind;
};

// exact int == double (no rounding of the int)
inline bool int_eq_f64(i64 i, double d) {
  if (d != d || d < -9.3e18 || d > 9.3e18) return false;
  const i64 di = static_cast<i64>(d);
  return di == i && static_cast<double>(di) == d;
}

inline bool join_key_eq(const JoinKey& k, i64 ra, i64 rb) {
  switch (k.kind) {
    case KeyClass::Text: return k.a->get_text(ra) == k.b->get_text(rb);
    case KeyClass::Int: case KeyClass::Bool: case KeyClass::Time: return k.a->get_i64(ra) == k.b->get_i64(rb);
    case KeyClass::Float: {
      const bool ai = is_int_like(k.a->dtype), bi = is_int_like(k.b->dtype);
      if (ai && !bi) return int_eq_f64(k.a->get_i64(ra), k.b->get_f64(rb));
      if (!ai && bi) return int_eq_f64(k.b->get_i64(rb), k.a->get_f64(ra));
      return k.a->get_f64(ra) == k.b->get_f64(rb);
    }
  }
  return false;
}

inline bool key_missing(const Column& c, i64 r) { return is_float_like(c.dtype) && c.get_f64(r) != c.get_f64(r); }

inline u64 hash_keys(const std::vector<const Column*>& cols, i64 r) { return row_hash(cols, r); }

inline std::size_t next_pow2(std::size_t n) {
  std::size_t p = 16;
  while (p < n) p <<= 1;
  return p;
}

inline std::string unique_name(const Table& t, std::string base, const std::string& suffix) {
  while (t.has(base)) base += suffix;
  return base;
}

// Output column picking from `a` where fa >= 0, else from `b` (where fb >= 0), else the null fill.
inline Column gather_either(const Column& a, const Column& b, const std::vector<i64>& fa, const std::vector<i64>& fb) {
  const i64 m = static_cast<i64>(fa.size());
  auto fixed = [&](auto tag) {
    using T = decltype(tag);
    const T* pa = a.ptr<T>();
    const T* pb = b.ptr<T>();
    T fill{};
    if constexpr (std::is_floating_point_v<T>) fill = std::numeric_limits<T>::quiet_NaN();
    std::vector<T> out(static_cast<std::size_t>(m));
    for (i64 k = 0; k < m; ++k) {
      const std::size_t kk = static_cast<std::size_t>(k);
      out[kk] = fa[kk] >= 0 ? pa[fa[kk]] : (fb[kk] >= 0 ? pb[fb[kk]] : fill);
    }
    return Column::owned_fixed<T>(a.name, a.dtype, std::move(out));
  };
  switch (a.dtype) {
    case Dtype::F64: return fixed(double{});
    case Dtype::F32: return fixed(float{});
    case Dtype::I64: case Dtype::Time: return fixed(std::int64_t{});
    case Dtype::I32: return fixed(std::int32_t{});
    case Dtype::Bool: return fixed(std::uint8_t{});
    case Dtype::Text: {
      TextColumnBuilder tb(a.name, m);
      for (i64 k = 0; k < m; ++k) {
        const std::size_t kk = static_cast<std::size_t>(k);
        tb.push(fa[kk] >= 0 ? a.get_text(fa[kk]) : (fb[kk] >= 0 ? b.get_text(fb[kk]) : std::string_view{}));
      }
      return tb.finish();
    }
  }
  fail("internal: unknown dtype");
}

}  // namespace tbl_detail

// Hash join. Same-named key columns (`on`) or different names (left_on / right_on, output uses the left
// names). Key dtypes must be compatible: int with int/float (exact equality), float with float, text, time,
// bool. NaN keys never match (like SQL null); empty-string text keys do match each other.
//
// Output: all left columns (key columns in place), then the right non-key columns. A right column whose name
// is already taken gets "_right" appended. Row order follows the left table: for each left row its matches in
// right-table order; for Right/Outer joins, right rows that matched nothing are appended at the end in right
// order. Unmatched sides are filled with NaN (float), 0 (int, time), "" (text), false (bool); the key columns
// of right-only rows carry the right table's key values. The hash table is built on the smaller side.
inline Table join_tables(const Table& a, const Table& b, const std::vector<std::string>& left_on, const std::vector<std::string>& right_on, JoinKind kind) {
  using namespace tbl_detail;
  if (left_on.empty() || left_on.size() != right_on.size()) fail("join: needs at least one key column, the same number on both sides");
  std::vector<JoinKey> jk;
  std::vector<const Column*> acols, bcols;
  for (std::size_t i = 0; i < left_on.size(); ++i) {
    for (std::size_t j = 0; j < i; ++j) if (left_on[j] == left_on[i]) fail("join: key column '" + left_on[i] + "' is listed twice");
    if (!a.has(left_on[i])) fail("join: left table '" + a.name + "' has no column '" + left_on[i] + "'");
    if (!b.has(right_on[i])) fail("join: right table '" + b.name + "' has no column '" + right_on[i] + "'");
    const Column& ca = a.at(left_on[i]);
    const Column& cb = b.at(right_on[i]);
    const KeyClass ka = key_class_of(ca.dtype), kb = key_class_of(cb.dtype);
    KeyClass kc;
    if (ka == kb) kc = ka;
    else if ((ka == KeyClass::Int && kb == KeyClass::Float) || (ka == KeyClass::Float && kb == KeyClass::Int)) kc = KeyClass::Float;
    else fail(std::string("join: key '") + left_on[i] + "' is " + dtype_name(ca.dtype) + " in the left table but '" + right_on[i] + "' is " + dtype_name(cb.dtype) + " in the right table");
    jk.push_back({&ca, &cb, kc});
    acols.push_back(&ca);
    bcols.push_back(&cb);
  }
  const i64 na = a.rows, nb = b.rows;
  const bool keep_left = kind == JoinKind::Left || kind == JoinKind::Outer;
  const bool keep_right = kind == JoinKind::Right || kind == JoinKind::Outer;
  auto keys_eq = [&](i64 ra, i64 rb) { for (const JoinKey& k : jk) if (!join_key_eq(k, ra, rb)) return false; return true; };
  auto any_missing = [&](const std::vector<const Column*>& cols, i64 r) { for (const Column* c : cols) if (key_missing(*c, r)) return true; return false; };

  std::vector<i64> fa, fb;  // final row pairs (-1 = no row on that side)
  const bool build_on_b = nb <= na;
  if (build_on_b) {
    const std::size_t sz = next_pow2(static_cast<std::size_t>(nb));
    std::vector<i64> head(sz, -1), nxt(static_cast<std::size_t>(nb), -1);
    const u64 mask = sz - 1;
    for (i64 r = nb - 1; r >= 0; --r) {
      if (any_missing(bcols, r)) continue;
      const u64 pos = hash_keys(bcols, r) & mask;
      nxt[static_cast<std::size_t>(r)] = head[pos];
      head[pos] = r;
    }
    std::vector<std::uint8_t> b_hit;
    if (keep_right) b_hit.assign(static_cast<std::size_t>(nb), 0);
    fa.reserve(static_cast<std::size_t>(std::min<i64>(na, i64{1} << 28)));
    fb.reserve(fa.capacity());
    for (i64 i = 0; i < na; ++i) {
      bool matched = false;
      if (!any_missing(acols, i)) {
        for (i64 r = head[hash_keys(acols, i) & mask]; r >= 0; r = nxt[static_cast<std::size_t>(r)]) {
          if (!keys_eq(i, r)) continue;
          matched = true;
          fa.push_back(i); fb.push_back(r);
          if (keep_right) b_hit[static_cast<std::size_t>(r)] = 1;
        }
      }
      if (!matched && keep_left) { fa.push_back(i); fb.push_back(-1); }
    }
    if (keep_right) for (i64 r = 0; r < nb; ++r) if (!b_hit[static_cast<std::size_t>(r)]) { fa.push_back(-1); fb.push_back(r); }
  } else {
    // Build on the (smaller) left side, probe with right rows, then restore left order with a counting sort.
    const std::size_t sz = next_pow2(static_cast<std::size_t>(na));
    std::vector<i64> head(sz, -1), nxt(static_cast<std::size_t>(na), -1);
    const u64 mask = sz - 1;
    for (i64 r = na - 1; r >= 0; --r) {
      if (any_missing(acols, r)) continue;
      const u64 pos = hash_keys(acols, r) & mask;
      nxt[static_cast<std::size_t>(r)] = head[pos];
      head[pos] = r;
    }
    std::vector<i64> pa, pb, unmatched_b;
    pa.reserve(static_cast<std::size_t>(std::min<i64>(nb, i64{1} << 28)));
    pb.reserve(pa.capacity());
    std::vector<std::uint8_t> a_hit(static_cast<std::size_t>(na), 0);
    for (i64 j = 0; j < nb; ++j) {
      bool matched = false;
      if (!any_missing(bcols, j)) {
        for (i64 r = head[hash_keys(bcols, j) & mask]; r >= 0; r = nxt[static_cast<std::size_t>(r)]) {
          if (!keys_eq(r, j)) continue;
          matched = true;
          pa.push_back(r); pb.push_back(j);
          a_hit[static_cast<std::size_t>(r)] = 1;
        }
      }
      if (!matched && keep_right) unmatched_b.push_back(j);
    }
    std::vector<i64> start(static_cast<std::size_t>(na) + 1, 0);
    for (i64 r : pa) ++start[static_cast<std::size_t>(r) + 1];
    if (keep_left) for (i64 r = 0; r < na; ++r) if (!a_hit[static_cast<std::size_t>(r)]) start[static_cast<std::size_t>(r) + 1] = 1;
    for (std::size_t i = 0; i < static_cast<std::size_t>(na); ++i) start[i + 1] += start[i];
    const std::size_t total = static_cast<std::size_t>(start[static_cast<std::size_t>(na)]);
    fa.resize(total + unmatched_b.size());
    fb.resize(fa.size());
    std::vector<i64> pos(start.begin(), start.end() - 1);
    for (std::size_t k = 0; k < pa.size(); ++k) {
      const std::size_t p = static_cast<std::size_t>(pos[static_cast<std::size_t>(pa[k])]++);
      fa[p] = pa[k]; fb[p] = pb[k];
    }
    if (keep_left) for (i64 r = 0; r < na; ++r) if (!a_hit[static_cast<std::size_t>(r)]) { const std::size_t p = static_cast<std::size_t>(start[static_cast<std::size_t>(r)]); fa[p] = r; fb[p] = -1; }
    for (std::size_t k = 0; k < unmatched_b.size(); ++k) { fa[total + k] = -1; fb[total + k] = unmatched_b[k]; }
  }
  const i64 m = static_cast<i64>(fa.size());
  const bool has_right_only = keep_right && std::any_of(fa.begin(), fa.end(), [](i64 v) { return v < 0; });

  Table out;
  out.name = a.name;
  out.rows = m;
  for (const Column& ca : a.cols) {
    auto it = std::find(left_on.begin(), left_on.end(), ca.name);
    if (it != left_on.end() && has_right_only) {
      const Column& cb = b.at(right_on[static_cast<std::size_t>(it - left_on.begin())]);
      auto cd = common_dtype(ca.dtype, cb.dtype);
      const Dtype d = cd ? *cd : ca.dtype;
      out.cols.push_back(gather_either(cast_column(ca, d), cast_column(cb, d), fa, fb));
    } else {
      out.cols.push_back(gather_col(ca, fa.data(), m));
    }
  }
  for (const Column& cb : b.cols) {
    if (std::find(right_on.begin(), right_on.end(), cb.name) != right_on.end()) continue;
    Column g = gather_col(cb, fb.data(), m);
    g.name = unique_name(out, cb.name, "_right");
    out.cols.push_back(std::move(g));
  }
  return out;
}

inline Table join_tables(const Table& a, const Table& b, const std::vector<std::string>& on, JoinKind kind) {
  return join_tables(a, b, on, on, kind);
}

// Row concatenation of any number of tables. Columns are matched by name; the result uses the first table's
// column order. Every table must have exactly the same column names; int widens to float, int32 to int.
inline Table stack_all(const std::vector<const Table*>& tables) {
  if (tables.empty()) tbl_detail::fail("stack: needs at least one table");
  const Table& first = *tables[0];
  Table out;
  out.name = first.name;
  for (std::size_t k = 1; k < tables.size(); ++k) {
    const Table& t = *tables[k];
    for (const Column& c : first.cols)
      if (!t.has(c.name)) tbl_detail::fail("stack: column '" + c.name + "' is missing from table '" + t.name + "'");
    for (const Column& c : t.cols)
      if (!first.has(c.name)) tbl_detail::fail("stack: column '" + c.name + "' of table '" + t.name + "' is missing from table '" + first.name + "'");
  }
  for (const Table* t : tables) out.rows += t->rows;
  for (const Column& c : first.cols) {
    std::vector<const Column*> parts;
    for (const Table* t : tables) parts.push_back(&t->at(c.name));
    Column cc;
    try { cc = concat_columns(parts); }
    catch (const std::runtime_error& e) { tbl_detail::fail(std::string("stack: ") + e.what()); }
    out.cols.push_back(std::move(cc));
  }
  return out;
}

inline Table stack_tables(const Table& a, const Table& b) { return stack_all({&a, &b}); }

// =====================================================================================================
// Describe, uniques, sampling, reshaping, missing values
// =====================================================================================================

// Row-per-statistic summary: a `stat` text column (count, mean, std, min, 25%, 50%, 75%, max, nunique,
// nulls) and one float column per input column. count = non-missing values, nulls = missing values.
// Text and time columns only fill count / nunique / nulls (other cells are NaN); bool columns summarise
// as 0/1. std is the sample standard deviation.
inline Table describe(const Table& t) {
  using namespace tbl_detail;
  static const char* stats[] = {"count", "mean", "std", "min", "25%", "50%", "75%", "max", "nunique", "nulls"};
  constexpr std::size_t NS = 10;
  Table out;
  out.name = t.name;
  out.rows = static_cast<i64>(NS);
  out.cols.push_back(make_text_column("stat", std::vector<std::string>(stats, stats + NS)));
  std::vector<i64> all(static_cast<std::size_t>(t.rows));
  std::iota(all.begin(), all.end(), i64{0});
  for (const Column& c : t.cols) {
    std::vector<f64> v(NS, NaN);
    if (c.dtype == Dtype::Text) {
      i64 empty = 0;
      for (i64 i = 0; i < t.rows; ++i) empty += c.get_text(i).empty();
      v[0] = static_cast<f64>(t.rows - empty);
      v[9] = static_cast<f64>(empty);
      std::vector<std::string_view> sv;
      for (i64 i = 0; i < t.rows; ++i) if (!c.get_text(i).empty()) sv.push_back(c.get_text(i));
      std::sort(sv.begin(), sv.end());
      v[8] = static_cast<f64>(std::unique(sv.begin(), sv.end()) - sv.begin());
    } else if (c.dtype == Dtype::Time) {
      v[0] = static_cast<f64>(t.rows);
      v[8] = agg_nunique(c, all);
      v[9] = 0;
    } else {
      auto x = collect_valid(c, all);
      std::sort(x.begin(), x.end());
      const f64 n = static_cast<f64>(x.size());
      v[0] = n;
      v[9] = static_cast<f64>(t.rows) - n;
      if (!x.empty()) {
        v[1] = sum_compensated(x) / n;
        if (x.size() > 1) {
          std::vector<f64> d(x.size());
          for (std::size_t i = 0; i < x.size(); ++i) d[i] = (x[i] - v[1]) * (x[i] - v[1]);
          v[2] = std::sqrt(sum_compensated(d) / (n - 1));
        }
        v[3] = x.front(); v[4] = quantile_sorted(x, 0.25); v[5] = quantile_sorted(x, 0.5);
        v[6] = quantile_sorted(x, 0.75); v[7] = x.back();
        v[8] = static_cast<f64>(std::unique(x.begin(), x.end()) - x.begin());
      } else {
        v[8] = 0;
      }
    }
    std::string name = c.name;
    while (out.has(name)) name += "_";
    out.cols.push_back(Column::from_f64(std::move(name), std::move(v)));
  }
  return out;
}

// Distinct values in order of first appearance (NaN once).
inline Column unique_values(const Column& c) {
  std::vector<const Column*> cols{&c};
  const GroupIds g = compute_group_ids(cols, c.rows);
  return take_column(c, g.reps);
}

// Distinct rows in order of first appearance.
inline Table distinct(const Table& t) {
  if (t.cols.empty()) return t;
  std::vector<const Column*> cols;
  for (const Column& c : t.cols) cols.push_back(&c);
  const GroupIds g = compute_group_ids(cols, t.rows);
  return take(t, g.reps);
}

// Two-column table (`value`, `count`) of how often each distinct value occurs, most frequent first (ties in
// order of first appearance).
inline Table value_counts(const Column& c) {
  std::vector<const Column*> cols{&c};
  const GroupIds g = compute_group_ids(cols, c.rows);
  const std::size_t ng = g.reps.size();
  std::vector<i64> cnt(ng, 0);
  for (i64 id : g.gid) ++cnt[static_cast<std::size_t>(id)];
  std::vector<i64> ord(ng);
  std::iota(ord.begin(), ord.end(), i64{0});
  std::stable_sort(ord.begin(), ord.end(), [&](i64 x, i64 y) { return cnt[static_cast<std::size_t>(x)] > cnt[static_cast<std::size_t>(y)]; });
  std::vector<i64> rows(ng), counts(ng);
  for (std::size_t i = 0; i < ng; ++i) { rows[i] = g.reps[static_cast<std::size_t>(ord[i])]; counts[i] = cnt[static_cast<std::size_t>(ord[i])]; }
  Table out;
  out.rows = static_cast<i64>(ng);
  out.cols.push_back(renamed(take_column(c, rows), "value"));
  out.cols.push_back(Column::from_i64("count", std::move(counts)));
  return out;
}

// Random subset of `n` rows (without replacement), reproducible for a given seed, returned in original row
// order. n is clamped to the row count.
inline Table sample_rows(const Table& t, i64 n, std::uint64_t seed) {
  if (n < 0) tbl_detail::fail("sample: the number of rows cannot be negative (got " + std::to_string(n) + ")");
  i64 need = std::min(n, t.rows);
  std::uint64_t state = seed;
  auto next = [&state]() {  // splitmix64
    state += 0x9E3779B97F4A7C15ull;
    std::uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
  };
  std::vector<i64> rows;
  rows.reserve(static_cast<std::size_t>(need));
  i64 remaining = t.rows;
  for (i64 i = 0; i < t.rows && need > 0; ++i, --remaining) {
    const f64 u = static_cast<f64>(next() >> 11) * (1.0 / 9007199254740992.0);
    if (u * static_cast<f64>(remaining) < static_cast<f64>(need)) { rows.push_back(i); --need; }
  }
  return take(t, rows);
}

// Wide table: one row per distinct `index` key (sorted), one float column per distinct value of `columns`
// (sorted, named by the value's text), cells = agg(values) over the matching rows. Empty cells are NaN
// (count and nunique give 0).
inline Table pivot(const Table& t, const std::vector<std::string>& index, const std::string& columns, const std::string& values, const std::string& agg = "sum") {
  using namespace tbl_detail;
  if (index.empty()) fail("pivot: needs at least one index column");
  std::vector<const Column*> icols;
  for (const std::string& n : index) icols.push_back(&t.at(n));
  const Column& ccol = t.at(columns);
  const Column& vcol = t.at(values);
  const AggKind kind = parse_agg(agg, NaN);
  const f64 empty_cell = (kind.fn == AggFn::Count || kind.fn == AggFn::Nunique) ? 0.0 : NaN;
  const GroupIds gi = compute_group_ids(icols, t.rows);
  const GroupIds gc = compute_group_ids({&ccol}, t.rows);
  const std::vector<i64> oi = sorted_group_order(icols, gi.reps);
  const std::vector<i64> oc = sorted_group_order({&ccol}, gc.reps);
  std::vector<i64> rank_i(oi.size()), rank_c(oc.size());
  for (std::size_t r = 0; r < oi.size(); ++r) rank_i[static_cast<std::size_t>(oi[r])] = static_cast<i64>(r);
  for (std::size_t r = 0; r < oc.size(); ++r) rank_c[static_cast<std::size_t>(oc[r])] = static_cast<i64>(r);
  const std::size_t ni = oi.size(), nc = oc.size();
  std::unordered_map<u64, std::vector<i64>> cells;
  for (i64 r = 0; r < t.rows; ++r) {
    const u64 key = static_cast<u64>(rank_i[static_cast<std::size_t>(gi.gid[static_cast<std::size_t>(r)])]) * nc + static_cast<u64>(rank_c[static_cast<std::size_t>(gc.gid[static_cast<std::size_t>(r)])]);
    cells[key].push_back(r);
  }
  std::vector<std::vector<f64>> vals(nc, std::vector<f64>(ni, empty_cell));
  for (const auto& [key, rows] : cells) vals[key % nc][key / nc] = agg_by_name(agg, vcol, rows, kind.arg);
  Table out;
  out.name = t.name;
  out.rows = static_cast<i64>(ni);
  std::vector<i64> irep(ni);
  for (std::size_t r = 0; r < ni; ++r) irep[r] = gi.reps[static_cast<std::size_t>(oi[r])];
  for (const Column* c : icols) out.cols.push_back(take_column(*c, irep));
  for (std::size_t r = 0; r < nc; ++r) {
    std::string name = format_value_text(ccol, gc.reps[static_cast<std::size_t>(oc[r])]);
    name = unique_name(out, name, "_");
    out.cols.push_back(Column::from_f64(std::move(name), std::move(vals[r])));
  }
  return out;
}
inline Table pivot(const Table& t, const std::string& index, const std::string& columns, const std::string& values, const std::string& agg = "sum") {
  return pivot(t, std::vector<std::string>{index}, columns, values, agg);
}

// Long format: the id columns repeat, `var_name` holds the source column name, `value_name` its value. Rows are
// grouped by source column (all of the first value column, then the second, ...). Empty `value_columns`
// means every non-id column. Value columns of different kinds are converted to text.
inline Table melt(const Table& t, const std::vector<std::string>& id_columns, std::vector<std::string> value_columns = {},
                  const std::string& var_name = "variable", const std::string& value_name = "value") {
  using namespace tbl_detail;
  for (const std::string& n : id_columns) if (!t.has(n)) fail("melt: no column named '" + n + "' in table '" + t.name + "'");
  if (value_columns.empty())
    for (const Column& c : t.cols) if (std::find(id_columns.begin(), id_columns.end(), c.name) == id_columns.end()) value_columns.push_back(c.name);
  if (value_columns.empty()) fail("melt: there are no value columns to unpivot");
  for (const std::string& n : value_columns) if (!t.has(n)) fail("melt: no column named '" + n + "' in table '" + t.name + "'");
  if (std::find(id_columns.begin(), id_columns.end(), var_name) != id_columns.end() || std::find(id_columns.begin(), id_columns.end(), value_name) != id_columns.end() || var_name == value_name)
    fail("melt: names '" + var_name + "' / '" + value_name + "' clash with other columns");
  const i64 n = t.rows;
  const i64 nv = static_cast<i64>(value_columns.size());
  Table out;
  out.name = t.name;
  out.rows = n * nv;
  std::vector<i64> idx(static_cast<std::size_t>(out.rows));
  for (i64 j = 0; j < nv; ++j) for (i64 r = 0; r < n; ++r) idx[static_cast<std::size_t>(j * n + r)] = r;
  for (const std::string& id : id_columns) out.cols.push_back(gather_col(t.at(id), idx.data(), out.rows));
  TextColumnBuilder vb(var_name, out.rows);
  for (const std::string& v : value_columns) for (i64 r = 0; r < n; ++r) vb.push(v);
  out.cols.push_back(vb.finish());
  std::optional<Dtype> d = t.at(value_columns[0]).dtype;
  for (const std::string& v : value_columns) if (d) d = common_dtype(*d, t.at(v).dtype);
  std::vector<Column> conv;
  std::vector<const Column*> parts;
  if (!d) {
    for (const std::string& v : value_columns) conv.push_back(column_as_text(t.at(v)));
    for (const Column& c : conv) parts.push_back(&c);
  } else {
    for (const std::string& v : value_columns) parts.push_back(&t.at(v));
  }
  out.cols.push_back(renamed(concat_columns(parts), value_name));
  return out;
}

namespace tbl_detail {

inline bool is_missing_cell(const Column& c, i64 r) {
  if (c.dtype == Dtype::F64) return c.ptr<double>()[r] != c.ptr<double>()[r];
  if (c.dtype == Dtype::F32) return c.ptr<float>()[r] != c.ptr<float>()[r];
  if (c.dtype == Dtype::Text) return c.get_text(r).empty();
  return false;
}

template <class T>
inline Column replace_nan(const Column& c, T v) {
  std::vector<T> out(c.ptr<T>(), c.ptr<T>() + c.rows);
  for (T& x : out) if (x != x) x = v;
  return Column::owned_fixed<T>(c.name, c.dtype, std::move(out));
}

inline Table replace_column(const Table& t, const std::string& name, Column c) {
  Table o = t;
  o.cols[static_cast<std::size_t>(t.find(name))] = std::move(c);
  return o;
}

}  // namespace tbl_detail

// Replace missing values (NaN) of a float column with `value`. Int / bool / time columns have no missing
// values and are returned unchanged.
inline Table fill_missing(const Table& t, const std::string& column, double value) {
  using namespace tbl_detail;
  const Column& c = t.at(column);
  if (c.dtype == Dtype::Text) fail("fill: column '" + column + "' is text; give a text value to fill with");
  if (c.dtype == Dtype::F64) return replace_column(t, column, replace_nan<double>(c, value));
  if (c.dtype == Dtype::F32) return replace_column(t, column, replace_nan<float>(c, static_cast<float>(value)));
  return t;
}
// Replace missing values ("") of a text column.
inline Table fill_missing(const Table& t, const std::string& column, const std::string& value) {
  using namespace tbl_detail;
  const Column& c = t.at(column);
  if (c.dtype != Dtype::Text) fail(std::string("fill: column '") + column + "' is " + dtype_name(c.dtype) + "; give a number to fill with");
  TextColumnBuilder b(c.name, c.rows);
  for (i64 i = 0; i < c.rows; ++i) { const auto s = c.get_text(i); b.push(s.empty() ? std::string_view(value) : s); }
  return replace_column(t, column, b.finish());
}
// Forward / backward fill carry the nearest present value (leading / trailing gaps stay missing);
// Mean / Median fill float columns with that statistic of the present values.
inline Table fill_missing(const Table& t, const std::string& column, FillMethod method) {
  using namespace tbl_detail;
  const Column& c = t.at(column);
  const i64 n = c.rows;
  if (method == FillMethod::Mean || method == FillMethod::Median) {
    if (!is_float_like(c.dtype)) {
      if (c.dtype == Dtype::Text) fail("fill: cannot fill text column '" + column + "' with a mean or median");
      return t;
    }
    std::vector<i64> all(static_cast<std::size_t>(n));
    std::iota(all.begin(), all.end(), i64{0});
    const f64 v = method == FillMethod::Mean ? agg_mean(c, all) : agg_median(c, all);
    return fill_missing(t, column, v);
  }
  std::vector<i64> src(static_cast<std::size_t>(n), -1);
  if (method == FillMethod::Forward) {
    i64 last = -1;
    for (i64 i = 0; i < n; ++i) { if (!is_missing_cell(c, i)) last = i; src[static_cast<std::size_t>(i)] = last; }
  } else {
    i64 next = -1;
    for (i64 i = n - 1; i >= 0; --i) { if (!is_missing_cell(c, i)) next = i; src[static_cast<std::size_t>(i)] = next; }
  }
  return replace_column(t, column, gather_col(c, src.data(), n));
}

// Drops rows where any of `columns` (all columns if empty) is missing: NaN in a float column or "" in text.
inline Table drop_missing(const Table& t, const std::vector<std::string>& columns = {}) {
  using namespace tbl_detail;
  std::vector<const Column*> cols;
  if (columns.empty()) for (const Column& c : t.cols) cols.push_back(&c);
  else for (const std::string& n : columns) cols.push_back(&t.at(n));
  std::vector<std::uint8_t> keep(static_cast<std::size_t>(t.rows), 1);
  for (const Column* c : cols) {
    if (!(is_float_like(c->dtype) || c->dtype == Dtype::Text)) continue;
    for (i64 i = 0; i < t.rows; ++i) if (is_missing_cell(*c, i)) keep[static_cast<std::size_t>(i)] = 0;
  }
  return filter_mask(t, keep);
}

}  // namespace scrub
