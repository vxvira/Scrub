// Scrub runtime glue: everything generated programs call besides the math library and tables.
// Header-only, C++20. Owned by the compiler (orchestrator).
#pragma once
#pragma GCC diagnostic ignored "-Wunused-label"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-but-set-variable"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "core.hpp"
#include "table.hpp"
#include "tableio.hpp"

#if defined(_WIN32)
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#define SCRUB_LINE(n) (::scrub::rt::g_line = (n))

namespace scrub::rt {

// ───────────────────────────── state ─────────────────────────────

inline std::int64_t g_row = -1;
inline const char* g_block = "";
inline int g_line = 0;

inline std::string env(const char* name) {
  const char* v = std::getenv(name);
  return v ? std::string(v) : std::string();
}

struct OutState {
  std::string out_dir;
  std::string events_path;
  std::FILE* events = nullptr;
  int counter = 0;
  bool debug = false;
  bool init = false;
  std::chrono::steady_clock::time_point last_flush = std::chrono::steady_clock::now();
};
inline OutState& O() {
  static OutState o;
  return o;
}
inline void init_env() {
  auto& o = O();
  if (o.init) return;
  o.init = true;
  o.out_dir = env("SCRUB_OUT_DIR");
  o.events_path = env("SCRUB_EVENTS");
  o.debug = env("SCRUB_DEBUG") == "1";
  if (!o.events_path.empty()) o.events = std::fopen(o.events_path.c_str(), "ab");
  static char buf[1 << 16];
  std::setvbuf(stdout, buf, _IOFBF, sizeof buf);
}
inline bool debug_on() { return O().debug; }
inline bool structured() { return !O().out_dir.empty() && O().events != nullptr; }

inline std::int64_t env_i64(const char* name, std::int64_t dflt) {
  std::string v = env(name);
  if (v.empty()) return dflt;
  char* end = nullptr;
  long long x = std::strtoll(v.c_str(), &end, 10);
  return (end && *end == '\0') ? static_cast<std::int64_t>(x) : dflt;
}

inline void flush_out(bool force = false) {
  auto& o = O();
  auto now = std::chrono::steady_clock::now();
  if (force || now - o.last_flush > std::chrono::milliseconds(40)) {
    std::fflush(stdout);
    o.last_flush = now;
  }
}

// ───────────────────────────── text conversion ─────────────────────────────

inline std::string to_s(const std::string& s) { return s; }
inline std::string to_s(std::string_view s) { return std::string(s); }
inline std::string to_s(const char* s) { return std::string(s); }
inline std::string to_s(bool b) { return b ? "true" : "false"; }
inline std::string to_s(std::int64_t v) { return std::to_string(v); }
inline std::string to_s(std::int32_t v) { return std::to_string(v); }
inline std::string to_s(double v) { return scrub::format_f64(v); }
inline std::string to_s(float v) { return scrub::format_f32(v); }
inline std::string to_s(const Table& t) { return table_to_text(t, 20); }
inline std::string to_s(const Matrix& m) {
  std::string o = "[";
  for (i64 r = 0; r < m.rows; ++r) {
    if (r) o += ", ";
    o += "[";
    for (i64 c = 0; c < m.cols; ++c) {
      if (c) o += ", ";
      o += scrub::format_f64(m(r, c));
    }
    o += "]";
  }
  return o + "]";
}

struct TextCol;
template <class... Ts> std::string to_s(const std::tuple<Ts...>& t);

namespace detail {
inline std::string elem_s(const std::string& s) { return "\"" + s + "\""; }
inline std::string elem_s(std::uint8_t b) { return b ? "true" : "false"; }
template <class T> std::string elem_s(const T& v) { return to_s(v); }
template <class C> std::string seq_s(const C& c, std::size_t n) {
  std::string o = "[";
  const std::size_t lim = 100;
  for (std::size_t i = 0; i < n && i < lim; ++i) {
    if (i) o += ", ";
    o += elem_s(c[i]);
  }
  if (n > lim) o += ", ... (" + std::to_string(n) + " items)";
  return o + "]";
}
}  // namespace detail

template <class T> std::string to_s(const std::vector<T>& v) { return detail::seq_s(v, v.size()); }
template <class T> std::string to_s(std::span<const T> v) { return detail::seq_s(v, v.size()); }

template <class... Ts> std::string to_s(const std::tuple<Ts...>& t) {
  std::string o = "(";
  std::size_t k = 0;
  std::apply([&](const auto&... xs) { ((o += (k++ ? ", " : "") + to_s(xs)), ...); }, t);
  return o + ")";
}

template <class... Ts> std::string cat(const Ts&... parts) {
  std::string o;
  (o.append(std::string_view(parts)), ...);
  return o;
}

// formatted interpolation helpers
inline std::string f_percent(double v) { return scrub::format_percent(v); }
inline std::string f_money(double v) { return scrub::format_money(v); }
inline std::string f_sci(double v) { return scrub::format_sci(v); }
inline std::string f_places(double v, int n) { return scrub::format_places(v, n); }
inline std::string f_int(double v) {
  if (v != v) return "nan";
  if (v > 9.2e18 || v < -9.2e18) return v > 0 ? "inf" : "-inf";
  return std::to_string(static_cast<std::int64_t>(std::llround(v)));
}
inline std::string f_date(std::int64_t ns) { return scrub::format_date(ns); }
inline std::string f_time(std::int64_t ns) { return scrub::format_time_iso(ns); }
inline std::string f_clock(std::int64_t ns) { return scrub::format_clock(ns); }
inline std::string f_clock_of_time(std::int64_t ns) { return scrub::format_clock_of_time(ns); }

// ───────────────────────────── output ─────────────────────────────

inline void say(const std::string& s) {
  std::fwrite(s.data(), 1, s.size(), stdout);
  std::fputc('\n', stdout);
  flush_out();
}
inline void debug(const std::string& s) {
  std::fflush(stdout);
  if (g_row >= 0) std::fprintf(stderr, "[%lld] %s\n", static_cast<long long>(g_row), s.c_str());
  else std::fprintf(stderr, "[-] %s\n", s.c_str());
  std::fflush(stderr);
}

inline void make_dir(const std::string& p) {
#if defined(_WIN32)
  _mkdir(p.c_str());
#else
  mkdir(p.c_str(), 0777);
#endif
}
inline bool write_file(const std::string& path, const std::string& data) {
  std::FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  std::fwrite(data.data(), 1, data.size(), f);
  std::fclose(f);
  return true;
}
inline std::string json_str(std::string_view s) {
  std::string o;
  tbl_detail::append_json_string(o, s);
  return o;
}
inline void emit_event(const std::string& json_line) {
  auto& o = O();
  if (!o.events) return;
  std::fwrite(json_line.data(), 1, json_line.size(), o.events);
  std::fputc('\n', o.events);
  std::fflush(o.events);
}
inline std::string out_path(const std::string& rel) {
  const std::string& d = O().out_dir;
  if (d.empty()) return rel;
  char last = d.back();
  return (last == '/' || last == '\\') ? d + rel : d + "/" + rel;
}

inline void show_table(const std::string& name, const Table& t) {
  if (structured()) {
    int n = ++O().counter;
    std::string file = std::to_string(n) + ".table.json";
    write_file(out_path(file), table_to_json(t, name, 1000));
    emit_event("{\"kind\":\"table\",\"title\":" + json_str(name) + ",\"file\":" + json_str(file) + ",\"rows\":" + std::to_string(t.rows) + ",\"cols\":" + std::to_string(t.cols.size()) + "}");
  } else {
    std::string head = name + " (" + std::to_string(t.rows) + " rows, " + std::to_string(t.cols.size()) + " columns)";
    say(head);
    say(table_to_text(t, 20));
  }
}
template <class T> inline void show_value(const std::string& name, const T& v) {
  std::string text = to_s(v);
  if (structured()) {
    emit_event("{\"kind\":\"value\",\"name\":" + json_str(name) + ",\"text\":" + json_str(text) + "}");
  } else {
    say(name + " = " + text);
  }
}

// ───────────────────────────── errors & run ─────────────────────────────

template <class F> int run(F&& f) {
  init_env();
  try {
    f();
    std::fflush(stdout);
    if (O().events) std::fflush(O().events);
    return 0;
  } catch (const std::bad_alloc&) {
    std::fflush(stdout);
    std::fprintf(stderr, "runtime error (line %d): out of memory\n", g_line);
    return 1;
  } catch (const std::exception& e) {
    std::fflush(stdout);
    if (g_row >= 0 && g_block && *g_block) std::fprintf(stderr, "runtime error at row %lld in over %s (line %d): %s\n", static_cast<long long>(g_row), g_block, g_line, e.what());
    else std::fprintf(stderr, "runtime error (line %d): %s\n", g_line, e.what());
    std::fflush(stderr);
    return 1;
  }
}

// ───────────────────────────── checked arithmetic ─────────────────────────────

[[noreturn]] inline void fail(const std::string& m) { throw std::runtime_error(m); }

inline std::int64_t iadd(std::int64_t a, std::int64_t b) {
  std::int64_t r;
  if (__builtin_add_overflow(a, b, &r)) fail("integer overflow");
  return r;
}
inline std::int64_t isub(std::int64_t a, std::int64_t b) {
  std::int64_t r;
  if (__builtin_sub_overflow(a, b, &r)) fail("integer overflow");
  return r;
}
inline std::int64_t imul(std::int64_t a, std::int64_t b) {
  std::int64_t r;
  if (__builtin_mul_overflow(a, b, &r)) fail("integer overflow");
  return r;
}
inline std::int64_t ineg(std::int64_t a) {
  if (a == INT64_MIN) fail("integer overflow");
  return -a;
}
inline std::int64_t idiv(std::int64_t a, std::int64_t b) {
  if (b == 0) fail("division by zero");
  if (a == INT64_MIN && b == -1) fail("integer overflow");
  std::int64_t q = a / b, r = a % b;
  if (r != 0 && ((r < 0) != (b < 0))) --q;
  return q;
}
inline std::int64_t imod(std::int64_t a, std::int64_t b) {
  if (b == 0) fail("division by zero");
  if (b == -1) return 0;
  std::int64_t r = a % b;
  if (r != 0 && ((r < 0) != (b < 0))) r += b;
  return r;
}
inline double fmod_floor(double a, double b) {
  if (b == 0.0) return NaN;
  return a - b * std::floor(a / b);
}
inline std::int64_t ipow(std::int64_t base, std::int64_t e) {
  if (e < 0) fail("negative whole-number power");
  std::int64_t r = 1;
  while (e > 0) {
    if (e & 1) r = imul(r, base);
    e >>= 1;
    if (e > 0) base = imul(base, base);
  }
  return r;
}
inline std::int64_t iround(double x) {
  if (!(x - x == 0.0)) fail("cannot round " + to_s(x) + " to a whole number");
  if (std::fabs(x) >= 9.2e18) fail("integer overflow");
  return static_cast<std::int64_t>(std::llround(x));
}
inline std::int64_t trunc_int(double x) {
  if (!(x - x == 0.0)) fail("cannot convert " + to_s(x) + " to a whole number");
  if (std::fabs(x) >= 9.2e18) fail("integer overflow");
  return static_cast<std::int64_t>(x);
}
inline std::int64_t to_i64s(std::string_view s) {
  std::string t(s);
  char* end = nullptr;
  long long v = std::strtoll(t.c_str(), &end, 10);
  if (t.empty() || *end != '\0') fail("cannot convert \"" + t + "\" to a whole number");
  return v;
}
inline double to_f64s(std::string_view s) {
  std::string t(s);
  char* end = nullptr;
  double v = std::strtod(t.c_str(), &end);
  if (t.empty() || *end != '\0') fail("cannot convert \"" + t + "\" to a number");
  return v;
}

// ───────────────────────────── jumps ─────────────────────────────

struct JmpGuard {
  const char* name;
  std::int64_t budget;
  std::int64_t used = 0;
  std::int64_t ring[2 * 8] = {};
  int n = 0;
  explicit JmpGuard(const char* nm) : name(nm), budget(env_i64("SCRUB_MAX_JUMPS", 100000000)) {}
  std::int64_t jump(std::int64_t cur, std::int64_t target) {
    if (target < 0) fail("jmp target " + std::to_string(target) + " is below row 0");
    ring[(n % 8) * 2] = cur;
    ring[(n % 8) * 2 + 1] = target;
    ++n;
    if (target <= cur && ++used > budget) {
      std::string chain;
      int cnt = n < 8 ? n : 8;
      for (int k = 0; k < cnt; ++k) {
        int slot = (n - cnt + k) % 8;
        if (k) chain += ", ";
        chain += std::to_string(ring[slot * 2]) + "->" + std::to_string(ring[slot * 2 + 1]);
      }
      fail("too many backward or zero-progress jumps in `" + std::string(name) + "` (limit " + std::to_string(budget) + "); last jumps: " + chain);
    }
    return target;
  }
};

// ───────────────────────────── column access ─────────────────────────────

struct TextCol {
  const std::uint64_t* off = nullptr;
  const char* bytes = nullptr;
  std::int64_t rows = 0;
  std::shared_ptr<const void> keep;
  std::size_t size() const { return static_cast<std::size_t>(rows); }
  std::string_view view(std::int64_t i) const {
    return std::string_view(bytes + off[i], static_cast<std::size_t>(off[i + 1] - off[i]));
  }
  std::string str(std::int64_t i) const { return std::string(view(i)); }
  std::string at_or_empty(std::int64_t i) const { return (i < 0 || i >= rows) ? std::string() : str(i); }
  std::string operator[](std::size_t i) const { return str(static_cast<std::int64_t>(i)); }
};

namespace detail {
// Converted copies of columns whose stored dtype differs from the type the program expects. Kept for the process lifetime.
inline std::vector<std::shared_ptr<const void>>& conv_keep() {
  static std::vector<std::shared_ptr<const void>> k;
  return k;
}
template <class T, class Get> const T* convert(const Column& c, Get get) {
  auto v = std::make_shared<std::vector<T>>(static_cast<std::size_t>(c.rows));
  for (std::int64_t i = 0; i < c.rows; ++i) (*v)[static_cast<std::size_t>(i)] = get(i);
  conv_keep().push_back(v);
  return v->data();
}
inline const Column& need(const Table& t, std::string_view name) { return t.at(name); }
}  // namespace detail

inline const double* col_f64(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  if (c.dtype == Dtype::F64) return c.ptr<double>();
  if (c.is_text()) fail("column '" + std::string(n) + "' is text, expected a number");
  return detail::convert<double>(c, [&](std::int64_t i) { return c.get_f64(i); });
}
inline const float* col_f32(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  if (c.dtype == Dtype::F32) return c.ptr<float>();
  if (c.is_text()) fail("column '" + std::string(n) + "' is text, expected a number");
  return detail::convert<float>(c, [&](std::int64_t i) { return static_cast<float>(c.get_f64(i)); });
}
inline const std::int64_t* col_i64(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  if (c.dtype == Dtype::I64 || c.dtype == Dtype::Time) return c.ptr<std::int64_t>();
  if (c.is_text()) fail("column '" + std::string(n) + "' is text, expected a whole number");
  return detail::convert<std::int64_t>(c, [&](std::int64_t i) { return c.get_i64(i); });
}
inline const std::int64_t* col_time(const Table& t, std::string_view n) { return col_i64(t, n); }
inline const std::int32_t* col_i32(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  if (c.dtype == Dtype::I32) return c.ptr<std::int32_t>();
  if (c.is_text()) fail("column '" + std::string(n) + "' is text, expected a whole number");
  return detail::convert<std::int32_t>(c, [&](std::int64_t i) { return static_cast<std::int32_t>(c.get_i64(i)); });
}
inline const std::uint8_t* col_bool(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  if (c.dtype == Dtype::Bool) return c.ptr<std::uint8_t>();
  if (c.is_text()) fail("column '" + std::string(n) + "' is text, expected true/false");
  return detail::convert<std::uint8_t>(c, [&](std::int64_t i) { return static_cast<std::uint8_t>(c.get_i64(i) != 0); });
}
inline TextCol col_text(const Table& t, std::string_view n) {
  const Column& c = detail::need(t, n);
  TextCol tc;
  if (!c.is_text()) {
    auto st = std::make_shared<TextStore>();
    for (std::int64_t i = 0; i < c.rows; ++i) st->push(scrub::format_value_text(c, i));
    tc.off = st->off.data();
    tc.bytes = st->bytes.data();
    tc.rows = c.rows;
    tc.keep = st;
    return tc;
  }
  tc.off = c.offsets;
  tc.bytes = c.bytes;
  tc.rows = c.rows;
  tc.keep = c.owner;
  return tc;
}

// checked element reads: out of range gives NaN / 0 / false
template <class R, class T> inline R rd(const T* p, std::int64_t rows, std::int64_t i) {
  if (static_cast<std::uint64_t>(i) >= static_cast<std::uint64_t>(rows)) {
    if constexpr (std::is_floating_point_v<R>) return std::numeric_limits<R>::quiet_NaN();
    else return R{};
  }
  return static_cast<R>(p[i]);
}
inline bool rd_bool(const std::uint8_t* p, std::int64_t rows, std::int64_t i) {
  return static_cast<std::uint64_t>(i) < static_cast<std::uint64_t>(rows) && p[i] != 0;
}

// whole-column views
inline std::span<const double> span_f64(const Table& t, std::string_view n) { return {col_f64(t, n), static_cast<std::size_t>(t.rows)}; }
inline std::span<const std::int64_t> span_i64(const Table& t, std::string_view n) { return {col_i64(t, n), static_cast<std::size_t>(t.rows)}; }
inline std::span<const std::uint8_t> span_bool(const Table& t, std::string_view n) { return {col_bool(t, n), static_cast<std::size_t>(t.rows)}; }
inline TextCol span_text(const Table& t, std::string_view n) { return col_text(t, n); }

// owning copies
template <class T> inline std::vector<std::remove_cv_t<T>> own(std::span<T> s) { return std::vector<std::remove_cv_t<T>>(s.begin(), s.end()); }
template <class T> inline std::vector<T> own(std::vector<T>&& v) { return std::move(v); }
template <class T> inline std::vector<T> own(const std::vector<T>& v) { return v; }
inline std::vector<std::string> own(const TextCol& c) {
  std::vector<std::string> o;
  o.reserve(c.size());
  for (std::int64_t i = 0; i < c.rows; ++i) o.push_back(c.str(i));
  return o;
}
inline std::size_t len_of(const TextCol& c) { return c.size(); }
template <class C> inline std::size_t len_of(const C& c) { return c.size(); }

inline std::vector<double> to_vec_f(std::span<const std::int64_t> s) {
  std::vector<double> o(s.size());
  for (std::size_t i = 0; i < s.size(); ++i) o[i] = static_cast<double>(s[i]);
  return o;
}
inline std::vector<double> to_vec_f(const std::vector<std::int64_t>& s) { return to_vec_f(std::span<const std::int64_t>(s)); }
inline std::vector<double> to_vec_f(std::span<const double> s) { return std::vector<double>(s.begin(), s.end()); }
inline std::vector<double> to_vec_f(const std::vector<double>& s) { return s; }

struct EmptyList {};
template <class V> inline V empty_as() { return V{}; }

template <class T> inline std::span<const T> as_span(const std::vector<T>& v) { return std::span<const T>(v); }

// element-wise operations between sequences and scalars
namespace detail {
template <class C> inline auto at_elem(const C& c, std::size_t i) { return c[i]; }
template <class T, class = void> struct is_seq : std::false_type {};
template <class T> struct is_seq<T, std::void_t<decltype(std::declval<const T&>().size()), decltype(std::declval<const T&>()[0])>> : std::true_type {};
template <class T> inline constexpr bool is_seq_v = is_seq<std::remove_cv_t<std::remove_reference_t<T>>>::value;
template <class A, class B> inline std::size_t common_len(const A& a, const B& b) {
  if constexpr (is_seq_v<A> && is_seq_v<B>) {
    if (a.size() != b.size()) fail("lists have different lengths (" + std::to_string(a.size()) + " and " + std::to_string(b.size()) + ")");
    return a.size();
  } else if constexpr (is_seq_v<A>) return a.size();
  else return b.size();
}
template <class C> inline auto get(const C& c, std::size_t i) {
  if constexpr (is_seq_v<C>) return c[i];
  else return c;
}
}  // namespace detail

template <class A, class B, class F> inline auto vbin(const A& a, const B& b, F f) {
  using RA = decltype(detail::get(a, 0));
  using RB = decltype(detail::get(b, 0));
  using R = decltype(f(std::declval<RA>(), std::declval<RB>()));
  std::size_t n = detail::common_len(a, b);
  std::vector<R> out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = f(detail::get(a, i), detail::get(b, i));
  return out;
}
template <class A, class F> inline auto vun(const A& a, F f) {
  using R = decltype(f(detail::get(a, 0)));
  std::vector<R> out(a.size());
  for (std::size_t i = 0; i < a.size(); ++i) out[i] = f(a[i]);
  return out;
}

// ───────────────────────────── time parts ─────────────────────────────

namespace detail {
inline std::int64_t fdiv(std::int64_t a, std::int64_t b) { std::int64_t q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
inline void civil(std::int64_t z, std::int64_t& y, int& m, int& d) {
  z += 719468;
  const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<std::int64_t>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  if (m <= 2) ++y;
}
}  // namespace detail
inline std::int64_t t_days(std::int64_t ns) { return detail::fdiv(ns, scrub::ns_per_day); }
inline std::int64_t t_clock(std::int64_t ns) { return ns - t_days(ns) * scrub::ns_per_day; }
inline std::int64_t t_year(std::int64_t ns) { std::int64_t y; int m, d; detail::civil(t_days(ns), y, m, d); return y; }
inline std::int64_t t_month(std::int64_t ns) { std::int64_t y; int m, d; detail::civil(t_days(ns), y, m, d); return m; }
inline std::int64_t t_day(std::int64_t ns) { std::int64_t y; int m, d; detail::civil(t_days(ns), y, m, d); return d; }
inline std::int64_t t_hour(std::int64_t ns) { return t_clock(ns) / scrub::ns_per_hour; }
inline std::int64_t t_minute(std::int64_t ns) { return (t_clock(ns) / scrub::ns_per_min) % 60; }
inline std::int64_t t_second(std::int64_t ns) { return (t_clock(ns) / scrub::ns_per_sec) % 60; }
// 0 = Monday ... 6 = Sunday
inline std::int64_t t_weekday(std::int64_t ns) { return detail::fdiv(t_days(ns) + 3, 1) % 7 < 0 ? (detail::fdiv(t_days(ns) + 3, 1) % 7) + 7 : detail::fdiv(t_days(ns) + 3, 1) % 7; }
inline std::int64_t c_hour(std::int64_t ns) { return ns / scrub::ns_per_hour; }
inline std::int64_t c_minute(std::int64_t ns) { return (ns / scrub::ns_per_min) % 60; }
inline std::int64_t c_second(std::int64_t ns) { return (ns / scrub::ns_per_sec) % 60; }

// ───────────────────────────── stream call sites ─────────────────────────────

// One per call site. Keeps the indicator state and the last row pushed so that `at(i)` gives the same
// answer no matter how the cursor got there: forward by one pushes, a jump replays the window.
template <class S, class R, class K = std::tuple<>> struct StreamSite {
  std::optional<S> s;
  K key{};
  std::int64_t pos = -1;
  R last{};
  template <class Step>
  R at(const K& k, std::int64_t i, Step&& step) {
    if (!s.has_value() || !(key == k)) {
      s.emplace(std::make_from_tuple<S>(k));
      key = k;
      pos = -1;
    }
    if (i == pos) return last;
    constexpr std::int64_t mem = S::memory;
    std::int64_t start;
    if (i == pos + 1) {
      start = i;
    } else if (i > pos && mem >= 0 && i - mem + 1 > pos + 1) {
      s->reset();
      start = std::max<std::int64_t>(0, i - mem + 1);
    } else if (i > pos) {
      start = pos + 1;
    } else {
      s->reset();
      start = mem >= 0 ? std::max<std::int64_t>(0, i - mem + 1) : 0;
    }
    for (std::int64_t r = start; r <= i; ++r) last = step(r);
    pos = i;
    return last;
  }
};

// vectorized use of a stream class over whole series
template <class S, class... Args> inline std::vector<double> stream_apply1(std::span<const double> x, Args&&... ctor) {
  S s(std::forward<Args>(ctor)...);
  std::vector<double> out(x.size());
  for (std::size_t i = 0; i < x.size(); ++i) out[i] = s.push(x[i]);
  return out;
}
template <class S, class... Args> inline std::vector<double> stream_apply2(std::span<const double> x, std::span<const double> y, Args&&... ctor) {
  S s(std::forward<Args>(ctor)...);
  std::size_t n = std::min(x.size(), y.size());
  std::vector<double> out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = s.push(x[i], y[i]);
  return out;
}
template <class S, class... Args> inline std::vector<double> stream_apply3(std::span<const double> x, std::span<const double> y, std::span<const double> z, Args&&... ctor) {
  S s(std::forward<Args>(ctor)...);
  std::size_t n = std::min({x.size(), y.size(), z.size()});
  std::vector<double> out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = s.push(x[i], y[i], z[i]);
  return out;
}
template <class S, class... Args> inline std::vector<double> stream_apply4(std::span<const double> a, std::span<const double> b, std::span<const double> c, std::span<const double> d, Args&&... ctor) {
  S s(std::forward<Args>(ctor)...);
  std::size_t n = std::min({a.size(), b.size(), c.size(), d.size()});
  std::vector<double> out(n);
  for (std::size_t i = 0; i < n; ++i) out[i] = s.push(a[i], b[i], c[i], d[i]);
  return out;
}


// ───────────────────────────── small helpers used by generated code ─────────────────────────────

template <class X, class L, class H> inline bool between(const X& x, const L& lo, const H& hi) {
  if constexpr (std::is_arithmetic_v<X> && std::is_arithmetic_v<L> && std::is_arithmetic_v<H>) {
    const double v = static_cast<double>(x);
    return v >= static_cast<double>(lo) && v <= static_cast<double>(hi);
  } else {
    return !(x < lo) && !(hi < x);
  }
}
inline bool between(std::string_view x, std::string_view lo, std::string_view hi) { return x >= lo && x <= hi; }

template <class X, class C> inline bool in_list(const X& x, const C& list) {
  for (const auto& e : list) {
    if constexpr (std::is_arithmetic_v<X> && std::is_arithmetic_v<std::decay_t<decltype(e)>>) {
      if (static_cast<double>(e) == static_cast<double>(x)) return true;
    } else {
      if (e == x) return true;
    }
  }
  return false;
}

inline Matrix matrix_of(std::initializer_list<std::vector<double>> cols) {
  const std::int64_t c = static_cast<std::int64_t>(cols.size());
  std::int64_t r = 0;
  for (const auto& v : cols) r = std::max<std::int64_t>(r, static_cast<std::int64_t>(v.size()));
  Matrix m(r, c, NaN);
  std::int64_t j = 0;
  for (const auto& v : cols) {
    for (std::size_t i = 0; i < v.size(); ++i) m(static_cast<std::int64_t>(i), j) = v[i];
    ++j;
  }
  return m;
}

inline bool to_bools(std::string_view s) {
  std::string t(s);
  for (auto& ch : t) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  if (t == "true" || t == "yes" || t == "1" || t == "t" || t == "y") return true;
  if (t == "false" || t == "no" || t == "0" || t == "f" || t == "n" || t == "") return false;
  fail("cannot convert \"" + std::string(s) + "\" to true/false");
}

// number of characters (UTF-8 code points) in a text
inline std::int64_t text_len(std::string_view s) {
  std::int64_t n = 0;
  for (unsigned char c : s) n += (c & 0xC0) != 0x80;
  return n;
}

// `save <table> to "file"`: csv here; parquet needs the sidecar
inline void save_table(const Table& t, const std::string& path,
                       const std::vector<std::pair<std::string, std::string>>& header_rename = {}) {
  auto ends = [&](const char* e) {
    const std::size_t n = std::strlen(e);
    if (path.size() < n) return false;
    for (std::size_t i = 0; i < n; ++i)
      if (std::tolower(static_cast<unsigned char>(path[path.size() - n + i])) != e[i]) return false;
    return true;
  };
  if (ends(".parquet")) fail("saving parquet files is not supported yet; save as .csv");
  write_csv(t, path, header_rename);
}

// ───────────────────────────── records ─────────────────────────────

struct Rec {
  struct F {
    std::string name;
    Dtype dt;
  };
  std::string name;
  std::vector<F> fields;
  std::vector<std::vector<double>> f;
  std::vector<std::vector<std::int64_t>> i;
  std::vector<std::vector<std::string>> s;
  std::int64_t rows = 0;
  Rec(std::string n, std::vector<F> fs) : name(std::move(n)), fields(std::move(fs)) {
    f.resize(fields.size());
    i.resize(fields.size());
    s.resize(fields.size());
  }
  template <class T> void put(std::size_t k, const T& v) {
    switch (fields[k].dt) {
      case Dtype::F64: case Dtype::F32:
        if constexpr (std::is_arithmetic_v<T>) f[k].push_back(static_cast<double>(v)); else fail("record field '" + fields[k].name + "' is a number");
        break;
      case Dtype::Text:
        if constexpr (std::is_convertible_v<T, std::string_view>) s[k].push_back(std::string(std::string_view(v))); else s[k].push_back(to_s(v));
        break;
      default:
        if constexpr (std::is_arithmetic_v<T>) i[k].push_back(static_cast<std::int64_t>(v)); else fail("record field '" + fields[k].name + "' is a whole number");
    }
  }
  template <class... Ts> void row(const Ts&... vs) {
    if (sizeof...(Ts) != fields.size()) fail("record: wrong number of values for table '" + name + "'");
    std::size_t k = 0;
    (put(k++, vs), ...);
    ++rows;
  }
  Table table() const {
    Table t;
    t.name = name;
    for (std::size_t k = 0; k < fields.size(); ++k) {
      switch (fields[k].dt) {
        case Dtype::F64: case Dtype::F32: t.add(Column::from_f64(fields[k].name, f[k])); break;
        case Dtype::Text: t.add(Column::from_text(fields[k].name, s[k])); break;
        case Dtype::Time: t.add(Column::from_time(fields[k].name, i[k])); break;
        case Dtype::Bool: {
          std::vector<std::uint8_t> b(i[k].begin(), i[k].end());
          t.add(Column::from_bool(fields[k].name, std::move(b)));
          break;
        }
        default: t.add(Column::from_i64(fields[k].name, i[k]));
      }
    }
    if (fields.empty()) t.rows = 0;
    return t;
  }
  // used to restore a table from a notebook session
  void load(const Table& t) {
    for (std::int64_t r = 0; r < t.rows; ++r) {
      for (std::size_t k = 0; k < fields.size(); ++k) {
        int ci = t.find(fields[k].name);
        if (ci < 0) fail("saved table '" + name + "' has no column '" + fields[k].name + "'");
        const Column& c = t.cols[static_cast<std::size_t>(ci)];
        switch (fields[k].dt) {
          case Dtype::F64: case Dtype::F32: f[k].push_back(c.get_f64(r)); break;
          case Dtype::Text: s[k].push_back(std::string(c.get_text(r))); break;
          default: i[k].push_back(c.get_i64(r));
        }
      }
      ++rows;
    }
  }
};

// ───────────────────────────── plots ─────────────────────────────

struct PlotColumn {
  std::string name;    // the chart role it fills (`time`, `x`, `y`, ...): what plot.json keys it by
  std::string source;  // the table column it came from (axis label, tooltips)
  Dtype dt = Dtype::F64;
  std::vector<double> f;
  std::vector<std::int64_t> i;
  std::vector<std::string> s;
  std::string spill;  // very large columns are streamed to this file instead of being copied into f / i
};

// Columns with at least this many rows go straight to disk, so plotting a huge table does not copy it into memory.
constexpr std::int64_t kPlotSpillRows = 2000000;

inline std::string plot_spill_path() {
  static int n = 0;
  return out_path("spill_" + std::to_string(++n) + ".tmp");
}

struct PlotLayer {
  std::string type;
  std::vector<PlotColumn> cols;
  std::vector<std::pair<std::string, std::string>> opts;  // name -> JSON value text
  std::int64_t rows = 0;
  explicit PlotLayer(std::string t) : type(std::move(t)) {}
  // `role_col` pairs each chart role with the table column that fills it.
  void from_table(const Table& t, std::initializer_list<std::pair<const char*, const char*>> role_col, std::int64_t from, std::int64_t to) {
    std::int64_t a = std::max<std::int64_t>(0, from);
    std::int64_t b = to < 0 ? t.rows : std::min(to, t.rows);
    if (b < a) b = a;
    rows = b - a;
    for (const auto& rc : role_col) {
      const Column& c = t.at(rc.second);
      PlotColumn pc;
      pc.name = rc.first;
      pc.source = rc.second;
      pc.dt = c.dtype;
      if (structured() && (b - a) >= kPlotSpillRows && c.dtype != Dtype::Text) {
        std::string path = plot_spill_path();
        if (std::FILE* f = std::fopen(path.c_str(), "wb")) {
          std::vector<double> bd;
          std::vector<std::int64_t> bi;
          std::vector<unsigned char> bb;
          const std::size_t kBuf = 1 << 18;
          auto flush = [&]() {
            if (!bd.empty()) std::fwrite(bd.data(), 8, bd.size(), f), bd.clear();
            if (!bi.empty()) std::fwrite(bi.data(), 8, bi.size(), f), bi.clear();
            if (!bb.empty()) std::fwrite(bb.data(), 1, bb.size(), f), bb.clear();
          };
          for (std::int64_t r = a; r < b; ++r) {
            switch (c.dtype) {
              case Dtype::F64: case Dtype::F32: bd.push_back(c.get_f64(r)); break;
              case Dtype::Bool: bb.push_back(c.get_i64(r) ? 1 : 0); break;
              default: bi.push_back(c.get_i64(r));
            }
            if (bd.size() >= kBuf || bi.size() >= kBuf || bb.size() >= kBuf) flush();
          }
          flush();
          std::fclose(f);
          pc.spill = path;
          if (c.dtype == Dtype::F32) pc.dt = Dtype::F64;
          if (c.dtype == Dtype::I32) pc.dt = Dtype::I64;
          cols.push_back(std::move(pc));
          continue;
        }
      }
      for (std::int64_t r = a; r < b; ++r) {
        switch (c.dtype) {
          case Dtype::F64: case Dtype::F32: pc.f.push_back(c.get_f64(r)); break;
          case Dtype::Text: pc.s.push_back(std::string(c.get_text(r))); break;
          default: pc.i.push_back(c.get_i64(r));
        }
      }
      if (c.dtype == Dtype::F32) pc.dt = Dtype::F64;
      if (c.dtype == Dtype::I32) pc.dt = Dtype::I64;
      cols.push_back(std::move(pc));
    }
  }
  void opt_str(const char* k, const std::string& v) { opts.emplace_back(k, json_str(v)); }
  void opt_num(const char* k, double v) { opts.emplace_back(k, std::isfinite(v) ? scrub::format_f64(v) : std::string("null")); }
  void opt_bool(const char* k, bool v) { opts.emplace_back(k, v ? "true" : "false"); }
};

namespace detail {
inline std::string sanitize(std::string_view s) {
  std::string o;
  for (char c : s) o.push_back((std::isalnum(static_cast<unsigned char>(c)) || c == '_') ? c : '_');
  return o.empty() ? "col" : o;
}
inline const char* dt_name(Dtype d) {
  switch (d) {
    case Dtype::F64: case Dtype::F32: return "f64";
    case Dtype::Bool: return "bool";
    case Dtype::Time: return "time";
    case Dtype::Text: return "text";
    default: return "i64";
  }
}
inline std::string opts_json(const std::vector<std::pair<std::string, std::string>>& o) {
  std::string s = "{";
  for (std::size_t k = 0; k < o.size(); ++k) {
    if (k) s += ",";
    s += json_str(o[k].first) + ":" + o[k].second;
  }
  return s + "}";
}
inline std::string write_layer(const PlotLayer& l, const std::string& dir, int layer_no) {
  std::string cols = "{";
  std::vector<std::string> used;
  for (std::size_t k = 0; k < l.cols.size(); ++k) {
    const PlotColumn& c = l.cols[k];
    if (k) cols += ",";
    cols += json_str(c.name) + ":{\"dtype\":\"" + dt_name(c.dt) + "\",\"source\":" + json_str(c.source);
    if (c.dt == Dtype::Text) {
      cols += ",\"values\":[";
      for (std::size_t r = 0; r < c.s.size(); ++r) {
        if (r) cols += ",";
        cols += json_str(c.s[r]);
      }
      cols += "]}";
    } else {
      std::string base = sanitize(c.name);
      if (layer_no > 0) base = "l" + std::to_string(layer_no) + "_" + base;
      std::string fname = base + ".col";
      for (int dup = 1; std::find(used.begin(), used.end(), fname) != used.end(); ++dup) fname = base + std::to_string(dup) + ".col";
      used.push_back(fname);
      if (!c.spill.empty()) {
        std::remove((dir + "/" + fname).c_str());
        if (std::rename(c.spill.c_str(), (dir + "/" + fname).c_str()) != 0) throw std::runtime_error("cannot move the plot column file " + c.spill);
        cols += ",\"file\":" + json_str(fname) + "}";
        continue;
      }
      std::string bytes;
      if (c.dt == Dtype::F64) bytes.assign(reinterpret_cast<const char*>(c.f.data()), c.f.size() * 8);
      else if (c.dt == Dtype::Bool) {
        for (auto v : c.i) bytes.push_back(v ? 1 : 0);
      } else bytes.assign(reinterpret_cast<const char*>(c.i.data()), c.i.size() * 8);
      write_file(dir + "/" + fname, bytes);
      cols += ",\"file\":" + json_str(fname) + "}";
    }
  }
  cols += "}";
  return "{\"type\":" + json_str(l.type) + ",\"columns\":" + cols + ",\"options\":" + opts_json(l.opts) + ",\"rows\":" + std::to_string(l.rows) + "}";
}
}  // namespace detail

struct Chart {
  std::string title;
  std::vector<PlotLayer> layers;
  explicit Chart(std::string t) : title(std::move(t)) {}
  void add(const PlotLayer& l) { layers.push_back(l); }
  void emit_as(const std::string& type_name, const std::string& event_title, const std::string& opts_json_text) const {
    std::int64_t rows = 0;
    for (auto& l : layers) rows = std::max(rows, l.rows);
    if (!structured()) {
      say("[" + (layers.size() == 1 ? "plot " + layers[0].type : "chart \"" + title + "\"") + ": " + std::to_string(rows) + " rows]");
      return;
    }
    int n = ++O().counter;
    std::string dirname = std::to_string(n) + ".plot";
    make_dir(out_path(dirname));
    std::string dir = out_path(dirname);
    std::string json = "{\"type\":" + json_str(type_name) + ",\"title\":" + json_str(title) + ",\"options\":" + opts_json_text + ",\"layers\":[";
    for (std::size_t k = 0; k < layers.size(); ++k) {
      if (k) json += ",";
      json += detail::write_layer(layers[k], dir, static_cast<int>(k));
    }
    json += "],\"rows\":" + std::to_string(rows) + "}";
    write_file(dir + "/plot.json", json);
    emit_event("{\"kind\":\"plot\",\"title\":" + json_str(event_title) + ",\"file\":" + json_str(dirname + "/plot.json") + "}");
  }
  void emit() const { emit_as("chart", title, "{}"); }
};
inline void plot_emit(const PlotLayer& l) {
  Chart c("");
  c.add(l);
  c.emit_as(l.type, l.type, detail::opts_json(l.opts));
}

// ───────────────────────────── misc builtins ─────────────────────────────

template <class T> inline std::vector<T> unique_sorted(std::vector<T> v) {
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
  return v;
}
template <class T> inline std::vector<std::remove_cv_t<T>> unique_of(std::span<T> s) { return unique_sorted(std::vector<std::remove_cv_t<T>>(s.begin(), s.end())); }
template <class T> inline std::vector<T> unique_of(const std::vector<T>& s) { return unique_sorted(s); }
inline std::vector<std::string> unique_of(const TextCol& c) { return unique_sorted(own(c)); }

template <class C> inline auto get_at(const C& c, std::int64_t i) {
  using R = std::decay_t<decltype(c[0])>;
  if (i < 0 || static_cast<std::size_t>(i) >= c.size()) {
    if constexpr (std::is_floating_point_v<R>) return R(std::numeric_limits<R>::quiet_NaN());
    else return R{};
  }
  return static_cast<R>(c[static_cast<std::size_t>(i)]);
}
inline std::string get_at(const TextCol& c, std::int64_t i) { return c.at_or_empty(i); }

}  // namespace scrub::rt

#include "rt_data.hpp"
